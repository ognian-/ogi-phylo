"""Public rank probe and paid routing, checked against exhaustive tiny grammars."""

import json
import sys
import tempfile
from itertools import combinations
from math import sqrt
from pathlib import Path

from joint_cli import invoke, replay
from joint_g4 import run
from repl import require
from root_expand import write_inputs
from root_repair import Oracle, patterns
from route import hub_fixture, predictor, route_features, uphill_fixture

BUDGET = 12_000_000
PILOT = 3_000_000


def planted(*, competing=False, bonus=0, singles=False):
    """Three voters at one pivot. A competing voter can use the same slot."""
    trees, leaves, ref = hub_fixture(competing=competing)
    # This column only rewards switching voters 0,1 and the pivot together,
    # giving an indefinite conditional matrix when repeated twice.
    cols = ["acdfghijlst"] * bonus
    if singles:
        # A dormant alternative gets four votes from independently improving
        # singletons. Only the three-vote pivot has positive mixed gains.
        groups = ["abc", "def", "ghi", "jkl"]
        for i in range(4):
            col = "".join(g[::2] if j == i else g for j, g in enumerate(groups))
            cols.extend([col] * (2 if i < 3 else 1))
        cols.extend(["pq"] * 10)
    extra = patterns(leaves, *cols)
    return trees, {k: v + extra[k] for k, v in leaves.items()}, ref + b"A" * len(cols)


def one_voter():
    groups = ["abc", "def"]
    first = (*map(tuple, groups), ("p", "q"), "r")
    second = (*(((a, b), c) for a, b, c in groups), ("p", "r"), "q")
    cols = ["abder", "pq", "pq", *groups, "pqr", "defpqr"]
    return [first, second], patterns("abcdefpqr", *cols), b"A" * len(cols)


def fields(row, **expected):
    require(all(row[k] == v for k, v in expected.items()), (expected, row))


def check_chart(row, data, spectrum, panel=8, hub="votes"):
    """Price every complete parse independently, including support omissions."""
    oracle = Oracle(*data)
    marks = range(oracle.counts[1])

    def cost(*enabled):
        return min(
            c for _, m, c, _ in oracle.prices.values() if set(m).issubset(enabled)
        )

    base = cost()
    pairs = list(combinations(marks, 2))
    strict = [(a, b) for a, b in pairs if cost(a, b) < min(cost(a), cost(b))]
    best = min(cost(*p) for p in pairs)
    fields(
        row,
        complete=True,
        hub_policy=hub,
        partitions=oracle.counts[0],
        marks=oracle.counts[1],
        roots=len(oracle.roots),
        baseline=base,
        cheapest=best,
        root_gain=base - best,
        single_gain=base - min(map(cost, marks)),
        singles=sum(cost(i) < base for i in marks),
        strict=len(strict),
        joint_only=sum(cost(i) == cost(j) == base for i, j in strict),
    )
    for k in ("cheapest", "baseline", "incumbent"):
        require(0 < row["at_" + k] <= row["near_" + k] <= row["root_replies"], row)
    # Structural counts are measured before tied-state dominance or merging.
    sizes = [len(m) for _, m, _, _ in oracle.prices.values()]
    for key, degree in (
        ("observed", 0),
        ("degree2", 2),
        ("wide", 4),
        ("exchange", len(marks)),
    ):
        require(
            row["structure"][key + "_bits"]
            == sum(n <= degree for n in sizes).bit_length(),
            row,
        )

    def gain(i, h):
        return cost(h) - cost(i, h)

    def lift(i, h):
        return max(0, cost(i) + cost(h) - cost(i, h) - base)

    def key(h):
        return (
            sum(lift(i, h) for i in marks) if hub == "interaction" else 0,
            sum(gain(i, h) > 0 for i in marks),
            sum(gain(i, h) for i in marks),
            -h,
        )

    h = max(marks, key=key)
    _, votes, total, _ = key(h)
    ids = sorted((i for i in marks if gain(i, h)), key=lambda i: (-gain(i, h), i))[
        :panel
    ]
    gains = [gain(i, h) for i in ids]
    matrix = [
        [
            gain(i, h) if i == j else cost(h, i, j) - cost(h, i) - cost(h, j) + cost(h)
            for j in ids
        ]
        for i in ids
    ]
    n = len(ids)
    fields(
        row,
        hub=h if n else None,
        hub_cost=cost(h) if n else None,
        votes=votes,
        vote_gain=total,
        lift=sum(lift(i, h) for i in marks),
        complements=sum(lift(i, h) > 0 for i in marks),
        ids=ids,
        gains=gains,
        matrix=[list(map(str, r)) for r in matrix],
        stop="no_hub" if not n else "degenerate" if n == 1 else "complete",
    )
    picks, predicted = [], []
    for _ in range(min(n, 3)):
        value, neg_mark = max(
            (gains[i] - sum(matrix[i][j] for j in picks), -ids[i])
            for i in range(n)
            if i not in picks
        )
        if value <= 0:
            break
        picks.append(ids.index(-neg_mark))
        predicted.append(value)
    fields(
        row,
        count=n,
        chosen=len(picks),
        picks=[ids[i] for i in picks],
        predicted=predicted,
    )

    # Closed-form spectra for these planted matrices, no numerical dependency.
    rank = sum(x != 0 for x in spectrum)
    fields(
        row,
        rank=rank,
        modular=rank,
        positive=sum(x > 0 for x in spectrum),
        negative=sum(x < 0 for x in spectrum),
        mass=sum(gains),
        distinct=len(set(map(tuple, matrix))),
    )
    if n:
        squares = [x * x for x in spectrum]
        fields(
            row,
            participation_ppm=round(
                1e6 * sum(squares) ** 2 / sum(x * x for x in squares)
            ),
            stable_ppm=round(1e6 * sum(squares) / max(squares)),
            largest_ppm=round(1e6 * max(squares) / sum(squares)),
        )


def diagnostics(binary, root):
    root.mkdir()

    def call(name, data, work=PILOT, code=0, *options):
        src, donor = write_inputs(root, data, dag=True)
        out = root / name
        invoke(
            [
                binary,
                "joint",
                "--root-repair",
                "--source",
                src,
                "--donor",
                donor,
                "--out",
                out,
                "--rank-work",
                str(work),
                *options,
            ],
            root,
            code,
        )
        require(not (out / "witness.pb").exists(), out)
        result = json.loads((out / "RESULT.json").read_bytes())
        fields(result, scope="diagnostic", verified=False, total=None, ua=None)
        row = result["rank"]
        fields(row, complete=code == 0, allowance=work)
        require(row["work"] <= work, row)
        return row

    for name, data, spectrum, panel, hub in [
        ("none", uphill_fixture(), [], 8, "votes"),
        ("one", one_voter(), [1], 8, "votes"),
        ("independent", planted(), [1, 1, 1], 8, "votes"),
        ("overlap", planted(competing=True), [2, 1, 1, 0], 8, "votes"),
        ("signed", planted(bonus=2), [3, 1, -1], 8, "votes"),
        ("truncated", planted(bonus=2), [3, -1], 2, "votes"),
        (
            "mixed",
            planted(competing=True, bonus=2),
            [1 + sqrt(5), 1 - sqrt(5), 1, 1],
            12,
            "votes",
        ),
        (
            "ambient",
            planted(singles=True),
            [1 + sqrt(12), 1 - sqrt(12), 1, 1],
            8,
            "votes",
        ),
        ("interaction", planted(singles=True), [3, 3, 3], 8, "interaction"),
    ]:
        row = call(name, data, PILOT, 0, "--rank-panel", str(panel), "--rank-hub", hub)
        check_chart(row, data, spectrum, panel, hub)
    used = row["work"]
    row = call("exact", data, used, 0, "--rank-hub", hub)
    require(row["work"] == used, row)
    cut = call("in-chart", data, row["prefix_work"] - 1, 3, "--rank-hub", hub)
    fields(cut, prefix_work=cut["work"], grammar_work=row["grammar_work"], probe_work=0)
    require(0 < cut["base_work"] < row["base_work"], cut)
    for work in (1, used - 1):
        capped = call("cap" + str(work), data, work, 3, "--rank-hub", hub)
        check_features({"rank": capped, "features": [0] * 12})


def model(scores=(1, 1, 0), costs=(0, 0, 0), margin=0, slopes=None):
    raw = [margin]
    for i, (cost, score) in enumerate(zip(costs, scores, strict=True)):
        weights = [0] * 48
        if slopes:
            for index, value in slopes[i].items():
                weights[index] = value
        raw.extend([cost, score, *weights])
    return "r1," + ",".join(map(str, raw))


def check_features(event):
    r = event["rank"]
    if not r["complete"]:
        fields(
            r,
            features=event["features"] + [0] * 36,
            ids=[],
            gains=[],
            matrix=[],
            picks=[],
            predicted=[],
        )
        require("scores" not in r, r)
        return
    grammar = "marks partitions roots root_replies root_width at_incumbent near_incumbent near_cheapest root_gain single_gain"
    cost = "branching max_fan local_products observed_products degree2_products wide_products exchange_products exchange_width exchange_bits exchange_wide"
    direct = "singles strict joint_only votes vote_gain lift count mass distinct chosen"
    spectral = "modular positive negative participation_ppm stable_ppm largest_ppm"
    extra = (
        [r[k] for k in grammar.split()]
        + [r["structure"][k] for k in cost.split()]
        + [r[k] for k in (direct + " " + spectral).split()]
    )
    fields(r, features=event["features"] + [min(10**7, x) for x in extra])
    require(r["prefix_work"] >= r["base_work"] + r["grammar_work"] > 0, r)
    require(r["work"] >= r["prefix_work"] + r["probe_work"] > 0, r)
    require(
        r["probe_work"]
        == sum(
            r[k + "_work"]
            for k in ("structure", "collect", "index", "chart", "matrix", "spectrum")
        ),
        r,
    )


def routes(binary, root):
    root.mkdir()
    data = planted(bonus=2)
    src, donor = write_inputs(root, data)

    def exercise(name, policy, choice, reason, token=None, *, cap=BUDGET, work=PILOT):
        options = ["--rank-work", str(work)] if work else []
        if token:
            options.extend(["--route-model", token])
        out, result, events = run(
            binary,
            root,
            src,
            name,
            "--donor",
            donor,
            "--proof-work",
            "1000000",
            "--request-work",
            "10000",
            "--route",
            policy,
            "--route-work",
            str(cap),
            *options,
            status="bounded",
            rounds=2,
        )
        config = result["settings"]
        fields(config, route=policy, route_work=cap)
        if work:
            fields(config, rank_work=work, rank_panel=8, rank_hub="votes")
        else:
            require("rank_work" not in config and "rank_work" not in result, config)
        require(config.get("route_model") == token, config)
        decisions, calls = [], []
        profiles, snapshots = {}, {}
        spent = lower = 0
        for e in events:
            kind = e["event"]
            if kind == "profile":
                profiles[e["index"]] = e
            if kind == "proof" and e["verified"]:
                lower = max(lower, e["lower_bound"] or 0)
            if kind == "commit":
                snapshots[e["snapshot"]] = e
            if kind == "route":
                fields(
                    e,
                    id=len(decisions),
                    policy=policy,
                    budget=cap - spent,
                    selected=choice,
                )
                if cap == BUDGET:
                    route_features(out, e, snapshots[e["snapshot"]], profiles, lower)
                require(("rank" in e) == bool(work and not decisions), e)
                decisions.append(e)
            elif kind in (
                "root_repair",
                "retention",
                "uphill",
                "exchange",
                "request",
                "condition",
            ):
                fields(e, route=len(decisions) - 1)
                if kind not in ("request", "condition"):
                    fields(e, allowance=cap - spent)
                    calls.append(e)
            else:
                continue
            spent += e["work"]
            require(spent <= cap, e)
        first = decisions[0]
        fields(first, reason=reason)
        if cap == BUDGET:
            require(len(decisions) == 2, decisions)
            if policy == "rank":
                fields(decisions[1], reason="continuation")
            if choice == "abstain":
                require(any(e["event"] == "request" for e in events), events)
        if choice in ("wide", "exchange"):
            require(calls, calls)
            for e in calls:
                fields(e, event="exchange" if choice == "exchange" else "root_repair")
        else:
            require(not calls, calls)
        rank_work = first.get("rank", {}).get("work", 0)
        fields(
            result,
            routes=len(decisions),
            route_work=spent,
            route_remaining=cap - spent,
            decision_work=sum(e["work"] for e in decisions),
        )
        if work:
            fields(result, rank_work=rank_work)
            r = first["rank"]
            fields(
                r,
                allowance=min(work, cap - first["work"] + rank_work),
                complete=work == PILOT and cap == BUDGET,
            )
            require(rank_work <= r["allowance"] and rank_work <= first["work"], r)
            check_features(first)
            if not token:
                require("scores" not in r, r)
        return first, calls, (out / "witness.pb").read_bytes()

    # Fixed actions consume exactly one prefix. Reusing the paid prefix must
    # preserve the ordinary forecast, witness and subsequent execution path.
    for arm in ("wide", "exchange"):
        raw, original, before = exercise("raw_" + arm, arm, arm, "fixed", work=0)
        paid, calls, after = exercise("paid_" + arm, arm, arm, "fixed")
        r = paid["rank"]
        fields(paid, features=raw["features"], work=raw["work"] + r["work"])
        require(before == after and len(original) == len(calls), paid)
        require(calls[0]["verified"] and calls[0]["total"] < r["incumbent"], calls[0])
        for i, (ref, new) in enumerate(zip(original, calls, strict=True)):
            reuse = arm == "wide" and i == 0
            fields(
                new,
                work=ref["work"] - (r["prefix_work"] if reuse else 0),
                total=ref["total"],
                verified=ref["verified"],
                stop=ref["stop"],
            )
            require(new.get("reused_rank", False) == reuse, new)
        if arm == "wide":
            check_chart(r, data, [3, 1, -1])
    abstain, _, _ = exercise("paid_none", "abstain", "abstain", "fixed")
    require(abstain["rank"] == r, abstain)
    exercise("cold", "rank", "wide", "rank_heuristic")
    exercise("low", "rank", "abstain", "rank_incomplete", model(), work=1)
    exercise(
        "partial", "rank", "abstain", "rank_incomplete", model(), work=r["work"] - 1
    )
    exercise("low_fixed", "wide", "wide", "fixed", work=1)
    exercise("spent", "rank", "off", "work_cap", cap=1)
    # Choose the larger affordable score, retaining wide on exact ties.
    left = BUDGET - paid["work"]
    for name, choice, reason, token, scores in [
        ("tie", "wide", "rank_model", model(), [1, 1, 0]),
        ("margin", "abstain", "rank_abstain", model((1, 2, -1), margin=3), [1, 2, -1]),
        ("strict", "exchange", "rank_model", model((1, 2, -1), margin=2), [1, 2, -1]),
        (
            "budget",
            "abstain",
            "rank_budget",
            model(costs=(left + 1, left + 1, 0)),
            [1, 1, 0],
        ),
        (
            "boundary",
            "exchange",
            "rank_model",
            model((2, 1, 0), costs=(left + 1, left, 0)),
            [2, 1, 0],
        ),
        (
            "inertia",
            "exchange",
            "rank_model",
            model((0, 0, -1), slopes=({42: 1}, {44: 4}, {47: -1})),
            [3, 4, -1 - r["largest_ppm"]],
        ),
    ]:
        first, _, _ = exercise(name, "rank", choice, reason, token)
        fields(first["rank"], scores=list(map(str, scores)))
    # Advice is never a lower-bound receipt. A bogus diagnostic cannot
    # strengthen the bound accepted by an independent receipt replay.
    out = root / "inertia"
    ledger = out / "LEDGER.jsonl"
    rows = [json.loads(line) for line in ledger.read_bytes().splitlines()]
    next(e for e in rows if e["event"] == "route")["rank"] = {
        "cheapest": 0,
        "rank": 10**6,
    }
    ledger.write_text("".join(json.dumps(e) + "\n" for e in rows))
    replay(binary, out, json.loads((out / "RESULT.json").read_bytes()))


def invalid(binary, root):
    root.mkdir()
    src, donor = write_inputs(root, uphill_fixture())
    frozen = ["--root-repair"]
    route = ["--shared-grammar", "--route-work", "1000", "--route"]
    pilot = ["--rank-work", "1000"]
    bad = [
        [*route, "rank"],
        [*route, "abstain"],
        [*route, "wide", "--rank-panel", "8"],
        [*route, "exchange", "--rank-hub", "interaction"],
        [*route, "base", *pilot],
        [*route, "auto", *pilot],
        [*route, "rank", *pilot, "--root-work", "1000"],
        ["--shared-grammar", *pilot],
        ["--root-exchange", *pilot],
        [*frozen, *pilot, "--rank-hub", "other"],
        [*frozen, *pilot, "--retain", "1"],
        [*frozen, *pilot, "--uphill", "1"],
        [*frozen, *pilot, "--root-expand", "3"],
        *([*frozen, "--rank-work", value] for value in ("0", str(2**64 - 1))),
        *([*frozen, *pilot, "--rank-panel", n] for n in ("1", "13")),
        *(
            [*route, arm, *pilot, "--route-model", model()]
            for arm in ("wide", "exchange", "abstain")
        ),
    ]
    for token in (
        predictor(),
        model().replace("r1", "r2"),
        model() + ",0",
        model().rsplit(",", 1)[0],
        model(margin=-1),
        model(margin=10**9 + 1),
        model(costs=(0, 0, 1)),
        model(costs=(2**64 - 1, 0, 0)),
        model(scores=(-(10**9) - 1, 0, 0)),
    ):
        bad.append([*route, "rank", *pilot, "--route-model", token])
    for i, flags in enumerate(bad):
        out = root / f"bad{i}"
        invoke(
            [binary, "joint", "--source", src, "--donor", donor, "--out", out, *flags],
            root,
            2,
        )
        require(not out.exists(), flags)


if __name__ == "__main__":
    with tempfile.TemporaryDirectory(prefix="joint-rank-") as directory:
        binary, root = Path(sys.argv[1]).resolve(strict=True), Path(directory)
        invalid(binary, root / "bad")
        diagnostics(binary, root / "diagnostics")
        routes(binary, root / "routes")
    print("standalone rank, matched paid controls, routing and proof replay passed")
