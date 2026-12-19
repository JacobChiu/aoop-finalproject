"""
產生 / 整理音檔用的共用小工具（組員 B 邱禹峰）

make_kits.py、import_kits.py、make_instruments.py 都會用到。
輸出一律是 44.1 kHz、16-bit、單聲道的 .wav，跟程式原本的音檔一樣。
讀檔交給 ffmpeg（.wav / .flac 都可以，順便轉成 44.1 kHz 單聲道）。
"""

import subprocess
import wave
from pathlib import Path

import numpy as np
from scipy.signal import butter, sosfilt

RATE = 44100
ASSETS = Path(__file__).resolve().parent.parent / "assets" / "samples"


# ---- 讀 / 寫 -------------------------------------------------------------------

def load(path):
    """讀任何 ffmpeg 讀得懂的音檔，轉成 44.1 kHz 單聲道 float（-1 ~ 1）"""
    raw = subprocess.run(
        ["ffmpeg", "-v", "error", "-i", str(path), "-ac", "1", "-ar", str(RATE), "-f", "f32le", "-"],
        capture_output=True, check=True).stdout
    return np.frombuffer(raw, dtype=np.float32).astype(np.float64)


def write(path, x, peak=0.9):
    """把聲音調到最大值 = peak，結尾淡出，寫成 16-bit 單聲道 wav"""
    x = np.asarray(x, dtype=np.float64)
    x = fade_out(normalize(x, peak), 4)
    path = Path(path)
    path.parent.mkdir(parents=True, exist_ok=True)
    pcm = (np.clip(x, -1, 1) * 32767).astype("<i2")
    with wave.open(str(path), "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(RATE)
        w.writeframes(pcm.tobytes())


# ---- 基本處理 -----------------------------------------------------------------

def t_axis(seconds):
    return np.arange(int(seconds * RATE)) / RATE


def normalize(x, peak=0.9):
    return x / max(1e-9, np.max(np.abs(x))) * peak


def fade_out(x, ms):
    """最後幾毫秒淡出，結尾才不會「喀」一聲"""
    x = np.array(x, dtype=np.float64)
    n = min(len(x), int(RATE * ms / 1000))
    if n > 0:
        x[-n:] *= np.linspace(1, 0, n)
    return x


def trim(x, threshold=0.02, max_seconds=None, fade_ms=30, pre_ms=1):
    """去掉開頭的空白（留 pre_ms 毫秒），太長就截斷並淡出，結尾的空白也去掉"""
    level = np.abs(x) / max(1e-9, np.max(np.abs(x)))
    start = max(0, int(np.argmax(level > threshold)) - int(RATE * pre_ms / 1000))
    loud = np.nonzero(level > threshold * 0.05)[0]
    end = int(loud[-1]) + 1 if len(loud) else len(x)
    x = x[start:end]
    if max_seconds is not None and len(x) > max_seconds * RATE:
        x = fade_out(x[: int(max_seconds * RATE)], fade_ms)
    return fade_out(x, 4)


def env(t, decay):
    """指數衰減：decay 秒後剩下約 1/e"""
    return np.exp(-t / decay)


def filt(x, kind, freq, order=2):
    if isinstance(freq, (list, tuple)):
        sos = butter(order, [f / (RATE / 2) for f in freq], btype=kind, output="sos")
    else:
        sos = butter(order, freq / (RATE / 2), btype=kind, output="sos")
    return sosfilt(sos, x)


_rng = np.random.default_rng(808)   # 固定種子：每次產生的檔案都一樣


def noise(n):
    return _rng.uniform(-1.0, 1.0, n)


def sine_sweep(t, start, end, sweep):
    """音高從 start 往 end 滑（sweep 秒內），回傳正弦波"""
    freq = end + (start - end) * np.exp(-t / sweep)
    return np.sin(2 * np.pi * np.cumsum(freq) / RATE)


def saturate(x, drive):
    """tanh 飽和：drive 越大越髒"""
    return np.tanh(x * drive) / np.tanh(drive)


def crush(x, bits, rate, filter_hz=None):
    """降低取樣精度與取樣率（drop-sample：直接重複同一個值，跟老取樣機一樣會有疊頻）"""
    step = RATE / rate
    idx = (np.floor(np.arange(len(x)) / step) * step).astype(int)
    held = x[np.clip(idx, 0, len(x) - 1)]
    levels = 2 ** (bits - 1)
    out = np.round(held * levels) / levels
    return filt(out, "lowpass", filter_hz) if filter_hz else out
