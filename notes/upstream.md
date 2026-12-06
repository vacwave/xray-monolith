# Upstream (themrdemonized/xray-monolith): maintainer profile
Read-only for us: never comment on, open or touch PRs/issues there (the user opens PRs).

## Rules
- No CONTRIBUTING or templates. Feature docs in `docs/*.md`. New engine Lua exports go in `gamedata/scripts/lua_help_ex.script` (engine exports only).
- README changelog is written by the maintainer from the PR title: write the title as one plain user-facing sentence.
- `dev` = main (non-MT), `dev-mt` = MT; he merges dev into dev-mt often. Shared-code fix -> PR on `dev`; MT-only code -> `dev-mt`. `retarget-pr.yml` sends any other base to dev.
- CI builds every PR in all DX8-DX11 (+AVX) configs with VS2026 (`src/engine-vs2026.sln`) and packs the db0.
- Before a PR, check a cherry-pick onto upstream/dev without a worktree: `git merge-tree --write-tree --merge-base <parent> upstream/dev <commit>`. A new worktree needs `git submodule update --init --recursive`.

## What gets merged
- Median PR 45 lines / 4 files, p90 ~700 lines. Large features go in as a series of PRs.
- Perf fixes with evidence go in fast (profile of the hitch + before/after + old/new side-by-side equivalence check). MT-safety fixes (missing lock/join/race) go in readily. 3rd-party changes (LuaJIT, luabind) and gamedata script fixes are fine.
- Behaviour changes only as options, default off.

## What gets rejected or reverted
- Architecture / maintenance burden (#876 seamless level change), small gains for big changes (#878 level preload), big AI-written parallel-loading bundles, container/data-structure swaps (vector -> hash map), anything that breaks GAMMA (main revert trigger). Bundled PRs get split or closed.
- He reviews code, not benchmarks; other contributors ask for data. Merges in batches, often days later; reverts and re-applies happen (he did it with #899/#900).

## How we bucket PRs
- One PR per area (~50-300 lines), one commit per fix so one can be reverted; body: per-fix what / why / before-after / method / behaviour check. Keep threading, architecture and mod-visible changes out; axr_main fixes get their own PR.

## Our record
- 28 PRs merged (open: #925 cursor size + hi-res cursor textures, dev, 12-05; +#918/#919 dev, #922/#923 dev-mt on 12-03), nothing reverted for good since #822 (redone as #827). Merged include #887-#893, #899/#900, #901, #903 (S1f NPC spawn stutter, dev, 11-29), #904 / #905 (FS init startup, 11-30).
- #856 / #857 A-Life scheduled_time_limit: merged upstream (12-02). Values set by perfmod (gamma.md).
- Upstream areas that overlap our open fix ideas: #800 oneTBB scheduler, #567 / #577 grass instancing.
