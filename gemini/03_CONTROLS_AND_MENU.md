# Fixed controls and menu

Implement this PSP contract. Verify command registration and consumption in the loaded game, including quick taps and hold-to-use objects. Use engine/client/keys.c Key_AddKeyCommands semantics and keep client key interception consistent with the effective fixed binding.

|Physical input|Active gameplay|UI|
|---|---|---|
|Cross|+jump down, -jump up|Preserve confirm and system prompts|
|Circle|First rising edge +duck, next -duck, ignore physical up for latch|Preserve back|
|Square|+attack down, -attack up, leave repeat to game|Preserve context editing|
|Triangle|+use down, -use up for continuous interaction|Enter once with matching release, never also use|
|L / R|+moveleft / +moveright with paired releases|Preserve navigation|
|Stick left / right|Yaw left / right in both modes|Preserve supported navigation|
|Stick up / down|Forward / backward normally, pitch up / down in Mouse Look|No gameplay movement|
|D-Pad Down|Toggle Mouse Look once per press|Navigate down|
|D-Pad Left / Right|invprev / invnext once per press|Navigate left / right|
|D-Pad Up|Torch toggle once, verify impulse 100|Navigate up|
|Start|Escape / main menu via existing START path|Escape / back|
|Select|Map only after verification|Preserve required UI functions|

**Verification gates.** Confirm torch availability, impulse handling, restrictions and map display in the chosen game. engine/server/sv_cmds.c SV_Map_f starts a level. Never bind map to that command or assume MODE means map. If unsupported, leave that gameplay action inert and report the gap unless a verified equivalent exists. Document how reload, secondary attack and other required progression actions remain accessible. Check existing alternate inputs before proposing any extra chord. Never change the specified primary mapping or appropriate system HOME.

## Half-Life binding evidence and cases

game/valve/gfx/shell/kb_act.lst explicitly labels impulse 100 as #Valve_Flashlight and invprev/invnext as previous/next weapon. It also lists +jump, +duck, +moveleft, +moveright, +use, +attack, +attack2 and +reload. game/valve/gfx/shell/kb_def.lst and game/valve/default.cfg bind ENTER to attack. Route Triangle directly to +use in gameplay, never through ENTER. Test that it interacts without firing and that UI confirmation cannot shoot after closing a menu.

D-Pad Up has a confirmed content command. Verify flashlight operation with the suit, charge and game restrictions on the PSP module. game/valve/settings.scr references mp_flashlight. Do not force permission. No map-display command was found in kb_act.lst. game/valve/overviews/boot_camp.txt is overview data, insufficient evidence for a campaign map. Keep Select inert in gameplay pending proof.

Test a disposable configuration with hud_fastswitch 0 from game/valve/config.cfg. Check selection, confirmation and subsequent fire separately. Exercise controller.cfg and config.cfg overrides after startup, then restart. Preserve all original desktop configuration and menu data.

## Implementation and acceptance

1. In engine/platform/psp/in_psp.c Platform_RunEvents check sample success and track physical edges and their recipients. Resolve Start first, suppress simultaneous gameplay presses on context change, release held actions to their original owner exactly once. Preserve UI_KeyEvent, OSK and console editing. Avoid duplicate HOME alternate events. In engine/client/keys.c inspect Key_Event, Key_SetKeyDest and Key_ClearStates. Fixed gameplay dispatch must survive config.cfg, unbindall, bind changes, key rotation and reload without changing unrelated saved preferences. Prevent a second bind from firing. Clear stale latches on disconnect, death, level change or suspension. On pause/menu entry release actions and clear toggles, require fresh presses and neutral stick on return. No game actions while loading, in UI, paused, in cinematics or before signon.
2. Route processed X and Y by purpose, using 01's actual argument order. Preserve calibration and sensitivity without allowing archived remaps to change roles. Zero the previous Y destination and filter history on mode change, even if the sample is unchanged. Require neutral Y before applying its new role. Audit IN_JoyAppendMove threshold commands for stuck forward motion. In engine/client/input.c cover Host_InputFrame with pfnLookEvent/pfnMoveEvent and the fallback IN_EngineAppendMove after CL_CreateMove exactly once. Check empty Platform_MouseMove before allowing uninitialized deltas. Hold either strafe while rotating and firing. Opposite strafes cancel until one releases.
3. Start with Mouse Look off. First Down enables it, second disables it and returns pitch to verified neutral (0 degrees for a level view) at up to 120 degrees/s, using elapsed active time and clamping each step to remaining error. Preserve yaw, obey pitch bounds, cancel on manual pitch or scripted camera, inhibit assist during return. Reset mode safely across view ownership changes.
4. Inspect the pinned mainui tree before editing. Trace menu registration, focus order, shortcuts and direct activation. Hide only PSP control rebinding/configuration entries and unreachable supporting code. Keep unrelated options, navigation, text entry, localization, saves and other targets. Do not remove the menu module. Document exact dependency revision, patch and reproducible integration.
5. Test every row with tap, hold across polls, release, repeat and rapid double tap. Count commands and inspect resulting usercmd_t. Test stick drift, diagonal movement plus fire, L/R with yaw, weapon cycling, torch restrictions, unsupported Select, mode changes at full deflection, recentring at variable rates, Start plus attack, suspend and stale configs. Pass only with usable UI, correct signs, one event per edge and no leaks or stuck actions.
