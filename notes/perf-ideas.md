# Perf ideas (open) — to review with the user
Code-read estimates unless noted. Done/dropped history: fixes.md. Raw data: `perf-baseline\*\summary.md`.

## Picture (GAMMA, pop 3, uncapped, low settings)
- 120-158 fps; main is CPU-bound in render (3-5.4 ms); frame_move 1.3-2.7 ms (Lua 1.0-1.5); game_thread 0.5-3.4 ms. CPU trace 11-30: render_graph 32 %, sun cascades 26 %, capture_static 10 %, flush_cache 10 %, stalker UpdateCL 6.5 % of main.
- Private memory 7.8 -> 9.2 GB over 4 level changes (caches kept, no proven leak; M2).

## FPS / CPU frametime (render submit)
- F1 `owned_transforms` grows all session (r__dsgraph_build.cpp:66-71); local fix fc4e6e5b0 in refs/keep/dev-mt-mcp-pre-1202 (free only when all its draw lists are empty; an unconditional clear in traverse() is NOT safe). Growth not measured in game.
- F2 `R_constant_table::get(LPCSTR)` docks a shared_str per call (r_constants.cpp:49-54; SkeletonX.cpp:101 m_wvp_prev, ParticleEffect.cpp:43, water). Cache the constant. ~0.1-0.3 ms.
- F3 heap vectors per node in multi-frustum traversal (r__dsgraph_build.cpp:725, r__dsgraph_render.cpp:532, R_sun.cpp:88) -> stack buffer. F4 static dedup set probed twice per leaf (r__dsgraph_build.cpp:323-337). F5 two sector lookups under a shared lock per renderable per pass (r__dsgraph_render.cpp:725-728).
- F7 `CalculateWallmarks` locks per skeleton per frame with no wallmarks (SkeletonCustom.cpp:822). F8 `R_xforms::set_W` always re-uploads (speculative).
- F12 `player_hud::OnFrame` Lua functor lookup by name every frame = 2.2 % of main; cache per Lua state.
- Threading (note only, high risk): F10 `ISpatial::Move` exclusive db_lock; F11 `UCalc_Mutex` per skinned draw.

## Stutter (spikes)
- S1b first stalker with a new voice prefix: 37-109 ms (LoadSounds + Lua binder net_spawn). `-prefetch_sounds` fixes it (merc spawn 113-190 -> 31 ms, GAMMA); not default. Lua side: MovementSFX's copy of xr_motivator net_spawn (sound_theme.init_npc 15 ms); ideas: memoize init_npc f:exist scan (mod-side), hash CSoundCollectionStorage find_if (sound_collection_storage.cpp:44).
- S1d first-time weapon world model on spawn 80-270 ms (new VS/PS ~120 ms + textures). The HUD-model part is fixed (#919).
- Weapon first use (GAMMA): upgrade_rank_pricing.script:179 48-95 ms, models_*.s shader scripts 20-37 ms, z_3dss_gamma_camo_system.get_weapon_materials 98 ms once. GE_DIE 41 ms once (Lua eDeath callbacks).
- S2 each game event `xr_new`s a zero-filled ~48 KB ProcessGameEventsData (Level.cpp:152-161, :789); prefetch_event 16 KB packet copied 4-6x per spawn (Level.h:56-64). NoZeroMemoryNew + moves, est. 2-5 ms per burst frame. NEXT.
- S4 bone_position warning prints line + Lua stack per call (only -dbg + print_bone_warnings). S5 rest of spawn cost needs an ETL first. Spreading spawns over frames is rejected.
- Gotcha: never declare an empty `luabind::object` and assign a call result to it (crash in class_registry::get_registry).

## Save spike (GAMMA, every save = 1 frame 110-140 ms)
- SV2 ZCP smr_config.script:42-58 save_state str_explodes ~2848 mcm keys x5 = ~32 ms (mod fix: split once, skip non-`SMR/`). SV3 C++ save (alife_storage_manager.cpp:85-115) ~26 ms, shows up on the next Lua line in the profiler. SV4 MCM dph_mcm_save_storage collect_section ~2 ms. SV5 faster `_g` trim/str_explode. SV1 $game_saves$ rescan (console_commands.cpp:1209-1216) unmeasured.

## Loading (11-29 timeline; data `perf-baseline\loadtime-2026-11-29\`, `lt_summary.py`)
- Warm totals Anomaly / GAMMA: startup 4.9 / 28.5 s (after #904/#905); level change 5.6 / 18.2 s; same-level load 4.6 / 16.0 s.
- LT1 start_game_callback 3-5 s GAMMA every load: MCM gather_options ~2 s, DXML ~2.4 s (al_mapspots 1.3), `_g` ini wrappers + trim/str_explode ~3 s. D1 findElement/checkElement getElement twice (~0.7-1 s/pass), D2 slaxml.script:76 gsub backtracking ~1 s startup, D3 slaxml closure per attribute 0.3-0.5 s.
- LT2 precache 58 fixed frames 8.9 s GAMMA: bind_stalker.script:207 = ONE 1.9 s first-update call (Useful Idiots buildCovers 0.7 s; not per-frame), game_events_spawns ~1-2 s, wait_tasks 1.4-3.4 s (scheduler has no budget while dwPrecacheFrame != 0, xrSheduler.cpp:348/379).
- LT4 net_stop two full Lua GCs 0.37 s; LT5 on_register 0.37 s, spawn graph 0.33 s, lua_restart 0.69 s.
- Startup GAMMA: $game_data$ usvfs scan 8.1 s (not engine-fixable); DXML ~7.7 s (phrase_dialogs 4.0, hints 2.1); main menu MCM gather 2.45 s; sound_init 3.5 s; FS_file_list_ex per-entry CreateFile (fs_registrator_script.cpp:135).
- L2 in-process Lua bytecode cache (script_storage.cpp:772/781), ~0.55 s GAMMA per load, medium risk; may overlap rejected "script engine re-init caching" (user's call).
- Harness gotcha: a GAMMA launch can come up without mods (usvfs not hooked): gate every GAMMA run on `modxml_al_mapspots` in the log.

## Memory
- M1 `shared_str` 16 B (extra container_ptr, xrstring.h:168-194) + global non-atomic counter; ~230 MB. Medium risk.
- M2 `CModelPool::Discard` keeps refs-0 models across levels (ModelPool.cpp:450-498). Diagnose first: VMMap + `r__clear_models_on_unload 1`.

## GPU 4K (parked by user 12-02; baselines in perfwork.md)
- MO2 priority: Atmospherics (290) overrides SSS 23 (190) for ssfx_* MCM scripts, shadow.h, combine_1.ps.
- G1 AO blur passes + CopyResource full-res (phase_ssao.cpp:214-302) ~1.5 ms fixed. G2 sss_ext runs with no LightSlot (-0.7 ms). G3 history copies of whole 4K targets (-0.3..-0.9). G4 sunshafts 0.8 ms full-res (half-res path commented out, accum_direct.cpp:1208). G5 DOF+blur every frame. G6 ssfx_ao.ps:82 loop increments i not j (visual bug).
- MCM rejects out-of-range cvar vectors (no clamp); lowering limits needs a zz_ MCM script.

## Cheap checks before choosing
- ETL of one spawn burst (S2/S5); `ps_r__portal_traverse_stats` in Rostok (F3/F4); owned_transforms size after 60 s (F1); VMMap per level change (M2).
