"""Independent decision reconstruction from the exact integer portfolio files."""

from dataclasses import dataclass
from fractions import Fraction
from itertools import combinations

import numpy as np

from frontier_actions import require
from survive_predict import ALL


@dataclass
class Panel:
    prices: np.ndarray
    weight: np.ndarray
    slots: np.ndarray
    costs: list
    ranks: list
    match: int
    paths: list


def parse(path):
    lines = path.read_text().splitlines()
    magic, a, d, t, m = lines[0].split()
    require(
        (magic, a, d) == ("portfolio1", "12", "50")
        and t in ("3", "5")
        and m in ("3", t),
        "bad model",
    )
    weights = np.array(list(map(int, lines[1].split())), dtype=np.int64)
    paths = []
    costs = []
    ranks = []
    for line in lines[2:14]:
        cost, rank, n, *files = line.split()
        require(len(files) == int(n), "wrong paths")
        paths.append(files)
        costs.append(int(cost))
        ranks.append(int(rank))
    values = np.array(
        [list(map(int, r.split())) for r in lines[14:]], dtype=np.uint64
    ).reshape(50, 12, int(t) + 1)
    return Panel(
        values[:, :, 1:].astype(np.int64),
        weights,
        values[:, :, 0],
        costs,
        ranks,
        int(m),
        paths,
    )


def fixed(panel):
    leaf = panel.prices[:, :, -1]
    expected = panel.weight @ leaf
    single = int(np.argmin(expected))
    candidates = [(int(expected[single]), (single,))]
    for a, b in combinations(range(len(ALL)), 2):
        price = panel.weight @ np.minimum(leaf[:, a], leaf[:, b])
        candidates.append((int(price), (a, b)))
    return (single,), min(candidates, key=lambda x: x[0])[1]


def pilot(panel):
    """Minimize the two-call forecast criterion, then expected calls."""
    terminal = panel.prices[:, :, -1]
    values = []
    for a in range(len(ALL)):
        groups = {}
        for donor in range(len(panel.weight)):
            label = (int(panel.slots[donor, a]), *panel.prices[donor, a, : panel.match])
            groups.setdefault(label, []).append(donor)
        total = 0
        calls = int(panel.weight.sum())
        for ids in groups.values():
            costs = terminal[ids]
            scores = panel.weight[ids] @ np.minimum(costs[:, a, None], costs)
            total += int(scores.min())
            calls += int(panel.weight[ids].sum()) if scores.min() < scores[a] else 0
        values.append((total, calls, a))
    return min(values)


def posterior(panel, actual, observed_slots, selected):
    slots = panel.slots[:, selected]
    signal = observed_slots[selected]
    keep = ((slots == 0) | (signal == 0) | (slots == signal)).all(1)
    available = bool(keep.any())
    if not available:
        keep[:] = True
    scores = panel.prices[:, selected, : panel.match]
    agreed = scores == actual[selected, : panel.match]
    for depth in reversed(range(panel.match + 1)):
        mask = keep & agreed[:, :, :depth].all((1, 2))
        if mask.any():
            return mask, depth, int(depth < panel.match or not available)
    raise ValueError("unreachable empty fallback")


def decide(panel, actual, observed_slots, proofs, first, policy):
    bellman = policy.startswith("bellman")
    insurance = policy.endswith("i")
    cap = int(policy.rstrip("i")[-1])
    selected = []
    events = []
    mask = np.ones(len(panel.weight), dtype=bool)
    stalls = 0
    insured = False
    while len(selected) < cap:
        if not selected:
            arm = (
                first
                if bellman
                else int(np.argmin(panel.weight @ panel.prices[:, :, -1]))
            )
        else:
            remaining = [a for a in range(len(ALL)) if a not in selected]
            best = int(actual[selected, -1].min())
            gains = (panel.weight * mask) @ np.maximum(0, best - panel.prices[:, :, -1])
            weighted = not bellman or len(selected) > 1
            arm = max(
                remaining,
                key=lambda a: Fraction(
                    int(gains[a]), panel.costs[a] if weighted else 1
                ),
            )
            if not gains[arm]:
                if not insurance or any(proofs[a] for a in selected):
                    break
                arm = min(remaining, key=panel.ranks.__getitem__)
                insured = True
        selected.append(arm)
        mask, depth, stall = posterior(panel, actual, observed_slots, selected)
        stalls += stall
        events.append(
            {
                "action": arm,
                "insurance": int(insured),
                "mass": int(panel.weight[mask].sum()),
                "matching": depth,
                "stalls": stalls,
                "support": sum(1 << int(i) for i in np.flatnonzero(mask)),
            }
        )
        if insured:
            break
    return events
