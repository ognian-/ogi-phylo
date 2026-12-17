"""Reproduce the d10 E>=5 proof from the earlier path kit and a class-packing proof."""

import json
from argparse import ArgumentParser
from itertools import combinations
from pathlib import Path
from tempfile import TemporaryDirectory

from reach_records import columns, data
from reversals_branch_after import partitions
from reversals_dual_verify import extract
from reversals_layers import verify as prior


def require(test, reason):
    if not test:
        raise ValueError(reason)


def unique(pairs):
    result = dict(pairs)
    require(len(pairs) == len(result), "duplicate proof key")
    return result


def natural(x, bound):
    require(type(x) is int and 0 <= x < bound, "coordinate out of range")
    return x


def row(v, n):
    require(type(v) is list and len(v) == n, "wrong number of entries")
    return v


def replay(raw, x, labels, proof):
    """Use only previously proved equalities. A merge consumes its witness first."""
    sites = len(raw)
    tips = len(raw[0])
    comparisons = 0
    require(type(proof) is list and 0 < len(proof) <= sites * tips, "trace length")
    for index, step in enumerate(proof):
        require(
            type(step) is dict and set(step) == {"site", "merge", "paths", "links"},
            "step",
        )
        target = natural(step["site"], sites)
        merge = step["merge"]
        require(
            type(merge) is bool and merge == (index + 1 < len(proof)), "terminal step"
        )
        cap = len(set(raw[target])) - 1 + x[target]
        n = cap if merge else cap + 1
        require(1 <= n <= tips, "site budget")
        paths = row(step["paths"], n)

        def pair(a, b, target=target):
            return tuple(sorted((labels[target][a], labels[target][b])))

        for i, path in enumerate(paths):
            a, b = (natural(t, tips) for t in row(path, 2))
            require(labels[target][a] != labels[target][b], "path has already merged")
            require(
                (raw[target][a] == raw[target][b]) == (merge and i == n - 1),
                "endpoint states",
            )
        links = row(step["links"], n * (n - 1) // 2)
        for (one, two), link in zip(combinations(paths, 2), links, strict=True):
            a, b, u, v, chain = row(link, 5)
            for t in (a, b, u, v):
                natural(t, tips)
            # Changing representatives inside either endpoint component
            # preserves the target-site mutation edges crossed by the path.
            require(
                sorted((pair(*one), pair(*two))) == sorted((pair(a, b), pair(u, v))),
                "unproved representative",
            )
            require(len({a, b, u, v}) == 4, "overlapping representatives")
            require(type(chain) is list and 0 < len(chain) < tips, "avoiding chain")
            current = u
            for hop in chain:
                s, t = row(hop, 2)
                natural(s, sites)
                natural(t, tips)
                require(
                    current != t
                    and labels[s][a] == labels[s][b]
                    and labels[s][current] == labels[s][t]
                    and raw[s][a] != raw[s][current],
                    "missing disjointness",
                )
                current = t
            require(current == v, "incomplete avoidance path")
            comparisons += 1
        if merge:
            a, b = paths[-1]
            # The c-1 other paths charge at least one transition each.
            # A same-state path cannot use exactly one transition.
            prior_labels = labels[target]
            old, new = prior_labels[a], prior_labels[b]
            labels[target] = [new if v == old else v for v in prior_labels]
    return comparisons


def obligations(source, claim, anchor, previous):
    proof = json.loads(claim.read_bytes(), object_pairs_hook=unique)
    result = json.loads(previous.read_bytes())
    basis = list(map(int, anchor.read_text().split()))
    raw = columns(*data(source / "source.pb"))
    require(len(raw) == len(basis) == 667 and len(raw[0]) == 298, "sample size")
    ids = result["E4"]
    require(
        len(ids) == len(set(ids)) == 14
        and type(proof) is dict
        and set(proof) == set(map(str, ids)),
        "wrong obligation set",
    )
    X = []
    for move in result["unresolved"]:
        x = basis.copy()
        for i, s in enumerate(row(move, 9)):
            x[natural(s, 667)] += 1 if i < 4 else -1
        require(
            min(x) >= 0
            and sum(x) == 253
            and sum(max(v - w, 0) for v, w in zip(x, basis)) == 4,
            "E4 assignment",
        )
        X.append(x)
    checks = steps = 0
    for k, x, labels in zip(ids, X, partitions(raw, extract([source]), X), strict=True):
        trace = proof[str(k)]
        count = replay(raw, x, labels, trace)
        print(
            k,
            "steps",
            len(trace),
            "checks",
            count,
            "reject_site",
            trace[-1]["site"] + 1,
            flush=True,
        )
        checks += count
        steps += len(trace)
    print(
        "verified",
        len(ids),
        "vectors",
        steps,
        "steps",
        checks,
        "pair checks",
        flush=True,
    )
    return steps, checks


def verify(bundle, binary, work, claim):
    require(__debug__, "run without -O")
    prior(bundle, binary, work)
    obligations(bundle, claim, work / "site629.txt", work / "post.json")
    print("Every d10 tree costing 628 has E >= 5 relative to the verified 629 anchor.")


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    cli.add_argument("bundle", type=Path)
    cli.add_argument("binary", type=Path)
    cli.add_argument("proof", type=Path, nargs="?")
    a = cli.parse_args()
    with TemporaryDirectory() as work:
        verify(
            a.bundle.resolve(),
            a.binary.resolve(),
            Path(work),
            (a.proof or a.bundle / "classes.json").resolve(),
        )
