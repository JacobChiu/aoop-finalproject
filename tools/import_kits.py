"""
把公開授權的真實錄音整理成內建鼓組（組員 B 邱禹峰）

    python tools/import_kits.py

第一次執行會從 GitHub 下載原始音檔到 tools/.cache/（不會 commit），
再剪掉前後的空白、太長的截斷淡出、調整音量，寫成 assets/samples/kits/<鼓組>/ 的 .wav 和 kit.json。

來源與授權（README 也有）：
  * Maestro Rhythm King MRK-2、Roland CR-78、LinnDrum、Roland TR-505：
    oramics/sampled 的 DM/ 資料夾，每個鼓組的 README 標示 Public Domain。
    （同一個 repo 的 TR-808 / TR-909 錄音沒有寫授權，所以不用，808 / 909 改成自己合成。）
"""

import json
import subprocess
from pathlib import Path

from audio import ASSETS, load, trim, write
from make_kits import LEVEL

KITS = ASSETS / "kits"
CACHE = Path(__file__).resolve().parent / ".cache"

SAMPLED = "https://github.com/oramics/sampled"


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


if __name__ == "__main__":
    main()
