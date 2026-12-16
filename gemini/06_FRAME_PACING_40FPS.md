# Frame pacing and measured 40 FPS goal

## Trace before editing

engine/platform/psp/sys_psp.c Platform_DoubleTime converts sceKernelGetSystemTimeWide to seconds. Platform_Sleep uses sceKernelDelayThread with millisecond input converted to microseconds. Follow Host_Main through Host_RunFrame in 01. engine/common/host.c Host_Frame calls Host_CheckSleep before Host_FilterTime. The filter accumulates host.realtime, rejects early frames and derives elapsed host.frametime and bounded host.realframetime. Inspect both clamps and fixed time overrides. Host_CalcFPS handles demos, dedicated and local play. fps_max defaults to 72 but local gl_vsync can replace the cap with vid_displayfrequency or 60. A cvar edit alone is insufficient.

engine/platform/psp/vid_psp.c GL_UpdateSwapInterval disables waiting while loading. GL_SwapBuffers conditionally waits for vblank. ref_gu/gu_rmain.c R_EndFrame finishes and synchronizes GU, calls that hook, swaps GU and tracked buffers and starts the next list. Distinguish init/shutdown waits in ref_gu/gu_render.c from presentation. SW_UnlockBuffer is a separate software path. Verify actual display mode and refresh.

## Half-Life benchmark controls

game/valve/config.cfg requests fps_max 100.0 and gl_vsync 1. Log effective values after startup and level load alongside the chosen pacing path. Compare clean defaults and a disposable reproduction of those settings separately. Use the same staged valve data, HD state, autoaim policy and verified c1a2 route from 07 across builds. Keep the original config intact. A 100 FPS request is no measurement.

## Experiment and decision

- Record 07 baseline, post-targeting and post-resource runs. Separate CPU update and submission, blocked sceGuSync, vblank wait, storage/decode and upload times. A sync wait measures exposed waiting, not total GPU execution. Instrument accepted frames and actual swaps separately, verify displayed cadence externally where possible.
- For PSP active local gameplay test one pacing owner with absolute monotonic deadlines spaced 25 ms. Advance from prior deadline, skip missed slots without catch-up bursts, reset on load, suspend or large discontinuity. Account for existing sleep and render waits. Yield only remaining safe slack, measure oversleep, avoid polling spins and refresh input near simulation. Keep existing elapsed-time semantics, command msec, networking, audio and demo rules. Do not force a fixed simulation delta or add queued frames.
- At measured 60 Hz, 40 presentations/s require alternating one and two refreshes (16.67/33.33 ms). Test a fractional refresh accumulator anchored to vblank if supported. Count the wait already performed in GL_SwapBuffers. Avoid stacking a 25 ms filter with unconditional next-vblank waits. This cadence has visible interval variation. Compare to an opt-in unsynchronized 25 ms trial for tearing and latency and an even two-refresh fallback near 30. Preserve user VSync intent. If refresh differs, recompute ratios. Select the most stable supported policy and document tradeoffs.
- Only if profiling warrants it, inspect ref_gu/gu_rsurf.c R_MarkLeaves, R_RecursiveWorldNode and R_DrawTextureChains for visibility and batching, and GL_Bind in ref_gu/gu_image.c for repeated state. Preserve PVS, transparency ordering, lightmaps, buffer lifetime and sync correctness. Benchmark each independently.
- Aim for approximately 40 sustained gameplay FPS on physical PSP. Report mean and distribution against intended cadence, missed slots and repeated stalls. Separate average throughput from uniformity. Reject simulation drift, lost taps, visible corruption and unacceptable latency. If limited, report measured ceiling, limiting evidence and most stable tested alternative. Never infer performance from a limiter.
