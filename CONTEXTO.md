# FIR (antes PhaseLock): contexto para desarrollo

FIR es un plugin contenedor. El nombre visible es FIR: `PRODUCT_NAME`, `FIR.vst3`, `FIRScanner` y la carpeta de ajustes `%APPDATA%\FIR`. La carpeta, las clases y los targets de CMake siguen llamándose PhaseLock.

**Controlled Folder Access** de Windows bloquea a los programas desconocidos (bash, `sed`, `cat >>`, los .exe recién compilados) que escriben en Documentos, y estos fallan en silencio. Usa las herramientas Edit/Write, o genera los archivos en otra carpeta y cópialos con `Copy-Item` de PowerShell.

Le pone a su plugin hijo un filtro FIR delante para anular la distorsión de fase que el hijo introduce con el mix al 0 %. Uso, resultados y limitaciones: [README.md](README.md).

## Estado (2026-12-05)

- Las 6 fases están implementadas y el VST3 compila sin warnings.
- `dsp_test` pasa.
- `phaselock_real` está validado con OTT, Free Clip 2, kHs 3-Band EQ, Pro-MB, Pro-L 2, Pro-Q 3, Saturn 2 y kHs Gain.
- **Falta por probar a mano:**
  - la UI dentro de un DAW;
  - el PDC a la muestra en Reaper o Ableton (pista con FIR contra pista dry, invertida);
  - macOS y AU.

## Archivos

- [prototype/phaselock_proto.py](prototype/phaselock_proto.py): fase 1, valida la matemática en numpy.
- [src/Dsp.h](src/Dsp.h): DSP sin JUCE (FFT, barrido Farina, deconvolución, `designFir`, métricas, LUFS y curvas de fase). Su test es [tests/dsp_test.cpp](tests/dsp_test.cpp).
- [src/Measure.h](src/Measure.h): `Worker`, el hilo que trabaja sobre la "probe". La probe es una segunda instancia del hijo, con su mismo estado y el mix a 0.
  - Learn: mide la IR por canal (2 pasadas a −18 dBFS y 1 a −30), la latencia, la linealidad y la fuga.
  - Analyze: diseña el FIR, mide la ganancia con ruido rosa y cuadrada, y genera los datos de verificación.
- [src/Plugin.cpp](src/Plugin.cpp): host compartido (formatos, lista y escáner fuera de proceso) y procesador. Al final incluye `Ui.h`.
- [src/Ui.h](src/Ui.h): el editor.
  - `Browser` fijo a la izquierda (`sideW`) en las dos pestañas. A la derecha, la barra superior (wordmark, pestañas, píldora, Macros) y debajo el contenido.
  - Dos pestañas: PLUG-IN incrusta el editor del hijo a la derecha de la lista (lo posee el procesador, `childEditor`, para que muera antes que el hijo; la ventana toma su tamaño y se oculta bajo el overlay de Macros porque es nativa); CORRECCIÓN tiene una caja de controles numerada 1–4, las tres gráficas y una barra de estado.
  - Paleta marrón desaturada (diseño en Figma, frame "FIR — mezcla v0 + UX actual (marrón)"): corregido = rojo (`accent`), plugin solo = ámbar, original = gris cálido.
  - `Look` (LookAndFeel), `Segmented` (botones ligados a un parámetro de tipo choice), `Knob`, `Pill` (estado con tooltip).
  - `Display`: onda arriba con la leyenda en la esquina; fase y group delay abajo, a la vez.
  - Overlay `Macros`.
  - Los literales con acentos llevan `_u`.
- [LICENSE](LICENSE): GPLv3 (texto oficial de gnu.org, sin tocar), compatible con JUCE bajo AGPLv3. El repo es público: nada de datos personales ni rutas locales.
- [scanner/Scanner.cpp](scanner/Scanner.cpp): ejecutable que escanea un archivo y escribe XML.
- [tests/real_test.cpp](tests/real_test.cpp): `phaselock_real`, el mismo `Worker` probado contra plugins reales.

## Cómo funciona por dentro

- **Hilos:**
  - el hijo y la probe se crean y se destruyen en el hilo de mensajes;
  - el audio toma `childLock` con try-lock: si no lo consigue, deja pasar la señal;
  - el `Worker` usa la probe y devuelve su resultado con `callAsync`;
  - `aliveToken` evita callbacks sobre un procesador ya destruido.
- **Re-análisis:** cada 250 ms, un timer compara los ajustes (modo, N, modo de ganancia, máximo boost) con los del último análisis y relanza Analyze si difieren. Cada 2 s comprueba si hace falta re-learn.
- **Audio:**
  - el pre-filtro usa `dsp::Convolution` (NonUniform 1024, sin latencia); el modo D y el A/B usan una `DelayLine` de D muestras;
  - después corre el hijo y luego la ganancia, con rampa;
  - la latencia reportada es L + D, donde L es la menor de las latencias medidas en L y R, común a ambos canales.
- **Estado:**
  - se guardan el XML de APVTS, `PluginDescription`, el estado del hijo en base64, los macros, `mixChoice`, `dirac` y `LEARN` (IRs en float base64, con la cola silenciosa recortada);
  - al restaurar se re-analiza sobre una probe nueva, sin volver a medir.
- Los modos, N, el modo de ganancia y el máximo boost **no** son automatizables, porque cambian el FIR y la latencia.
