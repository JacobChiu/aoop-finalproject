"""
產生內建旋律樂器的音檔和 instruments.json（組員 B 邱禹峰）

    python tools/make_instruments.py

寫出 assets/samples/instruments/ 底下的 .wav 和 instruments.json（44.1 kHz、16-bit、單聲道）。
每個樂器只有一個音（root），其他音高由程式變調，所以 root 一定要對：
寫檔前會用頻譜量一次音高，跟 root 差超過半個半音就停下來報錯；差一點點（例如卡林巴本來就
不是十二平均律）就重新取樣修到剛好，跟別的樂器一起彈才不會走音。

錄音的樂器（第一次執行會下載到 tools/.cache/）：
  * Versilian Community Sample Library（VCSL）—— CC0：平台鋼琴、Yamaha TX81Z 的 FM 電鋼琴與
    Clavi、管風琴、顫音琴、馬林巴、鐵琴、卡林巴、次中音薩克斯風
  * D. Smolken 的低音大提琴撥奏（sfzinstruments/dsmolken.double-bass）—— CC0
  * Jeff Learman 的 Rhodes（sfzinstruments/jlearman.jRhodes3d）—— 音檔是 CC BY 4.0，
    要標作者，README 有寫
"""

import json
from pathlib import Path

import numpy as np

from audio import ASSETS, RATE, load, trim, write
from import_kits import fetch

FOLDER = ASSETS / "instruments"
VCSL = "https://github.com/sgossner/VCSL"
SMOLKEN = "https://github.com/sfzinstruments/dsmolken.double-bass"
LEARMAN = "https://github.com/sfzinstruments/jlearman.jRhodes3d"

CC0_VCSL = "CC0 (Versilian Community Sample Library, https://github.com/sgossner/VCSL)"
CC0_SMOLKEN = "CC0 (D. Smolken, https://github.com/sfzinstruments/dsmolken.double-bass)"
CC_BY_LEARMAN = "CC BY 4.0, Jeff Learman (https://github.com/sfzinstruments/jlearman.jRhodes3d)"

# 原本就有的兩個（不重新產生，只寫進 instruments.json）
ORIGINAL = [
    dict(id="bass", name="Bass", category="bass", file="../bass.wav", root=48, octave=2, gm_program=33,
         about="Round electric bass.", about_zh="圓潤的電貝斯。",
         source="assets/samples (original project sounds)", license="Original work"),
    dict(id="guitar", name="Guitar", category="lead", file="../guitar.wav", root=60, octave=3, gm_program=25,
         about="Plucked acoustic guitar.", about_zh="撥弦的木吉他。",
         source="assets/samples (original project sounds)", license="Original work"),
]


def measured_midi(x):
    """量音高（subharmonic summation）：每個候選頻率 f，把 f、2f、3f…位置的頻譜加起來（越高的泛音權重越小），
    分數最高的就是基頻。只找最強的峰會抓到泛音（低音提琴的基頻比第 3 泛音弱很多）"""
    start = int(np.argmax(np.abs(x) > 0.1 * np.max(np.abs(x)))) + int(0.03 * RATE)
    seg = x[start:start + 32768]
    seg = seg * np.hanning(len(seg))
    spectrum = np.abs(np.fft.rfft(seg, 1 << 18))
    spectrum /= spectrum.max()
    step = RATE / (1 << 18)
    candidates = 30 * 2 ** (np.arange(0, 6 * 240) / 240)   # 30 Hz 起，每 5 cent 一個
    candidates = candidates[candidates < 2000]
    scores = np.zeros(len(candidates))
    for k in range(1, 9):
        idx = np.round(k * candidates / step).astype(int)
        width = np.maximum(1, (k * candidates * 0.003 / step).astype(int))
        ok = idx + width < len(spectrum)
        for j in np.nonzero(ok)[0]:
            scores[j] += 0.86 ** (k - 1) * spectrum[idx[j] - width[j]:idx[j] + width[j] + 1].max()
    best = candidates[int(np.argmax(scores))]
    return 69 + 12 * np.log2(best / 440)


def retune(x, cents):
    """重新取樣把音高往下修 cents 音分（長度會跟著變一點點，跟取樣機一樣）"""
    ratio = 2 ** (-cents / 1200)
    return np.interp(np.arange(0, len(x) - 1, ratio), np.arange(len(x)), x)


def recorded(entry, x, seconds, fade_ms=150):
    midi = measured_midi(trim(x, threshold=0.01))
    if abs(midi - entry["root"]) > 0.5:
        raise SystemExit(f"{entry['id']}: root {entry['root']} but the sample measures {midi:.2f}")
    # 錄音不一定剛好在標準音高上（傳統樂器、管風琴…）：修到剛好是 root，跟其他樂器一起彈才不會走音
    x = retune(x, (midi - entry["root"]) * 100)
    x = trim(x, threshold=0.01, max_seconds=seconds, fade_ms=fade_ms)
    write(FOLDER / entry["file"], x, 0.9)
    print(f"wrote {entry['id']:14s} root {entry['root']} (was {midi:.2f}, now {measured_midi(x):.2f}), "
          f"{len(x) / RATE:.2f} s")
    return entry


def recorded_instruments():
    v = "Chordophones/Zithers/"
    files = fetch(VCSL, [
        v + "Grand Piano, Steinway B/Sus/JHPiano_Sus_Close_C4_vl3_rr1.wav",
        "Electrophones/TX81Z/FM Piano/FMPiano_C4_vl2.wav",
        "Electrophones/TX81Z/Clavisynth/Clavisynth_C2_vl2.wav",
        "Aerophones/Edge-blown Aerophones/Pipe Organ/Quiet/NT5_Man3Quiet_C3_rr1.wav",
        "Idiophones/Struck Idiophones/Vibraphone/Soft Mallets/Vibes_soft_D4_v2_rr1_Main.wav",
        "Idiophones/Struck Idiophones/Marimba/Marimba_hit_Outrigger_C4_med_01.wav",
        "Idiophones/Struck Idiophones/Glockenspiel/glock_medium_C5_01.wav",
        "Idiophones/Plucked Idiophones/Kalimba, Kenya/Mbira6_Normal_MainSpirit_C#4_k2_vl3_rr2.wav",
        "Aerophones/Reed Aerophones/Tenor Saxophone/Non-Vibrato/BrettTenor_NV_Main_C3_vl2_rr1.wav",
    ])
    f = list(files.values())
    bass = list(fetch(SMOLKEN, ["pizz/pizz_c3_fb.wav"]).values())[0]
    rhodes = list(fetch(LEARMAN, ["jRhodes3d-mono/A_055__G3_3.flac"]).values())[0]

    def e(**kw):
        return kw

    out = [
        recorded(e(id="upright_bass", name="Upright Bass", category="bass", file="upright_bass.wav", root=48, octave=2,
                   gm_program=32, about="Plucked double bass. Jazz, soul, lo-fi.",
                   about_zh="撥奏的低音大提琴。爵士、靈魂樂、Lo-fi。", source="D. Smolken (pizz C3)",
                   license=CC0_SMOLKEN), load(bass), 2.5),
        recorded(e(id="rhodes", name="Rhodes", category="keys", file="rhodes.wav", root=55, octave=3, gm_program=4,
                   about="Warm electric piano. Soul, neo-soul, lo-fi, house chords.",
                   about_zh="溫暖的電鋼琴。靈魂樂、Neo-soul、Lo-fi、House 的和弦。", source="jRhodes3d (G3)",
                   license=CC_BY_LEARMAN), load(rhodes), 3.0),
        recorded(e(id="grand_piano", name="Grand Piano", category="keys", file="grand_piano.wav", root=60, octave=3,
                   gm_program=0, about="Steinway B grand piano.", about_zh="Steinway B 平台鋼琴。",
                   source="VCSL Grand Piano, Steinway B (C4)", license=CC0_VCSL), load(f[0]), 3.0),
        recorded(e(id="fm_piano", name="FM Piano", category="keys", file="fm_piano.wav", root=60, octave=3,
                   gm_program=5, about="Yamaha TX81Z FM electric piano. The glassy 80s ballad sound.",
                   about_zh="Yamaha TX81Z 的 FM 電鋼琴。80 年代抒情歌那種透亮的聲音。",
                   source="VCSL TX81Z FM Piano (C4)", license=CC0_VCSL), load(f[1]), 2.5),
        recorded(e(id="clavi", name="Clavi", category="keys", file="clavi.wav", root=60, octave=3, gm_program=7,
                   about="Funky plucked keyboard (TX81Z Clavisynth).", about_zh="很 Funk 的撥弦鍵盤（TX81Z Clavisynth）。",
                   source="VCSL TX81Z Clavisynth (C2)", license=CC0_VCSL), load(f[2]), 1.5),
        recorded(e(id="pipe_organ", name="Pipe Organ", category="keys", file="pipe_organ.wav", root=60, octave=3,
                   gm_program=19, about="Soft pipe organ. Holds as long as the note.",
                   about_zh="柔和的管風琴。音符多長就響多久。", source="VCSL Pipe Organ, quiet (C3)",
                   license=CC0_VCSL), load(f[3]), 3.0, fade_ms=60),
        recorded(e(id="vibraphone", name="Vibraphone", category="mallets", file="vibraphone.wav", root=74, octave=4,
                   gm_program=11, about="Soft-mallet vibraphone. Jazz and lounge.",
                   about_zh="軟槌顫音琴。爵士、Lounge。", source="VCSL Vibraphone, soft mallets (D4)",
                   license=CC0_VCSL), load(f[4]), 3.0),
        recorded(e(id="marimba", name="Marimba", category="mallets", file="marimba.wav", root=72, octave=4,
                   gm_program=12, about="Wooden marimba. Bright, short notes.",
                   about_zh="木頭馬林巴。明亮、短短的音。", source="VCSL Marimba (C4)", license=CC0_VCSL),
                 load(f[5]), 1.5),
        recorded(e(id="glockenspiel", name="Glockenspiel", category="mallets", file="glockenspiel.wav", root=84,
                   octave=5, gm_program=9, about="Little metal bells. Sparkly top lines.",
                   about_zh="小小的鐵片琴。亮晶晶的高音旋律。", source="VCSL Glockenspiel (C5)", license=CC0_VCSL),
                 load(f[6]), 2.0),
        recorded(e(id="kalimba", name="Kalimba", category="mallets", file="kalimba.wav", root=73, octave=4,
                   gm_program=108, about="Kenyan thumb piano. Soft and plucky.",
                   about_zh="肯亞的拇指琴。柔和、顆粒感。", source="VCSL Kalimba, Kenya (key 2, tuned to C#5)", license=CC0_VCSL),
                 load(f[7]), 2.0),
        recorded(e(id="tenor_sax", name="Tenor Sax", category="lead", file="tenor_sax.wav", root=60, octave=3,
                   gm_program=66, about="Tenor saxophone, no vibrato. Holds as long as the note.",
                   about_zh="次中音薩克斯風（沒有抖音）。音符多長就響多久。", source="VCSL Tenor Saxophone (C3)",
                   license=CC0_VCSL), load(f[8]), 3.0, fade_ms=60),
    ]
    return out


def main():
    entries = ORIGINAL + recorded_instruments()
    (FOLDER / "instruments.json").write_text(
        json.dumps({"instruments": entries}, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    print("wrote instruments.json with", len(entries), "instruments")


if __name__ == "__main__":
    main()
