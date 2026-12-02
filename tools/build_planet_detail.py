# Build the Planets, not Balls surface-detail packs from your own copy of Starfield.
#
# Reads the game's material database out of "Starfield - Materials.ba2", picks a relief for every land
# layer of every rocky world, and writes two mod folders ready for MO2 (or a zip of each):
#   PlanetsNotBalls - Surface Detail 4K   (reliefs at 4096)
#   PlanetsNotBalls - Surface Detail 2K   (the same reliefs at 2048)
# Both packs carry the same materials; only the textures' size differs. The 2048 reliefs are made
# from the 4096 ones, so the two packs show the same ground.
#
# Needs Python 3.9+ and numpy (pip install numpy). Takes about 10 minutes and up to ~3 GB of memory.
#
# Usage:
#   python build_planet_detail.py "F:\SteamLibrary\steamapps\common\Starfield\Data"
#   python build_planet_detail.py <Data folder> --out <folder> --packs 4k,2k --zip
#   python build_planet_detail.py <Data folder> --planets "Jemison,Codos"     (just these worlds)
#   python build_planet_detail.py <Data folder> --materials-only              (skip the textures)
import argparse, gc, json, os, shutil, sys, time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ba2, matjson, planetsurvey, planetdetail, detailnormal  # noqa: E402

PACKS = {'4k': 4096, '2k': 2048}
NAME = 'PlanetsNotBalls - Surface Detail %s'
MASK_SIZE, MASK_SEED, MASK_FLOOR = 1024, 11, 0.6
SEED = 7


def say(*a):
    print(time.strftime('%H:%M:%S'), *a, flush=True)


def extract_cdb(data, work):
    archive = os.path.join(data, 'Starfield - Materials.ba2')
    if not os.path.isfile(archive):
        sys.exit("Couldn't find %s. Pass the game's Data folder (the one holding the .ba2 archives)." % archive)
    magic, ver, typ, recs, f = ba2.read_ba2(archive)
    rec = next((r for r in recs if r[0].lower().replace('\\', '/').endswith('materials/materialsbeta.cdb')), None)
    if not rec:
        sys.exit('materialsbeta.cdb is not in %s.' % archive)
    out = os.path.join(work, 'materialsbeta.cdb')
    with open(out, 'wb') as o:
        o.write(ba2.extract(f, *rec[1:4]))
    f.close()
    return out


def texture_path(pack_dir, variant_or_mask):
    rel = planetdetail.MASK if variant_or_mask is None else planetdetail.texture(variant_or_mask)
    return os.path.join(pack_dir, *rel.split('/')[1:])   # drop the leading "Data/" (MO2 wants the mod's contents)


def main():
    ap = argparse.ArgumentParser(description=__doc__ if __doc__ else None)
    ap.add_argument('data', help="Starfield's Data folder")
    ap.add_argument('--out', default=os.path.join(os.getcwd(), 'PlanetDetailBuild'), help='where the packs go')
    ap.add_argument('--packs', default='4k,2k', help='4k, 2k or 4k,2k (default both)')
    ap.add_argument('--planets', help='comma-separated worlds to build (default all)')
    ap.add_argument('--materials-only', action='store_true', help="don't make the textures")
    ap.add_argument('--zip', action='store_true', help='also zip each pack')
    args = ap.parse_args()

    packs = [p.strip().lower() for p in args.packs.split(',') if p.strip()]
    bad = [p for p in packs if p not in PACKS]
    if bad:
        sys.exit('Unknown pack %s (use 4k and/or 2k).' % ', '.join(bad))
    work = os.path.join(args.out, '_work')
    os.makedirs(work, exist_ok=True)
    dirs = {p: os.path.join(args.out, NAME % p.upper()) for p in packs}
    start = time.time()

    say('Reading the material database from Starfield - Materials.ba2 ...')
    db = matjson.Db(extract_cdb(args.data, work))
    say('Surveying the planets ...')
    survey = planetsurvey.survey(db)
    rows = planetsurvey.clues(db, survey)
    survey = json.loads(json.dumps(survey, default=str))   # the same form the tested JSON files had
    with open(os.path.join(work, 'survey.json'), 'w') as f:
        json.dump(survey, f, indent=1)
    with open(os.path.join(work, 'layerclues.json'), 'w') as f:
        json.dump(rows, f)

    only = set(p.strip() for p in args.planets.split(',')) if args.planets else None
    if only:
        missing = sorted(only - set(survey))
        if missing:
            say('Not found (check spelling, it is the planet name): ' + ', '.join(missing))
    say('Writing planet materials ...')
    first = dirs[packs[0]]
    for d in dirs.values():
        shutil.rmtree(os.path.join(d, 'Materials'), ignore_errors=True)
    report = planetdetail.generate(db, survey, rows, first, only)
    for p, d in dirs.items():
        if d != first:
            shutil.copytree(os.path.join(first, 'Materials'), os.path.join(d, 'Materials'))
    with open(os.path.join(work, 'planetdetail_report.json'), 'w') as f:
        json.dump(report, f, indent=1, sort_keys=True)
    written = [b for b, v in report.items() if v and v[0] == 'L']
    say('%d planets written (%d skipped: gas giants, stars, oceans-only and the like)' % (len(written), len(report) - len(written)))
    del db                    # the database takes a few GB: let it go before the reliefs
    planetsurvey.db = None
    gc.collect()

    if not args.materials_only:
        sizes = {p: PACKS[p] for p in packs}
        master = max(sizes.values())
        for i, kind in enumerate(planetdetail.VARIANTS):
            t = time.time()
            paths = {}
            for p, size in sizes.items():
                path = texture_path(dirs[p], kind)
                os.makedirs(os.path.dirname(path), exist_ok=True)
                paths[size] = path
            detailnormal.write_packs(kind, paths, seed=SEED, master=master)
            say('Relief %d/%d %s (%.0f s)' % (i + 1, len(planetdetail.VARIANTS), kind, time.time() - t))
        m = detailnormal.mask(MASK_SIZE, MASK_SEED, MASK_FLOOR)
        for p in packs:
            detailnormal.write_mask_dds(texture_path(dirs[p], None), m)
        say('Anti-repeat mask written')

    for p, d in dirs.items():
        size = sum(os.path.getsize(os.path.join(r, n)) for r, _, ns in os.walk(d) for n in ns)
        say('%s: %.0f MB' % (d, size / 2 ** 20))
        if args.zip:
            z = shutil.make_archive(d, 'zip', d)
            say('  zipped: %s (%.0f MB)' % (z, os.path.getsize(z) / 2 ** 20))
    say('Done in %.1f min. Install a pack in MO2 (or copy its Materials and Textures folders into Data).'
        % ((time.time() - start) / 60))


if __name__ == '__main__':
    main()
