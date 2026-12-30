/* macOS version of audio_win.c: the same bass_* functions over CoreAudio and CoreMIDI.
 * Mono 16-bit PCM at 44.1 kHz through an AudioQueue. The mixer is the same as on Windows:
 *   - bass voice: one note at a time; a new note cuts the old one with a 4 ms fade, like a bass line.
 *   - click voice: the metronome tick, mixed on top.
 *   - backing chord (pad) and an 8-voice drum kit.
 * The samples are synthesized in Blood (synth.blood); C only mixes them and hands them to the device. */
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <time.h>
#include <pthread.h>
#include <mach/mach_time.h>
#include <AudioToolbox/AudioToolbox.h>
#include <CoreAudio/CoreAudio.h>
#include <CoreMIDI/CoreMIDI.h>
#include <CoreFoundation/CoreFoundation.h>

#define BASS_RATE 44100
#define BASS_MAX_SAMPLES (BASS_RATE * 3)
#define CLICK_MAX_SAMPLES (BASS_RATE / 5)
#define CHUNK 441          /* 10 ms per device buffer */
#define CHUNKS 4           /* about 40 ms of latency */
#define FADE 176           /* 4 ms */

typedef struct {
    int16_t buf[BASS_MAX_SAMPLES];
    size_t n, pos;
    int fade;              /* > 0: fading out, samples left */
} Voice;

static Voice bass_voice[2];
static int bass_cur = 0;
static int16_t click_buf[CLICK_MAX_SAMPLES];
static size_t click_n = 0, click_pos = 0;

/* Drum kit: each piece is synthesized once in Blood and kept here; a hit starts one of
 * DRUM_VOICES voices (round robin) that reads the piece at a gain in percent.
 * Piece 2 (closed hi-hat) chokes piece 3 (open hi-hat), like a real pedal. */
#define DRUM_KINDS 8
#define DRUM_MAX (BASS_RATE / 2)
#define DRUM_VOICES 8
#define DRUM_CLOSED_HAT 2
#define DRUM_OPEN_HAT 3

typedef struct {
    int kind;              /* -1: idle */
    size_t pos;
    int gain;
    int fade;
} DrumVoice;

static int16_t drum_bank[DRUM_KINDS][DRUM_MAX];
static size_t drum_len[DRUM_KINDS];
static int drum_loaded = 0;   /* bit per loaded piece */
static DrumVoice drum_voice[DRUM_VOICES] = {
    {-1, 0, 0, 0}, {-1, 0, 0, 0}, {-1, 0, 0, 0}, {-1, 0, 0, 0},
    {-1, 0, 0, 0}, {-1, 0, 0, 0}, {-1, 0, 0, 0}, {-1, 0, 0, 0}};
static int drum_next = 0;

/* Backing chord (pad): two voices that cross-fade over 40 ms when the chord changes. */
#define PAD_FADE 1764
static Voice pad_voice[2];
static int pad_cur = 0;

static pthread_mutex_t bass_lock = PTHREAD_MUTEX_INITIALIZER;
static AudioQueueRef bass_out = NULL;
static int bass_ready = 0;

static void mix_chunk(int16_t *out) {
    pthread_mutex_lock(&bass_lock);
    for (int i = 0; i < CHUNK; i++) {
        int32_t acc = 0;
        for (int v = 0; v < 2; v++) {
            Voice *vo = &bass_voice[v];
            if (vo->pos >= vo->n) continue;
            int32_t x = vo->buf[vo->pos++];
            if (vo->fade > 0) {
                x = x * vo->fade / FADE;
                if (--vo->fade == 0) vo->pos = vo->n;
            }
            acc += x;
        }
        for (int v = 0; v < 2; v++) {
            Voice *pv = &pad_voice[v];
            if (pv->pos >= pv->n) continue;
            int32_t x = pv->buf[pv->pos++];
            if (pv->fade > 0) {
                x = x * pv->fade / PAD_FADE;
                if (--pv->fade == 0) pv->pos = pv->n;
            }
            acc += x;
        }
        if (click_pos < click_n) acc += click_buf[click_pos++];
        for (int d = 0; d < DRUM_VOICES; d++) {
            DrumVoice *dv = &drum_voice[d];
            if (dv->kind < 0) continue;
            if (dv->pos >= drum_len[dv->kind]) { dv->kind = -1; continue; }
            int32_t x = (int32_t)drum_bank[dv->kind][dv->pos++] * dv->gain / 100;
            if (dv->fade > 0) {
                x = x * dv->fade / FADE;
                if (--dv->fade == 0) dv->kind = -1;
            }
            acc += x;
        }
        if (acc > 32767) acc = 32767;
        if (acc < -32768) acc = -32768;
        out[i] = (int16_t)acc;
    }
    pthread_mutex_unlock(&bass_lock);
}

/* The queue calls this on its own thread each time a buffer has played: refill and re-queue it. */
static void bass_pump(void *unused, AudioQueueRef q, AudioQueueBufferRef b) {
    (void)unused;
    mix_chunk((int16_t *)b->mAudioData);
    b->mAudioDataByteSize = CHUNK * sizeof(int16_t);
    AudioQueueEnqueueBuffer(q, b, 0, NULL);
}

static AudioStreamBasicDescription mono16(void) {
    AudioStreamBasicDescription f;
    memset(&f, 0, sizeof f);
    f.mSampleRate = BASS_RATE;
    f.mFormatID = kAudioFormatLinearPCM;
    f.mFormatFlags = kLinearPCMFormatFlagIsSignedInteger | kLinearPCMFormatFlagIsPacked;
    f.mBytesPerPacket = 2;
    f.mFramesPerPacket = 1;
    f.mBytesPerFrame = 2;
    f.mChannelsPerFrame = 1;
    f.mBitsPerChannel = 16;
    return f;
}

static int bass_open(void) {
    if (bass_ready) return 0;
    AudioStreamBasicDescription fmt = mono16();
    if (AudioQueueNewOutput(&fmt, bass_pump, NULL, NULL, NULL, 0, &bass_out) != noErr) {
        bass_out = NULL;
        return -1;
    }
    for (int k = 0; k < CHUNKS; k++) {
        AudioQueueBufferRef b;
        if (AudioQueueAllocateBuffer(bass_out, CHUNK * sizeof(int16_t), &b) != noErr) return -1;
        memset(b->mAudioData, 0, CHUNK * sizeof(int16_t));
        b->mAudioDataByteSize = CHUNK * sizeof(int16_t);
        AudioQueueEnqueueBuffer(bass_out, b, 0, NULL);
    }
    if (AudioQueueStart(bass_out, NULL) != noErr) return -1;
    bass_ready = 1;
    return 0;
}

/* Starts a bass note, fading out the one that is sounding. 0 on success, -1 without a device. */
int bass_audio_play(const int16_t *samples, size_t n) {
    if (bass_open() != 0) return -1;
    if (n > BASS_MAX_SAMPLES) n = BASS_MAX_SAMPLES;
    pthread_mutex_lock(&bass_lock);
    Voice *old = &bass_voice[bass_cur];
    if (old->pos < old->n && old->fade == 0) old->fade = FADE;
    bass_cur = 1 - bass_cur;
    Voice *nv = &bass_voice[bass_cur];
    memcpy(nv->buf, samples, n * sizeof(int16_t));
    nv->n = n;
    nv->pos = 0;
    nv->fade = 0;
    pthread_mutex_unlock(&bass_lock);
    return 0;
}

/* Starts a metronome tick over whatever the bass is playing. */
int bass_audio_click(const int16_t *samples, size_t n) {
    if (bass_open() != 0) return -1;
    if (n > CLICK_MAX_SAMPLES) n = CLICK_MAX_SAMPLES;
    pthread_mutex_lock(&bass_lock);
    memcpy(click_buf, samples, n * sizeof(int16_t));
    click_n = n;
    click_pos = 0;
    pthread_mutex_unlock(&bass_lock);
    return 0;
}

/* Fades out the bass and silences the tick. */
int bass_audio_stop(void) {
    if (!bass_ready) return 0;
    pthread_mutex_lock(&bass_lock);
    for (int v = 0; v < 2; v++) {
        Voice *vo = &bass_voice[v];
        if (vo->pos < vo->n && vo->fade == 0) vo->fade = FADE;
    }
    click_n = 0;
    click_pos = 0;
    for (int v = 0; v < 2; v++) {
        Voice *pv = &pad_voice[v];
        if (pv->pos < pv->n && pv->fade == 0) pv->fade = PAD_FADE;
    }
    for (int d = 0; d < DRUM_VOICES; d++) {
        if (drum_voice[d].kind >= 0 && drum_voice[d].fade == 0) drum_voice[d].fade = FADE;
    }
    pthread_mutex_unlock(&bass_lock);
    return 0;
}

/* Starts a backing chord under the bass, fading out the one that is sounding. */
int bass_audio_pad(const int16_t *samples, size_t n) {
    if (bass_open() != 0) return -1;
    if (n > BASS_MAX_SAMPLES) n = BASS_MAX_SAMPLES;
    pthread_mutex_lock(&bass_lock);
    Voice *old = &pad_voice[pad_cur];
    if (old->pos < old->n && old->fade == 0) old->fade = PAD_FADE;
    pad_cur = 1 - pad_cur;
    Voice *nv = &pad_voice[pad_cur];
    memcpy(nv->buf, samples, n * sizeof(int16_t));
    nv->n = n;
    nv->pos = 0;
    nv->fade = 0;
    pthread_mutex_unlock(&bass_lock);
    return 0;
}

/* Stores drum piece `kind` (0..7). 0 on success. */
int bass_audio_drum_load(int32_t kind, const int16_t *samples, size_t n) {
    if (kind < 0 || kind >= DRUM_KINDS) return -1;
    if (n > DRUM_MAX) n = DRUM_MAX;
    pthread_mutex_lock(&bass_lock);
    for (int d = 0; d < DRUM_VOICES; d++) {
        if (drum_voice[d].kind == kind) drum_voice[d].kind = -1;
    }
    memcpy(drum_bank[kind], samples, n * sizeof(int16_t));
    drum_len[kind] = n;
    drum_loaded |= 1 << kind;
    pthread_mutex_unlock(&bass_lock);
    return 0;
}

/* Bit mask of the drum pieces already stored. */
int bass_audio_drum_ready(void) {
    return drum_loaded;
}

/* Hits drum piece `kind` at `gain` percent (0..150). */
int bass_audio_drum(int32_t kind, int32_t gain) {
    if (kind < 0 || kind >= DRUM_KINDS || !(drum_loaded & (1 << kind))) return -1;
    if (bass_open() != 0) return -1;
    if (gain < 0) gain = 0;
    if (gain > 150) gain = 150;
    pthread_mutex_lock(&bass_lock);
    if (kind == DRUM_CLOSED_HAT) {
        for (int d = 0; d < DRUM_VOICES; d++) {
            if (drum_voice[d].kind == DRUM_OPEN_HAT && drum_voice[d].fade == 0) drum_voice[d].fade = FADE;
        }
    }
    DrumVoice *dv = &drum_voice[drum_next];
    drum_next = (drum_next + 1) % DRUM_VOICES;
    dv->kind = kind;
    dv->pos = 0;
    dv->gain = gain;
    dv->fade = 0;
    pthread_mutex_unlock(&bass_lock);
    return 0;
}

/* ---- Clock and date ---------------------------------------------------------------------- */
static int64_t now_us(void) {
    static mach_timebase_info_data_t tb = {0, 0};
    if (tb.denom == 0) mach_timebase_info(&tb);
    uint64_t t = mach_absolute_time();
    return (int64_t)(t / 1000 * tb.numer / tb.denom);
}

/* The app's clock in microseconds. */
int64_t bass_clock_us(void) {
    return now_us();
}

/* Today's date in local time, as days since 1 January 1970: for the practice log. */
int32_t bass_today(void) {
    time_t t = time(NULL);
    struct tm lt;
    localtime_r(&t, &lt);
    return (int32_t)(((int64_t)t + lt.tm_gmtoff) / 86400);
}

/* Which system the app runs on: 0 Windows, 1 macOS. Picks the help texts. */
int32_t bass_platform(void) {
    return 1;
}

/* ---- Microphone -------------------------------------------------------------------------
 * An input AudioQueue at 44.1 kHz mono 16-bit into a ring of the last MIC_RING samples.
 * The first time, macOS asks the user for permission to use the microphone. */
#define MIC_RING 16384
#define MIC_CHUNKS 8
#define MIC_MAX_DEVICES 16

static AudioQueueRef mic_in = NULL;
static int16_t mic_ring[MIC_RING];
static size_t mic_total = 0;      /* samples captured since start */
static volatile int mic_running = 0;
static pthread_mutex_t mic_lock = PTHREAD_MUTEX_INITIALIZER;
static int mic_device = -1;       /* index into the input device list; -1: the system default */

/* Note attacks: a fast envelope jumping over a slow one, stamped on the bass_clock_us clock. */
#define ONSETS 64
static int64_t onset_us[ONSETS];
static size_t onset_w = 0, onset_r = 0;
static float env_fast = 0, env_slow = 0;
static size_t since_onset = 0;
static int mic_peak = 0;          /* peak of the last buffer, 0..1000 */

static void find_onsets(const int16_t *x, size_t n, int64_t end_us) {
    const float fast_k = 0.0113f, slow_k = 0.00038f;   /* about 2 ms and 60 ms */
    int peak = 0;
    for (size_t i = 0; i < n; i++) {
        float a = (float)(x[i] < 0 ? -x[i] : x[i]) / 32768.0f;
        int p = (int)(a * 1000.0f);
        if (p > peak) peak = p;
        env_fast += (a - env_fast) * fast_k;
        env_slow += (a - env_slow) * slow_k;
        since_onset++;
        if (env_fast > env_slow * 2.5f + 0.008f && since_onset > BASS_RATE / 11) {
            since_onset = 0;
            onset_us[onset_w % ONSETS] = end_us - (int64_t)(n - i) * 1000000 / BASS_RATE;
            onset_w++;
            if (onset_w - onset_r > ONSETS) onset_r = onset_w - ONSETS;
        }
    }
    mic_peak = peak > 1000 ? 1000 : peak;
}

static void mic_pump(void *unused, AudioQueueRef q, AudioQueueBufferRef b, const AudioTimeStamp *ts,
                     UInt32 npk, const AudioStreamPacketDescription *pd) {
    (void)unused; (void)ts; (void)npk; (void)pd;
    if (!mic_running) return;
    const int16_t *x = (const int16_t *)b->mAudioData;
    size_t n = b->mAudioDataByteSize / sizeof(int16_t);
    int64_t end_us = now_us();
    pthread_mutex_lock(&mic_lock);
    find_onsets(x, n, end_us);
    for (size_t i = 0; i < n; i++) mic_ring[(mic_total + i) % MIC_RING] = x[i];
    mic_total += n;
    pthread_mutex_unlock(&mic_lock);
    AudioQueueEnqueueBuffer(q, b, 0, NULL);
}

/* The audio devices that have input channels, in the system's order. */
static int input_devices(AudioDeviceID *out, int max) {
    AudioObjectPropertyAddress a = {kAudioHardwarePropertyDevices, kAudioObjectPropertyScopeGlobal,
                                    kAudioObjectPropertyElementMain};
    UInt32 size = 0;
    if (AudioObjectGetPropertyDataSize(kAudioObjectSystemObject, &a, 0, NULL, &size) != noErr) return 0;
    int all = (int)(size / sizeof(AudioDeviceID));
    if (all > 64) all = 64;
    AudioDeviceID ids[64];
    size = (UInt32)(all * sizeof(AudioDeviceID));
    if (AudioObjectGetPropertyData(kAudioObjectSystemObject, &a, 0, NULL, &size, ids) != noErr) return 0;
    int k = 0;
    for (int i = 0; i < all && k < max; i++) {
        AudioObjectPropertyAddress s = {kAudioDevicePropertyStreams, kAudioObjectPropertyScopeInput,
                                        kAudioObjectPropertyElementMain};
        UInt32 ss = 0;
        if (AudioObjectGetPropertyDataSize(ids[i], &s, 0, NULL, &ss) == noErr && ss > 0) out[k++] = ids[i];
    }
    return k;
}

static CFStringRef device_string(AudioDeviceID id, AudioObjectPropertySelector sel) {
    AudioObjectPropertyAddress a = {sel, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain};
    CFStringRef s = NULL;
    UInt32 size = sizeof s;
    if (AudioObjectGetPropertyData(id, &a, 0, NULL, &size, &s) != noErr) return NULL;
    return s;
}

/* Copies a CFString as UTF-8 into out, keeping whole characters; returns the length in bytes. */
static int cf_utf8(CFStringRef s, uint8_t *out, size_t n) {
    char tmp[256];
    if (s == NULL || !CFStringGetCString(s, tmp, sizeof tmp, kCFStringEncodingUTF8)) return 0;
    size_t m = strlen(tmp);
    if (m > n) {
        m = n;
        while (m > 0 && ((unsigned char)tmp[m] & 0xC0) == 0x80) m--;
    }
    memcpy(out, tmp, m);
    return (int)m;
}

/* Opens the chosen microphone (or the default) and starts capturing. 0 on success, -1 without one. */
int bass_mic_start(void) {
    if (mic_running) return 0;
    AudioStreamBasicDescription fmt = mono16();
    if (AudioQueueNewInput(&fmt, mic_pump, NULL, NULL, NULL, 0, &mic_in) != noErr) {
        mic_in = NULL;
        return -1;
    }
    if (mic_device >= 0) {
        AudioDeviceID ids[MIC_MAX_DEVICES];
        int count = input_devices(ids, MIC_MAX_DEVICES);
        if (mic_device < count) {
            CFStringRef uid = device_string(ids[mic_device], kAudioDevicePropertyDeviceUID);
            if (uid) {
                AudioQueueSetProperty(mic_in, kAudioQueueProperty_CurrentDevice, &uid, sizeof uid);
                CFRelease(uid);
            }
        }
    }
    pthread_mutex_lock(&mic_lock);
    memset(mic_ring, 0, sizeof mic_ring);
    mic_total = 0;
    onset_r = onset_w;
    env_fast = env_slow = 0;
    mic_peak = 0;
    pthread_mutex_unlock(&mic_lock);
    for (int k = 0; k < MIC_CHUNKS; k++) {
        AudioQueueBufferRef b;
        if (AudioQueueAllocateBuffer(mic_in, CHUNK * sizeof(int16_t), &b) != noErr) break;
        AudioQueueEnqueueBuffer(mic_in, b, 0, NULL);
    }
    mic_running = 1;
    if (AudioQueueStart(mic_in, NULL) != noErr) {
        mic_running = 0;
        AudioQueueDispose(mic_in, true);
        mic_in = NULL;
        return -1;
    }
    return 0;
}

/* Stops capturing and closes the device. */
int bass_mic_stop(void) {
    if (!mic_running) return 0;
    mic_running = 0;
    AudioQueueStop(mic_in, true);
    AudioQueueDispose(mic_in, true);
    mic_in = NULL;
    return 0;
}

/* Copies the newest n captured samples (oldest first) into out. Returns how many samples have
 * been captured since start (capped to fit an int), or -1 when the microphone is off. */
int bass_mic_read(int16_t *out, size_t n) {
    if (!mic_running) return -1;
    if (n > MIC_RING) n = MIC_RING;
    pthread_mutex_lock(&mic_lock);
    size_t total = mic_total;
    for (size_t i = 0; i < n; i++) {
        out[i] = total + i >= n ? mic_ring[(total + i - n) % MIC_RING] : 0;
    }
    pthread_mutex_unlock(&mic_lock);
    return total > 0x7FFFFFFF ? 0x7FFFFFFF : (int)total;
}

/* Copies the note attacks heard since the last call (oldest first); returns how many. */
int bass_mic_onsets(int64_t *out, size_t n) {
    pthread_mutex_lock(&mic_lock);
    size_t k = 0;
    while (onset_r < onset_w && k < n) out[k++] = onset_us[onset_r++ % ONSETS];
    pthread_mutex_unlock(&mic_lock);
    return (int)k;
}

/* Peak input level of the last buffer, 0..1000 (0 with the microphone off). */
int bass_mic_level(void) {
    return mic_running ? mic_peak : 0;
}

/* Input devices: how many, and the name of one as UTF-8 (returns its length in bytes). */
int bass_mic_devices(void) {
    AudioDeviceID ids[MIC_MAX_DEVICES];
    return input_devices(ids, MIC_MAX_DEVICES);
}

int bass_mic_device_name(int32_t i, uint8_t *out, size_t n) {
    AudioDeviceID ids[MIC_MAX_DEVICES];
    int count = input_devices(ids, MIC_MAX_DEVICES);
    if (n == 0 || i < 0 || i >= count) return 0;
    CFStringRef s = device_string(ids[i], kAudioObjectPropertyName);
    int m = cf_utf8(s, out, n);
    if (s) CFRelease(s);
    return m;
}

/* Picks the input device (-1: the system default). Restarts the capture if it is running. */
int bass_mic_select(int32_t i) {
    int want = i < 0 ? -1 : (int)i;
    if (want == mic_device) return 0;
    mic_device = want;
    if (mic_running) {
        bass_mic_stop();
        return bass_mic_start();
    }
    return 0;
}

/* ---- MIDI input -------------------------------------------------------------------------
 * Note-ons from one MIDI source, stamped on the same microsecond clock as the microphone's
 * attacks. Each event packs time << 16 | velocity << 8 | note. */
#define MIDI_EVENTS 256

static MIDIClientRef midi_client = 0;
static MIDIPortRef midi_port = 0;
static MIDIEndpointRef midi_src = 0;
static pthread_mutex_t midi_lock = PTHREAD_MUTEX_INITIALIZER;
static int64_t midi_ev[MIDI_EVENTS];
static size_t midi_w = 0, midi_r = 0;

static void midi_cb(const MIDIPacketList *list, void *port_ref, void *src_ref) {
    (void)port_ref; (void)src_ref;
    const MIDIPacket *p = &list->packet[0];
    for (UInt32 k = 0; k < list->numPackets; k++) {
        for (UInt32 j = 0; j + 2 < (UInt32)p->length; j++) {
            int status = p->data[j] & 0xF0;
            if (status != 0x90) continue;
            int note = p->data[j + 1] & 0x7F, vel = p->data[j + 2] & 0x7F;
            if (vel == 0) continue;
            int64_t ev = (now_us() << 16) | ((int64_t)vel << 8) | note;
            pthread_mutex_lock(&midi_lock);
            midi_ev[midi_w % MIDI_EVENTS] = ev;
            midi_w++;
            if (midi_w - midi_r > MIDI_EVENTS) midi_r = midi_w - MIDI_EVENTS;
            pthread_mutex_unlock(&midi_lock);
            j += 2;
        }
        p = MIDIPacketNext(p);
    }
}

/* MIDI sources: how many, and the name of one as UTF-8 (returns its length in bytes). */
int bass_midi_devices(void) {
    return (int)MIDIGetNumberOfSources();
}

int bass_midi_device_name(int32_t i, uint8_t *out, size_t n) {
    if (n == 0 || i < 0 || (ItemCount)i >= MIDIGetNumberOfSources()) return 0;
    CFStringRef s = NULL;
    if (MIDIObjectGetStringProperty(MIDIGetSource((ItemCount)i), kMIDIPropertyDisplayName, &s) != noErr) return 0;
    int m = cf_utf8(s, out, n);
    if (s) CFRelease(s);
    return m;
}

/* Stops listening to the open MIDI source, if any. */
int bass_midi_close(void) {
    if (midi_src != 0 && midi_port != 0) MIDIPortDisconnectSource(midi_port, midi_src);
    midi_src = 0;
    return 0;
}

/* Opens MIDI source i and starts listening. 0 on success, -1 if it cannot be opened. */
int bass_midi_open(int32_t i) {
    bass_midi_close();
    if (i < 0 || (ItemCount)i >= MIDIGetNumberOfSources()) return -1;
    if (midi_client == 0 && MIDIClientCreate(CFSTR("Bajo Studio"), NULL, NULL, &midi_client) != noErr) return -1;
    if (midi_port == 0 && MIDIInputPortCreate(midi_client, CFSTR("in"), midi_cb, NULL, &midi_port) != noErr) return -1;
    MIDIEndpointRef src = MIDIGetSource((ItemCount)i);
    if (src == 0 || MIDIPortConnectSource(midi_port, src, NULL) != noErr) return -1;
    pthread_mutex_lock(&midi_lock);
    midi_r = midi_w;
    pthread_mutex_unlock(&midi_lock);
    midi_src = src;
    return 0;
}

/* Copies the note-ons received since the last call (oldest first); returns how many. */
int bass_midi_read(int64_t *out, size_t n) {
    pthread_mutex_lock(&midi_lock);
    size_t k = 0;
    while (midi_r < midi_w && k < n) out[k++] = midi_ev[midi_r++ % MIDI_EVENTS];
    pthread_mutex_unlock(&midi_lock);
    return (int)k;
}
