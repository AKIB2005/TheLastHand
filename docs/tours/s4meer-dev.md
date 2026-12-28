# Data Loading and Validation

## Purpose

This module reads all the JSON data files in `data/` when the game starts, checks that every value is valid, and makes sure IDs referenced across files actually exist. If a single file has a typo or a bad number, it gets skipped with a clear `"file: message"` error instead of breaking the whole game. Since none of this code uses raylib, `--validate` and CTest can check all game data without opening a window.

## Key files

- `src/common.hpp` & `src/common.cpp` — checks ID rules, finds all `.json` files in sorted order, and provides small helper templates for loading and checking sets.
- `src/game_data.hpp` & `src/game_data.cpp` — holds `GameData`, runs `LoadGameData` to load and cross-check everything, and runs `PlayableProblem()` before the game starts.
- `src/data.hpp` & `src/data.cpp` — loads and validates enemy JSON files (`EnemyDef`), with helpers like `LoadEnemyFile` and `ValidateEnemies`.
- Other loaders used by `LoadGameData` — `src/damage_type.*`, `src/tower.*`, `src/card.*`, `src/wave.*`, `src/level.*`, and `src/run.*`.
- `src/main.cpp` — calls `LoadGameData("data", errors)` at startup and handles `--validate`.

## Key types and functions

- `GameData` (`src/game_data.hpp`) — stores all loaded vectors (`damageTypes`, `enemies`, `towers`, `cards`, `waves`, `levels`, `runs`) in one read-only place so pointers into it (like `Tower::def`) stay safe all run.
- `LoadGameData(dir, errors)` (`src/game_data.cpp`) — loads and validates each `data/` folder first, then checks cross-file links (like making sure every tower uses a real damage type and every level points to real towers and wave sets).
- `GameData::PlayableProblem()` (`src/game_data.cpp`) — returns `""` when the game is ready to start, or explains which required data list or card pool (`"wave"` / `"level_end"`) is empty.
- `GameData::Find*` and `CardsInPool(pool)` (`src/game_data.cpp`) — look up any loaded item by its ID (returning `nullptr` if missing) or grab all cards in one pool.
- `ListJsonFiles(dir, errors)` (`src/common.cpp`) — walks `dir` (and any subfolders) and returns `.json` file paths sorted alphabetically.
- `IsValidId(id)` (`src/common.cpp`) — checks that an ID is 1–32 characters long and only uses `a-z`, `0-9`, `_`, and `-`.
- `LoadAllFrom` / `ValidateSet` (`src/common.hpp`) — catches file parse errors cleanly and drops duplicate IDs.
- `LoadEnemyFile` / `ValidateEnemies` / `FindEnemy` (`src/data.cpp`) — loads and validates enemies; `FindEnemy` throws if an ID is missing instead of returning `nullptr`.

## How it fits

Right when the app starts, `main()` runs `LoadGameData("data", errors)` and `data.PlayableProblem()`. If you passed `--validate`, it prints any errors (or the `OK:` summary) and exits; otherwise it skips bad files with a warning or stops if the game has too little valid data to run.

Inside `LoadGameData`, it first asks each file loader (`damage_type`, `enemy`, `tower`, `card`, `wave`, `level`, `run`) to read and validate its own folder. Once those pass, it checks that IDs line up across files, and the rest of the game (`StartLevel`, `UpdateTowers`, `OfferCards`, `StartWave`, `--preview`) just reads from that `GameData`.

## Gotchas

- **No decimals on whole-number fields:** `ToInt()` in `src/data.cpp` requires `is_number_integer()`, so writing `"hp": 10.0` fails with `"must be an integer written without a decimal point (e.g. 5, not 5.0)"`.
- **Must run from the repo root:** `LoadGameData` checks relative paths like `"data/enemies"`. Launching from another directory triggers `"folder not found (run from the project root)"` (which is why `CMakeLists.txt` sets `WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}` for `data_valid`).
- **Alphabetical path order decides duplicate IDs:** Because `ListJsonFiles` sorts paths alphabetically before `ValidateSet` / `ValidateEnemies` checks a `std::set`, the first sorted file keeps the ID and the later file gets dropped.
- **Old `"reward"` key throws immediately:** `LoadEnemyFile` (`src/data.cpp`) checks for `"reward"` and rejects it with `"'reward' was renamed to 'coins'"`.
- **`ChangeTower` doesn't accept `"any"` or `"all"`:** In `LoadGameData` (`src/game_data.cpp`), cards can use `"all"` or `"any"` as `target` (and coin cards skip it), but a `ChangeTower` effect must set `to` to an actual tower ID.

## Try it

Build the project and run the validator from the repo root:

```bash
./build/the_last_hand --validate
```

What I saw when I ran it:

```text
OK: 3 levels, 1 runs, 13 enemies, 3 towers, 3 damage types, 12 wave cards, 4 level-end cards, 3 wave sets valid
```

You can also run the CTest check:

```bash
ctest --test-dir build --output-on-failure
```

Output:

```text
Test project C:/Users/samee/OneDrive/Desktop/xd/my projects/open-contrubution/TheLastHand/build
    Start 1: data_valid
1/1 Test #1: data_valid .......................   Passed    0.04 sec

100% tests passed out of 1
```
