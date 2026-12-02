# Navigation (game_nav / game_nav_map / game_move_to / game_use / game_shoot / game_guard / game_hunt / game_clear_area)
- Engine: `src/xrGame/mcp_nav.cpp` (`mcp_register_nav()` in OnAppStart, no-op without -mcp_port): nav.info / at / around / path / nearest / grid / overlay / move_to / move_status / use / shoot / shoot_status / guard; supervisor block `game_nav / game_nav_map` after game_object.
- Safety: main menu -> available:false no_level; loading answered by the supervisor; no memory growth over hundreds of calls.

## AI map and paths
- AI map = `ai().level_graph()`: nodes sorted by xz (`x * row_length() + z`, cell 0.7 m), several nodes per xz on multi-floor spots; links 0-4 (invalid link >= vertex_count). Lookups by cell use lower_bound (`navmap::cell_nodes`); `CLevelGraph::vertex_id` Msg-spams for out-of-box points, so check `valid_vertex_position` / use our own lookup.
- on_mesh = a node under x/z with |point.y - plane_y| <= 1.5 m; else nearest node centre (rings up to 50 m, then full scan ~2 ms). snap() weighs height x3 so an off-mesh target stays on its floor.
- Path = engine `ai().graph_engine().search(level_graph, ...)` with NPC `CBaseParameters` (0.1-7 ms); its vertex storage is fixed at 64K, beyond that an mcp A* with the same costs (`max_nodes`, default 400k).
- "Any route?" from connected components (BFS) built once per level and cached (Cordon 11 ms, Zaton 42 ms). Cordon, Garbage, Zaton each have exactly 1 area.
- Corners: string pulling with `check_vertex_in_direction` plus `navmap::clear` (samples every 0.35 m keep 0.32 m of linked AI map on both sides; offset nodes must be linked within 2 hops so thin walls don't count); corner points pushed 0.25 m away from missing 8-neighbour cells. Waypoint heading = world yaw, bearing = relative to the camera.
- Cross-level: game-graph search from the actor's game vertex (`CGameLevelParams` trick as `jump_to_level`); level changer matched via `CSE_ALifeLevelChanger::m_tNextGraphID`, else the changer to that level nearest the route's next vertex (changer destinations are not the graph's inter-level vertices).
- Locked changers = only the engine flag CLevelChanger::m_b_enabled (is_level_changer_enabled / enable_level_changer; saved). Walking into a disabled changer shows message_box_change_level_disabled. Changer ids differ per install.
- Ladders: the AI map has no ladder links. On a plan failure `ladder_hint` reports a ladder within 15 m xz whose span reaches the target height.

## Overlay / nav map
- Overlay draws via `DRender->add_lines` from a hook after `ScriptDebugRender()` in CLevel::OnRender; not depth-tested, so node visibility = static RayTest from the camera, 400 rays/frame in a seqFrame hook (rays must not run in render: GameThread runs then). Rebuilt when the actor moves 1 m; ~0.1-0.3 ms/frame. Reset on client change; path/markers cleared on level change.
- game_nav_map: engine nav.grid returns a byte grid (bit7 reachable, low bits height bucket) base64; the supervisor writes the PNG with stdlib zlib.

## move_to
- Driver: `mcp_input::set_driver` tick in input frames only (frozen while MCP-paused, stepped frames advance it); keys via `mcp_input::hold_key` (release_all / client change -> mover aborts `keys_released`). Turn = actor camera Move (720 deg/s cap), forward held within 50 deg, sprint by default (game_state move = sprint). ~10-20 us/tick, max ~0.7 ms on an avoid replan.
- Corner reached at < 0.5 m xz and |dy| < 2; skip-ahead needs `clear`.
- Stuck = <0.3 m per 1 s of holding forward: open a shut door within 2 m (else a use tap), jump, replan, then `stuck`. 3 s turning in place without progress -> replan; 3 stuck replans within 1 m of each other -> `stuck`. After a stuck / doorway replan no skip-ahead until the next corner (`no_skip`).
- Unreachable: snapped node >= 2.4 m off the target's y -> target_floor_off_mesh at once; off-map target -> aim at the snapped goal, target_off_mesh at the path end; under/over the target at the end -> 1 replan then wrong_floor.
- Look-ahead rays (`obstacle_scan`, every 100 ms while forward held, not in a door phase): 6 RayPick rqtBoth 1.8 m ahead (knee 0.45 / chest 1.2 m, centre and +-0.3 m). Obstacle = non-creature, non-door, non-item, unparented object, not the target; same id on 2 casts -> its AI nodes (visual box + 0.4 m) join `g_mv.avoid` (sorted, binary_search) and replan; no route -> avoid restored. Creatures are only reported in the final `stuck` probe.
- Report: goal/goal_on_mesh, blocker, recovery list (use, jump, replan, replan_turning, replan_wrong_floor, skip_corner, door, avoid:<id>, avoid_no_route:<id>, obstacle_off_map:<id>), tick_us.
- Aborts on ESC menu/dialog, game_input_release, stop.

## Doors
- Closed physics doors are on the AI map, so paths go through them. Candidates per plan = kind-door objects (`mcp_world_is_door`) with Center() within 1.2 m of the path; each walking tick, a door within 2.4 m ahead gets its state via `mcp_door_state` (pcall'd Lua, <= every 250 ms); shut -> phases walk to stand point, aim, watch.
- Passage door = leaf >= 0.7 m (2 x hinge-to-Center; cabinet doors 0.46-0.5 m); a shut one is acted on only if the rest of the path crosses its leaf segment. ph_door `not_for_npc` is not a cabinet filter (the locked Bar arena doors have it too).
- Stand point: on the closed leaf's normal through Center(), actor side, d = clamp(sqrt((2L+0.5)^2 - L^2), 1.2, 1.8), L = hinge to Center: outside the swing, inside use range. Sprint is tapped off within 3 m of it; while closer to the hinge than L + 0.25 m the actor backs off (<= 2 s). Otherwise outward-opening doors (Sidorovich's) sweep the actor behind the leaf.
- Aim: `look_toward` at Center() (then +0.3/-0.3/+0.6 m, 5 s cap); use only after `HUD().GetRQ().O` == the door with range < 2 m on 2 consecutive input frames (CActor::UpdateCL takes the use target from that pick).
- Watch: poll every 100 ms; open -> walk to the gate, then the path (replanned from the doorway); still shut after 1.2 s -> 2nd press if it has on_use, else fail. Fail -> nodes within 1 m join `g_mv.avoid` (mcp A*), replan; no route -> `blocked_door`.

## use (game_use)
- nav.use = the door aim/watch phases on any object without walking: dialog_opened, taken, door_toggled, no_effect (1.5 s), out_of_range (> 2.5 m to the aim point, or pick beyond 2 m), pick_missed. Result: center, distance (camera to aim point), distance_xz, pick_range.
- Supervisor approach (default on): out_of_range/pick_missed or non-door no_effect farther than stand+0.3 -> nav.move_to to `stand` m (1.1; doors 1.5) from Center toward the actor (20 s, no sprint/engage) -> nav.use once more (the retry runs whatever the move ended with).

## shoot (game_shoot)
- Driver = `driver_tick` (mover_tick + shoot_tick); a shoot and a move/use replace each other. Target looked up by id every tick; ends on death/gone/level change/dialog/client change/`mcp_input::release_count()` change.
- Aim: centre of the bone's collision shape (box/sphere/cylinder); head = bip01_head|head, chest = bip01_spine2|spine1|spine, else a bone name, fallback bbox centre.
- Camera: deadbeat correction (1080 deg/s cap) + filtered bias (0.25, +-10 deg, only while steady) = angle between weapon fire ray and camera ray (fire from the barrel). Recoil untouched, re-aimed every tick.
- Fire ray = `CActor::GetPick()` (HUD item PP). Fire only while its result.O == target for 2 ticks and range <= GetFireDistance; barrel_blocked -> never fire.
- Visibility: candidate points = requested part, head, chest, pelvis/limbs (else up to 6 bones with shapes), bbox centre; every 100 ms pick from the eye with the fire-ray rules (objects stop, VisTransparency passes, hit on something parented to the target = clear). None visible for `lost_ms` (300 nav.shoot, 1500 engage) -> not_visible with blocker; never-seen targets are not turned toward. Blocked 1.5 s while some point is visible -> los_blocked with blocker {what, id, name, section, material, distance}. A Niva's pick shape hides a stalker behind it completely.
- Fire control: auto holds fire for `burst` rounds (150 ms gaps, released when off target / 600 ms without a shot); single/fixed-burst: 1-frame tap when eIdle, >= 100 ms apart. Shots = delta of `g_mcp_actor_shots` (++ per actor CWeapon::FireTrace; counts with g_infinite_mag, not underbarrel grenades). Empty -> reload tap (<= 2 tries) else out_of_ammo; misfire -> reload tap (TryReload unjams) else jammed. Done waits 500 ms for rounds in flight; death waits <= 1 s for killer_id.
- Hit attribution: `g_mcp_on_hit` at the top of CEntity::Hit counts hits with whoID == actor. Script damage (GAMMA on_before_hit) may change power; health before/after is the outcome measure.
- Unverified live: burst behaviour, convergence under recoil / GAMMA firepos, monster bone names.

## Engage, guard, hunt, clear_area
- `hostile` = alive CCustomMonster with `is_relation_enemy(g_actor)` (personal goodwill <= -1000 counts). `engage_pick` = nearest objects from the eye within min(range, GetFireDistance), priority attacking (enemy selected == actor or hit the actor within 5 s), then nearest, first with a visible point. Fights reuse the shoot driver with an owner, until_dead, chest, 30 s cap; los_blocked/out_of_range/timeout -> id skipped 10 s. nav.shoot_status shows only agent shoots.
- move_to engage (0/1/2 = off/on/required, `engage_range` default 50, 5-300): scans every 200 ms outside door phases; a fight pauses walking (fight_ms excluded from timeout), then replan; no_weapon/out_of_ammo/jammed -> engage.stopped (required: engage_failed).
- Weapon draw: nothing in hands -> `inventory().Action(kWPN_1+slot-1)` for the best weapon with ammo in slot 2/3; <= 3 draws per move. Something else in hands (knife, binoculars) is not swapped. Not used by the guard.
- Idle guard (`guard_tick`, nav.guard {on}, on by default per client): pauses for loading, no_actor, actor_dead, mcp_paused, ui, driver, vehicle, input (running input.run or held keys); 1 s grace after; scans every 200 ms. Event `guard_fight` (start / end).
- Hunt (nav.move_to `hunt=1` + id): engage forced to 2; target_gone / target_dead; every 200 ms a visible target in range (hunt uses 100 m) -> fight it, aborting fights on others. Neutral targets are hunted too. No "reached" (stands and waits next to an unseen target); 5 failed follow-replans -> unreachable.
- game_hunt (supervisor): target by id / task (tasks.get marker) / story_id; other level -> nav.path to the changer -> game_changelevel, hop by hop; offline creature -> move to its server position, re-resolve when it comes online or moves > 15 m; areas (squad, smart_terrain, restrictor) -> arrive within area_radius (10), then optionally clear.
- game_clear_area (supervisor `clear_loop`): each round lists hostile targets (area: world.objects hostile_only los, online only; or ids), los first then distance, hunts one; dead/gone -> next; unreachable/stuck/blocked_door/offline -> skipped with reason; timeout/engage_failed/aborted -> end. Result cleared / unreachable, kills.
- Gotchas: the stalker start kit has only wpn_pm (slot 2) and nothing in hands. Stock Cordon tasks given by `give_task` without their dialog setup fail at once. Not tested live: cross-level hunt hops, clear by ids/squad/task.
