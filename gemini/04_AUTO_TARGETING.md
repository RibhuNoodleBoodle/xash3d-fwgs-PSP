# Single-stick assistance

Implement strong bounded view assistance for verified local single-player gameplay. Start disabled for unsupported games, remote sessions, multiplayer, demos, spectator/death, pause, UI, intermission, scripted cameras, transitions and invalid weapon states. Verify single-player separately from Host_IsLocalGame in engine/common/host.c. Keep a debug disable switch internal and clear state immediately on disable. No control menu.

## Evidence required before enabling

For every operation cite exact live file, function, data field, coordinate space, validity and lifetime. Trace these anchors through the actual game modules. Stop unsupported branches and report missing capability or prove a compatible alternative.

- In engine/client/cl_main.c CL_CreateCmd evaluate once after manual CL_CreateMove and IN_EngineAppendMove and before CL_PopPMStates, with existing overrides taking priority. Confirm current predicted eye origin, view offsets, angle convention, recoil and active weapon identity from live code. Use cmd viewangles and synchronize cl.viewangles through the verified client path. Keep correction out of prediction replays and rendering. Verify both input paths in 03.
- engine/client/cl_game.c CL_GetEntityByIndex retrieves a cl_entity_t. Verify current snapshot membership, index reuse, target point, life and relationship via actual game policy. Index, model name, solidity and monster flags alone cannot prove hostility. engine/server/sv_game.c pfnFindEntityInSphere and pfnTraceLine are server facilities. Inspect iteration cost and use only in appropriate server context. Never dereference server state from a remote client. Prefer a verified game-provided eligibility signal or a narrow local integration with available game source. With no reliable signal fail closed.
- engine/client/cl_pmove.c CL_TraceLine calls PM_PlayerTraceExt on movement physents. Verify hull, flags, self exclusion and mapping of trace hit slot to entity identity. CL_VisTraceLine uses a different list. Prove blockers and target inclusion against gameplay collision. Trace from current eye to a verified torso point. Reject start-solid, intervening actors, walls, closed doors, ambiguous results and stale visibility. Require first hit on candidate or proven clear segment to its valid point if excluded from that trace. Never treat projection or PVS as proof.
- engine/client/cl_game.c CL_DrawCrosshair projects cl.crosshairangle with AngleVectors and WorldToScreen. Check engine/server/sv_game.c pfnCrosshairAngle and game autoaim to prevent double correction. Follow SV_RunCmd in engine/server/sv_pmove.c into actual attack callbacks. Document weapon IDs, primary/secondary, attack type and exceptions. Initially allow proven direct hitscan modes. Exclude melee, thrown, explosive, guided, scripted and unknown modes by default. For verified projectiles retain travel and collision, use no lead initially. Any lead requires documented velocity, flight model and conservative bounds. Never force firing, hits, damage, spread, collision or registration changes.

## Half-Life compatibility checks

game/valve/spserver.cfg requests sv_allow_autoaim 1. Confirm execution, cvar registration and actual effects in the PSP game module. Compare stock behavior, PSP assistance alone where independently selectable, and both enabled. Disable overlapping correction if necessary and report the policy. Preserve the original config. game/valve/events/ contains e.g. glock1.sc, crossbow1.sc, crowbar.sc and rpg.sc. Use these as coverage leads only. Event names cannot establish attack algorithms, eligibility, timings or module APIs.

Static BSP version 30 entity-lump samples under game/valve/maps/ provide reproducible starting points. Counts describe authored records, never simultaneous live targets or hostility.

|Map|Evidence and runtime check|
|---|---|
|c1a0.bsp|47 scripted_sequence and 9 monster_scientist records. Check noncombat and scripted camera suppression.|
|c1a1.bsp|monster_zombie, monster_barney, monster_barney_dead and rotating doors. Verify live relationships, dead exclusions and loss of sight.|
|c1a2.bsp|16 monster_headcrab, 42 monster_cockroach, 5 monster_scientist and 22 scripted_sequence records. Test candidate cost and rejection of incidental actors.|
|c2a1.bsp|monster_gargantua and monster_gman records. Verify special encounters and scripted exclusions.|

Do not hardcode a map or classname allowlist. Record actual runtime eligibility and fixture positions before claiming coverage.

## Proposed tuning to validate

Use one small internal configuration. Start with half-angle 18 degrees and range 1536 game units. Every 100 ms shortlist up to four current candidates from a verified active list or bounded rotating slice (start at 32 entries). Reject self, behind, out of cone/range, dormant, dead, friendly, neutral, noncombat, invulnerable and unsupported scripted or boss entities. Use normalized forward dot and squared distance before expensive math. Minimize 0.75 × angular error / 18 + 0.25 × distance / 1536. A proven immediate threat may subtract at most 0.05. Resolve ties deterministically. Trace at most two challengers per acquisition and revalidate the retained identity and LOS before every correction. Defer unchecked candidates.

Keep a valid lock for at least 150 ms before switching, then require a score improvement of 0.15 (0.30 while firing). Invalidity, occlusion, cone exit or loss of authority drops it immediately regardless of timer. Recompute relative position from fresh player and target samples. Never coast through cover.

Use shortest wrapped yaw error and bounded signed pitch error in engine units. Proposed per-axis step is error × (1 − exp(−10 × dt)), capped to 90 degrees/s yaw and 65 degrees/s pitch times dt, with dt in seconds limited to 0.05 and a 0.25 degree deadband. Never overshoot, change roll or erase manual movement. Fade each opposing correction with deliberate stick input, reaching zero by half deflection. Release on sustained turn-away. Respect recentring and avoid fighting recoil. Measure CPU, trace counts and selection delay before tuning.

|Fixture|Expected|
|---|---|
|Single hostile, edge, behind, far, ally nearer|Only eligible visible forward target, bounded convergence|
|Moving player and crossing enemies, continuous fire|Stable choice without jitter or rapid switching|
|Door closes, ally crosses, death, reused index|Immediate release, fresh validation before reacquiring|
|Manual reversal, wraparound, low FPS, scripted camera|Player retains control, no jumps or drift|
|Each attack mode, disable, multiplayer, save/load|Original combat rules, no residual correction, measured enabled/disabled difference|
