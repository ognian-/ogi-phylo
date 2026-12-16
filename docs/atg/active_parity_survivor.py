"""Rebuild all occurrence positions, check a 620 survivor and price new contacts."""

import json
import warnings
from collections import Counter

import active_parity as ap
import construct_records_bank as banks
import memory_parity_merge as wire
import numpy as np
from active_parity_project import Study, incidence, trials
from scipy.optimize import Bounds, LinearConstraint, milp


def occurrence_labels(study):
    """First occurrence in tip order, with the reference last, per structural block."""
    path = ap.inputs(study.a.results) / "prior.txt"
    groups = []
    for line in path.read_text().splitlines():
        if line.startswith("topology_certify_structural_block "):
            fields = dict(s.split("=") for s in line.split()[2:])
            wire.require(int(fields["ordinal"]) == len(groups), "structural order")
            groups.append(([], int(fields["distinct"]), int(fields["lower"])))
        elif line.startswith("topology_certify_structural_site "):
            fields = dict(s.split("=") for s in line.split()[2:])
            group = groups[int(fields["block"])][0]
            wire.require(int(fields["ordinal"]) == len(group), "structural site order")
            group.append(int(fields["site"]) - 1)
    labels = {}
    bridges = {}
    for i, (sites, n, lower) in enumerate(groups):
        # reach_records.columns puts the reference first. Move it to the last rank.
        obs = np.roll(study.raw[sites], -1, axis=1).T
        words = {}
        for rank, word in enumerate(obs):
            key = word.tobytes()
            if key not in words:
                labels[i, rank] = study.bank.sites + len(labels)
                words[key] = labels[i, rank]
        wire.require(len(words) == n, "projected cardinality")
        row = dict.fromkeys(sites, 1)
        row.update(dict.fromkeys(words.values(), -1))
        bridges[i] = (lower - int(study.single[sites].sum()), row)
    wire.require(
        len(labels) + study.bank.sites == study.bank.columns, "occurrence extent"
    )
    wire.require(
        all(labels.get(k) == v for k, v in study.bank.labels.items()), "occurrence rank"
    )
    return labels, bridges


def strengthen(study):
    """Check all bridge, incidence and cut coordinates in the original order."""
    labels, bridges = occurrence_labels(study)
    _, pr, cut = wire.parse(study.path)
    b = study.bank
    counts = Counter()
    for i, (record, recipe) in enumerate(pr):
        _, kind, index, n, *terms = recipe.split()
        kind = int(kind)
        counts[kind] += 1
        if kind == 2:
            rhs, row = bridges[int(index)]
        elif kind == 3:
            rhs = int(index)
            row = {
                labels[int(j), int(v)]: 1
                for j, v in zip(terms[::2], terms[1::2], strict=True)
            }
            wire.require(len(row) == int(n), "duplicate incidence")
        else:
            continue
        lo, hi = b.rows.indptr[i : i + 2]
        got = dict(zip(b.rows.indices[lo:hi], b.rows.data[lo:hi], strict=True))
        wire.require(got == row and b.rhs[i] == rhs, "occurrence row mismatch")
    old = study.B.copy()
    for k, (_, recipe) in enumerate(cut):
        _, d, n, *terms = recipe.split()
        # Reconstruct each signed coordinate with Python integers. The bank
        # records already contain cleared numerators, including for weights.
        wire.require(len(terms) == 2 * int(n) and int(d) >= 2, "bad cut shape")
        total = Counter()
        before = after = 0
        for i, v in zip(terms[::2], terms[1::2], strict=True):
            i, v = int(i), int(v)
            wire.require(0 <= i < len(pr) and 0 < v < int(d), "bad multiplier")
            lo, hi = b.rows.indptr[i : i + 2]
            for j, c in zip(b.rows.indices[lo:hi], b.rows.data[lo:hi], strict=True):
                total[int(j)] += int(c) * v
            before += int(b.rhs[i]) * v
            after += int(study.B[i]) * v
        rebuilt = {
            j: -(-val // int(d)) for j, val in total.items() if -(-val // int(d))
        }
        lo, hi = b.rows.indptr[len(pr) + k : len(pr) + k + 2]
        got = dict(zip(b.rows.indices[lo:hi], b.rows.data[lo:hi], strict=True))
        wire.require(
            got == rebuilt and int(b.rhs[len(pr) + k]) == -(-before // int(d)),
            "cut reconstruction",
        )
        increased = -(-after // int(d))
        wire.require(increased >= old[len(pr) + k], "cut decreased")
        study.B[len(pr) + k] = increased
    print(
        "primitives",
        counts,
        "cuts",
        len(cut),
        "stronger",
        int(sum(study.B[len(pr) : len(pr) + len(cut)] > b.rhs[len(pr) :])),
        flush=True,
    )
    return labels


def nearby(study, x, active):
    """Solve in the adjacent integer box. Accept only full integer rescans."""
    b = study.bank
    full = banks.Bank(b.sites, b.base, study.A, study.B, b.labels)
    lo, hi = np.floor(x + 1e-6), np.ceil(x - 1e-6)
    print("choices", int(sum(hi > lo)), flush=True)
    for step in range(5):
        with warnings.catch_warnings():
            warnings.filterwarnings("ignore", message="Unrecognized options detected.*")
            out = milp(
                (np.arange(len(x)) < b.sites).astype(float),
                integrality=1,
                bounds=Bounds(lo, hi),
                constraints=[
                    LinearConstraint(study.A[active], study.B[active], np.inf)
                ],
                options={"threads": 1, "time_limit": 6},
            )
        print("step", step, out.status, out.fun, flush=True)
        if out.x is None:
            break
        point = np.rint(out.x).astype(np.int64)
        slack = full.evaluate(point[None, :])[:, 0]
        goal = full.objective(point[None, :])[0]
        print(
            "missed",
            int((slack < 0).sum()),
            "worst",
            int(slack.min()),
            goal,
            flush=True,
        )
        if (slack >= 0).all():
            return point
        ids = np.flatnonzero(slack < 0)
        active = np.r_[active, ids[np.argsort(slack[ids], kind="stable")[:256]]]
    return None


def check(study, point):
    b = study.bank
    full = banks.Bank(b.sites, b.base, study.A, study.B, b.labels)
    wire.require(full.verify(point[None, :])[0] == 620, "wrong cost")
    labels = strengthen(study)
    full = banks.Bank(b.sites, b.base, study.A, study.B, b.labels)
    wire.require(full.verify(point[None, :])[0] == 620, "wrong lifted cost")
    receipt = banks.load(study.q / "network2-620/bank.txt")
    wire.require(receipt.verify(point[None, :])[0] == 620, "wrong receipt")
    print(
        "checked",
        len(study.B),
        "positive occurrences",
        [(k, int(point[v])) for k, v in labels.items() if point[v]],
        flush=True,
    )


def contact_search(study, state, point, swap):
    x = state["x"]
    active = state["active"][state["y"] > 1.0e-9]
    known = set(study.keys.values())
    seeds = [study.keys[i] for i in active if i in study.keys]
    proposals = [
        r
        for r in dict.fromkeys(trials(study.codes, seeds, point, swap))
        if r not in known
    ]
    result = study.price(proposals)
    mat = incidence(proposals, study.bank.columns)
    rhs = result[:, 0] - 1 + result[:, 2] - mat[:, : study.bank.sites] @ study.single
    gap = rhs - mat @ point
    fit = rhs - mat @ x
    keep = np.flatnonzero((gap > 0) | (fit > 1e-6))
    print(
        "gap",
        len(proposals),
        len(keep),
        np.max(gap),
        np.max(fit),
        Counter(gap[keep]),
        flush=True,
    )
    out = [(proposals[i], int(rhs[i])) for i in keep]
    (study.q / ("survive-swap.json" if swap else "survive-pass.json")).write_text(
        json.dumps(out)
    )


def extend(study, state, point, rounds):
    """Refit fresh offers and challenge the repaired solution until budget."""
    extra = [
        (tuple(k), v)
        for k, v in json.loads((study.q / "survive-swap.json").read_text())
    ]
    active = state["active"][state["y"] > 1e-9]
    b = study.bank
    for step in range(rounds):
        if not extra:
            break
        study.append([k for k, v in extra], np.array([v for k, v in extra]))
        v, x, y, active = ap.restore(b, study.A, study.B, active)
        print("iteration", step, v, len(study.B), flush=True)
        study.snapshot("follow-fit", active, x, y)
        if v > 620.00001:
            study.transfer("follow-621", active, y)
            break
        full = banks.Bank(b.sites, b.base, study.A, study.B, b.labels)
        if (full.evaluate(point[None, :]) < 0).any():
            point = nearby(study, x, active)
            if point is None:
                break
        else:
            print("existing assignment survives", flush=True)
        goal = full.verify(point[None, :])[0]
        (study.q / f"follow-{step}-{goal}.point").write_bytes(
            banks.wire(point[None, :])
        )
        print("new point", goal, flush=True)
        if step + 1 == rounds:
            break
        active = active[y > 1e-9]
        seeds = [study.keys[i] for i in active if i in study.keys]
        known = set(study.keys.values())
        proposals = [
            r
            for r in dict.fromkeys(trials(study.codes, seeds, point, True))
            if r not in known
        ]
        result = study.price(proposals)
        mat = incidence(proposals, b.columns)
        rhs = result[:, 0] - 1 + result[:, 2] - mat[:, : b.sites] @ study.single
        gap = rhs - mat @ point
        fit = rhs - mat @ x
        keep = np.flatnonzero((gap > 0) | (fit > 1e-6))
        print(
            "gap",
            len(proposals),
            len(keep),
            np.max(gap),
            np.max(fit),
            Counter(gap[keep]),
            flush=True,
        )
        extra = [(proposals[i], int(rhs[i])) for i in keep]
        del proposals, mat, result


if __name__ == "__main__":
    cli = ap.args(__doc__)
    cli.add_argument("stage", choices=["find", "check", "price", "extend", "final"])
    cli.add_argument("--rounds", type=int, default=3)
    a = cli.parse_args()
    s = Study(a)
    if a.stage == "final":
        state = s.resume("follow-fit")
        file = s.q / f"follow-{a.rounds - 1}-620.point"
    else:
        state = s.resume("network2-fit")
        file = s.q / "floor-620.point"
    if a.stage == "find":
        point = nearby(s, state["x"], state["active"])
        wire.require(point is not None, "no integer point found")
        check(s, point)
        file.write_bytes(banks.wire(point[None, :]))
    else:
        point = banks.decode(file.read_bytes(), b"POINTS2")[0]
        check(s, point)
        if a.stage == "price":
            contact_search(s, state, point, False)
            contact_search(s, state, point, True)
        elif a.stage == "extend":
            extend(s, state, point, a.rounds)
