"""Optional stdio adapter. Each connection owns a private, fixed-tick match."""
import tempfile
from pathlib import Path
from threading import RLock
from typing import Any, Literal

from mcp.server.fastmcp import FastMCP, Image
from pydantic import BaseModel, ConfigDict, Field
from undertow import INSPECT_AGENT, Session


Tactic = Literal["auto", "stalk", "rush", "flank", "ambush"]
Level = Literal["relaxed", "standard", "veteran"]
Spare = Literal["auto", "none", "lure", "seals"]
Bond = Literal["auto", "none", "evolve", "shroud"]


class Input(BaseModel):
    """A single seat's controls. Omitted axes stop movement. Omitted angles preserve the view."""
    model_config = ConfigDict(extra="forbid", strict=True)
    forward: float | None = Field(None, ge=-1, le=1)
    strafe: float | None = Field(None, ge=-1, le=1, description="Positive goes right")
    yaw: float | None = Field(None, ge=-360, le=360, description="Absolute degrees, positive right")
    pitch: float | None = Field(None, ge=-89, le=89, description="Absolute degrees, positive up")
    buttons: list[Literal["interact", "shelter", "sprint", "jump", "crouch", "focus", "ready", "strike",
                           "scope", "mend", "ward", "bind", "decoy", "evolve", "shroud"]] | None = None
    bot: bool | None = Field(None, description="Use the practice policy. Omit manual controls when true.")


def serve(render, capture, *, island=False):
    server = FastMCP("Undertow", log_level="WARNING", instructions=(
        "Control one isolated Hunters Wake match. Observe or inspect the map, then step at 60 Hz. "
        "State changes only when you call step or reset. Use expect to verify the outcome."))
    lock = RLock()
    with tempfile.TemporaryDirectory(prefix="undertow-") as folder:
        replay = Path(folder) / "current.jsonl" if render else None
        exe = INSPECT_AGENT if render else None
        with Session(record=replay, executable=exe, island=island) as sim:
            @server.tool()
            def describe() -> dict[str, Any]:
                """Get protocol, actions, angle conventions, time limits and a working example."""
                with lock:
                    return sim.request("describe")["capabilities"]

            @server.tool()
            def level() -> dict[str, Any]:
                """Get the map ID, spawns, pickups, boxes and walkable ramps. Units are metres."""
                with lock:
                    r = sim.request("map")
                    return {**r["map"], "map_id": r["map_id"], "pickups": r["state"]["pickups"]}

            if island:
                @server.tool()
                def survey(seat: Literal[0, 1] = 0, goal_xz: tuple[float, float] | None = None,
                           center_xz: tuple[float, float] | None = None,
                           radius: int = 6, step_m: float = 1.0) -> dict[str, Any]:
                    """Read a local island patch. Optional destination [x,z] gives walking waypoints from the seat. Rows run south, columns east. A dot is open, ~ water and # blocked. Radius 1..16, spacing 0.25..3 metres. Requery partial routes after moving. Never advances the match."""
                    with lock:
                        return sim.survey(seat, goal_xz=goal_xz, center_xz=center_xz,
                                          radius=radius, step_m=step_m)

            @server.tool()
            def observe() -> dict[str, Any]:
                """Inspect tick, phase, water, score, players, interactions and digest without stepping."""
                with lock:
                    return sim.observe()

            @server.tool()
            def reset(seed: int = 1, swapped: bool = False, tactics: tuple[Tactic, Tactic] | None = None,
                      levels: tuple[Level, Level] | None = None, spares: tuple[Spare, Spare] | None = None,
                      delay_ticks: int = 0, bonds: tuple[Bond, Bond] | None = None, full_prep: bool = False,
                      roster: tuple[Literal["kestrel", "rook"], Literal["mantle", "sail"]] | None = None) -> dict[str, Any]:
                """Start at tick zero. Roster always lists cyborg then alien. Tactics, levels, bonds and spares use seat order. On the island full_prep keeps all five minutes. Bots gather their own supplies. swapped puts the alien first."""
                with lock:
                    if not 0 <= seed <= 4294967295:
                        raise ValueError("Seed must fit uint32")
                    if not 0 <= delay_ticks <= 24:
                        raise ValueError("Use a delay between 0 and 24 ticks")
                    if sim.log:
                        sim.log.seek(0)
                        sim.log.truncate()
                    return sim.reset(seed, swapped=swapped, tactics=tactics, levels=levels,
                                     spares=spares, delay_ticks=delay_ticks, roster=roster,
                                     bonds=bonds, full_prep=full_prep)

            @server.tool()
            def step(ticks: int = 1, p0: Input | None = None, p1: Input | None = None,
                     until: Literal["result"] | None = None) -> dict[str, Any]:
                """Advance 1–18000 ticks. Seat 0 starts cyborg, 1 alien. Returns events and state."""
                with lock:
                    return sim.request("step", ticks=ticks, **({"until": until} if until else {}),
                        p0=p0.model_dump(exclude_none=True) if p0 else {},
                        p1=p1.model_dump(exclude_none=True) if p1 else {})

            @server.tool()
            def expect(path: str, equals: Any, tolerance: float | None = None) -> dict[str, Any]:
                """Check a JSON pointer into state. Numeric tests accept an absolute tolerance."""
                with lock:
                    state = sim.expect(path, equals, tolerance=tolerance)
                    return {"passed": True, "tick": state["tick"], "digest": state["digest"]}

            if render:
                @server.tool()
                def screenshot(seat: Literal[0, 1] = 0, hud: bool = False,
                               camera: Literal['first', 'rear', 'front', 'left', 'right'] = 'first',
                               captions: bool = False) -> Image:
                    """Render this tick in Vulkan. Only first person supports optional senses or sound captions."""
                    with lock:
                        png = Path(folder) / "view.png"
                        frame = capture(png, replay=replay, island=island, seat=seat, hud=hud, captions=captions,
                                        width=960, height=540, camera=camera)
                        if frame["tick"] != sim.observe()["tick"]:
                            raise RuntimeError("Capture tick mismatch")
                        return Image(data=png.read_bytes(), format="png")

            server.run(transport="stdio")
