# Haunt

Haunt is a tic-tac-toe **self-play data generator** for
[PhantomX](#relationship-to-phantomx). Two agents play random games against
each other, and the moves of the **winning** agent are turned into training
samples, optionally together with a schema file that describes the
attributes and records the `goal_id` the data was generated for.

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
not write both output files. It also checks that the schema file contains the
`goal_id` (using the largest possible value, 18446744073709551615, to prove it
is written without rounding), that a run without a schema file still works,
and that a missing or invalid `goal_id` (missing, negative, fractional, in
exponent form, a string, `null`, or above 2^64 - 1) is rejected with exit code
`1`.

It also checks the `x` groups of the schema:

- there are exactly 75 groups;
- every group is non-empty, sorted ascending, free of repeats and inside
  0..26, group names are unique, and no group name collides with a `y` key;
- on a generated dataset of 2000 samples (the test requires at least 1000),
  **every group overlaps some sample and misses some other sample**. This
  guards against the old bug returning, where every group overlapped every
  sample and the learner could not split anything. A built-in self-test proves
  that this check really catches such a group.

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
  "goal_id":       1,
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
| `goal_id` | **yes** | unsigned 64-bit integer, 0 to 18446744073709551615 | Identifies the goal this dataset is generated for. Haunt does not interpret it; it is copied unchanged into the schema file (see [`goal_id`](#goal_id) below) |
| `decay_rate` | yes | number in [0, 1] | How fast certainty fades into the past (see below) |
| `certainty_threshold` | no (default `0`) | number in [0, 1) | Samples with a certainty **less than or equal to** this value are discarded; only samples strictly above it are kept. Since the threshold is never negative, a certainty of exactly 0 is always discarded |
| `num_samples` | yes | whole number >= 1 | Exactly this many samples are written |
| `max_games` | no (default: no limit) | whole number >= 1 | Safety cap on the total number of games played (draws count too) |
| `samples_file` | yes | string | Where the samples are written |
| `schema_file` | no | string or `null` | Where the schema is written. If the field is missing or `null`, no schema file is written and the run continues normally. An empty string is an error, and the path must differ from `samples_file` |

<a id="goal_id"></a>
**`goal_id`.** A mandatory unsigned 64-bit integer (`uint64`). Haunt does not use
it while playing games or building samples: it only writes it, as the
`"goal_id"` field, into the [schema file](#schema-file), so a schema (and the
samples generated alongside it) can be tied to one goal.

- Any value from `0` to `18446744073709551615` (2^64 - 1) is accepted.
- Write it as a **plain integer**: no minus sign, decimal point or exponent, and
  no quotes. `7` is valid; `-7`, `7.0`, `7e0`, `"7"` and `null` are errors.
  A value above 2^64 - 1 is an error too.
- The value is read digit for digit, **not** through a floating-point number,
  so large ids (above 2^53) are never rounded.
- It is required even when `schema_file` is omitted or `null`, because it is
  part of every run's configuration. It is always shown in the log and in the
  final summary.
- If the field is missing, or invalid, Haunt reports the problem and exits with
  code `1` before it writes anything.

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
  "goal_id": 1,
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
  "goal_id": 1,
  "decay_rate": 0.5,
  "num_samples": 10000,
  "samples_file": "samples.json",
  "schema_file": null
}
```

`goal_id` stays in the file in both cases; only `schema_file` is optional.

Then run `haunt input.json`. Relative paths in the file are relative to the
folder you run the program from. Use forward slashes (`/`) in paths inside
JSON; they work on Windows too, whereas a backslash would need to be written
as `\\`.

## Output

Up to two files are produced:

- **Samples file**: different on every run (the dynamic part). Always written.
- **Schema file**: the static part. Identical on every run that uses the same
  `goal_id`, because the `goal_id` is the only value in it that comes from the
  input file. Optional: only written when `schema_file` is given in the input
  file.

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

<a id="attribute-encoding"></a>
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

<a id="schema-file"></a>
Only written when `schema_file` is set (see the input options above). The
console log says `schema file skipped` and the final summary shows
`(skipped)` when it is not. A schema path that is given but cannot be written
(for example, the folder does not exist) is still an error, so a typo is not
silently ignored.

A JSON object with four top-level fields, in this order:

- `goal_id`: the `goal_id` from the input file, written as a plain JSON integer
  (a `uint64`). It is the **first** field of the file.
- `x`: 75 named groups of attribute indices, each tied to **one state** (empty,
  enemy or friend): 24 line groups (`row_1_empty` .. `diag_2_friend`), 24
  "not" / combined groups (`not_row_1_empty` .. `diag_2_not_row_1_friend`) and
  27 single-square groups (`sq_1_empty` .. `sq_9_friend`). See
  [The `x` groups](#the-x-groups) below.
- `y`: one entry per output square (`square_1`..`square_9`), each listing the
  attribute indices of that square.
- `args`: the list of the nine square labels, in order.

Everything except `goal_id` is the same on every run. The start of a schema
file looks like this (with `"goal_id": 1` in the input):

```json
{
    "goal_id": 1,
    "x": {
        "row_1_empty": [0, 3, 6],
        "row_1_enemy": [1, 4, 7],
        "row_1_friend": [2, 5, 8],
        ...
```

#### The `x` groups

<a id="the-x-groups"></a>
The indices of `x`, of `y` and of every sample share **one** index space
(0 to 26, see [Attribute encoding](#attribute-encoding)). PhantomX-learner
intersects them: it routes a sample **left** on a group if the sample's index
list and the group have **at least one index in common**, and **right** if they
have none.

There are three kinds of group, 75 in total. Each one is a **set of squares**
combined with a **state**: its indices are `3*s + t` for every square `s` in the
set, and a sample is routed left iff at least one square of the set is in that
state.

| Kind | Count | Name | Indices | A sample is routed left iff... |
|------|-------|------|---------|--------------------------------|
| Line group | 24 | `<line>_<state>` | `3*s + t` for every square `s` on the line | at least one square on the line is in that state |
| "Not" / combined group | 24 | `<set>_<state>` (see below) | `3*s + t` for every square `s` in the set | at least one square of the set is in that state |
| Square group | 27 | `sq_<k>_<state>` | the single index `3*(k-1) + t` | square `k` is in that state |

- `<line>` is one of `row_1`, `row_2`, `row_3`, `col_1`, `col_2`, `col_3`,
  `diag_1`, `diag_2`. With squares numbered 0..8 row by row: `row_1` = 0,1,2;
  `row_2` = 3,4,5; `row_3` = 6,7,8; `col_1` = 0,3,6; `col_2` = 1,4,7;
  `col_3` = 2,5,8; `diag_1` = 0,4,8; `diag_2` = 2,4,6.
- `<set>` of the "not" / combined groups is one of eight sets of squares (the
  state-specific versions of the groups the schema had before):

  | Set | Squares |
  |-----|---------|
  | `not_row_1` | rows 2 and 3: 3,4,5,6,7,8 |
  | `not_row_2` | rows 1 and 3: 0,1,2,6,7,8 |
  | `not_row_3` | rows 1 and 2: 0,1,2,3,4,5 |
  | `not_col_1` | columns 2 and 3: 1,2,4,5,7,8 |
  | `not_col_2` | columns 1 and 3: 0,2,3,5,6,8 |
  | `not_col_3` | columns 1 and 2: 0,1,3,4,6,7 |
  | `diag_1_not_col_1` | `diag_1` plus `not_col_1`: 0,1,2,4,5,7,8 |
  | `diag_2_not_row_1` | `diag_2` plus `not_row_1`: 2,3,4,5,6,7,8 |

  "Not" only says which squares the set covers. It does **not** negate the
  state: `not_row_1_friend` is true when a friend piece is on any square of
  rows 2 and 3. To ask the opposite of a group, use its right branch.
- `<state>` is one of `empty` (`t` = 0), `enemy` (`t` = 1) or `friend` (`t` = 2).
- `k` is the square number 1..9, the same numbering as the labels
  `square_1`..`square_9` (so square `k` is board position `k - 1`).

Examples:

| Group | Indices | Meaning |
|-------|---------|---------|
| `row_1_empty` | `[0, 3, 6]` | some square in the top row is empty |
| `col_2_friend` | `[5, 14, 23]` | the player has a piece somewhere in the middle column |
| `diag_2_enemy` | `[7, 13, 19]` | the opponent has a piece somewhere on the anti-diagonal |
| `not_row_1_friend` | `[11, 14, 17, 20, 23, 26]` | the player has a piece somewhere in rows 2 and 3 |
| `diag_1_not_col_1_empty` | `[0, 3, 6, 12, 15, 21, 24]` | some square of the main diagonal or of columns 2 and 3 is empty |
| `sq_5_empty` | `[12]` | the centre is empty |
| `sq_1_friend` | `[2]` | the player holds the top-left corner |

All groups are listed in a fixed order, as 25 sets of squares times the three
states (`empty`, `enemy`, `friend`): the 8 lines (`row_1`, `row_2`, `row_3`,
`col_1`, `col_2`, `col_3`, `diag_1`, `diag_2`), then `not_row_1`..`not_row_3`,
`not_col_1`..`not_col_3`, `diag_1_not_col_1`, `diag_2_not_row_1`, then
`sq_1`..`sq_9`. Every group's
indices are sorted ascending, without repeats and inside 0..26; group names are
unique, and no group name equals a key of `y`, so `x` and `y` share no keys.
Haunt checks these rules before it writes the schema and stops with an error
if one is broken.

**Why a group never holds all three states of a square.** Earlier versions of
the schema had groups such as `row_1` or `not_row_1` (the "not" groups are back,
but now one per state) that listed the empty,
enemy **and** friend index of every square they covered. A sample contains
exactly one of `3s`, `3s+1`, `3s+2` for every square `s`, so every sample
overlapped every such group. Nothing was ever routed right, no split separated
any samples, and the learner found no valid split (all scores were 0). A group
is only useful when some samples overlap it and others do not, so each group
is tied to a single state. The smoke test checks this on a generated dataset
(see [Test](#test)).

`y` is different on purpose: each `y` entry (`square_1`..`square_9`) lists all
three indices of its square, because it names the move, it is not a test on
the board.

**Reading large ids.** `goal_id` can be larger than 2^53, which is the largest
range in which a double-precision number (what many JSON libraries use for
every number, for example JavaScript's `JSON.parse`) represents every integer
exactly. Haunt writes all digits exactly; a program that reads the schema
should parse `goal_id` as a 64-bit integer (or as a string of digits) to avoid
rounding.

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
| `1` | Error (bad command line, bad input file including a missing or invalid `goal_id`, files that cannot be written) |
| `2` | `max_games` was reached before `num_samples` samples were collected. Whatever was collected is still written |

## Relationship to PhantomX

The samples file is meant to be used with **PhantomX-learner in offline
mode**, with the schema file describing the attributes and carrying the
`goal_id`. The schema is constant for a given `goal_id`, so you only need to
generate it once per goal; later runs with the **same** `goal_id` can omit
`schema_file` (or set it to `null`) and keep using the schema you already have.
If you change `goal_id`, generate a new schema so that it carries the new id.
(`goal_id` must still be present in the input file of every run.)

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
- **`missing required field "goal_id"`**: add `"goal_id": <whole number>` to the
  input file. It is mandatory, also when no schema file is written.
- **`"goal_id" must be a whole number ...`**: write it as plain digits, for
  example `"goal_id": 42`, without quotes, a sign, a decimal point or an
  exponent, and no larger than 18446744073709551615.
- **Exit code 2**: raise `max_games`, or lower `certainty_threshold`, so enough
  samples can be collected.
