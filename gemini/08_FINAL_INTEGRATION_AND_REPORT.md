# Final integration and report

Gemini Hydrogen, compare the combined diff to Stage 0 and review each patch for scope, ownership, platform guards and user work. Recheck dependency revisions, installed menu and runtime module selection. Resolve cross-stage failures in isolated changes and repeat affected stage gates. Build fresh, verify packaging and deployment, run all of 07 and compare with each saved checkpoint. Confirm no debug-only behavior or logging is required for release.

Deliver a report with these sections.

## Half-Life evidence to include

Identify game/valve PatchVersion, staged content manifest hash and exclusions, HD state, actual PSP module names, versions and provenance. Report c0a0 and t0a0 launch results, tested campaign checkpoints, autoaim interaction, flashlight and Select decisions, configuration precedence and directory index headroom. Separate copied desktop save compatibility from PSP save round trips. Confirm game/ remained untouched and no proprietary data entered the patch.

1. **Identity and scope** — revisions, dependencies, files changed with function and reason, separating PSP, shared and external patches.
2. **Behavior** — mapping and UI removals, verified torch/map decisions, targeting eligibility and tuning, weapon coverage, resource budgets and pacing policy. Distinguish implemented, proposed and blocked features.
3. **Build and deployment** — exact commands, tool versions, flags, status, errors, artifacts, hashes, loader and directory layout.
4. **Validation** — per-case expected and actual outcomes for controls, menus, weapons, targeting, scripts, loading, saves, rendering, audio and timing. Separate host tests, emulator and physical PSP with identifiers.
5. **Performance** — one row per scene, run and stage with 07 conditions and metrics. Include baseline, controls, assist off/on, resource-only change, pacing and combined build. Explain variance, ceiling, stalls, memory, input delay and refresh tradeoffs. State whether evidence supports 40 FPS.
6. **Open issues** — regressions, missing evidence, untested targets and every unsafe or unmet requirement with source or test evidence, impact and next action. Give an explicit readiness verdict. No fabricated measurements or silent omissions.
