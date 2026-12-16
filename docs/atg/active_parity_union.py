"""Rescore the d10 finite pool against independent native connector proposals."""

from collections import Counter

import active_parity as ap
import construct_records_bank as banks
import memory_parity_merge as wire
import numpy as np
from active_parity_project import Study, incidence, query, trials
from active_parity_survivor import nearby


def load(study, folder):
    # All coefficients are unit positive, in the uncompressed original domain.
    source = ap.inputs(study.a.results)
    for name in ("source.pb", "prior.txt"):
        wire.require(
            (folder / name).read_bytes() == (source / name).read_bytes(),
            "foreign source",
        )
    header, rows, _ = wire.parse(folder / "bank.txt")
    b = study.bank
    wire.require(header == (b.sites, b.columns, b.base), "foreign column domain")
    offers = {}
    counts = Counter()
    for rec, recipe in rows:
        kind = int(recipe.split(maxsplit=2)[1])
        counts[kind] += 1
        if kind != 6:
            continue
        _, amount, div, n, *parts = rec.split()
        wire.require(
            div == b"1"
            and len(parts) == 2 * int(n)
            and all(v == b"1" for v in parts[1::2]),
            "nonunit debit",
        )
        sites = tuple(map(int, parts[::2]))
        expected = b" ".join(
            [b"P", b"6", amount, n, *(f"{j + 1} 1".encode() for j in sites)]
        )
        wire.require(
            recipe == expected
            and 2 <= len(sites) <= 32
            and tuple(sorted(set(sites))) == sites
            and 0 <= sites[0] <= sites[-1] < b.sites,
            "projection metadata",
        )
        offers[sites] = max(offers.get(sites, 0), int(amount))
    index = {r: i for i, r in study.keys.items()}
    new = {}
    raised = 0
    for row, rhs in offers.items():
        if row not in index:
            new[row] = rhs
        elif study.B[index[row]] < rhs:
            study.B[index[row]] = rhs
            raised += 1
    print("union", folder, counts, len(new), raised, flush=True)
    if new:
        study.append(list(new), np.array(list(new.values())))


def run(a):
    s = Study(a)
    state = s.resume("follow-fit")
    b = s.bank
    active = state["active"][state["y"] > 1.0e-9]
    best = 620
    for folder in a.folders:
        load(s, folder)
        v, x, y, active = ap.restore(b, s.A, s.B, active)
        print("score", folder.name, v, len(s.B), flush=True)
        s.snapshot("union-" + folder.name, active, x, y)
        if v > best + 0.00001:
            best = int(v) + 1
            s.transfer("union-" + folder.name + "-" + str(best), active, y)
        active = active[y > 1e-9]
    point = nearby(s, x, active)
    if point is not None:
        full = banks.Bank(b.sites, b.base, s.A, s.B, b.labels)
        goal = full.verify(point[None, :])[0]
        (s.q / f"union-{folder.name}-{goal}.point").write_bytes(
            banks.wire(point[None, :])
        )


def refine(a):
    s = Study(a)
    q = s.q
    state = s.resume("union-insert" if a.refine == "swap" else "union-finish")
    b = s.bank
    active = state["active"][state["y"] > 1.0e-9]
    x = state["x"]
    done = set()
    slack = s.A @ x - s.B
    ordered = sorted(s.keys, key=lambda i: slack[i])
    for step in range({"metric": 11, "network": 24, "insert": 10, "swap": 1}[a.refine]):
        if a.refine in ("insert", "swap"):
            seeds = [s.keys[i] for i in active if i in s.keys]
            known = set(s.keys.values())
            rows = [
                r
                for r in dict.fromkeys(trials(s.codes, seeds, x, a.refine == "swap"))
                if r not in known
            ]
            if not rows:
                break
            result = s.price(rows)
            mat = incidence(rows, b.columns)
            rhs = result[:, 0] - 1 + result[:, 2] - mat[:, : b.sites] @ s.single
            gap = rhs - mat @ x
            keep = np.flatnonzero(gap > 1e-6)
            print("insert", step, len(rows), len(keep), gap.max(), flush=True)
            if not len(keep):
                break
            s.append([rows[i] for i in keep], rhs[keep])
        else:
            metric = a.refine == "metric"
            if metric:
                indices = np.array(ordered[step * 5000 : (step + 1) * 5000])
            else:
                slack = s.A @ x - s.B
                seeds = [i for i in active if i in s.keys and i not in done]
                targets = sorted(
                    [i for i in s.keys if i not in done], key=lambda i: (slack[i], -i)
                )
                indices = np.array(list(dict.fromkeys(seeds + targets[:350])))
                done.update(indices)
                if not len(indices):
                    break
                est = s.price([s.keys[i] for i in indices])
                indices = indices[(est[:, 1] >= 3) & (est[:, 2] <= 10)]
            if not len(indices):
                continue
            rows = [s.keys[i] for i in indices]
            r = query(q / "network", s.raw, rows, work=6_000_000, metric_only=metric)
            rhs = r[:, 2] - 1 - incidence(rows, b.sites) @ s.single
            delta = np.maximum(0, rhs - s.B[indices])
            s.B[indices] += delta
            print(a.refine, step, Counter(delta), Counter(r[:, 4]), flush=True)
            if not np.max(delta):
                continue
        v, x, y, act = ap.restore(b, s.A, s.B, active)
        print("score", step, v, len(s.B), flush=True)
        s.snapshot("union-" + a.refine, act, x, y)
        if v > 621.00001:
            s.transfer(a.refine + "-" + str(int(v) + 1), act, y)
            break
        active = act[y > 1e-9]


if __name__ == "__main__":
    from pathlib import Path

    cli = ap.args(__doc__)
    cli.add_argument("folders", type=Path, nargs="*")
    cli.add_argument("--refine", choices=["metric", "network", "insert", "swap"])
    a = cli.parse_args()
    if a.refine:
        refine(a)
    elif a.folders:
        run(a)
    else:
        cli.error("supply native folders or --refine")
