# SplitFire 360

A native Xbox 360 two-player split-screen arena shooter. It uses XDK/Direct3D 9 and embeds its wall and floor/ceiling textures in the executable, so no loose asset files are needed at runtime.

## Menus and maps

The main menu offers Play, Select Map, and Map Editor. Player 1 navigates with D-pad Up/Down and confirms with A.

- **Play** — opens the two-player view selection screen.
- **Select Map** — choose Arena One, Crossroads, Pillars, or the saved Custom Map.
- **Map Editor** — edit the 16×16 custom arena. D-pad moves the cursor, A paints a wall, X erases, and B saves and returns.

The outer border and both player spawn tiles are protected. The custom map is kept in memory while the title runs; it is not yet exported to persistent storage.

## Elemental crafting combat

Both players begin with a simple **Fireball** (Fire attack + Fire element, no wildcard). When a player is eliminated, that player enters the crafting bench while the opponent can keep fighting. Craft a new weapon from three independent slots, then press A to respawn with it. Your recipe stays equipped until your next death, when you can rebuild it.

### Slot 1 — Attack type

The attack slot determines the weapon's delivery pattern, projectile speed, hitbox, firing cadence, and travel lifetime. The eight attacks are deliberately different:

| Attack | Projectile identity and trade-off |
|---|---|
| **Fire — Fireball** | A medium-speed, heavy fireball with a broad hitbox and a small impact flare. |
| **Water — Water Stream** | A rapid stream of small, fast droplets. Low damage per hit, but excellent sustained pressure at short range. |
| **Earth — Earth Shotgun** | Fires five stone pellets in a spread. Powerful at close range; only some pellets connect at distance. |
| **Air — Wind Disc** | A broad, fast crescent that can ricochet once from a wall. |
| **Lightning — Lightning Laser** | A very fast, razor-thin bolt with a tiny hitbox and high single-hit damage, balanced by a slow firing cadence. |
| **Ice — Ice Shard** | A precise, medium-speed shard with a moderate hitbox. |
| **Nature — Thorn Burst** | Fires three narrow thorns in a tight fan, trading individual damage for coverage. |
| **Shadow — Void Orb** | A slow, large orb with a generous hitbox and heavier impact. |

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

There are twelve selectable wildcard modifiers (plus None). Each has a real behavior and a corresponding drawback.

| Wildcard | Bonus | Reduction / drawback |
|---|---|---|
| **None** | No modifier | No penalty |
| **Overcharge** | 20% more damage | 20% slower projectiles |
| **Split Shot** | Fires three projectiles in a tight grouping | Each projectile deals 60% less damage |
| **Heavy Core** | 30% larger hitbox | 25% slower and 10% less damage |
| **Rapid Cast** | 30% faster firing | 30% less damage |
| **Piercing** | Can pass through one wall tile | 30% less damage |
| **Fan Cast** | Fires three projectiles in a wide spread | Each projectile deals 70% less damage |
| **Ricochet** | Projectiles bounce once from a wall | 20% less damage and 15% slower |
| **Twin Cast** | Fires a paired shot | 25% less damage and 20% longer cooldown |
| **Volatile** | Adds a small impact blast | 25% less direct damage and 20% slower |
| **Longshot** | 15% more damage and 20% more speed | 25% smaller hitbox |
| **Compact** | 15% more speed and a smaller projectile | 20% less damage |
| **Echo** | A weaker delayed copy follows the first shot | 30% less damage on the primary shot; the echo deals half of that reduced damage |

The old **Seeker** wildcard has been removed. The **Ricochet** wildcard is a non-homing alternative that rewards aiming around corners.

### Projectile simulation

Projectiles move through world space with velocity, travel time, lifetime, and radius-based collision. They collide with walls and players rather than dealing damage instantly. The selected element determines projectile color and its impact payload; the attack slot determines the projectile's shape and behavior. Both the top-down and raycast views draw distinct silhouettes for the different attack families.

Elemental payloads:
- **Fire:** bonus impact damage.
- **Water:** briefly slows the opponent.
- **Earth:** knocks the opponent back.
- **Air:** applies a lighter push; Wind Discs also bounce once.
- **Lightning:** adds a small damage bonus.
- **Ice:** briefly freezes the opponent.
- **Nature:** restores a small amount of the shooter's health.
- **Shadow:** steals a portion of damage dealt as health.

Some attack types have their own delivery mechanics: Fireballs add a small impact splash, Earth Shotguns fire five pellets, Lightning Lasers are exceptionally fast and narrow, Air Discs can bounce once, and Nature Thorn Bursts fire three projectiles. Wildcards can further alter projectile count, speed, size, wall behavior, or impact effects.

The current magazine is five shots, with B to reload. Both players have 100 health. Crafting replaces the previous random three-card death-upgrade draft.

## Raycast rendering

Raycast mode uses the embedded `walls.bmp` image for wall surfaces, with texture coordinates taken from each ray's wall-hit position and distance-based side shading. The embedded `floorceiling.bmp` image is mapped onto both the floor and ceiling using a scanline-based Mode 7-style perspective projection. The two 64×64, 24-bit BMPs are compiled into `src/textures.h`, so the XEX carries the artwork and does not depend on the current working directory or separate deployed BMP files. Top-down 2D mode is unchanged.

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

The prototype includes two local human players, three premade maps plus one editable custom map, two camera modes, elemental crafting with eight distinct attack types and eight element payloads, twelve selectable wildcard modifiers, physical projectile travel and collision, health/ammo/reload, split-screen, a main menu, map selection, and a tile-based map editor. It does not include bots, online multiplayer, sound, or persistent map-file export.
