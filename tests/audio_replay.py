"""Check real mixer output at contact and after cutting into a playing sound."""
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import wave


ROOT = Path(__file__).resolve().parents[1]


def listen(path, seat, tick=0, replay="scenarios/reach.jsonl", speakers=False):
    output = subprocess.check_output(
        [sys.executable, "tools/uw.py", "listen", "--replay", replay,
         "--output", path, "--seat", str(seat), "--from-tick", str(tick)] + (["--speakers"] if speakers else []),
        cwd=ROOT, text=True, timeout=60)
    report = json.loads(output)
    assert report["ok"] and report["metrics"]["clipped_samples"] == 0, report
    assert report["mix"] == ("speakers" if speakers else "headphones")
    assert min(report["metrics"]["rms_dbfs"]) > -55, report
    with wave.open(str(path)) as sound:
        assert (sound.getframerate(), sound.getnchannels(), sound.getsampwidth()) == (48000, 2, 2)
        return sound.readframes(sound.getnframes())


def footstep(dest, yaw):
    # The hunters meet at opposite ends of the elevated walkway. Keep
    # listener position and weather identical and subtract a still take.
    rows = (ROOT / "scenarios/reach.jsonl").read_text().splitlines()[:4]
    dash = {"buttons": ["sprint"], "forward": 1}
    rows.append(json.dumps({"op": "step", "ticks": 138, "p0": dash, "p1": dash}))
    rows.append(json.dumps({"op": "step", "ticks": 140, "p0": {"yaw": yaw}}))
    takes = []
    replay = dest / f"bearing-{yaw}.jsonl"
    for forward in (0, -1):
        end = {"op": "step", "ticks": 64, "p0": {"yaw": yaw}, "p1": {"forward": forward}}
        replay.write_text("\n".join([*rows, json.dumps(end)]) + "\n")
        data = listen(dest / f"{yaw}-{forward}.wav", 0, 360, replay)
        takes.append(memoryview(data).cast("h"))
    signal = [b - a for a, b in zip(*takes)]
    left, right = signal[::2], signal[1::2]
    close, far = (left, right) if yaw > 0 else (right, left)
    assert sum(a*a for a in close) > 3 * sum(b*b for b in far), yaw
    # The closer ear receives the leading edge about 0.7 ms earlier.
    aligned = sum(a*b for a, b in zip(close, far[34:]))
    reversed_lag = sum(a*b for a, b in zip(far, close[34:]))
    assert aligned > reversed_lag, yaw


with tempfile.TemporaryDirectory() as directory:
    dest = Path(directory)
    start = 1457  # During Mantle's second reach, before the tag at 1463.
    full = listen(dest / "full.wav", 0)
    cut = listen(dest / "cut.wav", 0, start)
    other = listen(dest / "other.wav", 1, start)
    assert cut == full[start * 800 * 4:]
    assert len(cut) == len(other) > 0 and other != cut
    speakers = listen(dest / "speakers.wav", 0, start, speakers=True)
    assert len(cut) == len(speakers) and speakers != cut
    for angle in (90, -90):
        footstep(dest, angle)
    print("Perspective, speaker mix, both ear delays, clipping and sample-exact seek passed.")
