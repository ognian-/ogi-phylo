"""Generate one-change repairs directly from old costs and masks on historical scopes.

No withheld outcome or target clade is used in construction. This retrospective
comparison knows which historical experiment had a useful positive control.
"""

import json
from collections import Counter
from itertools import combinations
from pathlib import Path

from explicit_lift import (
    ARCHIVE,
    COHORT,
    best_refinement,
    canonical,
    closure,
    domains,
    intervals,
    laminar,
    pin,
    refine,
    score,
    skeleton,
)
from spectral_probe import deck

inventory = closure["_shape_inventory"]


def resolve(keep, full, row):
    """Refine the forced skeleton to the minimum possible price on one row."""
    branches = skeleton(keep, full.bit_count())
    state = {1 << i: m for i, m in enumerate(row["mask"])}
    for parent, kids in branches:
        state[parent] = refine(frozenset(state[k] for k in kids))[1]
    result = set(keep)
    desired = {full: row["out"]}
    for parent, kids in reversed(branches):
        states = state[parent]
        root = states & desired[parent] or states
        root &= -root
        hits = min(
            (s for s in range(1, 16) if s & root and all(s & state[k] for k in kids)),
            key=lambda s: (s.bit_count(), s),
        )
        part = {}
        for child in kids:
            selected = state[child] & hits
            val = root if selected & root else selected & -selected
            desired[child] = val
            part[val] = part.get(val, 0) | child
        result.update(c for val, c in part.items() if val != root)
    body = canonical(closure["_complete"](result, {}, full))[0]
    assert score(body, row) == best_refinement(branches, row)
    return body


def candidates(shape, rows, *, paired=False):
    old, full = canonical(shape)
    orig = set(inventory(old))
    allowed = []
    all_seeds = set()
    for r in rows:
        assert score(old, r) == r["incumbent"]
        assert (
            sum(
                2 ** ((hi ^ lo).bit_count())
                for lo, hi in intervals(r["mask"], r["out"])
            )
            <= 4096
        )
        permitted = set(domains(r))
        allowed.append(permitted)
        if permitted and r["incumbent"] > 1:
            all_seeds.update(permitted)
    proposals = {"direct": set(), "restore": set()}
    if paired:
        proposals["resolve"] = set()
    seed_sets = [(a,) for a in sorted(all_seeds)]
    if paired:
        seed_sets.extend(
            (a, b) for a, b in combinations(sorted(all_seeds), 2) if laminar(a, b)
        )
    for seeds in seed_sets:
        assert not orig.intersection(seeds)
        keep = {c for c in orig if all(laminar(c, seed) for seed in seeds)} | set(seeds)
        proposals["direct"].add(canonical(closure["_complete"](keep, {}, full))[0])
        # Every previously one-change class whose last witness has gone
        # can ask for a different clade. Most constrained first.
        requests = []
        for i, opts in enumerate(allowed):
            if rows[i]["incumbent"] != 1 or keep & opts:
                continue
            assert opts & orig
            choices = [z for z in opts if all(laminar(z, c) for c in keep)]
            if choices:
                order = sorted(
                    choices,
                    key=lambda z: (min((z ^ v).bit_count() for v in opts & orig), z),
                )
                requests.append((len(order), -rows[i]["weight"], order))
        for _, _, options in sorted(requests):
            if any(z in keep for z in options):
                continue
            for z in options:
                if all(laminar(z, c) for c in keep):
                    keep.add(z)
                    break
        proposals["restore"].add(canonical(closure["_complete"](keep, {}, full))[0])
        if paired:
            default = canonical(closure["_complete"](keep, {}, full))[0]
            branches = skeleton(keep, full.bit_count())
            prices = [best_refinement(branches, r) for r in rows]
            if (
                sum(
                    (p - r["incumbent"]) * r["weight"]
                    for p, r in zip(prices, rows, strict=True)
                )
                < 0
            ):
                loss = [
                    (score(default, r) - p) * r["weight"]
                    for p, r in zip(prices, rows, strict=True)
                ]
                assert min(loss) >= 0
                proposals["resolve"].add(
                    resolve(keep, full, rows[loss.index(max(loss))])
                )
    return proposals


def grade(proposals, rows, menu):
    def change(body):
        return sum((score(body, r) - r["incumbent"]) * r["weight"] for r in rows)

    costs = {q: change(q) for q in set.union(*proposals.values()) | menu}
    incumbent = min([0] + [costs[t] for t in menu])
    result = Counter(scopes=1)
    for label, bank in proposals.items():
        fresh = bank - menu
        best = min([0] + [costs[t] for t in bank])
        result[label + "_bodies"] += len(bank)
        result[label + "_wins"] += int(best < 0)
        result[label + "_new"] += len(fresh)
        result[label + "_strict_new"] += sum(costs[t] < 0 for t in fresh)
        result[label + "_better"] += int(best < incumbent)
        result[label + "_best"] = best
    return result, costs


def explicit():
    data = json.loads(
        pin(
            COHORT / "DATA.json",
            "72d8909989244b2bfcdc7d93ac08640a9e59a112a481ff5d53ea9d03d47268f3",
        ).read_text()
    )["datasets"]
    out = {}
    for label, d in data.items():
        stats = Counter()
        for sid, case in d["frames"].items():
            rows = case["rows"]
            offers = candidates(case["old"], rows)
            paid = candidates(case["old"], [r for r in rows if r["paid"]])
            offers["paid_only"] = paid["restore"]
            menu = {canonical(x["shape"])[0] for x in case["candidates"]}
            result, costs = grade(offers, rows, menu)
            if result["restore_better"]:
                best = min(offers["restore"], key=lambda t: (costs[t], repr(t)))
                out[sid] = {
                    "label": label,
                    "shape": best,
                    "delta": costs[best],
                    "menu": min(costs[t] for t in menu),
                    "carrier": case["scope"]["old_carrier"],
                }
                print(
                    "beat prior menu",
                    sid,
                    out[sid],
                    "same direct",
                    best in offers["direct"],
                    "same paid only",
                    best in offers["paid_only"],
                )
            for k in offers:
                del result[k + "_best"]
            stats.update(result)
        print(label, dict(stats), flush=True)

    assert json.loads(json.dumps(out)) == json.loads(
        Path(__file__).with_name("repair.json").read_text()
    )


def controls():
    print(
        "panel carrier status target [count best_delta] for "
        "direct restore pair_direct pair_restore pair_resolve"
    )
    for name in ("FROZEN-59442", "EARLY", "EARLY-WIDE", "LATE", "PLATEAU"):
        ref = ARCHIVE / (
            f"late-arity-and-bundles/quotient/{name}-REFERENCE.json"
            if name != "PLATEAU"
            else "spectral-raised-cap-late/exact/PROSPECTIVE-59434-ACTIVE-QUOTIENT.json"
        )
        basis = json.loads(ref.read_text())
        cases = deck(ARCHIVE, basis["deck"])
        for check in basis["scopes"]:
            case = cases[check["scope"]]
            rows = [
                {"mask": m, "out": o, "incumbent": v, "weight": 1}
                for _, m, o, v, _, _ in case["terms"]
            ]
            assert (
                sum(r["incumbent"] for r in rows)
                + case["absolute_fixed_connector_offset"]
                == case["incumbent"]
            )
            offers = candidates(case["old_shape"], rows)
            result, costs = grade(offers, rows, set())
            paired = candidates(case["old_shape"], rows, paired=True)
            pair_result, pair_cost = grade(paired, rows, set())
            target = check["whole_score"] - case["incumbent"]
            if check["status"] == "complete":
                assert min(pair_result[k + "_best"] for k in paired) >= target
            print(
                name,
                case["carrier"],
                check["status"],
                target,
                *(
                    r[k + "_" + end]
                    for r in (result, pair_result)
                    for k in (offers if r is result else paired)
                    for end in ("bodies", "best")
                ),
            )
            if case["carrier"] in (15265, 4121):
                if case["carrier"] == 15265:
                    offers, costs = paired, pair_cost
                for k, bank in offers.items():
                    for t in sorted(bank, key=repr):
                        if costs[t] < 0:
                            delta = {
                                orig[0]: score(t, r) - r["incumbent"]
                                for r, orig in zip(rows, case["terms"], strict=True)
                                if score(t, r) != r["incumbent"]
                            }
                            print(k, t, delta)


if __name__ == "__main__":
    if not __debug__:
        raise RuntimeError("Enable assertions")
    controls()
    explicit()
