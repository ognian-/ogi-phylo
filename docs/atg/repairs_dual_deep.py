"""Directed two-edit completions of the residual site families. This screen is exploratory."""

import itertools
import time
from collections import defaultdict
from pathlib import Path

import numpy as np
from active_parity_project import incidence
from alternatives_dual import save
from construct_records_bank import decode
from cursors_growth_pairs import prices
from repairs_dual_build import informative
from repairs_dual_exchange import cli, initial, labels, rank
from repairs_dual_hits import nominate, points


def run(a):
    t = time.process_time()
    rng = np.random.default_rng(5762)
    raw = np.load(a.previous / "dual/base.npz")["raw"]
    arms = informative(raw)
    known, terms, _sites, origins = initial(a.parent)
    sample = np.vstack([decode(f.read_bytes(), b"POINTS2") for f in a.points])[:, :667]
    pts = np.vstack([points(a.parent / "branch")[:, :667], sample])
    x = np.load(a.parent / "branch/pass6.npz")["x"]
    stats = []
    candidates = []
    for site in a.sites:
        pairs = defaultdict(set)
        for group in terms:
            for j, k in enumerate(group):
                if site in k and all(
                    site not in other for u, other in enumerate(group) if j != u
                ):
                    pairs[tuple(v for v in k if v != site)].add(
                        group[:j] + group[j + 1 :]
                    )
        if not len(pairs):
            continue
        cores = sorted(pairs)
        if len(cores) > a.roots:
            cores = [cores[j] for j in rng.choice(len(cores), a.roots, replace=False)]
        query = set()
        for key in cores:
            rest = [j for j in arms if j not in key and j != site]
            query.update(
                tuple(sorted((*key, *v)))
                for v in itertools.combinations(rest, 2)
                if len(key) <= 30
            )
            for t1 in key:
                smaller = tuple(j for j in key if j != t1)
                query.add(smaller)
                query.update(tuple(sorted((*smaller, j))) for j in rest)
        print("generated", site, len(query), time.process_time() - t, flush=True)
        other = sorted({p for u in pairs.values() for p in u})
        if len(other) > 48:
            other = [
                other[j] for j in sorted(rng.choice(len(other), 48, replace=False))
            ]
        overlap = sorted({k for group in other for k in group})
        pairs0 = np.array(
            [[overlap.index(i), overlap.index(j)] for i, j in other], np.int32
        )
        old_labels = labels(raw, overlap)
        incumbents = np.array([known[k] for k in overlap])
        queries = sorted(query - set(known))
        best = {}
        fresh = []
        costs = np.vstack([origins, sample])
        for lo in range(0, len(queries), 8000):
            group = queries[lo : lo + 8000]
            M, _, _, charge, _ = prices(
                a.previous / "growth", raw, group, raw.max(1).astype(int)
            )
            slack = M @ costs.T - charge[:, None]
            scores = slack.min(axis=1)
            live = np.flatnonzero((scores <= 1) & (charge > 0))
            beam = (
                slack[:, : len(origins)].min(axis=1)
                + 0.15 * slack[:, : len(origins)].mean(axis=1)
                + 0.02 * (M @ x[:667] - charge)
            )
            for k in np.argsort(beam)[:60]:
                key = group[k]
                if len(key) < 32:
                    best[key] = float(beam[k])
            if not len(live):
                continue
            entries = [group[k] for k in live]
            labels_all = np.vstack((old_labels, labels(raw, entries)))
            costs_all = np.r_[incumbents, charge[live]]
            allkeys = overlap + entries
            ids = np.column_stack(
                [
                    np.tile(pairs0, (len(live), 1)),
                    np.repeat(np.arange(len(overlap), len(allkeys)), len(pairs0)),
                ]
            )
            bonus = rank(a.parent / "triples/rank.so", labels_all, ids)
            sl = incidence(allkeys, 667) @ costs.T - costs_all[:, None]
            for i in np.flatnonzero(bonus > 0):
                p, q, v = ids[i]
                if np.any(sl[p] + sl[q] + sl[v] < bonus[i]):
                    fresh.append(
                        [
                            [allkeys[j] for j in ids[i]],
                            costs_all[ids[i]].tolist(),
                            int(bonus[i]),
                        ]
                    )
            if len(fresh) > 12000:
                reps, hits = nominate(fresh, pts, x)
                fresh = reps
        keep, hits = nominate(fresh, pts, x)
        candidates.extend(keep)
        save(a.folder / (a.name + str(site) + ".json"), keep)
        picked = sorted(best, key=best.get)[:256]
        save(a.folder / (a.name + str(site) + ".beam"), picked)
        stats.append(
            {
                "site": site,
                "queries": len(queries),
                "representatives": len(keep),
                "old": int(sum(hits[:1226] > 0)),
                "new": int(sum(hits[1226:] > 0)),
                "cpu": time.process_time() - t,
            }
        )
        print(stats[-1], flush=True)
        save(a.folder / (a.name + ".log.json"), stats)
    save(a.folder / (a.name + ".json"), candidates)


if __name__ == "__main__":
    p = cli()
    p.add_argument("name")
    p.add_argument("points", nargs="+", type=Path)
    p.add_argument("--sites", type=int, nargs="+", default=[65, 494, 590])
    p.add_argument("--roots", type=int, default=10)
    run(p.parse_args())
