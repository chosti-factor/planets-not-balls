# Planetary rendering in Starfield (1.16.244)

How the game draws a planet seen from space, what each piece is for, and what Planets, not Balls
does with it. Written from the game's own files (`Starfield - Materials.ba2`, the texture archives,
`Starfield.exe`) and the Creation Kit wiki; tested in game where marked. Add to it as we learn more.

Related: [DETAIL_LAYERS.md](DETAIL_LAYERS.md) (the surface detail mod), [TODO.md](TODO.md) (tests
and results), `tools/` (the scripts named below).

## What Planets, not Balls does with planets

The mod has two parts: the SFSE plugin (cameras, and settings the game reads at load) and optional
asset add-ons (materials and textures, as separate downloads so players pick what they want).
Everything published is made from the game's own files; nothing from other mods.

| Part | What it does | Status |
|---|---|---|
| **Plugin: camera** | Planets look bigger next to your ship (zoom and "planets vs your ship"), per situation (flight, cruise, combat, hails, cinematics, grav jumps), with the close-up camera on approach to ships, stations and planets | In 0.3.0 |
| **Plugin: atmosphere glow** (experimental) | Multiplies the ATMO forms' edge glow, softness and scattering at game load | In 0.2.17+, not yet seen in game |
| **Plugin: game settings while flying** | `[GameIniWhileFlying]` changes any game setting only while you fly (e.g. the minimum distance to planets) | In 0.2.x |
| **Add-on: Surface Detail** | Tiling relief on layers 2-4 of every rocky planet, chosen by planet type and biome | Tested; the most noticeable improvement |
| **Add-on: colour maps** | Each planet's own colour map, 2x, with its relief and tone baked in and oceans with depth and shallow shelves (`tools/colourmap3.py`, "strong") | Jemison, Akila, Washakie, Callisto built; then every planet with a colour map (about 490) |
| **Add-on: clouds** | Cloud shells' flow x3 (per pattern possible), patterns of each planet's own, fluffier tiling | Testing |
| **Add-on: ocean glint** | The ocean layer's roughness | Roughness alone shows no glint (0.15 and 0.45 looked the same); finding out why |
| **Add-on: cloud rim** | Clouds visible to the planet's edge | Needs more tuning (soft look on Akila closest) |
| **Idea: gas giant bands** | A slowly flowing copy of the bands in the gas giants' cloud-shell stub | Not started |
| **Idea: haze** | Scattering through the ATMO record or the `[SpaceScattering]` INI values | Testing |
| Dropped | Colour on layers 2-4 (Test D), flow on planet surfaces (Test E, Codos's ocean) | The game ignores them (see below) |

Open questions for the add-ons: one download or several; which planets (all rocky planets, or
only the ones with their own colour maps); one strength or a choice of strengths; compatibility
with other planet texture mods (load order: ours below theirs only if players want ours).

## The pieces at a glance

A planet in space is three things drawn together, plus settings:

1. **The surface material**: `Materials\Layered\LayeredMaterials\HoudiniPlanets\HoudiniPlanet_<Planet>.mat`,
   a layered material (`4LayerStandard` on rocky planets, `1LayerStandard` on Mars and Jupiter).
2. **The cloud shell**: `HoudiniPlanet_<Planet>_atmosphere.mat` (same folder), a slightly larger
   sphere with an effect material (`3LayerEffectEmissive`).
3. **The far version**: a one-layer copy inside the surface material ("VeryLow" objects), used far
   away and on the star map.
4. **The atmosphere record** (ATMO form, in the plugins, not a file): scattering, haze and the glow
   around the planet's edge. The `[SpaceScattering]` INI settings sit on top of it.

## A rocky planet (example: Jemison, 4 layers)

| Part | What it is | Its files | What it's for | What we do with it |
|---|---|---|---|---|
| **Layer 1: base terrain** | The whole planet's surface | `textures\planets\houdiniplanets\biomemasks\jemison_color.dds` (its own colour map, 2048x4096 BC1 sRGB), normal / roughness / AO from a shared relief set (`terrainmapsshared\rock_04_thermal_*`) | All the colour you see; large-scale relief and shading | **Test F2/F3:** colour map upscaled 2x, its relief and tone baked in, oceans reworked (`tools/colourmap3.py`) |
| **Blender 1** | Where layer 2 shows | `bakedmaps\blank_white.dds` (everywhere) | Mixes layer 2's relief over the whole planet | Surface Detail: turns on the detail-blend-mask switch (ParamBool 7) |
| **Layer 2: secondary terrain** | Extra relief, no colour | A shared normal map (`rock_10_mixed_normal`) | Finer bumps over the base | **Surface Detail:** our tiling relief (lava rock on Jemison) on a tiling UV stream |
| **Blender 2** | Where layer 3 shows | `jemison_surface_a_mask.dds` | Places surface type A | — |
| **Layer 3: surface A** | Relief for one surface type, no colour | A shared set (`rock_03_mixed_*`) | Mesas, dunes, ... | **Surface Detail:** our relief (mesa) |
| **Blender 3** | Where layer 4 shows | `jemison_ocean_mask.dds` (512x1024 BC4: white water, black land, soft near coasts) | Places the oceans | Test F3 reads it for water depth and the shallow band |
| **Layer 4: ocean** (surface B on dry planets, with `<planet>_surface_b_mask.dds`) | Water: flat colour, roughness 0.3, metalness 0.01, AO 0.8, a faint ripple normal (`PlanetNoiseRidgeSwirl01_normal`, intensity 0.02, UV 10x20) | — | Water that catches the sun | Test C: ripples x15, flow, red check; ocean roughness test (Jemison 0.15, Akila 0.45) |
| **Far version** (VeryLow) | One layer: the colour map only | — | Cheap stand-in far away and on the star map | Inherits colour map changes automatically |

### Layers, textures and switches in detail

- **Texture slots** in a texture set: 0 colour, 1 normal, 3 roughness, 4 metalness, 5 AO (2 opacity,
  others unused here). A slot can hold a flat value instead of a file (TextureReplacement).
- **Only layer 1 carries colour.** Layers 2-4 have no colour map, and their blenders don't blend
  colour (ParamBool 0 off). Switching it on makes that layer's colour *replace* the colour map
  where its mask shows (the red-ocean test did exactly that), so colour work has to happen in the
  colour map itself. Test D (colour on layers 2-4) did nothing for this reason.
- **The relief sets are shared.** `terrainmapsshared` holds a few dozen sets (`rock_01..10`,
  `cratered_01..05`, `ice_01..05`, each `_mixed` and `_thermal`, each with `_normal` (BC5),
  `_rough`, `_ao` (BC4), and some `_single_biome_lower/upper_mask`). They're laid out like the
  colour maps (2048x4096) but don't follow any one planet's continents. Which set a planet uses is
  in its material (layer 1's texture set; e.g. Akila `rock_03_thermal`, Washakie `rock_07_thermal`,
  Callisto `cratered_01_thermal`).
- **Map layout:** colour maps, relief sets and masks are two squares stacked (4096 tall x 2048
  wide for the game's own maps): one per hemisphere, each centred on its pole. They don't wrap
  left-right like a world map.
- **Callisto's colour map is `alpha marae i_color.dds`** (its material points there).
- **Flow doesn't work on planet surfaces.** Planet materials use the deferred route
  (`4LayerStandard` / `1LayerStandard`); flow maps only work in effect materials. Tested: flow on
  Codos's ocean, Jupiter and Mars didn't move.

## The cloud shell (`<planet>_atmosphere.mat`)

| Setting | Game's value (Jemison) | What it does | What we do |
|---|---|---|---|
| Shader | `3LayerEffectEmissive` (effect route) | Clouds; layers 2-3 are opacity layers | — |
| FlowSettings: FlowSpeed / FlowExtent | 0.02 / 0.08, map `<...>_global_flow_normal.dds` | Moves the clouds | **Test A:** speed x3.5 (x4 too fast, x2.5 too slow) |
| LayeredEdgeFalloff | start 45 deg, stop 70 deg, opacity 1 -> 0 | Fades the clouds toward the planet's edge | **Test B:** kept visible to the edge (soft: 55-89 deg, 35%; glow: 50-89 deg, 60%) |
| EffectSettings: backlighting | scale 0.01, off | Light through the clouds when the sun is behind | Test B: 0.6 too bright; 0.15 on the glow look |
| LOD (far) material (LOD 2) | its own flow (same speed) and its own edge falloff | The version drawn from far away | Rounds 1-4 missed it, so from far the clouds kept the game's speed and edge. Since Test G, the speed and rim change in both |

- The shell sits at a fixed height; the material can't lower it.
- Every planet surface material also has a far version (LOD 2) with only one layer: from far away only the colour map shows, no relief or ocean settings.
- Earth, and the Sol gas giants, have only an empty stub here (no clouds, no flow).

## A gas giant

| | Rocky planet | Gas giant (Jupiter) |
|---|---|---|
| Layers | 4 (base + 3 masked) | 1, with its own colour, normal, roughness, AO and height maps (some, like Neptune, use 4 layers of bands) |
| Colour | One colour map; other layers relief only | The bands are the colour map |
| Cloud shell | A full cloud material with flow | An empty stub: no clouds, no flow |
| Tried | Relief, colour maps, water | Test E: flow on the surface, ignored |
| Next idea | — | A slowly flowing copy of the bands in the cloud-shell stub (effect materials can flow) |

## The atmosphere record (ATMO) and haze

From the Creation Kit wiki's "Atmosphere" page, and the game's own field list (Starfield.exe):

- Each planet has an Atmosphere form, usually inheriting from a preset (`AtmoDefaultDense`,
  `AtmoDefaultMedium`; 36 colour/density presets). Planets without one use `AtmoNone` /
  `AtmoNoneFrozen`.
- **Scattering settings** (BGSAtmosphere::ScatteringSettings, at form +0x38): Height (dense vs pale
  colour), Rayleigh and Mie scattering (molecules, aerosols), Aerosol Phase Function,
  **ScatteringScale** (+0x54), **EdgeEffectExponent** (+0x58, how softly the glow around the planet's
  edge fades, default 2) and **EdgeEffectCoefficient** (+0x5C, how strong it is). The wiki says the
  edge effect shows "on the planet or galaxy map".
- Plugin 0.2.17+: `[Experimental] fAtmosphereEdgeGlow / fAtmosphereEdgeSoftness /
  fAtmosphereScattering` multiply these at game load (not yet checked in game).
- **INI:** `[SpaceScattering]` (fScatteringScale 0.45, fFarScatteringScale 0.3, fAerosolDensityScale,
  ...). Changing them while flying did nothing (read at start); doubled in StarfieldCustom.ini for a
  test (not yet seen). fAerosolDensityScale changes the stars, not the planets (user's own test).

## Cloud patterns and tiling clouds

A cloud shell is a planet-wide pattern (layer 1: `<pattern>_global_normal` and
`_depth_layer_full_mask`, with `_global_shadow_mask` and the depth mask on blenders 1-2, and
`_global_flow_normal` for the flow), all 2048x4096 like the colour maps, plus two tiling cloud
layers (layer 2 large, about 12x6 repeats; layer 3 small, about 30x15). The far version (LOD 2)
reads layer 1's texture set.

The game has only **9 patterns** for about 400 planets: Oceanic_02 sparse (cover 5-6%), Oceanic_02
dense (3-9%) and Super Rotation_01 dense (32-38%), frames A-C each. Jemison and Washakie have the
very same clouds. Tiling cloud textures (2048x2048): CloudsLargeWispySwirls01 (most planets),
CloudsSmallFluffyDense01 (most), CloudsLargeFluffyDense01 (~150), CloudsLargeWispyDense01 (~40),
CloudsSmallDirectionalDense01 (~55, colour only).

Ways to more variety: a planet's own pattern blended from two of the game's
(`tools/cloudpattern.py`: coverage and shadow the brighter of the two, relief weighted by
coverage; no seams since both are whole-planet maps); other tiling layers or finer repeats
(`cloudpattern.fluffy`); new patterns of our own (not started).

### Haze shell (test)

The cloud shell's own edge falloff works per layer (`ActiveLayersMask`, bit per layer, and one
entry per layer in each falloff list). `cloudpattern.haze` turns layer 3 into a flat tint
(`blank_white` colour and opacity, the material's colour as tint and strength), its blender mask
white so it covers the whole shell, and its falloff clear at 0 degrees to opaque at 88: the
gradient of an atmosphere seen from space, with no new mesh. Costs layer 3's small tiling clouds.
The look wanted (2026-12-04, a reference photo of Earth's limb): smooth, not patchy; a thin blue
band right at the horizon, clear over most of the disc, brightest where the sun is near.

## Named planets with one layer (Mars, Luna)

Mars, Luna and Jupiter use 1LayerStandard with their own unique maps
(`Data/Textures/Planets/NamedPlanets/<Name>/`), so Surface Detail has no layers 2-4 to use.
`tools/namedplanets.py` gives them four: a Surface Detail material built for a similar airless
planet (Mars from Triton, Luna from Fermi V-a) is copied, its layer 1 takes the named planet's
own textures, its far version stays the named planet's, and every object the source file
defines gets a new resource ID in the named planet's namespace (checked: no ID left from the
source, no reference to an object that neither file nor the game defines).

## Gas giants

All 226 gas giants have an `_atmosphere` material on one layered template (not the cloud shells'
3LayerEffectEmissive), with the band masks from `NoiseMaps/gas_giant_bands_0N_*` on its blenders.
Their maps use the same two-hemisphere layout: lines of latitude are rounded squares around each
pole. `tools/gasbands.py` makes a jets flow map along those rings (7 bands, alternating east and
west, stronger toward the equator) and adds a FlowSettingsComponent to the `_atmosphere`
material (test on Jupiter, Saturn, Agamon). Whether that template flows is what Test H finds out.

## Relief looks per planet

All three relief looks tested in Test G are kept: **full** (the game's own normal strengths),
**light** (60%) and **valleys** (full, with the `PlanetDetailMask02` mask: about a quarter of the
ground fades to 20%). `planetdetail.relief_style` picks one per planet from its nature, with a
fixed roll from the planet's name so neighbours differ:

| Planet | Odds | Rocky planets (count) |
|---|---|---|
| Airless (no cloud shell, no ocean) | full 70, valleys 30 | 723 full, 316 valleys |
| Atmosphere, no ocean | full 34, valleys 33, light 33 | 63 / 51 / 71 |
| Ocean | valleys 50, light 50 | 123 / 117 |

The idea: nothing wears down relief on an airless world; wind and water smooth the others.
Examples: Jemison and Akila light, Washakie and Callisto valleys, Mars and Luna full.

## Polar caps

On many planets (Jemison, Akila) the white caps exist only in the colour map: all four layers cover
the whole planet, so the caps have rock relief and rock roughness. `tools/icecaps.py` finds the caps
in the colour map (bright, nearly grey, at the hemispheres' centres) and, from the game's own files:
- gives layer 1 the planet's own copy of its relief, roughness and AO: the rock set outside the caps,
  the game's `ice_02_thermal` set inside, its roughness x0.75 (about 0.38; the game's ice sets are
  only a little smoother than its rock, 0.52-0.58 against 0.62-0.70). The far version (LOD 2) reads
  layer 1's texture set, so the caps look the same from far away;
- cuts the caps out of layers 2 and 3's blend masks (layer 2's was the game's `blank_white`), so the
  tiling rock relief stops at the ice.
Files: `Data/Textures/PlanetsNotBalls/Planets/<Planet>_l1_{normal,rough,ao}.dds`, `_l2_mask.dds`,
`_l3_mask.dds`. Formats as the game's: BC5 SNORM normals (DXGI 84), BC4 UNORM roughness, AO and
masks (DXGI 80).

## Colour maps shared by several planets

A few colour maps are used by more than one planet, and the planets have different relief:
`alpha marae i_color.dds` (Alpha Marae I, Callisto, Pluto), `bannoc i_color.dds` (Bannoc I,
Ganymede, Triton) and `enlil i_color.dds` (Enlil I, Io). A map with one planet's relief baked in
looks wrong on the others. The F2 test's `alpha marae i` map has Callisto's relief, so judge it on
Callisto. For the add-on: either give each planet its own copy (its material points to a new file)
or bake no relief into the shared maps.

### The game's real atmosphere (found 2026-12-03)

Planets' atmospheres seen from space are raymarched by the renderer from their ATMO record
(`[Display] bRenderDistantAtmospheres`, `uDistantAtmosphereRaymarchSteps`,
`uDistantAtmosphereDensitySize`...), so they hug the planet at the atmosphere's own height, unlike
the cloud shell, which sits at a fixed height (a haze on the shell risks reading as a halo).
ScatteringSettings (ATMO +0x38), from the game's field list: Height +0x00, UseCustomCoefficients
+0x04, Rayleigh +0x08 (RefractiveIndexOfAir, DepolarizationFactor, UseOzoneAbsorptionApproximation,
OzoneAbsorptionCoef +0x10, RayleighCoef +0x20), Mie +0x38 (AerosolAbsorbtion, MieCoef +0x08),
AerosolPhaseFunction +0x50, ScatteringScale +0x54, EdgeEffectExponent +0x58, EdgeEffectCoefficient
+0x5C. 0.3.2 logs Height and MieCoef and can multiply them ([Experimental] fAtmosphereHeight,
fAtmosphereHaze): the native way to a hazier atmosphere at the right height.

## Tools

| Script | What it does |
|---|---|
| `tools/Extract-GameFiles.ps1` (+ `.bat`, readme) | Copies only the files matching a filter out of the game's archives |
| `tools/colourmap3.py` | Colour map with the planet's relief and ocean mask baked in (Test F3) |
| `tools/colourmap2.py` | The same without relief (Test F2), and the BC1 encoder |
| `tools/planetlook.py` | The material tests (clouds, rim, water, flow, ocean roughness) |
| `tools/planetdetail.py`, `build_planet_detail.py` | The surface detail relief (Surface Detail mod) |
| `tools/matjson.py`, `cdb.py` | Reading the material database and writing .mat files |

## Status of the tests (2026-12-03)

| Test | What | Result |
|---|---|---|
| Surface Detail | Tiling relief on layers 2-4 | Most noticeable improvement |
| A | Clouds faster | x3.5 looks good |
| B | Cloud rim | Akila (soft) looks nice, needs tweaking; Titan different; too high to read as haze |
| C | Ocean ripples, flow, red check | No visible effect; the red check showed the ocean layer sits on the oceans |
| C (round 4) | Ocean roughness 0.15 / 0.45 | To test |
| D | Colour on layers 2-4 | No effect (layers don't blend colour) |
| E | Flow on gas giant / Mars surfaces | No effect |
| F | Colour maps from the High-Resolution Planet Textures mod | Looked good; can't be published (closed permissions) |
| F2/F3 | Colour maps from the game's own: 2x, relief, ocean depth | Strong chosen; Jemison, Akila, Washakie, Callisto to see in game |
| G | Jemison, Akila, Washakie, Callisto with everything chosen so far in one mod (relief, clouds x3.5 near and far, soft rim near and far, ocean roughness 0.15 / 0.45) | Round 1: nicer and more realistic; relief a bit strong, most on Akila; oceans better than the game's (glint not compared yet) |
| G (round 2) | Two ways to calm the relief: Akila at 60% strength everywhere; Jemison at full strength with smooth "valleys" (a new mask, `PlanetDetailMask02`: about a quarter of the ground fades to 20%). Ice caps on both | Both reliefs looked good: adopt both, spread across planets for variety. Oceans: no glint on either (roughness 0.15 and 0.45 look the same, matte); Jemison's look rough at some light angles (likely our ripple normal 0.3, up from the game's 0.02) |
| G (round 3) | Clouds x3 (x3.5 a bit fast). Jemison fluffier tiling (large fluffy dense, small x1.5); Washakie its own pattern (Oceanic sparse B + dense A, cover 6% + 9% -> 14%); Akila as before. Oceans: ripples back to 0.02; Jemison layer 1 roughness 0.1 under the oceans; Akila ocean blender flags 1-3 on, ocean 0.15 | To test |
| Haze / edge glow | INI and ATMO multipliers | To test |
