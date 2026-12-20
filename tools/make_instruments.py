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

合成的樂器（原創，沒有取樣）：808 Bass、Acid Bass、Log Drum、808 Cowbell、Synth Lead、Pad、
Pluck、Drawbar Organ、FM Bell、Chord Stab。做法寫在每個函式旁邊。
"""

import json
from pathlib import Path

import numpy as np
from scipy.signal import butter, sosfilt

from audio import ASSETS, RATE, env, filt, load, saturate, t_axis, trim, write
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


# ---- 合成的樂器 -------------------------------------------------------------------
# 每個都直接在 root 的頻率上合成，所以不用量音高

def hz(midi):
    return 440.0 * 2 ** ((midi - 69) / 12)


def saw(freq, t, detune_cents=0.0):
    f = freq * 2 ** (detune_cents / 1200)
    return 2 * ((f * t) % 1.0) - 1


def adsr(t, attack, release_start, release):
    """起音 attack 秒線性上去、維持、release_start 秒後 release 秒內淡出"""
    up = np.clip(t / max(attack, 1e-4), 0, 1)
    down = np.clip(1 - (t - release_start) / release, 0, 1)
    return up * down


def bass_808(root):
    """808 Bass：拉長的 808 大鼓，音高一開始高一點、很快落到 root，再加一點飽和讓小喇叭也聽得到"""
    t = t_axis(2.5)
    f = hz(root)
    freq = f + f * 0.5 * np.exp(-t / 0.03)
    x = np.sin(2 * np.pi * np.cumsum(freq) / RATE) * env(t, 1.2)
    return saturate(x, 2.0)


def acid_bass(root):
    """Acid Bass：鋸齒波 + 有共振的低通，濾波器很快關起來（TB-303 那種「嘰嘰」的聲音）"""
    t = t_axis(1.0)
    x = saw(hz(root), t)
    out = np.zeros_like(x)
    # 二階低通，截止頻率每 64 個取樣更新一次（從 3 kHz 往 300 Hz 掉），濾波器狀態接著用才不會有爆音
    block = 64
    zi = np.zeros((1, 2))
    for i in range(0, len(x), block):
        cutoff = 300 + 2700 * np.exp(-t[i] / 0.12)
        sos = butter(2, cutoff / (RATE / 2), btype="lowpass", output="sos")
        out[i:i + block], zi = sosfilt(sos, x[i:i + block], zi=zi)
    # 共振：把第 3~6 泛音附近補強，聽起來像濾波器在「叫」
    peak = filt(out, "bandpass", [hz(root) * 3, hz(root) * 6])
    return saturate((out + 0.8 * peak) * env(t, 0.5), 1.5)


def log_drum(root):
    """Log Drum：兩個運算子的 FM（跟 FL Studio 的 DX10 一樣是 FM 合成），
    調變量很快消失 → 開頭是木頭敲擊的「咚」，後面是圓圓的低音；音高開頭稍微往下滑"""
    t = t_axis(1.2)
    f = hz(root)
    freq = f * (1 + 0.25 * np.exp(-t / 0.02))
    phase = 2 * np.pi * np.cumsum(freq) / RATE
    index = 3.0 * np.exp(-t / 0.035)
    x = np.sin(phase + index * np.sin(phase * 1.0))
    return saturate(x * env(t, 0.45), 1.4)


def cowbell_808(root):
    """808 Cowbell（可以彈旋律）：808 的兩個方波（540 : 800 Hz 的比例）+ 帶通，
    低的那個方波放在 root 上。Phonk 拿它當主旋律"""
    t = t_axis(0.9)
    f1 = hz(root)
    f2 = f1 * 800 / 540
    x = np.sign(np.sin(2 * np.pi * f1 * t)) + np.sign(np.sin(2 * np.pi * f2 * t))
    x = filt(x, "bandpass", [f1 * 0.85, f2 * 1.6])
    return saturate(x * (0.6 * env(t, 0.06) + 0.4 * env(t, 0.35)), 1.8)


def synth_lead(root):
    """Synth Lead：兩個稍微走音的鋸齒波 + 一個方波，低通讓它不刺耳"""
    t = t_axis(3.0)
    f = hz(root)
    x = saw(f, t, -7) + saw(f, t, 7) + 0.4 * np.sign(np.sin(2 * np.pi * f * t))
    x = filt(x, "lowpass", 4500)
    return x * adsr(t, 0.01, 2.85, 0.15)


def pad(root):
    """Pad：七個稍微走音的鋸齒波疊在一起（supersaw），慢慢進來，低通讓它柔和"""
    t = t_axis(3.0)
    f = hz(root)
    detunes = [-24, -15, -7, 0, 7, 15, 24]
    x = sum(saw(f, t, d) for d in detunes) / len(detunes)
    x = filt(x, "lowpass", 2500)
    return x * adsr(t, 0.35, 2.6, 0.4)


def pluck(root):
    """Pluck：Karplus-Strong 撥弦——一小段雜訊在延遲線裡一直被平均，高頻慢慢消失，像撥一根弦"""
    n = int(1.6 * RATE)
    period = RATE / hz(root)
    length = int(period)
    frac = period - length
    rng = np.random.default_rng(60)
    buf = list(rng.uniform(-1, 1, length + 2))
    out = np.zeros(n)
    for i in range(n):
        a = buf[i]
        b = buf[i + 1]
        c = buf[i + 2] if i + 2 < len(buf) else b
        sample = (1 - frac) * a + frac * b   # 小數長度：內插讓音高準確
        out[i] = sample
        buf.append(0.996 * 0.5 * (sample + ((1 - frac) * b + frac * c)))
    return filt(out, "highpass", 40)


def drawbar_organ(root):
    """Drawbar Organ：Hammond 拉桿 16'、5⅓'、8' 全拉（888000000），也就是基音的 1/2、3/2、1 倍的正弦波，
    加上一點點按鍵的「喀」聲"""
    t = t_axis(3.0)
    f = hz(root)
    x = sum(np.sin(2 * np.pi * f * r * t) for r in (0.5, 1.5, 1.0))
    click = filt(np.random.default_rng(7).uniform(-1, 1, len(t)), "highpass", 2000) * env(t, 0.004)
    return (x / 3 + 0.15 * click) * adsr(t, 0.005, 2.9, 0.1)


def fm_bell(root):
    """FM Bell：載波 : 調變 = 1 : 3.5 的 FM（不是整數倍，所以有鐘的金屬感），調變量隨時間變小"""
    t = t_axis(2.5)
    f = hz(root)
    index = 4.0 * env(t, 0.6)
    x = np.sin(2 * np.pi * f * t + index * np.sin(2 * np.pi * f * 3.5 * t))
    return x * env(t, 0.9)


def chord_stab(root):
    """Chord Stab：小七和弦（根音、小三度、五度、小七度）一起彈，濾波器很快關起來，
    House 和 90 年代 rave 常用的「和弦打擊」。每個音符就是一整個和弦"""
    t = t_axis(1.0)
    f = hz(root)
    x = sum(saw(f * 2 ** (n / 12), t) for n in (0, 3, 7, 10)) / 4
    out = np.zeros_like(x)
    block = 128
    for i in range(0, len(x), block):
        cutoff = 500 + 5000 * np.exp(-t[i] / 0.08)
        out[i:i + block] = filt(x[max(0, i - 512):i + block], "lowpass", cutoff)[-len(x[i:i + block]):]
    return out * env(t, 0.25)


SYNTH_LICENSE = "Original work (synthesized by tools/make_instruments.py)"


def synth_instruments():
    def e(fn, **kw):
        kw.update(source="Synthesized", license=SYNTH_LICENSE)
        write(FOLDER / kw["file"], fn(kw["root"]), 0.9)
        print(f"wrote {kw['id']:14s} root {kw['root']} (synthesized)")
        return kw

    return [
        e(bass_808, id="bass_808", name="808 Bass", category="bass", file="bass_808.wav", root=36, octave=1,
          gm_program=38, about="Long booming 808 bass. Trap, drill, phonk.",
          about_zh="長長的 808 低音。Trap、Drill、Phonk。"),
        e(acid_bass, id="acid_bass", name="Acid Bass", category="bass", file="acid_bass.wav", root=36, octave=1,
          gm_program=39, about="Squelchy saw bass with a resonant filter, in the style of the TB-303.",
          about_zh="帶共振濾波的鋸齒波低音，TB-303 的那種「嘰嘰」聲。"),
        e(log_drum, id="log_drum", name="Log Drum", category="bass", file="log_drum.wav", root=36, octave=1,
          gm_program=116, about="Woody FM bass that plays the bassline in amapiano.",
          about_zh="木頭敲擊感的 FM 低音，Amapiano 的低音線。"),
        e(drawbar_organ, id="drawbar_organ", name="Drawbar Organ", category="keys", file="drawbar_organ.wav", root=60,
          octave=3, gm_program=16, about="Hammond-style organ, drawbars 888000000.",
          about_zh="Hammond 風格的電風琴（拉桿 888000000）。"),
        e(fm_bell, id="fm_bell", name="FM Bell", category="mallets", file="fm_bell.wav", root=72, octave=4,
          gm_program=14, about="Glassy FM bell (1 : 3.5 ratio).", about_zh="透亮的 FM 鐘聲（1 : 3.5）。"),
        e(pad, id="pad", name="Pad", category="synth", file="pad.wav", root=60, octave=3, gm_program=90,
          about="Soft supersaw pad that fades in. Holds as long as the note.",
          about_zh="柔和的 supersaw 鋪底，慢慢進來，音符多長就響多久。"),
        e(pluck, id="pluck", name="Pluck", category="synth", file="pluck.wav", root=60, octave=3, gm_program=46,
          about="Plucked string made with Karplus-Strong synthesis.",
          about_zh="用 Karplus-Strong 合成的撥弦聲。"),
        e(chord_stab, id="chord_stab", name="Chord Stab", category="synth", file="chord_stab.wav", root=60,
          octave=3, gm_program=62, about="A whole minor-7 chord on every note. House and rave stabs.",
          about_zh="每個音符就是一整個小七和弦。House、Rave 的和弦打擊。"),
        e(synth_lead, id="synth_lead", name="Synth Lead", category="lead", file="synth_lead.wav", root=60, octave=4,
          gm_program=81, about="Bright detuned saw lead.", about_zh="明亮、稍微走音的鋸齒波主旋律。"),
        e(cowbell_808, id="cowbell_808", name="808 Cowbell", category="lead", file="cowbell_808.wav", root=72,
          octave=4, gm_program=113, about="The 808 cowbell, playable as a melody. Phonk.",
          about_zh="可以彈旋律的 808 cowbell。Phonk。"),
    ]


# 音符放開後還響幾秒（release）。程式會在音符結束時照這個時間淡出，長音才不會在小節線被硬切。
#  * 有 SFZ 設定可以查的，直接用原作者寫的 ampeg_release：
#    Rhodes 在 G3 附近是 0.4 秒（jRhodes3d-mono-flac.sfz），低音大提琴撥奏 0.3 秒（d_smolken_rubner_bass_pizz.sfz）
#  * 其他照樂器本身的構造：
#    - 有制音器的鍵盤（鋼琴、電鋼琴、Clavi）跟 Rhodes 一樣 0.4 秒
#    - 管風琴、電風琴放開就停（沒有琴弦或琴鍵在振動），0.05 秒
#    - 管樂、合成器主旋律 0.15 秒（跟 Synth Lead 合成時自己的 release 一樣）
#    - 沒有制音器的敲擊和撥弦樂器（馬林巴、鐵琴、卡林巴、顫音琴、Pluck、FM Bell）放開也會繼續響：
#      用最大值 3 秒，讓取樣自己響完
#    - Pad 合成時的 release 是 0.4 秒，這裡一樣
RELEASE = {
    "bass": 0.3, "guitar": 0.4, "upright_bass": 0.3,
    "rhodes": 0.4, "grand_piano": 0.4, "fm_piano": 0.4, "clavi": 0.4,
    "pipe_organ": 0.05, "drawbar_organ": 0.05,
    "vibraphone": 3.0, "marimba": 3.0, "glockenspiel": 3.0, "kalimba": 3.0, "fm_bell": 3.0, "pluck": 3.0,
    "tenor_sax": 0.15, "synth_lead": 0.15,
    "bass_808": 0.3, "acid_bass": 0.1, "log_drum": 0.3, "cowbell_808": 0.3,
    "pad": 0.4, "chord_stab": 0.2,
}


def main():
    entries = ORIGINAL + recorded_instruments() + synth_instruments()
    for entry in entries:
        entry["release"] = RELEASE[entry["id"]]
    (FOLDER / "instruments.json").write_text(
        json.dumps({"instruments": entries}, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    print("wrote instruments.json with", len(entries), "instruments")


if __name__ == "__main__":
    main()
