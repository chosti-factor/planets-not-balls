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

## Test G round 3 results (2026-12-04)

Colour maps great; Washakie's own clouds good; reliefs good; the rest of the planets very good and
realistic. Ice caps on Jemison and Akila look like a messy palette-knife painting. Oceans: no
difference seen, hard to tell under the clouds. Titan/Venus haze looked like a halo (perhaps the
planets' own shading at the rim).

## Test H: the approved look, automatic, on new planets; Mars and Luna; gas giant bands

New mod `PlanetsNotBalls - Test H New Planets`, at the top of the PlanetsNotBalls mods in MO2.
It needs the Detail Test (relief textures) and Test G (the valleys mask) on.
- Gagarin (light relief, ice caps, colour map, its own cloud pattern), Kreet (valleys relief,
  ice caps, colour map), Europa (valleys relief), Volii Alpha (light relief, own cloud pattern):
  all chosen automatically, clouds x3 with the fading edge. Do they look right with no tuning?
- Mars and Luna: four layers instead of one (layers 2-4 with Surface Detail relief: Mars dunes,
  sparse craters, eroded rock; Luna dusty, saturated and plain craters). Up close: relief?
  Anything broken (black, missing, wrong colours)? From far: unchanged?
- Gas giant bands drifting: Jupiter, Saturn, Agamon (Jemison's system) get a jets flow map on
  their _atmosphere material (bands alternating east and west). Moving? Smearing? If nothing moves,
  that template doesn't flow, or the _atmosphere isn't what's drawn.
- MO2: Tests A, B, C, E off (superseded or dropped); D and F stay off; Detail Test, F2, G, H on.

## Test 0.3.6 results (2026-12-05)

- The atmosphere fields read right now: e.g. height 120000 m / 80000 m, aerosol density 3 / 1,
  scattering scale 0.8-0.9, edge exponent 1.5-2, edge coefficient 1 (so the "softness" slider is
  the edge exponent and "edge glow" the coefficient). 599 changed: edge glow x2, haze x2.
- Akila still evenly milky white (clip 2026-12-05 09-41-48): with the atmosphere changes now
  small and right, and Jemison and Washakie fine, the cause is Akila's shell haze (Test G's
  layer 3 haze, deployed 12-04 00:17, just before the white was first seen): its tint and edge
  fade aren't honoured, so it's an even white veil. Removed from Akila (clouds x3 with the fading
  edge, like Jemison's). The shell haze idea is dropped; the real atmosphere's haze is the way.

## Test 0.3.5 results (2026-12-04)

- Planet look works (the docking blur fades in on planets; grav jumps fine). But an image-space
  modifier is screen-wide: it blurs the ship too. Idea: a depth-of-field modifier focused near
  (the ship sharp, the far planet blurred), its focus set live as CCC SF does.
- Akila still milky white (less): 0.3.5's raw dump shows every atmosphere field was 8 bytes early,
  so "edge glow x6.05" was scattering scale x6.05 and "softness x1.5" the aerosol phase function
  (0.76 -> 1.14). Fixed in 0.3.6. Ice caps not judged (too white).
- Clouds and rim strength: happy; polish later. The blue at the outer edge of Akila's clouds is
  the haze band (gradient in the right direction).

## Test G round 4 results (2026-12-04)

- Ice caps much better (the colour maps baked from the cap relief). Not said yet which of the two
  (Jemison smooth snow, Akila ice relief) is preferred.
- Linnaeus II's oceans looked the same: even layer 1 at 0.08, the ocean layer at 0.1 and the
  blender's flags on show no glint with no clouds in the way. Roughness doesn't reach the screen
  from orbit; glossy oceans need another way (or are dropped).
- Clouds (fading edges) look better; a bit more tuning later.
- With 0.3.3's atmospheres at edge glow x6.05, softness x1.5 (and height x10, haze x6 on 2 of
  599): a white atmosphere, and the whole planet turned bright white. Screenshot and video on the
  gaming PC. Likely the edge coefficient x6 (the edge effect spreads over the disc); which planet
  to ask.

## Test G round 4

- Ice caps, two ways: Jemison smooth snow (30% of the ice relief, roughness 0.5); Akila the ice
  relief (100%, roughness 0.5). Both colour maps baked again from the new layer 1 relief, so the
  colour's shading matches the relief on the caps (it had the rock's under the ice before; likely
  the "palette knife").
- Oceans without clouds: Linnaeus II (Linnaeus system) has oceans and no cloud shell. Both glossy
  ways at once: layer 1 roughness 0.08 under the oceans, the ocean blender's flags 1-3 on, the
  ocean layer 0.1. Also ice caps (smooth) and its colour map.
- Cloud shells fading out toward the edge (all cloud layers, 50 to 85 degrees, to nothing):
  Jemison and Washakie. Looking straight down they should look as before.
- Haze, other kind: Akila, like the reference photo (a thin blue band hugging the horizon, clear
  over most of the disc): smooth and even, blue, starting at 62 degrees, 90% at 88. Akila's clouds
  fade out toward the edge too (as Jemison's and Washakie's). Patchy was not wanted.

## Test 0.3.3: atmospheres and filters found

0.3.2's log: "Atmospheres: 0 form(s)" and "Planet look: 0 photo mode filter(s)": CommonLibSF's
TESDataHandler formArrays read empty in 1.16.244 (the form types are right: ATMO 173, PMFT 210, as
the game's own form factories say). So the 0.2.17 edge glow never applied either. 0.3.3 finds them
by form ID (Forms.cpp).
- Log: "Records: N found by form ID in N ms" (how long it takes at load), then "Atmosphere
  ...: ...; height H, haze (Mie) a b c" (12 lines), "Atmospheres: N with height x1 and haze x2",
  and "Planet look filter 1: '...'" lines.
- Then the 0.3.1/0.3.2 tests below as planned.

## Test 0.3.2: atmosphere height and haze

- Test INI: [Experimental] fAtmosphereHaze=2.0 (with fAtmosphereEdgeGlow=2.55 from 0.2.17).
- Log at load: "Atmosphere ...: ...; height H, haze (Mie) a b c" for 12 of them, then
  "Atmospheres: N with height x1 and haze x2". Height and haze "?" means the offsets are wrong.
- Look at planets with air (Jemison, Akila, Venus, Titan) from orbit: hazier limb, at the
  atmosphere's own height?

## Test G round 3: haze shells (Titan, Venus)

The cloud shell is already a collision-free sphere a little above the planet. On Titan (orange)
and Venus (pale yellow) its third layer is now a haze: an even tint, clear looking straight down,
thickening toward the planet's edge. Clouds x3 and the rim as in Test B. Only near: the far
version of the shell has one layer, so from very far the haze isn't there.
- Does it read as an atmosphere, or as a coloured ring too high above the ground?

## Test 0.3.1: planet look (photo mode filters)

- The log, at game load: "Planet look filter N: '<name>' (type 2, modifier ...)" for each photo
  mode filter, then "Planet look: N photo mode filter(s)".
- F1 > Experimental > Planet look (on in the test INI): fly toward a planet or moon. The filter
  fades in with the approach ("Planet look: <name> (N) xx%" on screen), and out as you turn away.
  Log: "Planet look: '<name>' (...) on" / "Planet look: off".
- Try several filters (Filter slider) and strengths; say which ones suit (haze, blur, bloom).
- Crash check: load a save while it's on, grav jump with it on.

## Test G round 3: clouds

- Jemison: fluffier clouds (the large tiling layer is the game's "large fluffy dense"; the small
  one 1.5x finer).
- Washakie: in the game it has the very same clouds as Jemison. Now its own pattern, two of the
  game's blended (more clouds: about 14% cover instead of 6%), from near and far.
- Akila: clouds as before (pattern and tiling), to compare.
- Cloud speed now x3 (was x3.5), on all three. Per pattern possible (Oceanic sparse/dense, Super
  Rotation): say if one kind looks too fast or slow.
- Oceans, two ways to make them glossy (a sun glint), one per planet:
  - Jemison: layer 1's own roughness map is 0.1 under the oceans (the ocean layer's 0.15 too).
  - Akila: the ocean layer at 0.15, with the ocean blender's flags 1-3 switched on (maybe one is
    "blend roughness").
  - Both: ocean ripples back to the game's (0.02); Test C's 0.3 likely made Jemison's oceans look
    rough. Look from the day side with the sun low over the water.
- Still open from round 2: how the ice caps look (Jemison, Akila).

## Before packaging Real Worlds

- Rebuild the Surface Detail textures with build_planet_detail.py: the 2K/4K build folders in the
  workspace are older than the irregular crater_sparse relief (they still have round craters).
  The Detail Test on the PC has the right (irregular) one.

## Test G round 2 results (2026-12-03)

- Both calmer reliefs looked good: use both, spread across planets for variety.
- Oceans looked the same on both planets: matte, no glint. Jemison's look rough from some light
  angles. Next: back to the game's ripple strength (0.02, ours was 0.3), and find why the
  ocean's roughness changes nothing (the blender may not pass roughness; or the planet shader
  ignores it from orbit).
- Ice caps: not reported yet.

## Test G round 2: calmer relief, two ways

Round 1: planets look nicer and more realistic; the relief is a bit strong, most on Akila. Oceans
looked better than the game's (the glint comparison wasn't watched).
- Akila: the relief at 60% everywhere (layer 2 0.6 -> 0.36, layer 3 0.25 -> 0.15).
- Jemison (same game settings as Akila): full strength, with smooth "valleys" where the relief
  fades out (`PlanetDetailMask02_mask.dds`, about a quarter of the ground at 20%).
- Polar caps as ice on Jemison and Akila: smoother and glossier than the land around them, no
  rock relief on them, from near and from far.
- Pick one way (or both) for the add-on. Also compare the ocean glint: Jemison 0.15, Akila 0.45.

## Test G: the colour map planets with the full look

`PlanetsNotBalls - Test G Full Look`, below Tests A-D, C and the Detail Test in MO2 (it replaces
their files for these planets). Disable Test D and Test F; keep Test F2 on.
- Jemison: relief, clouds x3.5, soft rim, ocean roughness 0.15, F2 colour map.
- Akila: the same, ocean roughness 0.45 (compare the sun glint with Jemison's).
- Washakie: relief, clouds x3.5, soft rim, F2 colour map.
- Callisto: relief, F2 colour map (no clouds).
- From far away the clouds now keep x3.5 and the rim (the far version was the game's before).

## Test 0.3.0: the new settings layout

Result (2026-12-03): the F1 pages are as planned; the approach camera works (ships, stations, planets in the 30-degree cone),
and hails ease to the game's framing. Still to check: cruise mode counting only planets.

1. Log at start: "Your _user.ini: [Approach] fZoom=6.06 moved to its 0.3.0 place(s)" (and the
   others), then "approach: on; ships on within 9 deg, ... close-up zoom x6.06 planets x5.00; ...".
2. F1: pages General, Flight, Cruise, Situations, Ship cinematics, Controls, Experimental, Debug;
   your values in the new places; Cruise > Planets greyed while "Same as flight" is on.
3. Cruise mode: only planets drive the close-up camera.
4. A hail: "Hail: a conversation opened in a ship view - the game's own framing until it ends",
   and "Hail: easing to zoom x1.00, planets x1.00".
- tools/Extract-GameFiles.ps1 (+ .bat), copied to F:\Ad Astra\Tools: extracts only the files
  matching -Filter from the game's BA2s (GNRL/DX10, v1-3, zlib/LZ4), textures with a DX10 DDS
  header. Format checked on OldMars - Textures.ba2 (v2 DX10, zlib); the C# itself not compiled here.

## 0.3.0 (milestone): the approach camera works

0.2.17 test: ships and stations good at 9 degrees (now on the F1 page too); planets counted only
when looking at their centre -> their own angle, 30 degrees (fPlanetsAheadAngle). Clouds x3.5
look good. Test F colour maps (Akila, Callisto) look good, but they're made from the
High-Resolution Planet Textures mod (closed permissions): the published version must start from
the game's own maps. Atmosphere glow (fAtmosphereEdgeGlow=2.5) and the StarfieldCustom haze still
to look at.

## Test 0.2.17: planets by the HUD's icons, 9-degree cone, HUD types

0.2.16 test (12-02 21:21-22:30): tracked targets decode (names, form IDs, types: 1 star system,
2/5 ships, 4 stations/staryards/signals, 7 planets/moons; "planet/moon" flag only on the body
you're near). Ships and stations drive the approach well; the cone (30 deg) too wide (user: 1/4-1/3
-> 9 deg). Planets: no distance (their form IDs aren't references). The HUD text log shows each
on-screen icon's distance: root.Menu_mc.Reticle_mc."OnScreenIcon: Washakie".Internal_mc.Distance_mc.Text_tf
= "5614 KM" (also "0.3 LS"). Game's fMinimumCelestialOrbitRadiusMultiplier is 1.05 (1.02 set).
1. Log: "HUD target icons (N): 'Akila' "0.1 LS" at x,y (n deg)" every 10 s: check the degrees
   match where the marker is (0 at the crosshair, about 15-20 at the screen's top edge zoomed).
2. Fly at a planet with its marker near the crosshair: "Approach: HUD target 'Akila' ... (planet or
   moon, type 7) n km away" and the camera shifts between 20,000 km (user INI) and 5,000 km.
3. Ships only count within 9 degrees.
4. Atmospheres (user INI fAtmosphereEdgeGlow=2.5): log "Atmospheres: N form(s), N with readable
   values; N changed" and sample lines with edge exponent near 2 (the CK default) if the offsets
   are right. In game: a stronger glow around atmosphere planets' edges (or only on the star map:
   the CK page mentions the galaxy map). Offsets from the game's field list (BGSAtmosphere size
   0x158, Settings +0x38; ScatteringSettings: ScatteringScale +0x54, EdgeEffectExponent +0x58,
   EdgeEffectCoefficient +0x5C; reflection setup at 0x8BB770 / 0x8BBBE0).
- Round 3 materials: clouds x3.5 (A); Jemison's ocean back to its own colour. Round 2 results:
  Akila's soft rim nice (needs a little tweaking), Titan's different; red ocean exactly on the
  oceans; no ripples or flow seen (Codos ocean, Jupiter, Mars): flow only works on effect
  materials (atmospheres are 3LayerEffectEmissive, planets 4LayerStandard/1LayerStandard, deferred).

## Test 0.2.16: tracked targets read in the right place

0.2.15 test (12-02 17:53-18:35): selected targets worked (ships 235 m and 985 m). The tracked list
came out as pointers (62-70 entries, all '' type <address>, all "planet/moon cruise course
hovered"): the record's values start at +0x50, not +0x40 (the dump shows the first value's vtable
there), so 0.2.15 read each value's owner pointer. 0.2.16 adds 0x10. "HUD distances": nothing found
in 15 searches. Cruise: no "given back" in the middle of cruise; some 2 s before cruise ends (the
arrival). Haze: the three [SpaceScattering] values were set at 17:53:44 (look in game unknown).
1. Log: "HUD tracked targets (N): <id> '<name>' type <small number> ..." with real names; only
   the course marked "cruise course", only planets "planet/moon".
2. Nothing selected, fly at a ship or a station: "Approach: HUD target '<name>' ..." and the
   camera shifts.
3. The type numbers for ships, stations, planets (for classing by type instead of name).

## Test 0.2.15: the HUD's tracked targets, decoded

0.2.14 test (12-02 16:32): the selected target works: The Eye (00012894, base GBFM 0x41, so
"ship") 1320 -> 163 m, the camera eased from x2.3 to x4.0 (the close-up set). Planet selected:
a BGSPlanet::PlanetData (form type 0xBA), no distance. Crosshair route: never anything in a ship.
HUD list: the raw dump showed the array value's entries at +0x88/+0x90, 0x430 bytes each (10
entries), the low-frequency target record: uniqueID (form ID) +0x40, handle +0x60, name +0x80,
uTargetType +0xA0, isInfoTarget +0xC0, bIsHoverTarget +0xE0, bIsCelestialParentBody +0x1C0,
iLevel +0x280 (values at +0x18). 0.2.15 reads it.
1. Log: "HUD tracked targets (N): <id> '<name>' type .. ..." - names and types right?
2. Nothing selected, fly at a ship and a station: "Approach: HUD target '<name>' ..." and the
   camera shifts; stations named as such.
3. Planets in the list: which type number do they have?
4. Experiment: "HUD distances: found the list at menu +0x.." (the 0x220-byte entries with names
   and distances, searched across the menu) or "no list ..." after 30 s. If found, near a planet:
   "Approach: HUD target '<planet>' ... (planet or moon)" in km on screen.

## Test 0.2.14: selected target from the game's reticle global

Clues from Cassiopeia Papyrus Extender (its function list; its GetReticleTarget reads the dword
at exe RVA 0x5E6D6C8 and looks the form ID up; the ship HUD's code reads the same global; its
GetLoadedReferences walks every loaded cell's references at cell +0x80/+0x88). The game's own
condition GetDistanceFromCelestialBody (registration at 0xC431D, evaluator 0xC1D300) measures
planet distance; not called yet (its calling convention isn't worked out).
1. Select a ship, then the staryard: "Selected target: ..., a TESObjectREFR (form type 0x..),
   base ... form type 0x.." and "Approach: your selected target ... m away ...", the camera shifts.
2. Select a planet: "Selected target: ... a <planet class>"; then the HUD list's lines (if found).
3. Nothing selected, a ship or the staryard in the middle of the screen: "Under the crosshair:
   ... m away" (the game's crosshair pick, exe RVA 0x61EFF10 -> [p] -> +0xD0, checked by form ID;
   from the same Papyrus extender's GetCrosshairRef). Does it work in a ship at all?
4. Nothing selected: the HUD list as in 0.2.13 ("found the ship HUD's target list" or the raw dump).

## Test 0.2.13: HUD target list by search; ship model size off

0.2.12 (12-02 02:32): "list not understood" still (begin/end at the array value +0x88 wasn't a
list), and setting the ship model size to x2 crashed in ScaleShip (ShipCamera.cpp:567, a garbage
child pointer from NiNode::children: the skill's own warning). Ship model size switched off.
The list is now searched: pairs in the array value +0x000-0x2F8 and one pointer deeper +0x00-0xF8,
kept if the entries have names and distances (at +0x18 in each value).
1. Log: "HUD targets: found the ship HUD's target list at the array value +0x..", then
   "N tracked", "Approach: ..." lines; or after 20 s "the array value at ..., raw:" (send it).
2. Same flying as 0.2.11 (nothing selected, selected, a planet).

## Test 0.2.12: the ship HUD's target list, read where the game reads it

0.2.11 (12-02 02:17): provider found at menu +0xA68 (the menu pointer is 0x190 into the object);
the list not understood. The array value (provider +0x48): its +0x28 part's getter (vtable RVA
0x4C71B58, slot 0x58) returns +0x28 of it, i.e. the array value +0x50 ("dataA"), and the HUD code
reads entries from there +0x38/+0x40 (stride 0x220), so begin/end at the array value +0x88/+0x90.
Simple values keep their number at +0x18 (bool/int value vtables' reset, slot 0x58).
Same test as 0.2.11 below; log: "HUD targets: found the ship HUD's target list", "the first
entry, raw: ...", "HUD targets: N tracked ...".

## Test 0.2.11: the ship HUD's target list

0.2.10 test (12-02 01:52): the cell's list held only your ship; no pointer from a model back to its
reference; the HUD text showed names and distances (ships in M, planets in KM/LS/AU) but only for
the selected target or with the scanner open. The HUD's data provider (SpaceshipHudMenu +0x8D8,
"targetArray" of 0x220-byte entries: name +0x30, screen x/y +0x50/+0x70, distance +0xF0,
angleToCrosshair +0x110; iInfoTargetIndex +0x2E8, iHoverTargetIndex +0x308; each a 0x20-byte UI
value, number offset found at runtime) is read directly in 0.2.11.
1. Log: "HUD targets: found the ship HUD's target list (N entries ...)" then "HUD targets: N
   tracked (selected #.., under the crosshair #..): 'name' d m, a deg; ..." - are the names and
   distances right? Compare with the HUD text lines (bLogShipHud) when one is selected.
   If instead "list not understood yet; its value: ..." - send the log, the raw value is in it.
2. Fly at a ship and the staryard with nothing selected: "Approach: the nearest target ahead ...".
3. Select one: "Approach: your selected target '...'".
4. Near a planet or moon: "(planet or moon) ... km" in the on-screen line; planets' distances
   25,000-5,000 km (the user's choice): Akila in orbit (8,582 km) should be about 85% close-up.
5. Ship model size, x1.5: bigger now?

## Test 0.2.10: objects from the scene

0.2.9 test (12-02 01:35): the cell's list is at CommonLibSF's +0x80 and the reference's cell at
+0xB0 (no CommonLibSF fix needed), but the list held only your ship ("1 reference(s)") near two
ships and a staryard. 0.2.10 also walks the 3D scene your ship's model is in.
1. Log once: "Approach: a model's reference at +0x.. (checked on yours too)".
2. Log every 10 s when it changes: "Approach: N object(s) around: a from the cell's list, b from
   the scene (c model(s) under your ship's <class> '<name>'): X ship(s), Y station(s) ...".
3. Near a ship or the staryard: "Approach: ship ..." / "station or structure ..." and the camera shifts.
4. Ship HUD research: select a ship and the staryard with the crosshair, open the scanner near a
   planet. Log: "Ship HUD research: N text field(s)", then "Ship HUD: root.... = "..."" lines with
   the target's name and distance: those paths are what the approach camera could read.

## Test 0.2.9: approach camera finds objects

0.2.8 test (12-02 01:18): "0 reference(s)", your ship "isn't in its cell's list"; nothing changed
near two ships and a staryard. Your ship's base is form type 0x41 (BGSGenericBaseForm), so other
generic base forms (stations?) may count as ships: check the kind in the log lines.
1. Log, first time in a space: "Approach: a reference's cell at +0x.. ; the cell's references at
   +0x.." (not "not found"), then "this space has N reference(s): X ship(s) ...".
2. Then the 0.2.8 items below.

## Test 0.2.8: approach camera, ship model

Install the 0.2.8 test build (the 0.2.7 one was never installed: the 12-02 log says 0.2.6).
1. Fly towards a station (Akila's staryard, the Den, the Eye). From 3,000 m the camera should ease
   towards the close-up numbers (x1 zoom, x1 planets: the game's camera) and be there by 500 m.
   Log: "Approach: station or structure ... m away ... % of the way to the close-up camera".
2. Same with another ship (1,500 m to 200 m). Log: "Approach: ship ...".
3. First log line in each space: "Approach: your ship (...) is in its cell's list" and "this space
   has N reference(s): X ship(s) ...". If it says "isn't", or 0 references, the cell's list isn't
   where CommonLibSF puts it and nothing will be found.
4. Asteroids, debris or wrecks picked up as structures? (form type and size are in the log line).
5. Experimental: bAnyDirection=1 (F1: "Nearest object in any direction").
6. Ship model size (F1 > Testing > Ship model, e.g. x1.5): does the ship look bigger now?
   Log: "Ship model shown at x1.50".
Still to find in the game: the locked target, and planets' distances.

## Test 0.2.7: transitions between flight modes

The 0.2.6 session (Codos fine, no crash; status kept on screen; "transitions not as smooth as
before"): the log shows
- "Camera given back to the game (left the ship views)" in the middle of cruise mode (02:49:16,
  02:50:29, 02:52:41), with "Taking the picture" again 5 ms later and the zoom easing in from x1.05:
  stalls counted as leaving. Fixed: a view ends after 4 missed per-frame ticks.
- "usually 23.8 m" against the camera's 61 m after loading (0.2.5's filter, creeping up over 90 s).
  Fixed: set after 0.5 s settled at 20-300 m, follows only 0.6-1.6x of itself.
- The forward sign flipped at 02:47:39 and 02:50:46, then back when the camera was 474 / 562 m off.
  Fixed: voted only near the usual distance, 60 frames.
1. Cruise mode in and out, cruise arrival, boost, cockpit and back, combat in and out: no pops.
   Log: no "Camera given back" in the middle of flight; "Your usual camera distance: ~60 m" once.
2. No "The flight camera looks along its root's -row 1" lines unless the ship really changed.

## Test 0.2.6

Crash 2026-12-01 02:35 on the way to Codos (Crashlog_2026-12-01_02-35-21): access violation in the
game's renderer (thread "CreationRenderer 4", Starfield.exe+0x2A2E685 in ID 143257, writing into a
draw list); no plugin in the backtrace. The PlanetsNotBalls log ends 15 s earlier, in normal flight.
Two suspects:
- 0.2.5's messages: sent (and the HUD looked up) from SFSE's per-frame task, which ran on many
  threads ("On screen" lines from thread IDs 24988, 7184, 26964, ...). UI work from a job thread can
  break the interface's state. 0.2.6 keeps all UI work on the main thread (as CCC SF's watchdog).
- The detail materials (Codos uses the same detail mask + tiling relief as Jemison, which was fine).
1. Fly to Codos again with 0.2.6 and the detail test on. Crash again: try once with the detail test
   off in MO2. No crash: the messages were the likely cause.
2. Messages: no repeats every 3 s; log "On screen" lines only when the view, zoom or multipliers change.
3. Kept on screen: after the first three notifications, "HUD: the game's notification is ..." and
   "HUD: the status on screen takes the notifications' look ..." (0.2.5 logged neither, and never
   kept them on screen), or "HUD: couldn't reach HUDMessagesMenu (...)" saying why.
4. FPS: Jemison looked "amazing" with the detail test but may cost FPS; compare with it on and off
   at the same spot.

## Test 0.2.5

1. On-screen messages, only in third-person flight: the first time, three game notifications
   ("Planets, not Balls: flight - zoom x4.0, planets x4.0", "Turning: x0.25 - max turn rate 0.375
   [1.5], turn step 3.25 [13]", "Sensitivity: x0.25 - mouse 0.00488 [0.0195], ..."); after that the
   three lines stay in the top-right corner (Keep them on screen), updating as the zoom eases. Gone in
   the cockpit, menus, on foot. Log: "HUD: the game's notification is ...", "HUD: the status on
   screen takes the notifications' look: font ...", "On screen: ..." per change.
1b. Cruise mode (F1 > Testing > Cruise mode, turn it on, set a different zoom): entering cruise mode
   the camera eases to it, and back after. Log: "Cruise mode: found the game's flag" at the first
   flight, "Cruise mode on", "Cruise mode: easing to zoom x..", "Cruise mode off". Status line:
   "flight in cruise mode - zoom ...". If cruise turns out to use another camera (far travel), the log
   shows "View: far travel" instead.
2. Grav jump with Seamless Grav Jumps: right after the jump the ship may look small for a while (the
   game's camera sits ~148 m back instead of ~51 m, clip 2026-12-01 01-34-02), but no smaller than
   the game's own view makes it; the log's "usually" distance stays near 51 m.
3. Turning in 0.2.4 (the user didn't say yet how it felt): x0.25 at x4 outside combat.
4. Still open: is the far-from-ship camera after a grav jump the game's/SGJ's own behaviour? Check
   once with F1 > General off.

## Test 0.2.4

Sensitivity in 0.2.3: the log shows your mouse value cut to a quarter (0.0195 to 0.0048 at x4) and
the game reads it live (82469 multiplies by it), but steering felt the same: the speed on screen is
the ship's own turn rate times the zoom. The user chose: slow the turn rate outside combat.
1. Outside combat at x4: turns should sweep across the screen about as fast as the game's camera
   does without the mod. Log: `Turning follows the zoom: fSpaceshipMaxAngularVelocityScale 1.5, ...`
   then `Turning x0.25 at zoom x4.0x: ...`.
2. If turning still feels the same: the turn rate is worked out once (not every frame); next step is
   to find where and refresh it.
3. Combat: `Turning back to the game's` when combat starts; turning as the game has it.
4. With both sliders at 100% steering may feel heavy (mouse slowed too): try Sensitivity at 0%.

Glitches reported in the 0.2.3 test, waiting on a clip and a check with the mod switched off:
- The camera doesn't come back to normal after a grav jump (log: the game's camera 1,830-1,900 m
  from the ship for a while after the jump, usual 59 m).
- After the landing sequence the camera goes very wide on the ground (log: landing cinematic at
  10.8 m pulled the usual distance down to 11 m; the mod gave the camera back 4 s later).

## Planet detail: two packs and the local build

tools/build_planet_detail.py builds everything from the game's `Starfield - Materials.ba2`: materials
for all 1,464 rocky worlds, the 13 reliefs at 4096 (4K pack) and 2048 (2K pack, made from the 4096
master so both show the same ground), the mask, optional zips. How to run it:
docs/BUILD_SURFACE_DETAIL.md. Full run here: 6.0 min, peak 5.6 GB; output byte-identical to the
tested set. 4K pack 325 MB (zip 275), 2K pack 117 MB (zip 72).
1. Run it on the user's PC (Python 3 + numpy): does it finish, how long, any error?
2. 4K pack in game: sharper up close than the 2K? FPS and VRAM compared with the 2K.
3. The 2K pack's reliefs are new (from the 4K master): same character as sample test 2, different
   arrangement. Any kind that lost or gained too much?

## Planet detail: sub-types (sample test 2)

First sample (rock / ice / cratered only): "overall the results are great"; the user asked for
variations so it's not 3-4 patterns on a thousand worlds. Now 13 reliefs (tools/detailnormal.py
KINDS, strength per kind in STRENGTH): rock (rugged, eroded valleys, mesas and scarps, dunes, lava
plains), ice (ridged lineae, snowfields, chaos plates, pitted), cratered (standard, young plains,
saturated, dusty and worn). tools/planetdetail.py picks one per layer from the game's own clues:
- rock: the map number Bethesda picked (rock_01-10) cycles through the five; a sand-coloured layer
  gets dunes, a dark one lava (rock layers rarely carry a colour; their normal intensity follows the
  layer's place, not the ground).
- ice: bright and clean, or normal intensity <= 0.1: snowfields; else by map number.
- cratered: dark colour (< 0.3): young plains like maria; intensity >= 0.7: saturated; <= 0.25:
  dusty; else by map number.
Each planet's layers also tile at their own size (0.8-1.25x, from the planet's name), and one planet
never repeats a relief (a layer whose pick is in use takes the next of its kind; the user's call).
All 1,464 rocky worlds: 160 combinations, none with a repeat. Size: 1,464 .mat files 49 MB, 13
reliefs + mask 73 MB, 122 MB installed, about 75 MB zipped (BC5 barely compresses). Counts: cratered_sparse 707, saturated 556, dusty 550, cratered 499,
ice_snow 352, rock_eroded 306, dunes 293, mesa 293, rock 214, lava 203, ice_chaos 78, ice 60,
ice_pitted 41.
Sample (MO2 test mod): Jemison (lava, mesas), Akila and Codos (rugged, dunes), Washakie (dunes,
mesas, lava), Rell (young plains x3), Europa (ridged, pitted), Ganymede (dunes, chaos, cratered),
Callisto (cratered, saturated), Titan (dusty, snowfields), Miranda (chaos, snowfields, saturated),
Io (mesas, dunes), Venus (mesas, eroded, dunes), Dione (snowfields, cratered, young plains).
1. Does each read as its ground from orbit? Which need refining (too strong, too regular, wrong feel)?
2. The choice rules: any world that clearly got the wrong kind (e.g. dunes on an icy moon)?

## Planet detail per kind of world and biome (sample test)

Survey of all 1,814 planet materials (tools/planetsurvey.py): 1,464 rocky worlds (4LayerStandard,
layers terrain / terrain_secondary / surfaceA / surfaceB or Ocean), ~225 permutated gas giants,
120 stars, named bodies (Luna, Mars, Earth, Jupiter...) on 1LayerStandard. Each layer uses a shared
planet-wide map of one family: rock, ice or cratered (`TerrainMapsShared/<family>_NN_<thermal|mixed>`).
Every land blender adds normals (ParamBool 4); the ocean's doesn't.

tools/planetdetail.py: for layers 2-4 (not the ocean), the layer's normal becomes the tiling relief
of its own family (PlanetDetailRock01 / Ice01 / Cratered01), each layer at its own scale
(40x80, 29x58, 23x46, so overlapping repeats don't line up); the anti-repeat mask on those layers'
blenders, intensities raised by 1/0.82. All 1,464 rocky worlds generate and load offline (matcheck).
Sample in the MO2 test mod (the user's call: a sample per kind first):
- Jemison, Codos: rock (layers 2 and 3)
- Europa: ice on all three
- Callisto: cratered on all three
- Titan: cratered, ice (surface A), cratered
- Ganymede: rock, ice, cratered
1. Each from orbit: does the relief read as the right kind of ground? Too strong, too faint, too big
   or small (scale per layer in SCALES, strength per texture in detailnormal.py)?
2. Ice: the crossing ridges (lineae) might read as scratches; cratered: crater density and size.
3. Bethesda's "ice" maps are used on worlds like Mercury and Titan too (surface A): the ice relief
   follows Bethesda's terrain family, not the planet's temperature. Judge on Titan / Ganymede.
4. FPS with several planets in view.

## Planet detail, option 2: tiling detail normal (Jemison, Codos)

Third round answered: Jemison was red from orbit with Mars only in the near material, so the near
four-layer material is what's on screen. Option 1 (detail mask) only reshuffles two planet-wide
normal maps, too little to see; dropped from the test files.

Option 2: `Textures\PlanetsNotBalls\PlanetDetail01_normal.dds` (2048, BC5 SNORM like the game's
normal maps, 12 mips, made by tools/detailnormal.py from tileable noise) replaces layer 2's
planet-wide normal (rock_10 on Jemison), on a Wrap UV stream at 40 x 80 (the oceans' tiling normal is
10 x 20). Blender 1 adds layer 2's normals everywhere at 0.6, so the relief covers every biome.
1. Jemison and Codos from orbit, lit side, zoomed: fine ridges and hills in the lighting everywhere
   on land; colours unchanged. Oceans unchanged.
2. Against the repeat: Blender 1 also takes `PlanetDetailMask01_mask.dds` (ours, 1024 BC4, mostly
   near 1 with dips to 0.6; the game's grunge mask left too many smooth areas, the user's call) at
   7.31 x 14.62, which doesn't line up with the relief's 40 x 80; Blender 1 intensity 0.6 -> 0.7, so
   the relief's strength is 0.42-0.70, 0.64 on average. Seams or a visible repeat pattern in game:
   say where; the scale is `BSMaterial::Scale` 40/80 in each .mat (bigger = finer).
3. Too strong or too faint: tools/detailnormal.py strength (0.45 now).
4. Planets not in the test: unchanged.

## Planet detail: which version is on screen in space

Third round: Jemison wears Mars's colour map in the near material only; the far LOD (`_VeryLow`)
keeps Jemison's own. The second round (Mars in both) came out very red, so the game reads loose
`.mat` files for planets.
1. Red from orbit: the near (four-layer) material is what you see; the detail mask is just too
   faint or too fine, and can be made stronger.
2. Jemison's own colours from orbit, red only when very close: space shows the far one-layer
   version; the detail has to go into that one.

## Test planet detail, option 1 (second round)

First round (2026-11-30): no visible change on Jemison or Codos. The mod was enabled and loose files
are on (sResourceDataDirsFinal empty, bInvalidateOlderFiles=1), so either the game doesn't read loose
`.mat` files for planets, or what's on screen in space is the far LOD (`_VeryLow`, one layer, no
blenders), which inherits its textures from the database's copy.

Second round: Jemison also wears Mars's colour map, written into both the near and the far LOD.
1. Jemison red like Mars from far away and up close: the game reads loose `.mat` for planets; the
   detail mask then needs the near material on screen (check how close it switches).
2. Red only up close: the far LOD is what you see from space; the detail has to go there.
3. Jemison unchanged: loose `.mat` files don't reach planets; next try is a BA2 with an ESM.
4. Codos: unchanged file (detail only), for comparison.

## Test 0.2.3 sensitivity

The 0.2.2 settings (ship reticle, flight heading) changed but you felt no difference. 0.2.3 slows your
own Settings values instead: fMouseHeadingSensitivity, fGamepadHeadingSensitivity, plus the reticle and
fLookSpeedYaw/Pitch (free look). They're put back while the pause or main menu is open.
1. Steering at x4: mouse and controller should feel close to normal on screen.
   Log: `Sensitivity x0.21 at zoom x4.76: fMouseHeadingSensitivity:Controls 0.0041, ...`
2. Free look: same.
3. Open the pause menu while flying, then Settings > Controls: your usual values (0.0195, 0.7112).
   Log: `Sensitivity back to the game's` when the menu opens.
4. If one of them is too slow now (applied twice), take it out of `[Sensitivity] sSettings`.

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

## Planet look test mods (2026-12-02, tools/planetlook.py)

Five MO2 mods in F:\Ad Astra\mods, all active together, placed below Surface Detail (C and D carry
its relief too). Only near views change: the star map and far views draw the single-layer far LOD.

- A Faster Clouds: cloud flow x4 on Jemison, Volii Alpha, Niira, Hyla II. (Earth and the Sol giants
  have no cloud flow in their atmosphere material.)
- B Atmosphere Rim: Akila, Venus, Titan, Maheo: clouds stay 85% dense to the limb (falloff 60-89
  deg instead of fading out 45-70), backlighting on (scale 0.6).
- C Water: ocean ripple normal 0.02 -> 0.3 on Jemison; Codos the same plus its cloud flow map
  moving the ocean layer (experimental: flow on a planet surface may be ignored).
- D Colour Detail: Callisto, Washakie land layers 2-4 get a tiling colour made from their relief
  (lighter crests, darker hollows), layer tint raised to keep brightness.
- E Gas Giant Flow: Jupiter's layer moved by Akila's dense cloud flow map (experimental).
- Offline check (matcheck): B, C, D changes load as intended; flow (A, C-Codos, E) can't be checked
  offline (the viewer ignores flow), files load without errors.
- Haze test (user INI, [GameIniWhileFlying]): fScatteringScale 0.45 -> 0.9, fFarScatteringScale
  0.3 -> 0.6, fAerosolDensityScale 0.12 -> 0.3 while flying. Log: the settings set when the ship
  view starts. If the haze around atmosphere planets doesn't change, the game reads them only at
  start: try them in StarfieldCustom.ini next.

### Planet look round 2 (2026-12-02 evening)

Round 1: A worked (a bit fast). B rim visible but far too bright and high above the planet. C unclear
(water only seemed visible with clouds, maybe in the wrong places). D not seen yet. E Jupiter
static (seen from far: the game keeps ships away from gas giants). Haze INI x2 while flying: no
change (probably read at start only).
- A: x2.5 instead of x4.
- B: two softer looks. "soft" (Akila, Titan): no backlight, limb opacity 0.35, edge 55-89.
  "glow" (Venus, Maheo): backlight 0.15, limb opacity 0.6, edge 50-89.
- C: Jemison's ocean layer painted red (blend colour on) to see where the game puts it; Codos as before.
- E: Jupiter flow much faster (0.15); Mars layer 1 flow 0.3 as a check that flow works on a planet
  surface at all.
- User INI: fMinimumCelestialOrbitRadiusMultiplier=1.02 while flying (GMST; the log shows the
  game's value) to get close to gas giants. Chosti Tweaks.esm already sets the cruise one to 1.1
  and the cruise stage distances; CruiseTweaks.esm sets it to 1.05 (load order decides).
- Haze, second try: StarfieldCustom.ini (MO2 profile) [SpaceScattering] fFarScatteringScale 0.6
  (game 0.3) and fScatteringScale 0.9 (game 0.45), read at start. fAerosolDensityScale left at the
  user's 0.12 (their note: it affects stars).
- Load order: Chosti Tweaks.esm loads after CruiseTweaks.esm and sets all three of its settings, so
  CruiseTweaks changes nothing; Chosti Tweaks mostly repeats Free Lanes (SFBGS00D.esm) values.
- Test F colour maps (tools/colourmap.py): the planet's own colour map with local contrast at two
  scales and a fine brightness grain, from the High-Resolution Planet Textures mod's maps (4096x8192
  BC1: two square halves, one per hemisphere around its pole). Akila and Callisto (its map is
  "alpha marae i_color.dds"). Mod "PlanetsNotBalls - Test F Colour Maps" below that mod.
  Test D (colour on layers 2-4) did nothing: those layers' blenders don't blend colour (ParamBool 0
  off; the red-ocean test switched it on), and switching it on would replace the colour map there.
