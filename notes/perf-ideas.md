# Perf ideas (from the 2026-11-28 GAMMA profiling run) — to review with the user
Unmeasured unless noted; gains are estimates. Raw data: `perf-baseline\gamma-2026-11-28\summary.md` (+ Lua profile JSONs).

## Measured picture (GAMMA, pop 3, uncapped, low settings)
- 120-158 fps moving/fighting. Main thread is CPU-bound in render (3-5.4 ms); frame_move 1.3-2.7 ms (Lua 1.0-1.5 ms, half of it in C exports); game_thread 0.5-3.4 ms.
- Loads 13.5-16.7 s: phase 1 `restart_all` (Lua close + new state + exports + mod init) is 5.7 s every load; A-Life load 1.2-1.4 s; 5-7 s outside the phase timer (net_Stop before, PreCache + first frames after).
- Private memory grows 7.8 -> 9.2 GB over 4 level changes (caches kept, no proven leak; M2).
- The old frame fixes (fixes.md) are not re-applied: likely the biggest lever.

## FPS / CPU frametime (render submit)
F1. (fixed locally 12-01, fc4e6e5b0: freed only when all its draw lists are empty; an unconditional clear in traverse() is NOT safe) `owned_transforms` never cleared for world/cascade/light graphs (r__dsgraph_build.cpp:66-71 `r_dsgraph_insert_dynamic`): every scripted attachment leaf pushes a heap node per pass, the list grows all session. Fix: clear in `traverse()`, chunked pool. ~15 lines, ~0.5-1 %.
F2. `R_constant_table::get(LPCSTR)` (r_constants.cpp:49-54) docks a shared_str per call; hot callers `set_c("m_wvp_prev")` per skinned draw (SkeletonX.cpp:101), `mVPTexgen` per particle effect (ParticleEffect.cpp:43), water constants. Fix: static shared_str / cached constant. ~0.1-0.3 ms.
F3. Heap vectors per visited node in multi-frustum static traversal (r__dsgraph_build.cpp:725 childMasks, r__dsgraph_render.cpp:532 masks, R_sun.cpp:88 cull_planes). Fix: stack buffer. Check overlap with R8 first. 0.3-1 % indoors.
F4. Static dedup set probes twice per leaf (r__dsgraph_build.cpp:323-337). Fix: one `insert().second`, or drop the set if `static_dedup_skipped` is always 0 (`ps_r__portal_traverse_stats`).
F5. Dynamic capture: shared lock + 2 sector lookups per renderable per pass (r__dsgraph_render.cpp:725-728). Fix: one find under one lock.
F6. `apply_lmaterial` called twice for dynamic queues (r__dsgraph_render.cpp:219 overwritten by :228-229). Fix: :219 static-only.
F7. `CalculateWallmarks` locks per skeleton per frame even with no wallmarks (SkeletonCustom.cpp:822). Fix: atomic count, skip at 0.
F8. `R_xforms::set_W` always re-uploads (R_Backend_xform.cpp:6-17). Speculative; check against R9.
F9. `CObjectList::Update` builds a new workload vector per frame (xr_object_list.cpp:215-243). Fix: member + clear_not_free.
F10. [threading, high risk] `ISpatial::Move` takes `db_lock` exclusively even when the node doesn't change (ISpatial.cpp:140-150). Only after measuring lock wait.
F11. [threading, note only] `UCalc_Mutex` per skinned draw (SkeletonX.cpp:61).

F12. `player_hud::OnFrame` Lua functor lookup by name every frame = 2.2 % of main (CPU trace 11-30, GAMMA Rostok walk, no item held); which call is not pinned (COnHudIKTarget / CActorHudOnNearWall). Fix idea: cache the functor per Lua state.
CPU trace 11-30: render_graph 31.6 %, sun cascades 26.1 %, capture_static 10.2 %, flush_cache 9.7 %, stalker UpdateCL 6.5 % of main; named shader bus functions < 0.1 % (CPU only, bus mostly idle).

## Stutter (spikes)
Spawn hitches (diagnosed 11-28/29 with the spawn diag build):
- S1b New voice prefix: the first stalker with a voice not yet seen in the process costs 37-109 ms (~60 CSoundCollections, 400-490 oggs; half in CAI_Stalker::reinit -> LoadSounds, half in Lua binder net_spawn). Storage lives for the process, so it stops once all voices loaded. The existing `-prefetch_sounds` flag fixes it (+3.6 s startup, ~20-40 MB) but must not be default: LoadWave R_ASSERTs on any bad unused ogg at startup. Left: ~1.7 ms FS.exist probes per new voice (sound_player.cpp:281/296).
- S1b-Lua (12-02): profiler entry `z_npc_footsteps.script:1` = Oleh's MovementSFX full copy of xr_motivator net_spawn (mod adds only on_foot_step set_callback), so it carries the whole stalker binder spawn (69 ms bar hitch: sound_theme.init_npc 15 incl. first-voice LoadWave, goap_graph 5 per spawn). Ideas: memoize init_npc f:exist scan per prefix..path (mod-side), hash CSoundCollectionStorage::object find_if (sound_collection_storage.cpp:44). Unmeasured: same-voice repeat spawn = per-spawn floor.
- S1b prefetch A/B (12-02, GAMMA perf_rostok, 5 neutral squads stalker/ecolog/csky/duty/stalker): 0 hitches >33 ms in 3 runs without and 3 with -prefetch_sounds (fps/p99 same); those voices are already loaded in the bar, so it did not trigger S1b. Prefetch: 35083 sources 1.7-2.5 s, 0 bad files (GAMMA would not crash even unpatched), 55 non-44.1 kHz files silent (GAMMA music, weapon raise/lower, ash12, librarian_ksg echoes). Branch test/prefetch-sounds = dev-mt-mcp + fix; exe bin_mcpAnomalyDX11AVX_prefetch.exe.
- Prefetch fix crash test (12-02, plain Anomaly, -prefetch_sounds, one fake ogg in gamedatasounds each): empty file / non-ogg / max distance 0.05 each crash the old exe at startup (loader asserts open / ovi / max distance) and each only log one line on the fixed exe (game runs, exit 0). Plain prefetch: 18103 sources, ~0.4 s, no bad or wrong-rate files. Generator: scratchpad mkogg.py (patches the comment page + Ogg CRC).
- Merc spawn A/B (12-02, GAMMA perf_rostok, killer_sim_squad_alpha x2 at +2/+12 s, fresh launch per run, mercs fought Duty every run): first merc spawn without flag 112.8 ms (Lua 20, ~93 non-Lua) / 190.1 ms (Lua 174, weapon scripts landed on S1); with -prefetch_sounds 31.5 / 30.9 ms (Lua 21 / 18). 2nd spawn 84-131 ms in all runs = weapon first use: upgrade_rank_pricing.script:179 48-95 ms, models_reflex_*.s / models_model_alt.s shader scripts 20-37 ms, z_3dss_gamma_camo_system.get_weapon_materials 98 ms once. Also WelcomeToNetwork 30-40 ms (dynamic_news, user: ignore).
- S1d First-time weapon world model on spawn: 80-270 ms (model load, mostly 7 new VS/PS programs ~120 ms, + texture loads). With all world models prefetched (gamma.md `zz_mcp_model_prefetch`) one hitch >100 ms remains: a mod script HUD-bone call (set_bone_visible hud=true / HudItemData) on an NPC weapon loads its HUD model. Open: warm HUD models via `game.motion_exists`, or gate HUD bone calls on NPC weapons.
- S1f DONE (#903, merged upstream): GE_WPN_STATE_CHANGE cost 7-62 ms per NPC weapon = first-person hand motion lookups for the NPC weapon's hud_sect (slow cycle-name scan). Fixed by a sorted cycle-name index in CKinematicsAnimated (same winner as the old scan, thread-safe). Skipping HUD motions for NPC weapons is not possible: NPC weapon state timing, reload marks and animation choice come from those motion defs. GAMMA A/B: frames >33 ms about halved, fps/p95/p99 within noise.
- S1f-next: non-actor HudItemData() callers build the full HUD item for NPC weapons (CGameObject::add_attachment -> CHudItem visual callbacks, RefreshAttachmentVisBox(eSA_HUD), CWeapon inertion getters Weapon.cpp:971-1034, ShootingObject.cpp:329). Safe for NPC timing; measure with the diag first.
- GE_DIE 41 ms once = Lua eDeath callbacks.
Spawn diag facts:
- Branch `diag/spawn-timers` (local, not for upstream): console `spawn_diag_ms` (slow-event threshold, default 5) and `spawn_diag_hitch_ms` (frame hitch line, default 100); log prefix `[spawn_diag]`.
- Repro: GAMMA save `s1_bench` (gamma-1 slot, Cordon rookie village), game_spawn squads `*_sim_squad_*` of 8 factions (spawn distance is cut to 4.5 m there).
- ProcessSpawnEvents spawns the whole queue in one frame; antifreeze only moves model prefetch to a thread (NPC visuals are already prefetched). Sound collections and player_hud m_hand_motions live for the whole process.
- Gotchas: player_hud::load doesn't clear m_hand_motions (MotionIDs assume same slots across hands models). ID_FX_Safe has the same slow slot loop (unchanged). Never declare an empty `luabind::object` and assign a call result to it (crash in class_registry::get_registry); build it from the result.
Other spike ideas:
S2. Each game event `xr_new`s a zero-filled ~48 KB `ProcessGameEventsData` (Level.cpp:152-161, :789); each `prefetch_event` 16 KB packet is copied 4-6x per spawned object (Level.h:56-64). Fix: `NoZeroMemoryNew`, then moves. Est. 2-5 ms per burst frame.
S3. `xrLogger::Msg` calls `OutputDebugStringA` twice on the calling thread unconditionally (log.cpp:152-155). Fix: gate on `IsDebuggerPresent()`. 3 lines.
S4. bone_position warning prints a line + Lua stack per call (script_game_object.cpp:613-617, script_attachment_manager.cpp:1614, player_hud.cpp:2048); GAMMA item_weapon.update_overheat hits it every update. Only with `-dbg` + `print_bone_warnings`. Fix: once per (object, site).
S5. Remaining spawn cost (net_Spawn model duplicate, sounds, physics shell) needs an ETL trace first. Spreading spawns over frames is rejected; don't re-propose.

## GAMMA adjacent hops, 12-01 (tmp5 exe, new game, real changers, uncapped; instance gamma-1)
- Cordon/Garbage/Rostok x5: 12.1-13.3 s timeline total, Lua 7.6-7.8 s. At r__framelimit 30: 13.5-14.8 s (+0.6-1.4 s, `limiter` in precache 1.45 s). So 11-29 totals are not comparable if they were capped (cap state not recorded), and the exe differs.
- start_game_callback 3.8-4.0 s: MCM gather 2.06 s (gasmask -> ui_mcm.get) containing tasks_placeable_waypoints load_file_data 1.74 s containing DXML map_spots queries 1.65 s (al_mapspots 1.25 s): nested, not additive. D1 applies.
- bind_stalker.script:207 1.9 s = ONE call (actor first update, max 1.85 s of 60 calls), incl. Useful Idiots surge.lua buildCovers 0.7-0.8 s. NOT a per-frame cost: LT2 "x60" and throttling it every Nth frame are wrong.
- load_end_stat_memory 0.79-1.07 s per hop (LT3); precache wait_tasks 1.37-1.60 s (24-28 ms/frame, scheduler/physics split unmeasured; scheduler has no budget while dwPrecacheFrame != 0, xrSheduler.cpp:348/379); spawns 0.6-1.15 s; unload 0.62-0.69 s; geometry wait 1.2 s on Cordon.

- After LT3 removal + D1 (same route, 5 hops, one run each): total 12.71 -> 11.44 s mean; start_game_callback 3.87 -> 3.03; net_start_finish 0.89 -> 0.0; precache 4.91 -> 5.37 (game_events_spawns 0.81 -> 1.31, cause unproven: random new-game spawns or shifted work).
- Harness gotcha: a GAMMA launch can come up without mods (usvfs not hooked; 10:50 run, 51876 files, start_game_callback 0.2 s). Gate every GAMMA run on modxml_al_mapspots in the log.

## Loading (measured 11-29 with the MCP load timeline; data + summaries `perf-baseline\loadtime-2026-11-29\`, `lt_summary.py <events.json> <min_ms>`)
Warm totals Anomaly / GAMMA: startup 4.9 / 47.1 s; level change Cordon->Garbage 5.6 / 18.2 s; same-level load 4.6 / 16.0 s. Old "phase 1 = 5.7 s Lua restart" was wrong: engine Lua restart is 0.15 / 0.69 s, the rest is mod on_game_start.
GAMMA level change 18.2 s:
- LT1 start_game_callback 5.2 s (Anomaly 0.35), every load: ui_mcm gather_options 2.25 s total (MCM collects every *_mcm script; actor_status_gasmask / catsy_paw_mcm / tasks_placeable_waypoints are inside it), DXML 2.4 s (modxml_al_mapspots 1.3 s), Lua ini wrappers _g.script:1456 r_*_ex 1.2 s + :1513 r_line_ex 0.7 s self (= C++ CInifile export cost, see S2 below), _g trim/str_explode/gsplit ~1.3 s self.
- LT2 precache_frames 8.9 s = 58 fixed frames (Anomaly 2.8 s): frame_move 4.9 (scheduler_rt 2.6 s = bind_stalker.script:207 update x60 2.6 s + z_npc_footsteps 0.6 s; game_events_spawns 2.1 s), wait_tasks 3.4 s (Anomaly 0.93; unknown: GameThread / parallel LuaGC / bones, ~59 ms per frame), render 0.44 s.
- LT3 load_end_stat_memory 0.45-0.79 s per load (outermost LoadEnd runs stat_memory, x_ray.cpp:1657; also 0.2 s at main menu): pure memory-stats logging.
- LT4 net_stop: two full Lua GCs 0.18 + 0.19 s (remove_objects + net_stop) = old GC2; server_destroy_alife 0.29 s.
- LT5 alife_objects_on_register script_class_objects 0.37 s (20k objects -> Lua on_register), spawn_registry_game_graph_load 0.33 s, alife_objects_load 0.26 s, lua_restart 0.69 s (load_g_script 0.22, load_common_scripts 0.33, lua_close 0.13), hud_load_precache 0.25 s.
- First load of a session only: wait_level_load_task 1.2 s (render_level_load 1.6 s async). First MCP teleport: request_frame_rest 1.9 s + other 0.8 s = MCP harness (lua.exec / log wait), not the game.
GAMMA startup 47.1 s:
- fs_init DONE 9a073851c + fc7b81f02: GAMMA 25.8 -> 8.3 s (startup 47.1 -> 28.3-28.7 s), vanilla 249 -> 126 ms, file count identical. Left: $game_data$ 8.1 s = the one real usvfs scan of gamedata (57.9k entries). Next FS item: FS_file_list_ex per-entry CreateFile (fs_registrator_script.cpp:135).
- DXML Lua ~7.7 s (COnXmlRead x891; getElement 6.2 s total): phrase_dialogs_xml 4.0 s, hints_message_boxes_xml 2.1 s (modxml_zc_cop_side_jupiter 2.7 s), ui_texture_descr_xml 0.6 s. Ideas D1-D3 (perfwork.md) apply; slaxml self 1.8 s.
- main_menu_dialog_create 2.45 s Lua (MCM gather_options again), sound_init 3.5 s (x2), shaders_resources_load 2.0 s, specific_character_xml 1.4 s C++, environment_load 1.0 s, init_settings 0.9 s.
L2. In-process Lua bytecode cache in `CScriptStorage::load_buffer` (script_storage.cpp:772/781), keyed by buffer hash. ~80 lines, medium risk. Only worth it for load_g_script + load_common_scripts (~0.55 s GAMMA per load); may overlap the rejected "script engine re-init caching" (user's call).

## Memory
M1. `shared_str` is 16 B (extra `container_ptr`, xrstring.h:168-194) and every copy bumps a global non-atomic counter; ~29 M objects -> ~230 MB. Fix: drop the pointer, immortal container. Medium risk.
M2. `CModelPool::Discard` keeps refs-0 models with shaders/textures across levels (ModelPool.cpp:450-498). Diagnose first: VMMap + A/B with `r__clear_models_on_unload 1`.

## Cheap checks before choosing
- ETL of one spawn burst (S2/S5); Msg count per frame/load (S3/S4); `ps_r__portal_traverse_stats` in Rostok (F3/F4); `owned_transforms` size after 60 s with gasmask/canted irons (F1); VMMap per level change (M2).
- Tool gap: GAMMA radiation in Zaton kills the actor despite MCP god mode.
