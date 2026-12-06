# MAP
## Work in progress / project
- Goal queue, current state → `STATE.md`
- Fixes register (merged upstream, local-only candidates, dropped in the 11-28 rebase with hashes, never-again list) → refs/keep/*, `perf-baseline\old-fixes-2026-11-28.bundle` → `fixes.md`
- Open perf ideas (F/S/SV/LT/D/M/G ids: frame, spawn and save stutter, loading, memory, GPU 4K) → data `perf-baseline\` → `perf-ideas.md`
- Perf method (benchmark protocol + baselines, tooling, profile facts, code gotchas, open candidate detail, stability candidates PS3/PS4/SE1-SE10, rejected list) → `perfwork.md`
- Upstream maintainer profile (PR rules, what gets merged/rejected, bucketing, our PR record) → themrdemonized/xray-monolith → `upstream.md`
- Trace-only fork dev-mt-trace (user-facing perf/Lua-profile/log/crash MCP) → D:\projects\xray-monolith-mcp\dev-mt-trace → `trace.md`
- Build, output, deploy, gamedata packing → `src/Common.props`, `engine-vs2026.sln`, `compressor/` → `build.md`

## Engine
- Main loop, threading, startup/shutdown, cmdline flags, multi-instance (-appdata, presence mutex, focus), silent window (-showwindow), known engine bugs (precache_light, missing-parent saves) → `xrEngine/device.cpp`, `Device_create.cpp`, `Layers/xrRenderDX10/dx10HW.cpp`, `EngineThreading.cpp`, `x_ray.cpp`, `xrCore/xrParams.*`, `xrCore/LocatorAPI.cpp` → `engine.md`
- Console, logging, crash handler/minidumps, MCP no-dialog crash paths, crash candidates C3 C4 C6, LR1, crash-fix workflow → `xrEngine/XR_IOConsole.cpp`, `xrCore/log.cpp`, `xrCore/xrDebugNew.cpp` → `logging.md`
- Lua scripting from C++ → `xrServerEntities/script_engine.*`, `script_process.cpp`, `xrGame/console_commands.cpp` (CCC_ScriptCommand) → `scripting.md`
- XML loading (CXml / TinyXML, DXML callback, CXML_IdToIndex id tables, string table) → `xrXMLParser/xrXMLParser.cpp`, `xrGame/ScriptXMLInit.cpp` (XMLLuaCallback), `xrServerEntities/xml_str_id_loader.h`, `xrGame/string_table.cpp`, `gamedata/scripts/dxml_core.script` → `perfwork.md` (profile facts, code gotchas)
- Our addon fix mod "Addon Fixes" (addonfix_* per-addon patches: perf + crash fixes; not GAMMA-specific; disabled in profile) → `C:\GAMMA\mods\Addon Fixes` → `addonfixes.md`
- GAMMA via MO2 (supervisor MO2 launch `mo2_run`/`spawn_outside_job`, usvfs, job breakaway, concurrent-launch crash, write locations, mute via options, mod differences, RAM/VRAM, model prefetch mod) → `C:\GAMMA` (MO2), `C:\Anomaly`, `mcp/anomaly_mcp.py` → `gamma.md`

- Time skips, belt artefact tick (fixed upstream #915), Safe Time Skip mod, other fps-dependent code -> `xrGame/Actor.cpp`, `EntityCondition.cpp` -> `timeskip.md`

## MCP layer (engine side)
- MCP architecture/protocol → `mcp/` (supervisor, Python), engine IPC server `src/xrEngine/mcp_server.*`, xrGame methods `src/xrGame/mcp_lua.cpp` (lua.exec) → `mcp.md`
- Combat/death/relation game events (death, hit coalescing, combat enter/switch/leave, goodwill changes) → `xrGame/mcp_combat.cpp`, hooks in `Entity.cpp` (CEntity::Hit), `entity_alive.cpp` (Die), `enemy_manager.cpp` (try_change_enemy), `relation_registry.cpp` (setters) → `mcp.md`
- Input / actions, MCP input injection (input.run, game_input) → `xrEngine/Xr_input.cpp`, `xrEngine/mcp_input.*`, `xrGame/mcp_input.cpp`, `xrGame/Level_input.cpp`, `xr_level_controller.cpp`, `level_script.cpp` → `input.md`
- Screenshots / render (MCP screenshot.begin/get, game_screenshot, game_screenshot_burst) → `Layers/xrRender/r__screenshot.cpp`, `xrEngine/Render.h`, `xrEngine/mcp_screenshot.*`, R4 `DoAsyncScreenshot` → `render.md`
- Game state (actor, level, time, new-game/faction scripts, level change, save/load files and paths; MCP state.get / game_state snapshot: mode, UI, actor, hands, target, world) → `xrGame/Actor*.cpp`, `Level.h`, `level_script.cpp`, `xrGame/mcp_state.cpp` → `gamestate.md`
- Quest state (MCP tasks.get/infos.get, game_tasks (id/active_only/compact filters)/game_infos, task_stage/info_* events, task history) → `xrGame/mcp_tasks.cpp`, `GametaskManager.cpp`, `GameTask.h`, `actor_communication.cpp`, scripts `task_manager`/`task_objects` → `gamestate.md`
- MCP-mode axr_options.ltx redirect to -appdata (user options never modified) → `xrServerEntities/script_ini_file.cpp` (`mcp_options_path`) → `gamestate.md`
- World queries (MCP world.objects/world.object, game_objects/game_object: nearby objects, kinds, bearing, los, offline alife, crosshair target, NPC story_id/active_section/logic/enemy/mental_state, door state `mcp_door_state` from ph_door logic) → `xrGame/mcp_world.cpp` → `world.md`
- Time control (MCP pause, fixed-dt frame step, time factor, game clock rate, clock jump `advance`; game_time/game_step) → `xrEngine/mcp_time.*`, hook in `device.cpp` FrameMove, `mcp_input.cpp` clock → `time.md`
- Perf measurement + Lua profiler (game_perf, game_lua_profile, perf.start/perf.report, frame phases, Lua/GC timing hooks) → `xrEngine/mcp_perf.*`, `xrGame/mcp_perf.cpp`, `xrGame/mcp_lua_profiler.cpp`, `luabind/src/pcall.cpp` (`pcall_hook`), `luajit-2/src/lj_profile.c` (gate), marks in `device.cpp` on_idle → `perf.md`
- Load timeline (startup + every level load, MCP event `load_timeline` / `[load_timeline]` log; section scopes, frame phases, Lua sampling during loads) → `xrEngine/mcp_load_timeline.*`, marks across x_ray.cpp, device.cpp, Level_start.cpp, alife_*.cpp, script_engine.cpp → `perf.md`

## MCP tools (supervisor side)
- Python MCP supervisor (instances, slots/caps, launch (default: MO2 `C:\AnomalyMO2` profile mods, DX11-AVX), log buffer, tools, crash records, hang monitor, dumps/WER, game_teleport, game_changelevel, game_save/game_load/game_saves) → `mcp/anomaly_mcp.py`, `mcp/setup_wer.ps1`, `mcp/README.md`, `.mcp.json` → `supervisor.md`
- Scenario tools (game_spawnable/game_spawn/game_give/game_actor/game_kill/game_release/game_weather/game_emission: spawn items/monsters/squads, inventory, actor stats, weather/time, surge/psi-storm) → `mcp/anomaly_mcp.py` block `scenario tools` (`SC_*` Lua chunks); game scripts `ui_debug_main`, `sim_squad_scripted`, `level_weathers`, `surge_manager`, `psi_storm_manager`; cheats g_god/g_unlimitedammo/g_infinite_mag/g_norecoil (`console_commands.cpp` MCP block, `Actor_Flags.h`, hooks `CWeapon::FireTrace`, `CActor::on_weapon_shot_start`) → `scenario.md`
- UI driving (virtual MCP cursor, input.run cursor step, ui.tree, game_ui / game_ui_click, talk: ui.talk / game_talk, inventory cells, main menu / options / PDA quirks) → `xrGame/UICursor.*`, `xrGame/mcp_ui.cpp`, `xrEngine/mcp_input.*` (cursor op), `mcp/anomaly_mcp.py` block `UI tools` → `ui.md`
- Wait / sync primitive (game_wait: conditions on events, log, state, objects, Lua, time; fail_on; push wake + batched polls; lua.exec quiet) → `mcp/anomaly_mcp.py` block `game_wait`, `xrGame/mcp_lua.cpp` → `wait.md`
- Navigation (AI map / game graph queries, nav overlay, top-down nav map, move_to with doors, aimed use, aimed shooting, engage core: move_to auto-engage + idle guard, hunt; MCP nav.*, game_nav / game_nav_map / game_move_to / game_use / game_shoot / game_guard / game_hunt / game_clear_area) → `xrGame/mcp_nav.cpp`, `level_graph*.h`, `graph_engine.h`, hook in `Level.cpp` OnRender, `xrEngine/mcp_input.*` (set_driver/hold_key), hit hook in `Entity.cpp` (`g_mcp_on_hit`) → `nav.md`
