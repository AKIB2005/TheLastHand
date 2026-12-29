# Enemy (Movement, Damage, Slows)

## Purpose

The Enemy module models each active enemy on the map and manages the per-frame enemy list during a wave. It handles walking enemies along the level's waypoint path without cutting corners, applying typed damage with resistance and armor, tracking temporary slow effects, and updating player lives and coins when enemies escape or die.

## Key files

- `src/enemy.hpp` — Declares the `Enemy` class and documents the contract for other modules.
- `src/enemy.cpp` — Implements `Enemy::Update`, `Enemy::TakeDamage`, `Enemy::ApplySlow`, and `Enemy::Draw`.
- `src/enemy_system.hpp` — Declares `UpdateEnemies(GameState& state, float dt)`.
- `src/enemy_system.cpp` — Implements wave-phase enemy updates, escape penalties, and kill rewards.
- `src/data.hpp` — Defines `EnemyDef` (stats loaded from JSON) and `kMinDamageDealt` (`1.0f`).
- `tests/enemy_test.cpp` — Unit tests covering damage, movement, slows, minimum damage, and `UpdateEnemies`.

## Key types and functions

- `Enemy` (`src/enemy.hpp`) — Represents one spawned enemy with pointers to its `EnemyDef` and `Path`, current position, `nextPoint_` waypoint index, `hp_`, `travelled_` distance, slow state, and `reachedEnd_` flag.
- `Enemy::Update(float dt)` (`src/enemy.cpp`) — Advances the enemy along `path_->Points()`, handling slow expiry mid-frame and crossing multiple waypoints in one step without cutting corners.
- `Enemy::TakeDamage(float amount, const std::string& damageType)` (`src/enemy.cpp`) — Applies `max(kMinDamageDealt, amount * (1 - resist) - armor)` damage for positive `amount` using the enemy's resistance map.
- `Enemy::ApplySlow(float factor, float duration)` (`src/enemy.cpp`) — Applies or replaces a movement slow (`factor` in `(0, 1]`, `duration > 0`) when no slow is active or `factor >= slowFactor_`.
- `Enemy::DistanceTravelled()` (`src/enemy.hpp`) — Returns total pixels walked along the path so towers can pick the furthest enemy in range.
- `Enemy::IsDead()` / `Enemy::ReachedEnd()` (`src/enemy.hpp`) — Return `hp_ <= 0` and whether the enemy reached the final waypoint.
- `Enemy::Draw(const Assets& assets)` (`src/enemy.cpp`) — Draws sprite `"enemy_" + def_->id` if loaded, or falls back to a coloured circle from `def_->color`.
- `UpdateEnemies(GameState& state, float dt)` (`src/enemy_system.cpp`) — When `state.phase == Phase::Wave`, updates all enemies, deducts 1 life per escaped enemy, awards `lround(coins * coinMult)` per killed enemy, and removes both from `state.enemies`.

## How it fits

- **What calls it:**
  - `UpdateSpawner` (`src/wave_system.cpp`) constructs new `Enemy` instances in `state.enemies` from `*state.data.FindEnemy(group.enemy)` and `state.path`.
  - `UpdateEnemies` (`src/enemy_system.cpp`) is scheduled to run each frame during `Phase::Wave` (see `src/game.hpp`; `UpdateGame` in `src/game.cpp` currently has a `TODO`).
  - `UpdateTowers` (`src/tower_system.cpp`) checks `IsDead()`, `Position()`, and `DistanceTravelled()` to target the furthest living enemy in range, then calls `TakeDamage(...)`.
  - `DrawGame` (`src/game.cpp`) calls `e.Draw(assets)` for each enemy in `state.enemies`.
  - `main.cpp` (`--preview <level-id>`) spawns a single `Enemy` and calls `Update(dt)`, `ReachedEnd()`, and `Draw(assets)` directly.
- **What it calls:**
  - Reads `EnemyDef` (`src/data.hpp`), `Path::Points()` (`src/path.hpp`), and `Assets::DrawSprite` / raylib `DrawCircleV` (`src/assets.hpp`).

## Gotchas

1. **Escaped-and-dead enemies still cost a life and pay 0 coins:** In `UpdateEnemies` (`src/enemy_system.cpp`), `if (enemy.ReachedEnd())` runs before `if (enemy.IsDead())`. If an enemy reaches the end on the same frame its HP drops to `<= 0`, the player loses 1 life (clamped at 0) and gets no coins.
2. **Raw pointers to `EnemyDef` and `Path`:** `Enemy` stores `const EnemyDef* def_` and `const Path* path_` (`src/enemy.hpp`), so `GameData` and `state.path` must not move in memory while enemies exist.
3. **Minimum damage floor of `1.0f`:** In `Enemy::TakeDamage` (`src/enemy.cpp`), any hit with `amount > 0` deals at least `kMinDamageDealt` (`1.0f`), even if `armor` and `resist` would reduce it to 0 or less, and `hp_` can go negative.
4. **Weaker slows are ignored and slows can expire mid-frame:** `Enemy::ApplySlow` ignores calls where `factor < slowFactor_` while a slow is running. If a slow expires partway through `dt` in `Enemy::Update`, the remaining `dt - slowDuration` is walked at full speed in that same frame.

## Try it

From the repo root (after building with CMake), validate the enemy data and run the project test suite:

```bash
./build/the_last_hand --validate
```

Output observed on Windows 11 (`x64`, MSYS2 UCRT64 `g++ 16.2.0`):

```text
OK: 3 levels, 1 runs, 13 enemies, 3 towers, 3 damage types, 12 wave cards, 4 level-end cards, 3 wave sets valid
```

To watch enemies walk a level path visually, run:

```bash
./build/the_last_hand --preview meadow
```
