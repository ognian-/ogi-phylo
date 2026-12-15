"""Price every tree, including bypass of a free pivot, in tiny expansion menus."""

import json
import sys
import tempfile
from collections import Counter
from fractions import Fraction
from itertools import combinations
from math import lcm
from pathlib import Path

from joint_cli import invoke
from repl import load_fixture, require
from root_repair import Oracle, edges, ordered, patterns


def overlap():
    # Frozen synthetic donor case 16. The two profitable pairs share a
    # contact, so first-pass disjoint packages cannot join them.
    names = [f"leaf-{i:02}" for i in range(18)]
    words = (
        "ACGGGA CCAAAC CCGGGC AGAACC AGACGA GAAGAG CCGAGC GGCAAG AAACCC "
        "CCCGCA AAGAGA CGAGGA GCCCGG ACAAAG ACGGAA GCGCCC ACCACC CGGACA"
    )
    leaves = dict(zip(names, words.encode().split(), strict=True))

    def group(a, b, c):
        return (names[a], names[b]), names[c]

    first = (
        group(0, 11, 16),
        group(10, 4, 2),
        group(5, 12, 1),
        (group(14, 3, 7), group(8, 6, 15), group(17, 13, 9)),
    )
    second = (
        (group(5, 1, 12), (group(11, 16, 0), group(7, 3, 14)), group(4, 2, 10)),
        (group(15, 6, 8), group(13, 9, 17)),
    )
    return [first, second], leaves, b"CACCGC"


def write_inputs(folder, panel, dag=False):
    trees, leaves, reference = panel
    variants = [[trees[0]], trees[1:]] if dag else [[t] for t in trees]
    return [
        load_fixture(folder / f"{i}.pb", reference, leaves, group)
        for i, group in enumerate(variants)
    ]


def alternatives(extra=0):
    # Three parental contexts for every cover. Exchanging a star for a
    # binary resolution saves 1, 2, 3 or 4. The last eleven sites favor
    # keeping the first exterior even if every interior changes.
    groups = ["abc", "def", "ghi", "jkl"]
    first = (*map(tuple, groups), ("p", "q"), "r")
    second = (*(((a, b), c) for a, b, c in groups), ("p", "r"), "q")
    third = (*(((a, c), b) for a, b, c in groups), ("q", "r"), "p")
    columns = [g[:2] for i, g in enumerate(groups, 1) for _ in range(i)]
    columns += [g[::2] for g in groups[:extra]] + ["pq"] * 11
    leaves = patterns("abcdefghijklpqr", *columns)
    trees = [first, second, third]
    if extra:
        # A fourth context adds unequal fan sizes. In the first slot a
        # single unpriced child shares a parent with two paid choices.
        trees.append(((("b", "c"), "a"), *first[1:4], "p", "q", "r"))
    return trees, leaves, b"A" * len(columns)


def missing():
    # Post-hoc control. Add a column on a and g to synthetic case 75.
    # The optimum needs contact 23, absent from every paid improvement.
    # All three donors alias the same top partition.
    def g(word):
        a, b, c = word
        return (a, b), c

    trees = [
        ((g("dmf"), (g("gai"), g("noh")), g("klj")), g("ecb")),
        (g("ebc"), (g("kjl"), g("ohn"), g("mfd"), g("iag"))),
        (((g("gia"), (g("dfm"), g("nho"))), g("jlk")), g("bce")),
    ]
    text = (
        "AAAAAAAC AAAACACA CAAACAAA AACCCAAC CAAACACA AAAACACC AAAAAACC ACAACACA "
        "AAAACAAA AAAACCAA AAAACCAA AAAACAAC AACCCACC AAAACACC ACAACAAC"
    )
    leaves = dict(zip("abcdefghijklmno", text.encode().split(), strict=True))
    for k in leaves:
        leaves[k] += b"C" if k in "ag" else b"A"
    return trees, leaves, b"AAAACAACA"


def splitmix(key):
    mask = (1 << 64) - 1
    x = (key + 0x9E3779B97F4A7C15) & mask
    x = ((x ^ (x >> 30)) * 0xBF58476D1CE4E5B9) & mask
    x = ((x ^ (x >> 27)) * 0x94D049BB133111EB) & mask
    return x ^ (x >> 31)


def lifted(gains, seeds, steps):
    """Dense integer operator for tiny controls, including overlapping quartets."""

    def normalize(row):
        scale = 1 << 40
        divisor = max(1, (max(row) + scale - 1) // scale)
        return [(v + divisor - 1) // divisor for v in row]

    def multiply(matrix, vector):
        return normalize(
            [sum(x * y for x, y in zip(row, vector, strict=True)) for row in matrix]
        )

    terms = [s for s in gains if len(s) >= 3]
    pairs = list(combinations(seeds, 2))
    matrix = [
        [
            sum(gains[s] for s in terms if i in s and j in s and k in s)
            if i not in (j, k)
            else 0
            for j, k in pairs
        ]
        for i in seeds
    ]
    weight = normalize(list(map(sum, matrix)))
    for _ in range(steps):
        weight = multiply(matrix, multiply(zip(*matrix, strict=True), weight))
    return dict(zip(seeds, weight, strict=True))


def residual(gains, seeds, near, catalog):
    """Solve dense pair least squares over every triple, including unpaid zeros."""
    n = len(seeds)
    if n < 5:
        return {}
    pairs = list(combinations(seeds, 2))
    values = {
        t: sum(g for s, g in gains.items() if set(t) <= set(s))
        for t in combinations(seeds, 3)
    }
    # Each design column indicates the triples containing one pair. Solve
    # the exact normal equations directly for these small controls.
    columns = [{t for t in values if set(p) <= set(t)} for p in pairs]
    system = [
        [Fraction(len(left & right)) for right in columns]
        + [Fraction(sum(values[t] for t in left))]
        for left in columns
    ]
    for j in range(len(pairs)):
        pivot = [v / system[j][j] for v in system[j]]
        for i, row in enumerate(system):
            if i != j:
                system[i] = [v - row[j] * p for v, p in zip(row, pivot, strict=True)]
        system[j] = pivot
    fit = dict(zip(pairs, (row[-1] for row in system), strict=True))
    scale = (3 * n - 6) * (2 * n - 6) * (n - 4)
    energy = Counter()
    for t, value in values.items():
        error = scale * (value - sum(fit[p] for p in combinations(t, 2)))
        require(error.denominator == 1, (t, error))
        for i in t:
            energy[i] += int(error) ** 2
    # Share a seed's energy separately over slot and child neighbors.
    roles = {
        m: [(i, catalog[m][:2] == catalog[i][:2]) for i in incident]
        for m, incident in near.items()
    }
    fan = Counter(key for keys in roles.values() for key in keys)
    scale = lcm(*fan.values())
    return {
        m: sum(energy[i] * (scale // fan[i, role]) for i, role in keys)
        for m, keys in roles.items()
    }


def check_menu(catalog, trace, x, additions, seed):
    gains = {}
    for offer in trace["offers"]:
        cost = offer["total"]
        if cost is not None and cost < trace["baseline"]:
            gains[tuple(offer["marks"])] = trace["baseline"] - cost
    if trace["exact_row"] is not None:
        gains[tuple(trace["exact_marks"])] = trace["baseline"] - x["before"]
    frequency = Counter(m for s in gains for m in s)
    votes = Counter(
        m
        for s, gain in gains.items()
        if len(s) == 2 and gain > sum(gains.get((j,), 0) for j in s)
        for m in s
    )
    counts = votes or frequency
    pivot = min(counts, key=lambda m: (-counts[m], m), default=None)
    seeds = sorted(frequency)
    require(x["positive_pairs"] == sum(votes.values()) // 2 and x["pivot"] == pivot, x)
    require(x["seed_ids"] == seeds and x["seeds"] == len(seeds), x)
    # A left endpoint identifies BOTH a parent and a slot. The right
    # endpoint is a complete child partition, even across parents.
    near = {}
    for m, (parent, slot, child) in enumerate(catalog):
        incident = [
            i
            for i in seeds
            if (parent, slot) == catalog[i][:2] or child == catalog[i][2]
        ]
        if m not in seeds and incident:
            near[m] = incident
    order = x["order"]
    run_modes = near and additions and order in ("spectral", "contraction", "residual")
    triples = sum(len(s) >= 3 for s in gains) if run_modes else 0
    steps = 6 if order == "spectral" and triples else 0
    require((x["triples"], x["iterations"]) == (triples, steps), x)
    scores = {}
    if order == "residual" and triples:
        scores = residual(gains, seeds, near, catalog)
    elif triples:
        weights = lifted(gains, seeds, steps)
        scores = {m: sum(weights[i] for i in incident) for m, incident in near.items()}
    require(x["residual_used"] is (order == "residual" and any(scores.values())), x)
    if not any(scores.values()):
        scores = {m: len(incident) for m, incident in near.items()}
    if order == "random":
        scores = {m: splitmix(seed + m) for m in near}
    ranked = sorted(near, key=lambda m: (-scores[m], -len(near[m]), m))
    menu = [{"id": m, "direct": len(near[m]), "score": scores[m]} for m in ranked]
    require(x["menu"] == menu and x["neighbors"] == len(menu), (x, menu))
    require(x["added"] == min(len(menu), additions), x)
    return set(seeds + ranked[:additions])


def check_frontier(oracle, enabled, x, result, witness):
    # Enumerate actual trees, then forget pivot usage ONLY in the key.
    # A tied minimum may have distinct optimal roots, supports and UA prices.
    pivot = x["pivot"]
    costs = {}
    for root, marks, cost, ua in oracle.prices.values():
        nominal = tuple(m for m in marks if m != pivot)
        if set(marks) <= enabled and len(nominal) <= x["degree"]:
            costs[nominal] = min(costs.get(nominal, cost), cost)
    strict = sorted(
        (
            s
            for s in costs
            if all(costs[s] < c for t, c in costs.items() if set(t) < set(s))
        ),
        key=lambda s: (len(s), s),
    )
    require(x["supports"] == len(x["frontier"]) == len(strict), (x, strict))
    for support, row in zip(strict, x["frontier"], strict=True):
        used = tuple(row["marks"])
        require(tuple(m for m in used if m != pivot) == support, row)
        require(costs[support] == row["total"], (costs, row))
        require((row["root"], used, row["total"], row["ua"]) in oracle.realized, row)
    pick = min(range(len(strict)), key=lambda i: costs[strict[i]])
    best = costs[strict[pick]]
    require(x["best"] == best and result["total"] == min(best, x["before"]), x)
    if best < x["before"]:
        require(x["winner"] == pick, x)
        row = x["frontier"][pick]
        require(witness[:2] == (row["root"], tuple(row["marks"])), row)
        require(result["ua"] == row["ua"], row)
    else:
        require(x["winner"] is None, x)


def panel(binary, folder, data, *, dag=False, contacts=4, degree=2, trials=512):
    folder.mkdir()
    trees, leaves, ref = data
    oracle = Oracle(*data)
    history = {e for t in trees for e in edges(ordered(t))}
    catalog = [k for k, e in sorted(oracle.slots.items()) if e not in history]
    require(len(catalog) == oracle.counts[1], catalog)

    def active_nodes(enabled):
        # A contact can alter its parent. All historical ancestors can
        # then see that changed response, even across donor boundaries.
        active = {catalog[m][0] for m in enabled}
        while True:
            more = {
                u
                for (u, _, v), edge in oracle.slots.items()
                if edge in history and v in active
            }
            if more <= active:
                return len(active)
            active.update(more)

    paths = write_inputs(folder, data, dag)
    command = [
        binary,
        "joint",
        "--root-repair",
        "--source",
        paths[0],
        "--memory-mib",
        "1024",
        "--seconds",
        "20",
        "--root-contacts",
        str(contacts),
        "--root-degree",
        str(degree),
        "--root-trials",
        str(trials),
    ]
    for path in paths[1:]:
        command.extend(["--donor", path])

    def run(name, *args):
        out = folder / name
        invoke([*command, "--out", out, *args], folder, 0)
        result = json.loads((out / "RESULT.json").read_bytes())
        require(
            result["scope"] == "witness_only"
            and result["verified"]
            and result["inputs"] == len(paths)
            and result["stop"] == "verified"
            and result["work"] <= result["settings"]["root_work"]
            and result["peak_bytes"] <= 1 << 30,
            result,
        )
        file = out / "witness.pb"
        witness = oracle.witness(file, leaves, ref, result)
        trace = json.loads((out / "trace.json").read_bytes())
        return result, trace, witness, file.read_bytes()

    base, first, witness, original = run("base")
    require("expansion" not in base and "expansion" not in first, first)
    oracle.trace(folder / "base/trace.json", base, witness, degree, contacts, trials)

    def check(name, additions, order="direct", seed=799403361, *, limit=None):
        args = ["--root-expand", str(additions)]
        if order != "direct" or name == "direct":
            args.extend(["--root-order", order])
        if order == "random" or seed != 799403361:
            args.extend(["--seed", str(seed)])
        if limit is not None:
            args.extend(["--root-expand-work", str(limit)])
        runs = []
        for cold in (False, True) if limit is None else (False,):
            result, log, tree, pb = run(
                name + str(cold), *args, *(["--root-cold"] if cold else [])
            )
            x = log.pop("expansion")
            require(log == first and x["before"] == base["total"], (log, x))
            require(
                all(
                    result[k] == base[k]
                    for k in ("baseline", "winner", "exact_row", "marks")
                ),
                result,
            )
            require(
                {
                    k: v
                    for k, v in x.items()
                    if k not in ("seed_ids", "menu", "frontier")
                }
                == result["expansion"],
                x,
            )
            cap = result["settings"]
            require(
                cap["root_cold"] is cold
                and cap["root_expand"] == additions
                and cap["root_order"] == order
                and cap["seed"] == seed
                and cap["root_expand_work"] == (limit or 1_000_000_000),
                cap,
            )
            work = sum(
                x[k]
                for k in ("selection_work", "index_work", "chart_work", "frontier_work")
            )
            require(
                x["cold"] is cold
                and x["order"] == order
                and x["degree"] == contacts - 1
                and x["mode_work"]
                <= x["selection_work"]
                <= work
                <= min(cap["root_expand_work"], result["work"]),
                x,
            )
            if x["winner"] is None:
                require(pb == original, (x, result))
            else:
                require(pb != original, (x, result))
            if limit is not None:
                require(
                    x["stop"] == "work_cap"
                    and x["winner"] is x["best"] is None
                    and not x["frontier"]
                    and result["total"] == base["total"],
                    x,
                )
                if not x["index_work"]:
                    require(not x["seed_ids"] and not x["menu"], x)
                continue
            enabled = check_menu(catalog, first, x, additions, seed)
            if enabled:
                require(
                    x["stop"] == "complete"
                    and x["active"] + x["reused"] == result["partitions"]
                    and x["active"]
                    == (result["partitions"] if cold else active_nodes(enabled)),
                    x,
                )
                check_frontier(oracle, enabled, x, result, tree)
            else:
                require(
                    x["stop"] == "no_seeds"
                    and x["winner"] is x["best"] is None
                    and x["supports"] == 0
                    and not x["frontier"],
                    x,
                )
            runs.append((x, pb))
        if limit is not None:
            return
        (fast, pb), (cold, check_pb) = runs
        # The conditional prices and actual used supports must agree even
        # if a cold rebuild reallocates every physical response ID.
        require(
            pb == check_pb
            and fast["frontier"] == cold["frontier"]
            and fast["products"] <= cold["products"]
            and fast["rows"] <= cold["rows"],
            runs[0][0],
        )
        return fast

    return check


def exercise(binary, root):
    check = panel(binary, root / "overlap", overlap())
    x = check("seed-only", 0)
    require(
        (x["before"], x["best"], x["pivot"], x["positive_pairs"]) == (53, 52, 1, 2)
        and x["frontier"][x["winner"]]["marks"] == [0, 1, 5]
        and not x["frontier"][0]["marks"]
        and any(r["marks"] == [7] for r in x["frontier"]),
        x,
    )
    check("capped", 0, limit=1)
    # Soft caps during indexing, joining and final traceback must all
    # preserve the first-pass winner. Use the actual work in this build.
    budget = x["selection_work"]
    for phase in ("index_work", "chart_work", "frontier_work"):
        budget += x[phase]
        check(phase, 0, limit=budget - 1)

    # A global cap leaves no budget for publication. Give the expanded
    # solver exactly the work that sufficed without expansion.
    folder = root / "overlap"
    cap = json.loads((folder / "base/RESULT.json").read_bytes())["work"]
    out = folder / "hard"
    invoke(
        [
            binary,
            "joint",
            "--root-repair",
            "--source",
            folder / "0.pb",
            "--donor",
            folder / "1.pb",
            "--out",
            out,
            "--root-expand",
            "0",
            "--root-work",
            str(cap),
        ],
        folder,
        3,
    )
    stopped = json.loads((out / "RESULT.json").read_bytes())
    require(
        stopped["stop"] == "work_cap"
        and stopped["work"] <= cap
        and not stopped["verified"]
        and stopped["total"] is stopped["ua"] is None
        and not (out / "witness.pb").exists(),
        stopped,
    )

    # A conditional degree of one forbids the winning two nonpivot marks.
    short = panel(binary, root / "short", overlap(), contacts=2)
    require(short("short", 0)["winner"] is None, "contact budget ignored")
    middle = panel(binary, root / "middle", overlap(), contacts=3)
    require(middle("middle", 0)["best"] == 52, "contact budget too restrictive")

    new = panel(binary, root / "alias", missing(), dag=True)
    require(new("seed-only", 0)["winner"] is None, "missing right already present")
    require(new("one-short", 7)["winner"] is None, "closed contact used")
    # Force opposite choices at a one-contact budget. Seed chosen for coverage.
    require(new("first", 1)["winner"] is None, "direct added the last contact")
    require(new("last", 1, "random", seed=0)["best"] == 17, "chosen neighbor omitted")
    require(not new("no-triple", 1, "residual")["residual_used"], "spurious residual")
    x = new("all", 65536, "spectral")
    require(
        (x["before"], x["best"], x["pivot"]) == (18, 17, 1)
        and 23 not in x["seed_ids"]
        and x["added"] == x["neighbors"]
        and x["frontier"][x["winner"]]["marks"] == [1, 6, 21, 23],
        x,
    )

    modes = panel(binary, root / "modes", alternatives(), dag=True)
    menus = {}
    for mode in ("direct", "random", "contraction", "spectral", "residual"):
        x = modes(mode, 3, mode, seed=0)
        require(x["added"] == 3 < x["neighbors"] and not x["positive_pairs"], x)
        require(x["frontier"][0]["marks"] == [x["pivot"]], x)
        menus[mode] = x["menu"]
    require(menus["direct"] != menus["contraction"] != menus["spectral"], menus)
    require(menus["direct"] == menus["residual"], menus)
    require(modes("random2", 3, "random", seed=91)["menu"] != menus["random"], menus)

    # With five seeds the ten pairs fit all ten triple observations.
    # Seven seeds leave a nonzero residual. Several paid quartets then
    # contribute to the same triple and must be summed before squaring.
    for extra, used in ((1, False), (3, True)):
        rank = panel(binary, root / f"residual-{extra}", alternatives(extra), dag=True)
        x = rank("rank", 4, "residual")
        require(
            x["seeds"] == 4 + extra and x["triples"] and x["residual_used"] is used, x
        )
        require(max(m["direct"] for m in x["menu"]) == 2, x)
        if used:
            rank("selection-cap", 4, "residual", limit=x["selection_work"] - 1)

    # A wide optimistic offer loses both singleton savings. A one-trial
    # cap leaves only an exact chart fallback as evidence for expansion.
    clash = [
        ((("a", "c"), "b"), (("d", "f"), "e"), ("p", "q"), "r"),
        ((("a", "b"), "c"), (("d", "e"), "f"), ("p", "r"), "q"),
    ]
    words = b"GGA CGA GCA GGA GCA CGA AAC AAC CCA".split()
    data = clash, dict(zip("abcdefpqr", words, strict=True)), b"AAA"
    fallback = panel(binary, root / "fallback", data, degree=1, trials=1)
    require(fallback("single", 8)["seeds"] == 1, "exact fallback not seeded")

    # Multiple possible contacts, all tied with the no-mark baseline.
    trees, leaves, _ = overlap()
    flat = trees, {name: b"AA" for name in leaves}, b"AA"
    tied = panel(binary, root / "flat", flat)
    require(tied("none", 10, "residual")["seeds"] == 0, "neutral contact became a seed")

    for i, args in enumerate(
        (
            ["--root-order", "spectral"],
            ["--root-cold"],
            ["--root-expand-work", "99"],
            ["--root-expand", "65537"],
            ["--root-expand", "1", "--root-order", "other"],
            ["--root-expand", "1", "--root-expand-work", "0"],
            ["--root-expand", "1", "--root-contacts", "1"],
            ["--root-expand", "1", "--root-expand", "1"],
            ["--root-expand", "1", "--root-cold", "--root-cold"],
        )
    ):
        target = root / f"bad-{i}"
        invoke(
            [
                binary,
                "joint",
                "--root-repair",
                "--source",
                root / "flat/0.pb",
                "--out",
                target,
                *args,
            ],
            root,
            2,
        )
        require(not target.exists(), target)
    for mode in ("--root-exchange", "--shared-grammar"):
        target = root / mode
        invoke(
            [
                binary,
                "joint",
                mode,
                "--source",
                root / "flat/0.pb",
                "--out",
                target,
                "--root-expand",
                "1",
            ],
            root,
            2,
        )
        require(not target.exists(), target)


if __name__ == "__main__":
    with tempfile.TemporaryDirectory(prefix="root-expand-test-") as tmp:
        exercise(Path(sys.argv[1]).resolve(strict=True), Path(tmp))
    print("root expansion passed exhaustive conditional frontier checks")
