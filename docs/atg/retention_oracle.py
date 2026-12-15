"""Exhaustive qualification of standalone neutral selection and later repair."""

import argparse
import json
import subprocess
from itertools import combinations
from pathlib import Path

from expand_generated import digest, observe, require
from temporal_probes import cases, lineage, mix, table

QUOTED = ("direct", "pair", "triple")
ORDERS = (*QUOTED, "random", "temporal")
SEED = 799403361
CONTROLS = (0, 1, 2, 13, 16, 29, 42, 57, 69, 71)
LIMIT = 100_000_000


class Oracle:
    """Group actual parsed trees by exact support before taking subset minima."""

    def __init__(self, case, lookup):
        catalog, ids = lineage(case)
        self.tokens = {a: (hi, lo) for a, hi, lo in catalog if a is not None}
        self.marks = tuple(range(len(ids)))
        self.lookup = lookup
        self.exact = {}
        for _, support, cost, _ in lookup.values():
            key = tuple(support)
            self.exact[key] = min(cost, self.exact.get(key, cost))
        self.base = self.exact[()]
        self.best = min(self.exact.values())
        self.prices = {(): self.base}
        for size in (1, 2, 3):
            for m in combinations(self.marks, size):
                self.prices[m] = min(
                    self.exact[t]
                    for n in range(size + 1)
                    for t in combinations(m, n)
                    if t in self.exact
                )
        self.panels = {}
        self.hidden = {}

    def cost(self, *marks):
        return self.prices[tuple(sorted(marks))]

    def panel(self, marks, degree):
        ids = tuple(marks)
        if (ids, degree) in self.panels:
            return self.panels[ids, degree]
        rights = {}
        for a in ids:
            hi, lo = self.tokens[a]
            forced = self.exact.get((a,))
            pairs = {}
            triples = {}
            if forced == self.base:
                other = [b for b in ids if b != a]
                for b in other:
                    gain = self.cost(b) - self.cost(a, b)
                    if gain > 0:
                        pairs[b] = gain
                if degree == 3:
                    for b, c in combinations(other, 2):
                        if b in pairs or c in pairs:
                            continue
                        gain = self.cost(b, c) - self.cost(a, b, c)
                        if gain > 0:
                            triples[b, c] = gain
            partner = other_id = None
            if triples:
                partner, other_id = max(triples, key=triples.get)
                if ids == self.marks:
                    self.hidden[a] = min(
                        self.cost(a, b, c)
                        for (b, c), gain in triples.items()
                        if gain == triples[partner, other_id]
                    )
            elif pairs:
                partner = max(pairs, key=pairs.get)
            rights[a] = {
                "mark": a,
                "hi": hi,
                "lo": lo,
                "cost": forced,
                "single": self.cost(a),
                "partner": partner,
                "other": other_id,
                "pair_best": max(pairs.values(), default=0),
                "pair_sum": sum(pairs.values()),
                "pair_count": len(pairs),
                "triple_best": max(triples.values(), default=0),
                "triple_sum": sum(triples.values()),
                "triple_count": len(triples),
            }
        relations = [
            [a, b, self.cost(a), self.cost(b), self.cost(a, b)]
            for a, b in combinations(ids, 2)
        ]
        self.panels[ids, degree] = rights, relations
        return rights, relations

    def priority(self, a, seed):
        hi, lo = self.tokens[a]
        return mix(lo ^ mix(hi ^ seed))

    def ranking(self, rights, order):
        def key(a):
            k = []
            if order == "temporal":
                k.append(-self.features(rights[a], rights)[1])
            if order == "random":
                k.append(self.priority(a, SEED ^ 0x9E3779B97F4A7C15))
            if order in ("triple", "total", "temporal"):
                k.extend([-rights[a]["triple_best"], -rights[a]["triple_sum"]])
            if order == "total":
                k.append(self.hidden.get(a, self.base))
            if order in ("pair", "triple", "total", "temporal"):
                k.extend([-rights[a]["pair_best"], -rights[a]["pair_sum"]])
            return (*k, a)

        return sorted((a for a, r in rights.items() if r["cost"] == self.base), key=key)

    def features(self, r, ids):
        # Stateless standalone run. There is no prior generation. Every
        # other observed endpoint in this panel is therefore newly seen.
        a = r["mark"]
        effects = [
            self.cost(a) + self.cost(b) - self.base - self.cost(a, b)
            for b in ids
            if a != b
        ]
        pos = [d for d in effects if d > 0]
        neg = [-d for d in effects if d < 0]
        f = [self.base - self.cost(a)]
        f.extend(
            r[k]
            for k in (
                "pair_sum",
                "pair_best",
                "pair_count",
                "triple_sum",
                "triple_best",
                "triple_count",
            )
        )
        f.extend(
            [
                10_000_000 if r["cost"] is None else max(0, r["cost"] - self.base),
                sum(pos),
                sum(neg),
                max(pos, default=0),
                max(neg, default=0),
                0,
                0,
                0,
                len(effects),
            ]
        )
        f.extend([0] * 12)

        def mean(v, d):
            x = abs(1024 * v) // d if d else 0
            return -x if v < 0 else x

        score = (
            1024 * (f[0] + f[2] + f[5])
            + mean(f[1], f[3])
            + mean(f[4], f[6])
            + mean(f[8] - f[9], f[15])
        )
        return f, score

    def verify_prices(self, x, order, degree, limit):
        require(
            x["version"] == 1
            and x["baseline"] == self.base
            and x["degree"] == degree
            and x["marks"] == len(self.marks)
            and x["order"] == order,
            x,
        )
        ids = [r["mark"] for r in x["rights"]]
        require(
            ids == sorted(set(ids))
            and set(ids) <= set(self.marks)
            and len(ids) == min(limit, len(self.marks)),
            ids,
        )
        sampled = sorted(self.marks, key=lambda a: (self.priority(a, SEED), a))[:limit]
        require(
            ids == sorted(sampled)
            and x["panel"] == len(ids)
            and x["scope"] == "advisory"
            and x["unmarked"] == self.base,
            (ids, sampled),
        )
        rights, pairs = self.panel(ids, degree)
        for r in x["rights"]:
            expected = rights[r["mark"]]
            require(all(r[k] == v for k, v in expected.items()), (r, expected))
            features, score = self.features(expected, ids)
            require(
                r["features"] == features
                and r["temporal"] == str(score)
                and r["value"] == "0",
                (r, features, score),
            )
        require(sorted(x["pairs"]) == pairs, x["pairs"])
        ranking = self.ranking(rights, order)
        require(x["eligible"] == len(ranking), x)
        return ranking


def reference(key, oracle):
    rights, _ = oracle.panel(oracle.marks, 3)
    for a, r in rights.items():
        ranks = {}
        for order in QUOTED:
            rank = oracle.ranking(rights, order)
            ranks[order] = rank.index(a) if a in rank else ""
        yield dict(case=key, baseline=oracle.base, best=oracle.best, **r, **ranks)


def prepare(out):
    out.mkdir(exist_ok=True)
    records = []
    for key, case, _, lookup in cases():
        records.extend(reference(key, Oracle(case, lookup)))
    table(out / "exact.tsv", records, False)
    print(len(records), "singleton prices", flush=True)


def execute(binary, files, dest, options, *, exchange=False):
    if binary:
        args = [
            binary,
            "joint",
            "--root-exchange" if exchange else "--root-repair",
            "--source",
            files[0],
            "--out",
            dest,
            "--memory-mib",
            "1024",
            "--seconds",
            "30",
            *options,
        ]
        for donor in files[1:]:
            args.extend(["--donor", donor])
        process = subprocess.run(
            args,
            check=False,
            cwd=dest.parent,
            capture_output=True,
            timeout=45,
            stdin=subprocess.DEVNULL,
        )
        require(
            process.returncode in (0, 3),
            (args, process.returncode, process.stderr[:500]),
        )
    result = json.loads((dest / "RESULT.json").read_bytes())
    if binary:
        require(process.returncode == (0 if result["verified"] else 3), dest)
    return result


def activation(binary, files, dest, oracle, case, old_mark=None):
    """Cold later offer on the same donors plus at most one neutral singleton."""
    result = execute(binary, files, dest, ["--root-expand", "3"])
    require(result["verified"] and result["scope"] == "witness_only", dest)
    require(
        result["marks"] == len(oracle.marks) - (old_mark is not None)
        and result["baseline"] == oracle.base,
        dest,
    )
    witness = observe(dest / "witness.pb", oracle.lookup, case)
    require(witness[2:] == (result["total"], result["ua"]), dest)
    return result["total"], result["work"], old_mark in witness[1]


def inspect(
    binary, files, dest, oracle, case, order, *, rank=None, degree=3, limit=128
):
    options = [
        "--retain",
        "1",
        "--retain-order",
        order,
        "--retain-panel",
        str(limit),
        "--retain-work",
        str(LIMIT),
        "--retain-degree",
        str(degree),
    ]
    if rank is not None:
        options.extend(["--retain-plan", str(rank)])
    result = execute(binary, files, dest, options)
    x = json.loads((dest / "trace.json").read_bytes())
    shared = x.keys() - {
        "version",
        "scope",
        "epoch",
        "generation",
        "id",
        "rights",
        "pairs",
    }
    require(
        all(x[k] == result[k] for k in shared) and result["settings"]["seed"] == SEED,
        dest,
    )
    allowed = oracle.verify_prices(x, order, degree, limit)
    ix = 0 if rank is None else rank
    require(result["work"] <= LIMIT, dest)
    if ix >= len(allowed):
        require(
            x["skipped"]
            and x["forced_cost"] is None
            and not result["verified"]
            and result["stop"] == ("rank_unavailable" if allowed else "no_neutral")
            and x["mark"] is None
            and x["rank"] is None
            and not (dest / "witness.pb").exists(),
            (dest, result),
        )
    else:
        require(
            not x["skipped"]
            and x["forced_cost"] == oracle.base
            and x["rank"] == ix
            and x["mark"] == allowed[ix]
            and (x["hi"], x["lo"]) == oracle.tokens[allowed[ix]],
            (dest, allowed, x["rank"], x["mark"]),
        )
        w = observe(dest / "witness.pb", oracle.lookup, case)
        require(
            w[1] == (allowed[ix],)
            and w[2] == oracle.base
            and w[2:] == (result["total"], result["ua"])
            and result["verified"]
            and result["scope"] == "witness_only",
            dest,
        )
    return {
        "mark": x["mark"],
        "eligible": len(allowed),
        "work": result["work"],
        "status": result["stop"],
        "panel": len(x["rights"]),
        "degree": degree,
        "pairs": len(x["pairs"]),
    }


def check_case(binary, key, oracle, case, folder, files):
    """Check all eligible ranks, including those omitted by each top-one order."""
    rights, _ = oracle.panel(oracle.marks, 3)
    rank = oracle.ranking(rights, "triple")
    results = {}

    def call(tag, order, paths=files, **kw):
        results[tag] = inspect(binary, paths, folder / tag, oracle, case, order, **kw)

    for order in ORDERS:
        call(order, order)
    call("degree2", "triple", degree=2)
    require(results["degree2"]["mark"] == results["pair"]["mark"], key)
    for i in range(1, len(rank)):
        call(f"rank-{i}", "triple", rank=i)
    if case["id"] in CONTROLS:
        call("alias", "triple", [*files[::-1], files[0]])
        call("small", "triple", limit=7)
        require(results["alias"]["mark"] == results["triple"]["mark"], key)
        if rank:
            call("outside", "triple", rank=len(rank))
    start, base_work, _ = activation(binary, files, folder / "fresh", oracle, case)
    # Same donor grammar with all adjacencies allowed. Small cases can favor
    # the unconstrained chart over pricing every tied singleton separately.
    exchange = execute(binary, files, folder / "exchange", [], exchange=True)
    require(exchange["verified"] and exchange["scope"] == "witness_only", key)
    best = observe(folder / "exchange" / "witness.pb", oracle.lookup, case)
    require(
        best[2:] == (exchange["total"], exchange["ua"]) and best[2] == oracle.best, key
    )
    releases = []
    after = {None: start}
    work = {None: base_work}
    actual = {None: False}
    for i, a in enumerate(rank):
        tag = "triple" if i == 0 else f"rank-{i}"
        path = folder / tag / "witness.pb"
        # Each unique mark becomes historical in a separate fresh process.
        # Check that every top-one order produced the same physical fixture.
        for mode in (*ORDERS, "degree2"):
            if results[mode]["mark"] == a:
                require(
                    digest(path) == digest(folder / mode / "witness.pb"), (key, mode, a)
                )
        after[a], work[a], actual[a] = activation(
            binary, [*files, path], folder / f"active-{a}", oracle, case, a
        )
        releases.append(
            dict(
                case=key,
                mark=a,
                rank=i,
                work=work[a],
                start=start,
                total=after[a],
                used=int(actual[a]),
                best_hidden=oracle.hidden.get(a, ""),
                **{
                    f"{o}_rank": oracle.ranking(rights, o).index(a)
                    for o in (*ORDERS, "total")
                },
            )
        )
    common = {
        "case": key,
        "baseline": oracle.base,
        "fresh": start,
        "fresh_work": base_work,
        "exchange_work": exchange["work"],
        "best": oracle.best,
        "best_active": min(after.values()),
        "eligible": len(rank),
    }
    modes = []
    for o in (*ORDERS, "total"):
        ids = oracle.ranking(rights, o)
        pick = ids[0] if ids else None
        top2, top3, top4 = [
            min([start] + [after[a] for a in ids[:k]]) for k in (2, 3, 4)
        ]
        chosen = rights.get(pick, {})
        modes.append(
            dict(
                **common,
                order=o,
                mark=pick,
                retained=after[pick],
                select_work=results[o]["work"] if o in ORDERS else "",
                follow_work=work[pick],
                used=int(actual[pick]),
                top2=top2,
                top3=top3,
                top4=top4,
                **{
                    k: chosen.get(k, 0)
                    for k in ("pair_count", "pair_sum", "triple_count", "triple_sum")
                },
            )
        )
    tests = [dict(case=key, tag=tag, **row) for tag, row in results.items()]
    return tests, releases, modes


def summarize(modes):
    for group in ("prior", "stress", "asym", ""):
        for o in (*ORDERS, "total"):
            rows = [r for r in modes if r["case"].startswith(group) and r["order"] == o]
            fields = (
                "fresh",
                "fresh_work",
                "exchange_work",
                "retained",
                "select_work",
                "follow_work",
                "pair_count",
                "pair_sum",
                "triple_count",
                "triple_sum",
                "best",
                "best_active",
            )
            sums = {
                k: sum(r[k] for r in rows) if k != "select_work" or o != "total" else ""
                for k in fields
            }
            gains = {
                f"wins_{key}": sum(r[key] < r["fresh"] for r in rows)
                for key in ("retained", "top2", "top3", "top4", "best_active")
            }
            yield dict(
                group=group or "all",
                order=o,
                n=len(rows),
                eligible=sum(r["eligible"] > 0 for r in rows),
                **sums,
                **gains,
                losses=sum(r["retained"] > r["fresh"] for r in rows),
                used=sum(r["used"] for r in rows),
                gains_using=sum(r["used"] and r["retained"] < r["fresh"] for r in rows),
            )


def run(out, binary):
    check = not binary
    dest = out / "native"
    if check:
        plan = json.loads((dest / "plan.json").read_text())
    else:
        dest.mkdir()
        plan = {
            "driver": digest(Path(__file__)),
            "binary": digest(binary),
            "table": digest(out / "exact.tsv"),
            "orders": ORDERS,
            "controls": CONTROLS,
            "retain_work": LIMIT,
        }
        (dest / "plan.json").write_text(json.dumps(plan, indent=2) + "\n")
    require(digest(out / "exact.tsv") == plan["table"], "oracle table changed")
    tests, releases, modes, records = [], [], [], []
    for i, (key, case, files, lookup) in enumerate(cases(), 1):
        folder = dest / key
        if not check:
            folder.mkdir()
        oracle = Oracle(case, lookup)
        records.extend(reference(key, oracle))
        a, b, c = check_case(binary, key, oracle, case, folder, files)
        tests.extend(a)
        releases.extend(b)
        modes.extend(c)
        if i % 48 == 0:
            print(
                i,
                "cases",
                len(tests),
                "selection and",
                len(releases) + 2 * i,
                "repair calls checked",
                flush=True,
            )
    require(len(modes) == 288 * (len(ORDERS) + 1) and len(releases) == 1235, len(modes))
    if binary:
        require(digest(binary) == plan["binary"], "binary changed")
    table(out / "exact.tsv", records, True)
    for name, rows in (
        ("calls", tests),
        ("activation", releases),
        ("choices", modes),
        ("summary", list(summarize(modes))),
    ):
        table(dest / f"{name}.tsv", rows, check)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("out", type=Path)
    opt = parser.add_mutually_exclusive_group()
    opt.add_argument("--binary", type=Path)
    opt.add_argument("--check", action="store_true")
    args = parser.parse_args()
    out = args.out.resolve()
    if args.check or args.binary:
        run(out, args.binary.resolve() if args.binary else None)
    else:
        prepare(out)


if __name__ == "__main__":
    main()
