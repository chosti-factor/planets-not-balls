# To do

The working list. What to test in each build and what the log (`PlanetsNotBalls.log`) should say
for each item; ticked as items are done, items added as they come up.

Last updated: 0.2.1 (2026-11-30).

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

## Test 0.2.1

- [ ] The zoom works: F1 > Testing, flight Zoom x2 and Planets x1: everything twice as big as with
      the mod off. Log: `Zoom: the game's ship lens 90.0 degrees, narrowed to 53.1 at x2.00`, and the
      `View: flight` lines' "lens on screen" near 53 degrees (it was 90 in 0.2.0). If it stays 90,
      the game reads its ship lens setting only at some other moment: next, the game's set-FOV call.
- [ ] F1 > Experimental > Zoom through the game's set-FOV, on: does the zoom work that way? Log
      at start: `Experimental zoom: hooked ...` three times (with Cinematic Conversation Camera SF
      installed: "another mod's hook, kept in the chain"); while flying, every 5 s:
      `Experimental zoom x4.00, the last 5 s: the camera's lens update: N calls (90.0 -> 28.1
      degrees); ...`. 0 calls on all three: the flight lens comes from somewhere else.
      Also check conversations still get Cinematic Conversation Camera SF's lens.
- [ ] Defaults (zoom x4, planets x4): your ship its usual size, planets and stations four times as
      big. Is that the look? (A style call, the defaults can change.)
- [ ] Leaving the pilot's seat: the game's ship lens back to 90 (Settings > Display shows 90). Log:
      `Zoom off: the game's ship lens back to 90.0 degrees`.
- [ ] A grav jump (Seamless Grav Jumps): your ship no longer shrinks to a dot. Log: `View: flight`
      lines during it show the game's camera at 63-89 m, "usually" staying near 51 m.
- [ ] Cockpit, then third person, several times: the picture never jumps towards the ship. Log:
      at most one `The flight camera looks along its root's ...` line per session (none expected).
- [ ] Ship target markers on their targets at x4 zoom.

## Tested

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

- [ ] Tune the flight defaults from the 0.2.0 test and the cinematics' logged numbers (a style
      decision: ask before changing defaults).
- [ ] Takeoff and landing scenes (asked for at the start): find which camera they use (the log's
      views during a takeoff), then whether they need their own settings.
- [ ] If the camera alone isn't enough: bigger planets themselves (radius; see HANDOFF "Ideas not
      taken").
