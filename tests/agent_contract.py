"""Focused checks for JSON clients, replay stability, and error recovery."""
import json
from pathlib import Path
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from undertow import Session, EngineError, agent_path


def check():
    with tempfile.TemporaryDirectory() as folder:
        log = Path(folder) / "take 01.jsonl"
        with Session(record=log) as a, Session() as b:
            before = b.observe()
            assert before["tick"] == 0 and before["phase"] == "prepare"
            assert a.request("describe")["capabilities"]["ticks_per_second"] == 60
            assert len(a.request("map")["map"]["spawns"]) == 2
            a.step(80, p0={"forward": 1, "yaw": 10})
            a.expect("/players/0/nearby", [0])
            assert a.step(p0={"buttons": ["interact"]})["players"][0]["can_place"]
            assert b.observe() == before
            held = a.observe()
            for invalid in ({"ticks": 0}, {"ticks": 1.5}, {"ticks": 18001}, {"p1": {"throttle": 1}},
                            {"p0": {"forward": 2}}, {"p1": {"bot": True, "strafe": -1}},
                            {"p0": {"buttons": ["unknown"]}}, {"p0": {"bot": "yes"}}):
                reply = a.send(json.dumps({"id": "retry", "op": "step", **invalid}))
                assert reply["id"] == "retry" and not reply["ok"] and reply["error"]
                assert a.observe() == held
            for bad in ("{", "[]", "x" * 65537):
                assert not a.send(bad)["ok"]
            try:
                a.expect("/players/0/carrying", False)
            except EngineError as e:
                assert "tick 81" in str(e) and "observed true" in str(e)
            else:
                raise AssertionError("Expectation should have failed")
            state = a.step(p0={"buttons": ["shelter"]})
            assert state["players"][0]["shelter"] and not state["players"][0]["carrying"]
            assert state["tick"] == 82
        playback = subprocess.run([agent_path(), "--file", log], text=True, capture_output=True, check=True)
        replies = [json.loads(line) for line in playback.stdout.splitlines()]
        assert replies[-1]["state"] == state
        with log.open("a", encoding="utf-8") as stream:
            stream.write('{"op":"expect","path":"/tick","equals":0}' + "\n")
            stream.write('{"op":"reset"}' + "\n")
        failed = subprocess.run([agent_path(), "--file", log], text=True, capture_output=True)
        assert failed.returncode == 2
        last = json.loads(failed.stdout.splitlines()[-1])
        assert not last["ok"] and last["line"] == len(replies) + 1
    print("Agent contract passed / two isolated matches, input recovery, replay and failure location")


if __name__ == "__main__":
    check()
