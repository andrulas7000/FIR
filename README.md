# FIR

Inspirado en este vídeo: https://www.youtube.com/watch?v=1MGG3SlVt9s&t=2511s (desde el minuto 41:51).

FIR es un plugin contenedor (VST3 y AU). Carga otro plugin, mide su respuesta al impulso con el mix al 0 % y le pone delante un filtro FIR. Ese filtro deshace la distorsión de fase que el plugin introduce aunque no esté procesando, por ejemplo la de sus crossovers o su oversampling. El proyecto se llamaba antes PhaseLock; el código y la carpeta conservan ese nombre.

![OTT al 0 % corregido con el modo B](docs/ott-modo-b.png)

*OTT con Depth al 0 %. Solo, sube el crest factor de una cuadrada de 100 Hz de 0 a 4.90 dB (naranja). Corregido con el modo B, vuelve a 0.01 dB, con un null de −62 dB (cian). Abajo: fase en exceso y group delay; la cadena corregida queda plana.*

## Uso

1. Pulsa **Elegir plugin…** y luego **Escanear…** → **Opciones → escanear**. Cada archivo se escanea en un proceso aparte, `FIRScanner`, así que un plugin que crashee no tumba el DAW.

   ![Navegador de plugins](docs/browser.png)
2. Busca un plugin y cárgalo con doble clic.
3. Elige el parámetro de **mix**:
   - auto: lo busca por nombre (dry/wet, mix, wet, blend, amount, depth);
   - uno concreto;
   - "ya está a 0", si lo pusiste a 0 a mano.
4. Elige el método de medida, **Barrido log** o **Dirac**, y pulsa **Learn**. La medida se hace en una segunda instancia del plugin, con su mismo estado, en un hilo aparte, así que el audio no se corta.
5. Elige el modo y la longitud del FIR en la franja inferior. La pantalla central tiene tres vistas:
   - **Onda:** la cuadrada original (gris), la del plugin solo (naranja) y la corregida (cian). Arriba a la derecha, el crest factor y el null de cada una.
   - **Fase:** la fase en exceso del plugin y de la cadena corregida.
   - **Retardo de grupo:** el group delay de ambos.

   En las dos últimas vistas, la zona sombreada es donde actúa la regularización del modo C. La píldora de estado de la barra superior (OK, no lineal, fuga, re-learn) muestra el detalle al pasar el ratón.

### Modos

| Modo | Pre-filtro | Resultado total |
|---|---|---|
| A: Reverse IR | conj(H), equivale a h(−n) | fase 0, magnitud \|H\|² |
| B: Phase only (defecto) | conj(H)/\|Hs\| | fase 0, magnitud \|H\| |
| C: Full inverse | conj(H)/(\|Hs\|²+ε), con \|G\| ≤ máximo boost (+6 dB por defecto) | fase 0, magnitud plana en banda |
| D: Off | retardo puro | solo el plugin, con la misma latencia (para A/B) |

Detalles del diseño:
- \|Hs\| es \|H\| suavizado en 1/6 de octava.
- Antes de diseñar el filtro se quita de H la latencia pura del plugin. Así el FIR solo corrige la fase en exceso.
- El FIR añade D = N − N/8 muestras. FIR reporta al DAW la latencia medida del plugin más D.

![kHs 3-Band EQ corregido con el modo C](docs/eq-modo-c.png)

*Vista de fase: kHs 3-Band EQ con +4.8 / 0 / −4.8 dB y el modo C, con el máximo boost en 3 dB. La fase en exceso del plugin (naranja) llega a −22°; la de la cadena corregida (cian) es plana. Por encima de unos 2 kHz el EQ recorta 4.8 dB, más de lo que el filtro puede compensar con 3 dB. Esa zona sale sombreada y la cuadrada conserva un poco de redondeo (crest 0.19 dB). Con el máximo en 6 dB la corrección es completa (crest 0.00, null −67 dB).*

### Otros controles

- **Ganancia:** se mide pasando ruido rosa y una cuadrada de 100 Hz por toda la cadena. Se iguala por RMS (por defecto), pico o LUFS. El **ajuste fino** suma ±12 dB.
- **A/B "plugin solo":** cambia a solo plugin con nivel igualado y la misma latencia.
- **Macros:** 8 parámetros automatizables. A cada uno se le asigna un parámetro del hijo en el panel **Macros**, que se abre con el botón de la esquina inferior derecha.

![Panel de macros](docs/macros.png)

### Avisos

- **No lineal / variante:** las medidas a −18 y −30 dBFS, o dos pasadas, difieren más de −40 dB.
- **Fuga L↔R:** hay más de −60 dB de energía cruzada entre canales, típico de plugins M/S. Solo se corrigen L→L y R→R.
- **Re-learn:** cambió el sample rate, la latencia reportada por el hijo o un parámetro del hijo que no es el mix ni un macro.

## Compilar

```
cmake -S . -B %LOCALAPPDATA%\PhaseLock\build
cmake --build %LOCALAPPDATA%\PhaseLock\build --config Release --target PhaseLock_VST3
cmake --build %LOCALAPPDATA%\PhaseLock\build --config Release --target dsp_test && %LOCALAPPDATA%\PhaseLock\build\Release\dsp_test.exe
```

El resultado es `FIR.vst3`. `FIRScanner` se copia dentro del bundle, junto al binario del plugin.

Para instalarlo, ejecuta esto una vez en un cmd como administrador:

```
mklink /J "C:\Program Files\Common Files\VST3\FIR.vst3" "%LOCALAPPDATA%\PhaseLock\build\PhaseLock_artefacts\Release\VST3\FIR.vst3"
```

Herramientas:
- `phaselock_real "<ruta.vst3>" [mix|none] [Nombre=valor…] [--list]` mide un plugin real fuera de línea, con el mismo código que el plugin. Imprime latencia, linealidad, fuga, crest y null por modo.
- `phaselock_shots <carpeta>` regenera las capturas de `docs/` con el editor real. Necesita OTT y kHs 3-Band EQ instalados.

## Resultados (48 kHz, FIR de 8192, cuadrada de 100 Hz a −6 dBFS)

| Plugin (mix 0 %) | Crest del plugin solo | A | B | C | Null del modo C |
|---|---|---|---|---|---|
| OTT | 4.90 dB | 0.02 | 0.01 | 0.00 | −108 dB |
| Free Clip 2, oversampling 4× | 3.70 dB | 0.37 | 0.22 | 0.08 | −52 dB |
| kHs 3-Band EQ, +4.8 / 0 / −4.8 dB | 1.13 dB | 1.71 | 1.09 | 0.00 | −67 dB |
| Pro-MB, Pro-L 2, Pro-Q 3, Saturn 2, kHs Gain (transparentes) | 0.00 dB | 0.00 | 0.00 | 0.00 | < −150 dB |

- **Latencia:** la medida coincide a la muestra con la reportada en todos (Pro-L 2: 3115; Pro-MB: 960).
- **Free Clip 2 con In Gain al máximo:** sale "no lineal" (+8.7 dB).
- **kHs Stereo al 600 %:** sale una fuga de −2.9 dB.

## Limitaciones

- La corrección solo es exacta con el mix al 0 %. Con wet > 0, el procesado no lineal del plugin recibe la señal ya prefiltrada, con pre-ringing.
- La latencia "negativa" depende del PDC del DAW. No sirve para monitorizar en directo: el FIR añade casi toda su longitud como latencia (7168 muestras con N = 8192).
- Lo que el plugin elimina no se recupera. Por ejemplo, el contenido por encima del corte de su oversampling: por eso Free Clip 2 se queda en unos −50 dB de null.
- Los modos A y B no corrigen la magnitud. En un EQ con ganancia, solo el C deja la cuadrada intacta.
- Solo se corrigen los caminos L→L y R→R. Un plugin M/S mezcla canales y su corrección no es exacta; FIR avisa.
- Un plugin con el mix a 0 que no sea lineal o varíe en el tiempo (saturación, modulación, ruido) no se puede corregir con un filtro; FIR avisa.
- AU solo se compila y se prueba en macOS. Hasta ahora solo se ha compilado y probado en Windows (VST3).
- El A/B y los cambios de FIR pueden dar un clic al conmutar.

## Licencia

[PolyForm Noncommercial 1.0.0](LICENSE.md). Puedes usar, estudiar, modificar y compartir el código para cualquier fin **no comercial**: uso personal, investigación, educación, hobby u organizaciones sin ánimo de lucro. No puedes usarlo para hacer o vender un producto comercial. Si te interesa un uso comercial, escribe al autor.

FIR usa JUCE, que tiene su propia licencia: AGPLv3 o licencia comercial, con un plan gratuito para ingresos pequeños. La AGPLv3 no admite restricciones como "no comercial". Por eso, si distribuyes binarios, tienes que hacerlo con una licencia de JUCE comercial o gratuita, no con la AGPL.
