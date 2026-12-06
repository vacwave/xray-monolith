# Addon Fixes mod (renamed from "Stutter Fixes" 12-03)
Our MO2 mod `C:\GAMMA\mods\Addon Fixes\gamedata\scripts\addonfix_*.script`; one file per fixed addon (not GAMMA-specific), each patches at on_game_start and returns before touching addonfix_core or anything else when its target addon is not loaded (rule: check the target first; user 12-03). Some targets are vanilla scripts (simulation_objects, tasks_*, dynamic_news_manager). Profile G.A.M.M.A modlist.txt line 4: `-Addon Fixes` = DISABLED (top = highest priority); enabling needs the user's OK.

## Entries
- core (11-30): `addonfix_core.patch(fn, kinds)` gives a function an alife() whose object() only returns the kinds it looks for, so 65534-id scans (30-60 ms) cost nothing. Only for functions that fetch no other kind through it.
- combat_ignore (11-30): Useful Idiots combat ignore config no longer copies all parsed condlists per NPC/enemy pair.
- dynamic_anomalies (11-30): DAO restriction scans after an emission (core.patch, creatures).
- dynamic_news (11-30): welcome / enemy / zone activity reports (core.patch).
- fast_travel (11-30): Fair Fast Travel marker rebuild on options change (core.patch, smarts).
- safe_zones (11-30): New Safe Zones map icon cube removal after emission/psi storm (registered cube ids instead of a scan).
- simulation_objects (11-30): get_server_entity via an id index rebuilt after registry changes.
- soulslike (11-30): Soulslike closest enemy after death, SafeSpawn hostile scan (core.patch).
- surge_covers (12-01): Useful Idiots emission covers (buildCovers 0.7-0.8 s on first update) spread over frames, 2 ms budget; checksum-gated to the known version.
- tasks (11-30): task target picks during dialogs (anomaly types index).
- visual_memory (11-30): Stealth Overhaul MCM option reads cached per frame, reset on option change.
- phantoms (12-03, crash fix): Demonized More Dangerous Phantoms `give_psy_damage` (net_destroy wrapper) runs only while db.actor exists. Crash: Azazel respawn next to a controller, level unload -> CPhantom::net_Destroy -> more_dangerous_phantoms.script:17 db.actor nil (FATAL). Engine fix rejected (destroy order / non-fatal script errors too broad). Not tested in game yet.
