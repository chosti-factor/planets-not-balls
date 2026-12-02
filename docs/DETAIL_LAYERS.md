# Planet surface detail: research and findings

Can planets seen up close at high zoom get fine surface detail through their materials, on top of
a high-resolution texture pack? Yes: option 2 below (a tiling relief normal on one terrain layer)
works in game on Jemison ("looked amazing", 2026-12-01). FPS cost and one crash still to check.

Last updated: 0.2.6 (2026-12-01).

## What we know works (tested in game)

- **The game reads loose `.mat` files for planets.** A loose
  `Materials\Layered\LayeredMaterials\HoudiniPlanets\HoudiniPlanet_<body>.mat` (MO2 mod, loose
  files on) replaces the database's material. Proven with Jemison wearing Mars's colour map.
  libfo76utils documents the same rule: archive `.mat` files are ignored for materials that exist
  in the database; base game materials can only be replaced by loose ones.
- **From orbit, the near four-layer material is what's on screen**, not the far `_VeryLow` LOD:
  Mars's colour map in the near material only turned Jemison red from orbit.
- **The star map draws the far `_VeryLow` LOD** (one layer): Jemison and Codos stayed smooth on the
  map with the relief on. Relief there would need a layer added to the far LOD.
- **Option 2 (tiling relief) shows and looks good on Jemison.** Codos: a renderer crash on the way
  there in the same session (see "Open").
- Option 1 (detail blend mask alone) showed nothing visible (see below why).

## How a planet is drawn from space

- Every planet, moon and star is the same HoudiniPlanet model with a material per body.
- Materials: `Starfield - Materials.ba2` holds `materials/materialsbeta.cdb`, a compiled component
  database. Read with `tools/cdb.py` (Python port of Gibbed.Starfield's reader, MIT);
  `tools/planetmats.py` dumps one material with parents resolved; `tools/matjson.py` writes one
  as a CK-style `.mat` JSON file (below).
- 1,814 planet materials `HoudiniPlanet_<body>` (e.g. `HoudiniPlanet_Cheyenne` is the star; the
  Cheyenne system's bodies are named after themselves: Akila, Codos, Bindi...). Each has a far LOD
  `HoudiniPlanet_<body>_VeryLow` (1LayerStandard, LODMaterialID index 2).
- Rocky bodies: shader model `4LayerStandard`, layers 1 terrain, 2 terrain_secondary, 3 surfaceA,
  4 ocean (Jemison) or surfaceB. Layer texture sets use planet-wide maps:
  `Textures/Planets/HoudiniPlanets/TerrainMapsShared/` (normal, rough, AO, shared by type:
  cratered_01-05, ice_01-05, rock_01-10, `thermal` or `mixed`) and the body's own
  `BiomeMasks/<body>_color.dds` (layer 1's colour) and `<body>_surface_A_mask` / `_ocean_mask`.
- Planet maps are 1:2 (4096 wide x 8192 tall at 4K; Mars from 8k Planets NASA), which is why tiling
  scales go x:y = 1:2 (the oceans' ripple normal: 10 x 20).
- Blenders (PositionContrast), Jemison:
  - Blender 1 (layer 2 over 1): mask `BakedMaps/blank_white.DDS`, intensity 0.6, ParamBool 4 on
    (additive normals), colour/metal/roughness off: layer 2's normal is added everywhere.
  - Blender 2 (surfaceA): the body's surface A mask; normals and roughness.
  - Blender 3 (ocean): the ocean mask, intensity 0.95.
- Every UV stream on a planet is "Clamp" at scale 1 except the ocean's tiling ripple normal
  (`TilingMetalRough/PlanetNoiseRidgeSwirl01_normal.DDS`, Wrap, 10 x 20). So land detail ends at
  the resolution of the planet-wide maps, which a texture pack raises and which still blurs at
  zoom x4-5.
- Gas giants differ: Jupiter is `1LayerStandard` (one layer, no blenders; colour, normal, rough,
  AO, height from `NamedPlanets/Jupiter/`). Neither option applies without adding a layer and a
  blender (2LayerStandard). Many generated gas giants use tiling
  `TilingMetalRough/PlanetFeatureGasGiant01-03` and `Clouds*` textures.

## Shader rules that matter (NifSkope's stf_default.frag, libfo76utils)

- Blender float params: [0] height blend threshold, [1] height blend factor, [2] position,
  [3] contrast, [4] mask intensity. Bool params: [0] blend colour, [1] metalness, [2] roughness,
  [3] normals, [4] normals additively, [5] use vertex colour, [6] AO, [7] use detail blend mask.
- Blend mask: `r = mask.r (* vertex colour) (* detailBlendMask.r if bool 7) * intensity`, then the
  PositionContrast remap. With position 0.5 and contrast 0.999 (planets) the remap is about linear.
- The detail blend mask (`DetailBlenderSettingsComponent`: `DetailBlendMask` texture +
  `DetailBlendMaskUVStream`) only multiplies blend masks: it decides *where* layers mix, it adds no
  texture of its own. Vanilla precedent: `Clipboard_Wood_01.mat` (ParamBool 7 with a detail mask).
- Standard shaders stop at 4 layers; a planet can't get a fifth "detail" layer.

## The .mat JSON format (as the Creation Kit writes it)

- Reference: the game's own `.mat` files in `Tools\ContentResources.zip` (163 MB). They match the
  database except that the database is newer (it adds the `_VeryLow` LOD and some empty texture
  slots), so `tools/matjson.py` writes from the database. Checked: its output equals the vanilla
  file object for object, apart from those additions.
- Top level: `Filename` (`MATERIALS\...\Name.mat`, no `Data\`), `Import` (the shader model files),
  `Objects`, `Version: 1` (required: libfo76utils refuses anything else).
- The first object is the file's own (no `ID`, `Parent` = the shader model path, e.g.
  `Data\MATERIALS\Layered\ShaderModels\4LayerStandard.mat`). Others: `ID` `res:<A>:<B>:<C>`,
  `Parent` (a res ID or a file path such as `Data\Materials\Layered\Root\UVStreams.mat`),
  `Edges` (`BSComponentDB2::OuterEdge`, `To` the owning object or `<this>`), `Components`.
- In cdb.py's labels a res ID is `res:%08X:%08X:%08X % (Ext, Dir, File)`. A file's own ID is
  (Dir = CRC32 of the file name, File = 'mat', Ext = CRC32 of the folder), Bethesda CRC: lower case,
  backslashes, CRC32 table, init 0, no final xor (`tools/crc.py`).
- Components: `{"Data": {...}, "Index": n, "Type": "BSMaterial::...", "Version": n}` (Version when
  the type has one: TextureSetID 3, MRTextureFile 2, Color 1). Values are strings ("0.6", "true").
  Nested structs: `{"Data": {...}, "Type": "XMFLOAT2"}`; IDs: `"res:..."` or `""`; lists:
  `{"Data": [...], "ElementType": ..., "Type": "<collection>"}`. Blender bools are
  `BSMaterial::ParamBool`, floats `BSMaterial::MaterialParamFloat`.
- Objects inherit from their `Parent`. The far LOD's texture set inherits from the near one's
  object; libfo76utils resolved that from the database copy, not the loose file, so a change meant
  for both must be written into the far LOD's own object too (`detailmask.py --color` does).
- Our own new objects get IDs in their own family (`res:<crc(name)>:00070001:<crc('planetsnotballs')>`),
  checked against every database ID.

## Checking a .mat offline

`/home/claude/re/matcheck` (rebuild from libfo76utils: `main.cpp` + ba2file, common, filebuf, zlib,
jsonread, bsrefl, bsmatcdb, material, matcomps, mat_json, mat_dump; `g++ -std=c++20 -mavx2 -mfma
-mf16c -mbmi -mbmi2`): `matcheck "Starfield - Materials.ba2" <loose dir> <material path>` prints the
material as NifSkope's renderer sees it. A loose folder wins over the database. Diff against an
empty loose folder to see exactly what a file changes.

## Options tried

1. **Detail blend mask** (`tools/detailmask.py`): `MaskGrungeBlotch03_mask.DDS` on a Wrap UV stream
   (40 x 80), ParamBool 7 on the land blenders (not the ocean's, so coastlines stay). Nothing
   visible: the blenders only mix normals and roughness between planet-wide maps, so a finer mask
   adds no finer detail.
2. **Tiling relief on layer 2** (`detailmask.py --layer2`): layer 2's normal map (rock_10 on
   Jemison) becomes `Textures\PlanetsNotBalls\PlanetDetail01_normal.dds` on a Wrap UV stream at
   40 x 80, texture resolution hint "Tiling". Blender 1 adds it everywhere. Costs layer 2's own
   planet-wide normal. Against the repeat (the user saw it in the preview): Blender 1 also takes our
   mask `PlanetDetailMask01_mask.dds` at 7.31 x 14.62 (doesn't line up with 40 x 80); the game's
   grunge mask left too many smooth areas (the user's call). Blender 1 intensity 0.6 -> 0.7, so the
   relief's strength is 0.42-0.70, 0.64 on average.
3. **Sharper shared maps** (textures only, not tried): upscale `TerrainMapsShared` with fractal
   detail baked in. Whether the user's high-resolution pack covers them is unknown.

## Making the textures (`tools/detailnormal.py`)

- Relief: spectral synthesis (random phases, 1/f amplitudes) tiles seamlessly by construction.
  Spectra must be steep (beta ~4 for the height): a normal map is the height's slope, which lifts
  high frequencies by f, and a flatter spectrum reads as uniform grit instead of landforms. Nothing
  bigger than a sixth of the tile, or single features repeat visibly. Base + ridged
  (1 - |noise|) + hills + a little grit. 2048, strength 0.45.
- Mask: blotchy tileable noise through a smoothstep: mostly near 1, dips to 0.6 (12% below 0.7).
- Formats written in Python (numpy BC4 encoder: min/max endpoints, 8-value mode): normal BC5 SNORM
  with the legacy "BC5S" FourCC (as Praedy's Lava 4K's normal; vanilla's own not checked), mask
  BC4 UNORM "BC4U". Full mip chains (levels under 4x4 padded to one block).
- Previews: shade the normal with a light from the top left; tile 6 x 6 to judge the repeat.

## Building the packs

`tools/build_planet_detail.py <Data folder> [--zip]` does it all from the game's archive: extracts
materialsbeta.cdb (tools/ba2.py), surveys every planet material and each layer's clues
(`planetsurvey.survey()` / `clues()`), writes the materials (`planetdetail.generate()`), then the
reliefs (`detailnormal.write_packs()`: one 4096 master per kind, the 2048 pack from its mips; pixel
sizes in the generators scale with the size through `px()`, slope strength is measured on the 2048
version) and the mask. Instructions: docs/BUILD_SURFACE_DETAIL.md.

## Open

- **FPS**: Jemison may have cost FPS with the relief; compare on and off at the same spot.
- **Crash on the way to Codos** (0.2.5 session): in the game's renderer, no plugin in the backtrace.
  Suspects: 0.2.5's messages touching the UI from job threads (fixed in 0.2.6), or these materials.
  Retest Codos with 0.2.6.
- Scale and strength in game: 40 x 80 and 0.64 were picked offline.
- Shipping for every planet: generate all 1,814 `.mat` files from the database (same tools), with
  per-planet checks (layer 2 must exist and be a terrain layer; ocean planets keep their ocean).
  Gas giants need their own approach.
- Whether the "High-Resolution Planet Textures" pack replaces `TerrainMapsShared` or only the
  per-planet colour and biome maps (its BA2s are 1.6-1.9 GB each).
