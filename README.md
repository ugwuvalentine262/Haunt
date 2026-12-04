# Haunt

Haunt is a tic-tac-toe **self-play data generator** for
[PhantomX](#relationship-to-phantomx). Two agents play random games against
each other, and the moves of the **winning** agent are turned into training
samples, optionally together with a constant schema file that describes the
attributes.

- Neither agent has a strategy: each picks an empty square uniformly at random.
- The agent that moves first is also chosen at random for every game.
- Drawn games are discarded; the loser's moves are never logged.
- Only the C++ standard library is used (no JSON library, no dependencies).

## Platforms

Haunt and its build files are cross-platform: **Windows** (MSVC or MinGW),
**macOS** and **Linux**. The program uses only the C++ standard library, and
the build never relies on Unix-only tools. Commands below work in Windows
PowerShell and Command Prompt as well as in macOS/Linux terminals unless
noted.

## Requirements

| Tool | Version | Notes |
|------|---------|-------|
| C++ compiler | C++17 capable (GCC 7+, Clang 5+, MSVC 2017+) | Visual Studio Build Tools on Windows, Xcode Command Line Tools on macOS, GCC or Clang on Linux |
| CMake | 3.17 or newer | Includes `ctest`. Windows: `winget install Kitware.CMake`. macOS: `brew install cmake`. Linux: `sudo apt install cmake` |
| GNU make | any | **Optional.** Only for the `make` shortcut |

## Build

There are two equivalent one-command builds. Each configures **and** builds.

**Any platform, CMake only (recommended on Windows):**

```sh
cmake -P build.cmake
```

**With GNU make (macOS, Linux, MSYS2, Git Bash, WSL, or `mingw32-make` on Windows):**

```sh
make
```

The finished program is placed in the same location on every platform:

| Platform | Program |
|----------|---------|
| Windows | `build\bin\haunt.exe` |
| macOS / Linux | `build/bin/haunt` |

`make` shortcuts:

| Command | What it does |
|---------|--------------|
| `make` | Configure with CMake and build |
| `make check` | Build, then run the smoke test (generates 100 samples) |
| `make clean` | Delete the `build/` directory |
| `make help` | Show the list of commands |

Options (the same names work for both build commands):

```sh
make BUILD_TYPE=Debug              cmake -DBUILD_TYPE=Debug -P build.cmake
make BUILD_DIR=out                 cmake -DBUILD_DIR=out -P build.cmake
make JOBS=4                        (make only: parallel compile jobs)
                                   cmake -DGENERATOR=Ninja -P build.cmake
```

`BUILD_TYPE` defaults to `Release` (optimised, fast data generation) and
`BUILD_DIR` to `build`.

### By hand

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
cd build && ctest -C Release           # optional smoke test (see Test below)
```

To install (`/usr/local` on macOS/Linux, `Program Files` on Windows; may need
administrator rights, or pass `--prefix <folder>`):

```sh
cmake --install build --config Release
```

### Without CMake

```sh
g++ -std=c++17 -O2 -Wall -Wextra -o haunt haunt.cpp     # GCC / MinGW
clang++ -std=c++17 -O2 -o haunt haunt.cpp               # Clang
cl /std:c++17 /O2 /EHsc haunt.cpp                       # MSVC (Developer prompt)
```

## Test

A quick smoke test checks that the program builds and runs: it generates 100
samples from a small input file and fails if Haunt exits with an error or does
not write both output files.

```sh
make check                                   # build, then run the test
```

Without `make` (build first with `cmake -P build.cmake`):

```sh
cd build
ctest -C Release --output-on-failure         # use -C Debug after a Debug build
```

You can also run the test script directly, from the project folder, using the
program you built:

```sh
cmake -DHAUNT=build/bin/haunt -DWORKDIR=build/smoke -P tests/smoke.cmake
```

On Windows use `build/bin/haunt.exe` for `HAUNT`. On success it prints
`smoke test passed`; any failure stops with an error message.

## About the build scripts

| File | Purpose |
|------|---------|
| `CMakeLists.txt` | The real build description: compiler settings, where the program goes, the test, install rule |
| `build.cmake` | A CMake script that runs the two build steps (configure, then compile) in one command: `cmake -P build.cmake`. `-P` means "run this file as a script". Needs only CMake |
| `Makefile` | The same one-command build for people who prefer `make`. Just calls CMake |
| `tests/smoke.cmake` | The smoke test script, started by `ctest` / `make check` |

All of them are written with CMake commands only (no shell tools), which is
why they behave the same on Windows, macOS and Linux.

## Usage

```sh
build/bin/haunt input.json          # macOS / Linux
build\bin\haunt.exe input.json      # Windows
```

(Below, `haunt` stands for that path.) Haunt takes exactly one argument: the path of a JSON input file.

### Input file

A single flat JSON object containing only strings and numbers:

```json
{
  "decay_rate":    0.5,
  "certainty_threshold": 0.1,
  "num_samples":   10000,
  "max_games":     100000,
  "samples_file":  "samples.json",
  "schema_file":   "schema.json"
}
```

| Key | Required | Type / range | Meaning |
|-----|----------|--------------|---------|
| `decay_rate` | yes | number in [0, 1] | How fast certainty fades into the past (see below) |
| `certainty_threshold` | no (default `0`) | number in [0, 1) | Samples with a certainty **less than or equal to** this value are discarded; only samples strictly above it are kept. Since the threshold is never negative, a certainty of exactly 0 is always discarded |
| `num_samples` | yes | whole number >= 1 | Exactly this many samples are written |
| `max_games` | no (default: no limit) | whole number >= 1 | Safety cap on the total number of games played (draws count too) |
| `samples_file` | yes | string | Where the samples are written |
| `schema_file` | no | string or `null` | Where the schema is written. If the field is missing or `null`, no schema file is written and the run continues normally. An empty string is an error, and the path must differ from `samples_file` |

**Certainty.** The winner's last move has certainty `1`, the winner's
previous move has `decay_rate`, the one before that `decay_rate^2`, and so on.
Only the winner's moves are counted; the loser's moves in between are skipped.

**Threshold example.** With `decay_rate` 0.5 the certainties are 1, 0.5, 0.25,
0.125, ... A `certainty_threshold` of `0.25` keeps 1 and 0.5 and discards 0.25
and everything below it (the comparison is "less than or equal to"). With the
default threshold of `0`, only certainties of exactly 0 are discarded.

### Quick example

Create a text file called `input.json` (any text editor works on every
platform) containing:

```json
{
  "decay_rate": 0.5,
  "num_samples": 10000,
  "samples_file": "samples.json",
  "schema_file": "schema.json"
}
```

To skip the schema file, either leave out the `schema_file` line or set it to
`null`:

```json
{
  "decay_rate": 0.5,
  "num_samples": 10000,
  "samples_file": "samples.json",
  "schema_file": null
}
```

Then run `haunt input.json`. Relative paths in the file are relative to the
folder you run the program from. Use forward slashes (`/`) in paths inside
JSON; they work on Windows too, whereas a backslash would need to be written
as `\\`.

## Output

Up to two files are produced:

- **Samples file**: different on every run (the dynamic part). Always written.
- **Schema file**: identical on every run (the static part). Optional: only
  written when `schema_file` is given in the input file.

### Samples file

A JSON array. Each element is one move of a winning player:

```
[certainty, ["square_K"], [a0, a1, a2, a3, a4, a5, a6, a7, a8]]
```

- `certainty`: number in (0, 1].
- `"square_K"`: the square the winner played, `K` = 1..9 (`K - 1` is the board
  position 0..8, counted row by row from the top left).
- `a0..a8`: the attribute indices that are true for the board **before** the
  winner's move, seen from the winner's side.

### Attribute encoding

There are 27 attribute indices (0 to 26), three per square. For square `s`
(0 to 8):

| Index | True when square `s` is... |
|-------|----------------------------|
| `3*s + 0` | empty |
| `3*s + 1` | holding an **enemy** piece |
| `3*s + 2` | holding a **friend** piece |

Exactly one of the three is true for every square, so every sample lists
exactly 9 indices in ascending order.

**Example.** Board before the winner's move (F = friend, E = enemy,
. = empty), and the winner plays square index 2:

```
F E .
. F E
. . .
```

The sample is `[certainty, ["square_3"], [2, 4, 6, 9, 14, 16, 18, 21, 24]]`.

### Schema file

Only written when `schema_file` is set (see the input options above). The
console log says `schema file skipped` and the final summary shows
`(skipped)` when it is not. A schema path that is given but cannot be written
(for example, the folder does not exist) is still an error, so a typo is not
silently ignored.

A JSON object with three parts, written the same way on every run:

- `x`: named groups of attribute indices (`row_1`..`row_3`, `not_row_1`..`not_row_3`,
  `col_1`..`col_3`, `not_col_1`..`not_col_3`, `diag_1`, `diag_2`,
  `diag_1_not_col_1`, `diag_2_not_row_1`).
- `y`: one entry per output square (`square_1`..`square_9`), each listing the
  attribute indices of that square.
- `args`: the list of the nine square labels, in order.

## Console output and exit codes

| Stream | Content |
|--------|---------|
| `std::cerr` | errors and warnings that need attention |
| `std::clog` | information while running (settings, progress every 2 seconds) |
| `std::cout` | the final summary |

They can be redirected separately. For example `haunt input.json 2> log.txt`
saves only the messages of `cerr` and `clog` (works in cmd, PowerShell and
Unix shells).

| Code | Meaning |
|------|---------|
| `0` | Success |
| `1` | Error (bad command line, bad input file, files that cannot be written) |
| `2` | `max_games` was reached before `num_samples` samples were collected. Whatever was collected is still written |

## Relationship to PhantomX

The samples file is meant to be used with **PhantomX-learner in offline
mode**, with the schema file describing the attributes. The schema is constant,
so you only need to generate it once; later runs can omit `schema_file` (or set
it to `null`) and keep using the schema you already have.

## Project layout

```
.
├── CMakeLists.txt   CMake build description (the real build logic)
├── build.cmake      one-command build, CMake only: cmake -P build.cmake
├── Makefile         one-command build with GNU make: make
├── tests/
│   └── smoke.cmake  cross-platform smoke test run by ctest / make check
├── haunt.cpp        the whole program
└── README.md
```

Inside `haunt.cpp` the source is organised in six parts: helpers, input
parsing and validation (a small built-in JSON parser), random games, turning a
won game into samples, writing the output files, and statistics plus `main`.

## Troubleshooting

- **`cmake` is not recognised / not found**: install CMake (see Requirements)
  and open a new terminal so the PATH updates.
- **`make` is not recognised (Windows)**: use `cmake -P build.cmake` instead.
- **Compiler errors about C++17**: use a newer compiler. To pick one, set the
  `CXX` environment variable (for example `CXX=g++-11`) or pass a generator
  with `-DGENERATOR=...`. Delete the build folder after changing compilers.
- **Windows: no compiler found**: install Visual Studio Build Tools (the
  "Desktop development with C++" workload) or MinGW-w64, then use a fresh
  terminal.
- **Termux / Android: the smoke test says "permission denied"**: the project
  is probably in shared storage (`/storage/emulated/0/...` or
  `~/storage/shared/...`), where Android does not allow running programs. The
  program compiles but cannot start. Build inside Termux's home folder
  instead: `make check BUILD_DIR=$HOME/haunt-build` (or
  `cmake -DBUILD_DIR=$HOME/haunt-build -P build.cmake`). The same applies to
  any folder mounted without permission to execute files (`noexec`).
- **Exit code 2**: raise `max_games`, or lower `certainty_threshold`, so enough
  samples can be collected.
