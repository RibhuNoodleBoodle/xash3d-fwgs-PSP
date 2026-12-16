# PSP implementation guide for Gemini Hydrogen

Start with `prompts/00_DISCOVERY_AND_BASELINE.txt`. This package specifies work to do. No gameplay change, successful build or performance result is implied.

## Half-Life workspace

Use the supplied game/valve Half-Life installation as the content reference for all stages. Treat game/ as read-only user data. Never launch from it, redistribute it, commit it or write generated files there. Use a disposable staging copy per 07. Keep game/valve_hd separate. Desktop binaries cannot satisfy the PSP gameplay dependency. Start Stage 0 with the module checks in 01.

## Run in order
0. [00_DISCOVERY_AND_BASELINE.txt](prompts/00_DISCOVERY_AND_BASELINE.txt)
1. [01_FIXED_PSP_CONTROLS.txt](prompts/01_FIXED_PSP_CONTROLS.txt)
2. [02_AUTO_TARGETING.txt](prompts/02_AUTO_TARGETING.txt)
3. [03_IO_AND_RESOURCE_OPTIMIZATION.txt](prompts/03_IO_AND_RESOURCE_OPTIMIZATION.txt)
4. [04_FRAME_PACING_AND_40FPS.txt](prompts/04_FRAME_PACING_AND_40FPS.txt)
5. [05_INTEGRATION_REGRESSION_AND_FINAL_VALIDATION.txt](prompts/05_INTEGRATION_REGRESSION_AND_FINAL_VALIDATION.txt)

Discovery gates every change. Validate the fixed input contract before targeting. Validate targeting and isolate its overhead before resource work. Benchmark resource changes independently under unchanged pacing before tuning presentation. Finish with mandatory combined validation. Only read-only investigations and isolated test preparation can run independently.

Before each stage read this guide, 01 findings, 02 plan, the applicable specification, 07 validation and that stage's prompt. Numbers refer to documents in gemini unless prefixed with prompts/. Check the live revision and user changes. Read every relevant source file fully before editing and follow actual callers, compile guards, callbacks and ownership across modules. Correct invalidated findings, plans, specifications and downstream prompts before relying on them.

Keep patches small and local. Guard shared changes for PSP and preserve other platforms, games, assets, ABI and saves. Avoid broad cleanup, speculative APIs, placeholders and silent substitutions. Leave dependencies untouched unless evidence proves necessity. Comment only non-obvious behavior or platform constraints. Never overwrite user work.

Build after each logical change, fix regressions before proceeding, run available tests and add focused checks where practical. Record files, behavior, commands, results, measurements, regressions and open issues per stage. Close a stage only with exit evidence or an explicit blocked record. Stop at unmet dependencies and report exact evidence and what would unblock work. A broken or unbuildable tree requires explicit user authorization to continue after documenting the blocker. Compilation alone cannot validate play or speed.
