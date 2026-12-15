# Hunters Wake

A first-person survival duel on a wooded tidal island, built on **Undertow**, a custom C++20 and Vulkan engine.

![The river running through Wild Island in the Vulkan client with senses hidden](docs/wild-river.png)

Double-click **Play Solo.cmd** for practice against a bot or **Play Duel.cmd** for a local match with a dedicated server and two clients. In the opening screen, pick a hunter, a rival and a map. Use the mouse or arrow keys and press Enter to start. The first build needs the Windows tools listed [below](#play-on-windows).

## Wild Island

You start about **608 metres apart**. The map spans 600 by 800 metres, including water, with roughly 32 hectares of traversable terrain and shallows. The river runs past the flooded station at the center. Look for the waterfall between two peaks to find the western woods. It drops about 51 metres over four ledges into the creek. The lower stream has shallow crossings. Sprinting through the high creek makes an audible splash. Rain changes visibility, how far wildlife notices movement and how clearly you hear the ground.

**Prepare for up to five minutes.** Look behind you at the start. A canvas lean-to marks the cyborg camp and a ribbed shell canopy marks the alien camp. Both have the same crafting range. Gather bound wood and tall fibre stalks near your camp with E. As you head inland, each trail has two more fibre pickups and a bundle of wood in the first 70 metres. The central reserve stays closed, but six Ratchets already roam the outer woods. Listen for four dry clicks, then a faster rattle as the jaws open. Build a one-use recall shelter with Q. Once both shelters are built, press Enter to signal that you’re ready. In a duel the hunt opens when both players agree. In solo practice your opponent keeps preparing until you signal and it has gathered its starting supplies. The hunt always opens when the five minutes expire.

**Hunt for up to fifteen minutes.** Four Gloams guard the reserve. In cover their coats pick up the colour of nearby bark and ferns. Look for lichen on a long tail and listen for a rasp beneath the rain. When a Gloam warns, the red eye brightens and its coat flashes back to black. Rare tideglass lies near the crossings and in the station. On the west side of the station, climb the curved bridge into **Rain Hall**. The pool holds one shared tideglass deposit. Bring two fibre and you can bind an upgrade there. The bridge is exposed on the way back. Snares work on the crossing, but a wall cannot close it. Recover fibre from a downed predator, lay a snare, or use an echo lure to draw a patrol away. A shelter will return you once when health runs out, including from wildlife. Without a shelter, losing your last health loses the round. In the final 75 seconds, seven uncontested seconds on the upper beacon also wins. A timeout compares control time, then recalls spent.

| Hunter | Island strengths |
| --- | --- |
| Rook | Farthest reach and highest magnification with the Prism. |
| Kestrel | Faster recovery between sideways dodges. |
| Sail | Faster camouflage in foliage, faster crouched travel and a shorter pulse cooldown. |
| Mantle | Longer contact reach and less damage taken per hit. |

Both cyborgs sustain focus at range. Cover and a pulse break the track, and the Prism charges more slowly up close. Both aliens fight at close range and can crouch under branches and in brush to blend into the environment. Attacking breaks camouflage. A pulse gives a stronger, short escape with a recovery period before the next strike. All four have 100 health.

### Field crafting

Press **Tab** or the right shoulder button to check supplies, see costs and choose a recipe. Use Up and Down, then Enter or A to craft. The kit keeps the match running. If there is too little space, the recipe stays unavailable and you keep the materials. The optional H overlay points toward the center and your camp.

| Recipe | Materials | Effect |
| --- | --- | --- |
| Recall shelter | 2 wood, 1 fibre | Return to this position once with full health. |
| Barricade | 2 wood | Block sight and movement. Two active per hunter. |
| Tide snare | 1 wood, 1 fibre | Briefly slow a rival or stop a predator. Two active per hunter, each spent on first contact. |
| Field dressing | 2 fibre | Restore up to 48 health after the wound settles. |
| Echo lure | 1 fibre | Leave eight seconds of false footsteps. |
| Orison prism or Undertide spurs | 2 fibre, 2 glass | Orison extends focus range and charges faster. Undertide gives the alien more reach and a stronger hit. |
| Stillwake or Brineveil | 2 fibre, 2 glass | Stillwake muffles steps and steadies crouched focus. Brineveil builds camouflage faster and carries it across gaps in cover. |

Choose **one tideglass bond per hunt** at your starting camp, your recall shelter or the Rain Hall pool. Returning after a defeat keeps the bond. Starting a new round clears it. Both stealth bonds shorten the wait between evasions. Stillwake also speeds up crouched travel, hides the first half of a crouched track and lets you correct a brief slip of aim. Solid cover and a pulse still break focus. Brineveil needs nearby foliage to build up colour. Stay crouched as you leave the brush. Attacking, jumping and taking a hit still break concealment.

## Tide Station practice

![Looking from the upper walk towards the shell settlement at high water, captured in the Vulkan client with the HUD off](docs/tide-station.png)

Two hunters start on opposite sides of the station. There are 24 seconds to salvage a yellow cell, choose a route and put up cover. Your shelter blocks sight and brings you back once. If you both build one, you can both ready up to start early.

Look for a yellow case with lit bars. Collecting its cell lights Kestrel’s cuff or Mantle’s forearm. The case drops below the deck and the shutters slide closed. A closed hatch means the supply is gone for this round.

After building, take up a position or go back for a **spare cell**. Look along the sides of the lower yard. A third supply opens under the bridge when the divider drops. Choose one use for your spare.

- **Footstep lure.** During the hunt, press Q or Y to set it on the ground. Move away and listen for the false steps.
- **Tide seals.** Face your shelter from close by and press E or X again. The seals quiet eight seconds of wading. Standing still, crouching and moving on dry ground preserve the charge. Landings and pulses are still audible, and your feet still disturb the water.

When the barriers drop, the hunt lasts up to two minutes. The lower yard floods over the first 23 seconds. Mantle moves through deep water more easily. Kestrel can stay dry and keep a long sightline on the exposed upper walk.

- **Kestrel**, the cyborg, carries the Prism. Hold focus within 25 metres for 1.15 seconds to tag. The amber shell brightens as the track builds. You can correct a brief slip in aim. Solid cover and Mantle’s pulse break the track immediately.
- **Mantle**, the alien, carries a pair of curved shell spurs. You can stay beside Kestrel without striking. Tap within 1.83 metres or hold as you approach. An early tap swipes through the air. Face her for the 0.22-second reach and close to 1.05 metres to tag. Turning away or losing sight behind cover cancels the reach. Pulse to break a track and sprint through open ground. You can’t tag during the 1.4-second pulse or the following third of a second. During a pulse, two violet bands travel across Mantle’s gills and hands. During recovery, the gill rays hold still and the fingertips glow amber. A single rising line marks Kestrel’s track. The pulse recharges after eight seconds.

A first tag consumes the victim’s shelter and gives both sides four seconds to separate. A tag without a shelter wins. At close range your view follows the other hunter as they drop to one knee. Move the camera to take control immediately. Ready up to trade roles and play another round.

The upper beacon opens 45 seconds into the hunt. Be the first to spend **seven seconds alone inside the lit ring** to win. You keep the time you earn when you step out. The deck lights record half-second steps, teal for Kestrel and amber for Mantle. Both sets face each stair. A hunter returning from a recall can earn time again when protection ends.

A tag can still win on the last tick. At the two-minute limit, the longer hold wins. Equal control goes to whoever forced a recall, with a draw if both records match.

The playable area includes the quay, the shell-lined passage beneath the station and the raised deck. You can explore the passage from either end once the divider opens. On this compact map the settlement and rain hall across the water are scenery.

## Play on Windows

Use x64 Windows with a Vulkan 1.3 driver, Python 3.10+ and Visual Studio 2022 with the C++ desktop workload, Windows SDK and CMake tools. Run these commands in the checkout. The first launch builds the game, installs pinned dependencies under `out` and cooks the included Blender export.

```powershell
.\uw.cmd play --setup
.\uw.cmd play --island --role rook --opponent sail
.\uw.cmd play --island --duel --role sail --opponent kestrel
.\uw.cmd play --role mantle --difficulty veteran --seed 27
.\uw.cmd play --role rook --opponent sail
.\uw.cmd play --duel --role sail --opponent kestrel
```

The CLI command `play` without options starts a quick station practice as Kestrel against Mantle. The interactive setup starts on Wild Island with Rook and Sail selected. Choose a cyborg (`kestrel` or `rook`) and an alien (`mantle` or `sail`). Either can start first. At Tide Station both cyborgs share one set of abilities, and both aliens share another. Each rematch swaps the players between the selected hunters. Change your role, choose `relaxed`, `standard` or `veteran` and use a seed to repeat the same opening.

`--duel` starts one dedicated server and two side-by-side clients on the same PC. Click the left window for keyboard and mouse. The right player uses the first connected controller, even while the left window has focus. Closing either window ends the session. Add `--bot` to watch both seats play.

The default headphone mix uses measured ear responses. Footsteps and equipment sounds stay at their source as you turn. For stereo speakers, use `.\uw.cmd play --speakers` or pass `--speakers` to the game executable.

With one sound output, you hear the focused player. For two pairs of headphones, run `.\uw.cmd audio-devices`. Use the current output numbers in left then right order, for example `.\uw.cmd play --duel --audio-device 0 1`. Each player then hears their own mix even when their window is in the background. Practice takes one output number. The game leaves system audio settings alone.

After a build, `out/bin/HuntersWake.exe` opens the same hunter and map selection screen. The loading screen shows the guide and senses shortcuts, including your saved senses key. Both disappear before play.

The server listens only on loopback. For separate processes, run each command in its own terminal. For Wild Island, append `--island` to all three commands.

```powershell
.\out\bin\undertow_server.exe --map out/bin/data/station.utw
.\out\bin\HuntersWake.exe --join --side left
.\out\bin\HuntersWake.exe --join --side right
```

### Controls

Gameplay starts with **no HUD**. Press **H** for the cyborg's cyan focus marker or the alien's amber arcs. Press it again to hide the overlay. The countdown chimes and moving barriers signal the hunt even when the overlay is off.

| Action | Keyboard and mouse | Controller |
| --- | --- | --- |
| Move and look | WASD and mouse | Left and right sticks |
| Sprint | Left Shift | Left shoulder or press left stick |
| Crouch, jump | Left Ctrl or C, Space | B, A |
| Gather supplies, or fit tide seals on Tide Station | E | X |
| Build shelter or set a station lure | Q | Y |
| Island field kit | Tab | Right shoulder |
| Cyborg · Zoom on the island | Right mouse | Left trigger |
| Cyborg · Hold focus | Left mouse | Right trigger |
| Alien · Strike | Left mouse | Right trigger |
| Alien · Pulse | Right mouse | Left trigger |
| Start early or swap roles at the result | Enter | D-pad up |
| Toggle senses | H | Back |
| Guide, then options | F1, then Tab | Start, then Y |

**Sound captions** start off. In Options, use the arrows or D-pad to turn them on. One line names a nearby sound and its general direction, even with senses hidden or sound muted. Decoys use the same captions as footsteps. Warnings and recalls take priority over footsteps.

Opening the guide pauses solo practice, including the tide and the opponent. F1 or Start resumes play. In a two-player match the clock keeps running while you read. The heading shows whether practice is paused or a duel is live.

Use the arrows or D-pad to adjust sensitivity, field of view, volume, display scale, contrast and vertical inversion. Keyboard bindings are editable in Options. Settings are saved locally. F3 shows diagnostics, F11 toggles fullscreen and F12 saves a PNG under `out/bin/captures`. Esc closes the guide, releases the mouse or exits when released.

Move forward and jump against low cargo to vault. Kestrel can sprint sideways to dodge. Release before trying again. On Tide Station, a sidestep takes five seconds to recharge.

The server checks Kestrel’s focus against the pose the client saw, up to nine simulation ticks ago on a normal local connection and fourteen with simulated network impairment. Current cover, distance, recall and veil still apply.

## Drive the match from code

The portable agent build needs Python 3.10+ and a C++20 compiler. It runs the same fixed-step match without a graphics device, display or server. Use `python3` on Linux.

```sh
python tools/uw.py build --agent
python tools/uw.py check
python tools/uw.py sim --describe
python tools/uw.py freeze --file scenarios/first-hunt.jsonl --output out/fixed-hunt.jsonl
```

The [agent guide](AGENTS.md) covers the Python API, the `undertow/1` JSON Lines protocol, optional MCP tools and exact-tick replays. A session can drive either seat, inspect the map, verify state, record a bug and render it from both perspectives. On Wild Island, [survey](AGENTS.md#navigate-the-woods) returns local terrain, cover, obstacles and walking directions to a goal. Use `freeze` to save the exact inputs before you change the practice AI.

```python
from tools.undertow import Session

with Session() as match:
    match.step(80, p0={"forward": 1, "yaw": 10})
    match.step(p0={"buttons": ["interact"]})
    match.expect("/players/0/carrying", True)
```

To see a match without opening a window, run `python tools/uw.py build --inspect` on x86-64 Linux or build the Windows game. Either build supports the same Vulkan cameras and offline stereo mix. A Linux machine with Mesa software Vulkan can render these views on the CPU.

```sh
python tools/uw.py doctor --inspect
python tools/uw.py capture --view temple --output out/portrait.png
python tools/uw.py gallery --replay scenarios/reach.jsonl --seat 1 --ticks 1451 1460 1463 --output out/contact
```

## Build and inspect

Double-click **Preview Waterfall.cmd** for a 30-second, five-camera tour of Wild Island. It runs the live renderer with the HUD off. The sound follows each camera. Add `--silent` to mute the preview. The cameras follow the drops from above and below, then look along the creek.

```powershell
.\uw.cmd build
.\uw.cmd build --offline
.\uw.cmd gallery --island waterfall gorge lip plunge spray riffle creek surf --at-ms 7860 --output out/river
.\uw.cmd gallery --island gloam gloam-side gloam-front gloam-top gloam-head gloam-stride gloam-hide gloam-warn --output out/predator
.\uw.cmd listen --island --view waterfall plunge riffle --output out/river.wav
.\uw.cmd pace --island --view waterfall --fps 60 --frames 91 --at-ms 7860 --output out/falls.png
.\uw.cmd gallery low bridge roost portrait mantle --output out/views
.\uw.cmd gallery sluice tunnel passage oculus --output out/water
.\uw.cmd gallery pumps operations receiver beacon bridge quayside --output out/deck
.\uw.cmd gallery cell spent shelter shelter-top shelter-alien shelter-top-alien latch latch-alien decoy decoy-alien --output out/equipment
.\uw.cmd gallery switchgear salvage weather inlet roofline grove apron --output out/station
.\uw.cmd gallery meters meters-mid meters-high meters-east --output out/gauges
.\uw.cmd gallery front face blink nape front-alien crest blink-alien gills --width 960 --height 900 --output out/hunters
.\uw.cmd gallery gate hall gate-sharp hall-sharp --width 1200 --height 800 --output out/portraits
.\uw.cmd gallery --replay scenarios/first-hunt.jsonl --ticks 35 80 1440 --seat 1 --output out/match
.\uw.cmd pace --replay scenarios/first-hunt.jsonl --from-tick 1440 --frames 121 --output out/release.png
.\uw.cmd listen --replay scenarios/first-hunt.jsonl --seat 0 --output out/round.wav
```

The first command builds the desktop targets. After dependencies have been installed, use the offline command for local iteration. Use `build --headless` for the Windows server and agent. Set `UNDERTOW_CACHE` to share the vcpkg binary cache between checkouts.

| Component | Responsibility |
| --- | --- |
| [Simulation](src/sim) | Fixed 60 Hz rules, movement, line of sight, tide and bot navigation |
| [Server](src/server) and [transport](src/network) | Authoritative results, 30 Hz snapshots, connection and map checks |
| [Client](src/client) | SDL3 input and audio, prediction, interpolation and Vulkan rendering |
| [Agent](src/agent) | Isolated sessions, state queries, assertions and replay |
| [Cooker](src/cook) | Validate Blender markers, collision and geometry, then produce matching server and client data |

The game uses GameNetworkingSockets for local transport and Jolt for ray queries. The client compiles HLSL to SPIR-V at build time. Its render passes cover two shadow cascades, planar reflections, rain, refractive water, contact shading, temporal antialiasing and the optional overlay. The `pace` command measures a repeatable camera sequence and reports frame intervals and available GPU pass times. Use `sweep --matrix --pairs 4 --jsonl` to compare practice tactics and starting routes without a GPU.

## In the engine

| Low tide | The shell settlement |
| --- | --- |
| ![Raised barriers and rain on the concrete apron](docs/low-tide.png) | ![The causeway and vaulted shell entrance across the inlet](docs/causeway.png) |

| Cyborgs · Kestrel and Rook | Aliens · Mantle and Sail |
| --- | --- |
| ![Kestrel at the causeway gate](docs/kestrel.png) | ![Mantle in the shell arcade](docs/mantle.png) |
| ![Rook in the olive rain cape](docs/rook.png) | ![Sail at the entrance to the arcade](docs/sail.png) |

All screenshots above come from the game. The upper portraits use the posed `gate` and `hall` cameras with shallow focus. Rook and Sail use `gate-sharp` and `hall-sharp` with the full scene in focus. Play and recorded matches keep the normal sharp view.

The [Blender sources](content/blender) generate [the station](content/tide-station.glb), [the island assets](content/wilds.glb), [Kestrel and Mantle](content/hunters.glb), [Rook and Sail](content/original-hunters.glb) and an editable scene. To rebuild them, install Blender 5.2 or set `BLENDER_EXE` to its executable, then run `./uw.cmd build --offline --reexport`. The local working scene is written to `out/art/Tide Station.blend`. For faster character iteration, `./uw.cmd build --offline --hunters` exports the hunters, bakes the fine hair coverage into `content/scans/kestrel.groom` and saves `out/art/Hunters.blend` and `out/art/Rook and Sail.blend`. Use `./uw.cmd build --offline --station` to rebuild the island, station, equipment and static contact shadows. That saves the scenery in `out/art/Station.blend` and `out/art/Wild Island.blend`. Inspect it at both tide levels with `./uw.cmd gallery low quay tunnel pier strand stairs bay --output out/shore`.


Source and license notes cover the [surface maps and sky](content/scans/SOURCES.txt), [character geometry, skin and coast meshes](content/blender/parts/SOURCES.txt) and [field recordings, footsteps and headphone measurements](content/audio/CREDITS.txt). Keep the credits and the [Apache 2.0 license](content/audio/APACHE-2.0.txt) with distributed builds.
