# Console, logging, crashes
- Console exec: `CConsole::Execute(LPCSTR)` XR_IOConsole.cpp:851 -> ExecuteCommand :681; ExecuteScript :876.
- Command registration: CMD1..CMD4 macros xrEngine/xr_ioc_cmd.h:4; game cmds in `CCC_RegisterCommands` xrGame/console_commands.cpp:2647.
- Log capture: `xrLogger::AddLogCallback/RemoveLogCallback` xrCore/log.h:23,36; `void(*)(const char*)`, called per line in `InternalPrintRecord` log.cpp:402 on the logger thread under `logCallbackGuard`: must not block, never call Msg from it.
- Log file: `<ApplicationName>_<UserName>.log` in `$logs$` (log.cpp:331-342); previous renamed to `.bkp`.
- Gotcha: `FlushLog` log.cpp:255 is async (signals the logger thread); real flush is `InternalFlushLog` :244. `xrLogger::FlushLogSync()` prints and flushes on the calling thread.
- `xrLogger::InitLog` runs inside `Core._initialize`; the earliest callback point in xrEngine is right after it. Callbacks see lines only when the logger thread prints them (no replay).
- Race: `InternalPrintAllRecords` checks empty then releases the lock, so two printers could pop the last record; `InternalPrintRecord` re-checks empty under the lock (our fix, kept in the MCP commit). Still unsynchronized (never seen): two printers writing the file at once, `InternalCloseLog` vs the log thread.

## Crash handling
- Build defines NO_BUG_TRAP + USE_OWN_MINI_DUMP (build_config_defines.h:25-26) -> live filter is `UnhandledFilter` xrDebugNew.cpp:804. `xrDebug.cpp` is excluded from DX11-AVX; only xrDebugNew.cpp is live.
- Crash sequence (non-MCP): SetImmediateMode, format_message, crashhandler, LogStackTrace, FlushLog, save_mini_dump, MessageBox, CONTINUE_SEARCH.
- Minidump: `save_mini_dump` xrDebugNew.cpp:664; `<App>_<Core.UserName>_<ts>.mdmp` in `$logs$` (Core.UserName is "player"), ~260 KB.
- Crash hook: `Debug.set_crashhandler(void(*)())` is a single slot already used by the console (DumpConsoleVariablesOnCrash): chain, don't replace.
- MCP mode in xrCore = `strstr(GetCommandLine(), "-mcp_port")` (`mcp_mode()`); `xrDebug::_initialize` then sets `WerSetFlags(WER_FAULT_REPORTING_NO_UI)`. Don't set SEM_NOGPFAULTERRORBOX (skips WER LocalDumps).
- MCP crash paths (no MessageBox/ShowWindow): `backend` (FATAL/R_ASSERT/fail/purecall/abort/invalid-param) -> info, own dump (code 0xC0000420), handler, FlushLogSync, TerminateProcess(1). `UnhandledFilter` -> `mcp_unhandled`: reason (code, AV op/address, module+offset), stack, dump, handler, flush, CONTINUE_SEARCH so WER writes its dump; exit code = exception code. `do_exit` -> exit 1.
- `mcp_enter_crash`: the first crashing thread reports; a re-entrant crash on it terminates at once, other threads sleep 30 s then terminate.
- `Debug.crash_reason()` / `crash_stack()` / `crash_dump()` hold the crash state for the handler.
- Not suppressible: crashes that bypass our filter (fastfail, DLL-replaced filters) only get WER (no UI thanks to WerSetFlags).
- Gotcha: a crash after `xrCore::_destroy` makes the handler crash again (`printLuaStack` -> `ai()` re-creates CAI_Space on a dead pSettings); the first exception is then in `.exr -1` / other thread stacks.

## Dump analysis
- cdb ships in the WinDbg Store app: `C:\Program Files\WindowsApps\Microsoft.WinDbg_<ver>_x64__8wekyb3d8bbwe\amd64\cdb.exe`. `cdb -z <dmp> -y <exe dir> -i <exe dir> -c ".lines -e; .exr -1; .ecxr; kn 40; .frame N; dv /t; q"` (+ `srv*<cache>*https://msdl.microsoft.com/download/symbols` for system symbols). Needs the matching exe+pdb (`lmvm AnomalyDX11AVX` timestamp).
- Heap corruption: `!analyze -v` bucket (e.g. BlockNotBusy_DOUBLE_FREE), `dt ntdll!_HEAP_FAILURE_INFORMATION <ExceptionInformation[0]>`.
- MCP slot dumps: `.mcp-run\<slot>\dumps` (`xray_player_*.mdmp` = engine, `AnomalyDX11AVX.exe.<pid>.dmp` = WER full, `launch_timeout_*` = hang). The slot .log is overwritten by the next run.

## Crash candidates (open)
- Frame model: GameThread game logic never overlaps main game logic; only render / particles / bones / Lua GC overlap.
- C3 (MT-only, verified by code) Level_load.cpp:41-44 resets the CHARACTER_COMMUNITY/RANK/REPUTATION/MONSTER_COMMUNITY tables on the level_load worker while main continues the A-Life load until level_load.wait() (alife_update_manager.cpp:313): a lazy table() build on main in that window = UAF / double build. Fix: reset on main before run / after wait.
- C4 (MT-only) parallel Lua GC runs __gc destructors on a worker during render: ScriptLight, ScriptGlow, CScriptParticles, CScriptSound. Fix: defer native release to a main-thread queue. Test: psLua_ParallelGC off.
- C6 same-level quickload: Device.LuaGC cleared before the same-level branch (Level_network_messages.cpp:315-329) -> parallel GC off for the session; remove_objects leaves spawn/prefetch queues (suspected stale spawns).
- Stale physics effector UAF (code read): CPHObject::step (PHObject.cpp:210-218) and CPHWorld::StepTouch (PHWorld.cpp:462-490) collide then empty() without Apply -> body user data keeps slot 0 for the next body.
- Not fixed (user decision): reviving a dead NPC via set_health_ex leaves it unregistered from its agent manager; CBaseMonster::ChangeTeam has no dead check.
- Suspicions: CSheduler::Unregister spin on self-unregister (hang); static prefetch_thread_signal closed by the old thread (Level.cpp:84/583/107).
- Benign noise: `StopScriptAnim invalid script_anim_part 255` on every load (vanilla actor_effects calls stop_hud_motion with no anim; warning only with print_bone_warnings). Fix would be: skip the warning when part == u8(-1).
- Ignore `fatal_ctd_save_*` saves in MCP slots (mostly the user's mod development).

## LR1 (parked by the user)
- Once in GAMMA (save l09_deadcity, 11-27): AV in script_storage.cpp:1099 with a second thread inside the same lua_State. Suspected: upstream dev-mt parallel level load (alife_graph_registry.cpp:69 level_load.run(Level().Load)) overlapping the main-thread on_register Lua loop. 300 load loops with the LR1d detector (fixes.md) found nothing. Fix idea: run Level().Load synchronously there, or level_load.wait() before on_register.
- On a repeat: note date, install, save, log tail and dump path here, then reopen.

## Crash-fix workflow
- One goal = one commit. The developer writes a repro (lua_exec snippet or scratch script, in the scratchpad); playtest A on the unfixed build (must crash) -> deploy fixed -> playtest B (same steps, no crash). No repro possible -> read-only review against upstream dev + dev-mt + a smoke playtest.
- Use-after-free repros need memory reuse (e.g. 2000 script_light()) and several cycles. MCP mutes effects (snd_volume_eff 0) -> sound repros must raise it. A deterministic hook into a load needs a loose script (every A-Life load rebuilds the Lua state); lua_exec works on a paused load screen.
- "Before" exe without one commit: detached worktree + `git revert --no-commit`, deploy to `C:\Anomaly\bin_<tag>`, game_launch(exe=...).
- Load-loop testing: console `load` of a same-level save skips the level reload; `load` from the menu fails (use `start server(<save>/single/alife/load) client(localhost)`). -appdata under a long path makes the exe exit 1 with no log: use a short dir like `C:\Anomaly\appdata_loop`.
- Crash triggers: AV = lua.exec `require("ffi").cast("int*",0)[0]`; FATAL = `system_ini():r_string("no_such_section_xyz","x")`; hang = `while true do end`.
