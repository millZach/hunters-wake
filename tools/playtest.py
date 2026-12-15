"""Short, bounded play sessions with per-seat timing and optional server replay."""
from contextlib import ExitStack
import json
import subprocess
import tempfile
import time

from undertow import BIN, Session


def measure(opts):
    if not 1 <= opts.seconds <= 3600 or not 15 <= opts.fps <= 360:
        raise ValueError("Use 1..3600 seconds and 15..360 Hz")
    frames = opts.seconds * opts.fps
    if opts.render and frames > 36000:
        raise ValueError("Use at most 36000 frames for a rendered check")
    replay = opts.record.resolve() if opts.record else None
    if replay and (replay.exists() or replay.suffix != ".jsonl"):
        raise ValueError("Select a new .jsonl recording file")
    host_args = [BIN / "undertow_server.exe", "--map", BIN / "data/station.utw", "--exit-when-empty",
                 "--port", str(opts.port)]
    args = [BIN / "HuntersWake.exe", "--join", "--port", str(opts.port),
            "--fps", str(opts.fps), "--frames", str(frames)]
    if opts.island:
        host_args.append("--island")
        args.append("--island")
    if opts.render:
        args += ["--metrics", "--bot", "--silent", "--hidden",
                 "--width", str(opts.width), "--height", str(opts.height)]
    else:
        args.append("--probe")
    if opts.impaired:
        host_args.append("--impaired")
    if not opts.duel:
        host_args.append("--practice")
    if replay:
        host_args += ["--record", replay]
    logs, children = [], []
    reports = []
    with ExitStack() as stack:
        def start(command):
            log = stack.enter_context(tempfile.TemporaryFile())
            p = subprocess.Popen(command, creationflags=subprocess.CREATE_NO_WINDOW, stdout=log,
                                 stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL)
            children.append(p)
            logs.append(log)
            return p

        def read_log(index):
            logs[index].seek(0)
            return logs[index].read().decode(errors="replace")

        try:
            host = start(host_args)
            deadline = time.monotonic()+5
            while not logs[0].tell() and host.poll() is None and time.monotonic()<deadline:
                time.sleep(.016)
            if host.poll() is not None or not logs[0].tell():
                raise RuntimeError(read_log(0).strip() or "Server did not start")
            if opts.render and opts.duel:
                # As in local split play, wait for both seats before counting
                # frames. A cold Vulkan start can outlast a short trial.
                for side in ("left", "right"):
                    start([*args, "--side", side])
            else:
                for _ in range(2 if opts.duel else 1):
                    start(args)
            deadline = time.monotonic() + opts.seconds*1.4 + 30
            waiting = set(range(1, len(children)))
            while waiting:
                if time.monotonic() > deadline:
                    raise RuntimeError(f"Timed out waiting for client processes {sorted(waiting)}")
                for i in tuple(waiting):
                    code = children[i].poll()
                    if code is None:
                        continue
                    log = read_log(i)
                    report = next((s[11:] for s in log.splitlines() if s.startswith("UW_METRICS ")), None)
                    if code or not report:
                        reason = log[-1200:].strip() or f"Client {i} returned no telemetry"
                        raise RuntimeError(reason + "\n" + read_log(0)[-500:].strip())
                    reports.append(json.loads(report))
                    waiting.remove(i)
                if waiting:
                    time.sleep(.05)
            if host.wait(timeout=12):
                raise RuntimeError(read_log(0)[-1200:])
        finally:
            for child in reversed(children):
                if child.poll() is None:
                    child.terminate()
                child.wait()
    reports.sort(key=lambda r: r["seat"])
    if [r["seat"] for r in reports] != list(range(len(reports))):
        seats = [(r["seat"], r["first_tick"], r["last_tick"]) for r in reports]
        raise RuntimeError(f"Unexpected client seats and tick ranges {seats}")
    result = dict(mode=reports[0]["mode"], requested_seconds=opts.seconds, simulated_loss=opts.impaired,
                  dimensions=[opts.width, opts.height] if opts.render else None, clients=reports)
    if opts.duel:
        first_exit = min(r["last_tick"] for r in reports)
        result["overlap_ticks"] = max(0, first_exit - max(r["first_tick"] for r in reports))
        if not result["overlap_ticks"]:
            raise RuntimeError("The clients never shared a playable tick")
        # Keep the raw counter. A faster peer can leave normally while the
        # later one is still collecting its final few frames.
        for r in reports:
            closing = r["last_departure_tick"] > first_exit and r["round"] == 1
            r["peer_left_after_overlap"] = closing
            r["departures_during_overlap"] = r["disconnects"] - int(closing)
    if replay:
        with Session(executable=BIN / "undertow_agent.exe", island=opts.island) as session, replay.open(encoding="utf-8") as f:
            checks, events = 0, []
            for number, line in enumerate(f, 1):
                reply = session.send(line.strip())
                if not reply["ok"]:
                    raise RuntimeError(f"Recording line {number} / {reply['error']}")
                checks += reply["op"] == "expect"
                events.extend(e for e in reply.get("events", []) if "phase" in e)
            if not checks:
                raise RuntimeError("Recording had no state checks")
            state = reply["state"]
            result["replay"] = dict(path=str(replay), checks=checks, digest=state["digest"],
                                    tick=state["tick"], transitions=events)
    return result
