# Time skips and belt artefacts (GAMMA save `compass_test` in gamma-1 = Compass + Seraphim on belt, Sunrise suit)
## Belt tick fix: DONE, upstream #915 (dev; 4b961c994 "Fix artefact and outfit effects depending on framerate")
- Was: `CActor::UpdateArtefactsOnBeltAndOutfit` banked delta up to 0.1 game s and dropped the applying tick's own delta -> belt/outfit/helmet effects counted 50 % at 30 fps .. ~80 % at 240 fps; a time-skip jump was applied in full or lost. Fix (user: full count, no scaling, skips always count): bank first, then test. Measured after: 100 % of the stat at 30 / 60 / ~110 fps, 20/20 jumps counted.
- Consequence: every time skip now applies the full belt loss -> a long sleep with a negative artefact can kill (-0.0006 = 216 % per slept hour). Safe Time Skip mod below covers that.
## Facts
- af_compass health_restore_speed -0.0006 (four more artefacts too). zz_item_artefact.script rolls condition 29-44 % (force condition every actor_on_update in tests).
- Anabiotic jumps 35-45 min. hide_indicators_safe sets AF_GODMODE_RT: losses wait in m_fDeltaHealth until show_indicators (~6 s); g_god defers likewise. Bleeding changes apply at once, also in god mode.
- `set_can_be_harmed(false)` also blocks satiety effects. Fair Fast Travel sets false + true in one frame (protects nothing).
- Death callback: KillEntity -> eActorBeforeDeath for condition death and `actor:kill` (emission, health > 0 tells them apart); cancel with flags.ret_value=false + set_health_ex. Seraphim's before-death only runs from its own non-psi hit code.
## Safe Time Skip mod: `C:\GAMMA\mods\Safe Time Skip\gamedata\scripts\safe_time_skip.script` (DISABLED in the G.A.M.M.A modlist)
- Wraps `level.change_game_time` + before-death: once per skip, clamp to min(10 %, pre-skip health) while the HUD is hidden (until _HUD_STATE true), else a 2 s window; lifts the hidden-HUD god mode for updates 5-8 after the jump so the loss lands in the black screen. Tested in GAMMA: lethal 4 h sleep, anabiotic and visible jump clamped; later hits kill normally. Not tested: emission, Seraphim in a firefight, FDDA.
## Other fps-dependent code (code read 12-01, open candidates)
- Fire rate resets fShotTimeCounter instead of += (WeaponMagazined.cpp:789/792, WeaponSSRS.cpp:530-536); CMosquitoBald::UpdateSecondaryHit full hit per frame without dt (MosquitoBald.cpp:81-122); gravity anomaly impulse per frame (GraviZone.cpp:198, Mincer.cpp:136); GAMMA Lua item_device battery, drx_da_main, arszi_psy. Hits don't recount regen (entity_alive.cpp:303).
