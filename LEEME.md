# Luisonic FM VST3

Versión VST3 (64 bits) de **Luisonic FM** (`Luisonic_FM-v7-7.html`): caja de ritmos de síntesis FM estilo OPL3 con 6 instrumentos
(BD, SD, TOM, CH, OH, CYM), efectos por instrumento, secuenciador de 16 pasos con 16 patterns (A1–D4), presets y patches.
Se compila con GitHub igual que Titanwerk. Funciona en **Windows 10 1511 en adelante** y en **Ableton Live 10.1 o más nuevo**.

Se generan dos plugins del mismo código: **Luisonic FM** (salida estéreo) y **Luisonic FM Multi** (estéreo + 6 salidas individuales).

## Cómo compilarlo con GitHub (repositorio nuevo)

1. github.com → **New repository** → nombre `luisonic-fm` → **Create repository**.
2. **uploading an existing file** → arrastrá **todo el contenido** de esta carpeta (incluida `.github`).
   Si no aparece la pestaña **Actions** con el flujo, creá a mano `.github/workflows/build.yml` y pegá el contenido.
3. **Actions** → "Compilar VST3 (Windows 64-bit)" → **Run workflow** (10–15 min la primera vez).
4. Al terminar en verde bajá **LuisonicFM-VST3-win64** (y/o **LuisonicFM-Multi-VST3-win64**) de *Artifacts*.
5. Copiá la carpeta `Luisonic FM.vst3` a `C:\Program Files\Common Files\VST3\`.
6. Ableton: *Preferences → Plug-Ins* → **Use VST3 System Folders** y **Rescan**.

Si falla la compilación, copiá el error del paso en rojo y pegámelo.
El primer paso corre una prueba offline del motor (`tools/test_dsp.cpp`): sonido de los 6 instrumentos, los 60 presets de fábrica,
patches, secuenciador, biblioteca y One-Shot.

## Uso

- **MIDI** (como el HTML, cualquier canal): 36/35 = BD · 38/40/37 = SD · 41/43/45/47/48/50 = TOM · 42/44 = CH · 46 = OH · 49/51/55/57 = CYM.
  Notas **60 a 75** (C3–D#4 en Ableton) eligen el pattern A1…D4 (cambia al final del compás si está sonando).
- **Secuenciador**: sigue el play/stop y el tempo de Ableton. Con el host parado, **Run** usa el reloj propio con el número **BPM** del plugin.
  El **Swing** y el **Master** son parámetros automatizables. **Rec**: con el secuenciador andando, las notas MIDI y los pads se graban en el paso actual.
- **Pestañas**: tocar una pestaña o pad selecciona el instrumento (y suena si "Trigger al tocar" está activo). M / S = mute / solo.
- **Faders**: doble clic = valor por defecto. Todos son parámetros automatizables.
- **Diskette** de cada pestaña: exporta un **One-Shot** WAV (16 bit / 44100 Hz) del instrumento con sus efectos (como el HTML).
- **PRESETS** (por instrumento, 128 memorias): ◀ ▶ ▼ (lista) SAVE DEL, más los 10 botones rápidos. Guarda sintesis + volumen + paneo + toda la cadena de efectos con su ON/OFF.
- **PATCH** (128 memorias): kit completo de los 6 instrumentos **y sus patterns propios**. Los 7 patches y los 60 presets de fábrica del HTML vienen cargados
  (memorias 001–010 de cada instrumento y patches 001–007). Todos los patches de fábrica comparten el banco de patterns de fábrica.
- **EXPORT / IMPORT** (en la lista): guardan/cargan toda tu biblioteca en un archivo `.lfmlib`. La biblioteca vive en
  `%APPDATA%\LuisonicFM\library.lfmlib` y la comparten todas las instancias y los dos plugins; el proyecto de Live guarda además una copia.
- **Zoom**: caja arriba a la derecha (50–200 %), se guarda con el proyecto.
- **Multi**: en Ableton, en otro track de audio: *Audio From* → Luisonic FM Multi → la salida del instrumento. Un instrumento con salida propia sale **sin** master ni compresor master (sí con su volumen, paneo y efectos) y deja de sonar en el Main.

## Qué se quitó / cambió respecto al HTML

- **Quitado**: botón y opción **AUDIO-RENDER** (y su sincronía MIDI para render). El DAW ya renderiza.
- Quitado también lo que el DAW reemplaza: panel MIDI in/out y LEARN (usá la automatización del DAW), el slider de tempo propio (ahora número BPM + tempo del host).
- Tempo y swing ya **no se guardan por pattern**: el tempo es el del host (o el número BPM) y el swing es un parámetro global.
- Mute/solo también afectan a las notas MIDI (en el HTML solo al secuenciador).
- La reverb es una reverb algorítmica (FDN) en lugar de convolución con ruido: suena parecida, no idéntica. El compresor master imita el compresor por defecto de Web Audio (umbral −24 dB, ratio 12, rodilla 30 dB, compensación automática) sin su pre-retardo de 6 ms.

## Estructura

- `Source/Dsp.h` motor FM (operadores, formas de onda OPL3 con tablas limitadas en armónicos, feedback, ruido, compresor master). C++ puro.
- `Source/VoiceFx.h` efectos por instrumento (mismos que Titanwerk). `Source/Sequencer.h`, `Source/Library.h`, `Source/OneShot.h`.
- `Source/Factory.h` generado por `tools/gen_factory.py` desde el bloque FAC del HTML (`python tools/gen_factory.py Luisonic_FM-v7-7.html > Source/Factory.h`).
- `Source/PluginProcessor.*`, `Source/PluginEditor.*` parte JUCE. `Source/Logo.h` logo vectorizado del HTML.

## Licencia

Usa JUCE 7 (AGPLv3 / comercial). Si publicás el plugin como open source, tiene que ir con licencia compatible (AGPLv3).
