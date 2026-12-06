# Fixes register
Old commits live only in refs/keep/* (here) and `perf-baseline\old-fixes-2026-11-28.bundle`: cherry-pick the hash (bundle: `git fetch <bundle> refs/keep/old-dev-mt-mcp-backup:tmp`). Update a line when a fix is re-applied, goes upstream or is dropped.

## In upstream (nothing to do; 28 merged, 0 open as of 12-03)
- Frame/load/crash: #887 #888 #889 #890 #892 #893 #899/#900 #901 #903 #904/#905 #914 (A8R8G8B8 DDS) #915 #916 (prefetch_sounds bad-file fix) #856/#857 (A-Life time limit, values via perfmod, gamma.md).
- 12-03: #918 profile cache + preload, #919 skip NPC weapon HUD model, #922 shader compile/creation guard split, #923 S3 OutputDebugString gate + LT3 load-end memstats only with -dbg. #918/#919 are dev-only upstream: cherry-picked into dev-mt-mcp + dev-mt-trace.

## Kept inside the MCP commit (must stay)
- log.cpp empty logger-queue pop guard; r__screenshot.cpp + R4 DoAsyncScreenshot fix; xr_ioc_cmd.h null-tokens guard.

## Local-only candidates (refs/keep/dev-mt-mcp-pre-1202; never pushed; user decides on PRs)
- 3f6f64b10 dxml_core findElement parses once (= perf-ideas D1).
- 6c38f8a9a luabind static constants (clsid.X) cached on first read (-57 %). ec2956d3d CInifile::line_exist one section search.
- fc4e6e5b0 owned_transforms freed when all its draw lists are empty (F1; most review needed).
- 5336dddd7 create / teleport / kill with an invalid game vertex: log + Lua stack instead of AV (tested).
- f9b21b59a spawn queue sort, ac0f65742 spawn data bool (unmeasured alone).
- Sound (user: keep local, no PR): ST10 1c34d1443 lazy ogg open; V1v e734cc141 vorbisfile backward step.
- Superseded, don't re-apply: 4490e564c (= #914), 94136da95 (= #923 LT3), 4ed9b9106/daadd3f36/5bb97a1c6 (= #918), 52134f131 A-Life id array (not needed).

## Dropped in the 11-28 rebase (bundle hashes)
- Stability, re-apply first: 698808a25 shutdown heap corruption (precache_light, engine.md; only the log.cpp half survived); a60c8aeb7 clear fatal for saves with missing parents (engine.md; redo by hand); 9657a2ebf + 3f7704963 LR1d cross-thread Lua detector (only if LR1 recurs).
- Never fixed: C3 C4 C6, LR1 (logging.md); PS3 PS4 SE1-SE10 (perfwork.md "Stability").
- Perf, applies clean: LD3 de51beae6, LD5 601171129, LD6 8bd846ab4, LD7 4918244f6, ST5 f9759b1b1, L2 566947d2d; frame R1 914e55b67, R2 d0c85d895, R5 3c4e7b710, R7 0caae14fd, R8 fc9960438, R9 abb9921e9, R10 081befc23, V8 1c4e0d21e, V9 d401d3a8d, V10 67b9533b6, U1 11b611248, U2 0d616b2af, F1 de78e126e, F2 c2ba1cc20, F4 270f7104d, F6 0845ecb0c, F7 ff652626d, ST3 48bc276ff; Lua U3 992b64194, U4 9ad819895, F8 a71489a54.
- Perf, conflicts (redo by hand): R3 41f943ca5, R4 a35a406da, R6 3334c5193, V1 55ad6d78f, V2 d28c44918, V3 5fe55b9c8, F5 d2975cfd8, F10 28b8e532d, bfc8b476c CLevelGraph::vertex row search, dd4c52261 GC prefetch.
- Old fork PR branches `refs/keep/pr-<name>` (bundle): lua-2, load-3, load-4 (= I1), load-7, load-8, load-9, cpu-1, cpu-3, alife-1.

## Never adopt again (tried, no gain or rejected)
- E1 exist() cache; mem_usage HeapWalk; L4, V4-V7, U5, U8; S1 spawn queue sort; skipping HUD motion queries for NPC weapons; lua-4 GC pause cvar; F6 apply_lmaterial static-only (no gain, 12-03); F9 CObjectList workload vector (negligible); more in perfwork.md "Rejected".
