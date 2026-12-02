# Engine loop, threading, startup
- Frame: `CRenderDevice::on_idle` device.cpp:331 -> `FrameMove` :662 runs `seqFrame.Process` on main :717; then secondary_tasks, `seqRender` :526, `secondary_tasks.wait()` :543.
- Main-thread per-frame hook: `Device.seqFrame.Add(this)` (see GamePersistent.cpp:95) or `Device.AddSeqFrame(f,false)` (`true` = MT list, not for game work).
- Gotcha: `GameThread` (EngineThreading.cpp:124) is a background task running the scheduler, seqParallel, seqFrameMT and parallel Lua GC: Lua is not main-thread-only.
- Task groups are MSVC PPL `concurrency::task_group` (xrCore/_thread_types.h:18), not TBB.
- Startup: WinMain x_ray.cpp:1271 -> WinMain_impl :971 -> Core._initialize, InitEngine, InitConsole, Startup :589 (Device.Create, Init_Discord = model for a service thread, Device.Run; shutdown after Run returns, destroyEngine).
- Flags: raw `strstr(Core.Params, "-start ")`; typed `ECoreParams` xrCore/xrParams.h, `Core.ParamsData.test(...)`. Core.Params is lowercased; WinMain's lpCmdLine keeps case and exists before Core._initialize.
- `-appdata <dir>`: `xrParams::GetAppDataArg` (quoted for spaces, `_fullpath`-normalized); applied in `CLocatorAPI::_initialize` at `$app_data_root$`, so logs, saves, user.ltx, shaders_cache follow it.
- Presence mutex (`NO_MULTI_INSTANCES`) = crc of exe dir, chained with the `-appdata` path. A blocked instance exits silently with code 0.
- Focus loss: `CRenderDevice::OnWM_Activate`; `g_always_active` or `-mcp_port` keeps `b_is_Active` TRUE (not in exclusive fullscreen). `b_is_Active` gates rendering; `dwFrame` advances anyway.
- The main thread blocks while a level loads, so MCP calls get no reply until it finishes.
- Level start without UI: `-start server(all/single/alife/new) client(localhost)` loads `fake_start`; a save: `-start server(<save>/single/alife/load) client(localhost)` (`-load <save>` fails: ALife not started).

## Silent MCP window
- `Device.IsSilent()` = `-mcp_port` without `-showwindow`. Window created, then `SW_SHOWMINNOACTIVE` + `b_is_Active = TRUE`; no splash.
- Window changes go through `CRenderDevice::SetWindowStyle` (keeps WS_VISIBLE|WS_MINIMIZE when silent), `SetWindowRect` (silent: SetWindowPlacement of the restored rect, passes `after` so HWND_NOTOPMOST is applied) and `UpdateClientRect` (silent: no ClipCursor).
- MCP runs add WS_SYSMENU|WS_MINIMIZEBOX to borderless styles (Win+Down / taskbar minimize work).
- Silent mode clamps fullscreen to borderless and skips SetForegroundWindow/SetActiveWindow, ClipCursor and DXGI `ResizeTarget` (it restores+activates a minimized window).
- Rendering never checks IsIconic/occlusion (DXGI_STATUS_OCCLUDED ignored). `Device.dwRenderedFrames` counts presented frames.
- Only non-crash dialog: dx10HW "Failed to initialize graphics hardware"; skipped in MCP mode (exit 1).
- Gotcha: while the game window has focus, DirectInput's exclusive mouse swallows real clicks (taskbar clicks do nothing); keyboard works.

## Known engine bugs (fixes dropped in the rebase, see fixes.md)
- Shutdown heap corruption: quitting within the 60 precache frames after an in-level save load (`restart_simulator` -> `Device.PreCache(60)`, the only PreCache with a level and no loading events, so the only one creating `precache_light`, device.cpp) leaves the light to static destruction after `RImplementation` is gone -> double free, exit 0xC0000374. Old fix: drop it in `Startup` right after `Device.Run()`/`mcp::stop()`, before the spatial DBs are deleted (releasing it in `CRenderDevice::Destroy` AVs on the deleted spatial DB). Likely seen again 11-30 (not traced): save load + immediate quit exits 0xC0000374 on MT, 0xC0000005 on non-MT, with and without #905.
- Save/mod mismatch: `CALifeObjectRegistry::get_object` skips objects whose section is missing (`! Can't create entity`), their children keep a dangling ID_Parent and `register_object` dereferences the null parent (AV). Old fix: a clear `Debug.fatal` naming item, id, section and missing parent id (alife_simulator_base2.cpp).
- Seen once, not reproduced: shutdown double free in `~CModelPool` (`Registry`/`Pool` are changed without a lock, only `Models` has ModelsLock).
- FS init (#904/#905 upstream, 9a073851c, LocatorAPI.cpp): during init Recurse records fully scanned folders + archive count (`m_init_scanned`); an fsgame line skips Recurse only for that exact folder string with no archive registered since. Exact strings: paths are "c:/anomaly\gamedata\..." (fsRoot generic_string); a line written with "/" is not skipped. $app_data_root$ lines are rescanned on purpose (archives come after).
- FS listing uses FindFirstFileExA (FindExInfoBasic, LARGE_FETCH) mapped to `_finddata64i32_t` like the UCRT (NORMAL attrib -> 0, size low, local time_t via _mktime64). `.xrignore` comes from the listing (folder and contents not registered). Register parent walk stops at the first existing ancestor only while !flReady (runtime erases / file_rename break the invariant).
- Per-path timeline: xrCore `g_fs_init_path_names/ticks/count`, added under fs_init in x_ray.cpp via `mcp_load_timeline::add(..., parent)`. Adds ~36 startup sections (cap 256). Children don't sum to fs_init ($app_root$, fsgame read).
- FS rescan rule (fc7b81f02): an fsgame line rescans a scanned folder only if an archive registered since has entries under it (`archives_touch`: m_files prefix range, vfs >= archive index); rescans only matter so loose files win over later archives (Register = last wins). GAMMA has archives inside gamedata\db (HDMutants.db0, LOD No Leaves.db0) registered mid-$game_data$ scan, after anims/configs (alphabetical). Loading gamedata\db archives after loose files would invert loose > archive; loading them first is equal except loose files in unlisted folders before "db".
- `append_path` / `rescan_path` from Lua run after init, so the rescan skip and parent-walk stop never apply; checked 11-30 with open PRs #880 (FS_Path to Lua) and #875 (lfs.dir) on MT / non-MT: same results with and without #904/#905.
- `Register` copies the name into a string256: a path over 255 chars (deep appdata + shader cache) is a fatal invalid parameter. Keep test appdata paths short.
- FS file count includes `$app_root$` = bin dir: extra exes in bin_mcp change "FS: N files cached" by 1 each (compare counts with the same bin_mcp contents).
