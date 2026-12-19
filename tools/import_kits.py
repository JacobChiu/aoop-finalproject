"""
把公開授權的真實錄音整理成內建鼓組（組員 B 邱禹峰）

    python tools/import_kits.py

第一次執行會從 GitHub 下載原始音檔到 tools/.cache/（不會 commit），
再剪掉前後的空白、太長的截斷淡出、調整音量，寫成 assets/samples/kits/<鼓組>/ 的 .wav 和 kit.json。

來源與授權（README 也有）：
  * Maestro Rhythm King MRK-2、Roland CR-78、LinnDrum、Roland TR-505：
    oramics/sampled 的 DM/ 資料夾，每個鼓組的 README 標示 Public Domain。
    （同一個 repo 的 TR-808 / TR-909 錄音沒有寫授權，所以不用，808 / 909 改成自己合成。）
  * 原聲鼓：Versilian Community Sample Library（VCSL），CC0。
  * SP-1200 風格、Lo-fi：上面的原聲鼓再加工（不是 E-mu 的音色）。
    SP-1200：12-bit、26.04 kHz、drop-sample（Wikipedia「E-mu SP-1200」、Rossum Electro-Music 的規格表）。
"""

import json
import subprocess
from pathlib import Path

import numpy as np

from audio import ASSETS, RATE, crush, filt, load, saturate, trim, write
from make_kits import LEVEL

KITS = ASSETS / "kits"
CACHE = Path(__file__).resolve().parent / ".cache"

SAMPLED = "https://github.com/oramics/sampled"
VCSL = "https://github.com/sgossner/VCSL"


def fetch(url, paths):
    """只下載需要的檔案（blobless clone + git show），放在 tools/.cache/<repo>/"""
    folder = CACHE / url.rstrip("/").split("/")[-1]
    if not (folder / ".git").exists():
        folder.parent.mkdir(parents=True, exist_ok=True)
        subprocess.run(["git", "clone", "-q", "--depth", "1", "--filter=blob:none", "--no-checkout", url, str(folder)],
                       check=True)
    out = {}
    for path in paths:
        target = folder / "files" / path
        if not target.exists():
            target.parent.mkdir(parents=True, exist_ok=True)
            data = subprocess.run(["git", "-C", str(folder), "show", f"HEAD:{path}"], capture_output=True,
                                  check=True).stdout
            target.write_bytes(data)
        out[path] = target
    return out


def write_kit(kit_id, info, sounds):
    """sounds：[(role, 顯示名稱, 聲音)]"""
    folder = KITS / kit_id
    entries = []
    for role, name, x in sounds:
        write(folder / f"{role}.wav", x, LEVEL[role])
        entries.append({"role": role, "file": f"{role}.wav", "name": name})
    manifest = dict(info)
    manifest["sounds"] = entries
    (folder / "kit.json").write_text(json.dumps(manifest, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    print("wrote", kit_id, len(entries), "sounds")


# 每種聲音最長幾秒（太長的截斷淡出，鼓聲用不到那麼長）
MAX_SECONDS = {"crash": 2.5, "ride": 2.0, "open_hat": 1.0, "kick": 0.8, "low_tom": 0.9, "tom": 0.8,
               "high_tom": 0.7, "low_conga": 0.8}


def drum_machine(kit_id, folder, mapping, info):
    paths = [f"DM/{folder}/samples/{file}" for _, _, file in mapping]
    files = fetch(SAMPLED, paths)
    sounds = []
    for (role, name, file), path in zip(mapping, paths):
        x = trim(load(files[path]), max_seconds=MAX_SECONDS.get(role, 1.5))
        sounds.append((role, name, x))
    write_kit(kit_id, info, sounds)


def pitch(x, semitones):
    """重新取樣改音高（長度也會跟著變，跟取樣機一樣）"""
    ratio = 2 ** (semitones / 12)
    idx = np.arange(0, len(x) - 1, ratio)
    return np.interp(idx, np.arange(len(x)), x)


def acoustic_sounds():
    base = "Membranophones/Struck Membranophones/"
    idio = "Idiophones/Struck Idiophones/"
    mapping = [
        ("kick", "Kick", base + "Bass Drum 2/bassdrum_hit_ff.wav"),
        ("snare", "Snare", base + "Snare Drum, Modern 1/Snare2_HitSN_v7_rr1_Mid.wav"),
        ("rim", "Sidestick", base + "Snare Drum, Modern 1/Snare2_stick_v1_rr1_Mid.wav"),
        ("clap", "Clap", idio + "Claps/Clap_rr1.wav"),
        ("closed_hat", "Hi-Hat", idio + "Hi-Hat Cymbal/HiHat_HitC_v3_rr1_Mid.wav"),
        ("open_hat", "Open Hat", idio + "Hi-Hat Cymbal/HiHat_HitO_rr1_Mid.wav"),
        ("crash", "Crash", idio + "Suspended Cymbal 1/susCymb1_hit_f1.wav"),
        ("ride", "Ride", idio + "Suspended Cymbal 1/susCymb1_hit_stick_mp1.wav"),
        ("low_tom", "Low Tom", base + "Tom 2/Stick/TomL_HitS_v3_rr1_Mid.wav"),
        ("high_tom", "High Tom", base + "Tom 1/Stick/TomH_HitS_v3_rr1_Mid.wav"),
        ("cowbell", "Cowbell", idio + "Cowbells/Cowbell1_Normal_v3_rr1_Mid.wav"),
        ("high_conga", "Quinto", base + "Conga/Quinto_HitN_v2_rr1_Sum.wav"),
        ("low_conga", "Tumba", base + "Conga/Tumba_HitN_v2_rr1_Sum.wav"),
        ("shaker", "Shaker", idio + "Shaker, Small/Mid_Shaker_Slap_rr1.wav"),
        ("clave", "Claves", idio + "Claves/Claves1_Hit_v2_rr1_Mid.wav"),
    ]
    files = fetch(VCSL, [p for _, _, p in mapping])
    sounds = {}
    for role, name, path in mapping:
        x = trim(load(files[path]), threshold=0.03, max_seconds=MAX_SECONDS.get(role, 1.5))
        if role == "kick":
            # VCSL 的是樂團用的大鼓：切短一點、加上鼓棒的起音頻段，比較像鼓組的大鼓
            x = filt(x, "highpass", 35) + 0.4 * filt(x, "bandpass", [2000, 5000])
            x = trim(x, max_seconds=0.6, fade_ms=120)
        sounds[role] = (name, x)
    # 中 Tom：VCSL 只有高 / 低兩顆，用低的升 4 個半音（大三度）做出中間那顆
    sounds["tom"] = ("Mid Tom", pitch(sounds["low_tom"][1], 4))
    order = ["kick", "snare", "rim", "clap", "closed_hat", "open_hat", "crash", "ride", "low_tom", "tom",
             "high_tom", "cowbell", "high_conga", "low_conga", "shaker", "clave"]
    return [(role, sounds[role][0], sounds[role][1]) for role in order]


def main():
    pd = "Public Domain (oramics/sampled, https://github.com/oramics/sampled)"
    drum_machine("mrk2", "MRK-2", [
        ("kick", "Kick", "kick.wav"), ("snare", "Snare", "snare.wav"), ("rim", "Wood Block", "block.wav"),
        ("closed_hat", "Hi-Hat", "hihat-closed.wav"), ("open_hat", "Open Hat", "hihat-open.wav"),
        ("crash", "Cymbal", "cymball-long.wav"), ("tom", "Tom", "tom.wav"), ("high_conga", "Bongo", "bongo.wav"),
        ("clave", "Claves", "clave.wav"),
    ], dict(name="Rhythm King MRK-2", maker="Maestro", year=1971,
            about="Early-70s rhythm box, the \"funk box\" heard on Sly & the Family Stone records.",
            about_zh="70 年代初的節奏機，Sly & the Family Stone 唱片裡的「funk box」。",
            source="oramics/sampled DM/MRK-2", license=pd))
    drum_machine("cr78", "CR-78", [
        ("kick", "Kick", "kick.wav"), ("snare", "Snare", "snare.wav"), ("rim", "Rim Shot", "rim.wav"),
        ("closed_hat", "Hi-Hat", "hihat.wav"), ("crash", "Cymbal", "cymbal.wav"), ("cowbell", "Cowbell", "cowbell.wav"),
        ("high_conga", "Bongo", "bongo-h.wav"), ("low_conga", "Conga", "conga-l.wav"),
        ("shaker", "Tambourine", "tamb-short.wav"), ("clave", "Guiro", "guiro-short.wav"),
    ], dict(name="CR-78", maker="Roland", year=1978,
            about="The first programmable rhythm machine with a microprocessor. Soft, vintage pop.",
            about_zh="第一台用微處理器、可以自己編節奏的鼓機。柔和的復古流行。",
            source="oramics/sampled DM/CR-78", license=pd))
    drum_machine("linndrum", "LM-2", [
        ("kick", "Kick", "kick.wav"), ("snare", "Snare", "snare-m.wav"), ("rim", "Sidestick", "stick-m.wav"),
        ("clap", "Clap", "clap.wav"), ("closed_hat", "Hi-Hat", "hihat-closed.wav"),
        ("open_hat", "Open Hat", "hihat-open.wav"), ("crash", "Crash", "crash.wav"), ("ride", "Ride", "ride.wav"),
        ("low_tom", "Low Tom", "tom-l.wav"), ("tom", "Mid Tom", "tom-m.wav"), ("high_tom", "High Tom", "tom-h.wav"),
        ("cowbell", "Cowbell", "cowb.wav"), ("high_conga", "Hi Conga", "conga-h.wav"),
        ("low_conga", "Low Conga", "conga-l.wav"), ("shaker", "Cabasa", "cabasa.wav"),
    ], dict(name="LinnDrum", maker="Linn Electronics", year=1982,
            about="Sampled real drums. The sound of 80s pop.",
            about_zh="用真鼓取樣的鼓機。80 年代流行樂的聲音。",
            source="oramics/sampled DM/LM-2", license=pd))
    drum_machine("tr505", "TR-505", [
        ("kick", "Kick", "tr505-kick.wav"), ("snare", "Snare", "tr505-snare.wav"), ("rim", "Rim Shot", "tr505-rim.wav"),
        ("clap", "Clap", "tr505-clap.wav"), ("closed_hat", "Hi-Hat", "tr505-hihat-closed.wav"),
        ("open_hat", "Open Hat", "tr505-hihat-open.wav"), ("crash", "Crash", "tr505-crash.wav"),
        ("ride", "Ride", "tr505-ride.wav"), ("low_tom", "Low Tom", "tr505-tom-l.wav"),
        ("tom", "Mid Tom", "tr505-tom-m.wav"), ("high_tom", "High Tom", "tr505-tom-h.wav"),
        ("cowbell", "Cowbell", "tr505-cowb-h.wav"), ("high_conga", "Hi Conga", "tr505-conga-h.wav"),
        ("low_conga", "Low Conga", "tr505-conga-l.wav"),
    ], dict(name="TR-505", maker="Roland", year=1986,
            about="Cheap and cheerful digital drums. Late-80s pop and early house.",
            about_zh="便宜好用的數位鼓機。80 年代後期的流行樂和早期 House。",
            source="oramics/sampled DM/TR-505", license=pd))

    acoustic = acoustic_sounds()
    vcsl = "CC0 (Versilian Community Sample Library, https://github.com/sgossner/VCSL)"
    write_kit("acoustic", dict(name="Studio Drums", maker="Acoustic", year=0,
                               about="A real acoustic kit, recorded. Rock, funk, disco, jazz.",
                               about_zh="真的爵士鼓錄音。搖滾、Funk、Disco、爵士。",
                               source="VCSL", license=vcsl), acoustic)

    # SP-1200 風格：原聲鼓 → 12-bit、26.04 kHz、drop-sample，再過一點低通和飽和（類比輸出那一段）
    sp = [(r, n, saturate(crush(x / np.max(np.abs(x)), 12, 26040, filter_hz=11000), 1.4)) for r, n, x in acoustic]
    write_kit("sp1200", dict(name="SP-1200 style", maker="Acoustic, processed", year=1987,
                             about="Acoustic drums run through 12-bit / 26.04 kHz. Gritty golden-age hip-hop.",
                             about_zh="原聲鼓經過 12-bit / 26.04 kHz 處理。粗糙的 90 年代嘻哈。",
                             source="VCSL, processed by tools/import_kits.py", license=vcsl), sp)

    # Lo-fi：原聲鼓 → 22.05 kHz、10-bit、錄音帶的飽和、4.5 kHz 低通（像舊卡帶）
    keep = {"kick", "snare", "rim", "clap", "closed_hat", "open_hat", "ride", "tom", "shaker"}
    lofi = [(r, n, filt(saturate(crush(x / np.max(np.abs(x)), 10, 22050), 2.0), "lowpass", 4500))
            for r, n, x in acoustic if r in keep]
    write_kit("lofi", dict(name="Lo-fi", maker="Acoustic, processed", year=2016,
                           about="Dusty, muffled drums like an old cassette. Lo-fi hip-hop.",
                           about_zh="悶悶的、像舊卡帶的鼓聲。Lo-fi 嘻哈。",
                           source="VCSL, processed by tools/import_kits.py", license=vcsl), lofi)


if __name__ == "__main__":
    main()
