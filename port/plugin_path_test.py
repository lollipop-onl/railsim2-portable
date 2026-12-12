"""Run the game twice with a CP932 plugin in a UTF-8 distribution copy."""
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile


def replace(path, old, new):
    data = path.read_bytes()
    before = old.encode("cp932")
    if before not in data:
        raise RuntimeError(f"missing fixture reference {old} in {path}")
    path.write_bytes(data.replace(before, new.encode("cp932")))


def test(root, sample, roundtrip, png):
    # The final CP932 byte in each name is 0x5c, also a Windows separator.
    plugin = "\u5916\u90e8\u30bd"
    model = "\u8eca\u4f53\u30bd.x"
    image = "\u753b\u50cf\u30bd.png"
    audio = "\u97f3\u30bd.wav"
    folder = "\u30bd"
    train = root / "Train" / plugin
    # Keep the bundled plugin for other models' shared parts and icons.
    shutil.copytree(root / "Train/Aizentranza01", train)
    layout = root / "Layout/Sample.rs2"
    replace(layout, "Aizentranza01", plugin)
    replace(train / "Train2.txt", "Body.x", model[:-1] + "X")
    (train / "Train2.txt").rename(train / "train2.txt")
    (train / "Body.x").rename(train / model)
    (train / folder).mkdir()
    (train / "Face1.png").rename(train / folder / image)
    replace(train / model, "Face1.png", folder + "\\\\" + image)
    rail = root / "Rail/Default_JR_Narrow"
    (rail.parent / folder).mkdir()
    shutil.copyfile(rail / "Wheel.wav", rail.parent / folder / audio)
    replace(rail / "Rail2.txt", "Wheel.wav", f"..\\{folder}\\{audio.upper()}")

    # The IDs-only CLI and the full game enumerate plugins independently.
    subprocess.run([roundtrip, layout, root / "Layout/copy.rs2"], check=True, timeout=60)
    environment = dict(os.environ, RS2_NULL_DEVICE="1", RS2_TEST_PRESETS="1")
    reference = f'TrainPlugin = "{plugin}";'.encode("cp932")
    expected = layout.read_bytes().count(reference)
    for args in ([], ["reload"]):
        result = subprocess.run([sample, root, *args], cwd=root, env=environment,
                                stderr=subprocess.PIPE, timeout=90)
        if result.returncode:
            errors = [line for line in result.stderr.splitlines() if line.startswith(b"sample:")]
            raise RuntimeError(f"sample {args or 'save'} exited {result.returncode} {errors}")
        # The CPU check preset has no PNG decoder. It must still request the
        # material's exact native path. Runtime builds must also decode it.
        for path, suffix in [(train / folder / image, "ok." if png else ""),
                             (rail.parent / folder / audio, "ok.")]:
            if f"load({path}) ... {suffix}".encode() not in result.stderr:
                raise RuntimeError(f"missing plugin asset {path}")
        saved = root / ("Undo/Verify.rs2" if args else "Layout/\u30bd\u30e9.rs2")
        if not expected or saved.read_bytes().count(reference) != expected:
            raise RuntimeError("saved layout lost CP932 plugin references")
        # First run creates and renames. The second loads and deletes.
        for kind in ["RailwayPluginSet", "TrainGroupTemplate"]:
            preset = root / kind / "\u30e9\u30bd.txt"
            if preset.exists() != (not args) or (root / kind / "\u30bd\u30e9.txt").exists():
                raise RuntimeError(f"unexpected preset after {args or 'save'} in {kind}")


if __name__ == "__main__":
    source, sample, roundtrip, png = sys.argv[1:]
    with tempfile.TemporaryDirectory(dir=Path.cwd()) as work:
        root = Path(work).resolve() / "\u65e5\u672c\u8a9e"
        shutil.copytree(source, root)
        (root / "Config.txt").unlink(missing_ok=True)
        test(root, sample, roundtrip, png == "ON")
