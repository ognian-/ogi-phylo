"""Generate matched, perturbed d10 founders before evaluating any policy.

python3 -B tests/topology_family/a15_founder_starts.py RESULTS_ROOT WORK
"""

from argparse import ArgumentParser
from collections import defaultdict
from pathlib import Path
from random import Random

from a15_founder import Experiment, check, named, nni, proper, table, tags, winners


def perturbed(e, tree, rng):
    """Match three arms within lineage, replicates and radius.

    Each uses the same interacting pair of neutral/one-unit NNI changes,
    an additional nine-unit displacement in the far panel, and
    one unit of perturbation specific to the arm. Choose before searching.
    """
    base = proper(tree)
    groups = defaultdict(list)
    for act, removed, _ in nni(tree):
        trial = e.move(tree, act)
        added = act[0] | act[1]
        topology = (base - {removed}) | {added}
        check(proper(trial) == topology, "NNI topology mismatch")
        b, k = e.labels(topology)
        delta = e.score(trial) - 629
        if b == 42 and removed in e.boxes[38][1] and delta == 9:
            groups["far"].append(act)
        elif (b, k, delta) == (42, 8, 9):
            groups["alt"].append(act)
        elif delta == 1 and (b, k) in ((42, 8), (42, 7), (37, 8)):
            groups[(b, k)].append(act)

    def shared():
        firsts = list(nni(tree))
        rng.shuffle(firsts)
        for act, removed, p in firsts:
            t = e.move(tree, act)
            if e.score(t) not in (629, 630):
                continue
            added = act[0] | act[1]
            seconds = [(x, m) for x, m, q in nni(t)
                       if m != added and (p == m or added == q or added in x)]
            rng.shuffle(seconds)
            for x, m in seconds:
                s = e.move(t, x)
                if e.score(s) != 630:
                    continue
                now = proper(s)
                if e.labels(now) == (42, 8) and len(base - now) == 2:
                    yield s, (act, x)

    pairs = shared()
    for radius in ("near", "far"):
        for rep in range(2):
            for seed, actions in pairs:
                out = []
                for b, k in ((42, 8), (42, 7), (37, 8)):
                    options = groups[(b, 8 if radius == "far" else k)].copy()
                    t, prefix = seed, actions
                    if radius == "far":
                        plus = groups["alt" if (b, k) == (42, 8) else "far"][rep]
                        t = e.move(t, plus)
                        if t is None or e.score(t) != 639:
                            break
                        prefix += (plus,)
                    rng.shuffle(options)
                    label = (38, 7) if b == 37 and radius == "far" else (b, k)
                    for single in options:
                        trial = e.move(t, single)
                        if not trial or e.score(trial) != (640 if radius == "far" else 631):
                            continue
                        topo = proper(trial)
                        if len(base - topo) == len(prefix) + 1 and e.labels(topo) == label:
                            out.append((radius, rep, trial, prefix + (single,)))
                            break
                if len(out) == 3:
                    yield from out
                    break
            else:
                raise RuntimeError("exhausted matched starts")


def impose(e, tree, box):
    """Additional distant controls. Group missing masks, then remove offending clades."""
    need, ban = e.boxes[box]
    acts = []
    for m in sorted(need - proper(tree)):
        while not named(tree, m):
            # Maximal pieces already below m. Attach the smaller piece
            # to the larger one while preserving all required subgroups.
            frontier = []

            def collect(t):
                if not t.mask & m:
                    return
                if t.mask & ~m:
                    collect(t.left)
                    collect(t.right)
                else:
                    frontier.append(t.mask)

            collect(tree)
            parts = sorted(frontier, key=lambda x: (x.bit_count(), x))
            options = []
            for a in parts:
                for b in parts:
                    if a == b:
                        continue
                    t = e.move(tree, (a, b))
                    if t and (need & proper(tree)) <= proper(t):
                        options.append((e.score(t), (a, b), t))
            _, move, tree = min(options)
            acts.append(move)
    for m in sorted(ban & proper(tree)):
        choices = []
        for ac, removed, _ in nni(tree):
            if removed == m and (ac[0] | ac[1]) not in ban:
                t = e.move(tree, ac)
                choices.append((e.score(t), ac, t))
        _, ac, tree = min(choices)
        acts.append(ac)
    check(e.labels(proper(tree))[0] == box, "missed distant target")
    return tree, acts


def main(source, out):
    e = Experiment(source)
    rows = []
    verify = defaultdict(set)
    unique = set()
    (out / "starts").mkdir(exist_ok=True)
    for i, (name, tree) in enumerate(winners(source, e)):
        trials = [("anchor", 0, tree, ())]
        trials.extend(perturbed(e, tree, Random(19903 + i)))
        for b in (12, 22):
            trials.append(("distant", 0, *impose(e, tree, b)))
        for radius, rep, t, moves in trials:
            key = proper(t)
            check(key not in unique, "duplicate start")
            unique.add(key)
            b, k = e.labels(key)
            group = f"{b}-{k}"
            start = f"{name}-{radius}-{rep}-{group}"
            target = out / "starts" / f"{start}.pb"
            e.export(t, target)
            score = e.score(t)
            verify[score].add(key)
            rows.append([name, start, group, radius, rep, score, b, k, len(proper(tree) - key),
                         len(moves), ",".join(f"{a:x}/{d:x}" for a, d in moves) or "-",
                         t.key.hex(), tags(key)])
        print(name, len(rows), flush=True)
    check(len(rows) == 105, "missing matched starts")
    e.verify(verify)
    table(out / "starts.tsv", "lineage start group radius rep score box eight distance edits generation key clades", rows)
    table(out / "start-cost.tsv", "type count", sorted(e.work.items()))


if __name__ == "__main__":
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("out", type=Path)
    args = parser.parse_args()
    main(args.source, args.out)
