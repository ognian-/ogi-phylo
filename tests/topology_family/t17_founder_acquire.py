"""Reproduce the two disjoint T17 panels, writing atomic cohort histories."""

from argparse import ArgumentParser
from concurrent.futures import ProcessPoolExecutor
from itertools import islice
from pathlib import Path

from a15_founder import Experiment, check, measurements, proper, table, tags
from a15_founder_native import digest, inspect, optimize, tbr
from t16_founder_starts import SINGLE, DONOR, average_linkage, symbolic

PIN = "27f72fce52d0d64173bf03bcaa73956af3ecaddd139ce3d605e15a88af9e4234"


def acquire(args):
    root, out, seed, *extra = args
    e = Experiment(root)
    e.memo = {}
    tool = root / "larch3-A15-B15.PsYgo0iE/replay/larch3"
    donor = root / "atg-reversals.kWiz1OWq/release/final/bin/larch3"
    check((digest(tool), digest(donor)) == (SINGLE, DONOR), "unfrozen acquisition binary")
    panel = root / "larch3-r21.e5SIe8JE/candidate/panels/public/cold/d10/solution"
    kind = "de-novo" if seed <= 33118 or extra == ["de-novo"] else "natural"
    name = f"{seed}-{kind}"
    folder = out / "parents" / name
    folder.mkdir(exist_ok=True, parents=True)
    if kind == "de-novo":
        first = folder / "initial.pb"
        e.export(average_linkage(e, seed), first)
    else:
        source = panel / ("source.pb" if kind == "cold" else "witness.pb")
        first = symbolic(tool, source, folder / "draw", seed, kind != "natural")
    direct = folder / "direct"
    native = optimize(e, tool, first, direct)
    stats, _ = inspect(e, native, name, direct)
    # The A15 reader bounds one batch at 24 steps. A de novo tree can
    # require several batches of strictly decreasing scores.
    scans = []
    paid = direct / "witness.pb"
    stage = 0
    while True:
        where = folder / ("tbr" if not stage else f"tbr-{stage}")
        for scan in islice(tbr(e, donor, paid, where, name), 24):
            scans.append(scan)
            paid = where / f"{scan[1]}.pb"
        if scans[-1][4] == scans[-1][5]:
            break
        stage += 1
    first_score, last_score = stats[2], scans[-1][5]
    print(name, first_score, stats[6], last_score, len(scans), flush=True)
    history = []
    cache = {}

    def record(phase, step, path, work):
        key = digest(path)
        if key not in cache:
            score, _, present, _ = measurements(path, e.ranks, e.identity, e.columns)
            topo = frozenset(present - e.tips.keys() - {e.full})
            check(len(topo) == e.n - 2, "unresolved parent tree")
            tree = e.read(topo)
            check(e.score(tree) == score, "parent score")
            cache[key] = tree
        tree = cache[key]
        history.append([name, phase, step, path.relative_to(out), work, key,
                        e.score(tree), tree.key.hex(), tags(proper(tree))])
        return tree

    entry = record("entry", 0, first, 0)
    for event in native["founders"]["events"]:
        if event["verified"] and event["id"]:
            record("search", event["id"], direct / event["path"], event["work_at"])
    optimized = record("direct", 0, direct / "witness.pb", stats[-4])
    work = 0
    for step, scan in enumerate(scans):
        work += scan[10]
        where = folder / ("tbr" if step < 24 else f"tbr-{step // 24}")
        terminal = record("tbr", step, where / f"{step % 24}.pb", work)
    return (history,
            [name, first_score, stats[6], last_score, *stats[-4:-2],
             len(scans), work, sum(int(r[-1]) for r in scans)])


def main(root, out, jobs, warm):
    out.mkdir(parents=True, exist_ok=True)
    spec = out / "seeds.txt"
    if not spec.exists():
        spec.write_bytes(Path(__file__).with_name("t17_founder_seeds.txt").read_bytes())
    check(digest(spec) == PIN, "assignment changed")
    lower = 33119 if warm else 33101
    prefix = "warm-" if warm else ""
    histories, stats = [], []
    with ProcessPoolExecutor(max_workers=jobs) as pool:
        for hist, meter in pool.map(acquire, ((root, out, seed) for seed in range(lower, lower + 18))):
            histories.extend(hist)
            stats.append(meter)
            if len(stats) % 6 == 0:
                table(out / "next.tsv", "lineage phase step path work sha256 score key clades", histories)
                (out / "next.tsv").replace(out / f"{prefix}parent-history.tsv")
                table(out / f"{prefix}acquisition.tsv",
                      "lineage entry direct terminal work audit scans tbr_work two_ended", stats)


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("root", type=Path)
    p.add_argument("out", type=Path)
    p.add_argument("--jobs", type=int, default=3)
    p.add_argument("--warm", action="store_true")
    args = p.parse_args()
    main(args.root, args.out, args.jobs, args.warm)
