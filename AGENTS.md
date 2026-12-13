# Working on Hunters Wake

Undertow is a C++20 game engine. The quickest feedback comes from a private match that runs as fast as the caller can step it. It has no renderer, audio, network, account or key. The graphical client and dedicated server use the same movement and match code.

## First five minutes

Run from the repository root with Python 3.10+ and a C++20 compiler. On Windows, `./uw.cmd` is shorthand for `python tools/uw.py`. Use `python3` on Linux.

```sh
python tools/uw.py doctor
python tools/uw.py build --agent
python tools/uw.py check
python tools/uw.py sim --describe
```

A fresh checkout reports `ready: false` until the first build. `build --agent` fetches three hash-checked upstream archives and compiles the level cooker and agent. It uses MSVC on Windows and `c++` or `CXX` on Linux. Rebuild after editing native code or the level. Use `--offline` once dependencies are cached.

`check` replays [first-cell](scenarios/first-cell.jsonl) twice. Expect a pickup at tick 81, shelter at 82, the hunt at 2700 and water at 0.75 m at tick 5100. A second fixture covers [the timer and role swap](scenarios/role-swap.jsonl). A failed expectation returns a nonzero status and identifies the command, tick, expected value and observation.

## Choose an interface

**Python** works with the standard library. Run this from the repository root.

```python
from tools.undertow import Session

with Session() as match:
    print(match.request("map")["map"]["spawns"])
    match.step(80, p0={"forward": 1, "yaw": 10})
    match.expect("/players/0/nearby", [0])
    reply = match.request("step", p0={"buttons": ["interact"]})
    print(reply["events"])
    print(match.expect("/players/0/carrying", True)["digest"])
```

Use `Session(record="out/take.jsonl")` with a new filename to save inputs and digest checkpoints. Use one context manager per independent experiment. `EngineError.reply` holds a rejected request's response. A bad command leaves the match unchanged.

**JSON Lines** works from any language. Start `python tools/uw.py sim`, keep stdin open and flush one UTF-8 object per line. Stdout emits one response per command. An optional `id` is echoed. The native executable can be started directly using the path returned by `doctor`.

```jsonl
{"op":"describe"}
{"op":"map"}
{"op":"step","ticks":80,"p0":{"forward":1,"yaw":10},"p1":{"bot":true}}
{"op":"step","p0":{"buttons":["interact"]},"p1":{"bot":true}}
{"op":"expect","path":"/players/0/carrying","equals":true}
{"op":"observe"}
{"op":"reset"}
```

- Each command advances zero ticks unless it is a `step`. The range is 1–18000 ticks per step. Commands are limited to 64 KiB.
- Coordinates are metres in `[x,y,z]`. Y points up. Yaw 0 faces −Z. Positive yaw turns right and positive pitch looks up. Supply absolute angles in degrees.
- The `p0` and `p1` keys always refer to seats. Roles swap on rematch. The bot flag applies to one command. Do not combine it with manual controls on the same seat.
- Forward and strafe range from −1 to 1. Omitted movement axes stop input. Omitted angles preserve view. Sprint, crouch and focus are held. Interact, shelter, jump and ready pulse on the first tick.
- Read `state.players[i].nearby`, `can_place`, `placement` and `sees_other_eye` before deciding what to do. The latter tests one sightline. A tag can also succeed on visible body regions.
- `expect` takes a JSON pointer relative to `state`. Give numeric comparisons an absolute `tolerance` when appropriate. The [stairs fixture](scenarios/stairs.jsonl) covers a crouched reversal, crossing the upper deck and splashing on descent.
- `events` reports interactions and phase transitions, including the round result when a long step crosses the finish.
- A digest identifies the observable state and cooked map for regression checks on the same build. It is not a promise of identical floats across arbitrary compilers. For long-lived scenarios, assert the mechanics that matter.

**MCP** is optional. Install `mcp==1.30.0` in your Python environment. Run `python tools/uw.py mcp --config` to print a configuration for this checkout. It does not edit client settings. The stdio server owns one private match, with `describe`, `level`, `observe`, `step`, `expect` and `reset`. After the Windows desktop build, add `--render` to the configuration command to enable `screenshot`. The server exposes no shell, path input or live player controls.

## Reproduce and inspect a failure

```powershell
.\uw.cmd sim --file scenarios/first-cell.jsonl --record out/take.jsonl
.\uw.cmd check --file out/take.jsonl
.\uw.cmd capture --replay out/take.jsonl --seat 0 --output out/south.png
.\uw.cmd capture --replay out/take.jsonl --seat 1 --hud --output out/north.png
```

For a bad transition, shorten a replay to the last good command, reduce the next step's tick count and discard expectations that refer to later ticks. Capture both seats at the same tick. The capture path uses the native Vulkan renderer on Windows, so it needs a desktop session and a compatible graphics device even with a hidden window. The camera uses the simulated pose without network smoothing. The deterministic state is the regression signal. Pixels can vary with the driver.

## Where changes belong

| Change | Source | Narrow check |
| --- | --- | --- |
| Match rules, movement, sight, practice policy | [match.hpp](include/undertow/match.hpp), [src/sim](src/sim) | Rebuild the agent, then run the relevant scenario |
| Protocol, Python, MCP | [src/agent](src/agent), [tools](tools) | `python tests/agent_contract.py` or `python tests/mcp_session.py` |
| Prediction, controls, audio, HUD | [src/client](src/client) | Start practice. Check each role and both H states |
| Graphics | [renderer.cpp](src/client/renderer.cpp), [shaders](shaders) | Rebuild the desktop and compare the same named view |
| Networking | [src/network](src/network), [src/server](src/server) | Use the local pair check below |
| Geometry and collision | [content/blender](content/blender), [cooker](src/cook/main.cpp), [world.cpp](src/world.cpp) | Re-export, check the manifest and replay movement |

Preserve the 60 Hz authoritative tick and 30 Hz snapshots. Keep wall clocks, sockets, rendering and UI outside the match. Use [the world contract](include/undertow/world.hpp) for coordinates. Shared rules such as reach and placement belong in the simulation. Keep agent control in a private process.

## Desktop iteration

```powershell
.\uw.cmd build --offline
.\uw.cmd check --render
.\uw.cmd capture --view high --output out/high.png
.\uw.cmd play --duel --bot --hidden --frames 180
```

Omit `--offline` for the first desktop build. Use `capture --help` for the view list. For movement or transport changes, build only the relevant check.

```powershell
.\tools\build.ps1 -Offline -Targets undertow_match_checks
.\out\bin\undertow_match_checks.exe --map out/bin/data/station.utw
.\tools\build.ps1 -Offline -Targets undertow_local_pair
.\out\bin\undertow_local_pair.exe --map out/bin/data/station.utw --impaired
```

For art changes, edit the Blender sources and run `./uw.cmd build --offline --reexport`. Keep the exported GLB together with its source changes. Use the generated Blender scene under `out/art` for inspection. A new GLB changes the map fingerprint. Rebuild any other active agent build and regenerate local recordings before comparing frames. Keep generated binaries, caches, captures and private references out of Git.
