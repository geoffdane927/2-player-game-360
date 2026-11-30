# SplitFire 360

A native Xbox 360 two-player split-screen arena shooter. It uses only XDK/Direct3D 9 primitives; there are no external art or audio assets.

## Menus and maps

The game now opens on a main menu. Player 1 navigates with D-pad Up/Down and confirms with A:

- **Play** — go to the two-player weapon/view selection screen.
- **Select Map** — choose Arena One, Crossroads, Pillars, or the saved Custom Map.
- **Map Editor** — open the custom map editor.

The map editor is controlled by Player 1:

- D-pad — move the cursor around the 16×16 grid.
- A — paint a wall.
- X — erase a wall.
- B — save the custom map and return to map selection.

The outer border and the two player spawn tiles are protected. The custom map is kept separately from the three premade maps while the game is running, so selecting a premade map does not overwrite your edit. Custom maps are not yet written to persistent storage after the title exits.

## Game

Each player has an independent view mode:

- **Raycast** — first-person pseudo-3D walls and opponent rendering.
- **2D** — top-down arena view. Walls are opaque: opponents behind walls are hidden, and shots are stopped by the wall between the players.

Both players start each match with a pistol. The pistol has **5 shots per magazine**, and each normal hit deals **20 damage**, so five clean hits defeat a player with 100 health. Reload with B.

### Death upgrades

When a player is eliminated, their game pauses on a three-card upgrade draft while the other player can keep fighting. Use D-pad left/right to choose a card and A to take it; the player then respawns at their starting position with their upgraded build. Each draft offers three different cards, randomly selected from a pool of 24. Upgrades accumulate for the rest of that match and reset when a new match begins.

The card pool includes:

- **Mine Layer** — pistol hits deal half damage and plant a visible mine; the mine deals the other half when an opponent gets close.
- **Wobbly Sights** — the aim line/crosshair oscillates within 30 degrees of the intended aim, while shots deal double damage.
- Glass Cannon, Speed Demon, Heavy Caliber, Quickdraw, Extended Mag, Vitality, Kevlar, Vampire, Wall Piercer, Frost Shot, Knockback, Regenerator, Burst Fire, Blast Mine, Energy Shield, Last Stand, Homing Round, Death Bomb, Rapid Reload, Scavenger, Double Trouble, and Adrenaline.

Cards are distinct upgrades, not just simple damage/health choices: several add mines, shields, wall-piercing, freezing, knockback, extra follow-up shots, lethal-hit protection, or death-triggered explosives.

### Weapons

| Weapon | Magazine | Reserve | Behavior |
|---|---:|---:|---|
| Shotgun | 8 | 32 | Slow, close-range, high-damage shot |
| Assault rifle | 30 | 120 | Fast automatic fire |
| Sniper | 5 | 20 | Slow, precise, 100-damage hit |

Players have 100 health and respawn after 2.3 seconds.

## Controls

Use two Xbox 360 controllers.

| Action | Player 1 / Player 2 |
|---|---|
| Move forward/back | Left stick up/down |
| Strafe | Left stick left/right |
| Raycast: turn left/right | Right stick left/right |
| 2D: aim in any direction | Right stick |
| Fire | Right trigger |
| Reload | B (during a match) |
| Choose an upgrade after dying | D-pad left/right, then A |
| Switch Raycast / 2D view | Y |
| Ready at pre-match view select | A |

The pre-match screen lets each player choose their view independently; both players start with the pistol and must press A to begin. During a match, Player 1 can press Back to return to the main menu.

## Build and deploy

Requirements:

1. A **full Xbox 360 XDK** installation, including its Visual C++ Xbox 360 platform integration.
2. Visual Studio 2010 (the stock XDK project format is VS2010 / MSBuild ToolsVersion 4.0).
3. Xbox 360 Neighborhood configured with the console registered as the **Default Console**.
4. The console must be reachable over the network and have the XBDM debugging service/plugin running.

Open **SplitFire360.sln** in Visual Studio 2010 and choose **Release | Xbox 360**. The project is configured for XDK deployment, and its Release post-build step runs `xbreboot.exe` against the deployed remote path to launch the title on the Neighborhood default console.

You can also run `build_and_deploy.cmd`. It invokes the 32-bit .NET Framework 4 MSBuild used by the legacy Xbox 360 XDK.

### Important XDK installation note

The project adds both `$(XEDK)\\include\\xbox` and `$(XEDK)\\include` to the header search path. The game includes `xtl.h` for Xbox 360 XDK declarations rather than desktop Windows `xinput.h`; it polls the two controller user indices with `XInputGetState`. The renderer compiles a tiny vertex and pixel shader with the XDK's `D3DXCompileShader`, creates an explicit vertex declaration, and uses pre-transformed screen-space vertices. This is necessary because the Xbox 360 renderer cannot rely on the desktop fixed-function FVF path. The project links `d3dx9.lib` and `xgraphics.lib` for that shader setup. The solution cannot supply Microsoft's compiler, libraries, or Visual Studio platform targets. If Visual Studio's platform dropdown does not contain **Xbox 360**, or `$(VCTargetsPath)\Platforms\Xbox 360` is missing, repair/reinstall the **FULL** XDK integration first. A VS2010 installation by itself is not enough. This is especially relevant to XDK installs where the Xbox 360 platform files did not get registered.

## Project layout

- `SplitFire360.sln` — Visual Studio 2010 solution.
- `SplitFire360.vcxproj` — Xbox 360 XDK application project, with deploy configuration.
- `src/main.cpp` — game, native XDK controller input, menus, map editor, raycaster, top-down renderer, collision and combat.
- `build_and_deploy.cmd` — 32-bit legacy MSBuild launcher.

## Current prototype scope

This is a self-contained prototype: two local human players, three premade maps plus one editable custom map, three weapons, health/ammo/reload, respawn, split-screen, two camera modes, main menu, map selection and a tile-based map editor. It does not include bots, online multiplayer, sound, or persistent map-file export outside the running title.
