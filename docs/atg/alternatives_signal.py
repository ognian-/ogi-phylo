"""Predict exchange positions on alternative binary trees using an incumbent exterior."""

import argparse
import json
from collections import defaultdict
from functools import cache
from itertools import product
from pathlib import Path
from time import process_time_ns

import numpy as np

from bundles_paired import assign, identify
from bundles_paired_witness import ordered
from construct_panel_donors import seal
from construct_spectral_graph import Landscape
from next_paid_quartet import join
from preserve_rights import (
    digest,
    encode_source,
    ft,
    layout,
    native,
    read_rows,
    require,
    rooted,
    table,
    template,
)
from preserve_rights_nni import neighbors

SEED = 7719323
SLACK = 4
K = 4


def physical(path):
    """Expand complete binary choices in outgoing physical slot order."""
    graph = native(path)
    groups = defaultdict(lambda: defaultdict(list))
    incoming = set()
    for u, k, v, _ in graph.edges:
        groups[u][k].append(v)
        incoming.add(v)
    (root,) = set(graph.names) - incoming

    @cache
    def visit(v):
        if not groups[v]:
            return (graph.names[v].decode(),)
        if len(groups[v]) != 2:
            return ()
        return tuple(
            product(
                *[
                    [t for w in groups[v][k] for t in visit(w)]
                    for k in sorted(groups[v])
                ]
            )
        )

    require(len(groups[root]) == 1, "root arity")
    return [t for w in next(iter(groups[root].values())) for t in visit(w)]


class Panel:
    def __init__(self, row, seed):
        self.case = row["case"]
        self.row = row
        self.x = ft.data(f"literal-{seed}/{self.case}")
        self.g = Landscape(self.x)
        self.snapshot = Path(row["snapshot"])
        self.original = Path(row["witness"])
        bank = self.snapshot / "source.pb"
        require(
            digest(bank) == row["pin"] and digest(self.original) == row["sha256"],
            "snapshot pin",
        )
        self.w, self.price = ordered(self.original)
        require(
            self.price == int(row["admission"]) == self.g.score(self.w), "witness price"
        )
        self.raw = physical(bank)
        require(
            len(self.raw) + 1 == int(row["paths"]), "expected one nonbinary founder"
        )
        self.forms = {rooted(t): t for t in self.raw}
        require(rooted(self.w) in self.forms, "witness missing in language")

    def aligned(self):
        """Use the declared scaffold for positional alignment across all sources."""
        x = self.x
        s = template(json.loads(self.row["scaffold"]))
        winner = int(self.row["winner"])
        result = []
        for key in self.forms:
            _, anchor, code = identify(x, key)
            t = layout(s, ft.tree(x, anchor, code))
            require(rooted(t) == key, "outside declared scaffold")
            result.append((code != winner, code, t))
        result.sort()
        require(rooted(result[0][2]) == rooted(self.w), "different first witness")
        return [(code, t) for _, code, t in result]


def triplets(t, g, exterior=False):
    """Two signed conditional supports for each ordered exchange, plus the old split."""

    def triad(a, b, c):
        return a[0] & b[0] & c[1], a[1] & b[1] & c[0]

    def walk(v, out):
        for p, c in (v, v[::-1]):
            if isinstance(p, str):
                continue
            a, b, d = g.calc(p[0]), g.calc(p[1]), g.calc(c)
            prior = triad(a, b, d)
            yield (*triad(a, d, b), *prior), out
            yield (*triad(b, d, a), *prior), out
            yield from walk(p, join(out, d) if exterior else None)

    a, b = zip(*walk(t, (g.full, 0) if exterior else None), strict=True)
    return a, b


def transfer(pulses, exterior):
    def total(a, b, out):
        return ((a & out[1]) | (b & out[0])).bit_count()

    return np.array(
        [
            total(a, b, out) - total(c, d, out)
            for (a, b, c, d), out in zip(pulses, exterior, strict=True)
        ]
    )


def kernel(pulses, width):
    """Symmetric degree-normalized incidence on signs and forced states."""
    nbytes = (width + 7) // 8
    raw = b"".join(v.to_bytes(nbytes, "little") for row in pulses for v in row)
    a = (
        np.unpackbits(np.frombuffer(raw, np.uint8))
        .reshape(len(pulses), -1)
        .astype(float)
    )
    gram = a @ a.T
    d = np.sqrt(np.maximum(1, gram.sum(axis=1)))
    return gram / d[:, None] / d


def spectral(base, direct, op):
    residual = direct - base
    # Half of the correction stays local. Half is geometrically diffused.
    filtered = np.linalg.solve(np.eye(len(op)) - 0.5 * op, residual)
    return np.round(base + 0.5 * residual + 0.25 * filtered, 9)


def order(values):
    return sorted(range(len(values)), key=lambda i: (-values[i], i))


def propose(archive, r, seed, check):
    started = process_time_ns()
    panel = Panel(r, seed)
    x, g = panel.x, panel.g
    sources = panel.aligned()
    first = sources[0][1]
    pulses, ext = triplets(first, g, True)
    base = transfer(pulses, ext)
    require(len(base) == 52, "exchange count")
    evaluated = 0
    eligible = 0
    records = []
    best = (panel.price, panel.price, 0, 0)
    winner = None
    for i, (code, t) in enumerate(sources):
        cost = g.score(t)
        require(cost >= panel.price, "stale incumbent")
        if cost > panel.price + SLACK:
            continue
        eligible += 1
        if not i:
            prio = base
            ids = list(range(len(prio)))
        else:
            local, _ = triplets(t, g)
            approx = transfer(local, ext)
            prio = spectral(base, approx, kernel(local, len(x["reference"])))
            ids = order(prio)[:K]
        selected = set(ids)
        for j, u in enumerate(neighbors(t)):
            if j not in selected:
                continue
            price = g.score(u)
            evaluated += 1
            if not i:
                require(cost - price == base[j], "incorrect incumbent quartet")
            key = (price, cost, i, j)
            if key < best:
                best = key
                winner = u
            records.append(
                {
                    "case": panel.case,
                    "source": code,
                    "price": cost,
                    "position": j,
                    "predicted": float(prio[j]),
                    "actual": price,
                }
            )
    require(evaluated == 52 + K * (eligible - 1), "forecast coverage")
    donor = ""
    sha = ""
    output = archive / "signal/files" / (panel.case + ".pb")
    if winner is not None:
        labels, total = assign(x, winner)
        require(total == best[0], "Sankoff replay")
        if not check:
            output.parent.mkdir(exist_ok=True, parents=True)
            encode_source(output, x["reference"].encode(), [(winner, labels)])
        actual, value = ordered(output)
        require(rooted(actual) == rooted(winner) and value == total, "wrong donor")
        donor = str(output)
        sha = digest(output)
    calls = g.calc.cache_info()
    return {
        "case": panel.case,
        "method": "spectral",
        "snapshot": str(panel.snapshot),
        "source": r["source"],
        "witness": str(panel.original),
        "donor": donor,
        "price": best[0],
        "sha256": sha,
        "input": panel.price,
        "count": len(sources),
        "eligible": eligible,
        "queries": evaluated,
        "work": calls.misses,
        "parent": best[1],
        "parent_code": sources[best[2]][0],
        "position": best[3],
        "cpu_ns": process_time_ns() - started,
    }, records


def run(root, check):
    folder = root / "signal"
    roster = root / "rights/roster.tsv"
    dst = folder / "menu.tsv"
    details = folder / "shortlist.tsv"
    rows = [r for r in read_rows(roster) if r["arm"] == "broad"]
    require(len(rows) == 64 and len({r["case"] for r in rows}) == 64, "cohort")
    old = {r["case"]: r for r in read_rows(dst)} if check else {}
    output = []
    offers = []
    for r in rows:
        rec, log = propose(root, r, SEED, check)
        if check:
            rec["cpu_ns"] = int(old[r["case"]]["cpu_ns"])
        output.append(rec)
        offers.extend(log)
    table(dst, output, check=check)
    table(details, offers, check=check)
    seal(
        folder / "lock.json",
        [
            Path(__file__).resolve(),
            folder / "plan.json",
            roster,
            dst,
            details,
            *[Path(r["donor"]) for r in output if r["donor"]],
        ],
        check,
    )
    print(
        "sealed",
        digest(folder / "lock.json"),
        "queries",
        len(offers),
        "cpu",
        sum(r["cpu_ns"] for r in output) / 1e9,
        "price",
        sum(r["price"] for r in output),
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), args.check)
