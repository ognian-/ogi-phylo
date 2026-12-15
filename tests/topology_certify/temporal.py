"""Audit gated root adoption, history across admissions and proof replay."""

import json
import sys
import tempfile
from itertools import combinations
from pathlib import Path

from joint_cli import check_literal, invoke, replay
from joint_g4 import run
from repl import load_fixture, require
from root_expand import alternatives, check_frontier, overlap, write_inputs
from root_repair import Oracle

WORK = ["--root-work", "100000000"]
TEMPORAL = ["--temporal", "--root-expand", "3", "--root-order", "temporal"]
LIMIT = 1_000_000_000


def model(intercept, slopes=None):
    weights = [intercept, *([0] * 28 if slopes is None else slopes)]
    return "v1," + ",".join(map(str, weights))


def inspect(trace, event, *, fresh=True):
    """Check that the public advisory record agrees with the full trace."""
    t = trace["temporal"]
    require(t == event["temporal"] and trace["scope"] == "advisory", t)
    features = t["features"]
    require(
        len(features) == 28
        and all(type(v) is int and 0 <= v <= LIMIT for v in features),
        t,
    )
    for k in ("lineage", "history", "probes"):
        require(k not in event, k)
    lineage = trace["lineage"]
    require(lineage["version"] == 1, lineage)
    identities = {(hi, lo): mark for mark, hi, lo in lineage["edges"]}
    require(len(identities) == len(lineage["edges"]), lineage)
    marks = [m for m in identities.values() if m is not None]
    require(marks == list(range(event["marks"])), marks)
    history = trace["history"]["marks"]
    require(len(history) == len(marks), trace["history"])
    for row in history:
        require(len(row) == 6 and all(type(v) is int and v >= 0 for v in row), row)
        if fresh:
            require(not any(row), row)
    if "expansion" in trace and trace["expansion"]["stop"] == "complete":
        check_features(trace, history)
    else:
        require(t["candidate"] is None and not t["evaluated"] and not t["chosen"], t)
    return identities


def check_features(trace, history):
    """Reconstruct the native model input from prices available at the fork."""
    t, x, probes = trace["temporal"], trace["expansion"], trace["probes"]
    row = min(x["frontier"], key=lambda r: r["total"])
    require(t["candidate"] == row["total"] and t["ua"] == row["ua"], t)
    effects = {i: (a, b) for i, a, b, _ in probes["effects"]}
    marks = row["marks"]
    earlier = [history[i] for i in marks]
    gap = t["present"] - t["absent"]
    saved = max(0, x["before"] - row["total"])
    features = [
        trace["baseline"],
        trace["baseline"] - x["before"],
        saved,
        t["before_ua"],
        row["ua"],
        int(t["nominated"]),
        int(t["nominated"] and gap > 0),
        max(0, gap),
        max(0, -gap),
        t["positions"],
        x["seeds"],
        x["neighbors"],
        probes["positive"],
        probes["negative"],
        probes["joint_only"],
        int(trace["truncated"]),
        *(sum(effects.get(m, (0, 0))[j] for m in marks) for j in (0, 1)),
        sum(r[0] != 0 for r in earlier),
        *(sum(r[j] for r in earlier) for j in (2, 3, 4, 1)),
        t["matched"],
        t["adopted"],
        t["request"],
        t["previous_gain"],
        t["tick"] // 1000,
    ]
    require(t["features"] == [min(LIMIT, v) for v in features], (features, t))
    require(t["evaluated"] == bool(saved), t)
    direction = not t["nominated"] or gap > 0
    change = max(0, saved - max(0, t["before_ua"] - row["ua"]))
    balance = change + gap + features[19] - features[20]
    expected = {
        "expand": True,
        "base": False,
        "direction": direction,
        "temporal": balance > 0 or (not balance and direction),
    }
    if t["gate"] in expected:
        require(t["chosen"] == (bool(saved) and expected[t["gate"]]), t)


def check_probes(trace, oracle, limit):
    """Compute optional singleton and pair prices from all actual named trees."""
    if not limit:
        require("probes" not in trace, trace)
        return
    obj = trace["probes"]
    base, n = oracle.baseline, oracle.counts[1]
    require(obj["scope"] == "original_chart" and obj["baseline"] == base, obj)
    require(obj["limit"] == limit and obj["marks"] == n, obj)
    best = {}
    for _, marks, cost, _ in oracle.prices.values():
        best[marks] = min(best.get(marks, cost), cost)
    single = [min(base, best.get((i,), base)) for i in range(n)]
    require(obj["singles"] == sum(c < base for c in single), obj)
    pairs = {}
    effects = [[0, 0] for _ in range(n)]
    positive = negative = strict = joint = 0
    if obj["degree"] == 2:
        for i, j in combinations(range(n), 2):
            a, b = single[i], single[j]
            price = min(a, b, best.get((i, j), base))
            delta = a + b - base - price
            positive += delta > 0
            negative += delta < 0
            strict += price < min(a, b)
            joint += a == b == base and price < base
            pairs[i, j] = [a, b, price]
            for k in (i, j):
                effects[k][0] = max(effects[k][0], delta)
                effects[k][1] = max(effects[k][1], -delta)
    require(
        [obj[k] for k in ("positive", "negative", "strict", "joint_only")]
        == [positive, negative, strict, joint],
        obj,
    )
    require(
        obj["effects"]
        == [[i, a, b, n - 1] for i, (a, b) in enumerate(effects) if a or b],
        obj,
    )
    observed = {(i, j): prices for i, j, *prices in obj["pairs"]}
    require(obj["available"] == len(pairs), obj)
    require(obj["available"] + obj["unavailable"] == n * (n - 1) // 2, obj)
    require(
        len(observed) == len(obj["pairs"]) == obj["sampled"] == min(limit, len(pairs)),
        obj,
    )
    require(all(pairs[key] == row for key, row in observed.items()), obj)


def standalone(binary, root):
    root.mkdir()
    data = alternatives()
    oracle = Oracle(*data)
    source, donor = write_inputs(root, data, dag=True)

    def call(name, *flags):
        out = root / name
        invoke(
            [
                binary,
                "joint",
                "--root-repair",
                "--source",
                source,
                "--donor",
                donor,
                "--out",
                out,
                *WORK,
                *flags,
            ],
            root,
            0,
        )
        result = json.loads((out / "RESULT.json").read_bytes())
        trace = json.loads((out / "trace.json").read_bytes())
        require(result["verified"] and result["scope"] == "witness_only", result)
        require(result["work"] <= int(WORK[1]), result)
        file = out / "witness.pb"
        witness = oracle.witness(file, data[1], data[2], result)
        return result, trace, witness, file.read_bytes()

    base, first, _, literal = call("plain")
    require("temporal" not in base and "temporal" not in first, base)
    for k in ("history", "lineage", "probes"):
        require(k not in first, k)
    result, trace, _, tree = call("zero", "--temporal", "--root-probes", "0")
    inspect(trace, result)
    check_probes(trace, oracle, 0)
    require(tree == literal and trace["offers"] == first["offers"], trace)
    require(not trace["temporal"]["chosen"], trace)
    result, trace, _, _ = call("single", "--temporal", "--root-degree", "1")
    check_probes(trace, oracle, 256)
    require(not trace["probes"]["pairs"], trace)

    prior = None
    for limit in (1, 65536):
        result, trace, witness, tree = call(
            f"sample-{limit}", *TEMPORAL, "--root-probes", str(limit)
        )
        inspect(trace, result)
        check_probes(trace, oracle, limit)
        x = trace["expansion"]
        require(x["order"] == "temporal" and x["stop"] == "complete", x)
        require(0 < x["mode_work"] <= x["selection_work"] and x["added"] == 3, x)
        menu = x["menu"]
        require(len(menu) > 3 and len({r["id"] for r in menu}) == len(menu), menu)
        enabled = set(x["seed_ids"]) | {r["id"] for r in menu[:3]}
        check_frontier(oracle, enabled, x, result, witness)
        if prior is not None:
            require(trace["lineage"] == prior["lineage"], trace)
            require(trace["probes"]["pairs"][:1] == prior["probes"]["pairs"], trace)
            require(trace["probes"]["effects"] == prior["probes"]["effects"], trace)
            require(x["menu"] == prior["expansion"]["menu"], x)
        prior = trace


def shared(binary, root):
    root.mkdir()
    data = overlap()
    source, donor = write_inputs(root, data)
    oracle = Oracle(*data)
    base = ["--donor", donor, *WORK]

    def solve(name, gate, *extra, rounds=1):
        out, result, events = run(
            binary,
            root,
            source,
            name,
            *base,
            *TEMPORAL,
            "--root-probes",
            "256",
            "--root-gate",
            gate,
            *extra,
            status="bounded",
            rounds=rounds,
        )
        roots = [e for e in events if e["event"] == "root_repair"]
        require(result["root_requests"] == len(roots) == rounds, events)
        require(result["root_work"] == sum(e["work"] for e in roots), result)
        event = roots[0]
        require(
            event["scope"] == "advisory" and event["eligible"] and event["verified"],
            event,
        )
        trace = json.loads((out / "root-000000.json").read_bytes())
        old = inspect(trace, event)
        check_probes(trace, oracle, 256)
        x, t = trace["expansion"], trace["temporal"]
        require(t["gate"] == gate and event["incumbent"] == 54, event)
        require(x["before"] == 53 and x["order"] == "temporal", x)
        if x["stop"] == "work_cap":
            require(not t["evaluated"] and not t["chosen"] and x["best"] is None, t)
        else:
            require(x["stop"] == "complete" and t["evaluated"], t)
            require(
                x["best"] == t["candidate"] == 52 and t["before_ua"] == t["ua"] == 3, t
            )
        chosen = t["chosen"]
        price = 52 if chosen else 53
        require((x["winner"] is not None) == chosen, x)
        if chosen:
            require(x["frontier"][x["winner"]]["marks"] == [0, 1, 5], x)
        require(event["total"] == price and event["ua"] == 3, event)
        require(check_literal(out / "root-000000.pb", result) == (price, 3), event)
        commit, proof = [e for e in events if e.get("reason") == "root_repair"][:2]
        require(
            commit["event"] == "commit"
            and commit["accepted"]
            and commit["total"] == price,
            commit,
        )
        require(
            proof["event"] == "proof"
            and proof["verified"]
            and proof["upper_bound"] == price,
            proof,
        )
        if rounds == 2:
            later = roots[1]
            require(later["generation"] > event["generation"], later)
            second = json.loads((out / "root-000001.json").read_bytes())
            new = inspect(second, later, fresh=False)
            past = later["temporal"]
            require(
                past["tick"] == event["work"]
                and past["request"] == 1
                and past["previous"] == event["incumbent"]
                and past["previous_gain"] == event["incumbent"] - later["incumbent"],
                past,
            )
            prior = second["history"]["marks"]
            require(any(v[0] for v in prior), prior)
            # Old catalog ordinals may have changed. The accepted contacts
            # have become historical edges with the same two-word identity.
            became_present = {
                old[key] for key in old.keys() & new.keys() if new[key] is None
            }
            require({0, 1, 5} <= became_present, (old, new))
            require(
                not later["eligible"] and not (out / "root-000001.pb").exists(), later
            )
            # Replaying the actual proofs must ignore forged policy diagnostics.
            for path in out.glob("root-*.json"):
                path.write_text(
                    '{"temporal":{"candidate":0,"chosen":true},"baseline":0}'
                )
            replay(binary, out, result)
        return t

    normal = solve("expand", "expand", rounds=2)
    require(normal["chosen"], normal)
    require(not solve("base", "base")["chosen"], "base gate adopted an expansion")
    for gate in ("direction", "temporal"):
        t = solve(gate, gate)
        require(t["preview_work"] and not t["preview_capped"], t)
    t = solve("preview-stop", "direction", "--request-work", "1")
    require(t["preview_capped"] and not t["nominated"] and t["chosen"], t)
    solve("squeeze", "expand", "--root-expand-work", "1")

    observed = None
    for label, bias in (("plus", LIMIT), ("minus", -LIMIT), ("zero", 0)):
        t = solve(label, "predictive", "--root-model", model(bias))
        require(t["chosen"] == (bias > 0), t)
        if observed is not None:
            require(observed == t["features"], t)
        observed = t["features"]
    # A nonzero slope alone must affect the decision. Cancel it exactly
    # with the intercept, then increase that intercept by one.
    j = next(i for i, v in enumerate(observed) if v)
    slopes = [int(i == j) for i in range(28)]
    for delta in (0, 1):
        t = solve(
            f"dot{delta}",
            "predictive",
            "--root-model",
            model(delta - observed[j], slopes),
        )
        require(t["features"] == observed and t["chosen"] == bool(delta), t)


def prefix(binary, root):
    """Rebind prices by named edge across a change in contact ordinals."""
    root.mkdir()
    trees, leaves, ref = alternatives(extra=2)
    initial = trees[:3], leaves, ref
    before, after = Oracle(*initial), Oracle(trees, leaves, ref)
    source, first = write_inputs(root, initial, dag=True)
    last = load_fixture(root / "2.pb", ref, leaves, [trees[3]])
    for warm, budget in ((True, 100000000), (False, 1)):
        out, result, events = run(
            binary,
            root,
            source,
            "warm" if warm else "cold",
            "--donor",
            first,
            "--donor",
            last,
            *WORK,
            *TEMPORAL,
            "--proof-work",
            "1000000",
            "--root-prefix-work",
            str(budget),
            rounds=1,
        )
        pre, event = [e for e in events if e["event"].startswith("root_")]
        require(pre["event"] == "root_prefix" and pre["scope"] == "advisory", pre)
        require(pre["total"] is None and not (out / "root-prefix.pb").exists(), pre)
        require(pre["work"] <= budget and pre["generation"] < event["generation"], pre)
        require(result["root_work"] == pre["work"] + event["work"], result)
        trace = json.loads((out / "root-000000.json").read_bytes())
        current = inspect(trace, event, fresh=not warm)
        check_probes(trace, after, 256)
        t, menu = trace["temporal"], trace["expansion"]["menu"]
        require(t["tick"] == pre["work"] and menu, t)
        path = out / "root-prefix.json"
        if not warm:
            require(pre["stop"] == "work_cap" and not path.exists(), pre)
            require(not t["matched"] and not t["previous"], t)
            require(all(m["direct"] == m["score"] for m in menu), menu)
            continue
        require(
            pre["stop"] == "no_strict_gain" and pre["temporal"]["gate"] == "base", pre
        )
        initial_trace = json.loads(path.read_bytes())
        old = inspect(initial_trace, pre)
        check_probes(initial_trace, before, 256)
        prior = trace["history"]["marks"]
        effects = {i: [a, b] for i, a, b, _ in initial_trace["probes"]["effects"]}
        require(effects and t["matched"] == before.counts[1] < after.counts[1], t)
        moved = False
        for key, i in current.items():
            if i is None:
                continue
            j = old.get(key)
            if j is None:
                require(prior[i] == [0] * 6, prior[i])
            else:
                moved |= j in effects and i != j
                require(prior[i] == [1, 0, *effects.get(j, [0, 0]), 0, 0], prior[i])
        require(moved and sum(r[0] for r in prior) == t["matched"], prior)
        require({prior[m["id"]][0] for m in menu} == {0, 1}, menu)
        for m in menu:
            seen, _, enabled, displaced, _, _ = prior[m["id"]]
            expected = (1 << 62) + 4096 * (enabled - displaced) + 1024 * (2 - seen)
            require(m["score"] == expected, m)


def invalid(binary, root):
    root.mkdir()
    source, _ = write_inputs(root, overlap())
    basic = ["--shared-grammar", *WORK]
    shared = [*basic, *TEMPORAL]
    standalone = ["--root-repair"]
    predictive = [*shared, "--root-gate", "predictive"]
    for i, args in enumerate(
        [
            [*basic, "--root-gate", "base"],
            [*basic, "--temporal", "--root-gate", "expand"],
            [*basic, "--root-expand", "3", "--root-order", "temporal"],
            [*shared, "--root-gate", "invalid"],
            [*shared, "--root-prefix-work", "1000"],
            [*shared, "--root-gate", "base", "--root-model", model(1)],
            [*standalone, "--root-probes", "2"],
            [*standalone, "--temporal", "--root-probes", "65537"],
            [*standalone, "--temporal", "--root-order", "temporal"],
            [*standalone, *TEMPORAL, "--root-gate", "base"],
            [*standalone, *TEMPORAL, "--root-model", model(1)],
            predictive,
            *(
                [*predictive, "--root-model", bad]
                for bad in (
                    model(1).replace("v1,", "v2,"),
                    model(1, [0] * 27),
                    model(1, [0] * 29),
                    model(LIMIT + 1),
                    model(-LIMIT - 1),
                    model(1) + ",",
                    model(1) + "x",
                    model(1).replace("v1,1,", "v1,,"),
                )
            ),
        ]
    ):
        out = root / f"bad{i}"
        invoke([binary, "joint", "--source", source, "--out", out, *args], root, 2)
        require(not out.exists(), args)


if __name__ == "__main__":
    with tempfile.TemporaryDirectory(prefix="joint-temporal-") as tmp:
        binary, root = Path(sys.argv[1]).resolve(strict=True), Path(tmp)
        invalid(binary, root / "invalid")
        standalone(binary, root / "standalone")
        shared(binary, root / "shared")
        prefix(binary, root / "prefix")
    print("temporal gates, contact prices, history and independent proof replay passed")
