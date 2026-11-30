# SplitFire 360

A native Xbox 360 two-player split-screen arena shooter. It uses only XDK/Direct3D 9 primitives; there are no external art or audio assets.

## Game

Each player has an independent view mode:

- **Raycast** — first-person pseudo-3D walls and opponent rendering.
- **2D** — top-down arena view. Walls are opaque: opponents behind walls are hidden, and shots are stopped by the wall between the players.

Both players fight in the same arena. Each chooses a weapon and view before the match starts.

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
| Turn / aim | Right stick left/right |
| Fire | Right trigger |
| Reload | B |
| Previous / next weapon | D-pad left/right |
| Switch Raycast / 2D view | Y |
| Ready at weapon select | A |

The menu lets each player select their weapon and view independently. Both players must press A to begin.

## Build and deploy

Requirements:

1. A **full Xbox 360 XDK** installation, including its Visual C++ Xbox 360 platform integration.
2. Visual Studio 2010 (the stock XDK project format is VS2010 / MSBuild ToolsVersion 4.0).
3. Xbox 360 Neighborhood configured with the console registered as the **Default Console**.
4. The console must be reachable over the network and have the XBDM debugging service/plugin running.

Open **SplitFire360.sln** in Visual Studio 2010 and choose **Release | Xbox 360**. The project is configured for XDK deployment, and its Release post-build step runs `xbreboot.exe` against the deployed remote path to launch the title on the Neighborhood default console.

You can also run `build_and_deploy.cmd`. It invokes the 32-bit .NET Framework 4 MSBuild used by the legacy Xbox 360 XDK.

### Important XDK installation note

The solution cannot supply Microsoft's compiler, libraries, or Visual Studio platform targets. If Visual Studio's platform dropdown does not contain **Xbox 360**, or `$(VCTargetsPath)\Platforms\Xbox 360` is missing, repair/reinstall the **FULL** XDK integration first. A VS2010 installation by itself is not enough. This is especially relevant to XDK installs where the Xbox 360 platform files did not get registered.

## Project layout

- `SplitFire360.sln` — Visual Studio 2010 solution.
- `SplitFire360.vcxproj` — Xbox 360 XDK application project, with deploy configuration.
- `src/main.cpp` — game, raycaster, top-down renderer, collision, combat and XInput.
- `build_and_deploy.cmd` — 32-bit legacy MSBuild launcher.

## Current prototype scope

This is a self-contained first playable build: two local human players, one arena, three weapons, health/ammo/reload, respawn, split-screen and two camera modes. It does not include bots, online multiplayer, sound, or a map editor.
