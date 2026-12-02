# Building the surface-detail packs on your own PC

`tools/build_planet_detail.py` makes the whole surface-detail add-on from your copy of Starfield:
a material for each of the 1,464 rocky worlds, the 13 reliefs and the anti-repeat mask. It writes
two mod folders, ready to install in MO2:

| Pack | Reliefs | Installed | Zipped |
|---|---|---|---|
| PlanetsNotBalls - Surface Detail 4K | 4096 x 4096 | ~325 MB | ~275 MB |
| PlanetsNotBalls - Surface Detail 2K | 2048 x 2048 | ~117 MB | ~72 MB |

Both packs carry the same 1,464 materials (~49 MB); only the size of the reliefs differs. The 2K
reliefs are made from the 4K ones, so both packs show the same ground. Install one, not both.

## What you need

- Python 3.9 or newer (python.org; tick "Add python.exe to PATH" in the installer).
- numpy: in a terminal, `python -m pip install numpy`
- Starfield's `Data` folder (the script only reads `Starfield - Materials.ba2`; nothing in the game
  folder is changed).
- About 6 GB of free memory while it runs and ~1 GB of disk (both packs plus zips).

## Running it

From the repo's `tools` folder (or give the script's full path):

```
python build_planet_detail.py "F:\SteamLibrary\steamapps\common\Starfield\Data" --out "F:\PNB build" --zip
```

It takes about 6 minutes. Options:

- `--out <folder>`: where the packs go (default: a `PlanetDetailBuild` folder where you run it).
- `--packs 4k`, `--packs 2k` or `--packs 4k,2k` (default both).
- `--zip`: also zip each pack (the zip has `Materials` and `Textures` at the top, as MO2 wants).
- `--planets "Jemison,Codos"`: only these worlds (names as the game's material uses them).
- `--materials-only`: skip the reliefs (seconds instead of minutes, e.g. after a rule change).

It prints each step with the time, e.g.

```
20:12:35 1464 planets written (350 skipped: gas giants, stars, oceans-only and the like)
20:12:51 Relief 1/13 rock (15 s)
...
20:18:11 Done in 6.0 min.
```

The `_work` folder inside `--out` keeps the extracted material database, the survey
(`survey.json`, `layerclues.json`) and `planetdetail_report.json` (which relief each world's layers
got). It isn't part of the packs; delete it when you like.

## Installing

MO2: Install a mod from archive and pick the zip, or drag the pack folder into MO2's `mods` folder
and refresh. Without MO2: copy the pack's `Materials` and `Textures` folders into `Data`.
Loose `.mat` files override the game's material database (tested in MO2).

## After a game update

Run it again: the materials are built from the game's own, so a patch that changes a planet's
material is picked up. The reliefs come out the same every time (fixed seeds).

## Checked

On 2026-12-01 a full run here from the game's archive gave byte-identical files to the tested
1,464-planet set (all load in the offline material checker) and to the 4K-master reliefs; the 4K
and 2K packs' materials are identical. Peak memory 5.6 GB (most of it the material database,
freed before the reliefs are made).
