"""Focused checks for JSON clients, replay stability, and error recovery."""
import json
from pathlib import Path
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from undertow import Session, EngineError, agent_path


def navigation():
    # Drive both seats to two non-starter wood sources. No bot steering
    # or hidden movement state is available to this Python client.
    from math import dist
    with Session(island=True) as s:
        state = s.reset(seed=78, roster=["rook", "sail"])
        site = s.request("map")["map"]
        assert "survey" in s.request("describe")["capabilities"]["commands"]
        patch = s.survey()
        assert patch["center_xz"] == state["players"][0]["feet"][::2]
        assert len(patch["rows"]) == 13 and patch["rows"][6][6] == "."
        assert patch["height_cm"][6][6] == round(state["players"][0]["feet"][1] * 100)
        ids = [box["id"] for box in patch["obstacles"]]
        assert ids and ids == sorted(set(ids))
        assert s.survey(0, goal_xz=[0, 0])["route"]["status"] == "restricted"
        for bad in ({"seat": 2}, {"radius": 17}, {"step_m": 0}, {"goal_xz": [301, 0]},
                    {"center_xz": [2]}, {"radius": 2.5}, {"bot": True}):
            assert not s.send(json.dumps({"op": "survey", **bad}))["ok"]
        assert s.observe() == state
        targets = [site["caches"][n]["feet"][::2] for n in (88, 17)]
        # The south trail now reaches wood 47 m from camp. Allow eight
        # seconds for the approach, turns and interaction at 60 Hz.
        for _ in range(60):
            commands = []
            for seat, goal in enumerate(targets):
                p = state["players"][seat]
                if p["satchel"]["wood"]:
                    commands.append({})
                elif dist(goal, p["feet"][::2]) < 1.66:
                    commands.append({"buttons": ["interact"]})
                else:
                    route = s.survey(seat, goal_xz=goal, radius=2)["route"]
                    assert route["status"] in ("complete", "partial") and route["points"]
                    commands.append({"forward": 1, "yaw": route["yaw_deg"], "buttons": ["sprint"]})
            state = s.step(8, p0=commands[0], p1=commands[1])
            if all(p["satchel"]["wood"] for p in state["players"]):
                break
        assert state["island"]["depleted"] == [17, 88]
    with Session() as station:
        assert not station.send('{"op":"survey"}')["ok"]
    print("Survey passed / unmodified state, bounds, restricted centre and two manual routes")


def island():
    with Session(island=True) as match:
        info = match.request("describe")["capabilities"]
        assert info["prepare_ticks"] == 18000 and info["hunt_ticks"] == 54000
        assert [r["action"] for r in info["recipes"]] == ["shelter", "ward", "bind", "mend", "decoy", "evolve", "shroud"]
        assert info["recipes"][-1]["alien"] == "Brineveil" and info["recipes"][-1]["cyborg"] == "Stillwake"
        site = match.request("map")["map"]
        assert site["bounds_m"] == [600, 800] and site["trees"] > 7000
        assert len(site["caches"]) == 112 and len(site["dens"]) == 10
        assert site["summit_m"] > 130 and len(site["creek"]) > 12
        hall = site["rain_hall"]
        assert site["caches"][hall["cache"]]["feet"] == hall["pool"]
        assert all(len(point) == 3 for point in hall["approach"])
        assert all(c["material"] == "glass" for c in site["caches"][-20:])
        bot = {"bot": True}
        state = match.reset(seed=78, swapped=True, roster=["rook", "sail"])
        assert [p["hunter"] for p in state["players"]] == ["sail", "rook"]
        # All three fixtures include the same map ID. Refresh them together
        # when cover changes, keeping the old species labels on this map.
        match.expect("/digest", "74f08ad1d48d504d")
        match.expect("/digest", "6ff3c49824b5cc15")  # guard flag only
        match.expect("/digest", "83c52471b91dbaa5")  # Gloam and shorebear
        assert match.observe() == state
        for wrong in ("6ff3c49824b5cc14", "0fd146cc9aef9909"):  # one bit off, previous map
            assert not match.send(json.dumps({"op": "expect", "path": "/digest", "equals": wrong}))["ok"]
        assert not any(p["field"]["sees_rival"] for p in state["players"])
        assert all(not p["craft"]["shroud"]["available"] for p in state["players"])
        state = match.step(750, p0=bot, p1=bot)
        for p in state["players"]:
            assert p["shelter"] and p["field"]["gathered"] >= 6
        assert len(state["island"]["barricades"]) == 2
        state = match.step(2400, p0=bot, p1=bot)
        assert state["phase"] == "hunt" and state["remaining"] > 53000
        for _ in range(3):
            state = match.step(18000, p0=bot, p1=bot, until="result")
            if state["phase"] == "result":
                break
        assert state["phase"] == "result" and state["outcome"] != "pending"
        ready = {"buttons": ["ready"]}
        state = match.step(p0=ready, p1=ready)
        assert state["phase"] == "prepare" and state["remaining"] == 18000
        assert [p["hunter"] for p in state["players"]] == ["rook", "sail"]
        assert all(p["health"] == 100 and not any(p["satchel"].values()) for p in state["players"])
        assert all(p["field"]["bond"] == "none" for p in state["players"])
        assert not any(state["island"][k] for k in ("depleted", "barricades", "snares"))
        patrols = state["island"]["shorebears"]
        assert all(b["health"] == 100 for b in patrols)
        assert [b["species"] for b in patrols] == ["ratchet"] * 6 + ["gloam"] * 4
        assert all(b["guard"] == (b["species"] == "gloam") for b in patrols)
        match.reset(seed=84535, swapped=True, bonds=["none", "shroud"], full_prep=True)
        state = match.step(17999, p0=bot, p1=bot)
        assert state["phase"] == "prepare" and state["remaining"] == 1
        assert not any(p["ready"] or p["field"]["upgraded"] for p in state["players"])
        state = match.step(p0=bot, p1=bot)
        assert state["phase"] == "hunt" and state["remaining"] == 54000
        for _ in range(3):
            state = match.step(18000, p0=bot, p1=bot, until="result")
            if state["phase"] == "result":
                break
        assert state["players"][0]["field"]["bond"] == "none"
        assert state["players"][1]["field"]["bond"] in {"none", "shroud"}
    print("Wild Island / camps, paired crafting, autonomous hunt and a clean rematch passed")


def roster():
    with Session() as sim:
        for cyborg in ("kestrel", "rook"):
            for alien in ("mantle", "sail"):
                for swap in (False, True):
                    order = [alien, cyborg] if swap else [cyborg, alien]
                    state = sim.reset(roster=[cyborg, alien], swapped=swap)
                    assert [p["hunter"] for p in state["players"]] == order
                    assert sim.step(8640, until="result")["phase"] == "result"
                    ready = {"buttons": ["ready"]}
                    state = sim.step(p0=ready, p1=ready)
                    assert [p["hunter"] for p in state["players"]] == order[::-1]
        for bad in (["rook", "rook"], ["sail", "rook"], ["rook"], ["kestrel", "mantle", "sail"]):
            try:
                sim.reset(roster=bad)
            except EngineError:
                assert sim.observe() == state
            else:
                raise AssertionError(bad)
    print("All four matchups swapped in both orders")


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
    with Session() as a, Session() as reference:
        settings = dict(seed=123456, swapped=True, levels=["veteran", "relaxed"], tactics=["flank", "stalk"])
        bots = dict(p0={"bot": True}, p1={"bot": True})
        assert a.reset(**settings) == reference.reset(**settings)
        assert a.observe()["players"][0]["role"] == "alien"
        # Exercise the same early-hunt moment if preparation length changes.
        early_hunt = a.request("describe")["capabilities"]["prepare_ticks"] + 90
        held = a.step(early_hunt, until="result", **bots)
        assert held == reference.step(early_hunt, until="result", **bots)
        assert held["phase"] == "hunt" and held["round"] == 1
        for invalid in ({"seed": -1}, {"seed": 2**32}, {"tactics": ["rush", "typo"]},
                        {"levels": ["relaxed"]}, {"spares": ["seals"]}, {"spares": ["auto", "typo"]},
                        {"swapped": "yes"}, {"tick": -1},
                        {"delay_ticks": 25}, {"delay_ticks": -1}, {"delay_ticks": 1.5}):
            reply = a.send(json.dumps({"op": "reset", **invalid}))
            assert not reply["ok"] and a.observe() == held, reply
        assert not a.send('{"op":"step","until":"victory"}')["ok"]
        # Match both pilots' hidden navigation and stimulus memory after rejection.
        state = a.step(18000, until="result", **bots)
        assert state == reference.step(18000, until="result", **bots)
        assert state["phase"] == "result" and state["round"] == 1
        assert a.step(20, until="result", **bots) == state
        a.reset(87, delay_ticks=7)
        reference.reset(87, delay_ticks=7)
        a.step(1109, **bots)
        assert a.step(18000, until="result", **bots) == reference.step(18000, until="result", **bots)
    print("Agent contract passed / input recovery, isolated pilots, replay, first result and failure location")


def frozen():
    with tempfile.TemporaryDirectory() as folder:
        source, dest = (Path(folder)/name for name in ("live.jsonl", "fixed take.jsonl"))
        command = [sys.executable, str(Path(__file__).resolve().parents[1]/"tools"/"uw.py"),
                   "freeze", "--file", str(source), "--output", str(dest)]
        with Session(record=source) as s:
            s.request("reset", tick=15, seed=42, delay_ticks=7, swapped=True)
            s.step(125, p0={"bot": True}, p1={"bot": True})
            s.reset(9)
            expected = s.step(21, p0={"forward": 1}, p1={"bot": True})
        report = json.loads(subprocess.check_output(command, text=True))
        assert report["checks"] == 4 and report["inputs"] == 146
        take = dest.read_text(encoding="utf-8")
        assert '"bot"' not in take and '"seed"' not in take
        with Session() as s:
            for line in take.splitlines():
                assert s.send(line)["ok"]
            assert s.observe() == expected
        assert subprocess.run(command, capture_output=True).returncode == 2
        assert dest.read_text(encoding="utf-8") == take
        dest.unlink()
        for text in ('{"op":"step"}\n{"op":"expect","path":"/tick","equals":0}\n',
                     '{"op":"describe"}\n'):
            source.write_text(text, encoding="utf-8")
            failure = subprocess.run(command, capture_output=True, text=True)
            assert failure.returncode == 2 and not json.loads(failure.stdout)["ok"]
            assert not dest.exists()
    print("Frozen inputs passed / resets, swap, delayed observations, partial blocks and failure cleanup")


def evidence():
    # A recall is a completed tag, never an escape on that tick. A pilot
    # plan may evolve, so assert relationships instead of pinning the victor.
    with Session() as game:
        bots = dict(p0={"bot": True}, p1={"bot": True})
        game.reset(seed=28)
        duel = game.request("step", ticks=18000, until="result", **bots)
        tags = [e for e in duel["events"] if e.get("action") == "tag"]
        assert tags
        for event in tags:
            assert event["reason"] in ("focus", "contact")
            assert event["target"] == 1-event["seat"]
            related = [e for e in duel["events"] if e["tick"] == event["tick"]]
            assert not any(e.get("action") == "escaped" for e in related)
            if event["outcome"] == "recall":
                assert any(e.get("action") == "recall" and e["seat"] == event["target"] for e in related)
            else:
                assert event["outcome"] == "win" and event["seat"] == duel["state"]["winner"]
                assert any(e.get("phase") == "result" and e["reason"] == event["reason"] for e in related)
    output = subprocess.check_output([sys.executable, str(Path(__file__).resolve().parents[1]/"tools"/"uw.py"),
                                      "sweep", "--jsonl", "--seed", "38", "--pairs", "1",
                                      "--cyborg-spare", "seals", "--alien-spare", "none"], text=True)
    header, *rows, summary = [json.loads(line) for line in output.splitlines()]
    assert header["kind"] == "start" and header["rounds"] == 2
    assert summary["ok"] and summary["kind"] == "summary" and summary["map_id"] == header["map_id"]
    assert summary["rounds"] == summary["cyborg"] + summary["alien"] + summary["draws"] == 2
    rounds = [row for row in rows if row["kind"] == "round"]
    assert [r["swapped"] for r in rounds] == [False, True]
    assert header["spare_plans"] == summary["spare_plans"] == ["seals", "none"]
    assert all(r["spare"] == ["seals", "none"] for r in rounds)
    assert all(r["seed"] == 38 and len(r["positions"]) == len(r["tactics"]) == 2 for r in rounds)
    for name in ("by_route", "by_tactic", "by_lane", "by_alien", "by_cyborg", "by_lure", "by_spare"):
        assert sum(row["rounds"] for row in rows if row.get("group") == name) == 2
    for row in rows:
        if row["kind"] == "group":
            assert row["seed_count"] == 1 and row["cyborg_seed_interval_95"] is None
    from balance import seed_stats
    # Duplicate every observation of every seed. The interval should stay fixed.
    sample = [dict(seed=i, role="alien" if i%2 else "cyborg") for i in range(20)]
    interval = seed_stats(sample)
    assert interval == seed_stats(sample * 16) and interval[0] < .5 < interval[1]
    mixed = seed_stats(sample + sample[::2])
    assert abs((mixed[0] + mixed[1]) * .5 - 2/3) < .00001
    print("Evidence contract passed / tag causes, seat swaps, streamed totals")


if __name__ == "__main__":
    navigation()
    island()
    roster()
    check()
    frozen()
    evidence()
