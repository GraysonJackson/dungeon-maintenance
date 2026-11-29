# Dungeon Maintenance

Dungeon Maintenance is a top-down puzzle demo built with C++17, SDL2, and Box2D. Carry parts, push crates, and redirect creatures to repair the dungeon's pump and forge. Both repairs are needed to pass inspection.

![The repaired pump at the right edge of the room](docs/images/pump_room.png)

## Build and run

On Windows, install the build dependencies in the same MSYS2 environment. For MINGW64, run this in its MSYS2 terminal:

```bash
pacman -S --needed mingw-w64-x86_64-gcc mingw-w64-x86_64-cmake mingw-w64-x86_64-make mingw-w64-x86_64-SDL2 mingw-w64-x86_64-tinyxml2 mingw-w64-x86_64-pkgconf
```

Open this folder in VS Code or PowerShell, then run:

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\build.ps1
.\build\dungeon-maintenance.exe
```

The script uses `g++.exe` from PATH or `C:\msys64\mingw64\bin`. CMake downloads Box2D 2.4.1 on the first build. The build puts the DLLs, room data, and sprite assets in `build`, so the executable also runs from File Explorer. Keep those files together, and close the game before rebuilding.

In VS Code, Ctrl+Shift+B builds. The Run Dungeon Maintenance and Test Dungeon Maintenance tasks launch the game and automated checks.

On Linux, install CMake, GCC, pkg-config, and the SDL2 and TinyXML2 development packages. On Linux or in the MSYS2 terminal, run:

```bash
bash build.sh
./build/dungeon-maintenance
```

The game targets 60 FPS by default. To try 30 FPS on Windows, run `.\build\dungeon-maintenance.exe --fps 30`. In Bash, run `./build/dungeon-maintenance --fps 30`.

## Controls

| Input | Action |
| --- | --- |
| WASD / arrows | Move |
| E | Use a valve, heater, or repair station |
| Space | Pick up or drop an item |
| Walk into a crate | Push it |
| Mouse | Aim the ray from the player and see the first object it hits |
| F | Push the crate under the ray |
| N | Place a crate at the cursor on open floor |
| Backspace | Remove the most recently placed crate |
| M | Toggle the minimap |
| R | Restart the room, or the game after winning |
| Escape | Quit |

## Try the physics demo

1. In the pump room, aim at open floor to the right of the player and press **N**. The ray stops at the new crate, and the HUD shows its object ID.
2. Press **F** to push the crate. You can also walk into it to push it by contact. Aim at an unobstructed wall to see the ray stop there, then try **N** to see placement rejected.
3. Place another crate and press **Backspace** to remove it. The previous crate stays in the room. Press **R** to reload the room with its original layout.

## Components

Each `GameObject` stores a `vector<unique_ptr<Component>>` and provides `add<T>()`, `get<T>()`, `update()`, and `draw()`. Objects share this class without subclasses. The abstract `Component` class defines `update()`, `draw()`, and a `parent()` reference.

| Component | Purpose |
| --- | --- |
| `SpriteComponent` | Draws the object's texture at its position and angle |
| `BodyComponent` | Stores position, velocity, and angle and syncs solid objects with their Box2D bodies |
| `ControllerComponent` | Reads movement input and sets the player's velocity |
| `SlimeBehaviorComponent` | Finds a route to the nearest reachable active puddle |
| `HeatSeekingComponent` | Follows carried coal and settles at a lit heater |
| `ValveComponent` / `PuddleComponent` | Create, remove, and identify water sources |
| `CarryableComponent` / `PushableComponent` | Mark items the player can carry or push |
| `RepairComponent` / `HeatSourceComponent` | Track repairs and active heaters |

TinyXML2 reads the rooms in `data`. `ComponentFactory` uses a map of constructor functions to build their objects and components. Valves create and delete puddle objects during play, and the minimap tracks current object positions.

`Graphics` handles the SDL window and drawing. `Textures` loads `.bmp` files from `data/textures` into the existing map by filename: `player.bmp` becomes `player`. Magenta pixels are transparent. This uses SDL2 without another image library.

The player, creatures, walls, and pushable chest use [Kenney's Tiny Dungeon](https://kenney.nl/assets/tiny-dungeon) assets under CC0. Machinery, items, and water retain the original artwork, saved as BMPs. Source filenames and the included license are in `data/textures`.

The engine's `View` follows the player and stops at room edges. Sprites, floor tiles, and labels draw relative to the view. The interface and minimap stay in place as the room scrolls.

The engine steps Box2D 60 times per second, independent of the render frame rate. Walls are static bodies. Box2D handles wall collisions and crate pushing, and the player and creatures set their movement velocity each step. Idle creatures stay in place when bumped, so the player still has to lure them away from repair stations.

Each Box2D body's `userData` points to its `GameObject`, which lets the raycast identify what it hits. Crates placed during play use the same components as room crates. Removing a crate also destroys its Box2D body.

![Forge room with the minimap enabled](docs/images/forge_room.png)

## Tests

```powershell
.\build\dungeon-maintenance.exe --self-test
```

The automated checks cover asset loading, input, collisions, camera following, raycasts, crate placement and removal, and a full playthrough of both rooms. A timing check verifies that the player moves 180 pixels in one second at render rates from 1 to 144 FPS. Build output stays in the ignored `build` folder.
