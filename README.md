# SplitFire 360

A native Xbox 360 two-player split-screen arena shooter. It uses XDK/Direct3D 9 primitives and has no external art or audio assets.

## Menus and maps

The main menu offers Play, Select Map, and Map Editor. Player 1 navigates with D-pad Up/Down and confirms with A.

- **Play** — opens the two-player view selection screen.
- **Select Map** — choose Arena One, Crossroads, Pillars, or the saved Custom Map.
- **Map Editor** — edit the 16×16 custom arena. D-pad moves the cursor, A paints a wall, X erases, and B saves and returns.

The outer border and both player spawn tiles are protected. The custom map is kept in memory while the title runs; it is not yet exported to persistent storage.

## Elemental crafting combat

Both players begin with a simple **Fireball** (Fire attack + Fire element, no wildcard). When a player is eliminated, that player enters the crafting bench while the opponent can keep fighting. Craft a new weapon from three independent slots, then press A to respawn with it. Your recipe stays equipped until your next death, when you can rebuild it.

### Slot 1 — Attack type

This determines the projectile's delivery style, speed, hitbox size, base damage, firing cadence, and lifetime.

| Attack element | Attack behavior |
|---|---|
| **Fire** | Fireball — medium-speed, heavy projectile with a large hitbox |
| **Water** | Water Stream — very fast, rapid-fire stream with a narrow hitbox |
| **Earth** | Stone Bolt — slow, heavy projectile with high impact damage |
| **Air** | Wind Slash — fast, thin projectile |
| **Lightning** | Lightning Arc — extremely fast, precise projectile |
| **Ice** | Ice Shard — balanced speed and hitbox |
| **Nature** | Thorn Dart — quick, accurate projectile |
| **Shadow** | Void Orb — slow, heavy projectile with a generous hitbox |

### Slot 2 — Element type

This changes the projectile's color and its on-hit payload, independently of the attack style.

| Element | On-hit effect |
|---|---|
| **Fire** — orange | Adds direct impact damage |
| **Water** — blue | Slows the opponent briefly |
| **Earth** — brown | Knocks the opponent backward |
| **Air** — pale cyan | Pushes the opponent |
| **Lightning** — yellow | Adds bonus direct damage |
| **Ice** — icy blue | Freezes the opponent briefly |
| **Nature** — green | Restores a small amount of your health |
| **Shadow** — purple | Steals a portion of the damage dealt as health |

The slots combine rather than overwrite one another. Examples:

- **Fire attack + Water element = Water Ball:** a blue, medium-speed ball with a large hitbox and the Water slow effect.
- **Water attack + Fire element = Fire Breath:** a very fast, short-range stream of orange projectiles.
- **Earth attack + Ice element = Frost Stone Bolt:** a slow, heavy icy projectile that freezes on impact.
- **Lightning attack + Nature element = Nature Lightning Arc:** a very fast green bolt that restores health when it hits.

### Slot 3 — Wildcard

Wildcards add a special modifier, and every active wildcard has a balancing drawback.

| Wildcard | Bonus | Reduction |
|---|---|---|
| **None** | No modifier | No penalty |
| **Overcharge** | 30% more damage | 25% slower projectiles |
| **Split Shot** | Fires three projectiles | Each deals 45% less damage |
| **Seeker** | Projectiles curve toward the opponent | 25% less damage |
| **Heavy Core** | 50% larger hitbox and 20% more damage | 35% slower projectiles |
| **Rapid Cast** | 40% faster firing | 25% less damage |
| **Piercing** | Passes through one wall tile | 35% less damage |
| **Fan Cast** | Fires a three-projectile spread | Each deals 40% less damage |

### Projectile simulation

Projectiles are simulated in world space rather than applying damage instantly when the trigger is pressed. They have velocity, travel time, lifetime, and a radius-based hitbox. They collide with map walls and players; a shot only damages an opponent if it physically reaches them. Projectile color comes from the selected element slot. Attack types also use different projectile speeds, sizes, damage, and firing intervals.

The current magazine is five shots, with B to reload. Both players have 100 health. Crafting replaces the previous random three-card death-upgrade draft.

## Controls

Use two Xbox 360 controllers.

| Action | Player 1 / Player 2 |
|---|---|
| Move forward/back | Left stick up/down |
| Strafe | Left stick left/right |
| Raycast: turn | Right stick left/right |
| 2D: aim | Right stick |
| Fire | Right trigger |
| Reload | B |
| Open/operate crafting bench after death | D-pad left/right selects slot; D-pad up/down changes its value; A crafts and respawns |
| Switch Raycast / 2D view | Y |
| Ready at pre-match view select | A |

During a match, Player 1 can press Back to return to the main menu.

## Build and deploy

Requirements:

1. A **full Xbox 360 XDK** installation, including its Visual C++ Xbox 360 platform integration.
2. Visual Studio 2010 (the stock XDK project format is VS2010 / MSBuild ToolsVersion 4.0).
3. Xbox 360 Neighborhood configured with the console registered as the **Default Console**.
4. The console must be reachable over the network and have the XBDM debugging service/plugin running.

Open **SplitFire360.sln** in Visual Studio 2010 and choose **Release | Xbox 360**. The project is configured for XDK deployment. You can also run `build_and_deploy.cmd`, which invokes the 32-bit .NET Framework 4 MSBuild used by the legacy Xbox 360 XDK.

The project uses `xtl.h` for Xbox 360 declarations and polls controller user indices with `XInputGetState`. The renderer compiles a small vertex and pixel shader with the XDK's `D3DXCompileShader`, creates an explicit vertex declaration, and draws pre-transformed screen-space vertices. If the Visual Studio platform dropdown does not contain **Xbox 360**, repair/reinstall the **full** XDK integration first; a VS2010 installation by itself is not enough.

## Project layout

- `SplitFire360.sln` — Visual Studio 2010 solution.
- `SplitFire360.vcxproj` — Xbox 360 XDK application project.
- `src/main.cpp` — game logic, elemental crafting, projectile simulation, menus, map editor, raycaster, top-down renderer, collision and combat.
- `build_and_deploy.cmd` — legacy MSBuild launcher.

## Current prototype scope

The prototype includes two local human players, three premade maps plus one editable custom map, two camera modes, elemental crafting with eight attack types and eight element payloads, seven wildcard modifiers, physical projectile travel and collision, health/ammo/reload, split-screen, a main menu, map selection, and a tile-based map editor. It does not include bots, online multiplayer, sound, or persistent map-file export.
