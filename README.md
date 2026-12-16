# Xash3D FWGS (PSP)

PlayStation Portable (PSP) port of the Xash3D FWGS engine, built around the PSP hardware renderer (`ref_gu`), PRX module loading (`EBOOT.PBP` + `xash.prx`), and Half-Life (`valve/`) game compatibility.

## Features

* **Hardware GU Rendering (`ref_gu`):** Native PSP 480x272 rendering with P5RAM-backed temporary texture staging.
* **Fixed PSP Controls:** Dedicated single-stick movement/look mapping, fixed gameplay button bindings (`PSP_HandleButton` / `Key_EventFixed`), mouselook toggle with smooth pitch return, and power suspend/resume input reset.
* **Bounded Single-Stick Auto-Targeting (`cl_psp_autoaim`):** Optional cone/range/line-of-sight aim assist with bounded angular slew rates and manual stick priority.
* **PSP I/O & Power Lifecycle Optimization:** `FSH` directory caching with `P5Ram_PowerCallback` suspend/resume hooks (`FSH_OnPowerSuspend` / `FSH_OnPowerResume`) and tuned PSP file buffering.
* **Monotonic 40 FPS Pacing:** Microsecond sleep pacing (`Platform_WaitUsec`) targeting smooth frame delivery with optional `psp_perf_log` telemetry.
* **EBOOT Artwork Packing:** Automatically generates PSP XMB `ICON0.PNG` (`144x80`) and `PIC1.PNG` (`480x272`) from local Half-Life assets via `scripts/psp_eboot_assets.py` when present.

## Workspace Layout

All SDKs, toolchains, external dependencies, game assets, and staging outputs should be kept inside the root project directory (git-exempt via `.gitignore`):

* `pspdev/` — PSPSDK toolchain and libraries (GCC / `psp-prxgen` / `mksfoex` / `pack-pbp` / `psp-fixup-imports`)
* `hlsdk-xash3d/` — Half-Life client/server SDK (`client.prx`, `server.prx`)
* `game/` — Local Half-Life (`valve/`) game data and artwork source assets
* `deps/` — Emulator/test binaries (e.g. `PPSSPP.AppImage`)
* `staging/` — Assembled PSP runtime directory (`EBOOT.PBP`, `xash.prx`, `start.cmd`, `valve/`)

NOTE: Clone with `--recursive` rather than using GitHub ZIP archives so submodules (`mainui`, etc.) are included.

## Building

1. Export the local PSPSDK environment from the repository root:

```bash
export PSPDEV="$PWD/pspdev"
export PATH="$PSPDEV/bin:$PATH"
```

2. Configure the PSP build (see `python3 ./waf --help` for all PSP build options):

```bash
python3 ./waf configure -T fast --psp=prx,660,HW --prefix="$PWD/staging"
```

For profiling builds:

```bash
python3 ./waf configure -T debug --psp=elf,660,HW --enable-profiling --prefix="$PWD/staging"
```

3. Compile and stage into `staging/`:

```bash
python3 ./waf build install
```

## Running

Copy `EBOOT.PBP`, `xash.prx`, `start.cmd`, and the `valve/` directory (including `client.prx` and `server.prx`) to a PSP Memory Stick (`ms0:/PSP/GAME/Xash3D/`), or launch the staged directory directly in PPSSPP:

```bash
./deps/PPSSPP.AppImage --root="$PWD/staging" "$PWD/staging/EBOOT.PBP"
```

See [handoff.txt](handoff.txt) for the full log of changes made on this branch.
