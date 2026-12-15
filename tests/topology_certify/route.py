"""Public solver routes, focused history and forced uphill witnesses."""

import json
import sys
import tempfile
from pathlib import Path

from joint_cli import check_literal, invoke, replay
from joint_g4 import run
from repl import require
from replay import native
from retain import LIMIT, check_history, check_panel, hidden
from root_expand import overlap, write_inputs
from root_repair import Oracle, patterns
from temporal import model

CHEAP = ["--proof-work", "1000000", "--request-work", "1"]
ORDERS = ("sum", "dedup", "greedy", "residual", "shuffle", "best")


def uphill_fixture():
    # A branch two changes behind the best requires all three resolutions.
    # Each costs 9 in isolation, each pair 8 and the triple 7.
    groups = ["abc", "def", "ghi"]
    first = (*map(tuple, groups), ("p", "q"), "r")
    second = (*(((a, b), c) for a, b, c in groups), ("p", "r"), "q")
    cols = ["ab", "de", "gh", "pq", *groups]
    return [first, second], patterns("abcdefghipqr", *cols), b"A" * len(cols)


def alias_fixture():
    # {1,4} saves one, as does {0,2,3}. Retaining 0 leaves two pairs
    # with identical current features. Only one pair has newly appeared.
    groups = ["abc", "def", "ghi", "jkl", "mno"]
    first = (*map(tuple, groups), ("p", "q"), "r", ("s", "t"))
    second = (*(((a, b), c) for a, b, c in groups), ("p", "r"), "q", ("s", "t"))
    cols = ["abghjkdefrs", "demnabcrst", "pq", "pq", "pq", *groups, "st"]
    return [first, second], patterns("abcdefghijklmnopqrst", *cols), b"A" * len(cols)


def frozen(binary, root, inputs, name, *flags, code=0):
    src, donor = inputs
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
            *flags,
        ],
        root,
        code,
    )
    witness = out / "witness.pb"
    require(witness.exists() == (code == 0), out)
    if code == 2:
        return
    result = json.loads((out / "RESULT.json").read_bytes())
    require(
        result["verified"] == (code == 0) and result["scope"] == "witness_only", result
    )
    if code:
        require(result["total"] is result["ua"] is None, result)
    path = out / "trace.json"
    return result, json.loads(path.read_bytes()) if path.exists() else None, witness


def uphill(binary, root):
    root.mkdir()
    data = uphill_fixture()
    oracle = Oracle(*data)
    inputs = write_inputs(root, data)
    require((oracle.baseline, oracle.best) == (8, 7), oracle.minima)

    def call(name, *extra, debit=1, work=LIMIT, code=0):
        result, trace, witness = frozen(
            binary,
            root,
            inputs,
            name,
            "--uphill",
            str(debit),
            "--uphill-work",
            str(work),
            *extra,
            code=code,
        )
        require(result["work"] <= work, result)
        if result["stop"] == "work_cap":
            require(code == 3, result)
            return result
        stats = trace["uphill"]
        require(trace["baseline"] == 8 and result["uphill"] == stats, result)
        require(stats["selected"] == (code == 0), stats)
        if code:
            require(
                not stats["marks"]
                and stats["cost"] is None
                and stats["anchor"] is None,
                stats,
            )
        else:
            _, marks, _ = oracle.witness(witness, data[1], data[2], result)
            require(marks == tuple(stats["marks"]) == (0, 1, 2), stats)
            require(
                stats["anchor"] in stats["anchors"] and stats["row"] is not None, stats
            )
            require(
                stats["cost"] == result["total"] == 7
                and stats["debit"] == stats["gain"] == 1,
                stats,
            )
        return result

    for order in ORDERS:
        args = [
            "--uphill-order",
            order,
            "--uphill-trials",
            "3",
            "--uphill-panel",
            "32",
            "--seed",
            "123",
        ]
        result = call(order, *args)
        stats = result["uphill"]
        require(
            stats["order"] == order and stats["eligible"] == 6 and stats["active"] == 3,
            stats,
        )
        require(
            stats["pairs"] == 0 and stats["triples"] == stats["contexts"] == 3, stats
        )
        # With seed 123 the first two permuted rows collide. The price
        # and reported coverage still use the real, unpermuted cells.
        picks = {"shuffle": [0, 2], "best": [0]}.get(order, [0, 1, 2])
        require(
            stats["anchors"] == picks and stats["masses"] == [1] * len(picks), stats
        )
        require(stats["covered"] == len(picks), stats)
        if order == "shuffle":
            require(call("repeat", *args)["uphill"] == stats, stats)
    triple = call("no-hub", "--uphill-order", "conditional", "--uphill-close")["uphill"]
    require(triple["fallback"] and triple["conditional_hub"] is None, triple)
    require(not triple["predicted"] and not triple["closure"]["attempted"], triple)
    require(triple["anchors"] == [0] and triple["marks"] == [0, 1, 2], triple)
    fixed = ["--uphill-marks", "2,0,1", "--uphill-panel", "3", "--uphill-trials", "1"]
    result = call("fixed", *fixed, debit=65535)
    require(
        result["uphill"]["eligible"] == 3 and result["uphill"]["anchors"] == [0], result
    )
    budget = result["work"]
    call("exact", *fixed, debit=65535, work=budget)
    short = call("short", *fixed, debit=65535, work=budget - 1, code=3)
    require(short["stop"] == "work_cap", short)
    require(call("early", work=1, code=3)["stop"] == "work_cap", "wrong stop")
    # Omitting just one useful mark leaves no strict improvement.
    call("missing", "--uphill-marks", "2,1,4", code=3)
    for source in ("hash", "supports"):
        limited = call(source, "--uphill-source", source, "--uphill-panel", "2", code=3)
        require(limited["panel"] == limited["uphill"]["eligible"] == 2, limited)
        require(bool(limited["seed_work"]) == (source == "supports"), limited)
    # Three slots suffice only if all three supports survive the pilot.
    flags = ["--uphill-panel", "3", "--seed", "123"]
    pilot = call("pilot", *flags)
    require(sorted(pilot["seed_ids"]) == [0, 1, 2] and pilot["seed_work"], pilot)
    miss = call("hashed", *flags, "--uphill-source", "hash", code=3)
    require(not miss["seed_work"] and miss["stop"] == "no_joint_gain", miss)
    frozen(
        binary,
        root,
        inputs,
        "unknown-mark",
        "--uphill",
        "1",
        "--uphill-marks",
        "6",
        code=2,
    )

    # A mixed pair has an uphill anchor and a neutral partner.
    pair = root / "pair"
    pair.mkdir()
    data = overlap()
    prices = Oracle(*data)
    result, trace, witness = frozen(
        binary,
        pair,
        write_inputs(pair, data),
        "explicit",
        "--uphill",
        "1",
        "--uphill-marks",
        "0,1",
    )
    _, marks, _ = prices.witness(witness, data[1], data[2], result)
    u = trace["uphill"]
    require(marks == (0, 1) and u["marks"] == [0, 1] and u["anchor"] == 0, u)
    require(
        u["pairs"] == 1
        and not u["triples"]
        and u["cost"] == 53
        and u["debit"] == u["gain"] == 1,
        u,
    )


def hub_fixture(competing=False):
    groups = ["abc", "def", "ghi", "jkl"]
    first = (*(((a, b), c) for a, b, c in groups), ("p", "q"), "r", ("s", "t"))
    second = (*(((a, c), b) for a, b, c in groups), ("p", "r"), "q", ("s", "t"))
    # Each changed anchor costs one extra change. Switching its partner
    # jkl saves two per anchor. Six sites favor the first exterior.
    cols = []
    for i in range(3):
        cols.append("".join(g[:2] if j == i else g for j, g in enumerate(groups)))
        pair = "".join(g[::2] if j in (i, 3) else g for j, g in enumerate(groups))
        cols.extend([pair + "s"] * 2)
    cols.extend(["pq"] * 6)
    trees = [first, second]
    if competing:
        # A fourth anchor earns the same refund but uses the first slot.
        trees.append(((("b", "c"), "a"), *second[1:]))
        cols.extend(["bcdefghijls"] * 2)
    return trees, patterns("abcdefghijklpqrst", *cols), b"A" * len(cols)


def closure(binary, root):
    root.mkdir()
    data = hub_fixture()
    oracle = Oracle(*data)
    inputs = write_inputs(root, data)
    require((oracle.baseline, oracle.best) == (54, 51), oracle.minima)
    exact = {marks: cost for _, marks, cost, _ in oracle.prices.values() if marks}
    require(
        exact[(3,)] == 54
        and all(exact[(i,)] == 55 and exact[i, 3] == 53 for i in range(3)),
        exact,
    )

    def call(name, target, *, trials=3, order="sum", work=LIMIT, close=True):
        args = [
            "--uphill",
            "1",
            "--uphill-order",
            order,
            "--uphill-trials",
            str(trials),
            "--uphill-work",
            str(work),
        ]
        if close:
            args.append("--uphill-close")
        result, trace, witness = frozen(binary, root, inputs, name, *args)
        _, marks, _ = oracle.witness(witness, data[1], data[2], result)
        require(marks == target and result["total"] == exact[target], result)
        u = trace["uphill"]
        require(u == result["uphill"] and result["work"] <= work, result)
        require(u["active"] == u["pairs"] == 3 and u["contexts"] == 1, u)
        require(u["marks"] == [0, 3] and u["cost"] == 53 and u["gain"] == 1, u)
        return result

    base = call("original", (0, 3), close=False)
    require("closure" not in base["uphill"], base)
    for n in (2, 3):
        target = (*range(n), 3)
        result = call(f"close{n}", target, trials=n)
        c = result["uphill"]["closure"]
        require(c["attempted"] and c["complete"] and c["selected"], c)
        require(c["hub"] == 3 and c["anchors"] == list(range(n)), c)
        require(tuple(c["marks"]) == target and c["row"] is not None, c)
        require(
            c["total"] == 54 - n and c["savings"] == n - 1 and c["ua"] == result["ua"],
            c,
        )
        require(0 < c["chart_work"] <= c["work"] <= result["work"], c)
    # Identical incidence rows leave only one anchor under deduplication.
    single = call("one", (0, 3), order="dedup")["uphill"]
    require(single["anchors"] == [0] and not single["closure"]["attempted"], single)
    short = call("short", (0, 3), work=base["work"])
    c = short["uphill"]["closure"]
    require(not c["selected"] and c["stop"] in ("publication_reserve", "work_cap"), c)
    # Interrupt the second chart after some products. The original verified
    # pair must still be publishable after the partial rows are discarded.
    budget = base["work"] + result["uphill"]["closure"]["work"] // 2
    partial = call("partial", (0, 3), work=budget)["uphill"]["closure"]
    require(
        partial["stop"] == "work_cap" and partial["attempted"] and partial["products"],
        partial,
    )
    require(
        not partial["complete"] and not partial["selected"] and not partial["marks"],
        partial,
    )
    grouped = call("conditional", (0, 1, 2, 3), order="conditional")["uphill"]
    require(
        grouped["conditional_hub"] == 3 and grouped["predicted"] == [1, 1, 1], grouped
    )
    require(
        grouped["closure"]["selected"] and grouped["closure"]["total"] == 51, grouped
    )

    # All four anchors have the same gain. Choosing both 0 and 1 spends
    # two trials on a single slot. The conditional prices rule this out.
    case = root / "competing"
    case.mkdir()
    data = hub_fixture(competing=True)
    oracle = Oracle(*data)
    inputs = write_inputs(case, data, dag=True)
    require((oracle.baseline, oracle.best) == (66, 63), oracle.minima)
    for mode, anchors, target, total in (
        ("sum", [0, 1, 2], (0, 2, 4), 64),
        ("conditional", [0, 2, 3], (0, 2, 3, 4), 63),
    ):
        result, trace, witness = frozen(
            binary,
            case,
            inputs,
            mode,
            "--uphill",
            "1",
            "--uphill-order",
            mode,
            "--uphill-close",
            "--uphill-trials",
            "3",
        )
        _, marks, _ = oracle.witness(witness, data[1], data[2], result)
        u = trace["uphill"]
        require(u["anchors"] == anchors and marks == target, u)
        require(u["cost"] == 65 and result["total"] == total, result)
        if mode == "conditional":
            require(u["conditional_hub"] == 4 and u["conditional_votes"] == 4, u)
            require(u["predicted"] == [1, 1, 1] and u["closure"]["savings"] == 2, u)

    # In this DAG the two individually improving pairs share a partner
    # but their anchors are alternatives at the very same slot.
    conflict = root / "conflict"
    conflict.mkdir()
    trees = [
        ((("a", "b"), "c"), (("d", "e"), "f"), "g", "h", ("p", "q"), "r", ("s", "t")),
        ((("a", "c"), "b"), (("d", "f"), "e"), "g", "h", ("p", "r"), "q", ("s", "t")),
        ((("b", "c"), "a"), (("d", "f"), "e"), "g", "h", ("q", "r"), "p", ("s", "t")),
    ]
    cols = ["abdefgh"] + ["acdfghs", "bcdfghs"] * 2 + ["pq"] * 5
    data = trees, patterns("abcdefghpqrst", *cols), b"A" * len(cols)
    oracle = Oracle(*data)
    result, trace, witness = frozen(
        binary,
        conflict,
        write_inputs(conflict, data, dag=True),
        "run",
        "--uphill",
        "1",
        "--uphill-order",
        "sum",
        "--uphill-close",
    )
    _, marks, _ = oracle.witness(witness, data[1], data[2], result)
    c = trace["uphill"]["closure"]
    require(c["attempted"] and c["complete"] and not c["selected"], c)
    require(
        c["hub"] == 5 and c["anchors"] == [3, 4] and c["stop"] == "no_joint_reply", c
    )
    require(marks == (3, 5) and result["total"] == oracle.best == 32, result)


def focus_args(focus, direct=1, history=-100):
    slope = [0] * 28
    slope[24] = 1
    return [
        "--retain-order",
        "predictive",
        "--retain-model",
        model(history, slope),
        "--retain-base",
        model(direct),
        "--retain-focus",
        focus,
    ]


def aliases(binary, root):
    root.mkdir()
    data = alias_fixture()
    inputs = write_inputs(root, data)
    oracle = Oracle(*data)
    flags = ["--retain", "1"]
    result, trace, witness = frozen(
        binary, root, inputs, "frozen", *flags, *focus_args("ties")
    )
    check_panel(trace, oracle)
    _, marks, _ = oracle.witness(witness, data[1], data[2], result)
    require(marks == (0,) and trace["aliases"] == 3 < trace["eligible"], trace)
    result, _, _ = frozen(
        binary, root, inputs, "abstain", *flags, *focus_args("ties", 0, 100), code=3
    )
    require(result["stop"] == "abstain", result)

    for focus in ("ties", "motion", "flip"):
        out, result, events = run(
            binary,
            root,
            inputs[0],
            focus,
            "--donor",
            inputs[1],
            *CHEAP,
            "--retain",
            "2",
            "--retain-batch",
            "2",
            *focus_args(focus),
            "--root-work",
            str(LIMIT),
            rounds=1,
            status="bounded",
        )
        require(
            result["settings"]["retain_focus"] == focus
            and result["settings"]["retain_base"] == model(1),
            result,
        )
        first, second = [
            json.loads((out / f"retain-{i:06}.json").read_bytes()) for i in range(2)
        ]
        check_history([first, second])
        require(
            first["aliases"] == 3
            and first["evidence"] == "none"
            and not first["distinct"],
            first,
        )
        require(first["mark"] == 0 and not first["intervention"], first)
        require(
            second["eligible"] == second["aliases"] == 4 and second["distinct"], second
        )
        require(
            (second["overlap"], second["births"], second["losses"]) == (32, 0, 4),
            second,
        )
        require(
            second["moves"] == 2
            and second["flips"] == 0
            and second["evidence"] == "motion",
            second,
        )
        enabled = focus != "flip"
        require(
            second["intervention"] == enabled and second["mark"] == int(enabled), second
        )
        for r in second["rights"]:
            moved = r["mark"] in (1, 2)
            require(
                r["rises"] == r["motion"] == int(moved)
                and not r["flips"]
                and not r["falls"],
                r,
            )
            bucket = enabled and r["cost"] == 22
            require(r["bucket"] == int(bucket) and int(r["direct"]) == 1, r)
            require(int(r["value"]) == -100 + 3 * moved, r)
            require(int(r["effective"]) == (int(r["value"]) if bucket else 1), r)
        records = [e for e in events if e["event"] == "retention"]
        for trace, event in zip((first, second), records, strict=True):
            require(
                all(
                    event[k] == trace[k]
                    for k in (
                        "aliases",
                        "moves",
                        "flips",
                        "focus",
                        "evidence",
                        "intervention",
                        "mark",
                    )
                ),
                event,
            )
            require(
                0 < event["alias_work"] <= event["work"] and event["verified"], event
            )
            require(
                check_literal(out / f"retain-{event['id']:06}.pb", result)[0] == 22,
                event,
            )


def predictor(cost=100):
    # Six signed regressions. Only wide uses the original-coordinate
    # competition feature. A single contested donor is enough to win.
    rows = []
    for arm in ("base", "expand", "wide", "retain", "uphill", "exchange"):
        row = [cost, -1, *([0] * 12)]
        if arm == "wide":
            row[-1] = 2
        rows.extend(row)
    return "p1," + ",".join(map(str, rows))


def route_features(out, decision, snapshot, profiles, lower):
    """Rebuild the routing inputs from the two literals before each fork."""

    def changes(index):
        graph = native(out / profiles[index]["file"])
        counts = [0] * len(graph.reference)
        for _, _, _, edits in graph.edges:
            for site, _ in edits:
                counts[site - 1] += 1
        require(sum(counts) == profiles[index]["total"], profiles[index])
        return counts

    index = decision["candidate"]
    owner = changes(index)
    total = sum(owner)
    delta = (
        [] if index == 1 else [a - b for a, b in zip(owner, changes(1), strict=True)]
    )
    better = [v for v in delta if v > 0]
    worse = [-v for v in delta if v < 0]
    opposed = bool(better and worse)
    expected = [
        snapshot["nodes"],
        snapshot["edges"],
        len(owner),
        total,
        profiles[index]["actual_ua"],
        total - lower,
        int(index != 1),
        sum(better),
        sum(worse),
        len(better),
        len(worse),
        int(opposed),
    ]
    require(
        decision["features"] == expected and decision["contested"] == opposed,
        (expected, decision),
    )


def routes(binary, root):
    root.mkdir()

    def exercise(
        name, policy, *flags, cap=LIMIT, rounds=1, fixture=overlap, request=10000
    ):
        case = root / name
        case.mkdir()
        data = {"retain": hidden, "uphill": uphill_fixture}.get(policy, fixture)()
        src, donor = write_inputs(case, data)
        status = "optimal" if policy in ("retain", "uphill") else "bounded"
        out, result, events = run(
            binary,
            case,
            src,
            "run",
            "--donor",
            donor,
            "--proof-work",
            "1000000",
            "--request-work",
            str(request),
            "--route",
            policy,
            "--route-work",
            str(cap),
            *flags,
            status=status,
            rounds=rounds,
        )
        config = result["settings"]
        require(config["route"] == policy and config["route_work"] == cap, config)
        # Reconstruct a single shared pool across decisions and calls. The
        # chart or exchange work must never disappear into another budget.
        count = spent = decisions = lower = 0
        profiles, snapshots = {}, {}
        calls = []
        for e in events:
            if e["event"] == "profile":
                profiles[e["index"]] = e
                continue
            if e["event"] == "proof" and e["verified"]:
                lower = max(lower, e["lower_bound"] or 0)
                continue
            if e["event"] == "commit":
                snapshots[e["snapshot"]] = e
                continue
            if e["event"] == "route":
                require(e["id"] == count and e["policy"] == policy, e)
                require(e["budget"] == cap - spent, e)
                if cap == LIMIT:
                    route_features(out, e, snapshots[e["snapshot"]], profiles, lower)
                if policy != "auto" and cap == LIMIT and count == 0:
                    require(e["selected"] == policy, e)
                decisions += e["work"]
                count += 1
            elif e["event"] in ("root_repair", "retention", "uphill", "exchange"):
                require(count and e["route"] == count - 1, e)
                require(e["allowance"] == cap - spent, e)
                calls.append(e)
            elif e["event"] in ("request", "condition"):
                require(
                    count
                    and e["route"] == count - 1
                    and e["allowance"] == min(request, cap - spent),
                    e,
                )
            else:
                continue
            spent += e["work"]
            require(spent <= cap, e)
        require(count == result["routes"] and spent == result["route_work"], result)
        require(
            result["route_remaining"] == cap - spent
            and result["decision_work"] == decisions,
            result,
        )
        if cap == LIMIT:
            require(count == rounds and calls, events)
        return out, result, events, calls

    for policy, price in (("base", 53), ("expand", 52), ("wide", 52), ("exchange", 52)):
        out, result, events, calls = exercise(policy, policy)
        (e,) = calls
        require(
            e["event"] == ("exchange" if policy == "exchange" else "root_repair"), e
        )
        require(e["verified"] and e["total"] == price, e)
        if policy in ("expand", "wide"):
            require(e["expansion"]["before"] == 53 and e["expansion"]["best"] == 52, e)
        if policy == "base":
            require("expansion" not in e, e)

    out, result, events, calls = exercise("uphill", "uphill", "--uphill", "1")
    (e,) = calls
    require(e["event"] == "uphill" and e["verified"] and e["total"] == 7, e)
    require(e["uphill"]["marks"] == [0, 1, 2], e)
    require(check_literal(out / "uphill-000000.pb", result)[0] == 7, e)
    (admission,) = [
        r for r in events if r["event"] == "commit" and r["reason"] == "uphill"
    ]
    require(admission["accepted"] and admission["total"] == 7, admission)
    (proof,) = [r for r in events if r["event"] == "proof" and r["reason"] == "uphill"]
    require(
        proof["verified"] and proof["lower_bound"] == proof["upper_bound"] == 7, proof
    )
    # The replay verifier must derive both endpoints without policy diagnostics.
    (out / "uphill-000000.json").write_text('{"baseline":0,"uphill":{"cost":0}}')
    replay(binary, out, result)

    _, _, _, calls = exercise(
        "fallback", "uphill", "--uphill", "1", "--uphill-panel", "2"
    )
    require([e["event"] for e in calls] == ["uphill", "root_repair"], calls)
    require(not calls[0]["verified"] and calls[1]["total"] == 7, calls)

    _, _, events, calls = exercise("retain", "retain", "--retain", "1")
    require([e["event"] for e in calls] == ["retention", "root_repair"], calls)
    require([e["total"] for e in calls] == [10, 9], calls)
    require(calls[0]["generation"] + 1 == calls[1]["generation"], calls)
    # Leave precisely enough work for the decision and the neutral
    # admission. A second producer must not receive a fresh allowance.
    (decision,) = [e for e in events if e["event"] == "route"]
    spent = decision["work"] + calls[0]["work"]
    _, limited, _, prefix = exercise("prefix", "retain", "--retain", "1", cap=spent)
    require(limited["route_work"] == spent and len(prefix) == 1, prefix)
    require(prefix[0]["event"] == "retention" and prefix[0]["verified"], prefix)

    # The named request can consume a further conditional price. Stop
    # inside that calculation and replay the previously verified interval.
    _, priced, events, _ = exercise(
        "condition", "expand", fixture=alias_fixture, request=1000000
    )
    (complete,) = [e for e in events if e["event"] == "condition"]
    require(complete["complete"] and complete["work"] > 1, complete)
    _, _, events, _ = exercise(
        "condition-short",
        "expand",
        fixture=alias_fixture,
        request=1000000,
        cap=priced["route_work"] - 1,
    )
    (short,) = [e for e in events if e["event"] == "condition"]
    require(not short["complete"] and short["allowance"] == complete["work"] - 1, short)

    _, _, events, calls = exercise("auto", "auto", rounds=4)
    require(any(e["event"] == "request" and e["work"] for e in events), events)
    # After an unproductive expansion the same frontier can still try
    # uphill and base. A repeated uphill call at this fork is redundant.
    require(
        [e["producer"] for e in calls] == ["expand", "expand", "uphill", "base"], calls
    )
    (skip,) = [e for e in events if e["event"] == "route_skip"]
    require(
        skip["route"] == 3
        and skip["producer"] == "uphill"
        and skip["reason"] == "unchanged",
        skip,
    )
    require(
        len({(e["candidate"], e["generation"]) for e in [*calls[1:], skip]}) == 1, calls
    )
    _, _, events, _ = exercise("model", "auto", "--route-model", predictor(), rounds=2)
    first, second = [e for e in events if e["event"] == "route"]
    require(
        first["reason"] == "utility"
        and first["selected"] == "wide"
        and first["contested"],
        first,
    )
    require(second["reason"] == "continuation" and second["selected"] == "wide", second)
    # The p1 prediction is made once. The second slice keeps the chosen
    # schedule even when less than one first-slice budget remains.
    cap = second["previous_cost"] + 1000
    _, _, events, _ = exercise(
        "model-tight", "auto", "--route-model", predictor(), cap=cap, rounds=2
    )
    _, late = [e for e in events if e["event"] == "route"]
    require(
        late["budget"] < late["previous_cost"]
        and late["selected"] == "wide"
        and late["reason"] == "continuation",
        late,
    )
    _, _, events, _ = exercise("expensive", "auto", "--route-model", predictor(LIMIT))
    (decision,) = [e for e in events if e["event"] == "route"]
    require(
        decision["reason"] == "budget_fallback" and decision["selected"] == "base",
        decision,
    )
    _, _, _, calls = exercise("squeeze", "base", cap=1)
    require(all(not e["verified"] for e in calls), calls)


def invalid(binary, root):
    root.mkdir()
    source, donor = write_inputs(root, uphill_fixture())
    frozen = ["--root-repair", "--uphill", "1"]
    shared = ["--shared-grammar", "--rounds", "1"]
    route = [*shared, "--route-work", "1000000"]
    focus = [
        *shared,
        "--retain",
        "1",
        "--retain-order",
        "predictive",
        "--retain-model",
        model(1),
    ]
    history = model(1, [0] * 12 + [1] + [0] * 15)
    for i, flags in enumerate(
        [
            ["--uphill", "1"],
            ["--root-repair", "--uphill", "0"],
            ["--root-repair", "--uphill", "65536"],
            ["--root-repair", "--uphill-trials", "1"],
            ["--root-repair", "--uphill-close"],
            [*frozen, "--uphill-close", "--uphill-close"],
            ["--root-exchange", "--uphill", "1"],
            [*frozen, "--uphill-order", "unknown"],
            [*frozen, "--uphill-source", "bad"],
            [*frozen, "--uphill-source", "hash", "--uphill-marks", "1"],
            [*frozen, "--uphill-panel", "1", "--uphill-marks", "1,2"],
            *(
                [*frozen, "--uphill-marks", token]
                for token in (
                    "0,0",
                    "0,",
                    "-1",
                    ",1",
                    "2,,3",
                    "1,xy",
                    ",".join(map(str, range(129))),
                )
            ),
            *([*frozen, "--uphill-work", n] for n in ("0", str(2**64 - 1))),
            *([*frozen, "--uphill-panel", n] for n in ("0", "129")),
            *([*frozen, "--uphill-trials", n] for n in ("0", "9")),
            [*focus, "--retain-base", model(1)],
            [*focus, "--retain-focus", "motion"],
            [*focus, "--retain-base", history, "--retain-focus", "ties"],
            [*focus, "--retain-base", model(1), "--retain-focus", "unknown"],
            [
                *shared,
                "--retain",
                "1",
                "--retain-base",
                model(1),
                "--retain-focus",
                "ties",
            ],
            [*shared, "--route", "auto"],
            route,
            [*route, "--route", "unknown"],
            [*route, "--route", "base", "--route-model", predictor()],
            *(
                [*route, "--route", "auto", "--route-model", token]
                for token in (
                    predictor().replace("p1,", "p2,"),
                    predictor() + ",0",
                    predictor().rsplit(",", 1)[0],
                    predictor().replace(",2,", ",1000000001,"),
                    predictor(2**64 - 1),
                )
            ),
            [*route, "--route", "retain"],
            [*route, "--route", "uphill"],
            [*route, "--route", "uphill", "--uphill", "1", "--uphill-marks", "0"],
            [*route, "--route", "auto", "--root-work", "1000"],
            [*route, "--route", "retain", "--retain", "1", "--retain-work", "1000"],
            [*route, "--route", "uphill", "--uphill", "1", "--uphill-work", "1000"],
            [*shared, "--route", "auto", "--route-work", "0"],
            *(
                [mode, "--route", "auto", "--route-work", "10000"]
                for mode in ("--root-repair", "--root-exchange")
            ),
        ]
    ):
        out = root / f"bad{i}"
        invoke(
            [
                binary,
                "joint",
                "--source",
                source,
                "--donor",
                donor,
                "--out",
                out,
                *flags,
            ],
            root,
            2,
        )
        require(not out.exists(), flags)


if __name__ == "__main__":
    with tempfile.TemporaryDirectory(prefix="joint-route-") as directory:
        binary, root = Path(sys.argv[1]).resolve(strict=True), Path(directory)
        invalid(binary, root / "invalid")
        uphill(binary, root / "uphill")
        closure(binary, root / "closure")
        aliases(binary, root / "focus")
        routes(binary, root / "routes")
    print("forced uphill witnesses, focused history, route work and replay passed")
