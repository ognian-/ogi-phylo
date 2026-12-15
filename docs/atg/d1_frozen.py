"""Price-selection controls on the historical finite menus. Held rows only enter grades."""

import argparse
import json
from collections import Counter, defaultdict
from math import comb
from pathlib import Path
from time import process_time

import numpy as np
from d1_contacts import dump
from explicit_lift import COHORT, canonical, pin, score


def ranks(costs, mult):
    # Order larger utility first. Signed ranking can be negative.
    c = np.asarray(costs, dtype=np.int64)
    excess = c - c.min(axis=1, keepdims=True)
    yield "signed", -(np.asarray(mult, dtype=np.int64) @ c)
    yield "support", (excess == 0).sum(axis=0)
    for t in (0, 0.5):
        f = (excess == 0).astype(float) if not t else t**excess
        # Score one complete option by sum of its products over distinct
        # unordered triples of paid classes. Include aliases at their original
        # option IDs. Weighted signed costs are a separate direct control.
        s = f.sum(axis=0)
        yield (
            f"intersection-{t}",
            (s**3 - 3 * s * (f * f).sum(axis=0) + 2 * (f**3).sum(axis=0)) / 6,
        )
        if len(f) < 2:
            raw = truncated = np.zeros(f.shape[1])
        else:
            gram = f.T @ f
            hh = (gram**2 - (f * f).T @ (f * f)) / 2
            # H[:,a]^T M F[:,a] and its rank-two analogue. Keep all k.
            left = hh @ f.T
            h = f[np.triu_indices(len(f), 1)[0]] * f[np.triu_indices(len(f), 1)[1]]
            assert np.allclose(h.T @ h, hh)
            values, vectors = np.linalg.eigh(f @ left)
            retained = vectors[:, (values > 1e-8) & (values >= values[-2] - 1e-8)]
            raw = (left * f.T).sum(axis=1)
            truncated = ((left @ retained) * (f.T @ retained)).sum(axis=1)
        yield f"lift-{t}", raw
        yield f"lift-two-{t}", truncated


def chance(order, strict, k):
    """Probability of finding one strict body, uniform ties at the cutoff."""
    if not strict.any():
        return 0.0
    k = min(k, len(order))
    cutoff = sorted(order, reverse=True)[k - 1]
    if np.any((order > cutoff) & strict):
        return 1.0
    ties = order == cutoff
    take = k - int((order > cutoff).sum())
    return 1 - comb(int((ties & ~strict).sum()), take) / comb(int(ties.sum()), take)


def scope(frame, grade):
    rows = frame["rows"]
    bodies = [canonical(c["shape"])[0] for c in frame["candidates"]]
    old = bodies.index(canonical(frame["old"])[0])
    paid = [r for r in rows if r["paid"]]
    held = [r for r in rows if not r["paid"]]
    n = len(bodies)
    by_price = defaultdict(list)
    by_mask = defaultdict(list)
    for i, r in enumerate(paid):
        # A local work key can be shared without transferring its exterior.
        by_mask[tuple(r["mask"]), r["out"]].append(i)
    p = np.asarray(
        [[score(t, r) for t in bodies] for r in paid], dtype=np.int64
    ).reshape(len(paid), n)
    for a in range(n):
        by_price[tuple(p[:, a])].append(a)
    policies = {"uniform": np.zeros(n)}
    if paid:
        policies.update(ranks(p, [r["weight"] for r in paid]))
    else:
        raise ValueError("unscored menu requires an explicit abstention")
    # Reveal held observations after forming every ordering.
    h = np.asarray(
        [[score(t, r) for t in bodies] for r in held], dtype=np.int64
    ).reshape(len(held), n)
    c = np.vstack([p, h])
    mult = np.array([r["weight"] for r in paid + held], dtype=np.int64)
    assert c[:, old].tolist() == [r["incumbent"] for r in paid + held]
    assert all(r["weight"] == len(r["positions"]) for r in paid + held)
    totals = mult @ c
    deltas = totals - totals[old]
    assert deltas.min() == grade["exact_value"]
    # One exhaustive role. Integer numerators for a simultaneous zero-sum
    # adjustment have exact common denominator len(rows).
    prices = c * mult[:, None]
    adjusted = prices - prices.min(axis=1, keepdims=True)
    step = adjusted.sum(axis=0) - len(c) * adjusted
    assert np.all(step.sum(axis=0) == 0)
    assert (len(c) * prices + step).min(axis=1).sum() == len(c) * totals.min()
    keep = np.arange(n) != old
    strict = deltas[keep] < 0
    stats = Counter(
        menus=1,
        bodies=n,
        held_cells=h.size,
        paid_cells=p.size,
        classes=len(c),
        paid_classes=len(paid),
        mask_keys=len(by_mask),
        price_aliases=n - len(by_price),
        paid_groups_split_by_held=sum(
            len(set(deltas[g])) > 1 for g in by_price.values()
        ),
        strict_menus=int(strict.any()),
    )
    if strict.any():
        for label, order in policies.items():
            for k in (1, 3, 8):
                stats[f"{label}@{k}"] = chance(np.round(order[keep], 8), strict, k)
    return stats


def sequence():
    from implicit_lift import (
        Deck,
        block,
        checked,
        compatible,
        exact,
        marginal,
        read,
        select,
    )

    lock = json.loads((COHORT / "SOURCE-LOCK.json").read_text())["frames"]["d4-late"]
    sites = select(lock, "historical")
    d = Deck(checked(lock["source"]), sites)
    floor, groups, through, _ = marginal(d)
    old = compatible(d, through)
    truth, _, _ = exact(d)
    four = read("d4-late", "SOURCE-GRADE")["four_block"][
        "fixed_reference_original_columns"
    ]
    ix = tuple(sites.index(i) for i in four)
    base = sum(floor[i] for i in ix)
    pairings = [
        (
            block(truth, (ix[0], j)),
            block(truth, tuple(i for i in ix if i not in (ix[0], j))),
        )
        for j in ix[1:]
    ]
    one = base + max(block(group, ix) for group in groups.values())
    result = base, sum(pairings[0]), one, base + block(old, ix), block(truth, ix)
    assert result == (325, 330, 331, 332, 333), result
    assert pairings[0] == (175, 155) and pairings[2] == (167, 164)
    return {
        "historical": result,
        "pairings": pairings,
        "sites": four,
        "best_disjoint": max(map(sum, pairings)),
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("out", type=Path)
    start = process_time()
    args = parser.parse_args()
    data = json.loads(
        pin(
            COHORT / "DATA.json",
            "72d8909989244b2bfcdc7d93ac08640a9e59a112a481ff5d53ea9d03d47268f3",
        ).read_text()
    )["datasets"]
    grades = json.loads(
        pin(
            COHORT / "GRADE.json",
            "66af0f10a072af913757d5f40e3aa9edd656b790be7063e7fce8f8d016fddff1",
        ).read_text()
    )["result"]
    by_owner = {}
    aggregate = Counter()
    for name, dataset in data.items():
        total = Counter()
        for sid, frame in dataset["frames"].items():
            total.update(scope(frame, grades[name]["scopes"][sid]))
        aggregate.update(total)
        by_owner[name] = total
        print(name, total, flush=True)
    assert aggregate["menus"] == 74 and aggregate["strict_menus"] == 13
    assert aggregate["held_cells"] + aggregate["paid_cells"] == 152773
    dump(
        args.out,
        {
            "owners": by_owner,
            "aggregate": aggregate,
            "d4_late": sequence(),
            "cpu": process_time() - start,
        },
    )


if __name__ == "__main__":
    main()
