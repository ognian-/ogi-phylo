"""Generate and independently price prospective founder lineages for T16.

The only A15 outcomes used later are from its training set. Seeds and
strata are fixed in t16_founder_protocol.txt before producing any labels.
"""

import argparse
import heapq
from collections import defaultdict
from fractions import Fraction
from itertools import combinations, islice
from pathlib import Path
from random import Random
from subprocess import run

from a15_founder import Experiment, check, measurements, proper, table, tags
from a15_founder_native import digest, inspect, optimize, read, tbr
from a15_founder_starts import impose, perturbed

SINGLE = "f66d33e1318a88671e31864b82df95ec010d01141cfd25371f02e3be771119ac"
DONOR = "61f8d2e1b0a52d1d3fccad84ee09ce46ad87160836f32d0af8f996fe47389889"
PROTOCOL = "616a5b87e03adbc54a0a60662c672f0d1fb5f6af4e07aaf3d847265a6718d2e4"


def average_linkage(e, seed):
    """UPGMA with exact average distances from the original named tips."""
    rng = Random(seed)
    active = e.tips.copy()
    distances, queue = {}, []

    def store(a, b, d):
        distances[min(a, b), max(a, b)] = d
        heapq.heappush(queue, (Fraction(d, a.bit_count() * b.bit_count()),
                               rng.getrandbits(64), a, b))

    def get(a, b):
        return distances[min(a, b), max(a, b)]

    for a, b in combinations(active, 2):
        store(a, b, e.fitch.join(active[a].profile, active[b].profile)[1])
        e.work["tip_distances"] += 1
    while len(active) > 1:
        _, _, a, b = heapq.heappop(queue)
        if a in active and b in active:
            parent = e.join(active.pop(a), active.pop(b))
            for c in active:
                store(parent.mask, c, get(a, c) + get(b, c))
                e.work["distance_updates"] += 1
            active[parent.mask] = parent
    return active[e.full]


def symbolic(tool, base, folder, seed, release):
    settings = ["--source", base, "--samples", "1", "--seed", str(seed)]
    if release:
        settings.extend(["--release", "12", "--random-release"])
    if not (folder / "sample.pb").exists():
        run([tool, "symbolic-topologies", *settings, "--out", folder], check=True, capture_output=True)
    run([tool, "verify-symbolic", *settings, "--result", folder], check=True, capture_output=True)
    return folder / "sample.pb"


def acquire(e, root, out, seed):
    tool = root / "larch3-A15-B15.PsYgo0iE/replay/larch3"
    donor = root / "atg-reversals.kWiz1OWq/release/final/bin/larch3"
    check((digest(tool), digest(donor)) == (SINGLE, DONOR), "unfrozen acquisition binary")
    panel = root / "larch3-r21.e5SIe8JE/candidate/panels/public/cold/d10/solution"
    kind = ("de-novo" if seed <= 32106 else "natural" if seed <= 32112
            else "warm" if seed % 2 else "cold")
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
    return (name, entry, optimized, terminal, history,
            [name, first_score, stats[6], last_score, *stats[-4:-2],
             len(scans), work, sum(int(r[-1]) for r in scans)])


def main(root, out):
    if not (out / "precommit.txt").exists():
        (out / "precommit.txt").write_bytes(Path(__file__).with_name("t16_founder_protocol.txt").read_bytes())
    check(digest(out / "precommit.txt") == PROTOCOL, "protocol changed")
    old = read(root / "larch3-A15-B15.PsYgo0iE/founder/starts.tsv")
    prior = {r["key"] for r in old}
    e = Experiment(root)
    e.memo = {}
    seen = {}
    records, histories, stats, skipped = [], [], [], []
    verify = defaultdict(set)
    (out / "starts").mkdir(exist_ok=True)
    for seed in range(32101, 32117):
        name, first, direct, tree, history, meter = acquire(e, root, out, seed)
        histories.extend(history)
        stats.append(meter)
        # Keep terminal anchored first when the acquisition is already flat.
        candidates = [("anchor", 0, tree, ()), ("entry", 0, first, ()), ("direct", 0, direct, ())]
        if e.score(tree) == 629 and e.labels(proper(tree)) == (42, 8):
            # A15 far matches require both flavours of +9 contacts.
            try:
                candidates.extend(perturbed(e, tree, Random(901037 + seed)))
            except (IndexError, RuntimeError) as err:
                if isinstance(err, RuntimeError) and str(err) != "exhausted matched starts":
                    raise
                # A15 indexes the two +9 lists by replicate. The final
                # audit reconstructs both lists from paid scans and checks
                # every omission, including their expected cardinalities.
                if isinstance(err, IndexError):
                    check(len(candidates) in (9, 12), "unexpected matched-perturbation failure")
                skipped.append([name, "perturbation", type(err).__name__])
            for box in (12, 22):
                candidates.append(("distant", 0, *impose(e, tree, box)))
        else:
            skipped.append([name, "perturbation", "terminal-outside-629-42-8"])
        for radius, rep, trial, actions in candidates:
            topo = proper(trial)
            key = trial.key.hex()
            check(key not in prior, "contaminated A15 topology")
            if key in seen:
                check(name == seen[key], "shared topology across held groups")
                skipped.append([name, radius, "duplicate-within-lineage"])
                continue
            seen[key] = name
            b, k = e.labels(topo)
            group = f"{b}-{k}"
            start = f"{name}-{radius}-{rep}-{group}"
            e.export(trial, out / "starts" / f"{start}.pb")
            price = e.score(trial)
            verify[price].add(topo)
            records.append([name, start, group, radius, rep, price, b, k, len(proper(tree) - topo),
                            len(actions), ",".join(f"{a:x}/{d:x}" for a, d in actions) or "-", key, tags(topo)])
        table(out / "parent-history.tsv", "lineage phase step path work sha256 score key clades", histories)
        table(out / "acquisition.tsv", "lineage entry direct terminal work audit scans tbr_work two_ended", stats)
        table(out / "skipped.tsv", "lineage case reason", skipped)
    e.verify(verify)
    table(out / "start-cost.tsv", "metric count", sorted(e.work.items()))
    table(out / "starts.tsv", "lineage start group radius rep score box eight distance edits generation key clades",
          records)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("root", type=Path)
    p.add_argument("out", type=Path)
    args = p.parse_args()
    args.out.mkdir(exist_ok=True, parents=True)
    main(args.root, args.out)
