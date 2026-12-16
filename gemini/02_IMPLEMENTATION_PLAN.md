# Review plan

Use 07 for every build and test checkpoint. Preserve comparable snapshots and separate patches for each row. Shared engine locations below require PSP guards. File names in this table are relative to the directories identified in 01 and 03–06.

## Content dependencies across stages

Stage 0 inventories game/valve and verifies PSP module resolution separately from the engine build. Stage 1 tests clean and inherited bindings. Stage 2 checks existing single-player autoaim and map fixtures. Stage 3 profiles loose assets and index capacity. Stage 4 keeps the staged file set fixed and measures effective cvars. Stage 5 repeats both clean boot and inherited-setting tests. Keep game/ outside every patch. Static checks can proceed without PRXs, but runtime gates require a working game.

|Stage and prerequisite|Scope and likely files|Risk and exit gate|
|---|---|---|
|0 · current tree|Read build scripts, platform and shared paths in 01, verify dependencies and update package only|DONE (build/emulator baseline): `EBOOT.PBP`, `client.prx`, and `server.prx` build cleanly under `pspdev` v20261203; `c0a0`, `t0a0`, and `c1a2` boot in PPSSPP v2.0. Physical PSP hardware absent.|
|1 · baseline|PSP in_psp.c first, shared keys.c, input.c and in_joy.c only where required, verified mainui entry separately|Build after routing, axes and menu edits. Pass 03 including stale binds, held releases and UI transitions.|
|2 · validated controls|Shared cl_main.c inside command generation, cl_pmove.c as trace reference, verified game policy provider only|Prevent friendly locks, stale indices and prediction drift. Build eligibility and correction separately, pass 04 and record enabled/disabled cost.|
|3 · validated targeting|Shared filesystem.c, model.c or s_load.c, PSP fsh_psp.c or gu_image.c only with measured cause|Check ownership, descriptor pressure and corruption. Build and compare each patch using 05, keep pacing fixed and record separate gains.|
|4 · independent resource results|Shared host.c PSP branches, PSP vid_psp.c and gu_rmain.c where justified|Avoid double waits, tearing and time drift. Build and compare each pacing variant, pass 06 or document ceiling and alternative.|
|5 · all previous evidence|Review combined diff, restrict edits to proven integration regressions|Rebuild affected stages and final package, rerun 07, deliver 08 with unresolved items visible.|

Do not share persistent state between optimizations and gameplay. Input owns mode transitions and manual intent. Targeting consumes that information once per command. Resource metrics and timing probes must be removable without changing gameplay.
