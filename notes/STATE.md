# STATE (2026-12-02) Workflow: root CLAUDE.md; developers spawn no subagents, build in the foreground. Push / PR only with the user.
## Now: nothing in progress. NEXT SESSION: pick the next goal with the user (no default).
- 12-02 rebuild (user): both branches = upstream/dev-mt c61f18ba6 + merge upstream/dev d2f661179 (#914) + #915 belt fix + our layer only. No local perf / temp fixes (baseline perf + MCP).
  - dev-mt-mcp: 8bbca54a6 merge, 83f9c8219 #915, 9f7f2a89d "Add MCP layer" (squash of the old MCP history), c9d6333f2 notes. Old head pinned refs/keep/dev-mt-mcp-pre-1202 (795d212dc).
  - dev-mt-trace: 4ddec8fcd merge, 9e5025284 #915, dde31cbcd trace layer. Old head pinned refs/keep/dev-mt-trace-pre-1202 (in the trace clone).
  - Next upstream sync: merge upstream/dev-mt (and upstream/dev only if asked) into both branches as before. Both branches rewritten: origin/dev-mt-mcp is stale; a push needs --force (decide with the user).
- Deployed 12-02: bin_mcp MCP exe + _trace exe from the rebuild, db\mods pack repacked from dev-mt-mcp gamedata. C:\Anomaly\bin + user.ltx restored to the user's pre-#915-test state (bak_1201_tick); all bin / bin_mcp / db_mods_backup / user.ltx bak files and tmp5 deleted.
- PENDING upstream: #915 (branch dev-tick-fix = 4b961c994 + worktree D:\projects\xray-monolith-mcp\dev-tick-fix; keep until merged), #856 / #857.
- GAMMA = user's modlist (ZZ Texture Compressor on, prefetchers off). Never run a non-MT exe on C:\Anomaly without backing up user.ltx. Never delete refs/keep/*, the bundle, or `zc_*` / limansk_fence_test / u12r4_stuckround saves. diag/spawn-timers now only refs/keep/diag-spawn-timers.
## Queue
- Upstream PR candidates from the removed local commits (fixes.md "Removed local commits"): NPC spawn three (4ed9b9106 daadd3f36 5bb97a1c6), 6c38f8a9a, 5336dddd7; hold fc4e6e5b0. Check each applies to upstream/dev first.
- Open ideas: Lua GC headroom (F4), spawn spreading (both rejected list); ui_mcm.get save per read; mapCamAttachedSorted.Emissive never cleared; weather_fx after emissions; Cordon slow memory rise. Other FPS-dependence fixes (timeskip.md).
- Stutter Fixes mod (C:/GAMMA/mods/Stutter Fixes): disabled, needs the user's OK (perf-ideas.md).
- Port timeline to trace. Crash-fix round C7 (fixes.md, then C3 C4 C6). Spawn hitch S1d / S1f-next.
- MCP tool gaps: GAMMA game_launch "log.tail: no reply in 10 s"; log_tail `pattern` misses; log_timestamps stalls lua_exec; game_lua_profile blocks; game_spawn distance 4.5 m; playtester has no file write; game_events load_timeline ~250 KB.
