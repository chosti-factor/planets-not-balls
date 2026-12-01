# To do

The working list. What to test in each build and what the log (`PlanetsNotBalls.log`) should say
for each item; ticked as items are done, items added as they come up.

Last updated: 0.2.2 (2026-11-30).

## Test 0.2.0

- [ ] The F1 page is there: SFSE Menu Framework lists "Planets, not Balls" with General and
      Testing. Log at start: `Settings page: added to SFSE Menu Framework (17 settings)`.
- [ ] A change on the page applies at once, mid-flight. Log: `The INI changed; reading it again`
      and the new `Settings:` lines, within half a second of the change.
- [ ] "Default: ..." buttons appear when a value differs and put it back; the switches grey out
      what depends on them.
- [ ] Third-person flight at planets x4, your ship 80%: does the ship still look too small? Find
      the "Your ship on screen" value where the narrower view still feels comfortable in combat.
      Log on entering flight: `View: flight - the game's camera N m from your ship's centre ...,
      lens N degrees` and `Taking the picture: render camera local offset (...)`.
- [ ] Ship target markers stay on their targets with the narrower lens.
- [ ] No one-frame jump leaving the pilot's seat or the ship. Log: `Camera given back to the game
      (left the ship views)` or `(cockpit)`.
- [ ] Cockpit untouched by default. Log: `View: flight (cockpit) ...` and nothing taken.
- [ ] A grav jump: `View: far travel ...`.
- [ ] A docking cinematic (vanilla and More Visualized Docking): `View: ship cinematic - ...` with
      its camera distance and lens, to tune flight against. If the log never shows a ship cinematic
      view, those shots use another camera state (scenes), and the hook list needs another state.
- [ ] Log at start: the `Game settings about ships, flight, space and the lens` list (INI and
      Prefs), for candidates for `[GameIniWhileFlying]`.

## Test 0.2.2

- [ ] A fight: the camera eases to the game's framing as it starts and back to your flight zoom as
      it ends. Log: `You're in combat`, `Combat: easing to zoom x1.00, planets x1.00`, then `You're
      out of combat`, `Out of combat: easing to zoom ...`. If combat never shows in the log, the
      player isn't flagged in combat during ship fights: another check is needed.
- [ ] Sensitivity follows zoom at 100%, mouse and controller: steering and free look at about your
      usual speed on screen. Log: `Sensitivity: 2 of the game's settings follow the zoom`,
      `Sensitivity follows the zoom: fShipReticleMovementSensitivity:Controls 1.00, ...`, and
      `Sensitivity back to the game's` on leaving. If free look or the controller is still too fast,
      pick the settings for them from the start-up list (look, heading, gamepad, mouse) and add them
      to `sSettings`. Settings > Controls shows your usual values after.
- [ ] No snapping when the settings change on the F1 page mid-flight (it eases now).
- [ ] Settings > Display still shows your normal ship FOV after a fight.

## Test planet detail, option 1

Install: MO2 mod "PlanetsNotBalls - Detail Test" (loose `Materials\Layered\LayeredMaterials\HoudiniPlanets\`
HoudiniPlanet_Jemison.mat and HoudiniPlanet_Codos.mat). Turn it on and off between game launches to compare.

1. Jemison from orbit, lit side, zoomed in: the land should show fine blotchy breakup in its lighting
   (bumps and shine) where it used to look smooth. Oceans and coastlines unchanged.
2. Codos (moon of Akila, Cheyenne): same check.
3. Any planet not in the test: unchanged.
4. If nothing changes at all: loose `.mat` overrides don't reach planets in game; next try is a BA2.
5. If the pattern is too big, too small or too strong: the size is the `BSMaterial::Scale` 40/80 near
   the end of each file (larger = finer).
6. Jupiter: not in this test (one-layer material, nothing to blend).

## Tested

- [x] 0.2.1 (2026-11-30): "works much better"; all five test points passed (the zoom, the
      experimental switch, grav jumps, the cockpit, the ship FOV and Cinematic Conversation Camera
      SF's lens after). The zoom works through the game's ship lens setting: lens on screen 23.8
      degrees at x4.76, where most of the session was flown (planets x4). The experimental route
      wasn't needed; its second hook (113316 +0x1FD) didn't install (not an E8 call there: likely
      Cinematic Conversation Camera SF's hook in another form). Asked for: camera sensitivity at
      high zoom (both controller and mouse too fast, the mouse more; steering and free look both: 0.2.2); a combat camera at the
      game's framing (0.2.2; the ship's turning in combat, and the perks that tune it, stay
      untouched, the user's call); planet textures too low-res up close (the user has a high-res
      pack: exploring detail layers).

- [x] 0.2.0 (log of 2026-11-30): the F1 page loaded (17 settings) and changes applied mid-flight
      within half a second; the game's third-person ship lens is 90 degrees (Prefs fTPShipFOV),
      the cockpit's 94, and boosting widens it to 120 (followed); the cockpit is recognised (camera
      19 m from the ship's origin). Ship cinematics seen twice, at 65 and 70 degrees, 51-69 m from
      the ship: closer than expected, only about 1.5x narrower than flight. No far travel view:
      Seamless Grav Jumps keeps grav jumps in the flight camera. Found: the cockpit flipped the
      direction the picture moves (fixed in 0.2.1); the ship's bounds unreliable (0 or 2,119 m).
      Tried: planets x4-6.4, ship 25-200%, ship model x0.1-2.
- [x] 0.2.0 clip (2026-11-30 19:09): zoom x2 with planets x1 changed nothing on screen (planet,
      station and ship the same size as with the mod off): the frustum change never reached the
      picture. Grav jumps made the ship "super tiny": the game moves its camera back to 63-89 m and
      widens to 120 degrees, and the pull-back multiplied that. Markers stayed on targets (no zoom
      was actually applied). Fixed in 0.2.1.

- [x] 0.1.0: works; the scale of ship against planets and stations "looks much better", but the
      ship too small (planets x4, ship 50%). Led to 0.2.0's two sliders.

## Next

- [ ] Planet detail layers: research done (docs/DETAIL_LAYERS.md); next, a hand-made test on one
      planet (the detail blend mask first), then decide with the user.

- [ ] Tune the flight defaults from the 0.2.0 test and the cinematics' logged numbers (a style
      decision: ask before changing defaults).
- [ ] Takeoff and landing scenes (asked for at the start): find which camera they use (the log's
      views during a takeoff), then whether they need their own settings.
- [ ] If the camera alone isn't enough: bigger planets themselves (radius; see HANDOFF "Ideas not
      taken").
