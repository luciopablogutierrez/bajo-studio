/* Mono 16-bit PCM output through the Windows waveOut API (winmm).
 * A small mixer runs on its own thread and streams short buffers to the device, so the
 * metronome tick and the bass sound together:
 *   - bass voice: one note at a time; a new note cuts the old one with a 4 ms fade, like a bass line.
 *   - click voice: the metronome tick, mixed on top.
 * The samples are synthesized in Blood (synth.blood); C only mixes them and hands them to the device. */
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>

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

static HWAVEOUT bass_out = NULL;
static HANDLE bass_event = NULL;
static WAVEHDR bass_hdr[CHUNKS];
static int16_t bass_chunk[CHUNKS][CHUNK];
static CRITICAL_SECTION bass_lock;
/* Backing chord (pad): two voices that cross-fade over 40 ms when the chord changes. */
#define PAD_FADE 1764
static Voice pad_voice[2];
static int pad_cur = 0;

static int bass_ready = 0;

static void mix_chunk(int16_t *out) {
    EnterCriticalSection(&bass_lock);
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
    LeaveCriticalSection(&bass_lock);
}

static DWORD WINAPI bass_pump(LPVOID unused) {
    (void)unused;
    for (;;) {
        WaitForSingleObject(bass_event, 50);
        for (int k = 0; k < CHUNKS; k++) {
            if (bass_hdr[k].dwFlags & WHDR_DONE) {
                mix_chunk(bass_chunk[k]);
                bass_hdr[k].dwFlags &= ~WHDR_DONE;
                waveOutWrite(bass_out, &bass_hdr[k], sizeof bass_hdr[k]);
            }
        }
    }
    return 0;
}

static int bass_open(void) {
    if (bass_ready) return 0;
    InitializeCriticalSection(&bass_lock);
    bass_event = CreateEventW(NULL, FALSE, FALSE, NULL);
    if (bass_event == NULL) return -1;
    WAVEFORMATEX fmt;
    memset(&fmt, 0, sizeof fmt);
    fmt.wFormatTag = WAVE_FORMAT_PCM;
    fmt.nChannels = 1;
    fmt.nSamplesPerSec = BASS_RATE;
    fmt.wBitsPerSample = 16;
    fmt.nBlockAlign = 2;
    fmt.nAvgBytesPerSec = BASS_RATE * 2;
    if (waveOutOpen(&bass_out, WAVE_MAPPER, &fmt, (DWORD_PTR)bass_event, 0, CALLBACK_EVENT) != MMSYSERR_NOERROR) {
        bass_out = NULL;
        return -1;
    }
    for (int k = 0; k < CHUNKS; k++) {
        memset(&bass_hdr[k], 0, sizeof bass_hdr[k]);
        memset(bass_chunk[k], 0, sizeof bass_chunk[k]);
        bass_hdr[k].lpData = (LPSTR)bass_chunk[k];
        bass_hdr[k].dwBufferLength = CHUNK * sizeof(int16_t);
        waveOutPrepareHeader(bass_out, &bass_hdr[k], sizeof bass_hdr[k]);
        waveOutWrite(bass_out, &bass_hdr[k], sizeof bass_hdr[k]);
    }
    HANDLE th = CreateThread(NULL, 0, bass_pump, NULL, 0, NULL);
    if (th == NULL) return -1;
    SetThreadPriority(th, THREAD_PRIORITY_TIME_CRITICAL);
    CloseHandle(th);
    bass_ready = 1;
    return 0;
}

/* Starts a bass note, fading out the one that is sounding. 0 on success, -1 without a device. */
int bass_audio_play(const int16_t *samples, size_t n) {
    if (bass_open() != 0) return -1;
    if (n > BASS_MAX_SAMPLES) n = BASS_MAX_SAMPLES;
    EnterCriticalSection(&bass_lock);
    Voice *old = &bass_voice[bass_cur];
    if (old->pos < old->n && old->fade == 0) old->fade = FADE;
    bass_cur = 1 - bass_cur;
    Voice *nv = &bass_voice[bass_cur];
    memcpy(nv->buf, samples, n * sizeof(int16_t));
    nv->n = n;
    nv->pos = 0;
    nv->fade = 0;
    LeaveCriticalSection(&bass_lock);
    return 0;
}

/* Starts a metronome tick over whatever the bass is playing. */
int bass_audio_click(const int16_t *samples, size_t n) {
    if (bass_open() != 0) return -1;
    if (n > CLICK_MAX_SAMPLES) n = CLICK_MAX_SAMPLES;
    EnterCriticalSection(&bass_lock);
    memcpy(click_buf, samples, n * sizeof(int16_t));
    click_n = n;
    click_pos = 0;
    LeaveCriticalSection(&bass_lock);
    return 0;
}

/* Fades out the bass and silences the tick. */
int bass_audio_stop(void) {
    if (!bass_ready) return 0;
    EnterCriticalSection(&bass_lock);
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
    LeaveCriticalSection(&bass_lock);
    return 0;
}

/* Starts a backing chord under the bass, fading out the one that is sounding. */
int bass_audio_pad(const int16_t *samples, size_t n) {
    if (bass_open() != 0) return -1;
    if (n > BASS_MAX_SAMPLES) n = BASS_MAX_SAMPLES;
    EnterCriticalSection(&bass_lock);
    Voice *old = &pad_voice[pad_cur];
    if (old->pos < old->n && old->fade == 0) old->fade = PAD_FADE;
    pad_cur = 1 - pad_cur;
    Voice *nv = &pad_voice[pad_cur];
    memcpy(nv->buf, samples, n * sizeof(int16_t));
    nv->n = n;
    nv->pos = 0;
    nv->fade = 0;
    LeaveCriticalSection(&bass_lock);
    return 0;
}

/* Stores drum piece `kind` (0..7). 0 on success. */
int bass_audio_drum_load(int32_t kind, const int16_t *samples, size_t n) {
    if (kind < 0 || kind >= DRUM_KINDS) return -1;
    if (n > DRUM_MAX) n = DRUM_MAX;
    if (bass_ready) EnterCriticalSection(&bass_lock);
    for (int d = 0; d < DRUM_VOICES; d++) {
        if (drum_voice[d].kind == kind) drum_voice[d].kind = -1;
    }
    memcpy(drum_bank[kind], samples, n * sizeof(int16_t));
    drum_len[kind] = n;
    drum_loaded |= 1 << kind;
    if (bass_ready) LeaveCriticalSection(&bass_lock);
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
    EnterCriticalSection(&bass_lock);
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
    LeaveCriticalSection(&bass_lock);
    return 0;
}

/* ---- Microphone -------------------------------------------------------------------------
 * waveIn at 44.1 kHz mono 16-bit into a ring of the last MIC_RING samples. A thread re-queues
 * each 10 ms buffer as it fills; Blood copies the newest samples with bass_mic_read. */
#define MIC_RING 16384
#define MIC_CHUNKS 8

static HWAVEIN mic_in = NULL;
static HANDLE mic_event = NULL;
static WAVEHDR mic_hdr[MIC_CHUNKS];
static int16_t mic_chunk[MIC_CHUNKS][CHUNK];
static int16_t mic_ring[MIC_RING];
static size_t mic_total = 0;      /* samples captured since start */
static volatile LONG mic_running = 0;
static CRITICAL_SECTION mic_lock;
static int mic_lock_ready = 0;
static UINT mic_device = WAVE_MAPPER;

/* Note attacks: a fast envelope jumping over a slow one. Each onset is stamped on the
 * QueryPerformanceCounter clock (microseconds), like bass_clock_us, so Blood can compare it
 * with the time it started each beat. */
#define ONSETS 64
static int64_t onset_us[ONSETS];
static size_t onset_w = 0, onset_r = 0;
static float env_fast = 0, env_slow = 0;
static size_t since_onset = 0;
static int mic_peak = 0;          /* peak of the last buffer, 0..1000 */

static int64_t now_us(void) {
    static LARGE_INTEGER freq = {0};
    if (freq.QuadPart == 0) QueryPerformanceFrequency(&freq);
    LARGE_INTEGER c;
    QueryPerformanceCounter(&c);
    return (int64_t)(c.QuadPart / freq.QuadPart) * 1000000 + (int64_t)(c.QuadPart % freq.QuadPart) * 1000000 / freq.QuadPart;
}

/* The app's clock in microseconds. */
int64_t bass_clock_us(void) {
    return now_us();
}

/* Today's date in local time, as days since 1 January 1970: for the practice log. */
int32_t bass_today(void) {
    SYSTEMTIME st;
    FILETIME ft;
    ULARGE_INTEGER u;
    GetLocalTime(&st);
    SystemTimeToFileTime(&st, &ft);
    u.LowPart = ft.dwLowDateTime;
    u.HighPart = ft.dwHighDateTime;
    return (int32_t)((u.QuadPart / 10000000ULL - 11644473600ULL) / 86400ULL);
}

/* Which system the app runs on: 0 Windows, 1 macOS. Picks the help texts. */
int32_t bass_platform(void) {
    return 0;
}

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
static DWORD WINAPI mic_pump(LPVOID unused) {
    (void)unused;
    while (mic_running) {
        WaitForSingleObject(mic_event, 50);
        for (int k = 0; k < MIC_CHUNKS && mic_running; k++) {
            if (mic_hdr[k].dwFlags & WHDR_DONE) {
                size_t n = mic_hdr[k].dwBytesRecorded / sizeof(int16_t);
                int64_t end_us = now_us();
                EnterCriticalSection(&mic_lock);
                find_onsets(mic_chunk[k], n, end_us);
                for (size_t i = 0; i < n; i++) {
                    mic_ring[(mic_total + i) % MIC_RING] = mic_chunk[k][i];
                }
                mic_total += n;
                LeaveCriticalSection(&mic_lock);
                mic_hdr[k].dwFlags &= ~WHDR_DONE;
                waveInAddBuffer(mic_in, &mic_hdr[k], sizeof mic_hdr[k]);
            }
        }
    }
    return 0;
}

/* Opens the default microphone and starts capturing. 0 on success, -1 without a device. */
int bass_mic_start(void) {
    if (mic_running) return 0;
    if (!mic_lock_ready) {
        InitializeCriticalSection(&mic_lock);
        mic_lock_ready = 1;
    }
    if (mic_event == NULL) mic_event = CreateEventW(NULL, FALSE, FALSE, NULL);
    if (mic_event == NULL) return -1;
    WAVEFORMATEX fmt;
    memset(&fmt, 0, sizeof fmt);
    fmt.wFormatTag = WAVE_FORMAT_PCM;
    fmt.nChannels = 1;
    fmt.nSamplesPerSec = BASS_RATE;
    fmt.wBitsPerSample = 16;
    fmt.nBlockAlign = 2;
    fmt.nAvgBytesPerSec = BASS_RATE * 2;
    if (waveInOpen(&mic_in, mic_device, &fmt, (DWORD_PTR)mic_event, 0, CALLBACK_EVENT) != MMSYSERR_NOERROR) {
        mic_in = NULL;
        return -1;
    }
    EnterCriticalSection(&mic_lock);
    memset(mic_ring, 0, sizeof mic_ring);
    mic_total = 0;
    onset_r = onset_w;
    env_fast = env_slow = 0;
    mic_peak = 0;
    LeaveCriticalSection(&mic_lock);
    for (int k = 0; k < MIC_CHUNKS; k++) {
        memset(&mic_hdr[k], 0, sizeof mic_hdr[k]);
        mic_hdr[k].lpData = (LPSTR)mic_chunk[k];
        mic_hdr[k].dwBufferLength = CHUNK * sizeof(int16_t);
        waveInPrepareHeader(mic_in, &mic_hdr[k], sizeof mic_hdr[k]);
        waveInAddBuffer(mic_in, &mic_hdr[k], sizeof mic_hdr[k]);
    }
    mic_running = 1;
    HANDLE th = CreateThread(NULL, 0, mic_pump, NULL, 0, NULL);
    if (th == NULL) {
        mic_running = 0;
        waveInClose(mic_in);
        mic_in = NULL;
        return -1;
    }
    CloseHandle(th);
    waveInStart(mic_in);
    return 0;
}

/* Stops capturing and closes the device. */
int bass_mic_stop(void) {
    if (!mic_running) return 0;
    mic_running = 0;
    SetEvent(mic_event);
    Sleep(60);                    /* let the pump thread leave its loop */
    waveInReset(mic_in);
    for (int k = 0; k < MIC_CHUNKS; k++) waveInUnprepareHeader(mic_in, &mic_hdr[k], sizeof mic_hdr[k]);
    waveInClose(mic_in);
    mic_in = NULL;
    return 0;
}

/* Copies the newest n captured samples (oldest first) into out. Returns how many samples have
 * been captured since start (capped to fit an int), or -1 when the microphone is off. */
int bass_mic_read(int16_t *out, size_t n) {
    if (!mic_running) return -1;
    if (n > MIC_RING) n = MIC_RING;
    EnterCriticalSection(&mic_lock);
    size_t total = mic_total;
    for (size_t i = 0; i < n; i++) {
        out[i] = total + i >= n ? mic_ring[(total + i - n) % MIC_RING] : 0;
    }
    LeaveCriticalSection(&mic_lock);
    return total > 0x7FFFFFFF ? 0x7FFFFFFF : (int)total;
}

/* Copies the note attacks heard since the last call (oldest first); returns how many. */
int bass_mic_onsets(int64_t *out, size_t n) {
    if (!mic_lock_ready) return 0;
    EnterCriticalSection(&mic_lock);
    size_t k = 0;
    while (onset_r < onset_w && k < n) out[k++] = onset_us[onset_r++ % ONSETS];
    LeaveCriticalSection(&mic_lock);
    return (int)k;
}

/* Peak input level of the last buffer, 0..1000 (0 with the microphone off). */
int bass_mic_level(void) {
    return mic_running ? mic_peak : 0;
}

/* Input devices: how many, and the name of one as UTF-8 (returns its length in bytes). */
int bass_mic_devices(void) {
    return (int)waveInGetNumDevs();
}

int bass_mic_device_name(int32_t i, uint8_t *out, size_t n) {
    WAVEINCAPSW caps;
    if (n == 0 || waveInGetDevCapsW((UINT)i, &caps, sizeof caps) != MMSYSERR_NOERROR) return 0;
    char tmp[160];
    int len = WideCharToMultiByte(CP_UTF8, 0, caps.szPname, -1, tmp, (int)sizeof tmp, NULL, NULL);
    if (len <= 1) return 0;
    size_t m = (size_t)(len - 1);
    if (m > n) {
        m = n;
        while (m > 0 && ((unsigned char)tmp[m] & 0xC0) == 0x80) m--;   /* keep whole characters */
    }
    memcpy(out, tmp, m);
    return (int)m;
}

/* Picks the input device (-1: the Windows default). Restarts the capture if it is running. */
int bass_mic_select(int32_t i) {
    UINT want = i < 0 ? WAVE_MAPPER : (UINT)i;
    if (want == mic_device) return 0;
    mic_device = want;
    if (mic_running) {
        bass_mic_stop();
        return bass_mic_start();
    }
    return 0;
}

/* ---- MIDI input -------------------------------------------------------------------------
 * Note-ons from one MIDI input device, stamped on the same microsecond clock as the
 * microphone's attacks. Each event packs time << 16 | velocity << 8 | note. */
#define MIDI_EVENTS 256

static HMIDIIN midi_in = NULL;
static CRITICAL_SECTION midi_lock;
static int midi_lock_ready = 0;
static int64_t midi_ev[MIDI_EVENTS];
static size_t midi_w = 0, midi_r = 0;

static void CALLBACK midi_cb(HMIDIIN h, UINT msg, DWORD_PTR inst, DWORD_PTR p1, DWORD_PTR p2) {
    (void)h; (void)inst; (void)p2;
    if (msg != MIM_DATA) return;
    DWORD m = (DWORD)p1;
    int status = m & 0xF0, note = (m >> 8) & 0x7F, vel = (m >> 16) & 0x7F;
    if (status != 0x90 || vel == 0) return;
    int64_t ev = (now_us() << 16) | ((int64_t)vel << 8) | note;
    EnterCriticalSection(&midi_lock);
    midi_ev[midi_w % MIDI_EVENTS] = ev;
    midi_w++;
    if (midi_w - midi_r > MIDI_EVENTS) midi_r = midi_w - MIDI_EVENTS;
    LeaveCriticalSection(&midi_lock);
}

/* MIDI input devices: how many, and the name of one as UTF-8 (returns its length in bytes). */
int bass_midi_devices(void) {
    return (int)midiInGetNumDevs();
}

int bass_midi_device_name(int32_t i, uint8_t *out, size_t n) {
    MIDIINCAPSW caps;
    if (n == 0 || midiInGetDevCapsW((UINT)i, &caps, sizeof caps) != MMSYSERR_NOERROR) return 0;
    char tmp[160];
    int len = WideCharToMultiByte(CP_UTF8, 0, caps.szPname, -1, tmp, (int)sizeof tmp, NULL, NULL);
    if (len <= 1) return 0;
    size_t m = (size_t)(len - 1);
    if (m > n) {
        m = n;
        while (m > 0 && ((unsigned char)tmp[m] & 0xC0) == 0x80) m--;
    }
    memcpy(out, tmp, m);
    return (int)m;
}

/* Closes the open MIDI input, if any. */
int bass_midi_close(void) {
    if (midi_in == NULL) return 0;
    midiInStop(midi_in);
    midiInReset(midi_in);
    midiInClose(midi_in);
    midi_in = NULL;
    return 0;
}

/* Opens MIDI input device i and starts listening. 0 on success, -1 if it cannot be opened. */
int bass_midi_open(int32_t i) {
    bass_midi_close();
    if (!midi_lock_ready) {
        InitializeCriticalSection(&midi_lock);
        midi_lock_ready = 1;
    }
    if (midiInOpen(&midi_in, (UINT)i, (DWORD_PTR)midi_cb, 0, CALLBACK_FUNCTION) != MMSYSERR_NOERROR) {
        midi_in = NULL;
        return -1;
    }
    EnterCriticalSection(&midi_lock);
    midi_r = midi_w;
    LeaveCriticalSection(&midi_lock);
    midiInStart(midi_in);
    return 0;
}

/* Copies the note-ons received since the last call (oldest first); returns how many. */
int bass_midi_read(int64_t *out, size_t n) {
    if (!midi_lock_ready) return 0;
    EnterCriticalSection(&midi_lock);
    size_t k = 0;
    while (midi_r < midi_w && k < n) out[k++] = midi_ev[midi_r++ % MIDI_EVENTS];
    LeaveCriticalSection(&midi_lock);
    return (int)k;
}

/* ---- Window icon ------------------------------------------------------------------------
 * pkg/ui opens the window with the stock icon. At startup a short-lived thread waits for this
 * process's "Bajo Studio" window and gives it the logo from the executable's resources
 * (tools\seticon.exe writes them after the build), or a simple drawn tile if they are missing. */
static float icon_cov_rect(float x, float y, float x0, float y0, float x1, float y1, float r) {
    /* 1 inside a rounded rectangle, 0 outside. */
    float cx = x < x0 + r ? x0 + r : (x > x1 - r ? x1 - r : x);
    float cy = y < y0 + r ? y0 + r : (y > y1 - r ? y1 - r : y);
    float dx = x - cx, dy = y - cy;
    return (x >= x0 && x <= x1 && y >= y0 && y <= y1 && dx * dx + dy * dy <= r * r) ? 1.0f : 0.0f;
}

static HICON icon_make(int size) {
    BITMAPV5HEADER bi;
    memset(&bi, 0, sizeof bi);
    bi.bV5Size = sizeof bi;
    bi.bV5Width = size;
    bi.bV5Height = -size;
    bi.bV5Planes = 1;
    bi.bV5BitCount = 32;
    bi.bV5Compression = BI_BITFIELDS;
    bi.bV5RedMask = 0x00FF0000;
    bi.bV5GreenMask = 0x0000FF00;
    bi.bV5BlueMask = 0x000000FF;
    bi.bV5AlphaMask = 0xFF000000;
    void *bits = NULL;
    HDC dc = GetDC(NULL);
    HBITMAP color = CreateDIBSection(dc, (BITMAPINFO *)&bi, DIB_RGB_COLORS, &bits, NULL, 0);
    ReleaseDC(NULL, dc);
    if (!color || !bits) return NULL;
    uint32_t *px = (uint32_t *)bits;
    float s = (float)size;
    for (int y = 0; y < size; y++) {
        for (int x = 0; x < size; x++) {
            float a = 0, r = 0, g = 0, b = 0;
            for (int sy = 0; sy < 4; sy++) {
                for (int sx = 0; sx < 4; sx++) {
                    float fx = (x + (sx + 0.5f) / 4.0f) / s, fy = (y + (sy + 0.5f) / 4.0f) / s;
                    if (icon_cov_rect(fx, fy, 0.03f, 0.03f, 0.97f, 0.97f, 0.22f) == 0.0f) continue;
                    /* Tile: amber. Strings: dark lines. Note: dark dot on the second string. */
                    float cr = 240, cg = 164, cb = 48;
                    for (int k = 0; k < 4; k++) {
                        float ly = 0.24f + k * 0.173f;
                        float half = 0.025f + k * 0.008f;
                        if (fy > ly - half && fy < ly + half && fx > 0.14f) { cr = 40; cg = 28; cb = 20; }
                    }
                    if (fx > 0.14f && fx < 0.21f && fy > 0.14f && fy < 0.86f) { cr = 252; cg = 236; cb = 204; }
                    float dx = fx - 0.62f, dy = fy - 0.413f;
                    if (dx * dx + dy * dy < 0.115f * 0.115f) { cr = 28; cg = 22; cb = 18; }
                    a += 1; r += cr; g += cg; b += cb;
                }
            }
            if (a == 0) { px[y * size + x] = 0; continue; }
            float al = a / 16.0f;
            uint32_t A = (uint32_t)(al * 255.0f + 0.5f);
            uint32_t R = (uint32_t)(r / a * al), G = (uint32_t)(g / a * al), B = (uint32_t)(b / a * al);
            px[y * size + x] = (A << 24) | (R << 16) | (G << 8) | B; /* premultiplied */
        }
    }
    HBITMAP mask = CreateBitmap(size, size, 1, 1, NULL);
    ICONINFO ii;
    memset(&ii, 0, sizeof ii);
    ii.fIcon = TRUE;
    ii.hbmColor = color;
    ii.hbmMask = mask;
    HICON icon = CreateIconIndirect(&ii);
    DeleteObject(color);
    DeleteObject(mask);
    return icon;
}

static BOOL CALLBACK icon_find(HWND w, LPARAM out) {
    DWORD pid = 0;
    GetWindowThreadProcessId(w, &pid);
    if (pid != GetCurrentProcessId() || !IsWindowVisible(w)) return TRUE;
    char title[64];
    if (GetWindowTextA(w, title, sizeof title) > 0 && strcmp(title, "Bajo Studio") == 0) {
        *(HWND *)out = w;
        return FALSE;
    }
    return TRUE;
}

static DWORD WINAPI icon_thread(LPVOID arg) {
    (void)arg;
    for (int tries = 0; tries < 150; tries++) {
        HWND w = NULL;
        EnumWindows(icon_find, (LPARAM)&w);
        if (w) {
            /* The icon tools\seticon.exe put in the executable; the drawn one if it is missing. */
            HINSTANCE self = GetModuleHandleW(NULL);
            int cb = GetSystemMetrics(SM_CXICON), cs = GetSystemMetrics(SM_CXSMICON);
            HICON big = (HICON)LoadImageW(self, MAKEINTRESOURCEW(1), IMAGE_ICON, cb, cb, 0);
            HICON small = (HICON)LoadImageW(self, MAKEINTRESOURCEW(1), IMAGE_ICON, cs, cs, 0);
            if (!big) big = icon_make(cb);
            if (!small) small = icon_make(cs);
            if (big) SendMessageW(w, WM_SETICON, ICON_BIG, (LPARAM)big);
            if (small) SendMessageW(w, WM_SETICON, ICON_SMALL, (LPARAM)small);
            return 0;
        }
        Sleep(100);
    }
    return 0;
}

__attribute__((constructor)) static void icon_start(void) {
    HANDLE t = CreateThread(NULL, 0, icon_thread, NULL, 0, NULL);
    if (t) CloseHandle(t);
}
