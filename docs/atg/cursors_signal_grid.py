"""Price and compare positional transfers on fixed historical source grammars."""

import argparse
import gc
from concurrent.futures import ProcessPoolExecutor
from hashlib import sha256
from pathlib import Path
from random import Random
from time import process_time_ns

from cursors_signal import BASE, Forest, catalogue, cuts, gains, require
from frontier_actions import table
from survive_predict import read_rows

CAP = 128
RULES = ("prefix", "near", "assigned", "cuts", "distinct-near", "distinct-assigned")
METHODS = (
    "fixed4",
    "random4",
    "direct2",
    "direct4",
    "clade2",
    "clade4",
    "exact2",
    "all",
)


def position_order(vals):
    return sorted(range(len(vals)), key=lambda j: (-vals[j], j))


class Scan:
    def __init__(self, g):
        self.g = g
        self.base = list(g.positions(g.witness))
        self.base_by_clade = {g.tax[u]: d for a, b, c, d, _, u in self.base}
        self.visits = {}
        self.prices = {}
        self.profile(g.witness)
        self.fixed = position_order(self.visits[g.witness]["exact"])[:4]
        self.random = Random(788039).sample(range(len(self.base) * 2), 4)
        self.starts = {v for v in self.visits[g.witness]["strict"].values()}

    def profile(self, t):
        if t in self.visits:
            return self.visits[t]
        g = self.g
        cost = g.score(t)
        exact = []
        direct = []
        clade = []
        strict = {}
        for i, rec in enumerate(g.positions(t)):
            a, b, c, out, _, u = rec
            pm = g.msg(a), g.msg(b), g.msg(c)
            previous = self.base[i][3]
            reused = self.base_by_clade.get(g.tax[u], previous)
            xy = gains(*pm, out)
            exact.extend(xy)
            direct.extend(xy if previous == out else gains(*pm, previous))
            clade.extend(xy if reused == out else gains(*pm, reused))
            for side, gain in enumerate(xy):
                if cost - gain >= g.start:
                    continue
                q = g.swap(rec, side)
                require(g.score(q) == cost - gain, "local exchange price")
                strict[2 * i + side] = q
        require(len(exact) == 2 * (g.n - 2), "inventory")
        result = {"exact": exact, "direct": direct, "clade": clade, "strict": strict}
        if t != g.witness:
            for field in ("exact", "direct", "clade"):
                result[field + "4"] = position_order(result[field])[:4]
        self.visits[t] = result
        return result

    def choose(self, t, rule):
        if t == self.g.witness or rule == "all":
            return range(2 * len(self.base))
        if rule == "fixed4":
            return self.fixed
        if rule == "random4":
            return self.random
        return sorted(self.visits[t][rule[:-1] + "4"][: int(rule[-1])])

    def evaluate(self, ordered, method):
        g = self.g
        best = (g.start, g.start, 0, -1)
        child = g.witness
        seen = set()
        count = 0
        reverse = set()
        for i, t in enumerate(ordered):
            price = g.score(t)
            if price < best[0]:
                best = (price, price, i, -1)
                child = t
            active = self.choose(t, method)
            count += len(active)
            data = self.visits[t]
            for j in active:
                if j not in data["strict"]:
                    continue
                q = data["strict"][j]
                seen.add(q)
                if self.visits[g.witness]["exact"][j] <= 0:
                    reverse.add(q)
                record = (price - data["exact"][j], price, i, j)
                if record < best:
                    best = record
                    child = q
        return {
            "method": method,
            "best": best[0],
            "parent": best[1],
            "rank": best[2],
            "position": best[3],
            "moves": count,
            "improving": len(seen),
            "novel": len(seen - self.starts),
            "reversals": len(reverse - self.starts),
            "source": ordered[best[2]],
            "winner": child,
        }


def proposals(g, rule, fan, cap=CAP):
    if rule == "cuts":
        return cuts(g, cap)
    return catalogue(g, rule.split("-")[-1], cap, fan, rule.startswith("distinct"))


def eligible(g, arrivals, slack):
    return list(
        dict.fromkeys(
            [g.witness] + [t for _, _, t in arrivals if g.score(t) <= g.start + slack]
        )
    )


def worker(args):
    root, case, fan, check = args
    origin = root.parent / BASE / "integrated"
    baseline = next(
        r
        for r in read_rows(origin / "limits.tsv")
        if r["case"] == case and r["mode"] == "refine" and r["limit"] == "128"
    )
    g = Forest(origin / case / "run/grammar-000002", fan)
    if not fan:
        require(g.start == int(baseline["start"]), "initial price")
    runner = Scan(g)
    out = []
    metadata = []
    charges = []
    for rule in RULES:
        if fan and rule not in ("distinct-near", "distinct-assigned", "prefix"):
            continue
        started = process_time_ns()
        before = len(g.children)
        raw = proposals(g, rule, fan)
        unique = list(dict.fromkeys([g.witness] + [p[2] for p in raw]))
        for t in unique:
            g.score(t)
        charged = process_time_ns() - started
        charges.append(
            {"case": case, "fan": int(fan), "rule": rule, "prepare_ns": charged}
        )
        metadata.append(
            {
                "case": case,
                "fan": int(fan),
                "rule": rule,
                "scanned": len(raw),
                "unique": len(unique),
                "assigned": min(c for c, _, _ in raw),
                "nearest": min(d for _, d, _ in raw),
                "parents": min(g.score(t) for t in unique),
                "constructed": len(g.children) - before,
            }
        )
        for slack in (2, 4):
            trees = eligible(g, raw, slack)
            for t in trees:
                runner.profile(t)
            for mode in METHODS:
                record = runner.evaluate(trees, mode)
                record["winner"] = sha256(
                    repr(g.display(record["winner"])).encode()
                ).hexdigest()
                record["source"] = sha256(
                    repr(g.display(record["source"])).encode()
                ).hexdigest()
                out.append(
                    dict(
                        case=case,
                        fan=int(fan),
                        rule=rule,
                        slack=slack,
                        literal=g.literal,
                        start=g.start,
                        scanned=len(raw),
                        unique=len(unique),
                        eligible=len(trees),
                        **record,
                    )
                )
                if not fan and rule == "prefix" and slack == 2 and mode == "fixed4":
                    for field in (
                        "scanned",
                        "unique",
                        "eligible",
                        "best",
                        "position",
                        "moves",
                        "novel",
                        "improving",
                    ):
                        actual = out[-1][field]
                        if field == "position" and actual == -1:
                            actual = (1 << 64) - 1
                        require(
                            actual == int(baseline[field]),
                            (case, field, actual, baseline[field]),
                        )
        print(
            case,
            fan,
            rule,
            len(trees),
            *[r["best"] for r in out[-len(METHODS) :]],
            flush=True,
        )
    tag = case + ("-fan" if fan else "")
    base = root / "signal"
    for label, rows in [("grid", out), ("parents", metadata), ("cost", charges)]:
        path = base / f"{tag}-{label}.tsv"
        if label == "cost" and (path.exists() or check):
            continue
        table(path, rows, check=check or path.exists())
    del runner, g
    gc.collect()
    return out, metadata


def run(root, check, jobs):
    tasks = [
        (root, f"d{i}", fan, check)
        for fan in (False, True)
        for i in [10, 6, 7, 9, 1, 3, 4, 8, 2, 5]
    ]
    with ProcessPoolExecutor(jobs) as pool:
        data = list(pool.map(worker, tasks))
    for k, label in enumerate(("grid", "parents")):
        path = root / "signal" / f"{label}.tsv"
        table(path, [r for x in data for r in x[k]], check=check or path.exists())


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    cli.add_argument("--jobs", type=int, default=2)
    args = cli.parse_args()
    run(args.archive.resolve(), args.check, args.jobs)
