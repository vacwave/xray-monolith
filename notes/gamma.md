# GAMMA (MO2) launching and differences
## Installs
- No-arg game_launch = `C:\AnomalyMO2` (testers' MO2: gamePath `C:\Anomaly`, profile `Default`, mods Zone Chronicles (`zc_core`) + MCM (`ui_mcm`)). It uses the vanilla slots/cap/appdata, so its saves sit next to plain-vanilla saves of that slot.
- `C:\GAMMA` is only the MO2 folder (no fsgame.ltx, no bin): gamePath `C:\Anomaly`; mods are loose dirs `C:\GAMMA\mods\<name>\gamedata` overlaid by usvfs; profile `G.A.M.M.A` (`modlist.txt`), overwrite `C:\GAMMA\overwrite`. Active-mod count = `+` lines minus `_separator`.
- Default exe for any MO2 root = `<gamePath>\bin_mcp\AnomalyDX11AVX.exe`. A running MO2 game locks its exe.
- GAMMA profile = the user's modlist (ZZ Texture Compressor no longer used). MO2 mod `perfmod` (+ in modlist) must always be enabled in GAMMA and AnomalyMO2: DLTX `configs\mod_system_perf_alife.ltx` sets #857 `![alife] schedule_min = 1, scheduled_time_limit = 20000`. Plain C:\Anomaly: same file in `C:\Anomaly\gamedata\configs\` (re-add after reinstalls).

## Supervisor launch through MO2
- `ModOrganizer.exe -p <profile> run <exe> -a "-fsltx <gamePath>\fsgame.ltx -appdata <slot> -mcp_port 0"` (`mo2_setup`/`mo2_run`); the game is MO2's child (toolhelp ppid), then our MO2 is killed (~3 s after the child appears; usvfs lives in the game process).
- MO2 starts the game with CREATE_BREAKAWAY_FROM_JOB, which fails (error 5, modal box) inside a job that forbids breakaway (the MCP SDK stdio client is one), so MO2 is started with explorer.exe as parent (`spawn_outside_job`). An `E] Error N`/`Failed to run` line in `C:\GAMMA\logs\mo_interface.log` kills our MO2 at once.
- The game is already in MO2's job, so our KILL_ON_JOB_CLOSE job is a fresh one per game.
- game_launch refuses while any MO2 runs: a second MO2 `run` during a GAMMA startup crashed that game (usvfs fastfail / missing files). Serialize GAMMA launches until the previous one reached the main menu.
- Timings: launch ~45 s (port ~30 s), new game ~32 s, level change ~13 s, load ~12 s. Known: game_launch on GAMMA always returns "log.tail: no reply in 10 s" while the game still comes up.
- Writes: the -appdata dir gets logs/saves/shaders_cache/user.ltx and axr_options.ltx (engine redirect, gamestate.md); nothing lands in `overwrite`.

## Mod differences
- Mute: `zzz_player_injuries` applies `sound/general/master_volume` from axr_options on every actor_on_first_update; launch writes 0 into the slot's axr_options copy, so it stays muted. Vanilla only uses the cvar.
- GAMMA's TutorialMonitor keeps tutorial_sleep active all the time; SL_LOAD only stops a tutorial when the actor is dead.
- Stalker kit 29 items / 5000 RU without a pistol; Fanatic's task is esc_2_12_stalker_fanat_task_3. Dialog/phrase ids match vanilla, texts differ.
- Sidorovich's door: GAMMA (327 Semi Radiant AI) locks it when the actor is enemy to stalkers or during trader sleep hours (MCM, default off).
- `Reload Unjam Same Key Fix` keeps reload on kR; behaves like vanilla.
- axr_options.ltx: MCM paths are keys in `[mcm]`, ui_options paths in `[options]`. `ini_file_ex` caches per `section&key` and `w_value` stores the raw Lua value: write numbers and booleans typed.
- Population: ZCP (`smr_pop.script`) uses `SMR/smr_amain/stalker_pop_factor` / `monster_pop_factor` while `smr_enabled`, else `alife/general/alife_*_pop`; read at world fill and respawn. Kept at 3 (max) on purpose.
- psy: arszi_psy kills the actor despite god mode on some saves; pin it (perfwork.md).
- Memory (template user.ltx): GAMMA main menu 5.3 GB private / 3.1 GB VRAM, Cordon 10.6 / 7.0 GB (GPU 8 GB); vanilla Cordon 4.1 / 1.6 GB. Per-process VRAM: perf counter `\GPU Process Memory(pid_N*)\Dedicated Usage`.

## Model prefetch
- Meatchunk's prefetcher (both variants in `C:\GAMMA\mods`, disabled) is stale for current GAMMA (fatal "Can't open section 'wpn_abakan_camo'"): don't enable.
- Our script mod `C:\GAMMA\mods\zz_mcp_model_prefetch` (disabled; enable with `+zz_mcp_model_prefetch` in modlist.txt): on actor_on_first_update prefetches the config `visual` of weapon/item/artefact/monster classes (minus HUD `item_visual`) + all `meshes\actors\*.ogf`, in 100 ms os.clock slices; ~5400 models in ~49 s, logs `[zz_prefetch] done`. Weapons come from configs only (weapon folders hold junk OGFs that fatal); GAMMA stalker visuals come mostly from Dux's kit, not character_desc.
- Cost: VRAM 5.1 -> 7.9 GB, private RAM 7.75 -> 12.4 GB. The engine's own [prefetch] = 1.1 s / 56 MB; `-prefetch_sounds` = 36751 sources in 2.6 s.
- Mod scripts that touch NPC weapon HUD bones (`hidebone_grot_silencer.bind`, hide_grip_gl.script) no longer load HUD models since #919.
- C:\GAMMA\overwrite\commandline.txt is appended to every MO2 launch (engine reads <app>\..\commandline.txt via usvfs; xrCore.cpp ~105): had -smap2048 -dbg -prefetch_sounds, so every GAMMA run was -dbg regardless of game_launch(debug=False). -dbg removed by user OK 12-03 (file now -smap2048, -prefetch_sounds). Check it before any GAMMA A/B.
- Baseline GAMMA script errors (stock modlist, also in the user's own play; ignore in playtests, 4 per load): a_faction_prices (G.A.M.M.A. UI) needs faction_stocks (no mod has it); mags_patches (UDP-9 Carbine) needs magazine_binder (Mags Redux mods not enabled); zz_ui_inventory_better_stats_bars (G.A.M.M.A. Keybinds fixes) needs better_stats_bars_mcm (Better Stats Bar - Demonized disabled); zzz_mspizza_godis_zoomcalc (3DSS) has a C `/* */` comment at line 113 = Lua syntax error. All four just fail to load; nothing else uses them.
