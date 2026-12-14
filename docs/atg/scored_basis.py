"""Static first-batch diagnostic on the frozen menus in spectral-triplet-acquisition.

Rank by expected reciprocal position under a shared scalar logistic shock.
Input = paid pair results and pre-purchase geometry. Grade only after ranking.
"""

import json
from collections import defaultdict
from fractions import Fraction as F
from hashlib import sha256
from itertools import pairwise
from pathlib import Path

from spectral_probe import deck, evaluate, load

ROOT = Path(__file__).resolve().parents[3] / "ogi-phylo-results"
FOLDER = ROOT / "spectral-triplet-acquisition"


def features(common):
    cases = deck(ROOT, common["deck"])
    states = {row["id"]: row for row in common["states"]}
    axes = {}
    groups = defaultdict(list)
    for act in common["actions"]:
        groups[act["numeric_id"]].append(act)
    columns = {}
    for key, actions in groups.items():
        merit = cost = pressure = 0
        roles = set()
        rescue = False
        for act in actions:
            scope = act["scope"]
            state = states[scope]
            terms = {row[0]: row for row in cases[scope]["terms"]}
            selected = set(act["originals"])
            # Same direct pressure as the archived single-route rule, times 20.
            (lower,) = state["paid_lower"].values()
            (debit,) = act["paid_partition"].values()
            room = sum(terms[j][3] - terms[j][5] for j in selected)
            protection = sum(terms[j][4] - terms[j][3] for j in selected)
            merit += 20 * max(0, room - debit) + 4 * protection + 3 * (state["best_paid"] - lower)
            pressure = max(pressure, room)
            cost += round(6 * act["estimated_cost"])
            roles.add((scope, 0))
            for pair in state["pair_receipts"]:
                if not set(pair["originals"]) < selected:
                    continue
                (other,) = selected.difference(pair["originals"])
                (quote,) = pair["routes"]
                harm = quote["per_original_delta"].get(str(other), 0)
                if harm > 0 and quote["whole_score"] - harm < state["best_paid"]:
                    roles.add((scope, other))
                    rescue = True
        vector = sum(1 << axes.setdefault(role, len(axes)) for role in sorted(roles))
        assert vector and merit > 0 and cost > 0
        columns[key] = (
            F(merit, cost),
            int(rescue),
            vector,
            pressure,
            sha256(repr(("triplet eager policy", key)).encode()).hexdigest(),
        )
    return columns, {key: {act["scope"] for act in actions} for key, actions in groups.items()}


def basis_first(order, columns):
    pivots, take, skip = {}, [], []
    for q in order:
        v = columns[q][2]
        while v:
            b = v.bit_length()
            if b not in pivots:
                pivots[b] = v
                take.append(q)
                break
            v ^= pivots[b]
        if not v:
            skip.append(q)
    return take + skip, len(take)


def rank(columns, cover):
    def order(u):
        def priority(q):
            merit, shock, _, pressure, tie = columns[q]
            return -merit * (u if shock else 1 - u), -pressure, tie

        return sorted(columns, key=priority)

    # u is uniform. exp(logistic) = u/(1-u). Integrate at every change of order.
    static = order(F(1, 2))
    basis, dimension = basis_first(static, columns)
    priority = sorted(static, key=lambda q: -columns[q][1])

    def distinct(plan):
        used, hits, rest = set(), [], []
        for key in plan:
            (hits if cover[key] - used else rest).append(key)
            used.update(cover[key])
        return hits + rest

    lines = defaultdict(set)
    for a, x, *_ in columns.values():
        lines[x].add(a)
    cuts = sorted({F(0), F(1)} | {a / (a + b) for a in lines[0] for b in lines[1]})
    averages = {key: defaultdict(F) for key in ("shared", "shared_basis")}
    for lo, hi in pairwise(cuts):
        seq = order((lo + hi) / 2)
        for key, ranking in (("shared", seq), ("shared_basis", basis_first(seq, columns)[0])):
            for i, q in enumerate(ranking, 1):
                averages[key][q] += (hi - lo) / i
    return {
        "direct": static,
        "distinct": distinct(static),
        "rescue": priority,
        "rescue_distinct": distinct(priority),
        "basis": basis,
        **{name: sorted(static, key=av.get, reverse=True) for name, av in averages.items()},
    }, dimension


def run(cohort, screen):
    raw = (FOLDER / (cohort + "-COMMON.json")).read_bytes()
    common = json.loads(raw)
    if screen:
        cases = deck(ROOT, common["deck"])
        requests = defaultdict(set)
        for a in common["actions"]:
            requests[a["scope"]].add(tuple(a["originals"]))
        kept = {}
        for state in common["states"]:
            scope = state["id"]
            if scope in requests:
                kept[scope] = evaluate(cases[scope], state["best_paid"], requests[scope])[2][
                    "sides"
                ]
        common["actions"] = [
            a for a in common["actions"] if tuple(a["originals"]) in kept[a["scope"]]
        ]
    columns, cover = features(common)
    plans, dimension = rank(columns, cover)
    print(
        cohort,
        "screen",
        screen,
        "keys",
        len(columns),
        "rank",
        dimension,
        "rescue",
        sum(x[1] for x in columns.values()),
    )
    # Outcomes come only from the complete registered grade, with every alias included.
    labels = load(FOLDER / (cohort + "-GRADE.json"))
    assert labels["common"]["sha256"] == sha256(raw).hexdigest()
    paid = {r["id"]: r["best_paid"] for r in common["states"]}
    cost = defaultdict(int)
    strict = defaultdict(set)
    cold = set()
    for row in labels["complete_live_registered_grade"]:
        key, scope = row["numeric_id"], row["scope"]
        assert row["status"] == "exact"
        (route,) = row["routes"]
        if row["cold"]:
            assert key not in cold
            cold.add(key)
        cost[key] += sum(row["work"].values())
        if route["whole_score"] < paid[scope]:
            assert not screen or tuple(row["originals"]) in kept[scope]
            strict[key].add(scope)
    assert columns.keys() <= cold
    if not screen:
        assert columns.keys() == cold
    if not columns:
        return
    for arm, plan in plans.items():
        seen = set()
        cumulative = 0
        first = None
        found = []
        charged = []
        budget = iter([10000, 25000, 50000, 100000])
        cap = next(budget)
        for pos, key in enumerate(plan, 1):
            cumulative += cost[key]
            while cap is not None and cumulative > cap:
                charged.append(len(seen))
                cap = next(budget, None)
            seen.update(strict[key])
            if seen and first is None:
                first = pos
            if pos in (5, 10, 20, len(plan)):
                found.append(len(seen))
        charged.extend([len(seen)] * (4 - len(charged)))
        print(
            arm,
            "first",
            first,
            "at 5/10/20/all",
            found,
            "by quote work",
            charged,
            "full work",
            cumulative,
            "vs direct changes",
            sum(a != b for a, b in zip(plan, plans["direct"])),
        )


if __name__ == "__main__":
    if not __debug__:
        raise RuntimeError("Run with assertions enabled")
    for gated in (False, True):
        for case in ("early-dev", "early-held", "late-held"):
            run(case, gated)
