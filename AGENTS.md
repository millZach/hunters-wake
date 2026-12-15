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

`check` replays [first-cell](scenarios/first-cell.jsonl) twice. Expect a pickup at tick 81, shelter at 82, the hunt at 1440 and water at 0.75 m at tick 2820. Other fixtures cover [the timer and role swap](scenarios/role-swap.jsonl), [an interrupted reach and a successful tag](scenarios/reach.jsonl) and [a complete practice duel](scenarios/first-hunt.jsonl). A failed expectation returns a nonzero status and identifies the command, tick, expected value and observation.

## Wild Island

Pass `--island` to `sim`, `mcp`, `play`, `check`, `freeze`, `sweep`, `bench`, `gallery`, `capture`, `listen` or `pace`. The CLI keeps the smaller Tide Station as the default for existing scripts. The interactive setup screen opens on Wild Island. Use the same map for recording and replay. A map mismatch fails before any input is applied.

```sh
python tools/uw.py sim --island --describe
python tools/uw.py check --island --file scenarios/island/camp.jsonl
python tools/uw.py freeze --island --file scenarios/island/approach.jsonl --output out/approach.jsonl
python tools/uw.py check --island --file out/approach.jsonl
python tools/uw.py sweep --island --pairs 2 --seed 251 --jsonl
python tools/uw.py sweep --island --matrix --pairs 1 --seed 901
python tools/uw.py sweep --island --pairs 2 --seed 251 --full-prep --cyborg-bond shroud --alien-bond evolve
python tools/uw.py gallery --island waterfall gorge lip plunge spray cascade riffle ford creek outflow surf --at-ms 7860 --output out/water
python tools/uw.py listen --island --view waterfall gorge plunge riffle cascade --output out/cascade.wav
python tools/uw.py gallery --island camp camp-north bower river fieldcraft wood-bundle timber hidden --output out/woods
python tools/uw.py gallery --island ratchet ratchet-head ratchet-stride ratchet-warn bond bond-alien bond-locked --output out/details
python tools/uw.py gallery --island gloam gloam-head gloam-front gloam-side gloam-top gloam-hide gloam-stride gloam-warn --at-ms 7125 --output out/predator
# Same thicket and camera, 400 ms later, after the Gloam has shed its disguise.
python tools/uw.py gallery --island gloam-hide --at-ms 7525 --output out/reveal
```

```python
from tools.undertow import Session

with Session(island=True) as match:
    site = match.request("map")["map"]
    state = match.reset(seed=78, roster=["rook", "sail"], swapped=True)
    print(site["bounds_m"], site["camps"], site["dens"])
    bot = {"bot": True}
    state = match.step(750, p0=bot, p1=bot)
    for hunter in state["players"]:
        print(hunter["hunter"], hunter["health"], hunter["satchel"], hunter["craft"])
    for _ in range(4):
        state = match.step(18000, p0=bot, p1=bot, until="result")
        if state["phase"] == "result":
            break
    print(state["winner"], state["outcome"], state["digest"])
```

- The island `approach.jsonl` fixture plays Rook and Sail through a result. CI compares every recorded input and checkpoint between Linux and Windows. Use a new output filename for each freeze.
- `sweep --island` runs both seats of every pairing for each seed. Add `--matrix` for all 16 combinations of tactics (128 rounds per seed). Repeat the same seeds with `--full-prep` and compare `by_roster`, `seat_wins`, `upgrades` and `hunt_seconds` separately for each preparation length. A pooled win rate can hide an advantage after a longer opening.
- During an island hunt, the practice pilot remembers the last sighting. A loud footfall or an echo can update the search area once every 12 ticks, rounded to a two-metre patch. Look for `guard trail`, `guard snare` or `search` in the pilot's `intent` when testing a hidden approach.
- Roster order is always cyborg then alien. Swap seats independently. The five-minute preparation ends early only when both hunters ready up with shelters. The solo server pilot waits for the human's signal. Independent test pilots can offer an early start, and `full_prep` keeps them preparing for all five minutes. The hunt lasts up to fifteen minutes. All timers use 60 Hz.
- Run `describe` and read `capabilities.recipes`. Use a recipe's `action` in the input buttons array. Check `players[i].craft[action]` for costs already met, placement and any blocker. Buttons `interact`, `shelter`, `mend`, `ward`, `bind`, `decoy`, `evolve` and `shroud` pulse once per step. Hold `scope` to magnify. The alien uses `focus` for a pulse and `strike` for contact.
- To compare gear with the same seeds, use `reset(bonds=['evolve','shroud'], full_prep=True)`. Bond preferences use seat order in Python and MCP. Sweep flags use role order and swap seats automatically. Use `none` as a control. The preference never grants free resources. `full_prep` stops the bots from readying early.
- The two camp recipes are mutually exclusive. Both cost two fibre and two tideglass. Read `field.bond` for `none`, `evolve` or `shroud`. The role-specific names are in `capabilities.recipes`. A failed payment leaves inventory unchanged. Rematches clear the bond and exchange player seats.
- `map.rain_hall.approach` lists the bridge waypoints from east to west in metres. The shared pool accepts either bond in the hunt. `map.rain_hall.cache` indexes the only deposit inside. Check `state.island.depleted` before committing to the crossing.
- Use `--at-ms` on a named `gallery` or `capture` view to compare the same instant in the rain, surf and falls. `pace --view waterfall --island --at-ms 7860` begins its motion sample there. The range is 0 to 3,600,000 milliseconds. Replay views take their time from the recorded tick.
- `listen --view` writes six seconds of stereo ambience per camera in order, with the same mixer as live play. Use `listen --replay` for footsteps and match events. Both paths keep existing output files intact.
- The four drops share [one profile](include/undertow/cascade.hpp) with the terrain and [stream mesh](src/client/runoff.hpp). The [spray shader](shaders/falls.hlsl) follows each stream from its lip to impact. Inspect `lip` for shelf contact, `plunge` for spray and `ford` for a crossing.
- The UTW3 world file includes foliage density and solid overhead surfaces. Rebuild the cooker, server and clients together when updating an older checkout. After a change to island ground, cover or supplies, regenerate frozen island recordings from their input scenarios. Replaying a recording against a different map ID fails by design.
- `map.creek` samples the western stream from the falls to the river. `players[i].water_depth_m` uses the local stream or tide. Use `gallery --island creek causeway aisle pool overlook --output out/crossing` for the ground-level route.
- `map.caches` contains 112 sites. The five station cases start at 112. A downed predator yields fibre at ID 117 plus its patrol index. The existing `state.island.shorebears` array now identifies each animal by `species`. IDs 0–5 are Ratchets in the outer woods and 6–9 are Gloams in the central reserve. The old shorebear remains available through the `shorebear` gallery view. Set `--at-ms` between 5600 and 8600 to inspect a full patrol stride. The warning peaks at 7125 ms. Shared changes appear in `state.island`. The omniscient debugging state includes both hunters, so use `field.sees_rival` and sound cues when implementing a fair observer.
- Game code for this area lives in [terrain](src/sim/island.cpp), [supplies and recipes](src/sim/field.cpp), [wildlife and combat](src/sim/wildlife.cpp) and [practice navigation](src/sim/ranger.cpp). Island geometry is generated once from the same survey in simulation and rendering. Edit [the Blender scene](content/blender/wilds.py) and its modules to change the wild assets.

### Navigate the woods

Use `survey` in an island session through JSON Lines, Python or MCP. It reads the current tick without moving a hunter or changing the recording. This example walks to the first wood cache without the practice bot.

```python
from tools.undertow import Session

with Session(island=True) as game:
    game.reset()
    goal = game.request("map")["map"]["caches"][0]["feet"][::2]
    patch = game.survey(0, goal_xz=goal)
    print("\n".join(patch["rows"]))
    game.step(19, p0={"yaw": patch["route"]["yaw_deg"], "forward": 1})
    player = game.step(1, p0={"buttons": ["interact"]})["players"][0]
    print(player["satchel"])
```

- The default 13×13 patch is centred on the chosen seat. Set `center_xz=[x,z]` to sample another location. `radius` accepts 1–16 cells and `step_m` accepts 0.25–3 metres.
- Start at `origin_xz`. Columns go east (+X) and rows south (+Z). At each sample, `.` is open, `~` is wading and `#` is blocked or restricted by preparation. `height_cm` and `cover_pct` use the same indices. `obstacles` gives static island bounds in metres for trees, rock, camp structures and Rain Hall. The map holds station solids and ramps.
- A route starts at the hunter even when the patch is elsewhere. `yaw_deg` points toward its first waypoint. Requery as you move. A `partial` segment reaches the local search limit or an approach to a distant goal. `blocked` means no clear segment was found. `restricted` means the preparation boundary intervenes. `complete` means the returned route reaches the destination. Use the station's collider data to distinguish its two floors. The outdoor planner samples a single elevation.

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

To run a practice matchup, swap the starting roles and stop at the first result, use the following example. The seed controls navigation, reaction and starting tactics. It does not randomize human input.

```python
from tools.undertow import Session

with Session() as match:
    match.reset(seed=28, swapped=True, tactics=["ambush", "stalk"],
                levels=["standard", "veteran"], spares=["lure", "seals"])
    both = {"p0": {"bot": True}, "p1": {"bot": True}}
    end = match.step(8640, until="result", **both)
    print(end["winner"], end["tick"], end["digest"])
```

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
- Pass `roster=["rook", "sail"]` to `reset` to select a pair. The first name is `kestrel` or `rook`, the second is `mantle` or `sail`, even when `swapped=True`. Read `players[i].hunter` for the current occupant. Replays retain the pairing. The server and practice client accept `--role sail --opponent rook` in either starting order.
- `reset` accepts an unsigned 32-bit seed, a boolean `swapped`, and three optional arrays in seat order. Choose tactics from `auto`, `stalk`, `rush`, `flank`, `ambush` and levels from `relaxed`, `standard`, `veteran`. The `spares` choices are `auto`, `none`, `lure` and `seals`. The pilot still needs to collect the second cell and return to its shelter to fit seals. Check `lure_ready` and `seals_fitted` at release to see what it actually managed. Use a full step reply to see each pilot’s policy and intent.
- Forward and strafe range from −1 to 1. Omitted movement axes stop input. Omitted angles preserve view. Sprint, crouch, focus and strike are held. For Mantle, `focus` activates pulse and `strike` starts a reach. A single tick commits the reach through its first extension. Hold to follow through or start on entering range. A press outside reach plays a single `swipe` with no target or score. See [swipe](scenarios/swipe.jsonl) for the 21-tick motion, held input and release. Interact, shelter, jump and ready pulse on the first tick.
- Read `state.players[i].nearby`, `can_place`, `placement` and `sees_other_eye` before deciding what to do. The latter tests one sightline. A tag can also succeed on visible body regions.
- To vault, approach low cargo, verify `can_vault`, then jump with forward input. Look for `vault_ticks`, `landing` and the `vault` event. Kestrel's lateral sprint fires `sidestep`. Check `sidestep_cooldown` before trying it again.
- `expect` takes a JSON pointer relative to `state`. Give numeric comparisons an absolute `tolerance` when appropriate. The [stairs fixture](scenarios/stairs.jsonl) covers a crouched reversal, crossing the upper deck and splashing on descent.
- After building, use `interact` at a fresh supply to take one spare cell. Use `shelter` during the hunt to leave a [footstep lure](scenarios/lure.jsonl). Alternatively face your standing shelter, check `can_fit_seals` and use `interact` again to [fit tide seals](scenarios/tide-seals.jsonl). The `fit_seals` event spends the cell. Read `quiet_wading`, `seals_fitted` and `seal_ticks` for the effect. Noisy wading consumes up to 480 ticks. The last charge triggers `seals_empty`. A spent cell cannot be replaced.
- Use `sweep --details` to compare opening choices in `by_spare`. Each round records `spare` at release and seconds consumed as `seal_s`, both in cyborg then alien order. The comparison describes pilot preferences. These groups do not isolate the advantage of one item.
- [The beacon fixture](scenarios/beacon.jsonl) checks the upper bell at tick 4140 on a full preparation, the last contested opportunity at 419 ticks of control and a win at 420. The bell follows hunt time on an early release. In [contest](scenarios/contest.jsonl), both hunters enter, Mantle leaves and returns, and Kestrel keeps 131 ticks throughout that contest. `describe` reports `beacon_open_tick` relative to release and `beacon_goal_ticks`. Read `outcome` for the reason and `control_ticks` in seat order. A beacon win, tag lead at timeout or draw emits no extra tag.
- `events` reports interactions and phase transitions. A `tag` names its attacker, `target`, `reason` (`focus` or `contact`) and `outcome` (`recall` or `win`). Mantle emits `reach` on the first tick of the gesture. Turning away or falling out of range emits `miss` with `held_ticks`. Inspect `/players/1/reach_ticks` for the active count when Mantle is in seat 1. An `escaped` event explains an interrupted track. A recall and a tracking escape never describe the same tag. `"until":"result"` stops a step on the first result even if the bots would immediately start another round.
- For Mantle, `tag_available` checks the hunt phase, recovery, vault and escape restrictions. `can_reach` checks whether a strike could start or continue. `can_tag` tests a strike on the next tick against the current poses and cooldowns, including cover, distance and wind-up. Movement or a pulse can still change that result. See `scenarios/reach.jsonl` for a miss, a turn and a successful tag.
- A digest identifies the observable state and map for regression checks on the same build. Floats may vary across compilers. For long-lived scenarios, assert the mechanics that matter.

**MCP** is optional. Install `mcp==1.30.0` in your Python environment. Run `python tools/uw.py mcp --config` to print a configuration for this checkout. It does not edit client settings. The stdio server owns one private match, with `describe`, `level`, `observe`, `step`, `expect` and `reset`. An island session also exposes `survey`. After `build --inspect`, add `--render` to the configuration command to enable `screenshot`. The server exposes no shell, path input or live player controls.

## Reproduce and inspect a failure

```powershell
.\uw.cmd sim --file scenarios/first-cell.jsonl --record out/take.jsonl
.\uw.cmd check --file out/take.jsonl
.\uw.cmd capture --replay out/take.jsonl --seat 0 --output out/south.png
.\uw.cmd capture --replay out/take.jsonl --seat 1 --hud --output out/north.png
```

To keep a specific hunt stable when changing practice AI, freeze it **before** editing the pilot. This saves the exact inputs from both seats, including delayed view ticks. It checks the result in a fresh session and requires a new output path. A different map or changed movement rules can still invalidate the take.

```sh
python tools/uw.py freeze --file scenarios/first-hunt.jsonl --output out/first-take.jsonl
python tools/uw.py check --file out/first-take.jsonl
```

For a bad transition, shorten a replay to the last good command, reduce the next step's tick count and discard expectations that refer to later ticks. Capture both seats at the same tick. Capture runs the real Vulkan renderer without a window. The camera uses the simulated pose without network smoothing. The deterministic state is the regression signal. Pixels can vary with the driver.

## Inspect without a desktop

A Windows game build includes the inspector. On x86-64 Linux, use a C++20 compiler and a Vulkan 1.3 driver. A CPU driver works on machines without a GPU. For example, Ubuntu provides `libvulkan1`, `mesa-vulkan-drivers` and `fonts-dejavu-core`. The font is needed for text overlays. There is no X server, audio device or SDL dependency.

```sh
python3 tools/uw.py build --inspect
python3 tools/uw.py doctor --inspect
python3 tools/uw.py capture --view temple --width 960 --height 540 --output out/face.png
python3 tools/uw.py gallery --replay scenarios/reach.jsonl --seat 1 --ticks 1451 1460 1463 --output out/contact
python3 tools/uw.py listen --replay scenarios/reach.jsonl --seat 1 --from-tick 1420 --output out/reach.wav
```

The first Linux build downloads hash-checked graphics headers, the Vulkan loader source and the Linux shader compiler. Subsequent builds accept `--offline`. Rebuild with `--inspect` after changes to the renderer, materials or scene. `doctor --inspect` checks files and compares content IDs. A successful capture also checks that a driver can draw the scene.

Screenshots use four frames per view to settle temporal history. The JSON includes the device and render path. On Windows, add `--desktop` to `capture`, `gallery`, `pace` or `check --render` to compare the hidden desktop client. Image hashes can differ across drivers, and the Linux text atlas uses a local system font. Treat CPU-rendered frames as visual evidence only. Use the desktop client for gameplay performance checks.

## Gather evidence

```powershell
.\uw.cmd doctor --desktop
.\uw.cmd sweep --pairs 4 --matrix --seed 251 --jsonl
.\uw.cmd sweep --pairs 4 --matrix --seed 251 --delay-ticks 7 --jsonl
.\uw.cmd sweep --pairs 4 --matrix --seed 251 --cyborg-spare seals --alien-spare lure --jsonl
.\uw.cmd gallery --replay scenarios/reach.jsonl --camera left --seat 1 --ticks 1449 1450 1462 1463 --output out/reach
.\uw.cmd gallery sensor sensor-front sensor-left --output out/gloves
.\uw.cmd gallery --replay scenarios/climb.jsonl --camera right --ticks 99 109 121 133 --output out/climb
.\uw.cmd bench --duel --impaired --seconds 6 --record out/network.jsonl
.\uw.cmd check --file out/network.jsonl
.\uw.cmd gallery --replay scenarios/first-hunt.jsonl --ticks 35 80 1440 --seat 1 --output out/views
.\uw.cmd pace --replay scenarios/first-hunt.jsonl --from-tick 1440 --seat 0 --frames 121 --fps 120 --output out/end.png
.\uw.cmd listen --replay scenarios/first-hunt.jsonl --from-tick 1230 --seat 0 --output out/hunt.wav
```

- `sweep` is portable. Each seed runs once per starting seat for Kestrel. The matrix repeats the pair for all 16 tactic matchups. Read the per-role, per-seat and per-tactic results together. This measures automated opponents only. Use `--details` for one JSON object or `--jsonl` to consume a header, one row per round, group rows and a final summary. Positions, lure states and tactics list cyborg then alien. Compare first contact, time between tags, setup and control with each tactic. To measure the cost of a spare, keep the same seeds and tactics and change just one of `--cyborg-spare` or `--alien-spare`. The requested `spare_plans` stay with the roles across a swap. Compare them with the actual `spare` in each round. A correlation between loadout and win rate can also reflect the pilot’s chosen route. Check `seed_count` in each group. The approximate interval for the win rate treats rounds that share a seed as related. It is absent with fewer than 20 distinct seeds or no variation between seeds. A lane group describes the pilots who chose it. To isolate the lane effect, run the same pilots from both starts.
- `bench` uses a dedicated server and actual Windows client processes. It runs without graphics by default. `--impaired` adds 32–48 ms each way and simulates 1% packet loss. `--render` enables Vulkan. Frame intervals in a capped run describe pacing at that cap. They do not measure uncapped throughput. Inspect `playing_correction_m`, `rival_recall_correction_m`, `final_freeze_m` and `worst_playing` separately. The freeze distance compares predicted feet with server truth. `result_first_eye_step_m` measures how far the camera actually moved on arrival. `result_eye_step_m` covers each frame as it settles. Local recalls are intentional and excluded from these corrections. `input_queue` measures outstanding commands and pauses before acknowledgement.
- For a network-only island check, run `.\uw.cmd bench --island --duel --impaired`. The runtime needs just `HuntersWake.exe`, `undertow_server.exe` and `data/station.utw` in `out/bin`. Add `undertow_agent.exe` for `--record`. Only `--render` needs the full graphics data.
- In solo practice, F1 or Start pauses the server clock while the guide or options are open. The client still checks the connection. A two-player host ignores requests to pause. The local pair check with `--practice --impaired` opens the guide longer than the connection timeout and checks the first tick on resume. There are no idle ticks for the pause in the recording.
- `--record` on the bench writes the commands the server accepted. Each `frames` block has a starting tick, map ID and `manual_strike: true`, followed by a digest checkpoint. Preserve that flag. Older recordings omit it and replay with automatic contact. The bench replays the recording before reporting success. Use a fresh path for each take.
- Recordings with the old shorebear labels or no species field can still verify `/digest` checkpoints. Only the names change for that comparison. A fresh observation reports the current labels and digest.
- Set `delay_ticks` on reset to 1–24 for delayed bot observations at 30 Hz with predicted local movement. Zero restores current information at 60 Hz. `focus_view_age` reports how many ticks the server looked back for the last focus check. Only a live `bench --duel --impaired` exercises packet loss, queues and transport.
- `capture`, `gallery`, `pace` and MCP `screenshot` support replay cameras `first`, `left`, `right`, `rear` and `front`. External views hide the HUD and are unavailable during a live game.
- Add `--captions` to `play`, first-person replay `capture`, `gallery` or `pace`. MCP `screenshot` accepts `captions=True`. This is separate from `--hud`. To check a sound without a device, use `gallery --replay scenarios/first-hunt.jsonl --seat 0 --ticks 3548 3670 --captions` for a pulse followed by splashing.
- Check rig changes from the front, side and back at the same resolution. Run `.\uw.cmd gallery front profile back face blink temple nape front-alien profile-alien back-alien crest blink-alien gills --width 960 --height 900 --output out/turnaround`. Compare `face` with `blink` for Kestrel's eyelids. Use `crest` and `blink-alien` for Mantle's inner membrane. Each pair shares a camera and samples different animation times. Use `jacket`, `boots`, `chest-alien` and `stride-alien` to inspect garment and limb seams.
- To inspect the passage at low and high water, run `.\uw.cmd gallery sluice tunnel passage --output out/water`. The first view faces the preparation barrier. The other two face the flooded route. `roost` looks across the inlet at the settlement and `oculus` looks into its rain hall. These last two views show scenery outside the match boundary.
- For the two posed close-ups run `.\uw.cmd gallery gate gate-sharp hall hall-sharp --width 1200 --height 800 --output out/portraits`. The unsuffixed pair uses a shallow focus lens. Compare the sharp pair at the same framing. Use a replay from both seats for gameplay evidence.
- Check the upper deck with `.\uw.cmd gallery pumps operations receiver beacon bridge quayside --output out/deck`. `receiver` looks down at the inactive fitting. `beacon` shows the live contest area. `pumps` and `operations` face the two doors from the playable floor after the divider opens.
- Check both service yards with `.\uw.cmd gallery switchgear salvage weather inlet roofline grove apron --output out/station`. Compare the tide gauge at three water levels and from the opposite cabinet with `.\uw.cmd gallery meters meters-mid meters-high meters-east --output out/gauges`. Inspect the hardware with `.\uw.cmd gallery cell spent shelter shelter-top shelter-alien shelter-top-alien latch latch-alien decoy decoy-alien --output out/equipment`.
- Replay a pickup at full tide with `.\uw.cmd gallery --replay scenarios/flooded-cell.jsonl --seat 0 --ticks 2840 2856 2863 2877 2886 2893 --output out/lift`. The case loses power at 2841. The wrist lights, the case drops through the water and two shutters close. Use `.\uw.cmd listen --replay scenarios/flooded-cell.jsonl --from-tick 2810 --output out/lift.wav` to check the same action by ear.
- For a moving contact check use `.\uw.cmd gallery --camera left --replay scenarios/reach.jsonl --seat 1 --ticks 1451 1461 1463 1464 --output out/reach`. Inspect the hand, guard and shoulders together in the final two frames.
- `gallery` accepts up to 24 increasing replay ticks or a list of named views, such as `low high tunnel bridge roost portrait mantle`. Use `prism spur` for wrist details or `prism-first spur-first` for both unobstructed first-person views from the same point on the flooded floor. Use the same ticks from the opposite seat to inspect a sightline. `listen` uses the client mixer to save stereo audio at 48 kHz. It runs the full mix from tick zero, then writes the samples after `--from-tick`. A cut should match the corresponding bytes of a full export, with 800 stereo frames per tick.
- `play` and `listen` default to the same measured headphone filters. Use `--speakers` for the conventional stereo mix. `python tests/audio_replay.py` checks both, including ear order and the delay of lateral footsteps. The game reads `content/audio/ears.bin` directly. Only `tools/bake_ears.py` needs NumPy, h5py and the source SOFA file listed in `content/audio/CREDITS.txt`.
- `audio-devices` enumerates local playback outputs. Keep names local and query fresh indices after changing devices. For a silent connection check, use `play --duel --hidden --frames 12`. The frame count starts when both seats have joined.
- `pace` samples the same segment by frame number. The default offscreen path skips presentation and display synchronization. The last frame is at `from_tick + floor((frames - 1) * 60 / fps)`. Supply one extra simulation tick for interpolation if the last frame falls between ticks. The timing report omits six startup frames. GPU durations use Vulkan timestamps where supported. The `opaque_ms` breakdown covers `hunters`, `station_props` and `foliage_sky`. These three intervals partition `gpu_ms.opaque`. Read the medians independently because the slowest frames for each part may differ. The frame interval includes the requested cap. Both measurements stop short of physical display latency.
- On Windows, use `pace --desktop` or `bench --render` to measure the game's normal presentation path. Check `present_mode` in the timing report. The client prefers mailbox mode and falls back to FIFO. `offscreen` skips the display queue. Compare the same tick range, resolution, camera and frame cap. Look at the acquire and present times in `cpu_ms` before attributing a long frame to a shader.
- In `timing.cpu_ms`, `acquire` includes the frame fence and swapchain, `record` covers building the commands, and `present` measures the CPU time inside presentation. `work` includes those steps. It runs alongside the GPU, so adding `work` to GPU time double counts overlapping work. `wake_late` measures timer overshoot. `over_budget_one_ms` counts intervals more than 1 ms above the requested cap’s frame budget. Open `longest_interval_ms` to see the tick and the components of that particular interval.
- Compare the image's 8 × 5 luminance grid, percentiles and mean neighbor contrast to a known good view before inspecting the PNG. In audio, inspect the RMS, peak, clipping count and stereo correlation before listening. A metric can flag a change without judging how it looks or sounds.
- `doctor` reports the checkout revision, local modifications and the selected agent's SHA-256. Use `doctor --desktop` to compare content across builds. A checkout revision alone cannot identify stale binaries.
- The top-level `map_id` identifies the playable layout. `content_id` additionally covers the exported model data. The desktop client and server verify the complete world fingerprint at connection. A recording can survive an art-only change if the playable map and simulated outcomes still match.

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

For art changes, edit the Blender sources and run `./uw.cmd build --offline --reexport`. Use `./uw.cmd build --offline --hunters` for character-only Blender work. Use `./uw.cmd build --offline --station` for the island, station and equipment. This also bakes contact shadows and the station’s directional skylight. The material cooker samples the static meshes at one-third-metre intervals, leaving movable props and hunters out of the light field. The client uses it for both scenery and moving actors, with a diffuse return from the ground or rising water. The visibility check compares a roof’s sky exposure with its known solid angle. Keep the resulting `station.usf` with its matching map. Inspect the wet surfaces with `./uw.cmd gallery pier strand stairs bay low quay tunnel --output out/shore`. Commit the relevant GLB with its source changes. For Kestrel's hair, commit the generated `content/scans/kestrel.groom` with `content/blender/roots.py`. The surface cooker packs the left and right sides into the unused channels of the face relief map. Use the generated Blender scene under `out/art` for inspection. Rebuild other active agent targets after a gameplay change. When both portable and desktop agents exist, the Python wrapper selects the most recently built executable for the current OS. Keep generated binaries, caches, captures and private references out of Git.
