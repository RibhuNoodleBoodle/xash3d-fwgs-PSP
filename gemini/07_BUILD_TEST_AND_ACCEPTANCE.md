# Build and acceptance protocol

## Reproduce README.md PSP instructions

Record git rev-parse HEAD, git status --short and git submodule status --recursive. Preserve all edits. Restore pinned dependencies in a clean working copy with git submodule update --init --recursive where authorized. README.md specifies PSPSDK with GCC 9.3. Check Python/Waf and the SDK root selected from PSPDEV, PSPSDK or PSPTOOLCHAIN, with bin tools and psp/sdk underneath. Verify psp-gcc, psp-ar, psp-ranlib, psp-objcopy, psp-strip, psp-fixup-imports, psp-prxgen, mksfoex and pack-pbp.

Replace the prefix with a private staging directory. Run from the root.

```sh
./waf --help
./waf configure -T fast --psp=prx,660,HW --prefix=/path/to/any/output/directory
./waf build
./waf install
```

Install is optional. For separate profiling builds substitute the documented configure command and rebuild. Keep results distinct from fast builds.

```sh
./waf configure -T debug --psp=elf,660,HW --enable-profiling --prefix=/path/to/any/output/directory
```

scripts/waifulib/xcompile.py build_eboot fixes imports, generates PRX or strips ELF, creates PARAM.SFO with MEMSIZE=1 and packs EBOOT.PBP. Inspect actual outputs and linked modules. README.md Running describes co-locating libraries, executable and game files. It does not establish a device-specific installation path. Verify the target loader and compatible firmware, back up saves and use a separate test folder. Transfer the packaged EBOOT.PBP and required runtime libraries with compatible user-provided game files preserving directory hierarchy. Verify valve or selected game, module paths, optional start.cmd and working directory against launcher.c and runtime logs. Check hashes, launch from the verified loader, confirm menu, level, audio, shutdown and restart. Never assume packaged game assets or all PSP models supported.

## Half-Life staging and fixtures

1. Keep game/ read-only. Build a separate writable test root with a valve/ directory preserving relative asset paths and case from game/valve. Include liblist.gam, required scripts, WADs, maps, models, sprites, sound, events and UI data. Omit desktop executables, libraries, platform services, personal configs, cloud metadata and SAVE from the clean run. Review startup scripts before use. Keep generated gameinfo and caches in staging. Record exclusions, counts and hashes.
2. Follow 01 to verify actual PSP client and server modules, menu and loader. Confirm the loaded paths and successful callbacks. Missing modules block gameplay even if EBOOT.PBP builds. Do not run desktop executables as a PSP test.
3. Verify new game c0a0 and training t0a0 from liblist.gam. Check transitions into c1a0 and c1a1. Prefer c1a2 for the timed route below. Locate a reproducible area in play and create a fresh PSP save. If the desired layout or actors are unavailable record an alternate map and exact fixture. Test c2a1 separately per 04.
4. Test selected legacy settings from 03 and 06 in a separate profile. For save compatibility, back up and hash originals first. Only test copies of game/valve/SAVE/*.sav in isolation. Record desktop format rejection separately from regressions against pre-change PSP saves. Check originals remain byte-identical. Do not include private saves or configuration contents in reports.

## Repeatable benchmark

Use the same revision-specific build settings, device model, firmware, storage, clocks, power, renderer, resolution, settings and content hashes. Record baseline and changed cvars. Choose an available local save with a doorway, occluding wall and two visible hostiles. Record map, save hash, coordinates, yaw/pitch, enemy count, equipped weapon, ammo and effects. Freeze the route before comparisons. If unavailable document an equivalent fixture and its differences.

Run at least three trials per condition. Time fresh launch to playable and warm reload separately. From the same save capture 20 s fixed view, 20 s moving through the doorway and turning back, then 20 s combat with the same timed bursts. Record divergences in AI or effects. Use a separate repeatable traversal for pure rendering comparisons. Avoid demo timing overrides. Repeat with assistance off/on, after each resource change, after pacing and in the final build.

Use Platform_DoubleTime with bounded in-memory samples or histograms and flush outside measured sections. Measure probe overhead and remove expensive logging from release. Report frames / elapsed seconds, mean, median, variance, p95, p99 and maximum frame ms, counts over 33.4 and 50 ms, missed presentation slots, load times, audio gaps, memory peaks and per-run spread. Mark unavailable counters and cache conditions. Separate emulator smoke results from physical measurements.

## Required matrix

|Level|Checks and pass conditions|
|---|---|
|Focused tests|Run discovered tests. Add deterministic edge sequences, axis endpoints, angle wrap, dt spikes, scoring ties, read boundaries and missed deadline cases where practical. Compare expected outputs.|
|Controls and UI|Run every 03 row and transition with clean and old configs. Navigate all remaining options, save, load, pause and resume without duplicates.|
|Gameplay|Run 04 fixtures and all verified weapon classes. Check interactions, scripted sequences, recoil, manual override and no unsupported locks.|
|Resources|Run 05 stress tests with interleaved files, missing assets, low memory, level transitions, streaming audio, existing saves and fresh saves. Compare textures, palettes and models.|
|Timing|Run 06 variants on hardware. Compare wall-clock movement, animation, firing cadence, audio sync, button-to-display latency and frame tails. Report any shortfall.|
|Integration|Cold boot, fight while strafing, enter menu mid-fire, reload, change level, suspend/resume and restart. Check preserved non-PSP behavior with an available comparison build.|

Record pass, fail or blocked per case with build ID, fixture and actual result. Do not pass hardware checks from emulator evidence.
