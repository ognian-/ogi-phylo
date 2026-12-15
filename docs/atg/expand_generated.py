"""Matched contact expansion on the frozen 96 cases and a new controlled panel."""

import argparse
import csv
import json
import resource
import sys
from collections import Counter, defaultdict
from functools import cache
from itertools import combinations, product
from pathlib import Path
from random import Random

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tests/topology_certify"))
from joint_cli import invoke
from repl import load_fixture, require, score_tree, sparse_rows
from replay import native, parse_tree
from root_generated import COUNT, digest, generate
from root_repair import cover, edges, ordered, partition

SEED, SIZE = 684201721, 120
ASYM_SEED, ASYM_SIZE = 186543007, 72
ORDERS = ("direct", "random", "contraction", "spectral", "residual")


def stress(i, asymmetric=False):
    """Five active slots. Vary how the visible gains predict the hidden alternative."""
    rng = Random((ASYM_SEED if asymmetric else SEED) + i)
    kind = ("positive", "blind", "inverse")[(i // 2) % 3]
    needed = 1 + i % 2
    if asymmetric:
        kind, needed = "asymmetric", 1
    names = [f"n{j:02}" for j in range(22)]
    rng.shuffle(names)
    triples = [names[j : j + 3] for j in range(0, 15, 3)]
    u, v, w, z, a, b, c = names[15:]
    choices = []
    for x, y, t in triples:
        opts = [((x, y), t), ((x, t), y), ((y, t), x)]
        rng.shuffle(opts)
        choices.append(opts)
    trees = []
    for index, (g, h, l) in enumerate(((a, b, c), (b, c, a), (a, c, b))):
        kids = [opt[index] for opt in choices] + [(u, v), w, z, (g, h), l]
        rng.shuffle(kids)
        trees.append(tuple(kids))

    # Resolution 0 is historical at the first root. One other realization
    # per slot gets a singleton reward, and the remaining one is hidden.
    visible = [rng.choice([1, 2]) for _ in triples]
    weights = rng.sample([1, 2, 3, 4], 4)
    ranking = sorted(
        range(1, 5), key=lambda j: weights[j - 1], reverse=kind == "positive"
    )
    if kind in ("blind", "asymmetric"):
        rng.shuffle(ranking)
    hidden = ranking[:needed]
    partners = [1, 2, 3, 4] if asymmetric else rng.sample(range(1, 5), 2)
    third = [0, *hidden]
    if needed == 1:
        third.append(rng.choice([j for j in range(1, 5) if j not in hidden]))
    columns = []

    def reward(slots, weight, concealed=()):
        # At each specified triple the chosen resolution ties the two
        # states. Either other resolution votes for the nonreference state.
        # Set the vote margin at the hard root (including UA) to k-1.
        # The column saves one iff all k specified resolutions occur.
        fixed = [(w,), (z,)] + [t for j, t in enumerate(triples) if j not in slots]
        alt = set()
        k = len(slots)
        if k % 2:
            alt.add(u)  # Neutral cherry.
        else:
            fixed.append((u, v))
        for group in rng.sample(fixed, 3 if k == 3 else 4):
            alt.update(group)
        for j in slots:
            index = 3 - visible[j] if j in concealed else visible[j]
            alt.update(choices[j][index][0])
        columns.extend([alt] * weight)

    if asymmetric:
        weights = rng.sample(range(1, 9), 4)
    for j, weight in enumerate([2, *weights]):
        reward([j], weight)
    for j in partners:
        reward([0, j], rng.randint(1, 4) if asymmetric else 1)
    if asymmetric:
        # Two extra visible alternatives compete for slots. Vary joint
        # gains beyond what the individual changes would predict.
        extra = rng.sample(ranking[1:], 2)
        for j in extra:
            reward([j], rng.randint(1, 8), extra)
        for slots in rng.sample(list(combinations(range(5), 3)), 6):
            flip = [j for j in extra if rng.randrange(2)]
            reward(slots, rng.randint(1, 6), flip)
        reward(third, 40, hidden)
    else:
        reward(third, 8 if needed == 1 else 12, hidden)
    # Keep the donor contexts legal without giving them a cheaper baseline.
    columns.extend([{a, b}] * (len(columns) if asymmetric else 26))
    rng.shuffle(columns)
    states = [rng.sample("ACGT", 2) for _ in columns]
    leaves = {
        n: "".join(pair[n in col] for pair, col in zip(states, columns, strict=True))
        for n in names
    }
    return {
        "id": i,
        "mode": kind,
        "needed": needed,
        "weights": weights,
        "hidden": hidden,
        "partners": partners,
        "third": third,
        "trees": trees,
        "leaves": leaves,
        "reference": "".join(p[0] for p in states),
    }


def prices(trees, leaves, reference):
    """Exhaustive named-cover expansion, sharing only fixed-subtree Sankoff costs."""
    trees = list(map(ordered, trees))
    history = {e for tree in trees for e in edges(tree)}
    rules = sorted({partition(t) for t in trees} | {c for _, _, c in history})
    ranks = {r: i for i, r in enumerate(rules)}
    by_cover = defaultdict(list)
    for rule in rules:
        by_cover[tuple(sorted(n for part in rule for n in part))].append(rule)
    possible = [
        (rule, j, ch)
        for rule in rules
        for j, part in enumerate(rule)
        for ch in by_cover[part]
    ]
    marks = {e: i for i, e in enumerate(e for e in possible if e not in history)}

    @cache
    def expand(names):
        if len(names) == 1:
            return names
        return tuple(t for r in by_cover[names] for t in product(*map(expand, r)))

    # Recode the alleles of each position in order of appearance, starting
    # with the UA. Isomorphic unit-cost columns have identical prices.
    labels = tuple(sorted(leaves))
    index = {n: i for i, n in enumerate(labels)}
    patterns = Counter()
    for col in zip(reference, *(leaves[n] for n in labels), strict=True):
        codes = {col[0]: 0}
        patterns[tuple(codes.setdefault(v, len(codes)) for v in col[1:])] += 1

    @cache
    def up(node):
        if isinstance(node, str):
            return [
                tuple(int(s != col[index[node]]) for s in range(max(col) + 1))
                for col in patterns
            ]
        out = []
        for row in zip(*map(up, node), strict=True):
            values = tuple(map(sum, zip(*row, strict=True)))
            cutoff = min(values) + 1
            out.append(tuple(min(v, cutoff) for v in values))
        return out

    prices = {}
    for tree in expand(labels):
        cost = ua = 0
        for row, weight in zip(up(tree), patterns.values(), strict=True):
            cost += weight * row[0]
            ua += weight * (row[0] > min(row))
        used = tuple(sorted(marks[e] for e in edges(tree) if e in marks))
        prices[tree] = (ranks[partition(tree)], used, cost, ua)
    up.cache_clear()
    expand.cache_clear()
    return prices


def plan(out, asymmetric=False):
    if asymmetric:
        cases = {f"asym-{i:03}": stress(i, True) for i in range(ASYM_SIZE)}
    else:
        cases = {f"prior-{i:03}": generate(i) for i in range(COUNT)}
        cases.update({f"stress-{i:03}": stress(i) for i in range(SIZE)})
    out.mkdir(exist_ok=True)
    if (out / "cases.json").exists():
        require(
            json.loads((out / "cases.json").read_bytes())
            == json.loads(json.dumps(cases)),
            "cases changed",
        )
        return cases
    with (out / "cases.json").open("x") as f:
        json.dump(cases, f, sort_keys=True)
    return cases


def prepare(out, asymmetric=False):
    """Lock inputs before calling any ranking or grading operation."""
    import gzip

    cases = plan(out, asymmetric)
    folder = out / "inputs"
    folder.mkdir()
    with (out / "intake.tsv").open("x") as f:
        print("case", "trees", "prices_sha256", "input_sha256", sep="\t", file=f)
        for key, x in cases.items():
            dest = folder / key
            dest.mkdir()
            leaves = {n: s.encode() for n, s in x["leaves"].items()}
            reference = x["reference"].encode()
            files = [
                load_fixture(dest / f"{i}.pb", reference, leaves, [tree])
                for i, tree in enumerate(x["trees"])
            ]
            result = prices(x["trees"], leaves, reference)
            for tree, (_, _, score, ua) in list(result.items())[
                :: max(1, len(result) // 4)
            ]:
                require(score_tree(tree, leaves, reference) == (score, ua), key)
            serialized = json.dumps(
                list(result.items()), separators=(",", ":")
            ).encode()
            (dest / "prices.gz").write_bytes(
                gzip.compress(serialized, compresslevel=2, mtime=0)
            )
            print(
                key,
                len(result),
                digest(dest / "prices.gz"),
                ",".join(map(digest, files)),
                sep="\t",
                file=f,
            )
            f.flush()
            cover.cache_clear()


def strict(scores):
    """Minimum support labels, allowing missing subsets."""
    return {
        m: s
        for m, s in scores.items()
        if all(
            scores.get(t, s + 1) > s for k in range(len(m)) for t in combinations(m, k)
        )
    }


def time_children():
    r = resource.getrusage(resource.RUSAGE_CHILDREN)
    return r.ru_utime + r.ru_stime


def configurations():
    yield "exchange", "direct", None, False
    yield "base", "direct", None, False
    yield "seed", "direct", 0, False
    for order in ORDERS:
        for k in (1, 3):
            yield f"{order}{k}", order, k, False
    yield "full", "direct", 65536, False
    yield "full_cold", "direct", 65536, True
    yield "spectral3_cold", "spectral", 3, True


def measure(binary, folder, files, spec, seed):
    tag, order, k, cold = spec
    dest = folder / tag
    args = [
        binary,
        "joint",
        "--root-exchange" if tag == "exchange" else "--root-repair",
        "--source",
        files[0],
        "--out",
        dest,
        "--seconds",
        "30",
        "--memory-mib",
        "1024",
        "--root-work",
        "60000000000",
    ]
    for path in files[1:]:
        args.extend(["--donor", path])
    if tag != "exchange":
        args.extend(
            [
                "--root-degree",
                "2",
                "--root-contacts",
                "4",
                "--root-trials",
                "512",
                "--root-combinations",
                "1000000",
            ]
        )
    if k is not None:
        args.extend(
            ["--root-expand", str(k), "--root-order", order, "--seed", str(seed)]
        )
        if cold:
            args.append("--root-cold")
    tic = time_children()
    invoke(args, folder, 0)
    return round(1e6 * (time_children() - tic))


def observe(path, lookup, case):
    g = native(path)
    leaves, children, ua, total, edge = parse_tree(g, literal=True)
    ref = case["reference"].encode()
    expected = {n: s.encode() for n, s in case["leaves"].items()}
    require(g.reference == ref and leaves == sparse_rows(ref, expected), path)

    def visit(i):
        if not children[i]:
            return g.names[i].decode()
        return tuple(visit(j) for j in children[i])

    tree = ordered(visit(children[ua][0]))
    root, marks, s, cost = lookup[tree]
    require((total, edge) == (s, cost), path)
    return root, tuple(marks), s, cost


def validate(x, scores, valid, ch, witness, k):
    """Exhaustively check attainable frontier prices after applying the indicated budget."""
    if x["stop"] == "no_seeds":
        require(not x["seed_ids"] and not x["frontier"] and witness[2] == ch, x)
        return set()
    require(x["stop"] == "complete", x)
    ids = x["seed_ids"]
    menu = [c["id"] for c in x["menu"]]
    require(
        len(ids) == x["seeds"]
        and len(menu) == x["neighbors"]
        and len(set(ids + menu)) == len(ids + menu)
        and x["added"] == min(k, len(menu)),
        x,
    )
    allowed = set(ids + menu[:k])
    pivot = x["pivot"]
    require(pivot in ids, x)
    nominal = {}
    for m, s in scores.items():
        key = tuple(mark for mark in m if mark != pivot)
        if len(key) <= 3 and allowed.issuperset(m):
            nominal[key] = min(s, nominal.get(key, s))
    target = strict(nominal)
    got = {}
    realized = set()
    for r in x["frontier"]:
        m = tuple(r["marks"])
        t = (r["root"], m, r["total"], r["ua"])
        require(t in valid and allowed.issuperset(m), r)
        realized.add((m, t[2]))
        got[tuple(v for v in m if v != pivot)] = t[2]
    require(
        got == target and len(got) == len(x["frontier"]) == x["supports"], (got, target)
    )
    best = min(target.values())
    require(x["best"] == best and witness[2] == min(best, ch), x)
    if best < ch:
        r = x["frontier"][x["winner"]]
        require(witness == (r["root"], tuple(r["marks"]), r["total"], r["ua"]), r)
    else:
        require(x["winner"] is None, x)
    return realized


def grade(case, folder, lookup, times):
    key = folder.name
    valid = {(r, tuple(m), s, u) for r, m, s, u in lookup.values()}
    scores = {}
    for _, m, s, _ in valid:
        if len(m) <= 4:
            scores[m] = min(s, scores.get(m, s))
    truth = strict(scores)
    del truth[()]
    best = min(t[2] for t in valid)

    def files(tag):
        p = folder / tag
        report = json.loads((p / "RESULT.json").read_bytes())
        witness = observe(p / "witness.pb", lookup, case)
        require(
            report["verified"]
            and report["scope"] == "witness_only"
            and witness[2:] == (report["total"], report["ua"]),
            p,
        )
        data = {} if tag == "exchange" else json.loads((p / "trace.json").read_bytes())
        return report, witness, data

    _, w0, base = files("base")
    initial = w0[2]
    measured = {
        (tuple(r["marks"]), r["total"])
        for r in base["offers"]
        if r["total"] is not None
    }
    if w0[1]:
        measured.add((w0[1], initial))
    old = {m for m, s in measured if truth.get(m) == s}
    released = {}
    rows = []
    for tag, order, k, cold in configurations():
        result, w, data = files(tag)
        if tag == "exchange":
            require(w[2] == best, key)
        elif tag == "base":
            require(initial <= scores[()], key)
        row = {
            "case": key,
            "group": key.split("-")[0],
            "mode": case["mode"],
            "needed": case.get("needed", 0),
            "tag": tag,
            "start": initial,
            "best": best,
            "best4": min(scores.values()),
            "total": w[2],
            "ua": w[3],
            "strict": len(truth),
            "first": len(old),
            "work": result["work"],
            "cpu_us": times[tag],
        }
        x = data.get("expansion", {})
        actual = set()
        if k is not None:
            require(
                data["offers"] == base["offers"]
                and x["before"] == initial
                and all(x[v] == n for v, n in result["expansion"].items()),
                (key, tag),
            )
            actual = validate(x, scores, valid, initial, w, k)
            if cold:
                previous = tag.removesuffix("_cold")
                require(
                    actual == released[previous]
                    and w[2] == next(y["total"] for y in rows if y["tag"] == previous),
                    (key, tag),
                )
            released[tag] = actual
        for field in (
            "seeds",
            "neighbors",
            "added",
            "triples",
            "products",
            "active",
            "reused",
            "selection_work",
            "mode_work",
            "index_work",
            "chart_work",
            "frontier_work",
        ):
            row[field] = x.get(field, 0)
        row["residual_used"] = int(x.get("residual_used", False))
        row["selected"] = ",".join(
            map(str, sorted(m["id"] for m in x.get("menu", [])[:k]))
        )
        row["rank_tie"] = int(
            k is not None
            and 0 < k < len(x["menu"])
            and x["menu"][k - 1]["score"] == x["menu"][k]["score"]
        )
        row["recover"] = len({m for m, s in actual if truth.get(m) == s} - old)
        rows.append(row)
    for row in rows:
        row["seed_total"] = next(y["total"] for y in rows if y["tag"] == "seed")
        row["full_total"] = next(y["total"] for y in rows if y["tag"] == "full")
        row["seed_recover"] = next(y["recover"] for y in rows if y["tag"] == "seed")
        row["full_recover"] = next(y["recover"] for y in rows if y["tag"] == "full")
    return rows


def write_table(path, rows):
    with path.open("x", newline="") as f:
        writer = csv.DictWriter(
            f, fieldnames=rows[0], delimiter="\t", lineterminator="\n"
        )
        writer.writeheader()
        writer.writerows(rows)


def summarize(rows):
    summaries = []
    for group in (
        "prior",
        "stress",
        "asym",
        "positive",
        "blind",
        "inverse",
        "need1",
        "need2",
    ):
        for tag, *_ in configurations():
            use = [
                x
                for x in rows
                if x["tag"] == tag
                and group in (x["group"], x["mode"], "need" + str(x["needed"]))
            ]
            if not use:
                continue
            info = {
                "group": group,
                "tag": tag,
                "n": len(use),
                "improved": sum(x["total"] < x["start"] for x in use),
                "improved_seed": sum(x["total"] < x["seed_total"] for x in use),
                "saved": sum(x["start"] - x["total"] for x in use),
                "hit4": sum(x["total"] == x["best4"] for x in use),
                "hit": sum(x["total"] == x["best"] for x in use),
                "full_help": sum(x["full_total"] < x["seed_total"] for x in use),
                "took_full_gain": sum(
                    x["total"] == x["full_total"] < x["seed_total"] for x in use
                ),
                "competitive": sum(x["neighbors"] > x["added"] for x in use),
            }
            for field in (
                "strict",
                "first",
                "recover",
                "seed_recover",
                "full_recover",
                "rank_tie",
                "residual_used",
                "work",
                "cpu_us",
                "products",
                "active",
                "reused",
                "selection_work",
                "mode_work",
                "index_work",
                "chart_work",
                "frontier_work",
            ):
                info[field] = sum(x[field] for x in use)
            summaries.append(info)
    return summaries


def run(out, binary, dest, check_only=False):
    import gzip

    cases = json.loads((out / "cases.json").read_bytes())
    folders = list(cases)
    asymmetric = folders[0].startswith("asym")
    schedule_seed = ASYM_SEED if asymmetric else SEED
    if not check_only:
        dest.mkdir()
        plan = {
            "seed": schedule_seed,
            "binary": digest(binary),
            "driver": digest(Path(__file__)),
            "cases": digest(out / "cases.json"),
            "intake": digest(out / "intake.tsv"),
            "python": sys.version,
            "arms": list(configurations()),
        }
        (dest / "plan.json").write_text(json.dumps(plan, indent=2) + "\n")
    else:
        plan = json.loads((dest / "plan.json").read_text())
    require(
        plan["cases"] == digest(out / "cases.json")
        and plan["intake"] == digest(out / "intake.tsv"),
        "inputs changed",
    )
    with (out / "intake.tsv").open() as f:
        inputs = {x["case"]: x for x in csv.DictReader(f, delimiter="\t")}
    rows = []
    Random(schedule_seed).shuffle(folders)
    for key in folders:
        case = cases[key]
        source = out / "inputs" / key
        folder = dest / key
        files = [source / f"{i}.pb" for i in range(len(case["trees"]))]
        require(
            ",".join(map(digest, files)) == inputs[key]["input_sha256"]
            and digest(source / "prices.gz") == inputs[key]["prices_sha256"],
            key,
        )
        if not check_only:
            folder.mkdir()
            specs = list(configurations())
            seed = (74219053 if key.startswith("prior") else schedule_seed) + case["id"]
            Random(seed).shuffle(specs)
            times = {s[0]: measure(binary, folder, files, s, seed) for s in specs}
            (folder / "times.json").write_text(json.dumps(times) + "\n")
        else:
            times = json.loads((folder / "times.json").read_text())
        lookup = {
            ordered(t): p
            for t, p in json.loads(gzip.decompress((source / "prices.gz").read_bytes()))
        }
        rows.extend(grade(case, folder, lookup, times))
        cover.cache_clear()
        if len(rows) % (30 * len(list(configurations()))) == 0:
            print(key, len(rows), "checked", flush=True)
    require(
        len(rows)
        == (ASYM_SIZE if asymmetric else COUNT + SIZE) * len(list(configurations())),
        "incomplete panel",
    )
    if check_only:
        with (dest / "table.tsv").open() as f:
            recorded = list(csv.DictReader(f, delimiter="\t"))
        require(
            recorded == [{k: str(v) for k, v in x.items()} for x in rows],
            "table changed",
        )
    else:
        require(digest(binary) == plan["binary"], "binary changed")
        write_table(dest / "table.tsv", rows)
        write_table(dest / "summary.tsv", summarize(rows))
    print(len(rows), "matched rows checked")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("out", type=Path)
    parser.add_argument("--binary", type=Path)
    parser.add_argument("--run", default="matched")
    parser.add_argument("--check", action="store_true")
    parser.add_argument(
        "--asymmetric",
        action="store_true",
        help="Prepare the separate asymmetric panel",
    )
    args = parser.parse_args()
    out = args.out.resolve()
    if args.check or args.binary:
        run(
            out,
            args.binary.resolve() if args.binary else None,
            out / args.run,
            args.check,
        )
    else:
        prepare(out, args.asymmetric)


if __name__ == "__main__":
    main()
