# Fixes register
Status of every fix made before the 2026-11-28 clean rebase. Old commits exist only in `D:\projects\xray-monolith-mcp\perf-baseline\old-fixes-2026-11-28.bundle` (also `refs/keep/*` here): `git fetch <bundle> refs/keep/old-dev-mt-mcp-backup:tmp`, then cherry-pick the hash. "clean" / "conflict" = how the old commit applied to dev-mt-mcp 80e2589d1. After a fix is re-applied or goes upstream, update its line.

## In upstream (nothing to do)
- RN1 MT rain dupe (#887), LD1 bump wait (#888), X1-X4 XML load (#889), C1 C2 C5 PS1 PS2 crash fixes (#890), ST4 LuaJIT GC udata walk (#892; our extra GC prefetch dd4c52261 may not be in it), ST2 CActor_OnChangedSlot actor only (#893), S1f animation cycle-name index (#903 dev, not in dev-mt yet: applied locally as cbaf7bf73 here, 1572a5895 in dev-mt-trace; identical code), G1 3DSS ADS texture pin (#899/#900, supersedes SH1), AX1 axr_main callback sort + lazy reorder (#901), leg IK root callback.

## Upstream PR open
- A-Life scheduled_time_limit (#856 dev / #857 dev-mt): merged upstream; enabled on all installs via perfmod (see gamma.md).

## Kept inside the MCP commit (must stay)
- log.cpp empty logger-queue pop guard; r__screenshot.cpp + R4 DoAsyncScreenshot fix; xr_ioc_cmd.h null-tokens guard.

## Removed local commits (dropped in the 12-02 rebuild, kept in refs/keep/dev-mt-mcp-pre-1202; user decides on PRs; never pushed)
12-02 rebuild = upstream/dev-mt + upstream/dev + #915 + MCP only. Cherry-pick a hash from refs/keep/dev-mt-mcp-pre-1202 to re-apply (data: perf-baseline\overnight-2026-11-30\log.md; tmp5 exe deleted). Each is small and independent.
- 4490e564c A8R8G8B8 DDS: PR opened 12-01 (#914; 4dda1a736 on dev). 4096x2048 70-78 -> ~11.5 ms offline incl. the swap (not 92 -> 5); in game 111 -> 40 ms, one run. Review: 924 D3DX11 comparisons equal (2D, cube, staging, LOD). GAMMA winning loose files: 424 BGRA (271 2D, 153 cubes, only 13 with >= 1 Mpx faces), 6 24-bit, 0 X8R8G8B8, 49 small unaligned BC: not worth extending. LoadInfo.Format = B8G8R8A8 is slower (136-151 ms). DX10 (R3) and D3DX LOD filtering untouched. HDR irrelevant.
- 94136da95 LoadEnd: no heap-walk memory stats (log loses `phase cmem` + stat_memory after a load; command, menu and crash stats stay) and 3f6f64b10 dxml_core findElement parses once: DONE 12-01, no PR yet, maybe later (user). Check both apply to upstream/dev first.
- 4ed9b9106 specific_character: shared data pointer cached per item. daadd3f36 spawn ini reused. 52134f131 A-Life objects in an id array (new writers of m_objects must update m_objects_by_id). Together with 5bb97a1c6 NPC create -65-70 % in GAMMA, -55-60 % vanilla (bench.lua).
- Spawn A/B 12-01, vanilla Zaton save, base 315fd4f6c, one session each, an agent running: create60 median (passes 2-10) base 34.5, 4ed9b9106+daadd3f36+5bb97a1c6 13.3, +52134f131 14.8 ms; first pass 73.0 / 65.7 / 70.4; 65k sim:object 21.9 / 18.6 / 16.9 ms; clock-jump hitches 10 / 12 / 10 (no gain shown). Array not needed: PR = the three, cherry-pick clean on upstream/dev 36780b118 (not built there).
- 6c38f8a9a luabind: static constants (clsid.X) cached in the class default table on first read (-57 %).
- ec2956d3d CInifile::line_exist one section search.
- fc4e6e5b0 owned_transforms freed when all its draw lists are empty (most review needed; growth not measured in game).
- 5336dddd7 create / teleport / kill with an invalid game vertex: log + Lua stack instead of an access violation (tested).
- f9b21b59a spawn queue sort, ac0f65742 spawn data bool (code gain, not measured alone). 5bb97a1c6 supplies text parsed once per character.

## Dropped: stability (re-apply first)
- 698808a25 shutdown heap corruption, precache_light outlives the renderer (engine.md). Conflict: only the log.cpp half survived.
- a60c8aeb7 clear fatal for saves with missing parent objects (engine.md). Redo by hand.
- 9657a2ebf + 3f7704963 LR1d cross-thread Lua entry detector (logging.md). Conflict. Only if LR1 recurs.
- Never fixed: C3 C4 C6 (logging.md), PS3 PS4 SE1-SE10 (perfwork.md "Stability"), LR1 (parked).

## Dropped: perf, clean
- Load: P1 30ababf69 CLevelGraph::vertex far-node skip (superseded by bfc8b476c); L1 076e840d0 fsgame rescan skip (in upstream #905); L2 566947d2d unlocalizer regex once; L7 c8ef8dc87 FindExInfoBasic (in upstream #905); LD3 de51beae6 restrictor border z-skip; LD5 601171129 patrol path sort once; LD6 8bd846ab4 line_exist one lookup; LD7 4918244f6 collision tree centres once; ST5 f9759b1b1 tutorials xml behind load screen.
- Frame: R1 914e55b67 grass sector test once; R2 d0c85d895 sampler slots changed-only; R5 3c4e7b710 CB dirty only on change; R7 0caae14fd vertex layout memo; R8 fc9960438 static capture; R9 abb9921e9 state cache compare; R10 081befc23 rain normalize visible only; V8 1c4e0d21e light xform skip; V9 d401d3a8d frustum force-inline; V10 67b9533b6 set_Textures clear to highest slot; U1 11b611248 pickup scan clip 25 m; U2 0d616b2af sky/envmap surface unchanged; F1 de78e126e script storage no _G scan; F2 c2ba1cc20 spatial query by ref; F4 270f7104d GetCustomStatic intern; F6 0845ecb0c auto_load missing names; F7 ff652626d pickup virtual cast; ST3 48bc276ff HUD hand cycle map.
- Lua/luabind: U3 992b64194 get_class_rep cache; U4 9ad819895 in-place small values; F8 a71489a54 ctor back reference only for wrapped classes.
- Sound (user: keep local, no PR): ST10 1c34d1443 lazy ogg open; V1v e734cc141 vorbisfile backward step.

## Dropped: perf, conflict (redo by hand)
- R3 41f943ca5 physics debug draw skip; R4 a35a406da CB slot reassign + bound list; R6 3334c5193 sampler anisotropy variants; V1 55ad6d78f set_Constants handler list; V2 d28c44918 skinning one upload; V3 5fe55b9c8 static light constant names; F5 d2975cfd8 luabind pcall error handler reuse; F10 28b8e532d xrServer ID_to_entity flat array; bfc8b476c CLevelGraph::vertex row search; dd4c52261 GC prefetch.

## Old fork PR branches (bundle refs `refs/keep/pr-<name>`, never in dev-mt-mcp)
- lua-2 script functions in one namespace walk; load-3 fewer per-line allocs in LTX parse; load-4 no section copies in DLTX evaluate (= I1); load-6 FS init stops parent walk at first registered folder (in upstream #905); load-7 cube textures keep full mip chain; load-8 unaligned BC6H/BC7 loaded uncompressed; load-9 request only remaining mips with reduced lod; cpu-1 frame limiter sleeps in menus/pause; cpu-3 xalloc default construct so containers move; cpu-4 ID_Cycle_Safe name cache (superseded by S1f); alife-1 skip saved objects whose parent failed to load.

## Never adopt again (tried, no gain or rejected)
- E1 exist() cache; LT1 mem_usage HeapWalk; L4, V4-V7, U5, U8; S1 spawn queue sort; HUD data only for the actor's weapons; skipping HUD motion queries for NPC weapons; lua-4 GC pause cvar; more in perfwork.md "Rejected".
