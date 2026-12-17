"""Recombine new arms with old partners, then explore deeper near-binding edits of the remaining supports."""

import json
import time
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
    rng = np.random.default_rng(10853)
    raw = np.load(a.previous / "dual/base.npz")["raw"]
    arms = informative(raw)
    known, terms, _sites, _origins = initial(a.parent)
    sample = np.vstack([decode(f.read_bytes(), b"POINTS2") for f in a.points])[:, :667]
    pts = np.vstack([points(a.parent / "branch")[:, :667], sample])
    x = np.load(a.parent / "branch/pass6.npz")["x"][:667]
    A = terms[0][0]
    for (u, v, w), ds, r in json.loads((a.folder / "double65.json").read_text()):
        known[tuple(w)] = ds[2]
    C = [c for c in known if 494 not in c and c != A]
    fixed = [A, *C]
    words = labels(raw, fixed)
    D = np.array([known[k] for k in fixed])
    M = incidence(fixed, 667)
    fixed_cost = M @ sample.T - D[:, None]
    basis = fixed_cost[0] + fixed_cost[1:]
    hold = M @ x - D
    root = hold[0] + hold[1:]
    agenda = sorted(k for k in known if 494 in k)
    seen = set()
    best = []
    offers = []
    report = []
    for epoch in range(a.passes):
        query = set()
        if not epoch:
            query.update(agenda)
        elif epoch == 1:
            for j in [494, 590]:
                query.update(
                    tuple(v)
                    for v in json.loads((a.folder / f"double{j}.beam").read_text())
                )
            query.update(
                tuple(v for v in group if v != j)
                for group in agenda
                for j in [494, 590]
            )
        else:
            for group in agenda:
                if len(group) < 32:
                    query.update(
                        tuple(sorted((*group, j))) for j in arms if j not in group
                    )
                query.update(tuple(v for v in group if v != j) for j in group)
        queries = sorted(query - seen)
        seen.update(queries)
        scores = []
        n = 0
        for lo in range(0, len(queries), 6000):
            group = queries[lo : lo + 6000]
            if epoch:
                matrix, _, _, charge, _ = prices(
                    a.previous / "growth", raw, group, raw.max(1).astype(int)
                )
            else:
                matrix = incidence(group, 667)
                charge = np.array([known[k] for k in group])
            slack = matrix @ sample.T - charge[:, None]
            live = np.flatnonzero((slack.min(1) <= 2) & (charge > 0))
            if not len(live):
                continue
            entries = [group[k] for k in live]
            allwords = np.vstack([words, labels(raw, entries)])
            ids = np.column_stack(
                [
                    np.zeros(len(entries) * len(C), np.int32),
                    np.tile(np.arange(1, len(fixed)), len(entries)),
                    np.repeat(np.arange(len(fixed), len(fixed) + len(entries)), len(C)),
                ]
            )
            bonus = rank(a.parent / "triples/rank.so", allwords, ids).reshape(
                len(entries), len(C)
            )
            delta = slack[live, None, :] + basis[None, :, :] - bonus[:, :, None]
            sl = delta.min(2)
            for i, j in zip(*np.where((sl < 0) & (bonus > 0)), strict=True):
                offers.append(
                    [
                        [A, C[j], entries[i]],
                        [known[A], known[C[j]], int(charge[live[i]])],
                        int(bonus[i, j]),
                    ]
                )
            lp = matrix[live] @ x - charge[live]
            exact = delta.min(1)
            opt = (
                exact.min(1)
                + 0.3 * exact.mean(1)
                + 0.12 * (lp + np.min(root - bonus, axis=1))
            )
            for i in np.argsort(opt)[:600]:
                scores.append((float(opt[i]), entries[i]))
            n += len(live)
        best = sorted(scores)
        agenda = []
        for width in range(27, 33):
            choices = [(z, v) for z, v in best if len(v) == width]
            if choices:
                order = np.argsort(
                    np.array([z for z, v in choices])
                    + 0.085 * rng.gumbel(size=len(choices))
                )
                agenda.extend(choices[j][1] for j in order[: a.beam])
        offers, hits = nominate(offers, pts, x)
        rec = {
            "epoch": epoch,
            "new": len(queries),
            "ranked": n,
            "beam": len(agenda),
            "reps": len(offers),
            "new_hits": int((hits[1226:] > 0).sum()),
            "all_hits": int((hits[:1226] > 0).sum()),
            "cpu": time.process_time() - t,
        }
        print(rec, flush=True)
        report.append(rec)
        save(a.folder / f"{a.name}-{epoch}.json", offers)
        save(a.folder / f"{a.name}.info", report)
        if not agenda:
            break


if __name__ == "__main__":
    p = cli()
    p.add_argument("name")
    p.add_argument("points", nargs="+", type=Path)
    p.add_argument("--passes", type=int, default=10)
    p.add_argument("--beam", type=int, default=65)
    run(p.parse_args())
