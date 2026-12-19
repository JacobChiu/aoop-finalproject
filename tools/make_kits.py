"""
產生內建鼓組的音檔（組員 B 邱禹峰）

    python tools/make_kits.py

會寫出 assets/samples/kits/<鼓組>/ 底下的 kick / snare / closed_hat / open_hat / clap / tom.wav
（44.1 kHz、16-bit、單聲道）。

所有聲音都是用數學合成的，不是從別的鼓機取樣，所以沒有版權問題；
每次執行結果都一樣（雜訊用固定的亂數種子），可以重新產生。

合成方法（參考類比鼓機的電路概念）：
  * Kick：正弦波，音高從高快速往下掉（像 808 的 bridged-T 振盪器），加上指數衰減
  * Snare：兩個正弦波（鼓皮）+ 濾波後的白雜訊（響線）
  * Hi-hat：六個不和諧頻率的方波疊在一起（808 的金屬聲做法），再用高通濾波只留亮的部分
  * Clap：幾次很短的雜訊爆發（好幾個人拍手不完全同時）+ 一段殘響尾巴
  * Tom：音高往下滑一點的正弦波
三套鼓組用同一組做法，只是參數不同：
  * 808：低沉、尾巴長、圓潤
  * 909：短、有「喀」的起音、比較亮
  * lofi：808 的聲音再降低取樣精度、加一點飽和與低通，像舊錄音帶
"""

from pathlib import Path

import numpy as np
from scipy.signal import butter, sosfilt

RATE = 44100
ROOT = Path(__file__).resolve().parent.parent / "assets" / "samples" / "kits"
rng = np.random.default_rng(808)


def t_axis(seconds):
    return np.arange(int(seconds * RATE)) / RATE


def env(t, decay):
    """指數衰減：decay 秒後剩下約 1/e"""
    return np.exp(-t / decay)


def filt(x, kind, freq, order=2):
    if isinstance(freq, (list, tuple)):
        sos = butter(order, [f / (RATE / 2) for f in freq], btype=kind, output="sos")
    else:
        sos = butter(order, freq / (RATE / 2), btype=kind, output="sos")
    return sosfilt(sos, x)


def sine_sweep(t, start, end, sweep):
    """音高從 start 往 end 滑（sweep 秒內），回傳正弦波"""
    freq = end + (start - end) * np.exp(-t / sweep)
    phase = 2 * np.pi * np.cumsum(freq) / RATE
    return np.sin(phase)


def noise(n):
    return rng.uniform(-1.0, 1.0, n)


def fade_tail(x, ms=4):
    """最後幾毫秒淡出，結尾才不會「喀」一聲"""
    n = min(len(x), int(RATE * ms / 1000))
    x[-n:] *= np.linspace(1, 0, n)
    return x


# ---- 聲音 -------------------------------------------------------------------

def kick(length, start, end, sweep, decay, click=0.0):
    t = t_axis(length)
    x = sine_sweep(t, start, end, sweep) * env(t, decay)
    if click > 0:   # 909 的起音：很短的一下雜訊
        x += click * filt(filt(noise(len(t)), "highpass", 1500), "lowpass", 5000) * env(t, 0.003)
    return x


def snare(length, tone, decay_tone, decay_noise, bright):
    t = t_axis(length)
    body = (np.sin(2 * np.pi * tone * t) + 0.5 * np.sin(2 * np.pi * tone * 1.6 * t)) * env(t, decay_tone)
    wires = filt(noise(len(t)), "bandpass", [1500, bright]) * env(t, decay_noise)
    return 0.55 * body + 0.9 * wires


def hat(length, decay, cutoff):
    t = t_axis(length)
    # 808 的 hi-hat：六個不和諧的方波
    freqs = [205.3, 304.4, 369.6, 522.7, 540.0, 800.0]
    metal = sum(np.sign(np.sin(2 * np.pi * f * 2.0 * t)) for f in freqs) / len(freqs)
    x = filt(metal + 0.35 * noise(len(t)), "highpass", cutoff, order=4)
    return x * env(t, decay)


def clap(length, tail, center):
    t = t_axis(length)
    n = noise(len(t))
    bursts = np.zeros(len(t))
    for offset in (0.0, 0.011, 0.022, 0.031):   # 幾個人拍手，時間差一點點
        bursts += env(np.clip(t - offset, 0, None), 0.006) * (t >= offset)
    x = filt(n, "bandpass", [center * 0.7, center * 1.5]) * (bursts + 0.6 * env(np.clip(t - 0.031, 0, None), tail) * (t >= 0.031))
    return x


def tom(length, start, end, decay):
    t = t_axis(length)
    return sine_sweep(t, start, end, 0.05) * env(t, decay)


def lofi(x, bits=8, rate=11025):
    """降低取樣精度與取樣率、加一點飽和、再低通：像舊錄音帶"""
    step = RATE // rate
    held = np.repeat(x[::step], step)[: len(x)]
    levels = 2 ** (bits - 1)
    crushed = np.round(held * levels) / levels
    warm = np.tanh(crushed * 1.6) / np.tanh(1.6)
    return filt(warm, "lowpass", 5000)


def write(kit, name, x, gain=0.9):
    x = np.asarray(x, dtype=np.float64)
    x = fade_tail(x / max(1e-9, np.max(np.abs(x))) * gain)
    folder = ROOT / kit
    folder.mkdir(parents=True, exist_ok=True)
    pcm = (np.clip(x, -1, 1) * 32767).astype("<i2")
    import wave

    with wave.open(str(folder / f"{name}.wav"), "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(RATE)
        w.writeframes(pcm.tobytes())


# 每種聲音的音量（最大值）：大鼓最大聲，hi-hat 小聲一點，疊在一起才平衡
LEVEL = {"kick": 0.92, "tom": 0.8, "snare": 0.75, "clap": 0.7, "closed_hat": 0.5, "open_hat": 0.5}


def main():
    # 808：低沉、長
    k808 = {
        "kick": kick(0.9, 120, 48, 0.04, 0.35),
        "snare": snare(0.35, 185, 0.06, 0.12, 7000),
        "closed_hat": hat(0.12, 0.025, 7000),
        "open_hat": hat(0.6, 0.18, 7000),
        "clap": clap(0.45, 0.12, 1100),
        "tom": tom(0.6, 170, 110, 0.22),
    }
    # 909：短、亮、有起音
    k909 = {
        "kick": kick(0.5, 220, 55, 0.02, 0.16, click=0.25),
        "snare": snare(0.25, 220, 0.04, 0.09, 11000),
        "closed_hat": hat(0.08, 0.018, 9000),
        "open_hat": hat(0.45, 0.13, 9000),
        "clap": clap(0.35, 0.08, 1400),
        "tom": tom(0.4, 240, 160, 0.14),
    }
    for name, x in k808.items():
        write("808", name, x, LEVEL[name])
    for name, x in k909.items():
        write("909", name, x, LEVEL[name])
    for name, x in k808.items():   # Lo-fi：808 的聲音處理過
        write("lofi", name, lofi(x / np.max(np.abs(x))), LEVEL[name])
    print("wrote", sorted(str(p.relative_to(ROOT.parent)) for p in ROOT.rglob("*.wav")))


if __name__ == "__main__":
    main()
