# C33 Vocal

Plugin VST3 para FL Studio que mezcla voces de trap desde un solo panel:
PREAMP · EQ · DYN · REVERB · DELAY · FLAVOR · SALIDA, con presets por rol.

## Cadena

Entrada → Tube → Corte de graves → Puerta → EQ (Lodo, Cuerpo, Presencia) → Compresor
→ De-esser → Tape → Aire → Flavor → Doblador → Reverb y Delay (con ducking)
→ Auto nivel → Mono opcional → Limitador → Salida

## Presets

Lead · Adlibs · Coros · C33 Sound · Teléfono · Limpio

## Compilación

GitHub Actions compila el VST3 de Windows en cada push a `main` y lo publica
en la release `latest` (`C33-Vocal-win64.zip`).

Pruebas del DSP en local: `g++ -std=c++17 -O2 -o test_chain tests/test_chain.cpp && ./test_chain`
