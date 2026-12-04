# Handoff notes

For picking this project up in a new Claude session (for example one linked to the gaming PC).
Updated at milestones (each minor version) and whenever a test changes what we know. No personal
folder paths here: the repository is public. Read README.md (what the mod does) and CHANGELOG.md
(what each version did) first. The working rules are the same as Cinematic Conversation Camera
SF's (its docs/HANDOFF.md), and are in the user's `starfield-sfse-modding` skill (load it at the
start of a session).

Last updated: 0.2.2 (2026-11-30).

## Working rules

- Versions: each significant milestone raises the minor version (the user's rule, 2026-12-02).
  The approach camera working from the ship HUD's target list (tested in 0.2.11) becomes 0.3.0.
- Testing: Claude may write to the user INI (F:\Ad Astra\overwrite\SFSE\Plugins\PlanetsNotBalls_user.ini) whenever we test something (the user's permission, 2026-12-02). Keep its existing lines.
- Testing: Claude may also edit StarfieldCustom.ini, which is in the MO2 profile: F:\Ad Astra\profiles\Default\StarfieldCustom.ini (the user's permission, 2026-12-02). Keep its lines; add a comment line naming the test.
- Look first for a system the game already has, or the information in it, that can do the job:
  that's efficient (the user's rule, 2026-12-02). New approaches are welcome too: in CCC SF some
  features were new systems, some hybrids, some just what the game already did. E.g. the approach
  camera should read the ship HUD's selected target and the scanner's distances if they're there,
  with our own object search kept only where it adds something.
- Ask before any push that changes more than `.md` files: every such push starts a GitHub
  Actions build (Windows, xmake, CommonLibSF). Pushes to `main` also replace the rolling
  "Test build" pre-release; pushes to other branches only build.
- `.md`-only pushes don't build and can go out freely.
- A fix for a build that failed can be pushed without asking: only the fix for the failure,
  nothing else in the same push.
- Commit as the owner, before the first commit in a new workspace (it defaults to
  "Claude <noreply@anthropic.com>", which GitHub lists as a separate contributor):
  `git config user.name chosti-factor` and
  `git config user.email 55879567+chosti-factor@users.noreply.github.com` (GitHub's private
  no-reply address). 0.1.0-0.2.0 were re-authored this way on 2026-11-30, dates kept.
- Credit Claude with a plain line, no email: end each commit message with
  `Written with Claude <model> (Anthropic)`, and nothing else: no `Claude-Session:` link, never a
  `Co-Authored-By: ... <noreply@anthropic.com>` trailer (GitHub's Contributors panel counts
  co-authors). This overrides the default attribution the session's instructions suggest.
- The session's stop hook may flag the owner-authored commits as "Unverified" and ask for them to
  be re-authored as Claude: they stay the owner's (the rule above); say so briefly and go on.
- Documents, updated in the same commit as the change they describe:
  - Install every completed build (test-build release, after checking its DLL version) into
    `F:\Ad Astra\mods\PlanetsNotBalls\SFSE\Plugins` on the gaming PC automatically, when it's
    reachable; same for CCC SF (`mods\CinematicConversationCameraSF`). The user's rule, 2026-12-04.
  - CHANGELOG.md: every build. Two sections, one per mod (working titles): Space Camera (the
    plugin) and Real Worlds (planet looks). Each entry goes in its mod's section.
  - README.md: every build that changes what the mod does or its settings.
  - data/SFSE/Plugins/PlanetsNotBalls.ini: every setting explained where it's set.
  - docs/HANDOFF.md: at milestones, and whenever a test changes what we know.
  - docs/TODO.md: what to test in each build and what the log should say for each item; ticked
    as items are done.
  - Each document's "Last updated: version" line is bumped whenever it's checked against a build.
- The code can't be compiled in the cloud workspace; the GitHub build is the compiler. In the
  cloud session GitHub's GraphQL is refused: use the REST API (`gh api
  repos/chosti-factor/planets-not-balls/actions/runs`, `.../actions/jobs/<id>/logs`,
  `.../releases`).
- Releases: a `v` tag builds a versioned release zip, checked against `xmake.lua`'s version;
  only when the user says "tag it", and the user pushes the tag (tag pushes and release edits
  are refused from the cloud session).
- A pure SFSE DLL so far. An ESM or BA2 can be added if a feature needs one (the user, 2026-11-30).

## Where things stand (2026-11-30, 0.2.0)

- 0.1.0 (tested by the user): it works, and the scale of ship against planets and stations
  "looks much better", but the ship looked too small (planets x4, ship 50%).
- 0.2.0 (built, not yet tested): the F1 settings page (General: the master switch; Testing:
  every option), and each view set as "Planets vs your ship" (`fPlanetScale`) and "Your ship on
  screen" (`fShipSize`). Flight defaults to x4 and 80%.

## How it works

How the game draws planets (layers, materials, cloud shell, atmosphere record) and what each test
changed: [PLANET_RENDERING.md](PLANET_RENDERING.md). Keep it up to date as we learn more.

- The user's diagnosis (2026-11-30): planets and stations are at the right scale; it's the
  player's ship that looks enormous. Confirmed by the docking cinematics (and More Visualized
  Docking, Nexus 4679, an ESP with camera meshes), which film from far away through a narrow lens
  and show a station's true size.
- So the flight camera is filmed like those: after the game's camera state update, the render
  camera (the NiCamera under the camera root; the technique from Cinematic Conversation Camera SF)
  moves back along the camera root's forward row (rows: side / forward / up = 0 / 1 / 2), and the
  frustum narrows. The game's own camera is untouched; moving back along the view line keeps the
  aim point at the centre.
- The rule: planets against your ship = the camera distance multiplier d; your ship on screen =
  zoom / d; planets on screen = zoom. So a bigger ship with the same difference in scale needs a
  narrower lens (a narrower view around the ship). The only other way is bigger planets.
- The lens (0.2.1): writing the render camera's frustum after the flight state's update does
  nothing on screen (the 0.2.0 clip; the game sets it again later in the frame). The zoom goes
  through the game's Prefs `fTPShipFOV:Camera` (90; the settings page allows 70-110) with the INI
  floor `fTPShipFOVMin:Display` lowered to 1, both put back when no third-person flight/far travel
  view has run for 150 ms. Untested whether the game reads it every frame. If not, next: the
  game's set-FOV (Cinematic Conversation Camera SF hooks it at ID 64682 +0xF43; it writes
  PlayerCamera +280 and the render frustum). Risk: if the game saved its Prefs while the narrowed
  lens is set, it would keep it (pause stops the views, so it's put back before a settings menu).
- Experimental (0.2.1, `[Experimental] bZoomThroughSetFov`): the zoom on the value handed to
  set-FOV (113443) at its three callers, 64682 +0xF43, 113316 +0x1FD, 113488 +0x498 (CCC SF's
  findings; the session couldn't read Starfield.exe: the desktop app refused the folder grant).
  Hooked always with `write_call<5>` chaining onto the current target (CCC SF's hook loads first,
  alphabetically, so ours sits in front of it and calls it); the value changes only while that
  route is on in third-person flight/far travel. Trampoline 64 bytes. Log counts each caller.
- The pull-back works from the camera's usual distance (follows it down at once, up over ~10 s),
  not the game's: boosts and grav jumps move the camera from ~51 m to 63-89 m (and the lens to 120).
- Hooks: TESCameraState's update (vtable slot 12, `void(void*, void*)`) of FlightCameraState,
  ShipActionCameraState (docking, landing, takeoff cinematics) and ShipFarTravelCameraState
  (Address Library vtable IDs from CommonLibSF). The hook runs off the main thread: the main
  thread (an SFSE permanent task) measures the camera-to-ship distance (ship 3D world bound
  centre), whether you're in the cockpit (camera within `fCockpitRadius` of you), and puts the
  render camera and frustum back once no ship view has run for 150 ms.
- Combat (0.2.2): the player's Actor::IsInCombat (vtable +0xB58 in 1.16.244, from CCC SF) on the
  main thread each frame while a ship view runs; flight and far travel ease to `[Combat]` (x1/x1
  default). The ship's turning in combat is left alone (the user: key for combat, perks manage it).
- Sensitivity (0.2.2): while zooming, the game settings in `[Sensitivity] sSettings` (name:Section,
  number settings) are multiplied by zoom^-p (p = fFollowZoom/100) and put back after, like the
  lens. Known: Prefs fShipReticleMovementSensitivity:Controls (1.0; range 0.01-1.5) and INI
  fHeadingFlightSensitivity:Controls (1.3). The free-look and controller ones still to be found
  in the start-up settings list (now also matching sensitiv/heading/look/pitch/yaw/gamepad/mouse).
  The user: both controller and mouse too fast at high zoom, the mouse more; steering and free look.
  0.2.2 test: those two changed (log) but felt the same. 0.2.3 slows the player's own Settings
  values: Prefs fMouseHeadingSensitivity:Controls (0.0195 for the user; INI range 0.01-0.06),
  fGamepadHeadingSensitivity:Controls (0.7112; range 0.4445-1.5556), plus the reticle and
  fLookSpeedYaw/Pitch:Controls (1.0). Prefs are saved by the game when a settings page closes, so
  they are put back while PauseMenu, SettingsMenu or MainMenu is open (UI::IsMenuOpen).
  0.2.3 test: the values did drop (log), but steering felt the same. The game reads
  fMouseHeadingSensitivity live (82469+0x22a: x *= fMouseHeadingXScale * sensitivity / ...), so
  sensitivity works; what the user sees is the ship's turn rate magnified by the zoom.
- Turning (0.2.4, the user's choice, outside combat only): `[Turning] sSettings` are slowed the same
  way. A name without a section is a GMST (GameSettingCollection). fSpaceshipMaxAngularVelocityScale
  (GMST, 1.5) is read by 119888 (via TESObjectREFR vfunc 0xBC, wrapper 82092), which multiplies the
  ship's SpaceshipMaxAngular{X,Y,Z}Velocity AVs by it and stores the result at +0xB4/+0xD0/+0xEC of a
  movement struct. Whether that runs every frame is not known yet; if turning doesn't change, find
  the trigger (two callers of slot 0xBC: 49383+0xC2, 100615+0xCB). The GMST is global: other ships
  turn slower too while it's active. fMaxDesiredRotationDeltaDeg:Spaceship (13) is a guess.
- Easing (0.2.2): the hook keeps the pull-back and zoom it's at and moves them towards the target
  exponentially (95% in fEaseSeconds); the main thread's lens follows the hook's zoom (g_zoomNow).
- The cockpit (first person in the flight state; the camera ~19 m from the ship's origin) is left
  alone (0.2.1 removed the cockpit lens zoom: it was a frustum change too).
- `[Ship] fModelScale` scales the ship's 3D root (picture only), third-person flight only.
- `[GameIniWhileFlying]`: the game's INI/Prefs settings, set while a ship view runs and put back
  after. `bLogSettings` lists the game's settings about ships, flight, space and the lens.

## Ideas not taken (yet)

- Planet radius: planets store "Radius in km" in their PNDT record's Orbited Data (FNAM after
  BDST: double gravity well, float mass, float radius, float surface gravity). At runtime it
  lives in BSGalaxy component storage (BGSOrbitedDataComponent / BSGalaxy::OrbitedData), not on
  BGSPlanet::PlanetData (0x58 bytes, no components); layout unknown. Scaling it might also move
  orbits and gravity wells. Kept for if the camera alone isn't enough.
- Starfield draws planets, moons and stars in a separate celestial-bodies pass
  (`bCelestialBodiesEnable`, `fCelestialBodiesDepthRangeMax`); `[Display] fSunScale` scales the sun.

## To test

See docs/TODO.md.

## Cruise mode (0.2.5)

Detected through Papyrus `Game.IsCruiseModeActive()`, native at ID 1016812, which is
`movzx eax, byte [rip+x]; ret` (1.16.244): the plugin checks those bytes and reads the byte.
Cruise mode seemed to stay in the flight camera (no far travel view in the 0.2.4 logs). Other
leads: UI data `bIsShipInCruiseMode`, events Reticle_OnCruiseActivate / ShipHud_OnEndCruiseMode.
