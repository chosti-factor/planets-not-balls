# Changelog

Planets, not Balls is two mods, each with its own section here (working titles):
- **Space Camera**: the SFSE plugin, the ship camera (planets' size next to your ship, the
  approach camera, cruise, situations, cinematics).
- **Real Worlds**: planet looks, from the game's own files (surface relief, colour maps,
  clouds, ice caps, oceans).

## Real Worlds

### Not released yet (tests)

#### New
- Surface relief: tiling relief on every rocky planet's land layers, chosen by planet type and
  biome (rock, dunes, lava, mesa, ice and crater kinds), so planets aren't smooth balls up close.
  Three looks, chosen by each planet's nature with a fixed roll so neighbours differ: full
  relief, a lighter relief, or smooth "valleys" where the relief fades out. Airless worlds keep
  their relief sharpest; worlds with oceans are the most worn.
- Colour maps: each planet's own colour map at twice the size, with its terrain's shading,
  oceans that darken with depth and lighter shallow shelves.
- Clouds move 3 times faster, from near and from far, and stay visible to the planet's edge.
- Polar caps are ice: smoother and glossier than the land, without rock relief.

## Space Camera

### 0.3.6 - 2026-12-04 (test build)

#### Fixed
- The atmosphere settings changed the wrong values since 0.3.3 (8 bytes off): the edge glow
  multiplied the atmospheres' scattering strength and the edge softness their aerosol phase
  function. That turned Akila (and other thick atmospheres) milky white. Now the edge glow,
  softness, scattering, height and haze each change their own value; the log shows them per
  atmosphere ("height 120000 m, aerosol density 3, ...").

### 0.3.5 - 2026-12-04 (test build)

#### New (experimental)
- Planet look: any image-space modifier can be used, by its form ID or editor ID as the console's
  imod takes them ([PlanetLook] sModifiers, comma-separated). They come first in the filter list.

#### Fixed
- Atmosphere height and haze work: the height is a whole number of metres (it was read as a
  decimal, which is why the log showed "?" and two atmospheres got a wrong height in 0.3.3, likely
  the white Akila). The haze multiplies the aerosol density and the Mie coefficients. Places taken
  from the atmosphere record's own field list.

### 0.3.4 - 2026-12-04 (test build)

#### Fixed
- Atmosphere height and haze are no longer changed: in 0.3.3 they were read in the wrong place of
  the atmosphere records (the log showed "?"), and 2 records had a wrong value multiplied. The
  edge glow, softness and scattering do apply (599 atmospheres).

#### Diagnostic
- The log shows one atmosphere's settings raw, and the photo mode feature records raw, to find
  where the haze and the filters' image-space modifiers really are (0.3.3 found 0 filters).

### 0.3.3 - 2026-12-04 (test build)

#### Fixed
- The atmosphere settings (edge glow, softness, scattering, height, haze) and the planet look
  found no atmospheres and no photo mode filters, so they did nothing (also since 0.2.17's edge
  glow). The game's records are now found by their form IDs once the game has loaded; the log
  says "Records: N found by form ID in N ms", then the atmospheres and the filters.

### 0.3.2 - 2026-12-03 (test build)

#### New (experimental)
- Atmosphere height and haze (F1 > Experimental > Atmospheres): multiply the game's real
  atmospheres' height and their aerosol haze (Mie scattering) when the game loads. The haze stays
  at the atmosphere's own height around the planet. The log lists each atmosphere's height and
  haze values.

### 0.3.1 - 2026-12-03 (test build)

#### New (experimental)
- Planet look: one of the game's photo mode filters fades in as you near a planet or moon, its
  strength following how close you are, and fades out as you turn or fly away (F1 >
  Experimental > Planet look; off by default). The log lists the filters by number when the
  game loads ("Planet look filter 1: ..."), and the one in use shows on screen with its strength.

### 0.3.0 - 2026-12-03 (test build)

The approach camera works: ships, stations, planets and moons, from the ship HUD's own targets.

#### New
- The F1 settings are now organised by what you're doing: General, Flight, Cruise, Situations,
  Ship cinematics, Controls, Experimental and Debug.
- Flight: the camera when nothing is near, then ships, stations and space POIs, and planets and
  moons, each with its own on/off, cone ("ahead within"), approach and full close-up distances,
  and its own close-up zoom and planets vs your ship.
- Cruise mode: its own camera, and only planets and moons drive the close-up camera ("Same as
  flight" by default, or their own settings).
- Situations: combat, and hails, which now ease to the game's own framing while the conversation
  is open ("Leave hails to the game", on by default; the log says when a hail opens and closes).
- Ship cinematics: grav jumps and far travel use the flight camera by default ("Same as flight").
- Approach settings in your PlanetsNotBalls_user.ini from before 0.3.0 move to their new places by
  themselves (the log says "moved to its 0.3.0 place(s)").

#### Changed
- Planets and moons count within 30 degrees of the crosshair, ships and stations within 9. In
  0.2.17 planets used the 9 degrees and only counted when you looked at their centre.
- The ship model size setting is off the F1 page (it's been switched off since 0.2.12).

### 0.2.17 - 2026-12-02 (test build)

#### New
- Planets and moons now count for the approach camera: their distance is the one the ship HUD
  shows under their name, and they count once their HUD marker is near the crosshair (or wherever
  it is when selected). The log says "Approach: HUD target '<planet>' ... (planet or moon, type 7)
  <n> km away".
- Ships, stations and planets are told apart by the HUD's own target types instead of by name.

- Experimental: multipliers for the planets' Atmosphere forms, the records the Creation Kit edits:
  the glow around planets' edges, how softly it fades, and the scattering strength ([Experimental]
  fAtmosphereEdgeGlow, fAtmosphereEdgeSoftness, fAtmosphereScattering; 1 leaves them alone). The log
  lists a few atmospheres' values when the game loads ("Atmosphere ...: edge exponent ...").

#### Changed
- "Ahead" is now within 9 degrees of the crosshair instead of 30 ([Approach] fAheadAngle).
- The on-screen status says "nothing ahead" instead of "the ship HUD isn't up" when no target
  qualifies.

### 0.2.16 - 2026-12-02 (test build)

#### Fixed
- The HUD's tracked targets were read 16 bytes off, so every entry came out nameless, typed as a
  planet and as the cruise course, and nothing was approached with nothing selected. Now read
  where the values are; the log's "HUD tracked targets (N): ..." should show names and form IDs.

### 0.2.15 - 2026-12-02 (test build)

#### New
- With nothing selected, the approach camera now uses the ship HUD's own list of tracked
  targets: every ship and station the HUD tracks, measured from your ship, and the nearest one
  ahead wins (or around you, with the experimental option). Your selected target still wins.
- The course you lock in cruise mode counts like a selected target (the HUD marks it).
- Stations are told from ships by their names in that list (The Eye counted as a ship in 0.2.14).
- The log lists the tracked targets when they change ("HUD tracked targets (N): ...").

#### Changed
- Smoother in and out of cruise mode: its own, longer ease (2.5 s, [Cruise] fEaseSeconds), and the
  camera no longer jumps back to the game's lens when the game's ship view stops for a moment on
  the way out (it keeps its numbers for 1.5 s, [General] fViewGraceSeconds).
- The approach blend moves at most 0.6 of the way per second ([Approach] fRate), so targets coming
  and going don't swing the camera back and forth.
- On-screen messages 20% larger.
- Experimental: a slider for an extra zoom on the set-FOV way ([Experimental] fSetFovExtra).
- Experiment: planets and moons from the HUD's own distances, looked for in the ship HUD menu
  (log: "HUD distances: found the list ..." or "no list ..."). When found, the planets in the
  HUD's tracked targets use the 25,000-5,000 km distances.

### 0.2.14 - 2026-12-02 (test build)

#### New
- The approach camera follows the target you select with the ship's reticle, measured from your
  ship to it: the game keeps the selected target in one place, and the plugin reads it from
  there. Ships and stations work this way; a selected planet or star goes on to the ship HUD's
  list. The log names each selected target ("Selected target: ...").
- With nothing selected, the object under the crosshair, from the game's own crosshair pick
  ("Under the crosshair: ..." in the log).
- Still in: the ship HUD's target list, searched for as in 0.2.13, for planets and for the
  nearest target ahead when nothing is selected.

### 0.2.13 - 2026-12-02 (test build)

#### Fixed
- Setting the ship model size crashed the game (0.2.12; scaling the ship's parts). The option is
  switched off for now and does nothing.
- The ship HUD's target list still wasn't found in 0.2.12. It's now looked for across the HUD's
  target data and what it points to, and only accepted when its entries have names and
  distances. If it still isn't found after 20 seconds of flight, the log gets the raw data once,
  enough to place it without another test.

### 0.2.12 - 2026-12-02 (test build)

#### Fixed
- 0.2.11 found the ship HUD's target data ("the target provider is at menu +0xA68") but not its
  list of targets ("list not understood yet"). The list is now read where the game's own HUD code
  reads it. The log shows the first entry once, raw, so a wrong guess can be fixed without
  another test of the same thing.

### 0.2.11 - 2026-12-02 (test build)

#### Changed: the approach camera reads the ship HUD's own target list
- What your ship approaches now comes from the game's ship HUD: its list of tracked targets with
  their distances and angles from the crosshair. Your selected target wins; with nothing
  selected, the nearest target within the angle of the crosshair (or around you, experimental).
- Planets and moons now work: targets over 100 km away count as planets and moons, with their
  own distances: from 25,000 km to 5,000 km.
- Stations are told from ships by their names for now (Staryard, Station, Outpost, The Den ...).
- The old search through the space cell and the 3D scene (it found nothing in tests) is an
  experimental switch, off ([Approach] bSearchObjects).
- The log lists the HUD's targets once ("HUD targets: N tracked ...") and says what the camera
  approaches ("Approach: your selected target 'Trident Staryard' ... m away").

### 0.2.10 - 2026-12-02 (test build)

#### Fixed
- The approach camera still saw nothing in 0.2.9: the space's list of objects held only your own
  ship, with two ships and a staryard nearby. Objects are now also gathered from the 3D scene
  your ship's model sits in. The log counts them every few seconds: "Approach: N object(s)
  around: ... from the cell's list, ... from the scene".

#### Research
- The ship HUD's text on screen (the selected target, scan markers, distances) is written to the
  log when it changes, to find what the approach camera could read from it. [Debug] bLogShipHud.

### 0.2.9 - 2026-12-02 (test build)

#### Fixed
- The approach camera saw nothing in 0.2.8 (the log: "this space has 0 reference(s)"): the
  list of objects around your ship isn't where the plugin looked in this game version. It's now
  found by looking for it once per space, and the log says where: "Approach: a reference's cell
  at +0x.., the cell's references at +0x..".

### 0.2.8 - 2026-12-02 (test build)

#### New: a close-up camera when you approach something
- Flight (and cruise mode) now blend from their own zoom and planets to a second set, the
  close-up numbers, as your ship nears the object it faces: none of it at the approach distance
  or further, all of it at the closeness distance or nearer, smoothly in between. Combat still uses
  its own camera. Settings in F1 > Testing > Approach and the INI's [Approach].
- Separate distances for ships and for stations and structures. What counts: the nearest object
  within 30 degrees of where the camera looks; an experimental option takes the nearest object in
  any direction instead.
- Not working yet: your locked target and planets and moons (their settings are in place). For now
  the nearest object ahead stands in for the target.
- The log says what the camera is approaching: "Approach: ship ... 850 m away ... 64% of the way to
  the close-up camera". With the on-screen status, a fourth line shows it.

#### Changed
- Ship model size: the parts under the ship's root are scaled now, not the root itself (the 0.2.7
  test showed x1.64 in the log and no change on screen).

### 0.2.7 - 2026-12-01 (test build)

#### Fixed (smoother changes between flight modes)
- A short stall (a cruise arrival, a load) no longer counts as leaving the ship views: 0.2.6 gave
  the camera back to the game during one and then eased the zoom in again from x1, a visible pop.
  Now a view has ended only when it missed several frames in a row.
- Your usual camera distance (what "planets vs your ship" pulls back from) is now set once the
  game's camera has settled, and then only follows changes near it. 0.2.5's version started low
  after loading and crept up for a minute and a half, and a grav jump or a cinematic could still
  move it. The log says "Your usual camera distance: 61.0 m".
- After a cruise arrival the pull-back could point forward for a moment (the camera's direction
  was re-learned while the game's camera was 474 m away). It's now only re-learned at your usual
  distance, over a full second.

### 0.2.6 - 2026-12-01 (test build)

#### Fixed
- The on-screen messages touched the game's interface from the game's worker threads (the per-frame
  task doesn't always run on the main thread). They are now sent only from the main thread. The
  0.2.5 test crashed in the game's renderer on the way to Codos; this is one of two suspects.
- Notifications no longer repeat every 3 seconds while nothing changed (the values wobbled in their
  last digit).
- If the status can't be kept on screen, the log now says why ("HUD: couldn't reach ...").

### 0.2.5 - 2026-12-01 (test build)

#### Added
- **On-screen messages** (`[Debug] bShowMessages`, F1 > Testing > Log, on in test builds): only
  while you fly (third-person flight), what the mod is doing: "Planets, not Balls: flight - zoom
  x4.0, planets x4.0", "Turning: x0.25 - max turn rate 0.375 [1.5], turn step 3.25 [13]" and
  "Sensitivity: x0.25 - mouse 0.00488 [0.0195], controller 0.178 [0.711], ..." (each value in use,
  [the game's own]). In combat: "flight in combat - the game's camera" and "Turning: the game's".
  **Keep them on screen** (`bMessagesStay`, on): the three lines stay in the top-right corner, updated
  live, in the look of the game's notifications (the first goes out as a notification to learn that
  look); off: a notification each time something changes. The log has each change as "On screen: ...".

- **Cruise mode camera** (`[Cruise]`, F1 > Testing > Cruise mode, off by default): while the game's
  cruise mode is on, flight eases over to its own zoom and planets vs your ship, and back when it
  ends (combat still uses the combat camera). The log says "Cruise mode on" and "Cruise mode: easing
  to zoom ...", and the on-screen status says "flight in cruise mode".

#### Fixed
- After a grav jump (Seamless Grav Jumps) your ship could stay tiny: the game's camera sat about
  three times further back than usual for a while, and the mod's pull-back followed it. The mod now
  keeps to your usual camera distance and only follows a lasting change over a minute and a half.
- A landing cinematic's close camera no longer lowers the distance the mod pulls back from.

### 0.2.4 - 2026-12-01 (test build)

#### Added
- **Turning follows zoom** (`[Turning] fFollowZoom`, F1 > Testing, 100%): outside combat, while
  zooming, your ship turns slower by the zoom, so turns sweep across the screen at the game's usual
  speed. Combat turning and its perks are never touched. Put back when you leave the pilot's seat or
  open the pause menu. The log says "Turning follows the zoom: ..." and "Turning x0.25 at zoom ...".

### 0.2.3 - 2026-11-30 (test build)

#### Fixed
- **Sensitivity follows zoom** now slows the settings that steer the ship: your mouse and controller
  ship heading sensitivity (Settings > Controls), the ship reticle and the look speed (free look).
  0.2.2 changed two other settings that turned out to make no noticeable difference. Your values are
  put back while the pause or main menu is open, so the game never saves the slowed ones. The log
  says "Sensitivity x0.21 at zoom x4.76: ..." with the values in use.

### 0.2.2 - 2026-11-30 (test build)

#### Added
- **In combat** (`[Combat]`, F1 > Testing): flight and far travel ease over to their own zoom and
  planets vs your ship while you're in combat, and back when the fight is over. The game's own
  framing by default (x1 and x1), so combat plays as the game has it. The log says "You're in
  combat" and "Combat: easing to zoom ...".

- **Sensitivity follows zoom** (`[Sensitivity] fFollowZoom`, F1 > Testing, 100%): while zooming,
  the game's sensitivity settings are slowed by the zoom, so steering and free look move across
  the screen at your usual speed; put back when you leave the pilot's seat. The settings it changes
  are listed in `sSettings` (ship reticle and flight heading so far). The log lists the game's
  sensitivity, look and heading settings at start, to find the free-look and controller ones.

#### Changed
- The camera eases smoothly between numbers (between the flight and combat cameras, and as the
  settings change), where it used to start each view again from the game's framing.

### 0.2.1 - 2026-11-30 (test build)

#### Changed
- **Zoom** works now. 0.2.0's lens change never reached the picture (the game sets its lens again
  later in each frame), so only the pull-back worked and your ship always came out smaller. The
  zoom now goes through the game's own third-person ship lens (Settings > Display), set while you
  fly in third person and put back when you leave the pilot's seat; its usual 70-degree floor is
  lowered while it's in use. The log names the lens: "Zoom: the game's ship lens 90.0 degrees,
  narrowed to ...".
- Each view is now set by **Zoom** (`fZoom`: everything bigger, your ship and the universe alike)
  and **Planets vs your ship** (`fPlanetScale`: your ship smaller next to everything else). Your
  ship on screen is zoom / planets. A 0.2.0 `fShipSize` in your `_user.ini` is turned into the
  zoom it meant.
- Flight defaults to zoom x4 and planets x4: your ship at its usual size, everything else four
  times bigger. Far travel: x3 and x3.
- Grav jumps and boosts: the game moves its camera back from about 51 m to 63-89 m for a few
  seconds; the pull-back now works from your usual distance instead of multiplying that, so your
  ship no longer shrinks to a dot during a jump.
- F1 page: an **Experimental** page, with **Zoom through the game's set-FOV** (`[Experimental]
  bZoomThroughSetFov`, off): the zoom put on the lens the game hands its camera each frame,
  instead of through the ship lens setting. The log reports every 5 seconds which of the game's
  three calls ran while you fly.
- The cockpit lens zoom is gone (it never reached the picture either); the cockpit is left as the
  game has it. Cockpit radius is INI-only.

#### Fixed
- After the cockpit view, third-person flight could push the picture towards your ship instead of
  away from it for about half a second: the cockpit view (where your ship's centre is behind you)
  taught the mod the wrong way for the camera to move. Only third-person flight teaches it now.
  The log names the direction when it changes ("The flight camera looks along its root's ...").
- The distance from the camera to your ship is measured from the ship's own origin: its bounds
  came out as 0 m most of the time and 2,119 m during a boost, which moved the measured centre.

### 0.2.0 - 2026-11-30

#### Added
- F1 settings page (SFSE Menu Framework, optional), styled as Cinematic Conversation Camera SF's:
  General (the mod's master switch) and Testing (every option as switches and sliders, with
  default buttons, tooltips and what each view's numbers come to in camera terms).
- The INI is read again within half a second of a change (the page's or your own).

#### Changed
- Each view is now set by **Planets vs your ship** (`fPlanetScale`) and **Your ship on screen**
  (`fShipSize`) instead of camera distance and lens zoom. The lens narrows by the two multiplied,
  so a bigger ship keeps the same difference in scale.
- Flight: planets x4, your ship 80% (was x4 and 50%). Far travel: x3 and 80% (was x3 and 50%).
  0.1's `fCameraDistance` and `fLensZoom` keys are no longer read.

### 0.1.0 - 2026-11-30

First test build.

- Third-person flight, grav jumps and far travel: the picture pulls back from your ship and the
  lens narrows (`fCameraDistance`, `fLensZoom`), easing in when a view starts. Planets bigger on
  screen, your ship the same or smaller.
- Ship cinematics (docking, landing, takeoff): hooked but left alone by default; their lens and
  distance are logged to tune flight against.
- Cockpit lens zoom (off by default).
- Test options: `[Ship] fModelScale` (your ship's model drawn smaller, picture only) and
  `[GameIniWhileFlying]` (the game's own INI settings, set while flying and put back after).
- Log: the game's ship, flight, space and lens settings at start; each ship view's camera
  distance and lens.
