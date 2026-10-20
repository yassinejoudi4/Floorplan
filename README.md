# Floorplan

A C11 floorplanning solver that searches for the minimum-area placement of
cells on a 64-by-64 board. This student version includes a sequential reference
implementation, a second implementation for students to parallelize with
OpenMP, and an optional SDL3 graphical view.

The OpenMP directives have been removed from the starter code. Both solver
modes initially execute sequentially; the exercise is to parallelize the
`parallel` mode while keeping the `sequential` mode as a correctness and
performance baseline.

## Project overview

- `floorplan.c`: input parsing, command-line options, placement search, solver
  implementations, timing, result checking, and terminal board output.
- `floorplan.h`: shared types, declarations, and constants, including the board
  size (`SIZE`, currently 64) and diagnostic output switch (`VERBOSE`).
- `visualization.c` and `visualization.h`: optional graphical view and solver
  snapshot interface.
- `CMakeLists.txt`: builds the `floorplan` executable with OpenMP and optional SDL3.
- `inputs/input.5`, `inputs/input.15`, and `inputs/input.20`: sample problems
  with expected minimum areas.

Input files contain the cell count, each cell's alternative dimensions and
left/above/next relationships, followed by the expected minimum area. Cell 0
is a sentinel. The program prints the minimum area, result check, selected
implementation, computation time, and a character representation of the board.
A failed result check produces a nonzero exit status.

## Build and run

Requirements:

- CMake 3.10 or newer.
- A C11 compiler with OpenMP support. The build requires OpenMP even before
  parallelization and when running the sequential implementation; solver timing
  uses `omp_get_wtime()`.
- For graphics only: the SDL3 development package or SDK, version 3.2 or newer.
  SDL2 is not sufficient. SDL_ttf and external fonts are not needed.

### Install dependencies on Ubuntu / Debian (including Windows WSL)

These instructions also apply inside an Ubuntu or Debian distribution running
on Windows WSL. Run them in the Linux terminal, not in PowerShell.

Install CMake and the GCC build tools (including OpenMP support):

```sh
sudo apt update
sudo apt install build-essential cmake
```

For graphical mode, install SDL3 development files if your distribution's
repositories provide version 3.2 or newer:

```sh
sudo apt install libsdl3-dev
```

Package availability depends on the distribution release; for example,
[Debian 13](https://packages.debian.org/trixie/libsdl3-dev) and
[Ubuntu 26.04](https://packages.ubuntu.com/resolute/libsdl3-dev) provide SDL3.

### Install dependencies on macOS (Homebrew)

If it is not already present, install [Homebrew](https://brew.sh/) using its official instructions, including
its shell setup steps. Then install [CMake](https://formulae.brew.sh/formula/cmake),
[LLVM](https://formulae.brew.sh/formula/llvm), and the
[OpenMP runtime](https://formulae.brew.sh/formula/libomp):

```sh
brew install cmake llvm libomp
```

For graphical mode, also install [SDL3](https://formulae.brew.sh/formula/sdl3):

```sh
brew install sdl3
```

Use Homebrew's LLVM compiler and explicitly supply the OpenMP paths when
configuring the project. From the repository root:

```sh
cmake -S . -B build_visualization -DFLOORPLAN_GRAPHICS=ON \
  -DCMAKE_C_COMPILER="$(brew --prefix llvm)/bin/clang" \
  -DCMAKE_PREFIX_PATH="$(brew --prefix)" \
  -DOpenMP_C_FLAGS="-fopenmp -I$(brew --prefix libomp)/include" \
  -DOpenMP_C_LIB_NAMES=omp \
  -DOpenMP_omp_LIBRARY="$(brew --prefix libomp)/lib/libomp.dylib"
cmake --build build_visualization
```

For a build without graphics, use `-B build -DFLOORPLAN_GRAPHICS=OFF` with the
same compiler and OpenMP arguments; SDL3 is then unnecessary. Use a new build
directory if an existing one was configured with a different compiler. The
`brew --prefix` commands locate Homebrew packages on both Apple Silicon and
Intel Macs. After building, use the run commands below.

### Build the project

Run the following commands from the repository root. The build configuration
uses C11 and `-O3`. The examples use POSIX shell syntax for environment variables.
On macOS, use the configure commands above to select the compiler and OpenMP.

#### Without graphics

Graphics support is disabled by default and SDL3 is not required:

```sh
cmake -S . -B build -DFLOORPLAN_GRAPHICS=OFF
cmake --build build
./build/floorplan -i inputs/input.5 -m sequential
OMP_NUM_THREADS=4 ./build/floorplan -i inputs/input.5 -m parallel
```

#### With SDL3 graphics

Install SDL3 development files through your platform's package manager or an
SDL3 SDK. The installation must provide `SDL3Config.cmake` and the
`SDL3::SDL3` imported target. CMake does not download dependencies automatically.

```sh
cmake -S . -B build -DFLOORPLAN_GRAPHICS=ON
cmake --build build
./build/floorplan -i inputs/input.5 -m sequential -g
OMP_NUM_THREADS=4 ./build/floorplan -i inputs/input.5 -m parallel -g
```

For SDL3 installed outside CMake's standard search locations, add
`-DCMAKE_PREFIX_PATH=/path/to/sdl3/prefix` to the configure command, or set
`SDL3_DIR` to the directory containing `SDL3Config.cmake`.

A graphics-enabled build only opens a window when `-g` is supplied. Without
it, no SDL subsystem is initialized and no display server is needed. If linked
against shared SDL3, the SDL3 runtime library must still be available.

## Command-line options

```text
floorplan -i FILE [-m NAME] [-g | -b]
floorplan -h
```

| Option | Description |
| --- | --- |
| `-i FILE` | Input problem file; required unless showing help. |
| `-m NAME` | Solver implementation; defaults to `sequential`. See the modes below. |
| `-g` | Open the graphical view. Requires a build configured with `-DFLOORPLAN_GRAPHICS=ON`; takes no argument. |
| `-b` | Benchmark mode: output one CSV record without a header or visualization; mutually exclusive with `-g`. |
| `-h` | Print help and exit. |

Available solver modes:

| Mode | Implementation |
| --- | --- |
| `sequential` | Sequential reference implementation. |
| `parallel` | Student implementation to parallelize; initially runs sequentially. |

Use the `OMP_NUM_THREADS` environment variable to select the OpenMP thread
count after adding parallelism, for example `OMP_NUM_THREADS=4`. Setting this
variable alone does not parallelize the starter code. Unknown or incomplete
options, unknown solver modes, and missing input are errors. A build without
graphics support rejects `-g` and prints rebuild instructions.

## Benchmark mode

Use `-b` to suppress progress messages, diagnostic output, and the ASCII board.
It cannot be combined with `-g`, and does not initialize graphical visualization.

```sh
OMP_NUM_THREADS=4 ./build/floorplan -i inputs/input.5 -m parallel -b
```

Standard output contains only one CSV record, without a header, in this order:
thread count, input filename (the `-i` argument), number of cells, minimal area,
result check (`success` or `failure`), implementation, computation time in seconds.
For example (time varies):

```text
4,inputs/input.5,5,216,success,parallel,0.012345
```

The thread count is the actual OpenMP solver team size, which runtime limits
may reduce from `OMP_NUM_THREADS`; sequential runs always report `1`. Filenames
containing commas, quotes, or line breaks are CSV-quoted, with embedded quotes
doubled. A failed result check still emits a CSV record and exits unsuccessfully.
Invalid arguments or unreadable inputs report errors on standard error and
produce no CSV record. Computation time measures the solver, excluding input
parsing and result output.

## Graphical mode

The window initially shows an empty board and a catalogue of cells with their
alternative shapes. During computation it displays the latest best complete
placement, its area, and its footprint. The status changes from ready to solving
and then complete, with the computation time shown on completion.

- **Space or Enter:** start computation.
- **Mouse wheel, Up/Down, or Page Up/Page Down:** scroll the cell catalogue.
- **Click a cell row:** cycle through its shape previews. This does not change
  the solver input.
- **Escape or close the window:** close the view.

The window can be resized. The final placement remains visible until the view
is closed; terminal results are printed afterward. Closing before starting
runs the solver without the window. Closing during computation lets the solver
finish normally; it does not cancel the search.

**For benchmarking, use `-b`.** Timing excludes the initial pause and final
viewing time, but snapshot copying, synchronization, and rendering still add
overhead during graphical runs. Use `-DFLOORPLAN_GRAPHICS=OFF` to remove the
visualization hooks entirely.

## Validation

There is no automated test target. After building, run both implementations on
the small fixture. Repeat these checks after adding OpenMP directives; testing
with one and four threads helps check correctness at different thread counts:

```sh
for threads in 1 4; do
  for mode in sequential parallel; do
    OMP_NUM_THREADS="$threads" ./build/floorplan -i inputs/input.5 -m "$mode" || exit 1
  done
done
```

Every run should exit successfully and report:

```text
Minimal area     = 216
Result check     = success
```
