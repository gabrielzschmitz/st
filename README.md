# st

<img align="right" width="192px" src="./st.svg" alt="st Logo">

<a href="./LICENSE"><img src="https://img.shields.io/badge/license-MIT-green" alt="License"></a>
<a href="https://www.buymeacoffee.com/gabrielzschmitz" target="_blank"><img src="https://www.buymeacoffee.com/assets/img/custom_images/orange_img.png" alt="Buy Me A Coffee" style="height: 20px !important;width: 87px;" ></a>
<a href="https://github.com/gabrielzschmitz/st"><img src="https://img.shields.io/github/stars/gabrielzschmitz/st?style=social" alt="Give me a Star"></a>

st (simple terminal) is a lightweight and minimalist terminal emulator
developed by the suckless community. This package provides a custom build
maintained by [gabrielzschmitz](https://github.com/gabrielzschmitz), with
modifications and configuration tailored to personal preferences.

---

## Features

- Minimal and lightweight terminal emulator
- Fast startup and low memory footprint
- Scrollback and mouse support
- True color and 24-bit color support
- Custom cursor behavior and colors
- Clipboard integration and drag-and-drop support
- Xresources support for dynamic configuration
- Nix flake, Nix package, and development shell included

---

## Build & Install

<details open>
<summary><b>With Make</b></summary>

```sh
cd src/
make
sudo make install
```

Build GL support with `make -C src ST_WITH_GL=1`. Run `make -C src check` to
build both renderer variants and run Xvfb capture validation on each.

</details>

<details>
<summary><b>With Nix flakes</b></summary>

Build the package and enter the development shell:

```sh
nix build
nix develop
```

Build the GL variant with `nix build .#st-gl`. The `default` and `st` outputs
stay Xft.

**Install on NixOS**

Add the flake input:

```nix
inputs.st.url = "github:gabrielzschmitz/st";
```

Add the package to your NixOS configuration:

```nix
environment.systemPackages = [
  inputs.st.packages.${pkgs.system}.default
];
```

Rebuild:

```sh
sudo nixos-rebuild switch --flake .#nixos
```

</details>

## Renderer selection

`ST_RENDERER` selects the drawing backend. The default is `xft`. Build with
`ST_WITH_GL=1` to enable the `gl` value. GL mode creates a GLX context and
draws text as textured glyph quads. Kitty images draw as textured quads. An
unknown value prints an error and exits before the window opens.

```sh
ST_RENDERER=xft st
make -C src ST_WITH_GL=1
ST_RENDERER=gl src/st
```

Xft remains the default. Step 8 found no repeatable GL improvement on software
or hardware GL, so `gl` stays opt-in. See
[Step 8 results](#step-8-results-xvfb).

In GL builds, `ST_RENDERER=auto` tries GL first. If GLX setup fails, st reports
the missing GLX piece and continues with Xft. `ST_RENDERER=gl` makes GL
mandatory; setup failure exits with the same reason.

Set `ST_VSYNC=1` to request vsync from the GL renderer. st uses
`GLX_EXT_swap_control` or `GLX_MESA_swap_control`. When swap control is
available, st presents with `glXSwapBuffers` and waits for the previous swap
to complete before starting another frame. If the swap is still pending, st
returns to `pselect` instead of spinning. If neither extension is available, st
logs once and continues unsynced.

### GL requirements and limits

GL mode requires OpenGL 2.1 with GLSL 1.20 shaders and GLX 1.3 FBConfigs. It
uses a double-buffered GLX visual. `GL_ARB_sync` enables swap pacing with
`ST_VSYNC=1`. `GLX_EXT_swap_control` or `GLX_MESA_swap_control` sets the swap
interval. `GLX_MESA_copy_sub_buffer` is optional.

`ST_RENDERER=auto` falls back to Xft when GLX setup fails. `ST_RENDERER=gl`
exits instead. Inside GL mode, glyph atlas or shader failures fall back to Xft
text for affected frames. Image texture upload, allocation, or shader failures
skip only the affected image.

Known limits:

- Xvfb and Mesa llvmpipe are software GL and much slower than Xft.
- Xvfb has no GLX swap-control extension. `ST_VSYNC=1` cannot be tested there.
- `present_ms` is an `XSync` round trip. It does not prove compositor present.
- Rapid resize under opt-in `resize` and `mixed` workloads hits a pre-existing
  XShm race. Default workloads are unaffected.

## Renderer benchmarks

Build `st`, then run repeatable terminal-output benchmarks:

```sh
make -C src benchmark
```

The benchmark uses current `DISPLAY`. Run on an isolated virtual X server with
`make -C src benchmark-xvfb`. Xvfb measures software rendering; use a real
display to compare GPU-backed renderers.

Workloads cover sustained output, repeated full-screen redraws, scrollback,
Kitty image upload/display, resize events, and a mix of text, full redraws,
Kitty images, and resizes. The `resize` and `mixed` workloads are opt-in and
need the `xcapture` helper for window resizing:

```sh
python3 benchmarks/benchmark.py --st src/st --xvfb \
  --capture benchmarks/xcapture --workloads resize mixed
```

Each trial records output-generation throughput,
child CPU time, terminal-process lifetime, and frame trace percentiles:
`draw_ms` is renderer work from draw start to frame flush, and `submit_ms` is
trigger-to-flush latency. These are client-side measurements; they do not prove
that the X server or compositor presented a frame.

With `--capture`, the benchmark draws a colored test pattern, captures the
window through the small `benchmarks/xcapture` X11 helper, and fails trials
whose image looks blank. Xvfb is useful for repeatability and correctness.
Compare GPU performance on a actual display. Results go to
`benchmark-results.json`. See `python3 benchmarks/benchmark.py --help` for
options.

### Recording a baseline on the target machine

Use a real display for GPU comparisons. Xvfb only measures software rendering.

1. Pin the display refresh rate. Disable adaptive sync and any automatic
   refresh switching for the duration of the run.
2. Disable compositor effects that add latency, such as animations, blur, and
   unredirect heuristics. Record whether the compositor was active.
3. Keep resolution, font, font size, terminal geometry, and `st` build fixed.
   Rebuild from the commit being measured.
4. Run each workload several times with the repeatability check:

   ```sh
   python3 benchmarks/benchmark.py --repeat-check 5 --tolerance 10 \
     --workloads stream redraw scroll --output baseline.json
   ```

   The check reports relative spread `(max-min)/median` for generation
   throughput and `draw_ms_p95`, and exits non-zero when the spread exceeds the
   tolerance.

5. Record the `system`, `machine`, and `display` fields from the JSON with the
   results. They identify the kernel, platform, and X display used for the run.
6. Repeat the whole procedure in a separate session. The exit criterion is two
   independent runs that agree within the chosen tolerance.

Frame tracing reports `draw_ms`, `submit_ms`, and `present_ms`. `present_ms`
covers a benchmark-only `XSync` round trip, which shows when the server has
processed the flush. It still does not prove that a compositor presented the
frame, so compare medians under identical conditions.

### Step 8 results (Xvfb)

Two paired Xvfb comparison sessions ran on the same host with harness commit
`830d23e`. Renderer code was unchanged from `bea7040`. All 60 trials passed
capture validation. `atlas_evictions` was `0` in every trial.

Environment:

- CPU: Intel Core Ultra 9 275HX, 24 logical CPUs, 800-5400 MHz, microcode
  `0x122`.
- Kernel: `Linux-7.3.5-x86_64-with-glibc2.44`; machine: `x86_64`.
- Display: isolated Xvfb `:90`, 1280x800x24, no compositor. The recorded
  `--refresh-hz 60` is metadata only; Xvfb has no real refresh control or GLX
  swap-control extension.
- GLX: Mesa 26.3.1, llvmpipe (LLVM 21.1.8, 256 bits), direct rendering yes,
  accelerated no. GL is software-rendered here.
- Build: `make -C src ST_WITH_GL=1` with the default `-O1` flags.
  `ST_VSYNC` was unset, and the harness set `ST_RENDERER` per trial.

```sh
make -C src clean
make -C src ST_WITH_GL=1
make -C src ST_WITH_GL=1 ../benchmarks/xcapture
python3 benchmarks/benchmark.py --st src/st --xvfb \
  --capture benchmarks/xcapture --renderers xft,gl \
  --workloads stream redraw scroll --repetitions 5 \
  --refresh-hz 60 --compositor none \
  --output benchmark-results-paired.json
```

`draw p95` and `submit p95` are trial medians. Paired columns are GL relative
to Xft from `paired_differences`. Positive timings mean GL was slower.

| Session | Workload | Xft MiB/s | GL MiB/s | Xft draw p95 | GL draw p95 | Paired throughput | Paired draw p95 | Paired submit p95 |
| ---: | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 1 | stream | 45.82 | 39.89 | 0.89 ms | 8.06 ms | -13.0% | +808.1% | +11.0% |
| 1 | redraw | 41.74 | 43.99 | 0.78 ms | 8.31 ms | +5.4% | +960.2% | -0.1% |
| 1 | scroll | 29.02 | 52.04 | 1.36 ms | 8.53 ms | +79.3% | +525.3% | +101.8% |
| 2 | stream | 45.63 | 42.60 | 0.98 ms | 8.79 ms | -6.6% | +795.1% | +9.0% |
| 2 | redraw | 36.63 | 38.82 | 0.80 ms | 8.53 ms | +6.0% | +963.5% | +0.3% |
| 2 | scroll | 37.43 | 40.69 | 1.69 ms | 7.88 ms | +8.7% | +367.6% | +102.7% |

Session-to-session draw p95 spread was 2.6-8.7% for GL. Xft scroll draw p95
differed by 21.1%, and generation throughput differed by up to 25.3%, so
throughput deltas are not treated as decisive. The draw-p95 direction is
repeatable: GL is much slower than Xft on this software renderer in both
sessions. Submit p95 improves only on `redraw`; it regresses on `stream` and
`scroll`.

### Real display results

Two paired sessions ran with harness commit `029e5f1` at 2560x1600 and 240 Hz.
Those trials predate the capture-pattern fix. The old sparse `#` pattern gave
`dominant_ratio 0.963870` against the `0.95` limit, so `render_valid` is absent
even with `--settle-ms 1000`. Frame traces and paired metrics are complete. All
`atlas_evictions` were `0`.

Environment:

- Display: `:0`, `eDP-1-1`, 2560x1600 at `240.00 Hz`, compositor `inactive`.
- GLX: NVIDIA GeForce RTX 5070 Ti Laptop GPU, driver `595.112.07`, OpenGL
  `4.6.0`, dedicated video memory 12227 MB.
- `ST_VSYNC=1`; harness set `ST_RENDERER` per trial. Build used `ST_WITH_GL=1`
  with default `-O1` flags.

```sh
nix shell nixpkgs#xorg.xrandr -c xrandr \
  --output eDP-1-1 --mode 2560x1600 --rate 240 --scale 1x1
nix develop -c env ST_VSYNC=1 python3 benchmarks/benchmark.py \
  --st src/st --renderers xft,gl --workloads stream redraw scroll \
  --repeat-check 7 --tolerance 10 \
  --refresh-hz 240 --compositor inactive \
  --output /tmp/opencode/real-session-1.json
```

Session 2 used the same command from a fresh terminal and wrote
`/tmp/opencode/real-session-2.json`.

`draw p95`, `submit p95`, and `present p95` are trial medians. Paired columns
are GL relative to Xft. Positive timings mean GL was slower. Positive
throughput means GL generated more bytes per second.

| Session | Workload | Xft draw p95 | GL draw p95 | Paired throughput | Paired draw p95 | Paired submit p95 | Paired present p95 | Paired CPU |
| ---: | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 1 | stream | 2.63 ms | 4.73 ms | +3.1% | +79.9% | +6.8% | -5.4% | +7.3% |
| 1 | redraw | 2.63 ms | 3.67 ms | +9.5% | +39.7% | -1.0% | -1.5% | +40.7% |
| 1 | scroll | 4.45 ms | 6.27 ms | +8.9% | +41.0% | +28.3% | +14.6% | +63.3% |
| 2 | stream | 1.56 ms | 3.63 ms | -2.1% | +132.7% | +7.0% | -2.5% | +7.0% |
| 2 | redraw | 1.46 ms | 2.61 ms | -0.4% | +79.1% | +6.7% | -6.3% | +44.9% |
| 2 | scroll | 2.77 ms | 5.50 ms | -2.8% | +98.3% | +39.0% | +12.4% | +64.8% |

GL draw p95 was slower in every workload and session. Paired draw deltas were
`+39.7%` to `+132.7%`, with 0 or 1 better trial out of 7. Throughput changed
sign between sessions: session 1 was `+3.1%` to `+9.5%`, while session 2 was
`-2.8%` to `-0.4%`. Submit p95 regressed on `stream` and `scroll`. Present p95
improved only on `stream` and `redraw`, but `present_ms` is an `XSync` round
trip and does not prove compositor present. CPU use rose 7% on `stream` and
40-65% on `redraw` and `scroll`.

Every repeat check exceeded 10% tolerance in both sessions. Session-to-session
draw p95 spread was 26-57%, so absolute timings are unstable. The direction is
still clear: Xft draws faster with much less CPU on this hardware.

### Capture validation fix

The sparse `#` pattern left almost every pixel at the background color on the
real display. `xcapture` treats a dominant color above `0.95` as a blank frame.
The harness now writes full-width ANSI background rows. The dominant ratio fell
to about `0.10` with 10-11 distinct colors. The validation threshold was not
changed.

After the fix, `make -C src benchmark-xvfb` passed with all 15 trials
`render valid`. Median draw p95 was `0.70 ms` on `stream`, `0.43 ms` on
`redraw`, and `0.94 ms` on `scroll`. A real-display smoke run passed all 12
trials `render valid`:

```sh
nix develop -c env DISPLAY=:0 ST_VSYNC=1 python3 benchmarks/benchmark.py \
  --st src/st --capture benchmarks/xcapture --renderers xft,gl \
  --workloads stream redraw scroll --repetitions 2 \
  --refresh-hz 240 --compositor inactive \
  --output /tmp/opencode/capture-fix-real-smoke.json
```

The original paired sessions above were not rerun, so their JSON files still
lack `render_valid`.

Profiling and tuning:

- `perf` was not in `nix develop`. A `nix shell nixpkgs#perf` run still failed
  because `kernel.perf_event_paranoid=2`; no sysctl change was made.
- Massif profiling of GL `stream` showed Mesa llvmpipe allocations dominating
  the final heap. The largest st-side steady growth was `gl_row_set` at
  `655,360 B`. No explicit per-frame `malloc` was visible in the st GL path, so
  no allocation-removal change was committed.
- Raising the initial row capacity from `512` to `4096` floats changed redraw
  draw p95 from `8.23 ms` to `8.02 ms`, but submit p95 rose from `32.21 ms` to
  `33.66 ms` and generation fell from `40.62 MiB/s` to `37.15 MiB/s`. It was
  reverted.
- Raising `gl_vbo_dynamic_reserve` from `4096` to `131072` floats made stream
  submit p95 worse in all seven paired trials and raised redraw draw p95 from
  `8.23 ms` to `8.84 ms`. It was reverted.
- All recorded `atlas_evictions` were `0`, so atlas dimensions were left
  unchanged.

Final decision: Xft remains the default. Xvfb and real GPU results both show
slower GL draw time and higher CPU use. Real throughput gains are not
repeatable, and present-time gains are limited. No tuning is justified; all
recorded `atlas_evictions` were `0`, and both measured tuning experiments
regressed. The real-display capture failure was a test-pattern artifact and is
fixed; the fixed pattern passes Xvfb and real-display validation. Step 8 exit
criterion is not met. The unchanged default path passes
`make -C src benchmark-xvfb` with all trials `render valid`; median draw p95 was
`0.70 ms` on `stream`, `0.43 ms` on `redraw`, and `0.94 ms` on `scroll`.

<details>
<summary><b>With Nix (`default.nix`)</b></summary>

Build the package:

```sh
nix-build -A st
```

**Install on NixOS**

```nix
environment.systemPackages = [
  (pkgs.callPackage /path/to/st/default.nix {})
];
```

Replace `/path/to/st` with the path to your local clone, then rebuild:

```sh
sudo nixos-rebuild switch
```

</details>

---

## Patches

This build includes the following patches:

- [anygeometry](https://st.suckless.org/patches/anygeometry/)
- [blinking cursor](https://st.suckless.org/patches/blinking_cursor/)
- [bold is not bright](https://st.suckless.org/patches/bold-is-not-bright/)
- [clipboard](https://st.suckless.org/patches/clipboard/)
- [desktop entry](https://st.suckless.org/patches/desktopentry/)
- [drag and drop](https://st.suckless.org/patches/drag-n-drop/)
- [dynamic cursor color](https://st.suckless.org/patches/dynamic-cursor-color/)
- [scrollback and mouse support for alternate screens](https://st.suckless.org/patches/scrollback/)
- [swap mouse buttons](https://st.suckless.org/patches/swapmouse/)
- [unfocused cursor](https://st.suckless.org/patches/unfocused_cursor/)
- [Xresources signal reloading](https://st.suckless.org/patches/xresources-with-reload-signal/)

All patch files are available in [`src/patches/`](./src/patches/).

---

## Configuration

The terminal can be customized through `src/config.def.h` and `src/config.mk`.

After changing the configuration, rebuild the terminal:

```sh
cd src/
make clean
make
```

### Xresources (`xrdb`)

The Xresources patch allows supported terminal settings to be configured
through Xresources instead of hardcoding them in `config.def.h`.

Add your preferred settings to `~/.Xresources`, for example:

```xresources
! Terminal options
st.font:        SFMono Nerd Font:antialias=true:autohint=true:pixelsize=20
st.borderpx:    0
st.alpha:       1.0

! Terminal colors
*background: #14171c
*foreground: #abb2bf

! Black + DarkGrey
*color0:  #181b21
*color8:  #5c6370

! DarkRed + Red
*color1:  #be5046
*color9:  #e06c75

! DarkGreen + Green
*color2:  #81ae5f
*color10: #98c379

! DarkYellow + Yellow
*color3:  #d19a66
*color11: #e5c07b

! DarkBlue + Blue
*color4:  #4889be
*color12: #61afef

! DarkMagenta + Magenta
*color5:  #7560d3
*color13: #8677cf

! DarkCyan + Cyan
*color6:  #49919a
*color14: #56b6c2

! LightGrey + White
*color7:  #abb2bf
*color15: #b8bfe5
```

Load the settings with `xrdb`:

```sh
xrdb -merge ~/.Xresources
```

---

## License

This project is licensed under the MIT License. See the [LICENSE](./LICENSE)
file for details.
