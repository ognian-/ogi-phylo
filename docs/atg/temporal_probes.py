"""Reprice optional contact masks and replay neutral donors on the frozen panels."""

import argparse
import csv
import gzip
import io
import json
from collections import Counter
from itertools import combinations
from pathlib import Path
from random import Random

from expand_generated import (
    cover,
    digest,
    edges,
    invoke,
    load_fixture,
    native,
    observe,
    ordered,
    parse_tree,
    partition,
    require,
    sparse_rows,
)

ARCHIVE = (
    Path(__file__).resolve().parents[3]
    / "ogi-phylo-results/atg-expand.Ys1Rjz5f/generated"
)
PINS = {
    "": (
        "dd46bfb8a31da241cc288bae1e1695221c1698ac7a5d118873e7d3c308e844ba",
        "149beb6af8180dadcc00aee6367b9a54a190129db00e3387e8be9814d13a44d0",
    ),
    "extra": (
        "f73e2cb9134eccc0ffedb7e5674330482eefa7dee922252560a3ffc13d9d21d1",
        "c3569877d3f137159ed66a178d7795c067d6222f7e172e24968c1057d323b06a",
    ),
}
MASK = (1 << 64) - 1
SPLITS = 16


def mix(x):
    x = ((x ^ (x >> 30)) * 0xBF58476D1CE4E5B9) & MASK
    x = ((x ^ (x >> 27)) * 0x94D049BB133111EB) & MASK
    return x ^ (x >> 31)


def lineage(case):
    """Build the adjacency list directly on sorted names, including terminal slots."""
    trees = list(map(ordered, case["trees"]))
    seen = {e for t in trees for e in edges(t)}
    ranks = {n: i for i, n in enumerate(sorted(case["leaves"]))}
    rules = sorted({partition(t) for t in trees} | {c for _, _, c in seen})
    catalog, ids = [], []
    for p in rules:
        for i, slot in enumerate(p):
            children = (
                [None]
                if len(slot) == 1
                else [
                    c
                    for c in rules
                    if tuple(sorted(n for part in c for n in part)) == slot
                ]
            )
            for c in children:
                marked = c is not None and (p, i, c) not in seen
                catalog.append([len(ids) if marked else None])
                if marked:
                    ids.append((p, i, c))
    # The physical keys use rank sums within each cover. Compute the two
    # fingerprint words separately, with no traversal of native node IDs.
    for seed in (0x243F6A8885A308D3, 0xA4093822299F31D0):

        def tag(s, x):
            return mix((x & MASK) ^ (int.from_bytes(s.encode(), "big") << 32))

        covers = {
            s: sum(mix(ranks[n] ^ seed) for n in s) & MASK for p in rules for s in p
        }
        slots = {s: tag("SLOT", x) for s, x in covers.items()}
        hashes = {
            p: tag("RULE", (sum(slots[s] for s in p) & MASK) ^ len(p)) for p in rules
        }
        by_cover = {s: [] for s in slots}
        for c in rules:
            names = tuple(sorted(n for part in c for n in part))
            if names in by_cover:
                by_cover[names].append(hashes[c])
        k = 0
        for p in rules:
            for s in p:
                port = tag("PORT", hashes[p] + slots[s])
                for child in by_cover[s] or [tag("LEAF", covers[s])]:
                    catalog[k].append(tag("EDGE", port + child))
                    k += 1
        require(k == len(catalog), case["id"])
    require(len({(hi, lo) for _, hi, lo in catalog}) == len(catalog), case["id"])
    return catalog, ids


def census(key, lookup, ids):
    exact, realizations = {}, {}
    n = len(ids)
    for t, (_, m, s, _) in lookup.items():
        if len(m) > 3:
            continue
        marks = tuple(m)
        if s < exact.get(marks, s + 1):
            exact[marks] = s
            if len(marks) == 1:
                realizations[m[0]] = t
    base = exact[()]
    require(len(realizations) == n, key)
    tied = {a: t for a, t in realizations.items() if exact[a,] == base}
    # Subset minimum over all available roots, also permitting a mask
    # whose exact support has no realization.
    costs = {(): base}
    for size in (1, 2, 3):
        for m in combinations(range(n), size):
            costs[m] = min(
                exact.get(m, base), *(costs[c] for c in combinations(m, size - 1))
            )
    counts = Counter(trees=len(lookup), marks=n, neutral=len(tied), base=base)
    delayed = []
    for a in range(n):
        if costs[a,] < base:
            continue
        for k in (1, 2):
            for future in combinations(range(n), k):
                if a in future:
                    continue
                q = f"future{k}"
                counts[q] += 1
                if a in tied:
                    counts[q + "_tied"] += 1
                keep = costs[tuple(sorted((a, *future)))]
                fresh = costs[future]
                if keep == fresh:
                    continue
                counts[q + "_benefit"] += 1
                if k == 2 and any(
                    costs[tuple(sorted((a, b)))] < costs[b,] for b in future
                ):
                    continue
                counts[q + "_new"] += 1
                counts[q + "_saved"] += fresh - keep
                if a in tied:
                    counts[q + "_new_tied"] += 1
                    counts[q + "_saved_tied"] += fresh - keep
                delayed.append(
                    {
                        "case": key,
                        "a": a,
                        "forced": exact[a,],
                        "base": base,
                        "b": future[0],
                        "c": future[1] if k == 2 else "",
                        "fresh": fresh,
                        "keep": keep,
                    }
                )
    controls = []
    for trial in range(SPLITS):
        order = list(range(n))
        Random(f"temporal-210553/{key}/{trial}").shuffle(order)
        old, later = order[: n // 2], order[n // 2 :]
        candidates = [m for m in old if m in tied]
        if not candidates:
            continue

        # Identical singleton score and capacity. Each policy can use
        # only prior rights. Give both the same random tie order.
        def score(a, old=old):
            return sum(costs[b,] - costs[tuple(sorted((a, b)))] for b in old if b != a)

        learned = max(candidates, key=score)
        control = candidates[0]
        for k in (1, 2):
            stats = Counter()
            for future in combinations(sorted(later), k):
                p = costs[tuple(sorted((learned, *future)))]
                q = costs[tuple(sorted((control, *future)))]
                stats["trials"] += 1
                stats["gain"] += costs[future] - p
                stats["random"] += costs[future] - q
                stats["wins"] += p < q
                stats["losses"] += p > q
            controls.append(
                dict(
                    case=key,
                    split=trial,
                    k=k,
                    pick=learned,
                    random_pick=control,
                    fit=score(learned),
                    available=len(candidates),
                    **{
                        s: stats[s]
                        for s in ("trials", "gain", "random", "wins", "losses")
                    },
                )
            )
    return costs, tied, counts, delayed, controls


def cases():
    for sub, (x, y) in PINS.items():
        root = ARCHIVE / sub
        require(
            digest(root / "cases.json") == x and digest(root / "intake.tsv") == y, root
        )
        with (root / "intake.tsv").open() as f:
            entries = {d["case"]: d for d in csv.DictReader(f, delimiter="\t")}
        for key, case in json.loads((root / "cases.json").read_bytes()).items():
            folder = root / "inputs" / key
            sources = [folder / f"{j}.pb" for j in range(len(case["trees"]))]
            data = folder / "prices.gz"
            require(
                entries[key]["input_sha256"] == ",".join(map(digest, sources))
                and digest(data) == entries[key]["prices_sha256"],
                key,
            )
            lookup = {
                ordered(t): p for t, p in json.loads(gzip.decompress(data.read_bytes()))
            }
            require(len(lookup) == int(entries[key]["trees"]), key)
            yield key, case, sources, lookup
            cover.cache_clear()


def table(path, rows, check):
    fields = list(dict.fromkeys(k for row in rows for k in row))
    f = io.StringIO()
    writer = csv.DictWriter(
        f, fieldnames=fields, delimiter="\t", restval=0, lineterminator="\n"
    )
    writer.writeheader()
    writer.writerows(rows)
    if check:
        require(path.read_text() == f.getvalue(), path)
    else:
        with path.open("x") as out:
            out.write(f.getvalue())


def check_donor(path, case, t, base):
    # The fixture assignment can favor the reference over a different
    # minimizing state in a tie. Confirm the full score and physical tree.
    graph = native(path)
    leaves, children, ua, total, _ = parse_tree(graph, literal=True)
    ref = case["reference"].encode()
    terminals = {n: s.encode() for n, s in case["leaves"].items()}
    require(
        total == base
        and graph.reference == ref
        and leaves == sparse_rows(ref, terminals),
        path,
    )

    def visit(i):
        if not children[i]:
            return graph.names[i].decode()
        return tuple(visit(j) for j in children[i])

    require(ordered(visit(children[ua][0])) == t, path)


def prepare(out):
    out.mkdir(exist_ok=True)
    (out / "neutral").mkdir()
    delayed, controls, owners, fixtures = [], [], [], []
    for key, case, sources, lookup in cases():
        catalog, ids = lineage(case)
        costs, tied, counters, gains, splits = census(key, lookup, ids)
        folder = out / "neutral" / key
        folder.mkdir()
        leaves = {name: s.encode() for name, s in case["leaves"].items()}
        for a, t in sorted(tied.items()):
            # A single new adjacency becomes historical, all named partitions
            # already exist. Population and other allowed marks are unchanged.
            path = load_fixture(
                folder / f"{a}.pb", case["reference"].encode(), leaves, [t]
            )
            check_donor(path, case, t, costs[()])
            fixtures.append({"case": key, "a": a, "sha256": digest(path)})
        owners.append(dict(case=key, edges=len(catalog), **counters))
        delayed.extend(gains)
        controls.extend(splits)
    require(len(owners) == 288, len(owners))
    for name, rows in (
        ("donors", fixtures),
        ("owners", owners),
        ("delayed", delayed),
        ("splits", controls),
    ):
        table(out / f"{name}.tsv", rows, False)
        print(name, len(rows), flush=True)


def verify(data, costs, active, original, catalog, limit):
    """Check all per-mark extrema and global summaries before checking samples."""
    n = len(active)
    base = costs[()]
    require(data["baseline"] == base, data["baseline"])
    require(data["lineage"] == {"version": 1, "edges": catalog}, data["lineage"])
    p = data["probes"]
    sampled = {(a, b): (ca, cb, cab) for a, b, ca, cb, cab in p["pairs"]}
    available = n * (n - 1) // 2
    require(len(sampled) == len(p["pairs"]) == min(available, limit), p)
    q = Counter()
    expected = {
        "scope": "original_chart",
        "degree": 2,
        "baseline": base,
        "marks": n,
        "limit": limit,
        "available": available,
        "unavailable": 0,
        "sampled": len(sampled),
        "omitted": available - len(sampled),
    }
    offer = () if original is None else (original,)
    single = [costs[tuple(sorted((*offer, a)))] for a in active]
    expected["singles"] = sum(s < base for s in single)
    extrema = [[i, 0, 0, n - 1] for i in range(n)]
    for i, j in combinations(range(n), 2):
        ca, cb = single[i], single[j]
        cab = costs[tuple(sorted((*offer, active[i], active[j])))]
        delta = ca + cb - cab - base
        for a in (i, j):
            extrema[a][1] = max(extrema[a][1], delta)
            extrema[a][2] = max(extrema[a][2], -delta)
        tags = ("positive" if delta > 0 else "negative" if delta < 0 else "neutral",)
        if cab < min(ca, cb):
            tags += ("strict",)
            if ca == cb == base:
                tags += ("joint_only",)
        q.update(tags)
        if (i, j) in sampled:
            require(sampled[i, j] == (ca, cb, cab), (i, j, sampled[i, j], ca, cb, cab))
            q.update("sample_" + s for s in tags)
            q["sample_one_singleton"] += (ca == base) != (cb == base)
            q["sample_flat"] += cab == base
        if original is None:
            q["displaced"] += (ca < base and cab == cb) + (cb < base and cab == ca)
    for k in ("strict", "positive", "negative", "neutral", "joint_only"):
        expected[k] = q[k]
        expected["sample_" + k] = q["sample_" + k]
    for k in ("sample_one_singleton", "sample_flat"):
        expected[k] = q[k]
    require(
        sum(q["sample_" + v] for v in ("positive", "negative", "neutral"))
        == len(sampled),
        p,
    )
    expected["effects"] = [e for e in extrema if e[1] or e[2]]
    require(
        all(p[k] == v for k, v in expected.items()),
        {k: (p.get(k), v) for k, v in expected.items() if p.get(k) != v},
    )
    return q["displaced"]


def run(out, binary):
    check = binary is None
    dest = out / "native"
    names = ["donors", "owners", "delayed", "splits"]
    if check:
        plan = json.loads((dest / "plan.json").read_text())
    else:
        dest.mkdir()
        plan = {
            "binary": digest(binary),
            "driver": digest(Path(__file__)),
            "inputs": {s: digest(out / f"{s}.tsv") for s in names},
        }
        (dest / "plan.json").write_text(json.dumps(plan, indent=2) + "\n")
    for s in names:
        require(digest(out / f"{s}.tsv") == plan["inputs"][s], s)
    with (out / "donors.tsv").open() as f:
        donors = {
            (r["case"], int(r["a"])): r["sha256"]
            for r in csv.DictReader(f, delimiter="\t")
        }
    rows = []
    tests = []
    owners, delayed, controls = [], [], []
    for key, case, sources, lookup in cases():
        folder = dest / key
        if not check:
            folder.mkdir()
        catalog, ids = lineage(case)
        costs, tied, counters, gains, splits = census(key, lookup, ids)
        owners.append(dict(case=key, edges=len(catalog), **counters))
        delayed.extend(gains)
        controls.extend(splits)
        require({a for k, a in donors if k == key} == set(tied), key)
        for tag, a, files, limit in [
            ("sample", None, sources, 256),
            ("fresh", None, sources[::-1], 4096),
            *(
                (
                    f"keep-{m}",
                    m,
                    [*sources[::-1], out / "neutral" / key / f"{m}.pb"],
                    4096,
                )
                for m in sorted(tied)
            ),
        ]:
            target = folder / tag
            if a is not None:
                require(digest(files[-1]) == donors[key, a], files[-1])
                check_donor(files[-1], case, tied[a], costs[()])
            if not check:
                command = [
                    binary,
                    "joint",
                    "--root-repair",
                    "--temporal",
                    "--root-expand",
                    "3",
                    "--root-probes",
                    str(limit),
                    "--source",
                    files[0],
                    "--out",
                    target,
                    "--memory-mib",
                    "1024",
                    "--seconds",
                    "30",
                    "--root-work",
                    "60000000000",
                ]
                for donor in files[1:]:
                    command.extend(["--donor", donor])
                invoke(command, folder, 0)
            report = json.loads((target / "RESULT.json").read_bytes())
            require(report["verified"] and report["scope"] == "witness_only", target)
            w = observe(target / "witness.pb", lookup, case)
            require((report["total"], report["ua"]) == w[2:], target)
            data = json.loads((target / "trace.json").read_bytes())
            active = [m for m in range(len(ids)) if m != a]
            rename = {m: i for i, m in enumerate(active)}
            current = [[rename.get(m), h, l] for m, h, l in catalog]
            displaced = verify(data, costs, active, a, current, limit)
            p = data["probes"]
            require(
                report["baseline"] == p["baseline"]
                and report["marks"] == p["marks"]
                and all(
                    report["temporal"][s] == p[s]
                    for s in ("positive", "negative", "joint_only")
                ),
                target,
            )
            info = {k: v for k, v in p.items() if isinstance(v, int)}
            rows.append(
                dict(
                    case=key,
                    tag=tag,
                    work=report["work"],
                    total=w[2],
                    ua=w[3],
                    edges=len(current),
                    displaced=displaced,
                    probe_work=report["temporal"]["probe_work"],
                    **info,
                )
            )
            if tag == "sample":
                main = p
                main_w = w
            elif tag == "fresh":
                require(w == main_w and p["effects"] == main["effects"], target)
                fresh = {(i, j): (ci, cj, cij) for i, j, ci, cj, cij in p["pairs"]}
                require(
                    all(
                        fresh[i, j] == (ci, cj, cij)
                        for i, j, ci, cj, cij in main["pairs"]
                    ),
                    target,
                )
            else:
                # The only change in language is that a is now free. Pair
                # calls on the new chart can therefore see up through triples
                # of the old grammar, even with no old-pricing state retained.
                count = Counter()
                singles = {}
                for i, j, ci, cj, cij in p["pairs"]:
                    b, c = active[i], active[j]
                    x, y, xy = fresh[b, c]
                    singles[b] = x - ci
                    singles[c] = y - cj
                    count["pairs"] += 1
                    count["wins"] += cij < xy
                    if ci == x and cj == y and cij < xy:
                        count["hidden"] += 1
                        count["saved"] += xy - cij
                tests.append(
                    {
                        "case": key,
                        "a": a,
                        "later": len(singles),
                        "gains": sum(v > 0 for v in singles.values()),
                        "value": sum(singles.values()),
                        "pairs": count["pairs"],
                        "wins": count["wins"],
                        "hidden": count["hidden"],
                        "saved": count["saved"],
                    }
                )
        if len(owners) % 48 == 0:
            print(len(owners), "cases", len(rows), "native calls checked", flush=True)
    require(len(owners) == 288 and len(tests) == len(donors), len(owners))
    if not check:
        require(digest(binary) == plan["binary"], binary)
    for name, records in (
        ("owners", owners),
        ("delayed", delayed),
        ("splits", controls),
    ):
        table(out / f"{name}.tsv", records, True)
    require(
        sum(r["gains"] for r in tests)
        == sum(r.get("future1_new_tied", 0) for r in owners),
        len(tests),
    )
    require(
        sum(r["later"] for r in tests) == sum(r.get("future1_tied", 0) for r in owners),
        len(tests),
    )
    table(dest / "tests.tsv", tests, check)
    table(dest / "scores.tsv", rows, check)
    summaries = []
    for group in ("prior", "stress", "asym", ""):

        def subset(data, group=group):
            return [r for r in data if r["case"].startswith(group)]

        for kind, data in (
            ("sample", [r for r in rows if r["tag"] == "sample"]),
            ("fresh", [r for r in rows if r["tag"] == "fresh"]),
            ("keep", [r for r in rows if r["tag"].startswith("keep")]),
            ("physical", tests),
            ("oracle", owners),
        ):
            batch = subset(data)
            keys = list(
                dict.fromkeys(
                    k for r in batch for k in r if k not in ("case", "tag", "a")
                )
            )
            sums = {k: sum(r.get(k, 0) for r in batch) for k in keys}
            summaries.append(
                dict(group=group or "all", kind=kind, n=len(batch), **sums)
            )
        for k in (1, 2):
            held = [r for r in subset(controls) if r["k"] == k]
            margins = Counter()
            for r in held:
                margins[r["case"]] += r["gain"] - r["random"]
            sums = {
                s: sum(r[s] for r in held)
                for s in ("trials", "gain", "random", "wins", "losses")
            }
            summaries.append(
                dict(
                    group=group or "all",
                    kind=f"split{k}",
                    n=len(held),
                    **sums,
                    distinct=sum(r["pick"] != r["random_pick"] for r in held),
                    owners=len(margins),
                    ahead=sum(v > 0 for v in margins.values()),
                    behind=sum(v < 0 for v in margins.values()),
                )
            )
    table(dest / "summary.tsv", summaries, check)
    require(
        sum(r["hidden"] for r in tests)
        == sum(r.get("future2_new_tied", 0) for r in owners),
        len(tests),
    )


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
