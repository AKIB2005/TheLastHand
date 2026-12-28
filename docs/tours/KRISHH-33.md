# Data Loading and Validation

## 1. Purpose
This module loads all JSON game data from `data/` (levels, runs, enemies, towers, damage types, cards and wave sets), validates each file individually and checks cross references between them. It runs before any graphics window opens so errors are easily read in the terminal.

## 2. Key files- 
`src/game_data.hpp` / `src/game_data.cpp` - loading, validating all sorts of data and checking links between them.
- `src/common.hpp`: common validation helper for per-item checks and rejection of duplicate IDs.- `src/data.hpp` — data definitions and duplicate ID handling.
- `src/level.hpp` — level validation logic (also applies duplicate-ID rules)
- `src/game.cpp` — uses validated tower names for tower points.
- `src/main.cpp` - handles --validate flag, loads and validates data, and then opens a window.

## 3. Key types and functions
- `ValidateFn validateOne` (`src/common.hpp`) — callback executed on each item (`validateOne(item, err)`) to collect validation errors for that item.
- `validateOnly` (`src/main.cpp`) — boolean flag that is set when `--validate` is passed on the CLI so that the binary checks all files in `data/` and exits without launching raylib.`std::vector<T>* valid` (`src/common.hpp`) – collects only those items that pass validation without any issues.

## 4. How it fits
`src/main.cpp` parses `--validate` and starts data loading and validation at startup, before the window is created. Behind the scenes, `src/game_data.cpp` loads each data category separately, and runs `validateOne` from `src/common.hpp` on each item, and validates cross-file references (such as tower points matching level file names, in `src/game.cpp`). The same code runs clean in headless `--validate` mode because no raylib context is required.

## 5. Gotchas
- **Duplicate IDs invalidate the *later* file:** I noticed that `src/common.hpp`, `src/data.hpp` and `src/level.hpp` all say that if two files share the ID, the later file is not valid and is removed from the `valid` list.

- **No raylib allowed in validation:** I read the comment in `src/game_data.hpp`. It says that references like `Tower::def` must stay valid even when raylib is not started, so that the `--validate` command can run only in the terminal.

- **Errors are caught before the window opens:** In `src/main.cpp`, I saw that loading and validation happen first,. Any error shows up in stdout or stderr, not hidden inside a graphics window.

## 6. Try it
Run from the repo root (`~/TheLastHand`):

```bash
./build/the_last_hand --validate

Output: OK: 3 levels, 1 runs, 13 enemies, 3 towers, 3 damage types, 12 wave cards, 8 level-end cards, 3 wave sets valid

ctest --test-dir build --output-on-failure

Output: st project /home/krish/TheLastHand/build
    Start 1: data_valid
1/1 Test #1: data_valid .......................   Passed    0.00 sec

100% tests passed, 0 tests failed out of 1

Total Test time (real) =   0.00 sec


