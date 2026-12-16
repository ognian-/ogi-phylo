"""Recompute the finite decision problem by direct minimization over actions."""

import subprocess
from collections import defaultdict
from dataclasses import dataclass
from fractions import Fraction

import numpy as np

from frontier_actions import require
from next_policy_choice import Panel, posterior


@dataclass
class Advice(Panel):
    proof: np.ndarray
    risk: np.ndarray
    joint: bool


def parse(path):
    header, weights, *lines = path.read_text().splitlines()
    magic, dimensions = header.split(maxsplit=1)
    require(
        magic in ("portfolio1", "portfolio2") and dimensions == "12 50 5 5", "model"
    )
    masses = np.array(list(map(int, weights.split())))
    require(
        masses.shape == (50,) and masses.min() > 0 and masses.sum() == 120, "weights"
    )
    costs, ranks, files = [], [], []
    for line in lines[:12]:
        cost, rank, count, *names = line.split()
        require(len(names) == int(count), "action literals")
        costs.append(int(cost))
        ranks.append(int(rank))
        files.append(names)
    joint = magic == "portfolio2"
    entries = [list(map(int, r.split())) for r in lines[12:]]
    require(
        len(entries) == 600 and all(len(row) == 6 + 2 * joint for row in entries),
        "forecast width",
    )
    v = np.array(entries, dtype=np.uint64).reshape(50, 12, -1)
    zero = np.zeros((50, 12), dtype=np.int64)
    return Advice(
        v[:, :, 1:6].astype(np.int64),
        masses,
        v[:, :, 0],
        costs,
        ranks,
        5,
        files,
        v[:, :, 6].astype(np.int64) if joint else zero,
        v[:, :, 7].astype(np.int64) if joint else zero,
        joint,
    )


def criteria(p, bellman):
    last = p.prices[:, :, -1]
    if not bellman:
        return [(int(v), 0) for v in p.weight @ last]
    # First action determines a partition. For each cell minimize the
    # expected better price of that action and a common reply, including
    # repeating the first action as the option of stopping.
    choices = []
    for a in range(last.shape[1]):
        cells = defaultdict(list)
        for i in range(len(p.weight)):
            cells[(int(p.slots[i, a]), *p.prices[i, a, : p.match])].append(i)
        score = 0
        calls = int(p.weight.sum())
        for ids in cells.values():
            sub = last[ids]
            costs = p.weight[ids] @ np.minimum(sub, sub[:, [a]])
            score += int(costs.min())
            if costs[a] > costs.min():
                calls += int(p.weight[ids].sum())
        choices.append((score, calls))
    return choices


def decide(p, actual, signal, proofs, policy):
    bellman = policy.startswith("bellman")
    cap = int(policy.rstrip("i")[-1])
    selected, events, opportunities = [], [], []
    mask = np.ones(len(p.weight), dtype=bool)
    stalls = 0
    insured = False
    while len(selected) < cap:
        have_proof = any(proofs[i] for i in selected)
        remain = [j for j in range(len(p.costs)) if j not in selected]
        mass = p.weight * mask
        proof = mass @ p.proof if not have_proof else np.zeros(len(p.costs), dtype=int)
        risk = mass @ p.risk
        if not selected:
            primary = criteria(p, bellman)
        else:
            best = actual[selected, -1].min()
            gain = mass @ np.maximum(0, best - p.prices[:, :, -1])
            weighted = not bellman or len(selected) > 1
            primary = [
                (-Fraction(int(g), c if weighted else 1), 0)
                for g, c in zip(gain, p.costs, strict=True)
            ]
            if not max(gain[j] for j in remain):
                if have_proof or not policy.endswith("i"):
                    break
                insured = True
                remain = [j for j in remain if p.ranks[j]]
                if not remain:
                    break
        if not insured:
            optimum = min(primary[j] for j in remain)
            remain = [j for j in remain if primary[j] == optimum]
        tie = [j for j in remain if proof[j] == max(proof[k] for k in remain)]
        j = min(tie, key=lambda k: (risk[k], p.ranks[k] if insured else 0, k))
        opportunities.append(
            (
                len(remain) > 1,
                len(tie) < len(remain),
                any(risk[k] > risk[j] for k in tie),
            )
        )
        selected.append(j)
        mask, depth, stall = posterior(p, actual, signal, selected)
        stalls += stall
        events.append(
            {
                "action": j,
                "insurance": int(insured),
                "mass": int(p.weight[mask].sum()),
                "matching": depth,
                "stalls": stalls,
                "support": sum(1 << int(i) for i in np.flatnonzero(mask)),
                "proof": int(proofs[j]),
                "slot": int(signal[j]),
                **{f"score_{k}": int(v) for k, v in enumerate(actual[j])},
                "total": int(actual[j, -1]),
            }
        )
        if insured:
            break
    return events, np.asarray(opportunities, dtype=int).sum(axis=0).tolist()


def command(exe, file, observed, policy, joint):
    return [
        exe,
        "joint",
        "--portfolio-replay",
        file,
        observed,
        policy.rstrip("i")[-1],
        *(["--bellman"] if policy.startswith("bellman") else []),
        *(["--insurance"] if policy.endswith("i") else []),
        *(["--joint-steering"] if joint else []),
    ]


def audit(exe, file, observed, policy, joint, expected):
    cmd = command(exe, file, observed, policy, joint)
    result = subprocess.run(
        cmd, check=False, capture_output=True, text=True, timeout=10
    )
    require(result.returncode == 0, (cmd, result.stderr))
    calls = 0
    work = 0
    stop = None
    for line in result.stdout.splitlines():
        label, *fields = line.split()
        row = {k: int(v) for k, v in (w.split("=") for w in fields)}
        require(stop is None and len(row) == len(fields), "malformed transcript")
        if label == "portfolio_stop":
            stop = row
        else:
            require(
                label == "portfolio_call"
                and calls < len(expected)
                and row["work"] > work,
                "call count",
            )
            work = row.pop("work")
            require(row == expected[calls], (cmd, calls, row, expected[calls]))
            calls += 1
    best = min(expected, key=lambda row: row["total"])
    require(
        stop
        and stop["calls"] == calls == len(expected)
        and stop["best_total"] == best["total"]
        and stop["best_action"] == best["action"]
        and stop["slot_work"] == 0
        and stop["work"] >= work > 0,
        "incorrect terminal summary",
    )
    return stop["work"], result.stdout
