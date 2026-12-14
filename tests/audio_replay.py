"""Check real mixer output at contact and after cutting into a playing sound."""
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import wave


ROOT = Path(__file__).resolve().parents[1]


def listen(path, seat, tick=0):
    output = subprocess.check_output(
        [sys.executable, "tools/uw.py", "listen", "--replay", "scenarios/reach.jsonl",
         "--output", path, "--seat", str(seat), "--from-tick", str(tick)],
        cwd=ROOT, text=True, timeout=60)
    report = json.loads(output)
    assert report["ok"] and report["metrics"]["clipped_samples"] == 0, report
    assert min(report["metrics"]["rms_dbfs"]) > -55, report
    with wave.open(str(path)) as sound:
        assert (sound.getframerate(), sound.getnchannels(), sound.getsampwidth()) == (48000, 2, 2)
        return sound.readframes(sound.getnframes())


with tempfile.TemporaryDirectory() as directory:
    dest = Path(directory)
    start = 1457  # During Mantle's second reach, before the tag at 1463.
    full = listen(dest / "full.wav", 0)
    cut = listen(dest / "cut.wav", 0, start)
    other = listen(dest / "other.wav", 1, start)
    assert cut == full[start * 800 * 4:]
    assert len(cut) == len(other) > 0 and other != cut
    print("Stereo, perspective, clipping and sample-exact seek passed.")
