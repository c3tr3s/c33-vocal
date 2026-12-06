# C33 Vocal — reglas para trabajar en este repo

Plugin VST3 (JUCE 9, C++17, CMake) para mezclar voces de trap/rap en FL Studio. Usuario: C33.
Él prueba como usuario y da feedback; no revisa código. Responder en español.

## Tiempo real (obligatorio)
- En `processBlock()` y en todo lo que llama `VocalChain::process()`: nada de `new`, `malloc`,
  `std::vector::resize/assign/push_back`, `std::mutex`, ficheros, logs ni llamadas al sistema.
- Toda la memoria se reserva en `prepare()` / `prepareToPlay()`. Lo pesado (IRs, renders) fuera del audio.
- Ganancias y mezclas con suavizado (`GainRamp`, `BlockSmoother`); coeficientes por bloque.
- Comunicación audio → interfaz solo con `std::atomic` (medidores, `AudioTap`, estado de captura).

## Arquitectura
Ver `ARCHITECTURE.md`. El DSP vive en `src/dsp/` (header-only, sin JUCE) y se prueba offline.
La interfaz y el wrapper JUCE están en `src/` y `src/ui/`.

## Flujo de trabajo
1. Cambiar DSP → `INC="-I/home/claude/deps/signalsmith-stretch/include -I/home/claude/deps/linear/include"` y
   `g++ -std=c++17 -O2 $INC -o build-test/test_chain tests/test_chain.cpp && ./build-test/test_chain` (también test_formant y test_macros; deben decir TODO OK).
   Configurar Linux: `cmake -B build-linux -DJUCE_DIR=/home/claude/deps/JUCE -DSTRETCH_DIR=/home/claude/deps/signalsmith-stretch -DLINEAR_DIR=/home/claude/deps/linear -DC33_BUILD_HOST_TEST=ON`.
2. Compilar en Linux para comprobar la interfaz: `cmake --build build-linux --target c33_host_test` y ejecutar
   `build-linux/c33_host_test_artefacts/Release/c33_host_test build-linux/shots` (genera capturas PNG de cada vista).
3. Push a `main` → GitHub Actions compila el VST3 de Windows, pasa pluginval y publica la release `latest`.
4. Entregar: descargar la release y copiar `C33 Vocal.vst3` a la carpeta del proyecto del usuario.

## Producto
- No competir con su cadena (Waves Tune, RVox, CLA, Pro-Q, Pro-DS, Fresh Air): aportar color, control
  de sala/aspereza, compresión paralela, espacio estilo ROA y FX renderizados que se arrastran a FL.
- Los efectos de canción (pre-reverb) se renderizan en FX Studio, nunca en directo sobre toda la pista.
- Interfaz: un módulo grande cada vez, colores por módulo, un visual que explique cada uno, tooltips en español.
