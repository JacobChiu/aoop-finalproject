"""
合成內建鼓組的音檔（組員 B 邱禹峰）

    python tools/make_kits.py

寫出 assets/samples/kits/<鼓組>/ 底下的 .wav 和 kit.json（44.1 kHz、16-bit、單聲道）。

這裡的聲音全部是用數學合成的，不是從別的鼓機取樣，所以沒有版權問題；
每次執行結果都一樣（雜訊用固定的亂數種子）。

數值的出處（README「聲音的參數怎麼來的」有連結）：
  * TR-808：Roland TR-808 Service Notes（1981）裡每個聲音的振盪頻率——
    大鼓 56 Hz；小鼓兩個振盪器 238 / 476 Hz；Tom 90 / 135 / 185 Hz；Conga 185 / 250 / 400 Hz；
    Rim shot 455 + 1667 Hz；Claves 2500 Hz；Cowbell 540 + 800 Hz；
    Hi-hat / 銅鈸是六個方波 205.3 / 304.4 / 369.6 / 522.7 / 540 / 800 Hz
    （Werner、Abel、Smith，〈The TR-808 Cymbal〉，ICMC 2014）。
  * TR-909：大鼓、小鼓、Tom、Rim、Clap 是類比合成；Hi-hat 和銅鈸是 6-bit 取樣
    （Wikipedia「Roland TR-909」）。所以這裡的 909 hi-hat 合成之後再降成 6-bit。
"""

import json

import numpy as np

from audio import (ASSETS, RATE, crush, env, filt, noise, saturate, sine_sweep, t_axis, write)

KITS = ASSETS / "kits"

# 808 的六個方波（Hz）
METAL = [205.3, 304.4, 369.6, 522.7, 540.0, 800.0]


# ---- 基本聲音 ---------------------------------------------------------------------

def kick(length, start, end, sweep, decay, click=0.0, drive=1.0):
    t = t_axis(length)
    x = sine_sweep(t, start, end, sweep) * env(t, decay)
    if click > 0:   # 起音的「喀」：很短的一下雜訊
        x += click * filt(filt(noise(len(t)), "highpass", 1500), "lowpass", 6000) * env(t, 0.003)
    return saturate(x, drive) if drive > 1.0 else x


def snare(length, tones, decay_tone, decay_noise, low, high, noise_level=0.9):
    t = t_axis(length)
    body = sum(np.sin(2 * np.pi * f * t) * (0.6 ** i) for i, f in enumerate(tones)) * env(t, decay_tone)
    wires = filt(noise(len(t)), "bandpass", [low, high]) * env(t, decay_noise)
    return 0.55 * body + noise_level * wires


def metal(length, decay, cutoff, freqs=METAL):
    """808 的金屬聲：六個不和諧的方波疊在一起，再用高通只留亮的部分"""
    t = t_axis(length)
    x = sum(np.sign(np.sin(2 * np.pi * f * t)) for f in freqs) / len(freqs)
    x = filt(filt(x, "bandpass", [cutoff * 0.6, min(cutoff * 2.2, 20000)]), "highpass", cutoff, order=4)
    return x * env(t, decay)


def clap(length, tail, center, gaps=(0.0, 0.011, 0.022, 0.031)):
    """幾個人拍手不完全同時：幾次很短的雜訊爆發 + 一段尾巴（808 的鋸齒波包絡）"""
    t = t_axis(length)
    bursts = np.zeros(len(t))
    for offset in gaps:
        bursts += env(np.clip(t - offset, 0, None), 0.006) * (t >= offset)
    last = gaps[-1]
    shape = bursts + 0.6 * env(np.clip(t - last, 0, None), tail) * (t >= last)
    return filt(noise(len(t)), "bandpass", [center * 0.7, center * 1.5]) * shape


def tone(length, freq, decay, bend=0.0, bend_time=0.02):
    """音高一開始高一點、很快回到 freq 的正弦波（Tom、Conga）"""
    t = t_axis(length)
    return sine_sweep(t, freq * (1 + bend), freq, bend_time) * env(t, decay)


def two_osc(length, f1, f2, decay, band, square=False):
    """兩個振盪器 + 帶通（808 的 cowbell、rim shot）"""
    t = t_axis(length)
    wave = (lambda f: np.sign(np.sin(2 * np.pi * f * t))) if square else (lambda f: np.sin(2 * np.pi * f * t))
    x = wave(f1) + wave(f2)
    return filt(x, "bandpass", band) * env(t, decay)


def shaker(length, attack, decay, cutoff):
    """沙鈴：高通後的雜訊，起音稍微慢一點（808 maracas）"""
    t = t_axis(length)
    rise = np.clip(t / attack, 0, 1)
    return filt(noise(len(t)), "highpass", cutoff, order=4) * rise * env(t, decay)


def crash(length, decay, cutoff):
    t = t_axis(length)
    x = metal(length, decay, cutoff) + 0.5 * filt(noise(len(t)), "highpass", cutoff * 0.8) * env(t, decay * 0.8)
    return x


# ---- 鼓組 -------------------------------------------------------------------------

def tr808():
    """TR-808（1980）：頻率照 Service Notes"""
    return [
        ("kick", "Kick", kick(1.2, 56 * 1.6, 56, 0.035, 0.42)),
        ("snare", "Snare", snare(0.4, [238, 476], 0.07, 0.13, 1800, 9000)),
        ("rim", "Rim Shot", filt(two_osc(0.08, 455, 1667, 0.012, [400, 3000]), "highpass", 450)),
        ("clap", "Clap", clap(0.5, 0.13, 1100)),
        ("closed_hat", "Hi-Hat", metal(0.15, 0.028, 7000)),
        ("open_hat", "Open Hat", metal(0.8, 0.22, 7000)),
        ("crash", "Cymbal", crash(2.0, 0.6, 5500)),
        ("low_tom", "Low Tom", tone(0.8, 90, 0.26, bend=0.25)),
        ("tom", "Mid Tom", tone(0.7, 135, 0.22, bend=0.25)),
        ("high_tom", "High Tom", tone(0.6, 185, 0.18, bend=0.25)),
        ("cowbell", "Cowbell", two_osc(0.5, 540, 800, 0.11, [500, 1100], square=True)),
        ("high_conga", "Hi Conga", tone(0.35, 400, 0.08, bend=0.1)),
        ("low_conga", "Low Conga", tone(0.45, 185, 0.12, bend=0.1)),
        ("shaker", "Maracas", shaker(0.12, 0.008, 0.02, 6000)),
        ("clave", "Claves", tone(0.12, 2500, 0.02)),
    ]


def tr909():
    """TR-909（1983）：大鼓、小鼓、Tom 類比；hi-hat、銅鈸是 6-bit 取樣"""
    six_bit = lambda x: crush(x / np.max(np.abs(x)), 6, RATE)
    return [
        ("kick", "Kick", kick(0.6, 230, 52, 0.018, 0.2, click=0.35, drive=1.6)),
        ("snare", "Snare", snare(0.3, [180, 330], 0.05, 0.11, 2500, 13000, noise_level=1.1)),
        ("rim", "Rim Shot", filt(two_osc(0.06, 500, 1800, 0.008, [500, 5000]), "highpass", 500)),
        ("clap", "Clap", clap(0.4, 0.09, 1400, gaps=(0.0, 0.009, 0.019, 0.027))),
        ("closed_hat", "Hi-Hat", six_bit(metal(0.12, 0.022, 8500))),
        ("open_hat", "Open Hat", six_bit(metal(0.7, 0.2, 8500))),
        ("crash", "Crash", six_bit(crash(1.8, 0.55, 6000))),
        ("ride", "Ride", six_bit(metal(1.5, 0.5, 4500, freqs=[310.0, 456.0, 587.0, 761.0, 873.0, 1021.0]))),
        ("low_tom", "Low Tom", tone(0.6, 100, 0.2, bend=0.6, bend_time=0.04)),
        ("tom", "Mid Tom", tone(0.5, 150, 0.17, bend=0.6, bend_time=0.04)),
        ("high_tom", "High Tom", tone(0.45, 200, 0.14, bend=0.6, bend_time=0.04)),
    ]










# 每種聲音的音量（最大值）：大鼓最大聲，hi-hat 小聲一點，疊在一起才平衡
LEVEL = {"kick": 0.92, "snare": 0.75, "rim": 0.6, "clap": 0.7, "closed_hat": 0.45, "open_hat": 0.45,
         "crash": 0.5, "ride": 0.45, "low_tom": 0.8, "tom": 0.8, "high_tom": 0.78, "cowbell": 0.55,
         "high_conga": 0.65, "low_conga": 0.7, "shaker": 0.4, "clave": 0.5}


# 鼓組的介紹（顯示在鼓組選單）。source / license 寫進 kit.json，README 也有
INFO = {
    "808": dict(name="TR-808", maker="Roland", year=1980,
                about="Booming analog kick, snappy snare and the famous cowbell. Hip-hop and electro.",
                about_zh="低沉的類比大鼓、清脆小鼓和招牌 cowbell。嘻哈、Electro。",
                make=tr808),
    "909": dict(name="TR-909", maker="Roland", year=1983,
                about="Punchy analog kick with sampled 6-bit cymbals. The sound of house and techno.",
                about_zh="有力的類比大鼓，加上 6-bit 取樣的銅鈸。House 和 Techno 的聲音。",
                make=tr909),
}


def write_kit(kit_id, info, sounds, source, license_name):
    folder = KITS / kit_id
    entries = []
    for role, name, x in sounds:
        write(folder / f"{role}.wav", x, LEVEL[role])
        entries.append({"role": role, "file": f"{role}.wav", "name": name})
    manifest = {k: info[k] for k in ("name", "maker", "year", "about", "about_zh")}
    manifest.update(source=source, license=license_name, sounds=entries)
    (folder / "kit.json").write_text(json.dumps(manifest, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")


def main():
    for kit_id, info in INFO.items():
        write_kit(kit_id, info, info["make"](), "tools/make_kits.py (synthesized)", "Original work (no samples)")
        print("wrote", kit_id)


if __name__ == "__main__":
    main()
