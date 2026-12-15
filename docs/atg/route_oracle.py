"""Reconstruct every small uphill matrix and check actual native proposals."""

import argparse
import csv
import gzip
import json
from concurrent.futures import ThreadPoolExecutor
from fractions import Fraction
from itertools import combinations, groupby, product
from pathlib import Path
from random import Random

from expand_generated import (
    digest,
    load_fixture,
    observe,
    ordered,
    partition,
    prices,
    require,
    score_tree,
)
from retention_oracle import SEED, Oracle, execute
from temporal_probes import cases, lineage, mix, table

METHODS = ("sum", "dedup", "greedy", "residual", "shuffle")
LIMIT = 100_000_000
FIXTURE_SEED = 714508521
PATTERNS = ("copies", "dense", "shadow", "sparse")
COUNT = 24


def matrix(seed, mode):
    """Fixed motifs plus a sparse control. Rows and columns will be relabeled."""
    if mode == "copies":
        data = [[2] * 4] * 3 + [[7, 0, 0, 0], [3, 0, 3, 0], [0, 2, 0, 2]]
    elif mode == "dense":
        data = [
            [4, 2, 2, 2],
            [2, 4, 2, 2],
            [2, 2, 4, 2],
            [0, 0, 0, 9],
            [2, 2, 3, 2],
            [2, 0, 3, 1],
        ]
    elif mode == "shadow":
        data = [
            [7] * 4,
            [7, 7, 0, 0],
            [7, 0, 7, 0],
            [8, 0, 0, 0],
            [1] * 4,
            [0, 2, 0, 2],
        ]
    else:
        data = []
        for _ in range(6):
            row = [seed.choice((0, 0, 0, 1, 2, 3, 4, 5)) for _ in range(4)]
            if not any(row):
                row[seed.randrange(4)] = 1
            data.append(row)
    seed.shuffle(data)
    cols = seed.sample(range(4), 4)
    return [[row[j] for j in cols] for row in data]


def fixture(i):
    rng = Random(FIXTURE_SEED + i)
    kind = PATTERNS[i % 4]
    target = matrix(rng, kind)
    names = [f"n{j:02}" for j in range(22)]
    rng.shuffle(names)
    triples = [names[j : j + 3] for j in range(0, 15, 3)]
    u, v, w, z, a, b, c = names[15:]
    choices = []
    for x, y, t in triples:
        choices.append(rng.sample([((x, y), t), ((x, t), y), ((y, t), x)], 3))
    trees = []
    for j, (g, h, l) in enumerate(((a, b, c), (b, c, a), (a, c, b))):
        kids = [row[j] for row in choices] + [(u, v), w, z, (g, h), l]
        rng.shuffle(kids)
        trees.append(tuple(kids))
    # A position is one change cheaper iff every listed resolution occurs.
    # Each such resolution changes its slot from an alternate vote to a tie.
    # The neutral cherry and fixed slots give an initial vote lead of k-1.
    columns = []

    def reward(slots, weight):
        alternate = {u}
        fixed = [(w,), (z,)] + [t for j, t in enumerate(triples) if j not in slots]
        for group in rng.sample(fixed, 4 if len(slots) == 1 else 3):
            alternate.update(group)
        for j, option in slots.items():
            alternate.update(choices[j][option][0])
        columns.extend([alternate] * weight)

    # First three slots lose one change for departing from their original
    # resolution. A cell of size d refunds that change and saves d more.
    for slot in range(3):
        reward({slot: 0}, 1)
    for r, row in enumerate(target):
        for j, gain in enumerate(row):
            if gain:
                reward({r // 2: 1 + r % 2, 3: 1 + j // 2, 4: 1 + j % 2}, gain + 1)
    columns.extend([{a, b}] * (len(columns) + 2))
    rng.shuffle(columns)
    states = [rng.sample("ACGT", 2) for _ in columns]
    case = {
        "id": i,
        "mode": kind,
        "trees": trees,
        "target": target,
        "leaves": {
            n: "".join(
                pair[n in col] for pair, col in zip(states, columns, strict=True)
            )
            for n in names
        },
        "reference": "".join(p[0] for p in states),
    }
    # Bind the intended matrix to the actual sorted physical contact IDs.
    _, ids = lineage(case)
    p = partition(ordered(trees[0]))
    case["keys"] = [
        [
            ids.index((p, p.index(tuple(sorted(names))), partition(ordered(t))))
            for t in options[1:]
        ]
        for names, options in zip(triples, choices, strict=True)
    ]
    return case


def build(out):
    out.mkdir(exist_ok=True)
    (out / "positive").mkdir()
    registry = {f"control-{i:03}": fixture(i) for i in range(COUNT)}
    (out / "fixtures.json").write_text(json.dumps(registry, sort_keys=True) + "\n")
    pinned = []
    for key, c in registry.items():
        d = out / "positive" / key
        d.mkdir()
        ref = c["reference"].encode()
        leaves = {n: s.encode() for n, s in c["leaves"].items()}
        inputs = [
            load_fixture(d / f"{i}.pb", ref, leaves, [t])
            for i, t in enumerate(c["trees"])
        ]
        lookup = prices(c["trees"], leaves, ref)
        require(len(lookup) == 729, key)
        for t, (_, _, score, ua) in list(lookup.items())[::131]:
            require(score_tree(t, leaves, ref) == (score, ua), key)
        target = d / "prices.gz"
        target.write_bytes(
            gzip.compress(json.dumps(list(lookup.items())).encode(), mtime=0)
        )
        pinned.append(
            {
                "key": key,
                "sources": ",".join(map(digest, inputs)),
                "prices": digest(target),
            }
        )
    table(out / "inputs.tsv", pinned, False)


def panels(out):
    yield from cases()
    with (out / "inputs.tsv").open() as f:
        ids = {r["key"]: r for r in csv.DictReader(f, delimiter="\t")}
    for key, c in json.loads((out / "fixtures.json").read_bytes()).items():
        d = out / "positive" / key
        files = [d / f"{j}.pb" for j in range(3)]
        data = d / "prices.gz"
        require(
            ids[key]["sources"] == ",".join(map(digest, files))
            and ids[key]["prices"] == digest(data),
            key,
        )
        lookup = {
            ordered(t): p for t, p in json.loads(gzip.decompress(data.read_bytes()))
        }
        yield key, c, files, lookup


def oriented(o, panel, debit=1):
    """Filter by exact use, then minimize over every proper subset."""
    eligible = [
        a for a in panel if o.base < o.exact.get((a,), o.base) <= o.base + debit
    ]
    rows = {}
    for a in eligible:
        row = {}
        others = [m for m in panel if m != a]
        for k in (1, 2):
            for col in combinations(others, k):
                marks = tuple(sorted((a, *col)))
                if marks not in o.exact:
                    continue
                if k == 2 and any(o.cost(a, b) < o.cost(b) for b in col):
                    continue
                gain = o.cost(*col) - o.exact[marks]
                if gain > 0:
                    require(
                        all(
                            o.exact[marks] < o.cost(*s)
                            for j in range(1, len(marks))
                            for s in combinations(marks, j)
                        ),
                        marks,
                    )
                    row[col] = gain
        if row:
            rows[a] = row
    return eligible, rows


def known(case, o, eligible, rows):
    if "target" not in case:
        return
    anchors = [a for slot in case["keys"][:3] for a in slot]
    cols = [tuple(sorted(c)) for c in product(*case["keys"][3:])]
    target = {
        a: {c: x for c, x in zip(cols, r, strict=True) if x}
        for a, r in zip(anchors, case["target"], strict=True)
    }
    require(
        set(anchors) == set(eligible) and rows == target,
        (case["id"], eligible, rows, target),
    )
    require(min(v for k, v in o.exact.items() if len(k) <= 2) == o.base, case["id"])


def shuffle(rows, columns, seed):
    """Permute active partner labels within each arity using native PRNG."""
    result = {}
    for a, row in rows.items():
        state = seed ^ a
        mapping = {}
        for size in (1, 2):
            cols = sorted((c for c in columns if len(c) == size), key=lambda c: c[::-1])
            perm = list(cols)
            for i in range(len(cols) - 1, 0, -1):
                state = (state + 0x9E3779B97F4A7C15) & ((1 << 64) - 1)
                j = mix(state) % (i + 1)
                perm[i], perm[j] = perm[j], perm[i]
            mapping.update(zip(cols, perm, strict=True))
        result[a] = {mapping[k] for k in row}
    return result


def dot(x, y):
    return sum(a * b for a, b in zip(x, y, strict=True))


def select(rows, order, trials, seed):
    """Use rational orthogonal projection independently of the native pivot code."""
    columns = sorted({c for r in rows.values() for c in r})
    proxy = (
        shuffle(rows, columns, seed)
        if order == "shuffle"
        else {a: set(r) for a, r in rows.items()}
    )
    chosen = []
    covered = set()
    basis = []
    for _ in range(trials):
        priority = {}
        vectors = {}
        for a, row in rows.items():
            if a in chosen:
                continue
            if order == "dedup" and any(rows[b] == row for b in chosen):
                continue
            if order == "residual":
                v = [Fraction(row.get(c, 0)) for c in columns]
                for u in basis:
                    ratio = dot(v, u) / dot(u, u)
                    v = [x - ratio * y for x, y in zip(v, u, strict=True)]
                vectors[a] = v
                value = dot(v, v)
            elif order in ("greedy", "shuffle"):
                value = len(proxy[a] - covered)
            else:
                value = sum(row.values())
            if value:
                priority[a] = value
        if not priority:
            break
        best = min(priority, key=lambda a: (-priority[a], a))
        chosen.append(best)
        covered.update(proxy[best])
        if order == "residual":
            basis.append(vectors[best])
    return chosen


def forecast(o, ids, order, trials=3, debit=1, seed=SEED):
    eligible, rows = oriented(o, ids, debit)
    chosen = list(rows) if order == "best" else select(rows, order, trials, seed)
    options = {}
    for a in chosen:
        for col, gain in rows[a].items():
            m = tuple(sorted((a, *col)))
            options[o.exact[m], len(m), m, a] = o.exact[a,] - o.base, gain
    if options:
        cost, _, m, a = min(options)
        paid, gain = options[min(options)]
        if order == "best":
            chosen = [a]
    else:
        cost, a, paid, gain = None, None, None, None
        m = ()
    contexts = [c for row in rows.values() for c in row]
    return {
        "order": order,
        "eligible": len(eligible),
        "active": len(rows),
        "pairs": sum(len(c) == 1 for c in contexts),
        "triples": sum(len(c) == 2 for c in contexts),
        "contexts": len(set(contexts)),
        "covered": len({c for a in chosen for c in rows[a]}),
        "anchors": chosen,
        "masses": [sum(rows[a].values()) for a in chosen],
        "selected": bool(chosen),
        "anchor": a,
        "debit": paid,
        "gain": gain,
        "cost": cost,
        "marks": list(m),
        "fallback": False,
    }


def reference(key, c, o):
    eligible, rows = oriented(o, o.marks)
    known(c, o, eligible, rows)
    acts = min((o.cost(a, *s) for a, row in rows.items() for s in row), default=o.base)
    return {
        "case": key,
        "group": key.split("-")[0],
        "model": c["mode"],
        "trees": len(o.lookup),
        "marks": len(o.marks),
        "base": o.base,
        "best": o.best,
        "through3": min(s for m, s in o.exact.items() if len(m) <= 3),
        "eligible": len(eligible),
        "active": len(rows),
        "classes": len({frozenset(r.items()) for r in rows.values()}),
        "pairs": sum(len(s) == 1 for r in rows.values() for s in r),
        "triples": sum(len(s) == 2 for r in rows.values() for s in r),
        "contexts": len({s for r in rows.values() for s in r}),
        "optimum": acts,
    }


def prepare(out):
    build(out)
    records = []
    for key, c, _, lookup in panels(out):
        records.append(reference(key, c, Oracle(c, lookup)))
    table(out / "exact.tsv", records, False)


def pilot(case, o, limit):
    """Enumerate strict supports of size at most two at each original root."""
    per_root = {}
    for root, marks, s, _ in o.lookup.values():
        if len(marks) <= 2:
            local = per_root.setdefault(root, {})
            mask = tuple(marks)
            local[mask] = min(s, local.get(mask, s))
    supports = {}
    strict_pairs = set()
    for local in per_root.values():
        for marks, s in local.items():
            if not marks:
                continue
            before = min(
                [local[()]]
                + [local[a,] for a in marks if (a,) in local and len(marks) > 1]
            )
            if s >= before:
                continue
            strict = s < (min(o.cost(a) for a in marks) if len(marks) > 1 else o.base)
            flat = any(o.cost(a) == o.base for a in marks)
            tier = (0 if strict else 1) if flat else 2
            base = local[()]
            if strict:
                if len(marks) == 2:
                    strict_pairs.add(marks)
                base = o.base
                before = (
                    min((o.cost(a) for a in marks), default=base)
                    if len(marks) > 1
                    else base
                )
            priority = (
                tier,
                base,
                s - before,
                s,
                marks[0],
                marks[-1] if len(marks) == 2 else len(o.marks),
            )
            supports[marks] = min(priority, supports.get(marks, priority))
    ordered_supports = sorted(supports, key=supports.get)
    slots = [x[:2] for x in lineage(case)[1]]
    selected = []
    used = set()
    for _, chunk in groupby(ordered_supports, key=lambda s: supports[s][:2]):
        group = list(chunk)
        for allow_repeat in (False, True):
            for marks in group:
                need = [a for a in marks if a not in selected]
                if not allow_repeat and any(slots[a] in used for a in need):
                    continue
                if len(selected) + len(need) <= limit:
                    selected.extend(need)
                    used.update(slots[a] for a in need)
    return selected, len(strict_pairs)


def validate_panel(case, o, t, limit, seed, source, explicit):
    require(
        t["scope"] == "advisory"
        and t["version"] == 1
        and t["degree"] == 3
        and t["baseline"] == o.base
        and t["marks"] == len(o.marks),
        t,
    )
    seeds, pairs = [], 0
    if explicit:
        ids = tuple(sorted(explicit))
    else:
        if source == "supports" and len(o.marks) > limit:
            seeds, pairs = pilot(case, o, limit)
        remainder = sorted(
            (a for a in o.marks if a not in seeds),
            key=lambda a: (o.priority(a, seed), a),
        )
        ids = tuple(sorted((seeds + remainder)[:limit]))
    require(
        t["seed_ids"] == seeds and t["seed_pairs"] == pairs,
        (t["seed_ids"], seeds, t["seed_pairs"], pairs),
    )
    require(
        tuple(r["mark"] for r in t["rights"]) == ids and t["panel"] == len(ids), ids
    )
    rights, relations = o.panel(ids, 3)
    for r in t["rights"]:
        expected = rights[r["mark"]]
        require(all(r[k] == v for k, v in expected.items()), (r, expected))
    require(sorted(t["pairs"]) == relations, "optional pair disagreement")
    return ids


def verify_case(binary, dest, key, case, files, o, summary):
    records = []
    if binary:
        dest.mkdir()

    def trial(
        tag,
        order,
        trials=3,
        debit=1,
        limit=32,
        source="supports",
        explicit=None,
        seed=SEED,
    ):
        folder = dest / tag
        args = [
            "--uphill",
            str(debit),
            "--uphill-work",
            str(LIMIT),
            "--uphill-order",
            order,
            "--uphill-trials",
            str(trials),
            "--uphill-panel",
            str(limit),
            "--seed",
            str(seed),
        ]
        if explicit:
            args.extend(["--uphill-marks", ",".join(map(str, explicit))])
        elif source != "supports":
            args.extend(["--uphill-source", source])
        report = execute(binary, files, folder, args)
        t = json.loads((folder / "trace.json").read_bytes())
        q = t["uphill"]
        require(
            q == report["uphill"]
            and report["work"] <= LIMIT
            and report["scope"] == "witness_only",
            folder,
        )
        ids = validate_panel(case, o, t, limit, seed, source, explicit)
        expected = forecast(o, ids, order, trials, debit, seed)
        require(
            all(q[k] == v for k, v in expected.items()),
            (key, tag, {k: (q[k], v) for k, v in expected.items() if q[k] != v}),
        )
        require(report["verified"] == q["selected"], folder)
        path = folder / "witness.pb"
        if q["selected"]:
            _, actual, cost, ua = observe(path, o.lookup, case)
            require(
                actual == tuple(q["marks"])
                and q["anchor"] in actual
                and q["cost"] == report["total"] == cost
                and report["ua"] == ua
                and 0 <= q["row"] < report["rows"],
                folder,
            )
            require(
                all(
                    o.cost(*s) > cost
                    for k in range(len(actual))
                    for s in combinations(actual, k)
                ),
                folder,
            )
        else:
            require(
                report["stop"]
                == ("no_joint_gain" if q["eligible"] else "no_uphill_anchor")
                and not path.exists()
                and q["row"] is None
                and report["total"] is None,
                folder,
            )
            cost = o.base
        records.append(
            dict(
                case=key,
                tag=tag,
                work=report["work"],
                total=cost,
                verified=int(report["verified"]),
                seed_work=t["seed_work"],
                seed_pairs=t["seed_pairs"],
                panel=len(ids),
                anchors=",".join(map(str, q["anchors"])),
                marks=",".join(map(str, q["marks"])),
                **{
                    k: q[k]
                    for k in (
                        "eligible",
                        "active",
                        "pairs",
                        "triples",
                        "contexts",
                        "covered",
                        "probe_work",
                        "rank_work",
                        "layout_work",
                        "anchor",
                        "debit",
                        "gain",
                    )
                },
            )
        )
        return q

    for order in METHODS:
        trial(order, order)
    best = trial("best", "best")
    require((best["cost"] if best["selected"] else o.base) == summary["optimum"], key)
    if summary["active"]:
        for order in METHODS:
            trial(f"{order}1", order, trials=1)
        full = trial("sum8", "sum", trials=8)
        require(best["cost"] == full["cost"] and best["marks"] == full["marks"], key)
        picked = trial("explicit", "sum", explicit=best["marks"][::-1], seed=12345)
        require(
            picked["cost"] == best["cost"] and picked["marks"] == best["marks"], key
        )
        subset = [m for m in best["marks"] if m != best["anchor"]]
        other = trial("omit", "best", explicit=subset)
        require(not other["selected"] or other["cost"] > best["cost"], key)
    if summary["group"] == "prior":
        trial("debit2", "best", debit=2)
    if summary["group"] in ("prior", "control"):
        trial("hash7", "best", limit=7, source="hash")
        trial("supports7", "best", limit=7)
    for tag, k in (("repair3", 3), ("repair4", 4), ("wide", 65536), ("exchange", None)):
        folder = dest / tag
        options = ["--root-work", str(LIMIT)]
        if k is not None:
            options.extend(["--root-expand", str(k)])
        report = execute(binary, files, folder, options, exchange=k is None)
        require(
            report["verified"]
            and report["scope"] == "witness_only"
            and report["work"] <= LIMIT,
            folder,
        )
        _, _, score, ua = observe(folder / "witness.pb", o.lookup, case)
        require((report["total"], report["ua"]) == (score, ua), folder)
        require(score == o.best if k is None else o.best <= score <= o.base, folder)
        records.append(
            {
                "case": key,
                "tag": tag,
                "work": report["work"],
                "total": score,
                "verified": 1,
            }
        )
    return records


def summarize(records, truth):
    by_id = {(r["case"], r["tag"]): r["total"] for r in records}
    for group in (
        "prior",
        "stress",
        "asym",
        "control",
        *PATTERNS,
        "earlier",
        "active-prior",
        "all",
    ):
        for tag in dict.fromkeys(r["tag"] for r in records):

            def included(r, group=group, tag=tag):
                x = truth[r["case"]]
                if r["tag"] != tag:
                    return False
                return (
                    group in (x["group"], x["model"], "all")
                    or (group == "earlier" and x["group"] != "control")
                    or (
                        group == "active-prior"
                        and x["group"] == "prior"
                        and x["active"] > 0
                    )
                )

            use = [r for r in records if included(r)]
            if not use:
                continue
            scores = [
                (r["total"], truth[r["case"]], by_id[r["case"], "repair3"]) for r in use
            ]
            keys = (
                "work",
                "verified",
                "seed_work",
                "rank_work",
                "probe_work",
                "layout_work",
                "eligible",
                "active",
                "pairs",
                "triples",
                "contexts",
                "covered",
            )
            stats = {k: sum(r.get(k, 0) for r in use) for k in keys}
            yield dict(
                group=group,
                tag=tag,
                n=len(use),
                **stats,
                total=sum(t for t, x, f in scores),
                improved=sum(t < x["base"] for t, x, f in scores),
                saved=sum(x["base"] - t for t, x, f in scores),
                hits=sum(t == x["optimum"] < x["base"] for t, x, f in scores),
                best3=sum(t == x["through3"] for t, x, f in scores),
                best=sum(t == x["best"] for t, x, f in scores),
                wins=sum(t < f for t, x, f in scores),
                equal=sum(t == f for t, x, f in scores),
                losses=sum(t > f for t, x, f in scores),
                extra=sum(max(f - t, 0) for t, x, f in scores),
            )


def run(out, binary, threads):
    check = not binary
    dest = out / "native"
    names = ("inputs.tsv", "fixtures.json", "exact.tsv")
    if check:
        plan = json.loads((dest / "plan.json").read_text())
    else:
        dest.mkdir()
        plan = {
            "binary": digest(binary),
            "driver": digest(Path(__file__)),
            "inputs": {p: digest(out / p) for p in names},
            "work": LIMIT,
            "seed": SEED,
            "fixture_seed": FIXTURE_SEED,
            "methods": [*METHODS, "best"],
        }
        (dest / "plan.json").write_text(json.dumps(plan, indent=2) + "\n")
    for p in names:
        require(plan["inputs"][p] == digest(out / p), p)

    def grade(entry):
        key, c, files, lookup = entry
        o = Oracle(c, lookup)
        x = reference(key, c, o)
        return x, verify_case(binary, dest / key, key, c, files, o, x)

    records = []
    truth = {}
    # Keep a rolling short queue, releasing each owner's enumerated trees
    # before admitting the next batch.
    with ThreadPoolExecutor(max_workers=threads) as pool:
        pending = []
        for entry in panels(out):
            pending.append(pool.submit(grade, entry))
            if len(pending) > threads:
                x, rows = pending.pop(0).result()
                records.extend(rows)
                truth[x["case"]] = x
                if len(truth) % 32 == 0:
                    print(
                        len(truth),
                        "cases",
                        len(records),
                        "native runs checked",
                        flush=True,
                    )
        for job in pending:
            x, rows = job.result()
            records.extend(rows)
            truth[x["case"]] = x
    require(len(truth) == 288 + COUNT, len(truth))
    if binary:
        require(digest(binary) == plan["binary"], binary)
    table(out / "exact.tsv", list(truth.values()), True)
    table(dest / "calls.tsv", records, check)
    table(dest / "summary.tsv", list(summarize(records, truth)), check)
    print(len(truth), "cases", len(records), "complete", flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("out", type=Path)
    opt = parser.add_mutually_exclusive_group()
    opt.add_argument("--binary", type=Path)
    opt.add_argument("--check", action="store_true")
    parser.add_argument("--workers", type=int, choices=(1, 2), default=2)
    args = parser.parse_args()
    out = args.out.resolve()
    if args.check or args.binary:
        run(out, args.binary.resolve() if args.binary else None, args.workers)
    else:
        prepare(out)


if __name__ == "__main__":
    main()
