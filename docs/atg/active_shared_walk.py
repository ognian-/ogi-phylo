"""Exploratory search along the full-score plateau of recovered grammar witnesses."""

import argparse
from hashlib import sha256
from pathlib import Path
from time import perf_counter

import numpy as np

from active_shared_run import evaluate
from active_shared_spr import (
    arrays,
    binary,
    enumerate_spr,
    extract,
    pack,
    regraft,
    score,
)
from frontier_actions import require, table
from memory_shared_blocks import prepare, save


def signature(t):
    if isinstance(t, int):
        return t
    return frozenset(map(signature, t))


def edge_path(parent, vertex):
    path = set()
    while vertex < len(parent) - 1:
        path.add(vertex)
        vertex = parent[vertex]
    return path


def family(nodes, shape, n):
    parent = np.empty(len(nodes), dtype=int)
    left, right, _ = arrays(shape, n)
    for v in range(n, len(nodes)):
        parent[left[v]] = parent[right[v]] = v
    return parent


def uphill_search(archive, case, count, check, first, bits, price, observations):
    """Select +1 first moves, then price every second attachment."""
    lib = archive / "shared/spr.so"
    folder = archive / "shared" / case
    nodes, moves = enumerate_spr(lib, first, bits)
    require(
        moves.min() == 0 and score(first, observations).sum() == price,
        "unexpected first improvement",
    )
    parent = family(nodes, first, len(bits) - 1)
    rng = np.random.default_rng(6799)
    ids = np.flatnonzero(moves == 1)
    rng.shuffle(ids)
    candidates = []
    for index in ids[:1024]:
        cut, target = np.unravel_index(index, moves.shape)
        distance = len(edge_path(parent, parent[cut]) ^ edge_path(parent, target))
        candidates.append((distance, cut, target))
    seen = set()
    rows = []
    evidence = {}
    for arm, proposals in (
        ("uniform", candidates),
        ("long", sorted(candidates, reverse=True)),
    ):
        paid = 0
        for distance, cut, target in proposals:
            t = regraft(first, nodes[cut], nodes[target])
            key = signature(t)
            if key in seen:
                continue
            seen.add(key)
            require(
                score(t, observations).sum() == price + 1, "not an uphill intervention"
            )
            children, response = enumerate_spr(lib, t, bits)
            best = int(response.min())
            a, b = np.unravel_index(response.argmin(), response.shape)
            winner = regraft(t, children[a], children[b])
            require(
                best <= -1 and score(winner, observations).sum() == price + 1 + best,
                "failed repayment",
            )
            rows.append(
                {
                    "case": case,
                    "arm": arm,
                    "step": paid,
                    "first_options": len(ids),
                    "cut": cut,
                    "target": target,
                    "distance": distance,
                    "second_options": np.count_nonzero(
                        response < np.iinfo(np.int32).max
                    ),
                    "repaid": np.count_nonzero(response == -1),
                    "strict": np.count_nonzero(response < -1),
                    "best": price + 1 + best,
                    "sha256": sha256(response.tobytes()).hexdigest(),
                }
            )
            if best < -1:
                evidence[f"{arm}_{paid}"] = np.stack(arrays(winner, len(bits) - 1)[:2])
                print("STRICT", case, arm, paid, flush=True)
            paid += 1
            if paid == count:
                break
        print(case, arm, paid, len(ids), flush=True)
    file = folder / f"uphill{count}.tsv"
    table(file, rows, check=check or file.exists())
    save(folder / f"uphill{count}.npz", evidence, check)


def run(archive, case, count, check, uphill=False):
    start = perf_counter()
    folder = archive / "shared" / case
    ref, tips, graphs, active, lo, _hi, _literal = prepare(archive, case)
    observations = np.vstack([*(tips[t] for t in sorted(tips)), ref])
    bits, _ = pack(observations)
    oracle, model = evaluate(archive, graphs["release"], ref, tips, active, lo)
    if case in ("d3", "d4"):
        trace = np.load(folder / "spr12.npz")["w1"]
    else:
        trace = model.trace(0, model.root)
    first = binary(extract(oracle, trace))
    if uphill:
        return uphill_search(
            archive, case, count, check, first, bits, model.full, observations
        )
    evidence = {}
    rows = []
    for arm in ("uniform", "long"):
        shape = first
        rng = np.random.default_rng(41391)
        seen = {signature(shape)}
        for step in range(count):
            price = int(score(shape, observations).sum())
            require(price <= model.full, "left plateau")
            nodes, moves = enumerate_spr(archive / "shared/spr.so", shape, bits)
            best = moves.min()
            parent = family(nodes, shape, len(tips))
            options = np.flatnonzero(moves == best)
            rng.shuffle(options)
            candidates = []
            accepted = None
            for index in options:
                cut, target = np.unravel_index(index, moves.shape)
                if target < len(nodes) - 1 and parent[cut] == parent[target]:
                    continue
                distance = len(
                    edge_path(parent, parent[cut]) ^ edge_path(parent, target)
                )
                candidates.append((distance, cut, target))
                if len(candidates) >= 32:
                    break
            if arm == "long":
                candidates.sort(reverse=True)
            for distance, cut, target in candidates:
                trial = regraft(shape, nodes[cut], nodes[target])
                label = signature(trial)
                if label not in seen:
                    accepted = trial
                    seen.add(label)
                    break
            code = sha256(moves.tobytes()).hexdigest()
            rows.append(
                {
                    "case": case,
                    "arm": arm,
                    "step": step,
                    "score": price,
                    "moves": int((moves < np.iinfo(np.int32).max).sum()),
                    "strict": int((moves < 0).sum()),
                    "neutral": int((moves == 0).sum()),
                    "best": price + int(best),
                    "cut": int(cut) if accepted else -1,
                    "target": int(target) if accepted else -1,
                    "distance": distance if accepted else 0,
                    "sha256": code,
                }
            )
            if step % 8 == 0 or price + int(best) < model.full:
                print(rows[-1], perf_counter() - start, flush=True)
            if accepted is None:
                break
            shape = accepted
            require(
                score(shape, observations).sum() == price + int(best), "actual move"
            )
            if price + int(best) < model.full:
                evidence[f"{arm}_{step}"] = np.stack(arrays(shape, len(tips))[:2])
                print("STRICT", case, arm, step, flush=True)
                break
    file = folder / f"walk{count}.tsv"
    table(file, rows, check=check or file.exists())
    save(folder / f"walk{count}.npz", evidence, check)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("case")
    cli.add_argument("--count", type=int, default=32)
    cli.add_argument("--check", action="store_true")
    cli.add_argument("--uphill", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), args.case, args.count, args.check, args.uphill)
