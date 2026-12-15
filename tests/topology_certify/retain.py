"""Price forced neutral contacts, then replay their shared-grammar admissions."""

import json
import sys
import tempfile
from itertools import combinations
from pathlib import Path

from joint_cli import check_literal, invoke, replay
from joint_g4 import run
from repl import require
from root_expand import write_inputs
from root_repair import Oracle, patterns
from temporal import model

LIMIT = 100_000_000


def hidden(decoy=False):
    """No singleton or pair helps. Three resolutions jointly save one change."""
    groups = ["abc", "def", "ghi"]
    outside = ("r",)
    if decoy:
        # Mark zero ties too, but never contributes to the saving.
        groups.insert(0, "012")
        outside = ("r", "s")
    first = (*map(tuple, groups), ("p", "q"), *outside)
    second = (*(((a, b), c) for a, b, c in groups), ("p", "r"), "q", *outside[1:])
    names = "".join(groups) + "pq" + "".join(outside)
    columns = ["abdegh" + "".join(outside), "pq", "pq", *groups]
    return [first, second], patterns(names, *columns), b"A" * len(columns)


def check_panel(trace, oracle):
    """Compare exact singleton witnesses and optional prices with all parses."""
    base = oracle.baseline
    costs = {}
    for _, marks, total, _ in oracle.prices.values():
        costs[marks] = min(total, costs.get(marks, total))

    def price(*ids):
        return min(c for m, c in costs.items() if set(m).issubset(ids))

    require(
        trace["version"] == 1
        and trace["scope"] == "advisory"
        and trace["baseline"] == base,
        trace,
    )
    require(trace["marks"] == oracle.counts[1], trace)
    rights = trace["rights"]
    ids = [r["mark"] for r in rights]
    require(trace["panel"] == len(ids), trace)
    require(sorted(set(ids)) == ids, ids)
    require(len({(r["hi"], r["lo"]) for r in rights}) == len(ids), ids)
    require(trace["eligible"] == sum(costs.get((i,)) == base for i in ids), trace)
    expected = [
        [a, b, price(a), price(b), price(a, b)] for a, b in combinations(ids, 2)
    ]
    require(trace["pairs"] == expected, trace["pairs"])
    for r in rights:
        i = r["mark"]
        require(r["cost"] == costs.get((i,)) and r["single"] == price(i), r)
        require(
            len(r["features"]) == 28
            and all(type(v) is int and 0 <= v <= 10_000_000 for v in r["features"]),
            r,
        )
        eligible = r["cost"] == base
        pairs = [(price(j) - price(i, j), j) for j in ids if j != i and eligible]
        triples = [
            (price(j, k) - price(i, j, k), j, k)
            for j, k in combinations(ids, 2)
            if eligible
            and trace["degree"] == 3
            and i not in (j, k)
            and price(j) == price(i, j)
            and price(k) == price(i, k)
        ]
        partner = other = None
        for kind, gains in (("pair", pairs), ("triple", triples)):
            good = [item for item in gains if item[0]]
            best = max((item[0] for item in good), default=0)
            require(
                r[kind + "_count"] == len(good)
                and r[kind + "_sum"] == sum(g[0] for g in good)
                and r[kind + "_best"] == best,
                r,
            )
            if best:
                chosen = min(g for g in good if g[0] == best)
                partner = chosen[1]
                if kind == "triple":
                    other = chosen[2]
        require((r["partner"], r["other"]) == (partner, other), r)


def standalone(binary, root):
    root.mkdir()
    data = hidden(decoy=True)
    source, donor = write_inputs(root, data)
    oracle = Oracle(*data)
    require((oracle.baseline, oracle.best) == (12, 11), oracle.minima)

    def call(name, *flags, chosen=True, same=False, cap=LIMIT, fixture=data, stop=None):
        out = root / name
        sub = root / f"{name}-inputs"
        if fixture is data:
            src, other, prices = source, donor, oracle
        else:
            sub.mkdir()
            src, other = write_inputs(sub, fixture)
            prices = Oracle(*fixture)
        command = [
            binary,
            "joint",
            "--root-repair",
            "--retain",
            "1",
            "--source",
            src,
            "--donor",
            src if same else other,
            "--out",
            out,
            *flags,
        ]
        invoke(command, root, 0 if chosen else 3)
        result = json.loads((out / "RESULT.json").read_bytes())
        witness = out / "witness.pb"
        require(result["work"] <= cap and result["scope"] == "witness_only", result)
        require(result["verified"] == witness.exists() == chosen, result)
        if stop:
            require(result["stop"] == stop, result)
        if stop == "work_cap":
            require(result["total"] is result["ua"] is None, result)
            return
        trace = json.loads((out / "trace.json").read_bytes())
        if same:
            require(
                not trace["eligible"] and not trace["rights"] and not trace["marks"],
                trace,
            )
        else:
            check_panel(trace, prices)
        check_history([trace])
        if not chosen:
            require(
                trace["mark"] is None and result["total"] is result["ua"] is None,
                result,
            )
        else:
            _, marks, _ = prices.witness(witness, fixture[1], fixture[2], result)
            require(
                result["total"] == trace["baseline"] and marks == (trace["mark"],),
                trace,
            )
        return trace

    default = call("default")
    require(default["degree"] == 3 and default["order"] == "triple", default)
    require(
        default["eligible"] == 4 and default["mark"] == 1 and default["rank"] == 0,
        default,
    )
    budget = json.loads((root / "default/RESULT.json").read_bytes())["work"]
    call("exact", "--retain-work", str(budget), cap=budget)
    call(
        "one-short",
        "--retain-work",
        str(budget - 1),
        cap=budget - 1,
        chosen=False,
        stop="work_cap",
    )
    for order, expected in (("direct", 0), ("pair", 0), ("triple", 1), ("temporal", 1)):
        trace = call(order, "--retain-order", order)
        require(trace["order"] == order and trace["mark"] == expected, trace)
        require(trace["pairs"] == default["pairs"], trace)
    pair = call("degree2", "--retain-degree", "2")
    require(pair["degree"] == 2 and pair["mark"] == 0, pair)
    last = call("last", "--retain-plan", "3", "--retain-panel", "128")
    require(last["mark"] == 0 and last["rank"] == 3, last)
    left = call("random-a", "--retain-order", "random")
    right = call("random-b", "--retain-order", "random")
    require(left == right, (left, right))
    call("same", same=True, chosen=False, stop="no_neutral")
    # All optional singleton prices tie. None of their forced witnesses do.
    no_ties = data[0], patterns(data[1], "01", "ab", "de", "gh", "pq"), b"AAAAA"
    none = call("no-ties", chosen=False, fixture=no_ties, stop="no_neutral")
    require(none["eligible"] == 0 and len(none["rights"]) == 8, none)
    require(all(r["single"] == 6 < r["cost"] for r in none["rights"]), none)
    single = call("one", "--retain-panel", "1", "--retain-plan", "-", chosen=False)
    require(len(single["rights"]) == 1 and not single["pairs"], single)
    # Sampling the panel is independent of the order used to choose a right.
    sample = ["--retain-panel", "3", "--seed", "77", "--retain-plan", "-"]
    a = call("sample-a", *sample, "--retain-order", "direct", chosen=False)
    b = call("sample-b", *sample, "--retain-order", "random", chosen=False)
    require(len(a["rights"]) == 3 and a["rights"] == b["rights"], (a, b))
    call("out-of-range", "--retain-plan", "4", chosen=False, stop="rank_unavailable")
    call("skip", "--retain-plan", "-", chosen=False, stop="skip")
    call("limited", "--retain-work", "1", cap=1, chosen=False, stop="work_cap")

    flags = ["--retain-order", "predictive", "--retain-model"]
    for intercept in (-(10**9), 0, 10**9):
        trace = call(
            f"constant-{intercept}", *flags, model(intercept), chosen=intercept > 0
        )
        require(all(int(r["value"]) == intercept for r in trace["rights"]), trace)
    # A negative triple coefficient makes the inert contact win. The same
    # zero-intercept model abstains if its largest eligible value is zero.
    slopes = [0] * 28
    slopes[5] = -2
    trace = call("slope", *flags, model(1, slopes))
    require(trace["mark"] == 0 and trace["rank"] == 0, trace)
    for r in trace["rights"]:
        require(int(r["value"]) == 1 - 2 * r["triple_best"], r)
    call("abstain", *flags, model(0, slopes), chosen=False, stop="abstain")
    forced = call("override", *flags, model(-1), "--retain-plan", "1")
    require(forced["rank"] == 1 and forced["mark"] == 2, forced)


def invalid(binary, root):
    root.mkdir()
    source, _ = write_inputs(root, hidden())
    shared = ["--shared-grammar", "--retain", "1"]
    predictive = [*shared, "--retain-order", "predictive"]
    for i, flags in enumerate(
        [
            ["--retain", "1"],
            ["--root-exchange", "--retain", "1"],
            ["--root-repair", "--retain", "2"],
            ["--root-repair", "--retain", "1", "--root-work", "1000"],
            ["--shared-grammar", "--retain", "0"],
            ["--shared-grammar", "--retain", "9"],
            ["--shared-grammar", "--retain-batch", "1"],
            ["--shared-grammar", "--retain-order", "direct"],
            ["--shared-grammar", "--retain-plan", "*"],
            [*shared, "--retain", "1"],
            [*shared, "--retain-order", "unknown"],
            [*shared, "--retain-work", "0"],
            [*shared, "--retain-work", str(2**64 - 1)],
            *([*shared, "--retain-panel", n] for n in ("0", "129")),
            *([*shared, "--retain-batch", n] for n in ("0", "9")),
            *([*shared, "--retain-degree", n] for n in ("1", "4")),
            *(
                [*shared, "--retain-plan", value]
                for value in ("-,*", "*2", "1,", ",0", "-1", "x", str(2**64))
            ),
            [*shared, "--retain-model", model(1)],
            predictive,
            *(
                [*predictive, "--retain-model", value]
                for value in (
                    model(1, [0] * 27),
                    model(1, [0] * 29),
                    model(1) + "x",
                    model(10**9 + 1),
                    model(-(10**9) - 1),
                )
            ),
        ]
    ):
        out = root / f"bad{i}"
        invoke([binary, "joint", "--source", source, "--out", out, *flags], root, 2)
        require(not out.exists(), flags)


def key(row):
    return row["hi"], row["lo"]


def temporal_value(f):
    def mean(value, count):
        if not count:
            return 0
        return (1024 * abs(value) // count) * (-1 if value < 0 else 1)

    return (
        1024 * (f[0] + f[2] + f[5])
        + mean(f[1], f[3])
        + mean(f[4], f[6])
        + mean(f[8] - f[9], f[14] + f[15])
        + mean(f[18] - f[19] + f[20] - f[21] + f[22] - f[23] - f[24], 3 * f[14])
        + mean(f[26] - f[27], f[14] + f[16])
    )


def check_history(traces):
    """Match both ends by name and reproduce the transported feature values."""
    prior = {}
    for trace in traces:
        base, tick = trace["baseline"], trace["tick"]
        rights = {r["mark"]: r for r in trace["rights"]}
        quotes = {i: {} for i in rights}
        for a, b, ca, cb, cab in trace["pairs"]:
            delta = ca + cb - base - cab
            quotes[a][key(rights[b])] = (delta, ca - cab, cb - cab)
            quotes[b][key(rights[a])] = (delta, cb - cab, ca - cab)
        current = {}
        for i, r in rights.items():
            first, count, old, ema = prior.get(key(r), (tick, 0, {}, None))
            now = quotes[i]
            common = old.keys() & now.keys()
            n = len(common)
            before = [
                sum(max(0, sign * old[k][j]) for k in common)
                for j in range(3)
                for sign in (1, -1)
            ]
            drift = [
                sum(abs(a - b) for a, b in zip(now[k], old[k], strict=True))
                for k in common
            ]
            pos = [max(0, z[0]) for z in now.values()]
            neg = [max(0, -z[0]) for z in now.values()]
            totals = [sum(pos), sum(neg)]
            f = [
                base - r["single"],
                r["pair_sum"],
                r["pair_best"],
                r["pair_count"],
                r["triple_sum"],
                r["triple_best"],
                r["triple_count"],
                max(0, r["cost"] - base) if r["cost"] is not None else 10_000_000,
                *totals,
                max(pos, default=0),
                max(neg, default=0),
                count,
                (tick - first) // 1000,
                n,
                len(now) - n,
                len(old) - n,
                1024 * sum(before[:2]) // n if n else 0,
                *before,
                sum(drift),
                drift.count(0),
                *(ema or (0, 0)),
            ]
            require(r["features"] == f, (r, f))
            require(int(r["temporal"]) == temporal_value(f), r)
            average = (
                totals
                if ema is None
                else [(a + b) // 2 for a, b in zip(ema, totals, strict=True)]
            )
            current[key(r)] = (first, count + 1, now, average)
        prior = current


def shared(binary, root):
    root.mkdir()
    data = hidden()
    oracle = Oracle(*data)
    source, donor = write_inputs(root, data)
    require((oracle.baseline, oracle.best) == (10, 9), oracle.minima)

    def exercise(name, attempts, batch, *options, cap=LIMIT):
        flags = (
            ["--retain", str(attempts), "--retain-batch", str(batch)]
            if attempts
            else []
        )
        out, result, events = run(
            binary,
            root,
            source,
            name,
            "--donor",
            donor,
            "--proof-work",
            "1000000",
            "--request-work",
            "1",
            "--root-work",
            str(LIMIT),
            "--temporal",
            *flags,
            *options,
            rounds=1,
        )
        require(result["lower_bound"] == result["upper_bound"] == 9, result)
        records = [e for e in events if e["event"] == "retention"]
        commits = [
            e for e in events if e["event"] == "commit" and e["reason"] == "retention"
        ]
        require(
            [e["id"] for e in records] == list(range(min(batch, attempts))), records
        )
        require(all(e["work"] <= cap for e in records), records)
        if attempts:
            require(result["retentions"] == len(records), result)
            require(result["retention_work"] == sum(e["work"] for e in records), result)
        require(
            [e["retention"] for e in commits]
            == [e["id"] for e in records if e["verified"]],
            commits,
        )
        (repair,) = [e for e in events if e["event"] == "root_repair"]
        (snapshot,) = [
            e for e in events if e.get("reason") == "donor" and e["event"] == "commit"
        ]
        traces = []
        admitted = set()
        tick = 0
        for e in records:
            i = e["id"]
            require(e["tick"] == tick, e)
            tick += e["work"]
            require(
                e["scope"] == "advisory" and e["snapshot"] == snapshot["snapshot"], e
            )
            literal = out / f"retain-{i:06}.pb"
            require(literal.exists() == e["verified"], e)
            if cap == 1:
                require(e["stop"] == "work_cap" and not e["verified"], e)
                continue
            trace = json.loads((out / f"retain-{i:06}.json").read_bytes())
            traces.append(trace)
            require(
                all(
                    trace[k] == e[k]
                    for k in ("id", "generation", "tick", "eligible", "mark", "rank")
                ),
                e,
            )
            require(trace["baseline"] == e["baseline"] == snapshot["total"] == 10, e)
            if not admitted:
                check_panel(trace, oracle)
            if not e["verified"]:
                require(e["mark"] is None, e)
                continue
            (row,) = [r for r in trace["rights"] if r["mark"] == trace["mark"]]
            (original,) = [r["mark"] for r in traces[0]["rights"] if key(r) == key(row)]
            require(row["cost"] == 10 and original not in admitted, row)
            total, ua = check_literal(literal, result)
            require(total == 10, e)
            _, marks, _ = oracle.witness(
                literal, data[1], data[2], {"total": total, "ua": ua}
            )
            require(set(marks) - admitted == {original}, (marks, admitted, row))
            admitted.add(original)
            (after,) = [c for c in commits if c["retention"] == i]
            require(
                after["accepted"] and after["offered_total"] == after["total"] == 10,
                after,
            )
            require(after["generation"] == snapshot["generation"] + 1, after)
            require(after["source_sha256"] != snapshot["source_sha256"], after)
            # In this fixture each tie changes the grammar while the incumbent
            # remains byte-identical. The next solve must use the new source.
            require(after["witness_sha256"] == snapshot["witness_sha256"], after)
            snapshot = after
        check_history(traces)
        require(
            repair["snapshot"] == snapshot["snapshot"]
            and repair["marks"] == 6 - len(admitted),
            repair,
        )
        if admitted:
            require(repair["verified"] and repair["total"] == 9, repair)
            (proof,) = [
                e
                for e in events
                if e["event"] == "proof" and e["reason"] == "root_repair"
            ]
            require(proof["verified"] and proof["upper_bound"] == 9, proof)
        else:
            require(
                not repair["verified"] and repair["stop"] == "no_strict_gain", repair
            )
        return out, result, traces

    plain, _, _ = exercise("disabled", 0, 0)
    require(not list(plain.glob("retain-*")), plain)
    exercise("capped", 1, 1, "--retain-work", "1", cap=1)
    out, result, traces = exercise(
        "batch", 3, 3, "--retain-plan", "-,*,1", "--retain-order", "temporal"
    )
    skipped, first, second = traces
    require(skipped["skipped"] and first["rank"] == 0 and second["rank"] == 1, traces)
    require(first["eligible"] == 3 and second["eligible"] == 2, traces)
    require(any(r["features"][24] for r in second["rights"]), second)
    # A diagnostic is never allowed to set either endpoint.
    for path in out.glob("retain-*.json"):
        path.write_text('{"baseline":0,"mark":999,"eligible":999}')
    replay(binary, out, result)

    # History alone unlocks the second attempt after a model abstention.
    slope = [0] * 28
    slope[12] = 2
    _, _, traces = exercise(
        "history",
        2,
        2,
        "--retain-order",
        "predictive",
        "--retain-model",
        model(-1, slope),
    )
    cold, warm = traces
    require(cold["mark"] is None and warm["mark"] is not None, traces)
    require(all(int(r["value"]) == -1 for r in cold["rights"]), cold)
    require(all(int(r["value"]) == 1 for r in warm["rights"]), warm)


if __name__ == "__main__":
    with tempfile.TemporaryDirectory(prefix="joint-retain-") as directory:
        binary, root = Path(sys.argv[1]).resolve(strict=True), Path(directory)
        invalid(binary, root / "invalid")
        standalone(binary, root / "standalone")
        shared(binary, root / "shared")
    print("forced tie prices, retention, history and independent proof replay passed")
