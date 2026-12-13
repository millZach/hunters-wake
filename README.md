# Hunters Wake

An asymmetric, first-person survival duel on a stormbound island. Two hunters start on opposite shores of Tide Station. They have 45 seconds to salvage supplies and put up cover before the hunt begins. A rising tide changes the balance between the service tunnel and the exposed upper walkway.

**Undertow** is the custom C++20 engine built for this game. Windows is the first target. The initial milestone is a dedicated local server, two clients and solo practice, with the same fixed-step simulation for each.

## First milestone

- Run the match at 60 Hz, send snapshots at 30 Hz and update the camera every rendered frame.
- Keep collision and round rules independent of the renderer. Validate the map before a player connects.
- Compare the cyborg’s sustained visual tag with the alien’s contact tag. Let both players swap roles after the round.
- Author Tide Station in Blender and cook the exported scene into data for the server and the Vulkan client.

This is the initial source checkpoint. The executable and build guide are in development.
