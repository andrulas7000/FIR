# FIR

**Plugin contenedor que elimina la distorsión de fase que otros plugins añaden aunque estén "apagados".**

Inspirado en la entrevista de Hispasonic al productor español **Garabatto** (productor de "Al Golpito" de Quevedo): [*por qué tus masters SUFREN al apretarlos*](https://www.youtube.com/watch?v=1MGG3SlVt9s&t=2511s). A partir del minuto 41:51 explica que muchos plugins desplazan la fase aunque tengan el mix al 0 %, que eso hace que el master aguante peor cuando lo aprietas, y cómo compensarlo con la respuesta al impulso del plugin invertida en el tiempo. FIR automatiza esa idea (es su modo A) y añade dos variantes más precisas.

![FIR corrigiendo OTT](docs/ott-modo-b.png)

- [Qué problema resuelve](#qué-problema-resuelve)
- [Instalación](#instalación)
- [Primeros pasos (5 minutos)](#primeros-pasos-5-minutos)
- [La interfaz, pieza a pieza](#la-interfaz-pieza-a-pieza)
- [Qué modo elegir](#qué-modo-elegir)
- [Avisos y qué hacer con ellos](#avisos-y-qué-hacer-con-ellos)
- [Latencia y tu DAW](#latencia-y-tu-daw)
- [Preguntas frecuentes](#preguntas-frecuentes)
- [Limitaciones](#limitaciones)
- [Resultados medidos](#resultados-medidos)
- [Para desarrolladores](#para-desarrolladores)
- [Licencia](#licencia)

---

## Qué problema resuelve

Muchos plugins cambian el sonido incluso con el mix (dry/wet) al 0 %. No cambian el volumen de cada frecuencia, pero sí **cuándo** llega cada una: los crossovers de un compresor multibanda, el oversampling de un clipper o los filtros de un EQ retrasan unas frecuencias más que otras. Es la **distorsión de fase**.

Se ve muy claro con una onda cuadrada: entra plana y sale con picos y rebotes (la línea ámbar de la imagen de arriba). En la práctica eso se traduce en dos pérdidas:

- **Pierdes loudness (RMS).** Una cuadrada pasa casi todo el tiempo a su nivel máximo. Después del desfase, la onda pasa la mayor parte del tiempo a niveles bajos y solo unos instantes a niveles altos. Para el mismo pico, el nivel medio (RMS), que es lo que el oído percibe como volumen, baja.
- **Pierdes headroom.** Los picos que sobresalen son los primeros en tocar el techo. Al apretar el master con un limitador, este trabaja más solo para aplastar esos picos, que antes no existían: el master suena más pequeño o más castigado con el mismo nivel de salida.

Las dos cosas se resumen en el *crest factor* (la diferencia entre pico y RMS). Con OTT a 0 % la cuadrada pasa de 0 a 4.9 dB: casi 5 dB de margen perdidos antes de empezar a masterizar. También se nota en los transitorios (el bombo pierde pegada) y, si mezclas la pista con una copia sin procesar, aparecen cancelaciones.

FIR carga ese plugin dentro de sí mismo, lo **mide** y le pone delante un filtro FIR que hace exactamente lo contrario. El resultado es el plugin con su fase "deshecha": la cuadrada vuelve a salir cuadrada (línea roja).

**Cuándo merece la pena:**
- plugins multibanda (OTT y similares) usados en paralelo o a poco mix;
- clippers o saturadores con oversampling;
- EQs de fase mínima cuando quieres su color tonal pero no su desplazamiento de fase;
- cualquier caso en que un plugin "a 0 %" no anule contra la señal original.

**Cuándo no:** en directo o al grabar (añade mucha latencia) y con plugins cuyo efecto *es* la no linealidad (FIR lo detecta y avisa).

---

## Instalación

> Todavía no hay binarios publicados: hay que compilarlo. Solo se ha probado en Windows (VST3). En macOS (VST3 y AU) debería compilar, pero no está probado.

**Requisitos:** CMake 3.22 o superior y un compilador de C++17 (Visual Studio 2022 en Windows, Xcode en macOS). JUCE se descarga solo al configurar.

```
git clone https://github.com/andrulas7000/FIR.git
cd FIR
cmake -S . -B build
cmake --build build --config Release --target PhaseLock_VST3
```

En macOS, añade `--target PhaseLock_AU` si quieres la versión AU.

El plugin queda en `build/PhaseLock_artefacts/Release/VST3/FIR.vst3`. Cópialo a la carpeta de plugins de tu sistema:

| Sistema | Carpeta |
|---|---|
| Windows | `C:\Program Files\Common Files\VST3\` |
| macOS (VST3) | `~/Library/Audio/Plug-Ins/VST3/` |
| macOS (AU) | `~/Library/Audio/Plug-Ins/Components/` |

Copia el bundle `FIR.vst3` entero: dentro va `FIRScanner`, el programa que escanea plugins. Después, reescanea en tu DAW. FIR aparece como **FIR**, en la categoría Fx / Tools.

---

## Primeros pasos (5 minutos)

1. **Inserta FIR** en la pista, en lugar del plugin que quieres corregir.
2. **Escanea tus plugins (solo la primera vez).** La lista de plugins está siempre a la izquierda. Pulsa **Escanear…**, y en la ventana que aparece (en inglés), **Options… → Scan for new or updated VST3 plug-ins**. Cada plugin se escanea en un proceso aparte, así que si alguno falla, tu DAW no se cae.

   ![Lista de plugins](docs/browser.png)
3. **Carga el plugin.** Búscalo por nombre en la lista y haz doble clic (o **Cargar**). La pestaña **PLUG-IN** muestra su interfaz de siempre. Ajústalo como quieras.
4. **Mídelo.** Ve a la pestaña **CORRECCIÓN**. En **1 · MEDIDA**, comprueba que el desplegable de mix señala el parámetro de dry/wet del plugin y pulsa **Learn**. Tarda unos segundos y el audio no se corta.
5. **Comprueba el resultado.** La línea roja (corregida) debe parecerse a la gris (original). La píldora de arriba debe decir **Corrección OK**.

Si después cambias algo en el plugin que afecte a su fase (bandas, oversampling…), la píldora pasa a **Re-learn**: vuelve a pulsar Learn.

---

## La interfaz, pieza a pieza

### Lista de plugins (izquierda)

Siempre visible. Arriba, el buscador (por nombre o fabricante) y **Escanear…**; abajo, **Cargar**. El plugin cargado aparece resaltado. Para cambiar de plugin, haz doble clic en otro.

### Barra superior

| Elemento | Qué hace |
|---|---|
| **PLUG-IN · *nombre*** / **CORRECCIÓN** | Las dos pestañas principales. La primera lleva el nombre del plugin cargado. |
| Píldora de estado | Muestra el estado en una palabra. Pasa el ratón por encima para ver el detalle: latencias, linealidad, fuga entre canales. |
| **Macros** | Abre el panel de macros. |

### Pestaña PLUG-IN

Muestra la interfaz original del plugin cargado, como si lo hubieras insertado directamente. La ventana de FIR se adapta a su tamaño. Todo lo que toques aquí suena en tiempo real; FIR solo añade la corrección delante.

### Pestaña CORRECCIÓN

Arriba, una caja con los controles, que se lee de izquierda a derecha en el orden en que se usa (1 · MEDIDA a 4 · COMPARAR). En el centro, las tres gráficas a la vez. Abajo, la barra de estado.

**Las gráficas:**
- **Onda** (arriba): una cuadrada de 100 Hz pasada por tres caminos. Gris: la original. Ámbar: el plugin solo. Roja: el plugin con la corrección. En la esquina están el *crest factor* de cada una (cuánto sobresale el pico respecto al nivel medio; una cuadrada perfecta tiene 0 dB) y el *null* (cuánto se parece a la original; cuanto más negativo, mejor).
- **Fase** (abajo a la izquierda): el desplazamiento de fase de cada frecuencia, sin contar la latencia. Una línea plana es fase perfecta. Arriba a la derecha, el rango en grados.
- **Retardo de grupo** (abajo a la derecha): cuánto se retrasa cada frecuencia respecto a las demás, en milisegundos.

![Un EQ en modo C](docs/eq-modo-c.png)

*Un EQ en modo C. En la fase, la curva ámbar es la del EQ y la roja, la de la cadena corregida (plana). La zona sombreada es donde el modo C no puede compensar todo porque llegó al límite de boost (ver [Qué modo elegir](#qué-modo-elegir)).*

**1 · MEDIDA**
- **Mix:** el parámetro de dry/wet del plugin. FIR lo pone a 0 % en una copia interna del plugin para medirlo. *Auto* lo busca por nombre (dry/wet, mix, wet, blend, amount, depth). Si no lo encuentra, elígelo de la lista. Si el plugin no tiene mix y ya está "sin efecto", elige *ya está a 0*.
- **Barrido log / Dirac:** la señal de prueba. Deja *Barrido log*, que es más precisa y tolera mejor el ruido. *Dirac* (un impulso) sirve de comprobación.
- **Learn:** mide el plugin y diseña el filtro.

**2 · CORRECCIÓN**
- **A / B / C / Off:** el modo de corrección; ver [Qué modo elegir](#qué-modo-elegir).
- **Longitud** (1024 a 65536 muestras): la precisión del filtro. Más largo corrige mejor los graves, pero añade más latencia. 8192 es una opción segura. Si quieres menos latencia, bájala mientras la línea roja no cambie (ver [Resultados medidos](#resultados-medidos)); súbela si la corrección se queda corta en graves.
- **RMS / Pico / LUFS:** cómo iguala FIR el volumen de la cadena corregida con el original. RMS (por defecto) sirve para casi todo.

**3 · NIVEL**
- **Boost máx. C:** cuánto puede subir el modo C una frecuencia para compensar la magnitud. Por defecto +6 dB.
- **Ajuste fino:** ±12 dB por encima de la igualación automática. Es automatizable.

**4 · COMPARAR**
- **Plugin solo:** escucha el plugin sin corregir, con el mismo volumen y la misma latencia, para comparar a ciegas.

**ESTADO** (barra inferior)
- **Latencia:** la total que FIR comunica al DAW (plugin + filtro).
- **Plugin:** la latencia que el plugin dice tener y la que FIR ha medido.
- **FIR:** la latencia que añade el filtro.
- **Ganancia:** la corrección de volumen aplicada.

### Macros

![Panel de macros](docs/macros.png)

Son 8 controles que tu DAW puede automatizar. Asigna cada uno a un parámetro del plugin con su desplegable. Sirven porque el DAW ve los parámetros de FIR, no los del plugin que lleva dentro.

---

## Qué modo elegir

| Modo | Qué hace | Cuándo usarlo |
|---|---|---|
| **B: Phase only** (por defecto) | Deja la fase plana y respeta el color tonal (EQ) del plugin. | Casi siempre. |
| **C: Full inverse** | Deja la fase plana y además deshace el cambio de volumen por frecuencia: el plugin a 0 % se vuelve transparente del todo. | Cuando quieres que el plugin a 0 % no cambie *nada*, por ejemplo un EQ en paralelo. |
| **A: Reverse IR** | El método del vídeo: la respuesta del plugin invertida en el tiempo. Fase plana, pero exagera el color tonal (lo eleva al cuadrado). | Por curiosidad o para comparar. |
| **Off** | Sin corrección, con la misma latencia. | Para comparar con el mismo retardo. |

En el modo C, FIR no sube ninguna frecuencia más de lo que indica **Boost máx. C**, para no disparar el ruido. Donde lo necesitaría, la gráfica lo sombrea.

---

## Avisos y qué hacer con ellos

| Píldora | Significa | Qué hacer |
|---|---|---|
| **Sin plugin** | No hay plugin cargado. | Elige uno. |
| **Sin medir** | Hay plugin, pero no se ha pulsado Learn. | CORRECCIÓN → Learn. |
| **Midiendo… / Analizando…** | Trabajando en segundo plano. | Espera. |
| **Corrección OK** | Todo en orden. | Nada. |
| **Re-learn** | Cambió el sample rate, la latencia del plugin o algún parámetro que no es el mix ni un macro. | Pulsa Learn otra vez. |
| **No lineal** | La medida a dos volúmenes distintos, o dos veces seguidas, da resultados diferentes. El plugin satura, modula o mete ruido incluso a 0 %. | Revisa el mix, baja la ganancia de entrada del plugin o apaga su modulación. Si no se puede, la corrección será aproximada. |
| **Fuga L↔R** | El plugin mezcla canales (M/S, ensanchadores). | FIR corrige L y R por separado; la parte cruzada no se corrige. |
| **Error** | El plugin falló al medirse. | Pasa el ratón por encima para ver el motivo. |

---

## Latencia y tu DAW

El filtro necesita "ver el futuro" para deshacer la fase, así que añade latencia: con 8192 muestras, unas 7168 (≈ 150 ms a 48 kHz). FIR se la comunica al DAW, y el DAW la compensa (PDC): la pista suena alineada con las demás.

- **Sirve para mezclar y masterizar.** No sirve para tocar o grabar en directo a través de FIR.
- Si comparas con una copia de la pista sin FIR, el DAW tiene que compensar ambas. En la mayoría (Reaper, Cubase, Ableton, Logic) es automático.
- Una longitud menor reduce la latencia, pero corrige peor los graves.

---

## Preguntas frecuentes

**¿Afecta al sonido del plugin cuando el mix no está a 0?**
FIR corrige exactamente el plugin a 0 %. Con más mix, la parte procesada recibe la señal ya filtrada, con un poco de pre-ringing. En la práctica suele seguir sonando mejor, pero ya no es exacto.

**¿Se guarda todo con el proyecto?**
Sí: el plugin, su estado, la medida, los ajustes y los macros. Al abrir el proyecto FIR recalcula el filtro sin volver a medir.

**¿Cuánta CPU usa?**
La del plugin más una convolución por canal. Con 8192 muestras es poco; con 65536, bastante más.

**Muevo un parámetro del plugin y no pasa nada en FIR.**
Si ese parámetro cambia la fase (frecuencias de corte, oversampling), la píldora pasará a Re-learn en un par de segundos. Si no la cambia (ganancia, umbral), no hace falta volver a medir.

**El plugin no aparece en la lista.**
Pulsa Escanear… otra vez. Si su escaneo falla, FIR lo marca como fallido y sigue con los demás.

---

## Limitaciones

- La corrección solo es exacta con el mix al 0 %.
- Añade latencia (casi toda la longitud del filtro): no sirve para directo.
- Lo que el plugin elimina no se recupera. Por ejemplo, lo que corta el filtro de su oversampling: por eso con Free Clip 2 el null se queda en unos −50 dB.
- Los modos A y B no corrigen el color tonal; solo el C deja un EQ con ganancia totalmente transparente.
- Solo se corrigen los caminos L→L y R→R; los plugins M/S no se corrigen del todo.
- Plugins no lineales o que varían con el tiempo no se pueden corregir con un filtro.
- La ventana tiene el tamaño fijo del plugin en la pestaña PLUG-IN, aunque su interfaz sea redimensionable.
- Cambiar de modo, de A/B o de longitud puede producir un pequeño clic.
- Probado solo en Windows con VST3. La compensación de latencia, a nivel de muestra, en un DAW real y la versión de macOS/AU están pendientes de probar.

---

## Resultados medidos

48 kHz, filtro de 8192 muestras, cuadrada de 100 Hz. Crest factor de la cuadrada (0 dB = perfecta) con el plugin a mix 0 % (o sin efecto):

| Plugin | Plugin solo | A | B | C | Null del modo C |
|---|---|---|---|---|---|
| OTT | 4.90 dB | 0.02 | 0.01 | 0.00 | −108 dB |
| Free Clip 2, oversampling 4× | 3.70 dB | 0.37 | 0.22 | 0.08 | −52 dB |
| kHs 3-Band EQ, +4.8 / 0 / −4.8 dB | 1.13 dB | 1.71 | 1.09 | 0.00 | −67 dB |
| Pro-MB, fase mínima, 3 bandas (340 Hz / 3.8 kHz) | 4.10 dB | 0.00 | 0.00 | 0.00 | −143 dB |
| Saturn 2, 3 bandas (340 Hz / 2.9 kHz), mix 0 % | 4.19 dB | 0.00 | 0.00 | 0.00 | −142 dB |
| Pro-MB y Saturn 2 por defecto (1 banda), Pro-L 2, Pro-Q 3, kHs Gain (ya transparentes) | 0.00 dB | 0.00 | 0.00 | 0.00 | < −150 dB |

### Ajustes de prueba por plugin

Ajustes para comprobar FIR con cada plugin. "Mix" es lo que hay que elegir en **1 · MEDIDA**. Todo medido con `phaselock_real`, salvo lo marcado como *sin probar*.

| Plugin | Ajuste | Mix en FIR | Resultado esperado |
|---|---|---|---|
| **OTT** | Por defecto, Depth al 0 %. | Auto (Depth) | Crest 4.90 → 0.00 dB. El caso de referencia. |
| **Pro-MB** | Processing Mode **Minimum Phase**, 3 bandas activas, crossovers a 340 Hz y 3.8 kHz, Range a 0 dB. | *ya está a 0* | Crest 4.10 → 0.00 dB. |
| **Pro-MB** (control) | Igual, pero en **Linear Phase**. | *ya está a 0* | Crest 0.00 sin FIR: no hay nada que corregir; FIR solo añade latencia. Si cambia algo, el problema es de FIR. |
| **Pro-MB** (control) | Igual, pero en **Dynamic Phase**. | *ya está a 0* | Transparente sin compresión: su fase solo cambia cuando comprime. |
| **Saturn 2** | 3 bandas, crossovers a 340 Hz y 2.9 kHz. | Auto (Mix) | Crest 4.19 → 0.00 dB. Aunque el mix esté al 0 %, la señal pasa por los crossovers. Con Drive a 0 (en vez de mix 0) da **No lineal**: los estilos colorean aunque no haya drive. |
| **Free Clip 2** | Oversampling 4×, In Gain sin pasar el umbral. | Auto | Crest 3.70 → 0.08 dB, null −52 dB (lo que corta el filtro del oversampling no se recupera). Con In Gain al máximo da **No lineal**. |
| **Ozone 12 Dynamics** | Mix de cada banda al 0 %. | *ya está a 0* | Transparente: Ozone saca el dry antes del crossover. Con el mix al 100 % comprime incluso a −18 dBFS y da **No lineal**. |
| **Ozone 12 Imager** | Width de la banda 1 al +100 %. | *ya está a 0* | **Fuga L↔R** (−9.5 dB): prueba del aviso, no hay nada que corregir. |
| **kHs 3-Band EQ** / **Pro-Q 4** | Ver arriba. | *ya está a 0* | Caso EQ: modo B para mantener el color, modo C para quitarlo. |
| Waves C6 / C4, Linear Phase MB, SSL E-Channel, API 550 | *Sin probar.* C6/C4: Range de las bandas a 0. Linear Phase MB: control como Pro-MB Linear Phase. SSL/API: EQ ajustado y la emulación analógica apagada (si no, **No lineal**). | *ya está a 0* | C6/C4 deberían comportarse como Pro-MB en fase mínima. |
| Decapitator | *Sin probar.* Mix al 0 %. | Auto (Mix) | Depende de si su dry pasa por el oversampling. |
| Doubler, MicroShift, chorus, S1 | No merece la pena: modulan, retrasan a propósito o mezclan L↔R. | — | **No lineal** o **Fuga L↔R**. |
| Ableton Multiband Dynamics | No se puede cargar: es un dispositivo de Live, no un VST. | — | — |
| Cubase MultibandCompressor | El *Cubase Plug-in Set* no carga fuera de Cubase. | — | — |

### ¿Y con un EQ que ya tiene modo de fase lineal?

Pro-Q 4 con una campana de +6 dB a 165 Hz. FIR en modo B sobre Pro-Q en **Zero Latency** da el mismo resultado que el modo **Linear Phase** del propio Pro-Q, con menos latencia si eliges bien la longitud:

| Configuración | Crest de la cuadrada | Latencia total |
|---|---|---|
| Pro-Q 4 Zero Latency, solo | 3.08 dB | 0 |
| Pro-Q 4 Linear Phase (resolución Medium) | 0.55 dB | 5120 |
| Zero Latency + FIR, N = 8192 (por defecto) | 0.55 dB | 7168 |
| Zero Latency + FIR, N = 4096 | 0.55 dB | **3584** |
| Zero Latency + FIR, N = 2048 | 0.63 dB | **1792** |

Con la campana a 2.7 kHz basta N = 1024: **896 muestras** (19 ms), con el modo C perfecto (crest 0.01 dB, null −67 dB). El modo de fase lineal de un plugin tiene una latencia fija, pensada para el peor caso: los graves. FIR solo necesita la que pide la corrección concreta, y cuanto más agudos son los filtros, más corta es. **Truco:** baja la longitud mientras la línea roja siga igual; la primera que la empeore es demasiado corta.

- La latencia medida coincide a la muestra con la que declara cada plugin (Pro-L 2: 3115; Pro-MB: 960).
- Free Clip 2 con In Gain al máximo da "No lineal", como debe.
- kHs Stereo al 600 % da "Fuga L↔R".

Las marcas citadas pertenecen a sus dueños. Se mencionan solo como resultados de prueba; FIR no tiene relación con ellas.

---

## Para desarrolladores

**Cómo funciona:**
1. FIR crea una segunda instancia del plugin con su mismo estado y el mix a 0, y le pasa un barrido logarítmico (método de Farina) a −18 y −30 dBFS, por cada canal. Si los dos volúmenes dan resultados distintos, el plugin no es lineal; si hay energía de un canal en el otro, hay fuga.
2. De la respuesta al impulso H quita la latencia pura y diseña un filtro G = conj(H)·W, con W = 1 (A), 1/|H| (B) o 1/(|H|² + ε) (C), donde ε limita el boost. |H| se suaviza en 1/6 de octava.
3. El filtro se desplaza N − N/8 muestras para hacerlo causal, se le aplica una ventana y se carga en una convolución particionada sin latencia, delante del plugin.
4. La ganancia se iguala con ruido rosa y la cuadrada de prueba.

**Estructura:**

| Archivo | Contenido |
|---|---|
| [src/Dsp.h](src/Dsp.h) | DSP sin dependencias: FFT, barrido, deconvolución, diseño del filtro, métricas, LUFS. |
| [src/Measure.h](src/Measure.h) | Hilo de medida y análisis sobre la segunda instancia. |
| [src/Plugin.cpp](src/Plugin.cpp) | Host de plugins y procesador de audio. |
| [src/Ui.h](src/Ui.h) | Interfaz. |
| [scanner/Scanner.cpp](scanner/Scanner.cpp) | Escáner de plugins fuera de proceso. |
| [prototype/phaselock_proto.py](prototype/phaselock_proto.py) | Prototipo en Python/numpy de la matemática. |
| [CONTEXTO.md](CONTEXTO.md) | Notas internas: hilos, estado, decisiones. |

El código interno, los targets de CMake y las clases todavía se llaman *PhaseLock*, el nombre original del proyecto.

**Tests y herramientas:**
```
cmake --build build --config Release --target dsp_test && build/Release/dsp_test
python prototype/phaselock_proto.py
```
- `phaselock_real "<ruta.vst3>" [mix|none] [Nombre=valor…] [--list]` mide un plugin real fuera de línea con el mismo código que el plugin. Los valores van normalizados de 0 a 1. Variables de entorno: `FIR_N=4096` cambia la longitud del filtro; `FIR_PICK=<nombre>` elige un plugin dentro de un shell, y `FIR_PICK=?` los lista.
- `phaselock_shots <carpeta>` regenera las capturas de `docs/`; necesita OTT y kHs 3-Band EQ instalados.

---

## Licencia

Copyright (C) 2026 andrulas7000. FIR es software libre bajo la [GNU General Public License v3.0](LICENSE).

En la práctica:
- **Puedes** usar FIR para lo que quieras, incluida música que vendas. La música que hagas con él es tuya; la licencia no le afecta.
- **Puedes** estudiar el código, modificarlo y compartirlo.
- **Si distribuyes** FIR o cualquier programa que use su código, modificado o no, gratis o de pago, tienes que publicar el código fuente completo bajo la misma GPLv3 y mantener este aviso de copyright. Nadie puede meter este código en un producto cerrado.

**Nota sobre la licencia:**
No encuentro justo el hecho de cerrar/no hacer disponible el código de un plugin cuyo contenido no lo hice enteramente yo. Más allá de que estamos viviendo en una época revolucionaria en la ingeniería de sistemas, cualquier pudiera haber hecho este plug-in con su LLM de confianza, sin ni siquiera entender cual es el proceso detrás. 
Por eso, me parece valioso el hecho de que se puedan materializar cualquier idea o herramienta que necesitemos, y nos ayudemos sin privar a los otros de estas herramientas.

FIR usa [JUCE](https://juce.com) bajo su licencia AGPLv3, que es compatible con la GPLv3. Al combinarlos, los binarios distribuidos quedan además sujetos a la AGPLv3. Si alguien prefiere no hacerlo, necesita una licencia comercial de JUCE.
