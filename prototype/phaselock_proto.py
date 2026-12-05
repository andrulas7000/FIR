"""PhaseLock, fase 1: valida la matemática de la corrección de fase antes del C++.

Ejecutar: python PhaseLock/prototype/phaselock_proto.py  (imprime tablas y hace asserts)
"""
import numpy as np
from scipy import signal as sg

FS = 48000


# ---------- "plugins" simulados (mix 0 %: solo su ruta de fase) ----------
def _lr4(x, fc, kind):
    sos = sg.butter(2, fc, kind, fs=FS, output="sos")
    return sg.sosfilt(sos, sg.sosfilt(sos, x))  # Linkwitz-Riley 4 = Butterworth 2 al cuadrado


def crossover3(x, f1=250, f2=3000):
    """3 bandas LR4 sumadas. La banda grave pasa por el all-pass de f2 para que la suma sea all-pass."""
    low = _lr4(x, f1, "low")
    low = _lr4(low, f2, "low") + _lr4(low, f2, "high")
    hi = _lr4(x, f1, "high")
    return low + _lr4(hi, f2, "low") + _lr4(hi, f2, "high")


_H_OS = sg.minimum_phase(sg.firwin(255, 21000, fs=4 * FS), method="homomorphic", half=False)


def oversampled(x, latency=32):
    """Oversampling 4x con filtros de fase mínima + latencia reportada de 32 muestras."""
    up = sg.upfirdn(_H_OS * 4, x, up=4)
    y = sg.upfirdn(_H_OS, up, down=4)
    return np.concatenate([np.zeros(latency), y])[: len(x)]


def saturator(x):
    """No lineal a mix 0 % (para probar el detector)."""
    return np.tanh(4 * x) / 4


# ---------- medida ----------
def sweep(amp, T=2.0, f1=10.0, f2=FS / 2):
    t = np.arange(int(T * FS)) / FS
    R = np.log(f2 / f1)
    return amp * np.sin(2 * np.pi * f1 * T / R * (np.exp(t * R / T) - 1))


def measure(plugin, n_ir=16384, level_db=-18.0, method="sweep", passes=2):
    """IR del plugin. Barrido log (Farina) + deconvolución espectral, promediando pasadas; o Dirac."""
    if method == "dirac":
        x = np.zeros(n_ir)
        x[0] = 1.0
        return plugin(x)
    x = np.concatenate([sweep(10 ** (level_db / 20)), np.zeros(n_ir)])
    y = np.mean([plugin(x) for _ in range(passes)], axis=0)
    X, Y = np.fft.rfft(x), np.fft.rfft(y)
    H = Y * np.conj(X) / (np.abs(X) ** 2 + 1e-10 * np.max(np.abs(X)) ** 2)
    return np.fft.irfft(H, len(x))[:n_ir]


def band_error_db(h1, h2, lo=20, hi=20000):
    """Error relativo entre dos IR en banda, en dB (sirve para sweep vs Dirac y para linealidad)."""
    n = max(len(h1), len(h2))
    H1, H2 = np.fft.rfft(h1, n), np.fft.rfft(h2, n)
    f = np.fft.rfftfreq(n, 1 / FS)
    b = (f >= lo) & (f <= hi)
    return 20 * np.log10(np.linalg.norm(H1[b] - H2[b]) / np.linalg.norm(H2[b]))


# ---------- diseño del FIR ----------
def smooth_mag(H, frac=1 / 6):
    """|H| suavizado en fracción de octava (media de potencia)."""
    p = np.abs(H) ** 2
    c = np.concatenate([[0.0], np.cumsum(p)])
    k = np.arange(len(p))
    r = 2 ** (frac / 2)
    lo = np.clip(np.floor(k / r).astype(int), 0, len(p) - 1)
    hi = np.maximum(np.clip(np.ceil(k * r).astype(int) + 1, 1, len(p)), lo + 1)
    return np.sqrt((c[hi] - c[lo]) / (hi - lo))


def design_fir(h, N=8192, mode="B", gmax_db=6.0, frac=1 / 6):
    """Pre-filtro. Devuelve (g, D, L, mask): FIR de N muestras, su latencia D, latencia pura L del
    plugin (quitada de H antes de diseñar) y bins donde actuó la regularización (modo C)."""
    L = int(np.argmax(np.abs(h)))
    M = max(len(h), N)
    H = np.fft.rfft(np.roll(np.pad(h, (0, M - len(h))), -L))  # H·e^{jωL}: solo fase excedente
    Hs = np.maximum(smooth_mag(H, frac), 1e-12)
    mask = np.zeros(len(H), bool)
    if mode == "A":
        G = np.conj(H)
    elif mode == "B":
        G = np.conj(H) / Hs
    elif mode == "C":
        eps = np.maximum(0.0, Hs / 10 ** (gmax_db / 20) - Hs**2)  # |G| <= gmax
        mask = eps > 0
        G = np.conj(H) / (Hs**2 + eps)
    elif mode == "D":
        G = np.ones(len(H))
    g = np.fft.irfft(G, M)
    D = N - N // 8  # g es anticausal: se retrasa D y queda N/8 para la cola causal
    g = np.concatenate([g[-D:], g[: N - D]]) * sg.windows.tukey(N, 0.1)
    return g, D, L, mask


# ---------- métricas y cadena ----------
def rms(x):
    return np.sqrt(np.mean(x**2))


def db(v):
    return 20 * np.log10(np.maximum(v, 1e-15))


def square(f=100, amp=0.5, T=2.0):
    t = np.arange(int(T * FS)) / FS
    return amp * np.sign(np.sin(2 * np.pi * f * t + 1e-9))


def pink(T=2.0, seed=0):
    n = int(T * FS)
    X = np.fft.rfft(np.random.default_rng(seed).standard_normal(n))
    X[1:] /= np.sqrt(np.arange(1, len(X)))
    X[0] = 0
    x = np.fft.irfft(X, n)
    return 0.1 * x / rms(x)


def chain(plugin, x, g=None, D=0, L=0):
    """Salida de pre-filtro + plugin alineada con x (quita D + L)."""
    pad = np.zeros(len(x) + (len(g) if g is not None else 0) + L)
    pad[: len(x)] = x
    if g is not None:
        pad = sg.fftconvolve(pad, g)[: len(pad)]
    return plugin(pad)[D + L : D + L + len(x)]


SEG = slice(FS // 2, 3 * FS // 2)  # zona estable (sin bordes del FIR)


def gain_match_db(plugin, g, D, L):
    """Ganancia RMS de compensación: media en dB de ruido rosa y cuadrada de 100 Hz."""
    return np.mean([db(rms(x[SEG]) / rms(chain(plugin, x, g, D, L)[SEG])) for x in (pink(), square())])


def report(name, plugin, N=8192):
    h = measure(plugin)
    x = square()
    rows = {"original": x[SEG]}
    L0 = int(np.argmax(np.abs(h)))
    rows["solo plugin"] = chain(plugin, x, L=L0)[SEG]
    out = {}
    print(f"\n== {name}  (N={N}) ==")
    print(f"{'':12} {'pico dBFS':>10} {'RMS dBFS':>9} {'crest dB':>9} {'gain dB':>8} {'null dB':>8}")
    for m in "ABCD":
        g, D, L, mask = design_fir(h, N, m)
        gdb = gain_match_db(plugin, g, D, L)
        rows[f"modo {m}"] = chain(plugin, x, g, D, L)[SEG] * 10 ** (gdb / 20)
        out[m] = (g, D, L, mask, gdb)
    ref = rows["original"]
    res = {}
    for k, y in rows.items():
        gdb = out[k[-1]][4] if k.startswith("modo") else 0.0
        res[k] = (db(np.max(np.abs(y))), db(rms(y)), db(np.max(np.abs(y)) / rms(y)), db(rms(y - ref) / rms(ref)))
        p, r, c, n = res[k]
        print(f"{k:12} {p:10.2f} {r:9.2f} {c:9.2f} {gdb:8.2f} {n:8.1f}")
    g, D, L, mask, _ = out["C"]
    print(f"latencia plugin L={L}, FIR D={D}, total={L + D}; modo C regulariza {100 * mask.mean():.1f}% de los bins")
    return h, res, out


def total_mag_db(h, g, L, D):
    """|H·G| de la cadena (sin latencias)."""
    n = 1 << 17
    T = np.fft.rfft(h, n) * np.fft.rfft(g, n)
    return np.fft.rfftfreq(n, 1 / FS), db(np.abs(T) + 1e-15)


if __name__ == "__main__":
    # sweep vs Dirac y linealidad
    for name, p in [("crossover", crossover3), ("oversampling", oversampled), ("saturador", saturator)]:
        e_dirac = band_error_db(measure(p), measure(p, method="dirac"))
        e_lin = band_error_db(measure(p, level_db=-18), measure(p, level_db=-30))
        print(f"{name:13} sweep vs Dirac {e_dirac:7.1f} dB   -18 vs -30 dBFS {e_lin:7.1f} dB")
        if p is not saturator:
            assert e_dirac < -40, "el barrido y el Dirac deben dar la misma IR"
            assert e_lin < -60, "plugin lineal: no debe detectarse no linealidad"
        else:
            assert e_lin > -40, "el saturador debe detectarse como no lineal"

    h, res, out = report("crossover LR4 3 bandas (all-pass)", crossover3)
    assert abs(res["modo B"][2] - res["original"][2]) < 0.1, "B debe restaurar el crest factor"
    assert res["modo A"][3] < -40 and res["modo B"][3] < -40, "null de A/B en all-pass"
    assert res["solo plugin"][2] > res["original"][2] + 1, "el crossover debe subir el crest"

    h, res, out = report("oversampling 4x fase mínima", oversampled)
    g, D, L, mask, _ = out["C"]
    f, mag = total_mag_db(h, g, L, D)
    b = (f >= 20) & (f <= 16000)
    print(f"modo C |H·G| 20 Hz-16 kHz: {mag[b].min():+.2f} .. {mag[b].max():+.2f} dB")
    assert np.ptp(mag[b]) < 1.0, "C debe dejar la magnitud plana en banda útil"
    assert res["modo C"][3] < res["solo plugin"][3], "C debe nulear mejor que el plugin solo"
    print("\nOK: todos los asserts pasan")
