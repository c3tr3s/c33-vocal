# Arquitectura de C33 Vocal

## Cadena de audio (`src/dsp/VocalChain.h`)
1. **PREAMP / CLEAN** — Entrada → Auto-leveler (RMS 250 ms → −18 dBFS, ±12 dB) → Tube (ADAA)
   → Domador de sala (180–350 Hz) y de aspereza (2,5–4,2 kHz), dinámicos y relativos al nivel de la voz.
2. **EQ COLOR** — Corte de graves 24 dB/oct → 10 bandas con Q proporcional (`Color.h`) + Iron
   → Presencia (3,5 kHz) y Aire (14 kHz) dinámicos: solo suben cuando hay voz.
3. **DYN** — Compresor FET (ratio/ataque/release) + compresión paralela → Opto (glue, 15/150 ms, 2,5:1)
   → De-esser → Tape → Puerta.
4. **FLAVOR** — Saturación / Teléfono con nivel automático, ancho estéreo solo-lado con `WidthVoices` (compatible mono).
5. **DOBLE** — Doblador de formantes (`Formant.h`, Signalsmith Stretch): dos voces L/R con detune, octava,
   formantes, filtros y retardo. Se procesa por bloques; la voz seca se retrasa lo mismo (46 ms de latencia, declarada).
6. **Auto nivel** de salida (±6 dB).
7. **SPACE** — Reverb FDN 8 líneas (Room/Plate/Hall/Espacial, amortiguamiento de Jot, low/high cut)
   + Delay al tempo con ping-pong y envío a la reverb; duck tipo sidechain con vuelta ajustable.
8. **SALIDA** — Mono opcional → ganancia → limitador con lookahead (1,5 ms, latencia declarada).

## Macros (`Macros.h`)
CLEAN, WARMTH, PUNCH, FORMANT, SPACE, DUCKING. Se aplican en `readParams()` sobre los parámetros del preset:
0.5 = preset tal cual (idéntico bit a bit), 0 = menos, 1 = más. Los presets de fábrica las devuelven a 0.5.

## Fuera de tiempo real
- **FX Studio** (`PreReverbRender.h`, `src/ui/Studio.*`): captura sincronizada con el playhead,
  pre-reverb por "girar → reverb → girar", alineada a tiempo de compás, WAV de 24 bits y arrastre a FL.

## Ficheros
| Ruta | Qué es |
| --- | --- |
| `src/dsp/Basics.h` | Biquad RBJ, suavizadores, envolventes, línea de retardo, TanhAA, AutoLevel (de efectos), log/exp rápidos |
| `src/dsp/Dynamics.h` | Compresor, de-esser, puerta, limitador |
| `src/dsp/Clean.h` | Auto-leveler y bandas dinámicas (sala, aspereza, presencia/aire) |
| `src/dsp/Color.h` | EQ de color de 10 bandas + Iron |
| `src/dsp/Space.h` | Reverb FDN, delay, voces de ancho (`WidthVoices`), fasor |
| `src/dsp/Formant.h` | Doblador de formantes (Signalsmith Stretch + linear, MIT, por FetchContent) |
| `src/dsp/Macros.h` | Las 6 macros |
| `src/dsp/Mapping.h` | Conversión parámetro → valor real (compartida por DSP e interfaz) |
| `src/dsp/Presets.h` | Presets de fábrica |
| `src/dsp/PreReverbRender.h` | Render offline de la pre-reverb |
| `src/PluginProcessor.*` | Parámetros APVTS, captura, escucha previa, medidores |
| `src/PresetManager.*`, `src/ui/PresetBar.*` | Presets de usuario (Documentos/C33 Vocal/Presets), A/B, marca de modificado |
| `src/ui/Scaler.h` | Ventana redimensionable 0.7x–1.6x con tamaño recordado |
| `src/PluginEditor.*`, `src/ui/*` | Interfaz: macros, cadena de 8 módulos (`ModuleId`), vistas, visuales, FX Studio |
| `tests/test_chain.cpp` | Pruebas offline del DSP |
| `tests/test_formant.cpp`, `tests/test_macros.cpp` | Pruebas del doblador y de las macros |
| `tests/render.cpp` | Procesa un RAW con un preset (por nombre) para demos |
| `tests/host_test.cpp` | Prueba del plugin completo + capturas de la interfaz |

## Ideas para más adelante
- Importar/exportar presets y categorías.
- Render offline también para throws de palabra concreta en FX Studio.
