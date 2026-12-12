"""Save targets and error recovery using the game file menu."""
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile


def exercise(root, executable, scenario, expected):
    config = root / "Config.txt"
    config.unlink(missing_ok=True)
    result = subprocess.run([executable, root, scenario], cwd=root, env=dict(os.environ, RS2_NULL_DEVICE="1"),
                            timeout=90, stderr=subprocess.PIPE)
    if result.returncode:
        raise RuntimeError(f"{scenario} exited {result.returncode} {result.stderr[-300:]}")
    if f'LastFile = "{expected}";'.encode() not in config.read_bytes():
        raise RuntimeError(f"wrong LastFile after {scenario}")
    if any((root / "Undo").glob("OpenRecovery*.rs2")):
        raise RuntimeError("retained temporary recovery file")


if __name__ == "__main__":
    with tempfile.TemporaryDirectory(dir=Path.cwd()) as temp:
        root = Path(temp) / "RailSim2"
        shutil.copytree(sys.argv[1], root)
        layout = root / "Layout"
        sample = layout / "Sample.rs2"
        original = sample.read_bytes()
        (layout / "Other.rs2").write_bytes(original)
        exercise(root, sys.argv[2], "menu", "")
        if any((layout / name).exists() for name in ["Other.rs2", "Renamed.rs2", "Saved.rs2"]):
            raise RuntimeError("menu rename or delete failed")
        exercise(root, sys.argv[2], "missing", "Sample.rs2")
        exercise(root, sys.argv[2], "undo", "Sample.rs2")
        # Damage after the preview header, including a cut in the last block.
        for scenario, broken in [
            ("truncated", original[:240]),
            ("window", original[:-40]),
            ("time", re.sub(rb"TimeScale = \d+;", b"TimeScale = 10;", original, count=1)),
            ("scene", re.sub(rb"CurrentScene = \w+;", b"CurrentScene = 00000000;", original, count=1)),
        ]:
            (layout / "Broken.rs2").write_bytes(broken)
            exercise(root, sys.argv[2], scenario, "Sample.rs2")
            if sample.read_bytes() != original or (layout / "Broken.rs2").read_bytes() != broken:
                raise RuntimeError("failed open changed the original files")
        sample.write_bytes(original[:-40])
        exercise(root, sys.argv[2], "startup", "")
