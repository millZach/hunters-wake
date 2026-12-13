# Hunters Wake

A first-person survival duel at Tide Station, built on **Undertow**, a custom C++20 and Vulkan engine.

![Tide Station at high water, captured in the Vulkan client with the HUD off](docs/tide-station.png)

Two hunters start on opposite sides of the station. There are 45 seconds to salvage a yellow cell, choose a route and put up cover. The striped barriers then fold away and the hunt lasts up to two minutes. Water rises over the lower apron and slows a crossing through the service tunnel. The upper walkway stays dry and exposed.

**Kestrel**, the cyborg, scores by keeping the other hunter in clear view while holding focus for 0.8 seconds. **Mantle**, the alien, scores by making close contact. A timeout is a draw. Ready up to trade roles and play another round.

This first playable build covers the station, a practice opponent and local multiplayer. The shell settlement across the water is a landmark. The larger island, wildlife and final character art are still in development.

## Play on Windows

Use x64 Windows with a Vulkan 1.3 driver, Python 3.10+ and Visual Studio 2022 with the C++ desktop workload, Windows SDK and CMake tools. Run these commands in the checkout. The first launch builds the game, installs pinned dependencies under `out` and cooks the included Blender export.

```powershell
.\uw.cmd play
.\uw.cmd play --duel
```

The first command runs solo practice. The second starts one dedicated server and two side-by-side clients on the same PC. Click a window to capture the mouse. Both clients share the local keyboard and mouse. Close either window to end a duel launched this way. Add `--bot` to let the practice policy drive the local seats.

For a double-click launch, use **Play Solo.cmd** or **Play Duel.cmd**. After a build, `out/bin/HuntersWake.exe` also starts solo practice directly.

The server listens only on the loopback interface. To start processes separately, run the server below, then run the client command once in each of two terminals.

```powershell
.\out\bin\undertow_server.exe --map out/bin/data/station.utw
.\out\bin\HuntersWake.exe --join
```

### Controls

Gameplay starts with **no HUD**. Press **H** for the cyborg's cyan focus marker or the alien's amber arcs. Press it again for a clear view. The countdown chimes and moving barriers signal the hunt even when the overlay is off.

| Input | Action |
| --- | --- |
| WASD and mouse | Move and look |
| Left Shift, Left Ctrl or C, Space | Sprint, crouch, jump |
| E, Q | Gather a nearby cell, place cover ahead |
| Hold left mouse | Focus as Kestrel |
| Enter | Ready for a role swap after a result |
| F1, F3 | Controls, frame and network diagnostics |
| F11, F12 | Fullscreen, save a PNG under `out/bin/captures` |
| Esc | Dismiss help, release the mouse or close when released |

## Drive the match from code

The portable agent build needs Python 3.10+ and a C++20 compiler. It runs the same fixed-step match without a graphics device, display or server. Use `python3` on Linux.

```sh
python tools/uw.py build --agent
python tools/uw.py check
python tools/uw.py sim --describe
```

The [agent guide](AGENTS.md) covers the Python API, the `undertow/1` JSON Lines protocol, optional MCP tools and exact-tick replays. A session can drive either seat, inspect the map, verify state, record a bug and render it from both perspectives.

```python
from tools.undertow import Session

with Session() as match:
    match.step(80, p0={"forward": 1, "yaw": 10})
    match.step(p0={"buttons": ["interact"]})
    match.expect("/players/0/carrying", True)
```

## Build and inspect

```powershell
.\uw.cmd build
.\uw.cmd build --offline
.\uw.cmd capture --replay scenarios/first-cell.jsonl --seat 1 --output out/north.png
```

The first command builds the desktop targets. After dependencies have been installed, use the offline command for local iteration. Use `build --headless` for the Windows server and agent. Set `UNDERTOW_CACHE` to share the vcpkg binary cache between checkouts.

| Component | Responsibility |
| --- | --- |
| [Simulation](src/sim) | Fixed 60 Hz rules, movement, line of sight, tide and bot navigation |
| [Server](src/server) and [transport](src/network) | Authoritative results, 30 Hz snapshots, connection and map checks |
| [Client](src/client) | SDL3 input and audio, prediction, interpolation and Vulkan rendering |
| [Agent](src/agent) | Isolated sessions, state queries, assertions and replay |
| [Cooker](src/cook) | Validate Blender markers, collision and geometry, then produce matching server and client data |

The game uses GameNetworkingSockets for local transport and Jolt for ray queries. The client compiles HLSL to SPIR-V at build time. Its render passes cover shadows, planar reflections, weather, water, contact shading, edge smoothing and the optional overlay.

## Tide Station

| Low tide | The shell settlement |
| --- | --- |
| ![Raised barriers and rain on the concrete apron](docs/low-tide.png) | ![The causeway and vaulted shell entrance across the inlet](docs/causeway.png) |

All screenshots above come from the game. The [Blender sources](content/blender) generate [the level export](content/tide-station.glb) and an editable scene. To rebuild them, install Blender 5.2 or set `BLENDER_EXE` to its executable, then run `./uw.cmd build --offline --reexport`. The local working scene is written to `out/art/Tide Station.blend`.
