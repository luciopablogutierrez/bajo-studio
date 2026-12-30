# Cómo colaborar con Bajo Studio

Gracias por sumarte. Esta guía explica cómo preparar el entorno, cómo está organizado el código y qué revisar antes de mandar un cambio. Si algo no se entiende o falta, abrí un [issue](https://github.com/luciopablogutierrez/bajo-studio/issues): mejorar esta guía también es colaborar.

## Qué podés aportar

- Escalas, grooves o ejercicios de slap que falten.
- Mejoras del sonido: timbres, golpes de slap, el metrónomo.
- Mejoras de la interfaz, de los textos o de la accesibilidad.
- Reportes de errores, con los pasos para reproducirlos.
- Ideas de funciones nuevas. Para algo grande, abrí primero un issue y lo charlamos antes de que escribas el código.

## Preparar el entorno

Necesitás Windows 10 u 11 de 64 bits con:

- [Blood](https://github.com/anomalyco/blood) 0.0.26 o posterior.
- LLVM con `clang` (`winget install LLVM.LLVM`).
- Visual Studio Build Tools con "Desarrollo para el escritorio con C++" y el Windows SDK.

Después:

```powershell
git clone https://github.com/<tu-usuario>/bajo-studio.git
cd bajo-studio
powershell -ExecutionPolicy Bypass -File tools\build.ps1
.\bajo-studio.exe
```

`tools\build.ps1` compila con `blood build studio.main -o bajo-studio.exe` y después le incrusta el ícono con `tools\seticon.exe`. Si no te importa el ícono, alcanza con `blood build`.

Si nunca usaste Blood, `blood guide` resume la sintaxis, `blood guide std` lista la biblioteca estándar y `blood guide ui` explica la biblioteca de interfaz.

## El flujo de trabajo

1. Hacé un fork del repositorio y creá una rama con un nombre que diga qué hace: `escala-mayor-bebop`, `arreglo-cuenta-previa`, `groove-bossa`.
2. Hacé el cambio en commits chicos, cada uno con un mensaje que diga qué cambia y por qué.
3. Antes de mandarlo, corré los tres controles. Tienen que pasar sin errores ni warnings:
   ```powershell
   blood check
   blood test
   blood lint
   ```
4. Probá la app abierta. Si tocaste la interfaz, sacá una captura de cada modo afectado sin abrir la ventana:
   ```powershell
   .\bajo-studio.exe slap --headless-render captura.png --frames 3
   ```
   El primer argumento es el modo (`escalas`, `groove`, `walking`, `slap`, `oido` o `afinador`) y también podés pasar `4`, `5` o `6` para el bajo.
5. Abrí un pull request contra `master`. Contá qué cambiaste, cómo lo probaste y, si toca la interfaz, sumá las capturas.

Si no podés probar el sonido, decilo en el pull request. Así alguien más lo escucha antes de aceptarlo.

## Cómo está organizado el código

| Archivo | Qué hay |
|---|---|
| `theory.blood` | Notas, afinaciones, las escalas con sus familias, posiciones, patrones, grados y acordes. |
| `groove.blood` | Grooves, swing, subida de tempo y la estructura `Hit`, que es un golpe dentro del compás. |
| `progression.blood` | Progresiones de acordes y la nota de cada grado sobre cada acorde. |
| `slap.blood` | Ejercicios de slap, sus técnicas, consejos y tempos sugeridos. |
| `modal.blood` | Fórmula en tonos y semitonos, nota característica, nombres según la tonalidad, armonización y escala madre. |
| `walk.blood` | Formas de jazz, progresión propia y el generador de líneas de walking. |
| `drums.blood` | Batería: sonidos, patrones por estilo y el metrónomo de estudio. |
| `tab.blood` | La tablatura en texto. |
| `pitch.blood` | Detección de altura (YIN) para el afinador. |
| `timing.blood` | Análisis de tiempo: desvío respecto del pulso, estadísticas e historial. |
| `midi.blood` | Lectura de las notas MIDI. |
| `synth.blood` | El sintetizador: notas de bajo, golpes de slap y el clic del metrónomo. |
| `prefs.blood` | Lectura y guardado de preferencias en `%APPDATA%\BajoStudio`. |
| `main.blood` | El estado de la app, los mensajes, la interfaz (`draw`) y la reproducción (`on`). |
| `audio_win.c` | El mezclador de audio con waveOut, la captura del micrófono con waveIn, la entrada MIDI con midiIn y el ícono de la ventana. Es el único código en C de la app. |
| `tools/` | Compilación, empaquetado, el logo y el que incrusta el ícono. |

La lógica musical vive en archivos sin interfaz ni audio, y tiene sus tests al lado (`test "..." { ... }`). Si agregás lógica, agregá también el test que la prueba.

## Recetas

### Agregar una escala

Las escalas están en `theory.blood`, en tres listas paralelas: `SCALE_NAMES`, `SCALE_MASKS` y `SCALE_TIPS`. Para agregar una:

1. Agregala **al final** de las tres listas y subí el largo de cada una (`[str; 59]` pasa a `[str; 60]`). No reordenes las que ya existen: el número de cada escala se guarda en las preferencias y lo usan las progresiones.
2. La máscara tiene un bit por cada semitono que suena, contando desde la tónica: el bit 0 es la tónica, el 1 la b2, el 2 la 2, y así hasta el 11, que es la 7. Para calcularla:
   ```powershell
   (0,2,3,5,7,9,10 | ForEach-Object { [math]::Pow(2, $_) } | Measure-Object -Sum).Sum   # dórica: 1709
   ```
3. El consejo es una línea corta que dice cómo suena la escala o sobre qué acorde va.
4. Sumá el número de la escala a una familia en `family_scales`. El test "every scale has a mask, a tip and one family" verifica que esté en una sola.
5. Si tiene una nota que le da el color (la #4 de la lidia, la b2 de la frigia), sumala en `char_note` de `modal.blood`. Si es un modo de otra escala, ubicala en `mode_family` para que la app diga de dónde sale.
6. Revisá cómo se escriben sus grados (`scale_degrees`) y el nombre de su acorde (`chord_name`). Si sale mal, ajustá `degree_name`, `chord_third`, `chord_fifth` o `chord_seventh`, y sumá el caso al test "rare scales are named and spelled".

### Agregar un groove

En `groove.blood`, agregá el nombre a `GROOVE_NAMES` y su compás a `groove_hits`. Cada golpe es `hit(inicio, duración, grado)`, medido en semicorcheas (el compás tiene 16). Los grados son simbólicos (0 tónica, 1 tercera, 2 quinta, 3 séptima, 4 octava, 5 sexta, 6 cuarta, 7 sensible), así que el mismo groove sirve para cualquier escala y acorde.

### Agregar un ejercicio de slap

En `slap.blood`, cada categoría de `SLAP_CATEGORIES` tiene tres ejercicios (`SLAP_PER_CATEGORY`), del más fácil al más difícil. Un ejercicio nuevo necesita su nombre en `slap_names`, su compás en `slap_hits` y, si hace falta, el consejo en `slap_tip` y el tempo en `slap_bpm`. Los golpes se escriben con atajos: `th` pulgar, `po` pop, `gh` nota muerta, `ha` hammer-on, `pu` pull-off, `sl` slide, `up` pulgar hacia arriba y `lh` golpe de mano izquierda. `tied` hace que cada nota dure hasta el golpe siguiente.

Si agregás una categoría, ubicala también en uno de los tres grupos de `group_cats`.

## Convenciones

### Código

- Los comentarios y los nombres del código van en inglés, como en el resto del proyecto. Los textos que ve quien usa la app van en español.
- Mantené las funciones chicas y con un comentario `///` que diga qué devuelven.
- `blood lint` es estricto a propósito. Por ejemplo, no acepta un `catch` que se trague el error sin nombrarlo. No desactives una regla para que pase: si creés que la regla no aplica, explicalo en el pull request.

### Textos de la app

- Español de Argentina con voseo: "Tocá", "Elegí", "Buscala en el mástil".
- Frases cortas y concretas. Una indicación de cómo tocar entra en una línea.
- Notas en notación inglesa (C, D, Eb, F#) y grados como se escriben en armonía (1, b3, #4, b7).

### Interfaz

La interfaz sigue los principios de diseño de Windows (Fluent):

- Un solo color de acento, el ámbar, para lo que se puede tocar y lo que está elegido. El turquesa se reserva para "suena ahora". No sumes otros colores para botones.
- Tipografía en la escala de Windows: 20 para el título, 14 para el cuerpo y 12 para textos de apoyo.
- Esquinas de 4 en los controles y de 8 en las tarjetas.
- Los controles no cambian de lugar entre modos. Si algo no aplica a un modo, se oculta, pero lo demás no se mueve.
- La ventana mide 960 x 720 y la barra de transporte de abajo tiene que verse siempre.

## Reportar un error

Abrí un issue con:

- Qué hiciste, paso a paso.
- Qué esperabas que pasara y qué pasó.
- El modo, el bajo, la tónica y la escala que tenías elegidos.
- Tu versión de Windows y, si podés, una captura.

## Licencia

Bajo Studio usa la [licencia MIT](LICENSE). Al mandar un pull request aceptás que tu aporte se publique con esa misma licencia.
