# Performance work: method, facts, gotchas
Per-fix status and commits: `fixes.md`. Open ideas from the last profiling run: `perf-ideas.md`. Rules for perf goals: auto-memory perf-goal-rules.

## Benchmark protocol
- Fresh launch with `exe=`, load a fixed save, `r__framelimit 0`, guard off, 60 s warm-up, then game_perf windows; record object/NPC counts before/after (FPS gained by fewer NPCs = invalid). Saves live in the slot appdata: `performancetest` (vanilla-1) / `gammaperftest`, `s1_bench`, `perf_cordon/rostok/zaton` (gamma-1). Import into another slot with game_saves(import_from=).
- A/B = alternate builds (3 off / 3 on), compare only within one session (absolute fps drifts between sessions, once by +60 % unexplained). No agents or builds running; GAMMA: one instance only. Noise: fps ~3 %, function self time 3-5 %.
- GAMMA at test settings can be GPU-limited: judge CPU work by frame ms minus present.
- GAMMA psy gotcha: god mode doesn't stop arszi_psy; the actor dies ~20 s after load (dead actor = bogus fps). Pin it after every load: `debug.getupvalue(arszi_psy.set_psy_health, 'psy_table')` and give it a metatable returning `actor_psy_health = 1` (a plain no-op override still lets the actor die).
- `performancetest` starts with the tutorial_sleep sequencer active: `game.stop_tutorial()` after load.
- Load timing: `game_launch(keep_shader_cache=true)`, discard run 0 (cold cache), phases from main-thread markers anchored to the `Game started:` log line. MCP deletes the shader cache every launch by default (GAMMA menu 22.5 s warm vs 25.5 s cold).
- Baselines (11-21/25, for scale only): plain ~270 fps / 3.7 ms, GAMMA ~130 fps / 7.7 ms; GAMMA start -> menu ~30 s (FS init 15 s = usvfs), new game ~34 s, save load ~19 s; plain 4.8 / 10.1 / 5.7 s.
- Bar baseline 12-02: plain 229 fps / 4.4 ms, GAMMA perf_rostok 141 fps / 7.1 ms (data `perf-baseline/bar-2026-12-02/`).
- 4K baselines 12-02 (RTX 2080 Super, GAMMA default preset, Rostok street; saves perf_rostok_4k_minpop (gamma-1) / perf_rostok_4k_vanilla (vanilla-1)): GAMMA ~50 fps GPU-bound, GPU ~19-20 ms of which SSFX combine ~10.4 ms (ao 2.1, sss 2-2.7, il 1.9, ssr 1.5), sun ~4.7 ms; vanilla 164 fps / GPU 6 ms. Ablation GAMMA: AO off -2.3 ms, IL off -1.7, sun off -3.2, sunshafts off -1.0; AO/IL res and ssfx_sss 0 = noise. Tool: `r__gpu_timeline 1` + `gpu_timeline log`. Vector cvars: `ssfx_ao 2,0,0.5,1.5`.

## Tooling
- CPU sampling without admin: `VSDiagnostics.exe start <id> /attach:<pid> /loadConfig:AgentConfigs\CpuUsageHigh.json` ... `stop <id> /output:x.diagsession` (VS Team Tools\DiagnosticsHub\Collector); the .diagsession is a zip with an .etl; `xperf -i x.etl -o dump.txt -symbols -a dumper -stacktimeshifting` with `_NT_SYMBOL_PATH` = exe folder. Dumps ~15 MB/s: delete after. CpuUsageLow (100 Hz) is too coarse for spikes.
- The old ETL parse scripts (etl_profile / etl_hitch / etl_focus) are gone; re-create when needed (per-thread self/inclusive, frames >= 16 ms with call path).
- A VSDiagnostics session dies when the shell that started it exits: the arm script must wait for a stop flag and stop it itself. PowerShell `>` writes UTF-16 (use WriteAllText). Never pipe MSBuild into Select-Object -First (orphans cl.exe, pdb locks).
- Temporary instrumentation: exact-string edits, revert with `git checkout -- file` (whole-file rewrites turned CRLF into LF). After restoring a file MSBuild may skip the recompile: touch it, check `grep -c -a "<marker>" exe` = 0.
- "Identical output" proof: temporary build running old + new side by side with mismatch counters, then the final build.
- game_launch waits 120 s for the MCP port: an instrumented GAMMA startup must stay under that. GAMMA launches sometimes fail once ("no mcp_port file", or mod content missing right after the previous game stopped): wait ~8 s and relaunch.
- game_perf blocks the tool call: schedule actions inside the window with Lua CreateTimeEvent or game_input wait=false.
- Profile artefacts to ignore: `prof_report` / `build_report`, `components` / `level_path` (game_move_to planning), the first 3 s after a load (collectgarbage in game_loaded, HUD texture apply_load).
- Developer briefs for perf goals: code + build, no commit; the coordinator measures, then commits or reverts. Give the absolute repo path.
- Gamedata for tests: pack in a short dir (xrCompress hangs on a hidden fatal dialog with a long path and needs `-db`), swap `C:\Anomaly\db\mods\00_modded_exes_gamedata.db0` with a backup, restore after.
- Offline LuaJIT for script benches: `C:\Users\vacwave\AppData\Local\Programs\LuaJIT\bin\luajit.exe`.

## Profile facts
- CLevel::OnRender ~63 % of main, FrameMove ~30 %. Main-thread Lua 6 % plain / 20 % GAMMA (mostly mod actor_on_update listeners; GAMMA has ~730, 564 = one closure per online anomaly in drx_da_main).
- GAMMA FS init: directory enumeration through usvfs (7426 dirs in 11-21; 25.8 s on 11-29). Engine-fixable in part: fsgame.ltx makes Recurse scan each gamedata dir 2-4x (fixed by #904/#905).
- GC: parallel LuaGC task runs ~5 full cycles/s; implicit GC steps on main ~5 % (GC pacing out of scope).
- ~89 % of CXml::Load is DXML Lua.
- wait_tasks = main waiting for the LuaGC step and the GameThread (ProcessStep 55-64 %, net_Update 20 %, A-Life 7-10 %).
- Out of scope (not engine-fixable or threading): usvfs, first A-Life update wait per load, level-load worker waits, mod Lua in the first actor update (up to 4 s GAMMA), HOM on main, frames with main descheduled.

## Code facts and gotchas
- A second luabind Lua state exists (renderer `LSVM`, ResourceManager_Scripting.cpp); per-state luabind caches must bind to the game state explicitly. The level_load task runs shader-VM Lua all through a load.
- `vs_to_layout` is keyed by the signature blob; `_DeleteVS` erases that signature's layouts from every declaration.
- dx10ConstantBuffer keeps a CPU copy; `AccessDirect` always marks dirty and callers must write before the next Render. New writers of `m_a*Constants` must rebuild `m_aBoundCBuffers`.
- textures_ps/vs/gs/hs/ds/cs are written only by CBackend::Invalidate and set_Textures. light::m_xform inputs are snapshotted in m_xform_in.
- New writers of `xrServer::entities` must go through `entity_Insert`.
- `smart_cast<T*>(CObject*)` falls back to RTTI unless smart_cast.h has a specialization.
- LTCG does not inline medium loop functions across libraries: check with dumpbin /disasm. `IC` = inline, `ICF` = __forceinline.
- lua_pushstring / lua_newuserdata run lj_gc_check: removing one from a hot path moves the GC step, it doesn't remove it. `<intrin.h>` clashes with lj_def.h in LuaJIT C files.
- VERIFY / THROW are no-ops in DX11-AVX xrGame (Release-AVX has no USE_VERIFY_IN_RELEASE; only Verified* configs do; checked 12-01: their strings are not in the exe).
- CInifile section names are not always lowercase (DLTX fallback parents keep case); section_exist matches exactly.
- Loading frames return from on_idle before FrameMove / render / limiter. g_bootComplete is FALSE from LoadBegin to destroy_loading_shaders.
- Level collision build (CDB::MODEL::build_tree) is a ~1.2 s concurrency-runtime task.
- `CUISequencer::Start` keeps game_tutorials.xml in a function static (once per process).
- GAMMA hide_grip_gl.script calls set_bone_visible(hud=true) for every weapon that comes online -> builds a HUD item each time. get_shaders(true) / get_default_shaders(true) build HUD data for any CHudItem, NPC-held too.
- First weapon draw after a load loads the HUD model on main (`CHudItem::HudItemData` -> `attachable_hud_item::load`).
- After X4, TinyXML only sees DXML output (malformed raw XML that slaxml reads now loads; user-approved). The DXML round trip is not identical to raw input (attr values with spaces truncated, comments dropped). GAMMA ships its own dxml_core / slaxml.
- 3DSS: switcher z_3dss_shader_switcher.script swaps scope parts to models\transparent_hud on zoom in (0.1 s timer) and back on zoom out. Only parts listed in ads_shader_textures.ltx swap. Overwriting game_object.set_shader from Lua crashes. ADS from Lua: level.press_action / release_action of kWPN_ZOOM. GAMMA's scope textures (~2.7 GB with bumps) must never all be preloaded.
- DX11 CTexture first bind of a new texture blocks main for the whole disk read. ref_shader::create builds the new shader before releasing the old (protects only shared textures).

## Code-read detail behind open candidate IDs (estimates, GAMMA)
- T1 thunderbolt models shared per .dm name (dxThunderboltDescRender.cpp:9-21) ~0.55 s startup. P1i skip DLTX cache copy for one-shot inis (Xr_ini.cpp:562/566) <=0.2 s. I1 DLTX EvaluateSection/InsertIntoDATA copies -> moves. H1 TestDX11Present without window/swapchain ~0.2 s plain.
- D1 findElement/checkElement getElement twice per element (~110 map_spots queries) ~0.7-1 s per pass; D2 slaxml.script:76 gsub backtracks ~1 s startup; D3 slaxml:70-72 closure per attribute 0.3-0.5 s.
- S1 FS_file_list_ex rescan of $game_scripts$ each load (axr_main:309, LocatorAPI.cpp:603-615) ~0.5 s/load; S2 3 binary searches per Lua ini read -> per-thread last-section cache ~0.3 s/load; LB1 luabind is_class_object pushes "__luabind_class" per argument check (object_rep.hpp:118).
- GC1 GC stopped during script init then one collect 0.5-0.8 s/load; GC2 net_Stop double collect_all_garbage 0.3 s (both behaviour changes).
- E2 CSoundCollection ctor tries suffixes 0..63 -> one lower_bound range scan. SV1 full $game_saves$ rescan after every save (console_commands.cpp:1213).
- IG1 ImGui renders empty draw data every frame (imgui_base.cpp:184-187). WM1 wallmark VPack O(n^2) dedup (xrCDB_Collector.cpp:9-17) ~10 ms of an explosion frame. SM1 str_container::dock per frame (callers: perf-ideas F2).
- AI1 synchronize_location for offline objects off the AI mesh (alife_dynamic_object.cpp:102-104) -> early return; AI2 guess_vertex_id 81 lower_bounds (level_graph.cpp:422-427); AI3 Vision::o_trace q_ray when vis is already below threshold (Feel_Vision.cpp:267-298); AI5 try_switch_online smart_cast RTTI. alife.ltx process_time is compared in the wrong unit -> switch pass has no time limit (behaviour change, overlaps #856/#857).
- SN1 sound refill size follows the last started target (SoundRender_TargetA.cpp); SN2 6 uncached alSource calls per target per frame; RP1 _RayPick dynamic q_ray uses full range after a static hit + heap vector per call (xr_area_raypick.cpp:170).
- Other open stutters: Lua shader scripts (models_*.s) 32-67 ms on first use; `CTexture::apply_load` loads a UI texture synchronously at first draw (~90 ms); mod polling via level.add_call -> CPHScriptCondition (dynamic_news_manager 30 ms once per session; user: ignore).

## Stability candidates (C3/C4/C6 detail in logging.md)
- PS3 NaN positions: box collider walks the whole tree, no NaN guard in force_set_position / set_actor_position / set_npc_position (xrCDB_box.cpp:121-130). PS4 GetMaterialIdx returns size() on a miss, unchecked in release (GameMtlLib.h:351-362).
- Script exports to guard (log and skip): SE1 CMapLocation::LoadSpot unknown spot type (map_location.cpp:135); SE2 add_pp_effector / add_cam_effector missing file -> fatal (806 GAMMA calls); SE3 effector/actor exports without g_actor check (level_script.cpp); SE4 alife():create missing section / bad spawn id / create_ammo non-ammo; SE5 set_switch_online/offline unknown id; SE6 MakeItemActive / move_to_ruck / move_to_slot unchecked (m_slots OOB write, Inventory.cpp); SE7 item_in_slot no upper bound; SE8 nil args in relation/goodwill/money exports; SE9 bone API Visual() unchecked + bone_id bounds; SE10 (MCP) community_name(-1) fatal in mcp_combat.cpp:81-85. THROW/VERIFY are no-ops in release xrGame.
- Side findings: UITextureMaster sh_pair::operator< not a strict weak ordering; CTexture flag bitfields written by worker + main; str_container refcounts non-atomic; CDialogHolder::OnFrame updates a StartMenu dialog twice per frame.

## Rejected (behaviour change or no gain)
- E1 exist() cache (-11 % per call only, no frame gain), precache frame count, script engine re-init caching, spawn batching / spreading spawns over frames, GC pause tuning, functor cache, overload-match skip, fewer HUD rays, RenderPacket sort changes, skipping set_States, partial CB upload, tree benders skip, HOM, larger grass batches, hoisting grass alpha fade, background Lua state, preloading all 3DSS scope textures, Meatchunk's model prefetcher (stale for GAMMA, gamma.md).
