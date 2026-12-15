"""Enumerate tiny named-cover grammars and check direct root CLI witnesses."""

import json
import sys
import tempfile
from collections import defaultdict
from functools import cache
from itertools import product
from pathlib import Path
from random import Random

from joint_cli import invoke
from repl import load_fixture, require, score_tree, sparse_rows
from replay import native, parse_tree


@cache
def cover(node):
    if isinstance(node, str):
        return (node,)
    return tuple(sorted(name for child in node for name in cover(child)))


def ordered(tree):
    if isinstance(tree, str):
        return tree
    return tuple(sorted(map(ordered, tree), key=cover))


def partition(tree):
    return tuple(cover(child) for child in tree)


def edges(tree):
    """Emit the parent partition, canonical slot and child partition."""
    for slot, child in enumerate(tree):
        if isinstance(child, tuple):
            yield partition(tree), slot, partition(child)
            yield from edges(child)


class Oracle:
    """Expand every tree before scoring it. No response merging or pruning."""

    def __init__(self, trees, leaves, reference):
        trees = list(map(ordered, trees))
        history = {edge for tree in trees for edge in edges(tree)}
        rules = sorted({partition(t) for t in trees} | {c for _, _, c in history})
        ranks = {rule: i for i, rule in enumerate(rules)}
        by_cover = defaultdict(list)
        for rule in rules:
            by_cover[tuple(sorted(n for part in rule for n in part))].append(rule)
        # Lexical partition order agrees with ranks of the byte-sorted names.
        self.slots = {}
        marks = {}
        for rule in rules:
            for j, part in enumerate(rule):
                for child in by_cover[part]:
                    edge = rule, j, child
                    self.slots[ranks[rule], j, ranks[child]] = edge
                    if edge not in history:
                        marks[edge] = len(marks)
        self.counts = len(rules), len(marks)

        @cache
        def expand(names):
            if len(names) == 1:
                return names
            return tuple(
                tree for rule in by_cover[names] for tree in product(*map(expand, rule))
            )

        self.prices = {}
        self.realized = defaultdict(set)
        self.minima = defaultdict(dict)
        for tree in expand(tuple(sorted(leaves))):
            used = set(edges(tree))
            support = tuple(sorted(marks[e] for e in used if e in marks))
            root = ranks[partition(tree)]
            score, ua = score_tree(tree, leaves, reference)
            self.prices[tree] = root, support, score, ua
            self.realized[root, support, score, ua].add(frozenset(used))
            row = self.minima[root]
            row[support] = min(row.get(support, score), score)
        self.roots = {r: prices[()] for r, prices in self.minima.items()}
        self.baseline = min(self.roots.values())
        self.best = min(s for _, _, s, _ in self.prices.values())

    def gains(self, degree):
        return {
            (r, marks): prices[()] - price
            for r, prices in self.minima.items()
            for marks, price in prices.items()
            if 0 < len(marks) <= degree
            and all(
                price < cost
                for other, cost in prices.items()
                if set(other) < set(marks)
            )
        }

    def witness(self, path, leaves, reference, result):
        graph = native(path)
        observed, children, root, total, ua = parse_tree(graph, literal=True)
        require(
            graph.reference == reference and observed == sparse_rows(reference, leaves),
            path,
        )

        def visit(node):
            if not children[node]:
                return graph.names[node].decode()
            return tuple(visit(child) for child in children[node])

        (child,) = children[root]
        tree = ordered(visit(child))
        require(tree in self.prices, (path, tree))
        root, marks, cost, edge = self.prices[tree]
        require((cost, edge) == (total, ua) == (result["total"], result["ua"]), result)
        return root, marks, set(edges(tree))

    def trace(self, path, result, witness, degree, contacts, trials):
        data = json.loads(path.read_bytes())
        offers = data["offers"]
        roots = [(r["root"], r["baseline"]) for r in data["roots"]]
        require(roots == sorted(self.roots.items()), (roots, self.roots))
        require((result["partitions"], result["marks"]) == self.counts, result)
        require(result["roots"] == len(roots), result)
        require(data["baseline"] == result["baseline"] == self.baseline, result)
        require(data["degree"] == degree and data["contacts"] == contacts, data)
        require(len(offers) == min(trials, result["forecasts"]), result)
        gains = self.gains(degree)
        require(len(gains) == result["actions"], (result, gains))

        # Group a support into all possible disjoint packages. Forecasts
        # subtract local savings once from the selected root's own baseline.
        def sums(root, marks):
            if not marks:
                yield 0
            else:
                for (r, action), gain in gains.items():
                    if r == root and min(marks) in action and set(action) <= marks:
                        for rest in sums(r, marks - set(action)):
                            yield gain + rest

        best, winner, rejected = self.baseline, None, 0
        seen = {}
        order = []
        for i, offer in enumerate(offers):
            root, marks = offer["root"], tuple(offer["marks"])
            forecast = offer["forecast"]
            require(
                0 < len(marks) <= contacts and tuple(sorted(set(marks))) == marks, offer
            )
            require(marks not in seen and forecast < self.baseline, offer)
            require(
                forecast
                in {max(0, self.roots[root] - s) for s in sums(root, set(marks))},
                offer,
            )
            seen[marks] = forecast
            order.append((forecast, len(marks), marks))
            patches = {self.slots[tuple(p)] for p in offer["patches"]}
            total = offer["total"]
            if total is None:
                require(offer["ua"] is None, offer)
                rejected += 1
                continue
            # A legal reconstruction need not attain the best parse or
            # the forecast. All its patches must coexist in one actual tree.
            parses = self.realized[root, marks, total, offer["ua"]]
            require(patches and any(patches <= parse for parse in parses), offer)
            if total < best:
                best, winner = total, i
        require(order == sorted(order), order)
        require(
            all(
                v < w
                for s, v in seen.items()
                for t, w in seen.items()
                if set(t) < set(s)
            ),
            seen,
        )
        require(
            result["rejected"] == rejected == len(offers) - result["priced"], result
        )
        # A truncated proposal list cannot erase a better exact root
        # response. Restrict the exhaustive minimum by BOTH mark limits.
        chart = min(
            price
            for prices in self.minima.values()
            for marks, price in prices.items()
            if len(marks) <= min(degree, contacts)
        )
        exact = data["exact_row"]
        require(exact == result["exact_row"], result)
        if chart < best:
            require(exact is not None and 0 <= exact < result["rows"], result)
            require(
                data["winner"] is result["winner"] is None and result["total"] == chart,
                result,
            )
            require(
                witness[:2] == (data["exact_root"], tuple(data["exact_marks"]))
                and 0 < len(witness[1]) <= min(degree, contacts),
                data,
            )
            return offers
        require(exact is data["exact_root"] is None and data["exact_marks"] == [], data)
        require(
            best == result["total"] and winner == data["winner"] == result["winner"],
            result,
        )
        if winner is None:
            require(not witness[1], witness)
        else:
            pick = offers[winner]
            require(
                witness[:2] == (pick["root"], tuple(pick["marks"]))
                and pick["ua"] == result["ua"]
                and all(self.slots[tuple(p)] in witness[2] for p in pick["patches"]),
                pick,
            )
        return offers


def panel(binary, folder, trees, leaves, reference, *, dag=False):
    folder.mkdir()
    oracle = Oracle(trees, leaves, reference)
    variants = [[trees[0]], trees[1:]] if dag else [[t] for t in trees]
    files = [
        load_fixture(folder / f"{i}.pb", reference, leaves, choices)
        for i, choices in enumerate(variants)
    ]
    donors = [a for p in files[1:] for a in ("--donor", p)]

    def run(
        tag, degree=2, contacts=4, trials=512, *, combinations=1_000_000, capped=False
    ):
        exchange = tag.startswith("exchange")
        mode = "--root-exchange" if exchange else "--root-repair"
        out = folder / tag
        command = [
            binary,
            "joint",
            mode,
            "--source",
            files[0],
            *donors,
            "--out",
            out,
            "--memory-mib",
            "1024",
            "--seconds",
            "20",
        ]
        if not exchange:
            command.extend(
                [
                    "--root-degree",
                    str(degree),
                    "--root-contacts",
                    str(contacts),
                    "--root-trials",
                    str(trials),
                    "--root-combinations",
                    str(combinations),
                ]
            )
        if capped:
            command.extend(["--root-work", "1"])
        invoke(command, folder, 3 if capped else 0)
        result = json.loads((out / "RESULT.json").read_bytes())
        require(
            result["scope"] == "witness_only" and result["inputs"] == len(files), result
        )
        require(
            result["work"] <= result["settings"]["root_work"]
            and result["peak_bytes"] <= 1 << 30,
            result,
        )
        if capped:
            require(not result["verified"] and result["stop"] == "work_cap", result)
            require(
                result["total"] is result["ua"] is None
                and not (out / "witness.pb").exists(),
                result,
            )
            return
        require(result["verified"] and result["stop"] == "verified", result)
        witness = oracle.witness(out / "witness.pb", leaves, reference, result)
        if exchange:
            require(result["total"] == oracle.best, result)
            return
        require(oracle.best <= result["total"] <= oracle.baseline, result)
        offers = oracle.trace(
            out / "trace.json", result, witness, degree, contacts, trials
        )
        return result, offers

    run("exchange")
    return run


def patterns(names, *columns):
    return {n: bytes(67 if n in c else 65 for c in columns) for n in names}


def exercise(binary, root):
    # A hard star with a non-A reference and repeated leaf genotypes.
    run = panel(
        binary,
        root / "star",
        [("c", "a", "d", "b")],
        {"a": b"CT", "b": b"CT", "c": b"CC", "d": b"CG"},
        b"GA",
    )
    star, offers = run("repair")
    require(star["ua"] == 2 and not offers, star)

    # The no-contact grammar already recombines two historical root aliases.
    left = ("a", "b", "c"), (("a", "b"), "c")
    right = ("d", "e", "f"), (("d", "e"), "f")
    aliases = [(left[0], right[1]), (right[0], left[1])]
    run = panel(
        binary, root / "aliases", aliases, patterns("abcdef", "ab", "de"), b"AA"
    )
    result, offers = run("repair")
    require(result["marks"] == 0 and not offers and result["total"] == 2, result)
    run("exchange-cap", capped=True)
    run("repair-cap", capped=True)
    # A donor with the same names, length and reference but a different
    # observation must fail before any candidate is published.
    changed = patterns("abcdef", "ab", "de")
    changed["f"] = b"CC"
    bad = load_fixture(root / "changed.pb", b"AA", changed, [aliases[1]])
    for mode in ("--root-repair", "--root-exchange"):
        out = root / ("bad" + mode)
        invoke(
            [
                binary,
                "joint",
                mode,
                "--source",
                root / "aliases/0.pb",
                "--donor",
                bad,
                "--out",
                out,
            ],
            root,
            2,
        )
        require(not (out / "witness.pb").exists(), out)

    # Neither switch improves the price alone. The simultaneous pair
    # changes the optimum from five to four and removes a UA change.
    trees = [(left[0], right[0], ("p", "q"), "r"), (left[1], right[1], ("p", "r"), "q")]
    run = panel(
        binary, root / "pair", trees, patterns("abcdefpqr", "abder", "pq"), b"AA"
    )
    single, _ = run("single", 1)
    pair, offers = run("pair")
    require(
        single["total"] == 5 and pair["total"] == 4 and len(offers[0]["marks"]) == 2,
        offers,
    )

    # Each singleton saves one, but combining them loses both savings.
    # A single trial spends its entire budget on the optimistic pair.
    clash = [((("a", "c"), "b"), (("d", "f"), "e"), ("p", "q"), "r"), trees[1]]
    states = [b"GGA", b"CGA", b"GCA", b"GGA", b"GCA", b"CGA", b"AAC", b"AAC", b"CCA"]
    rows = dict(zip("abcdefpqr", states, strict=True))
    run = panel(binary, root / "clash", clash, rows, b"AAA")
    saved, offers = run("repair", 1, trials=1)
    require(
        len(offers) == 1
        and offers[0]["forecast"] == 9
        and offers[0]["total"] == saved["baseline"] == 11
        and saved["exact_row"] is not None
        and saved["total"] == 10,
        saved,
    )

    # The second edit's parent survives the first subtree replacement.
    kept = left[0], "d"
    nested = [
        ((kept, "e", "f"), "g", ("p", "q"), "r"),
        ((kept, ("e", "f")), "g", ("p", "r"), "q"),
        (left[1], "d", "e", "f", "g", ("p", "r"), "q"),
    ]
    run = panel(
        binary,
        root / "nested",
        nested,
        patterns("abcdefgpqr", "ab", "ef", "pq"),
        b"AAA",
        dag=True,
    )
    result, offers = run("repair", 1)
    require(result["total"] == 3 and offers[result["winner"]]["nested"], offers)
    limited, _ = run("limited", 1, trials=1)
    require(limited["truncated"] and limited["total"] == 3, limited)
    # One combination reaches only a single-contact price of four. The
    # degree-two chart already has a price of three for the nested pair.
    fallback, offers = run("fallback", 2, combinations=1)
    require(
        fallback["truncated"]
        and fallback["exact_row"] is not None
        and len(offers) == 1
        and offers[0]["total"] == 4
        and fallback["total"] == 3,
        fallback,
    )
    bounded, _ = run("one-contact", 2, contacts=1, combinations=1)
    require(
        bounded["exact_row"] is None
        and bounded["total"] == 4
        and bounded["winner"] == 0,
        bounded,
    )

    # A branch starting three behind the best baseline needs all four
    # independent improvements before it can win globally.
    groups = ["abc", "def", "ghi", "jkl"]
    flat = tuple(tuple(g) for g in groups)
    refined = tuple(((a, b), c) for a, b, c in groups)
    trees = [(*flat, ("p", "q"), "r"), (*refined, ("p", "r"), "q")]
    leaves = patterns("abcdefghijklpqr", "ab", "de", "gh", "jk", "pq")
    run = panel(binary, root / "quartet", trees, leaves, b"AAAAA")
    limited, _ = run("triple", 1, contacts=3)
    partial, _ = run("partial", 1, combinations=1)
    require(partial["truncated"] and partial["total"] == 6, partial)
    result, offers = run("quartet", 1)
    require(
        limited["total"] == result["baseline"] == 6 and result["total"] == 5, result
    )
    require(len(offers) == 1 and len(offers[0]["marks"]) == 4, offers)

    trees = [
        (*flat[:2], *refined[2:], ("p", "q"), "r"),
        (*refined[:2], *flat[2:], ("p", "r"), "q"),
    ]
    for i in (0, 1, 2, 8, 15, 89):
        rng = Random(i)
        alphabet = b"ACGT"[: 2 + i % 3]
        ref = bytes(rng.choice(alphabet) for _ in range(3))
        rows = {name: bytes(rng.choice(alphabet) for _ in ref) for name in leaves}
        run = panel(binary, root / f"random-{i}", trees, rows, ref)
        result, offers = run("repair")
        if i == 89:
            # Two local gains overlap. Full recomputation must overrule
            # the optimistic forecast even when it ranks first.
            require(
                offers[0]["forecast"] == 23
                and offers[0]["total"] == result["total"] == 24,
                offers,
            )


if __name__ == "__main__":
    with tempfile.TemporaryDirectory(prefix="root-repair-test-") as tmp:
        exercise(Path(sys.argv[1]).resolve(strict=True), Path(tmp))
    print("root repair and exchange passed exhaustive named-cover checks")
