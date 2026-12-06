# STATE (2026-12-03) Workflow: root CLAUDE.md. Push / PR only with the user.
## Upstream sync 12-03 (done)
- All our PRs merged: #918/#919 (dev), #922/#923 (dev-mt). No open upstream PRs.
- dev-mt-mcp: merged upstream/dev-mt cf87906e7 (4a81b8209) + cherry-picked dev-only #918 bf3d41d48, #919 53b4cf9a1, #920 ImGui.SetMouseCursor 6c1ee751e (conflict: alife_simulator.cpp includes, kept both). Built, deployed to bin_mcp 13:06. Pushed to origin 12-03 (6c1ee751e).
- dev-mt-trace: same merge + cherries (128123841, e83c34958, a17949598). Built, deployed as bin_mcp\AnomalyDX11AVX_trace.exe 13:08.
- Next sync: when upstream merges dev into dev-mt, the three cherries become duplicates (should merge clean).
## Cleanup 12-03
- Notes trimmed 12-03: perf-ideas = open ideas only; fixes = merged / local-only / dropped hashes; timeskip condensed (#915 upstream); Safe Time Skip mod is disabled in the modlist.
- Removed worktrees/branches build-dev-mt-918-919-922, dev-npc-spawn-perf, dev-npc-hudmodel-fix, dev-mt-shader-prefetch, dev-mt-skip-debug-work (local + origin). origin now only dev-mt-mcp (+ default branches).
- Deleted bin_mcp _skipon/_skipoff A/B exes, D:\pk922, D:\xrpk. bin_mcp = AnomalyDX11AVX (MCP) + _trace only.
- Kept: C:\Anomaly\bin\AnomalyDX11AVX.exe = user's old play build (upstream 673e1d1b2 + our PRs, no MCP); original vanilla exe backup is gone (scratchpad). User 12-03: keep it. Stale dev-mt-mcp branch in the dev-mt-trace clone deleted (tip e734cc141 is in refs/keep).
## Playtest rules
- Always wiped shader cache (game_launch default) + -prefetch_sounds. GAMMA: 1 game at a time; `game_launch(new_game=True)` lands in fake_start.
- C:\Anomaly\appdata\user.ltx must exist (copy of .mcp-run\gamma-1\appdata\user.ltx); without it r2_sun_static TRUE -> GAMMA Hippobot X3017 shader crash.
## Cursor 12-05
- Done: branch dev-resizeable-cursor (from upstream/dev, pushed to origin) = 5b56a6382 + 844f4d346; on dev-mt-mcp c78c6d538 + 8dafaf54d (not pushed). Builds clean on plain dev-mt and dev (non-MT); user tested both OK. PR #925 to upstream dev opened 12-05 by user (never rebase/update it).
- User 12-05: deployed dev-mt-mcp exe+pdb to C:\Anomaly\bin (rule override, once) and bin_mcp; old play build backed up as bin\AnomalyDX11AVX.exe/.pdb.bak-20261203; previous db0 at D:\xrpk\00_modded_exes_gamedata.db0.prev.
- 12-05 evening: bin + bin_mcp = dev-mt-mcp MT build (13:53, incl. cursor commits); db\mods db0 = dev-mt gamedata (D:\xrpk\gamedata.db0). Non-MT dev pack kept in D:\xrpk-dev.
- 12-06 (user asked): C:\Anomaly\bin + db\mods db0 = upstream dev-mt 8e4b77f74 + PR #925 (incl. 64x64-only legacy commit 59d680720), branch build-dev-mt-925 in dev-mt-fresh; 12-05 build backed up as *.bak-20261205. bin_mcp unchanged.
## Next (pick with the user)
- Next goal: S2 (perf-ideas.md).
- SSS optimization parked (perf-ideas.md "GPU 4K"). Older queue: fixes.md, perf-ideas.md, Addon Fixes mod needs OK (addonfixes.md), C7 crash round, MCP tool gaps (game_launch timeouts on GAMMA ~1 in 3; no safe equip tool; game_shoot needs creature; install_upgrade from lua false for AK74).
- Notes in dev-mt-mcp are uncommitted. Never delete refs/keep/*, the bundle, `zc_*`/limansk_fence_test/u12r4_stuckround saves.
