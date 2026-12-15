"""Small synchronous API for Undertow's JSON Lines protocol. No pip packages."""
from __future__ import annotations

import json
import os
import re
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
BIN = ROOT / "out/bin"
QUICK = ROOT / "out/agent" / sys.platform
SUFFIX = ".exe" if os.name == "nt" else ""
PROTOCOL = "undertow/1"
INSPECTOR = BIN / "HuntersWake.exe" if os.name == "nt" else QUICK / "undertow_inspect"
INSPECT_AGENT = INSPECTOR.parent / ("undertow_agent" + SUFFIX)


def shader_entries():
    manifest = (ROOT / "CMakeLists.txt").read_text(encoding="utf-8")
    entries = re.findall(r"^compile_shader\((\w+) (\w+) (\w+)\)$", manifest, re.M)
    if not entries:
        raise RuntimeError("Missing shader entry points")
    return entries


def agent_path():
    name = "undertow_agent" + SUFFIX
    # Prefer the last build for this OS. A WSL build and a Windows build can coexist.
    options = [d / name for d in (BIN, QUICK) if (d / name).is_file()]
    if not options:
        raise FileNotFoundError("Build the agent first with python tools/uw.py build --agent")
    return max(options, key=lambda p: p.stat().st_mtime_ns)


class EngineError(RuntimeError):
    def __init__(self, reply):
        super().__init__(reply["error"])
        self.reply = reply


class Session:
    """A new private match per context manager. No display, socket or credentials."""

    def __init__(self, *, record=None, executable=None, level=None, island=False):
        self.island = island
        self.executable = Path(executable) if executable else agent_path()
        self.level = Path(level) if level else self.executable.parent / "data/station.utw"
        self.record = Path(record) if record else None
        self.process = None
        self.log = None
        self._seq = 0

    def __enter__(self):
        if self.process:
            raise RuntimeError("Session is already open")
        if not self.level.is_file():
            raise FileNotFoundError(f"No cooked world at {self.level}. Run the build again.")
        if self.record:
            self.record.parent.mkdir(parents=True, exist_ok=True)
            self.log = self.record.open("x", encoding="utf-8", newline="\n")
        try:
            self.process = subprocess.Popen(
                [str(self.executable), "--map", str(self.level)] + (["--island"] if self.island else []),
                stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True,
                bufsize=1, encoding="utf-8")
            self.request("reset" if self.log else "describe")
            return self
        except BaseException:
            self.close()
            raise

    def send(self, line):
        """Send one raw request. Validation errors return a reply and leave the match intact."""
        if not self.process:
            raise RuntimeError("Use 'with Session() as session:'")
        if "\n" in line or "\r" in line or not line.strip():
            raise ValueError("Expected a single non-empty line")
        self.process.stdin.write(line + "\n")
        self.process.stdin.flush()
        response = self.process.stdout.readline()
        if not response:
            raise RuntimeError(f"Agent stopped unexpectedly (exit {self.process.poll()})")
        reply = json.loads(response)
        if reply.get("protocol") != PROTOCOL:
            raise RuntimeError("Unexpected Undertow protocol. Rebuild the agent.")
        if self.log and reply["ok"] and reply["op"] in ("reset", "step", "frames", "expect"):
            self.log.write(line + "\n")
            if reply["op"] != "expect":
                self.log.write(json.dumps({"op": "expect", "path": "/digest",
                                           "equals": reply["state"]["digest"]}) + "\n")
            self.log.flush()
        return reply

    def request(self, op, **fields):
        """Return a full response, including events, state, protocol and map_id."""
        self._seq += 1
        command = {"id": self._seq, "op": op, **fields}
        reply = self.send(json.dumps(command, allow_nan=False))
        if not reply["ok"]:
            raise EngineError(reply)
        return reply

    def observe(self):
        return self.request("observe")["state"]

    def survey(self, seat=0, *, goal_xz=None, center_xz=None, radius=6, step_m=1.0):
        """Read an outdoor island patch and optional walking route, without advancing time.

        Rows increase toward +Z and columns toward +X, from origin_xz. A dot is
        clear, ~ is water and # is blocked. Route points start ahead of the
        supplied seat. For partial routes survey again after moving.
        """
        args = dict(seat=seat, radius=radius, step_m=step_m)
        if center_xz is not None:
            args["center_xz"] = list(center_xz)
        if goal_xz is not None:
            args["goal_xz"] = list(goal_xz)
        return self.request("survey", **args)["survey"]

    def reset(self, seed=1, *, swapped=False, tactics=None, levels=None, spares=None, delay_ticks=0, roster=None,
              bonds=None, full_prep=False):
        settings = {"seed": seed, "swapped": swapped}
        if roster is not None:
            settings["roster"] = list(roster)
        if delay_ticks:
            settings["delay_ticks"] = delay_ticks
        if bonds is not None:
            settings["bonds"] = list(bonds)
        if full_prep:
            settings["full_prep"] = full_prep
        if tactics is not None:
            settings["tactics"] = list(tactics)
        if levels is not None:
            settings["levels"] = list(levels)
        if spares is not None:
            settings["spares"] = list(spares)
        return self.request("reset", **settings)["state"]

    def step(self, ticks=1, *, p0=None, p1=None, until=None):
        """Advance the match. With until='result', stop before either bot can rematch."""
        extra = {"until": until} if until is not None else {}
        return self.request("step", ticks=ticks, p0={} if p0 is None else p0,
                            p1={} if p1 is None else p1, **extra)["state"]

    def expect(self, path, equals, *, tolerance=None):
        extra = {} if tolerance is None else {"tolerance": tolerance}
        return self.request("expect", path=path, equals=equals, **extra)["state"]

    def close(self):
        if self.process:
            try:
                self.process.stdin.close()
                self.process.wait(timeout=3)
            except (subprocess.TimeoutExpired, BrokenPipeError):
                self.process.kill()
                self.process.wait()
            finally:
                self.process.stdout.close()
                self.process = None
        if self.log:
            self.log.close()
            self.log = None

    def __exit__(self, *_):
        self.close()
