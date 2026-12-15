"""One front door for the Windows game and the portable fixed-step match."""
from __future__ import annotations

import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import time

from undertow import BIN, ROOT, PROTOCOL, INSPECT_AGENT, INSPECTOR, Session, agent_path, shader_entries

LEVEL = BIN / "data/station.utw"
GAME = BIN / "HuntersWake.exe"
SERVER = BIN / "undertow_server.exe"
VIEWS = ("south", "north", "camp", "camp-north", "bower", "causeway", "aisle", "pool", "overlook",
         "waterfall", "lip", "gorge", "spray", "surf", "inlet", "foreshore", "shallows", "ford", "riffle", "plunge", "outflow",
         "narrows", "moss", "fork", "ravine", "divide", "cascade", "creek", "upland", "ridge", "river", "wood", "rise", "valley", "island",
         "rainbreak", "fieldcraft", "shorebear", "bear-bank", "bear-warning", "bear-step", "bear-head",
         "ratchet", "ratchet-front", "ratchet-side", "ratchet-top", "ratchet-head", "ratchet-stride", "ratchet-warn",
         "gloam", "gloam-front", "gloam-side", "gloam-top", "gloam-head", "gloam-stride", "gloam-warn", "gloam-hide",
         "wood-bundle", "timber", "blending", "hidden", "hidden-near", "kit", "kit-alien", "bond", "bond-alien", "bond-locked", "orison", "undertide",
         "orison-first", "undertide-first", "low", "high", "quay", "pier", "strand", "pumps", "operations", "receiver", "quayside", "tunnel", "passage", "sluice", "bridge", "roost", "oculus", "cyborg", "alien", "prism", "spur", "prism-first", "spur-first", "kestrel", "mantle", "encounter",
         "portrait", "carapace", "claws", "pack", "cell", "run", "run-alien",
         "crouch", "crouch-alien", "focus", "shelter", "stairs", "bay",
         "front", "front-alien", "jacket", "boots", "face", "blink", "chest-alien", "stride-alien",
         "sensor", "sensor-front", "sensor-left", "gate", "gate-sharp", "hall", "hall-sharp",
         "temple", "nape", "crest", "gills", "blink-alien", "profile", "profile-alien", "back", "back-alien", "beacon", "guide", "guide-alien",
         "switchgear", "meters", "meters-mid", "meters-high", "meters-east", "salvage", "roofline", "weather", "grove", "apron",
         "shelter-alien", "decoy", "decoy-alien", "spent", "latch", "latch-alien", "shelter-top", "shelter-top-alien")
CAMERAS = ("first", "rear", "front", "left", "right")
PORT = 27631


def emit(**fields):
    print(json.dumps(fields, ensure_ascii=True, separators=(",", ":")), flush=True)


def missing_render_data(folder):
    files = ["station.utw", "station.utm", "station.usf"]
    files.extend(entry + ".spv" for _, entry, _ in shader_entries())
    return [name for name in files if not (folder / name).is_file()]


def doctor(args):
    try:
        engine = agent_path()
        with Session(executable=engine) as s:
            observed = s.request("observe")
        agent = {"ready": True, "path": str(engine), "map_id": observed["map_id"],
                 "content_id": observed["content_id"],
                 "sha256": hashlib.sha256(engine.read_bytes()).hexdigest()}
    except (OSError, RuntimeError, ValueError) as e:
        agent = {"ready": False, "error": str(e)}
    windows = os.name == "nt"
    missing = missing_render_data(INSPECTOR.parent / "data")
    client = windows and GAME.is_file() and SERVER.is_file() and not missing
    compiler = shutil.which("cl.exe" if windows else os.environ.get("CXX", "c++"))
    if windows and not compiler:
        vs = Path(os.environ.get("ProgramFiles(x86)", r"C:\Program Files (x86)")) / \
            "Microsoft Visual Studio/Installer/vswhere.exe"
        if vs.is_file():
            compiler = subprocess.check_output([vs, "-latest", "-products", "*", "-requires",
                "Microsoft.VisualStudio.Component.VC.Tools.x86.x64", "-property", "installationPath"],
                text=True).strip()
    source = None
    if (ROOT / ".git").exists() and shutil.which("git"):
        head = subprocess.run(["git", "rev-parse", "--verify", "HEAD"], cwd=ROOT, text=True,
                              capture_output=True, timeout=10)
        status = subprocess.run(["git", "status", "--porcelain"], cwd=ROOT,
                                capture_output=True, timeout=10)
        if not head.returncode and not status.returncode:
            source = dict(revision=head.stdout.strip(), dirty=bool(status.stdout))
    desktop = None
    if client and LEVEL.with_suffix(".json").is_file():
        try:
            meta = json.loads(LEVEL.with_suffix(".json").read_text(encoding="utf-8"))
            desktop = dict(content_id=meta["fingerprint"], map_id=meta["map_id"],
                           same_content_as_agent=meta["fingerprint"] == agent.get("content_id"))
        except (OSError, KeyError, ValueError):
            desktop = {"error": "Invalid cooked level manifest"}
    inspector = {"files": INSPECTOR.is_file() and INSPECT_AGENT.is_file() and not missing,
                 "path": str(INSPECTOR), "offscreen": True, "missing_render_data": missing}
    if inspector["files"]:
        meta_path = INSPECTOR.parent / "data/station.json"
        try:
            fingerprint = json.loads(meta_path.read_text(encoding="utf-8"))["fingerprint"]
            inspector.update(content_id=fingerprint, same_content_as_agent=fingerprint == agent.get("content_id"))
        except (OSError, KeyError, ValueError):
            inspector["error"] = "Invalid cooked level manifest"
    ok = agent["ready"]
    if args.desktop:
        ok = client
    if args.inspect:
        ok = inspector["files"] and inspector.get("same_content_as_agent", False)
    emit(ok=ok, platform=sys.platform, python=sys.version.split()[0], compiler=compiler,
         protocol=PROTOCOL, agent=agent, desktop_files=client, source=source, desktop=desktop, inspector=inspector,
         next=("check --render" if ok else "build --inspect") if args.inspect else
              ("check" if ok else ("build" if args.desktop else "build --agent")))
    return 0 if ok else 1


def build(args):
    portable = args.inspect and os.name != "nt"
    if args.agent or portable:
        if args.reexport or args.hunters or args.station:
            raise ValueError("Run the desktop build with --reexport to regenerate Blender content.")
        from agent_build import build as build_agent
        exe = build_agent(args.offline)
        info = {}
        if portable:
            from inspect_build import build as build_inspector
            info["inspector"] = str(build_inspector(args.offline))
        with Session(executable=exe) as s:
            emit(ok=True, executable=str(exe), map_id=s.request("observe")["map_id"], **info)
        return 0
    if os.name != "nt":
        raise ValueError("Desktop builds require Windows. Use build --agent for the portable simulation.")
    command = ["powershell.exe", "-NoProfile", "-File", ROOT / "tools/build.ps1"]
    if args.offline:
        command.append("-Offline")
    if args.headless:
        command.append("-Headless")
    if args.reexport:
        command.append("-Reexport")
    if args.hunters:
        command.append("-Hunters")
    if args.station:
        command.append("-Station")
    return subprocess.run(command, cwd=ROOT).returncode


def sim(args):
    if not args.record:
        command = [agent_path(), *(["--island"] if args.island else [])]
        if args.file:
            command += ["--file", args.file]
        if args.describe:
            command.append("--describe")
        if args.level:
            command.append("--level")
        return subprocess.run(command).returncode
    if args.describe or args.level:
        raise ValueError("--record takes step commands from stdin or --file.")
    stream = args.file.open(encoding="utf-8-sig") if args.file else sys.stdin
    try:
        with Session(record=args.record, island=args.island) as session:
            count, failed = 0, False
            for line_number, line in enumerate(stream, 1):
                if not line.strip():
                    continue
                count += 1
                reply = session.send(line.rstrip("\r\n"))
                if not reply["ok"]:
                    reply["line"] = line_number
                    failed = True
                emit(**reply)
                if failed and args.file:
                    break
            if not count:
                raise ValueError("No readable commands")
            return 2 if failed else 0
    finally:
        if args.file:
            stream.close()


def freeze(args):
    """Replace live decisions with verified two-seat input blocks."""
    if args.output.suffix.lower() != ".jsonl" or args.output.exists():
        raise ValueError("--output must be a new .jsonl file")
    engine = agent_path()
    with tempfile.TemporaryFile(mode="w+", encoding="utf-8") as replay:
        result = subprocess.run([engine, "--freeze", *(["--island"] if args.island else [])], stdout=replay, encoding="utf-8",
                                input=args.file.read_text(encoding="utf-8-sig"))
        replay.seek(0)
        if result.returncode:
            detail = {}
            for line in replay:
                detail = json.loads(line)  # Native freeze stops on the first failure.
            raise RuntimeError(f"{args.file.name} line {detail.get('line', '?')} / "
                               f"{detail.get('error', 'Cannot freeze this replay. Rebuild the agent.')}")
        ticks = checks = 0
        with Session(executable=engine, island=args.island) as sim:
            for line in replay:
                reply = sim.send(line.rstrip("\r\n"))
                if not reply["ok"]:
                    raise RuntimeError(f"Frozen replay failed verification / {reply['error']}")
                if reply["op"] == "frames":
                    ticks += len(json.loads(line)["inputs"])
                checks += reply["op"] == "expect"
        if not ticks or not checks:
            raise ValueError("No inputs recorded. The scenario must advance at least one tick.")
        replay.seek(0)
        args.output.parent.mkdir(parents=True, exist_ok=True)
        with args.output.open("x", encoding="utf-8", newline="\n") as output:
            shutil.copyfileobj(replay, output)
    state = reply["state"]
    emit(ok=True, output=str(args.output), map_id=reply["map_id"], inputs=ticks,
         checks=checks, tick=state["tick"], phase=state["phase"], digest=state["digest"])


def require_game():
    if os.name != "nt" or not GAME.is_file() or missing_render_data(BIN / "data"):
        raise FileNotFoundError("Build the desktop client on Windows with uw.cmd build.")


def inspector_ready():
    data = INSPECTOR.parent / "data"
    return INSPECTOR.is_file() and INSPECT_AGENT.is_file() and not missing_render_data(data)


def inspector(desktop=False, island=False):
    level = ["--island"] if island else []
    if desktop:
        require_game()
        return [GAME, "--hidden", "--silent", *level]
    if not inspector_ready():
        raise FileNotFoundError("Build the Vulkan inspector with python tools/uw.py build --inspect")
    return [INSPECTOR, "--offscreen", "--silent", *level]


def backend(stdout):
    line = next((s for s in stdout.splitlines() if s.startswith("Undertow / Vulkan")), "")
    mode = "offscreen" if any(s.startswith("Offscreen ") for s in stdout.splitlines()) else "desktop"
    return {"mode": mode, "device": line.split(" / ")[-1]}


def image_reports(stdout):
    entries = [json.loads(line[9:]) for line in stdout.splitlines() if line.startswith("UW_IMAGE ")]
    return {entry["file"]: entry["metrics"] for entry in entries}


def view_clock(at_ms, replay):
    if at_ms is None:
        return []
    if replay or not 0 <= at_ms <= 3600000:
        raise ValueError("Use --at-ms 0..3600000 for named views only. Replays own their clock.")
    return ["--at-ms", str(at_ms)]


def capture(output, *, view=None, replay=None, seat=0, hud=False, width=1280, height=720, camera='first',
            desktop=False, captions=False, island=False, at_ms=None):
    render = inspector(desktop, island)
    if output.suffix != ".png":
        raise ValueError("Capture path must end with .png")
    if replay is not None and not replay.is_file():
        raise FileNotFoundError(f"Replay not found at {replay}")
    if camera not in CAMERAS or (camera != 'first' and (not replay or hud or captions)):
        raise ValueError("External cameras require a replay with the HUD and captions off")
    if captions and not replay:
        raise ValueError("Use --captions with --replay")
    if not replay and seat:
        raise ValueError("Use --seat with --replay. For station views use --view alien or cyborg.")
    output.parent.mkdir(parents=True, exist_ok=True)
    # Validate a new frame before replacing any existing capture.
    with tempfile.TemporaryDirectory(dir=output.parent) as tmp:
        image = Path(tmp) / "frame.png"
        command = [*render, "--frames", "4", "--fps", "30",
                   "--capture", image, "--width", str(width), "--height", str(height)]
        command += ["--replay", replay, "--seat", str(seat), "--camera", camera] if replay else ["--view", view or "low"]
        command.extend(view_clock(at_ms, replay))
        if hud:
            command.append("--hud")
        if captions:
            command.append("--captions")
        result = subprocess.run(command, capture_output=True, timeout=120, text=True, errors="replace")
        if result.returncode or not image.exists():
            raise RuntimeError(result.stderr.strip() or result.stdout.strip() or "No frame returned")
        data = image.read_bytes()
        if not data.startswith(b"\x89PNG\r\n\x1a\n") or struct.unpack(">II", data[16:24]) != (width, height):
            raise RuntimeError("Renderer returned an invalid PNG or unexpected dimensions.")
        image.replace(output)
    tick = re.search(r" / tick (\d+) / round ", result.stdout)
    return {"file": str(output.resolve()), "width": width, "height": height,
            "renderer": backend(result.stdout), "source": str(replay or view or "low"), "hud": hud, "captions": captions, "camera": camera,
            "at_ms": at_ms, "metrics": image_reports(result.stdout).get("frame.png"),
            "tick": int(tick[1]) if tick else None, "seat": seat if replay else None,
            "sha256": hashlib.sha256(data).hexdigest()}


def snapshot(args):
    emit(ok=True, **capture(args.output, view=args.view, replay=args.replay, seat=args.seat,
                            hud=args.hud, captions=args.captions, width=args.width, height=args.height,
                            camera=args.camera, desktop=args.desktop, island=args.island, at_ms=args.at_ms))


def pace(args):
    """Measure one fixed segment or view. Keep the prior capture on failure."""
    render = inspector(args.desktop, args.island)
    if args.view and (args.from_tick is not None or args.seat or args.captions or args.camera != 'first'):
        raise ValueError("Use --from-tick, --seat, --captions and external cameras with a replay")
    if args.replay and not args.replay.is_file():
        raise FileNotFoundError(f"Replay not found at {args.replay}")
    if not 7 <= args.frames <= 36000 or not 15 <= args.fps <= 360 or (args.replay and (args.from_tick or 0) < 1):
        raise ValueError("Choose 7..36000 frames, 15..360 Hz, and a positive first tick.")
    if args.output.suffix != ".png":
        raise ValueError("Expected a .png file for the last frame.")
    args.output.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=args.output.parent) as tmp:
        image = Path(tmp) / "last.png"
        query = [*render, "--motion", "--metrics",
                 "--frames", str(args.frames), "--fps", str(args.fps), "--capture", image,
                 "--width", str(args.width), "--height", str(args.height), "--camera", args.camera]
        if args.view:
            query.extend(["--view", args.view])
        else:
            query.extend(["--replay", args.replay, "--seat", str(args.seat), "--from-tick", str(args.from_tick)])
        query.extend(view_clock(args.at_ms, args.replay))
        if args.hud:
            query.append("--hud")
        if args.captions:
            query.append("--captions")
        result = subprocess.run(query, text=True, capture_output=True, errors="replace",
                                timeout=60+args.frames/10)
        if result.returncode or not image.exists():
            raise RuntimeError(result.stderr.strip() or result.stdout.strip() or "Playback failed")
        timing = next((json.loads(s[11:]) for s in result.stdout.splitlines() if s.startswith("UW_METRICS ")), None)
        data = image.read_bytes()
        if not data.startswith(b"\x89PNG\r\n\x1a\n") or struct.unpack(">II", data[16:24]) != (args.width, args.height):
            raise RuntimeError("Playback returned an invalid PNG or unexpected dimensions.")
        if not timing or (args.view and timing.get("view") != args.view):
            raise RuntimeError("Missing timing report for this view.")
        if args.replay and timing["last_tick"] != args.from_tick+(args.frames-1)*60//args.fps:
            raise RuntimeError("Playback ended before the requested frame.")
        report = image_reports(result.stdout)[image.name]
        image.replace(args.output)
    emit(ok=True, renderer=backend(result.stdout), frames=args.frames, warmup_frames=6, camera=args.camera, hud=args.hud, captions=args.captions, timing=timing,
         replay=str(args.replay.resolve()) if args.replay else None,
         replay_sha256=hashlib.sha256(args.replay.read_bytes()).hexdigest() if args.replay else None,
         view=args.view, at_ms=args.at_ms,
         frame=dict(file=str(args.output.resolve()), width=args.width, height=args.height,
                    metrics=report, sha256=hashlib.sha256(data).hexdigest()))


def gallery(args):
    """Render a consistent set of views without repeated Vulkan startup."""
    render = inspector(args.desktop, args.island)
    if args.replay:
        if args.views or not args.ticks or not args.replay.is_file():
            raise ValueError("Use --replay FILE --ticks N [M ...] without station views")
        if (len(args.ticks) > 24 or args.ticks != sorted(set(args.ticks))
                or not all(1 <= tick <= 10000000 for tick in args.ticks)):
            raise ValueError("Choose up to 24 increasing, distinct positive ticks")
        names = [f"seat-{args.seat}-tick-{tick}" for tick in args.ticks]
    else:
        if args.ticks or args.seat or args.camera != 'first' or args.captions:
            raise ValueError("Use --ticks, --camera, --captions and --seat with --replay")
        names = args.views or ["low", "high", "bridge", "kestrel", "mantle", "cell"]
        if len(names) > 24 or len(set(names)) != len(names) or any(view not in VIEWS for view in names):
            raise ValueError(f"Choose up to 24 different views from {', '.join(VIEWS)}")
    args.output.mkdir(parents=True, exist_ok=True)
    results = []
    with tempfile.TemporaryDirectory(dir=args.output) as temporary:
        command = [*render, "--gallery", temporary,
                   "--width", str(args.width), "--height", str(args.height)]
        command.extend(view_clock(args.at_ms, args.replay))
        if args.hud:
            command.append("--hud")
        if args.captions:
            command.append("--captions")
        if args.replay:
            command.extend(["--replay", args.replay, "--seat", str(args.seat), "--camera", args.camera])
            for tick in args.ticks:
                command.extend(["--tick", str(tick)])
        else:
            for view in names:
                command.extend(["--view", view])
        run = subprocess.run(command, capture_output=True, text=True, errors="replace", timeout=120+20*len(names))
        if run.returncode:
            raise RuntimeError(run.stderr.strip() or run.stdout.strip() or "Gallery capture failed")
        reports = image_reports(run.stdout)
        for view in names:
            src = Path(temporary) / (view + ".png")
            data = src.read_bytes()
            if not data.startswith(b"\x89PNG\r\n\x1a\n") or struct.unpack(">II", data[16:24]) != (args.width, args.height):
                raise RuntimeError(f"Invalid frame or dimensions for {view}")
            results.append({"name": view, "file": str((args.output / src.name).resolve()),
                            "metrics": reports.get(src.name),
                            "sha256": hashlib.sha256(data).hexdigest()})
        for item in results:
            (Path(temporary) / (item["name"] + ".png")).replace(item["file"])
    emit(ok=True, renderer=backend(run.stdout), width=args.width, height=args.height, hud=args.hud,
         camera=args.camera, captions=args.captions, at_ms=args.at_ms, images=results)


def check(args):
    scenario = args.file or ROOT / ("scenarios/island/camp.jsonl" if args.island else "scenarios/first-cell.jsonl")
    commands = scenario.read_text(encoding="utf-8-sig").splitlines()
    if not any(c.strip() for c in commands):
        raise ValueError("No readable commands")
    def run(session):
        session.reset()
        events, checks = [], 0
        for line, command in enumerate(commands, 1):
            if not command.strip():
                continue
            reply = session.send(command)
            if not reply["ok"]:
                raise RuntimeError(f"{scenario.name} line {line} / {reply['error']}")
            events.extend(reply.get("events", []))
            checks += reply["op"] == "expect"
        return reply["state"], events, checks
    with Session(island=args.island) as session:
        state, events, checks = run(session)
        if (state, events, checks) != run(session):
            raise RuntimeError("Repeating this scenario after reset produced a different result")
        engine_map = session.request("observe")["map_id"]
    result = dict(scenario=scenario.name, map_id=engine_map, checks=checks, passes=2,
                  tick=state["tick"], phase=state["phase"], digest=state["digest"], events=events)
    if args.render:
        inspector(args.desktop)
        with Session(executable=INSPECT_AGENT, island=args.island) as native:
            if run(native)[0]["digest"] != state["digest"]:
                raise RuntimeError("Renderer and agent states differ. Rebuild both from the same sources.")
        result["frame"] = capture(ROOT / "out/checks" / (scenario.stem + ".png"), replay=scenario,
                                  desktop=args.desktop, island=args.island)
        if result["frame"]["tick"] != state["tick"]:
            raise RuntimeError("Renderer did not replay to the requested tick")
    emit(ok=True, **result)


def listen(args):
    render = inspector(island=args.island)
    if args.output.exists() or args.output.suffix.lower() != ".wav":
        raise ValueError("Choose a new .wav file for audio")
    command = [*render, "--listen", args.output]
    if args.view:
        if len(args.view) > 24 or args.seat or args.from_tick:
            raise ValueError("Choose 1..24 named views without --seat or --from-tick")
        for name in args.view:
            command.extend(["--view", name])
    else:
        if not args.replay.is_file():
            raise FileNotFoundError(args.replay)
        command.extend(["--replay", args.replay, "--seat", str(args.seat), "--from-tick", str(args.from_tick)])
    if args.speakers:
        command.append("--speakers")
    run = subprocess.run(command, capture_output=True, text=True, timeout=120, errors="replace")
    if run.returncode:
        raise RuntimeError(run.stderr.strip() or run.stdout.strip())
    import wave
    metrics = next((json.loads(line[9:]) for line in run.stdout.splitlines() if line.startswith("UW_AUDIO ")), None)
    with wave.open(str(args.output), "rb") as mix:
        emit(ok=True, path=str(args.output.resolve()), seat=None if args.view else args.seat, views=args.view, hz=mix.getframerate(),
             mix="speakers" if args.speakers else "headphones",
             channels=mix.getnchannels(), frames=mix.getnframes(),
             duration=mix.getnframes()/mix.getframerate(), metrics=metrics,
             log="\n".join(line for line in run.stdout.splitlines() if not line.startswith("UW_AUDIO ")),
             sha256=hashlib.sha256(args.output.read_bytes()).hexdigest())


def sweep(args):
    from balance import measure
    result = measure(args.seed, args.pairs, args.details, args.matrix, args.cyborg, args.alien,
                     stream=emit if args.jsonl else None, delay_ticks=args.delay_ticks,
                     spares=(args.cyborg_spare, args.alien_spare), island=args.island,
                     bonds=(args.cyborg_bond, args.alien_bond), full_prep=args.full_prep)
    if args.jsonl:
        result["kind"] = "summary"
    emit(ok=True, **result)


def bench(args):
    if args.render:
        require_game()
    if os.name != "nt" or not all(path.is_file() for path in (GAME, SERVER, LEVEL)):
        raise FileNotFoundError("Build the Windows client, server and level with uw.cmd build.")
    if args.record and not (BIN / "undertow_agent.exe").is_file():
        raise FileNotFoundError("Recording verification requires undertow_agent.exe. Run uw.cmd build.")
    from playtest import measure
    emit(ok=True, **measure(args))


def playback_devices():
    if os.name != "nt" or not GAME.is_file():
        raise FileNotFoundError("Build the desktop client on Windows with uw.cmd build.")
    result = subprocess.run([GAME, "--audio-devices"], capture_output=True, text=True,
                            errors="replace", timeout=12)
    if result.returncode:
        raise RuntimeError(result.stderr.strip() or "Could not enumerate audio outputs")
    return json.loads(result.stdout)["devices"]


def audio_devices(args):
    emit(ok=True, devices=playback_devices())


def play(args):
    if args.hidden and not args.frames:
        raise ValueError("A hidden play session requires --frames N.")
    if os.name == "nt" and (args.build or not GAME.is_file() or not LEVEL.is_file() or not SERVER.is_file()):
        status = build(argparse.Namespace(agent=False, inspect=False, headless=False, offline=False, reexport=False, hunters=False, station=False))
        if status:
            return status
    require_game()
    outputs = args.audio_device
    if args.setup:
        if outputs or args.bot or args.hidden or args.frames or args.record:
            raise ValueError("Open --setup without automation, audio routing or recording.")
        return subprocess.run([GAME, "--duel-setup" if args.duel else "--setup"]).returncode
    if outputs is not None:
        if len(outputs) != (2 if args.duel else 1) or len(set(outputs)) != len(outputs):
            raise ValueError("Use one output for practice or two distinct outputs for --duel (left, right).")
        available = {d["index"] for d in playback_devices()}
        if not set(outputs) <= available:
            raise ValueError("Unknown output. Run uw.cmd audio-devices for current indices.")

    def route(index):
        return ["--audio-device", str(outputs[index])] if outputs else []

    common = ["--port", str(args.port)]
    if args.island:
        common.append("--island")
    if args.impaired:
        common.append("--impaired")
    options = ["--speakers"] if args.speakers else []
    record = ["--record", str(args.record.resolve())] if args.record else []
    if args.record and (args.record.exists() or args.record.suffix != ".jsonl"):
        raise ValueError("Choose a new .jsonl match recording path.")
    if args.hud:
        options.append("--hud")
    if args.captions:
        options.append("--captions")
    if args.bot:
        options.append("--bot")
    if args.frames:
        options += ["--frames", str(args.frames)]
    if args.hidden:
        options += ["--hidden", "--width", "960", "--height", "540", "--fps", "30"]
    pair = ["--role", args.role]
    if args.opponent:
        if (args.role in ("kestrel", "rook")) == (args.opponent in ("kestrel", "rook")):
            raise ValueError("Choose one cyborg and one alien.")
        pair += ["--opponent", args.opponent]
    if not args.duel:
        solo = [*pair, "--difficulty", args.difficulty, "--seed", str(args.seed)]
        return subprocess.run([GAME, "--practice", *common, *record, *solo, *options, *route(0)]).returncode
    if args.difficulty != "standard" or args.seed != 1:
        raise ValueError("--difficulty and --seed select a solo practice opponent.")
    children = []
    host = subprocess.Popen([SERVER, "--map", LEVEL, "--exit-when-empty", *pair, *record, *common],
                            creationflags=subprocess.CREATE_NO_WINDOW, stdout=subprocess.PIPE,
                            stderr=subprocess.STDOUT, text=True)
    try:
        ready = host.stdout.readline()
        if "Listening on 127.0.0.1:" not in ready:
            raise RuntimeError(ready.strip() or "Could not start the local server")
        print(ready.strip(), flush=True)
        for index, side in enumerate(("left", "right")):
            children.append(subprocess.Popen([GAME, "--join", "--side", side, *common, *options, *route(index)]))
        while all(c.poll() is None for c in children) and host.poll() is None:
            time.sleep(.1)
        if args.frames:
            for child in children:
                child.wait(timeout=20)
        return next((p.returncode for p in [*children, host] if p.returncode), 0)
    finally:
        for p in children:
            if p.poll() is None:
                p.terminate()
            p.wait()
        try:
            host.wait(timeout=2)
        except subprocess.TimeoutExpired:
            host.terminate()
            host.wait()
        host.stdout.close()


def mcp_server(args):
    if args.config:
        params = [str(Path(__file__).resolve()), "mcp"]
        if args.render:
            params.append("--render")
        if args.island:
            params.append("--island")
        emit(mcpServers={"undertow": {"command": sys.executable, "args": params}})
        return
    try:
        if args.render:
            inspector()
        from agent_mcp import serve
        serve(args.render, capture, island=args.island)
    except ImportError as e:
        print(f"{e}. Install the optional adapter with python -m pip install mcp==1.30.0",
              file=sys.stderr)
        return 2
    except (OSError, ValueError, RuntimeError) as e:
        print(str(e), file=sys.stderr)
        return 2


def cli():
    parser = argparse.ArgumentParser(description="Hunters Wake / Undertow",
        epilog="Quick start: build --agent, then check. Use COMMAND --help for examples and flags.")
    sub = parser.add_subparsers(required=True, dest="command")
    def command(name, handler, help_text):
        p = sub.add_parser(name, help=help_text, description=help_text)
        if name in {"sim", "freeze", "mcp", "check", "capture", "gallery", "pace", "listen", "play", "bench", "sweep"}:
            p.add_argument("--island", action="store_true", help="Use the large survival island instead of Tide Station.")
        p.set_defaults(handler=handler)
        return p
    p = command("doctor", doctor, "Report tools, map, readiness and the next command as JSON.")
    mode = p.add_mutually_exclusive_group()
    mode.add_argument("--desktop", action="store_true", help="Check desktop files instead of the agent.")
    mode.add_argument("--inspect", action="store_true", help="Check inspector files and agent content identity.")
    p = command("build", build, "Build the Windows game, portable agent or Vulkan inspector.")
    mode = p.add_mutually_exclusive_group()
    mode.add_argument("--agent", action="store_true", help="C++20, no CMake, server or GPU required.")
    mode.add_argument("--inspect", action="store_true", help="Build Vulkan inspection plus simulation. Linux x86-64 or Windows.")
    mode.add_argument("--headless", action="store_true", help="Build the Windows server and agent.")
    p.add_argument("--offline", action="store_true", help="Use the existing dependency cache.")
    art = p.add_mutually_exclusive_group()
    art.add_argument("--reexport", action="store_true", help="Rebuild the level and hunters from Blender source.")
    art.add_argument("--hunters", action="store_true", help="Rebuild all four hunters from Blender source.")
    art.add_argument("--station", action="store_true", help="Rebuild only the island, station and equipment.")
    p = command("sim", sim, "Accept one JSON request per line on stdin. Try sim --describe.")
    mode = p.add_mutually_exclusive_group()
    mode.add_argument("--file", type=Path, help="Read JSON Lines until the first failure.")
    mode.add_argument("--describe", action="store_true", help="Print commands, units and input fields.")
    mode.add_argument("--level", action="store_true", help="Print map geometry and spawns.")
    p.add_argument("--record", type=Path, help="Save successful inputs and resulting digest checks to a new file.")
    p = command("freeze", freeze, "Save and verify exact inputs so changes to practice AI cannot alter a replay.")
    p.add_argument("--file", type=Path, required=True, help="Existing scenario or recording.")
    p.add_argument("--output", type=Path, required=True, help="New .jsonl replay.")
    p = command("listen", listen, "Export a stereo replay or six seconds of ambience per view without an audio device.")
    p.add_argument("--speakers", action="store_true", help="Use the speaker mix. Default is headphones.")
    source = p.add_mutually_exclusive_group(required=True)
    source.add_argument("--replay", type=Path)
    source.add_argument("--view", nargs="+", choices=VIEWS, metavar="NAME", help="One to 24 cameras, in order.")
    p.add_argument("--seat", type=int, choices=(0,1), default=0)
    p.add_argument("--output", type=Path, required=True)
    p.add_argument("--from-tick", type=int, default=0, help="Skip ticks through this tick before starting the mix.")
    p = command("sweep", sweep, "Measure paired bot rounds, exchanging roles per seed. CPU only.")
    p.add_argument("--pairs", type=int, default=16, help="Seeds per pairing. The island runs four rosters, two camps each.")
    p.add_argument("--seed", type=int, default=1)
    p.add_argument("--delay-ticks", type=int, default=0,
                   help="Delay both pilots by 1..24 ticks, at 30 Hz. No simulated packet loss. Zero uses full rate.")
    p.add_argument("--matrix", action="store_true", help="Repeat each pair for all 16 tactic matchups.")
    p.add_argument("--full-prep", action="store_true", help="Use all five minutes of preparation on Wild Island.")
    for role in ("cyborg", "alien"):
        p.add_argument("--" + role + "-bond", choices=["auto", "none", "evolve", "shroud"], default="auto",
                       help="Island bond goal for this role. Still requires glass, fibre and a return to camp.")
        p.add_argument("--" + role, choices=["relaxed", "standard", "veteran"], default="standard")
        p.add_argument("--" + role + "-spare", choices=["auto", "none", "lure", "seals"], default="auto",
                       help="What this role tries to prepare. Travel and fitting time count.")
    format_group = p.add_mutually_exclusive_group()
    format_group.add_argument("--details", action="store_true", help="Include per-round seeds, results and digests.")
    format_group.add_argument("--jsonl", action="store_true", help="Stream a header, one row per round and group, then a summary.")
    p = command("bench", bench, "Measure real client prediction and server round trips. CPU only unless --render.")
    p.add_argument("--seconds", type=int, default=6)
    p.add_argument("--fps", type=int, default=120)
    p.add_argument("--duel", action="store_true", help="Use two separate local clients.")
    p.add_argument("--impaired", action="store_true", help="Apply 32..48 ms each way and 1 percent loss.")
    p.add_argument("--port", type=int, default=PORT+2)
    p.add_argument("--record", type=Path, help="Write a new server trace and verify it offline.")
    p.add_argument("--render", action="store_true", help="Measure hidden Vulkan presentation as well.")
    p.add_argument("--width", type=int, default=1280)
    p.add_argument("--height", type=int, default=720)
    p = command("mcp", mcp_server, "Expose a private match over MCP stdio. Requires the optional Python MCP SDK.")
    p.add_argument("--config", action="store_true", help="Print a local client configuration and exit.")
    p.add_argument("--render", action="store_true", help="Include the windowless Vulkan screenshot tool.")
    p = command("check", check, "Run a scenario twice and verify exact repeatability after reset.")
    p.add_argument("--desktop", action="store_true", help="Use the hidden Windows display path for rendering.")
    p.add_argument("--file", type=Path, help="Default is first-cell on Tide Station or camp on Wild Island.")
    p.add_argument("--render", action="store_true", help="Verify the inspector and capture the last tick.")
    p = command("pace", pace, "Measure an animated view or a Vulkan replay segment, including GPU pass times where available.")
    p.add_argument("--desktop", action="store_true", help="Use the hidden Windows display path for rendering.")
    p.add_argument("--camera", default="first", choices=CAMERAS, help="Offline only. External angles require HUD off.")
    source = p.add_mutually_exclusive_group(required=True)
    source.add_argument("--view", choices=VIEWS)
    source.add_argument("--replay", type=Path)
    p.add_argument("--at-ms", type=int, help="Start the animation clock here for a named view.")
    p.add_argument("--from-tick", type=int, help="Required with --replay.")
    p.add_argument("--seat", type=int, choices=(0, 1), default=0)
    p.add_argument("--frames", type=int, default=121, help="Frame count including six warm-up frames.")
    p.add_argument("--fps", type=int, default=120, help="Target rate and replay sampling frequency.")
    p.add_argument("--hud", action="store_true")
    p.add_argument("--captions", action="store_true", help="Caption sounds from this replay seat.")
    p.add_argument("--output", type=Path, default=ROOT / "out/checks/pace.png")
    p.add_argument("--width", type=int, default=1920)
    p.add_argument("--height", type=int, default=1080)
    p = command("gallery", gallery, "Capture up to 24 named Vulkan views in one run.")
    p.add_argument("--captions", action="store_true", help="Caption sounds from this replay seat.")
    p.add_argument("--desktop", action="store_true", help="Use the hidden Windows display path for rendering.")
    p.add_argument("--camera", default="first", choices=CAMERAS, help="Offline only. External angles require HUD off.")
    p.add_argument("views", nargs="*", help=", ".join(VIEWS))
    p.add_argument("--at-ms", type=int, help="Set the environment clock for all named views.")
    p.add_argument("--replay", type=Path, help="JSONL simulation or server recording")
    p.add_argument("--ticks", type=int, nargs="+", help="Increasing replay tick numbers to inspect")
    p.add_argument("--seat", type=int, choices=[0, 1], default=0)
    p.add_argument("--hud", action="store_true")
    p.add_argument("--output", type=Path, default=ROOT / "out/checks/gallery")
    p.add_argument("--width", type=int, default=1280)
    p.add_argument("--height", type=int, default=720)
    p = command("capture", snapshot, "Capture a Vulkan frame from a view or the final tick of a replay.")
    p.add_argument("--desktop", action="store_true", help="Use the hidden Windows display path for rendering.")
    mode = p.add_mutually_exclusive_group()
    mode.add_argument("--view", choices=VIEWS)
    p.add_argument("--at-ms", type=int, help="Set the environment clock for a named view.")
    mode.add_argument("--replay", type=Path)
    p.add_argument("--camera", default="first", choices=CAMERAS)
    p.add_argument("--seat", type=int, choices=(0, 1), default=0)
    p.add_argument("--hud", action="store_true")
    p.add_argument("--captions", action="store_true", help="Caption sounds from this replay seat.")
    p.add_argument("--output", type=Path, default=ROOT / "out/checks/frame.png")
    p.add_argument("--width", type=int, default=1280)
    p.add_argument("--height", type=int, default=720)
    command("audio-devices", audio_devices, "List local playback outputs for separate headphones.")
    p = command("play", play, "Start solo practice. Use --duel for a server and two local clients.")
    p.add_argument("--record", type=Path, help="Record server commands and state checks to a new .jsonl replay.")
    roster = ["kestrel", "rook", "mantle", "sail"]
    p.add_argument("--setup", action="store_true", help="Choose the hunters and map in the game window.")
    p.add_argument("--role", choices=roster, default="kestrel")
    p.add_argument("--opponent", choices=roster)
    p.add_argument("--difficulty", choices=["relaxed", "standard", "veteran"], default="standard")
    p.add_argument("--seed", type=int, default=1, help="Repeat a specific practice opponent.")
    p.add_argument("--duel", action="store_true", help="Closing either window ends the local session.")
    p.add_argument("--speakers", action="store_true", help="Mix for stereo speakers. Default is headphones.")
    p.add_argument("--audio-device", type=int, nargs="+", metavar="INDEX",
                   help="Playback index from audio-devices. For --duel supply two distinct indices, left then right.")
    p.add_argument("--build", action="store_true", help="Build first, including the map and shaders.")
    p.add_argument("--frames", type=int, help="Exit after N frames per client.")
    p.add_argument("--hidden", action="store_true", help="Run a limited 960x540 check without taking desktop focus.")
    p.add_argument("--port", type=int, default=PORT)
    p.add_argument("--impaired", action="store_true", help="Emulate delay and packet loss.")
    p.add_argument("--bot", action="store_true", help="Let the practice policy play the local seats.")
    p.add_argument("--hud", action="store_true", help="Start with optional senses on.")
    p.add_argument("--captions", action="store_true", help="Turn on sound captions independently of senses.")
    args = parser.parse_args()
    try:
        return args.handler(args) or 0
    except (OSError, RuntimeError, ValueError, subprocess.SubprocessError) as e:
        emit(ok=False, command=args.command, error=str(e))
        return 2
    except KeyboardInterrupt:
        return 130


if __name__ == "__main__":
    sys.exit(cli())
