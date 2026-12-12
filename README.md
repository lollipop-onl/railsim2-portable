# railsim2-portable

Cross-platform port of [RailSim2](https://github.com/aizentranza/railsim2) (LGPL 2.1) -- a railway layout simulator originally for Windows / DirectX 8.

This repository tracks the portable build. Upstream is frozen, so what the port preserves is the game's observable behavior rather than upstream's text: platform code is replaced behind the UDX / DirectX-compatible layer in `lib/` and the compile stubs in `port/stub/`, and the on-disk formats are pinned by `check` tests.

## Credit

RailSim II was created by **Intaanetto Teiryuujo** (インターネット停留所).

- Copyright (C) 2003-2013 Intaanetto Teiryuujo
- Upstream: [aizentranza/railsim2](https://github.com/aizentranza/railsim2)
- License: GNU LGPL 2.1 (see [`LICENSE`](LICENSE) and [`NOTICE`](NOTICE))

This fork exists to run that work on additional platforms. It is not an official release from the original author.

## Run the native game

Use a desktop session with OpenGL 3.3 or newer. The runtime loads the bundled
Japanese or English edition, including its sample layout, plugins and sounds.

On macOS, install the Xcode command line tools and Homebrew, then run

```bash
brew bundle --file Brewfile
./scripts/play.sh
```

On Ubuntu 24.04 with a recent CMake, install the compiler and libraries and run

```bash
sudo apt-get install clang cmake ninja-build libsdl2-dev libgl-dev libpng-dev libfreetype-dev libopenal-dev fonts-noto-cjk
./scripts/play.sh
```

Use `./scripts/play.sh en` for English. Add `-win` to start in a resizable
window, for example `./scripts/play.sh -win` or `./scripts/play.sh en -win`.
Otherwise the game follows the fullscreen setting, enabled by default.
The launcher builds the native binary,
then copies the selected edition once. Changes to layouts, settings and plugins
stay in the per-user directory across builds.

| System | Default data directory |
|---|---|
| macOS | `~/Library/Application Support/railsim2-portable/<jp or en>/RailSim2` |
| Linux | `$XDG_DATA_HOME/railsim2-portable/<jp or en>/RailSim2` or `~/.local/share/railsim2-portable/<jp or en>/RailSim2` |

Set `RS2_DATA_DIR` to an existing writable RailSim2 data directory to use your
own content. The game saves settings there on exit. Use `RS2_FONT_PATH` to
select a TrueType or OpenType font with Japanese glyphs. Sound is optional.

To add a plugin, close the game and copy the contents of the plugin's
`RailSim2` folder into the data directory for the edition you play. Merge
category folders such as `Train/`, `Station/` and `Struct/` and keep each
plugin's subfolder intact. Put any included `.rs2` files in `Layout/`.
Restart the game to refresh the lists.

## Playing and recording

On macOS either Command key (⌘) also works as Ctrl in the game. The original
Ctrl keys still work. Some keyboards require Fn for the function keys.

| Action | Control |
|---|---|
| Adjust the selected train's target speed in train view | Left / Right |
| Reverse the target speed | Backspace |
| Pause or select a simulation speed | Ctrl + 0 through 4 |
| Undo / redo a layout edit | Ctrl + Z / Ctrl + Y |
| Toggle shadows | Ctrl + S |
| Save a layout | Open the file panel and choose Save As or Overwrite |
| Switch camera display modes | F11, or Shift + F11 to cycle backwards |
| Take a BMP screenshot | F12 |
| Start / stop recording | Ctrl + F12 / Ctrl + Shift + F12 |

By default recording skips paused frames and only captures the clean photo
view. From normal view use Shift + F11 to reach it. The video panel lets
you change both options and choose a BMP sequence or silent, uncompressed
30 fps AVI. Check free disk space before long recordings. Layouts, screenshots
and video go into `Layout/`, `Picture/` and `Video/` under the data directory.
Japanese names must be representable in CP932. Copy, cut and paste work in
text fields using the system clipboard.

## What works

The macOS and Linux runtime uses SDL2 for the window and input, OpenGL for
the Direct3D 8 drawing calls, FreeType for the interface and OpenAL for WAV
effects. One test builds a 600 m track on an empty layout and runs a two-car
train. Another starts the sample, checks all five train groups, edits track
speed limits and a train name, undoes and redoes the changes, then saves and
opens the result in a fresh process. A separate test preserves the original
sample byte for byte.

The native port is experimental. DirectPlay multiplayer and DirectMusic
playback remain unavailable. Rendering and third-party plugin
compatibility can still differ from the Windows version. The original Windows
build remains the reference. There is no WebAssembly build.

## Verify

```bash
mise install              # cmake, ninja, ccache from .mise.toml
./scripts/check.sh        # headless tests, no window or sound libraries needed
cmake --preset runtime
cmake --build --preset runtime
ctest --preset runtime
cmake --build --preset runtime --target sample_gl  # requires a display
cmake --build --preset runtime --target rs2_capture_gl_smoke
```

The GL checks write the station and train views to
`build/runtime/sample_gl/{sample,train}.png` and exercise recording in
`build/runtime/capture/`. The sample tests work on
disposable copies of the distribution. See [the development guide](docs/porting/dev-env.md)
for platform dependencies and diagnostics.

## Upstream remote

```bash
git remote add upstream https://github.com/aizentranza/railsim2.git
git fetch upstream
```

`upstream` is for attribution and historical comparison only. It receives no further commits, so there are no upstream changes to take. Lineage and the port strategies that stand in for a follow policy: [docs/porting/upstream.md](docs/porting/upstream.md).

## License and modification notice (LGPL 2.1 section 2)

This project is a modified LGPL 2.1 work based on RailSim2.

- Full license text: [`LICENSE`](LICENSE)
- Copyright and change notices with dates: [`NOTICE`](NOTICE)
- Git history remains the detailed record of each edit

Game sources are edited when the edit is mechanical, or when a `check` test covers the behavior it changes; everything else goes behind a `lib/` / `port/` seam (the rule and its reasons: Hard constraint 1 in [`AGENTS.md`](AGENTS.md)). Mechanical edits that have shipped include path separators, encoding-safe debug strings, a Clang-friendly declaration, a header renamed to the case its includers spell, `const` on an `operator<`, `(float)` casts on narrowing initializers, and an MSVC-only array-new respelled in standard form. Some larger edits shipped with a test in the same PR -- `lib/input.cpp` lost its DirectInput poll (`+42 / -372`) alongside `rs2_input_self_test`, and `lib/wave.cpp` lost `mmio*` alongside `rs2_wave_load_self_test` -- but not all of them: `lib/main.cpp`'s `timeGetTime` -> `std::chrono::steady_clock` swap, `lib/mutex.h`'s single-instance lock turned into a no-op, and `SystemCover.cpp`'s dialog routing are examples that shipped without one. What is held fixed is behavior, not text: `rs2_roundtrip` keeps `Sample.rs2` byte-identical through Load/Save, and the float, MD5, `.x`, `.wav`, path and charset self-tests pin the rest. New port scaffolding lives under `port/`, `scripts/`, and CMake.

## Development

See [docs/porting/dev-env.md](docs/porting/dev-env.md) for presets, the compile firewall, and CI notes.

## Tracking

Work is organized with GitHub Milestones and Issues: https://github.com/lollipop-onl/railsim2-portable/milestones

Agents may start **only** issues labeled `agent-ready`, one PR each. Protocol: [`AGENTS.md`](AGENTS.md).
