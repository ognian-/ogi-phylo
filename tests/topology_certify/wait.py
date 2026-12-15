"""Public delayed schedules, paid rank gates, repeat measurements and neutral search."""

import json
import sys
import tempfile
from pathlib import Path

from joint_cli import invoke
from joint_g4 import run
from rank import BUDGET, PILOT, check_features, fields, model, planted
from repl import require
from root_expand import write_inputs
from root_repair import Oracle, patterns
from route import uphill_fixture

ARMS = ("wide", "exchange", "abstain", "wait-wide", "wait-exchange")
ALWAYS = 10**18


def neutral():
    """The pair 0,1 and the triple 0,2,3 each save one. All four save two."""
    groups = ["abc", "def", "ghi", "jkl"]
    first = (*map(tuple, groups), ("p", "q"), "r")
    second = (*(((a, b), c) for a, b, c in groups), ("p", "r"), "q")
    cols = ["abdeghir", "abghjkrp", *groups, *(["pq"] * 5)]
    return [first, second], patterns("abcdefghijklpqr", *cols), b"A" * len(cols)


def discover(binary, root):
    root.mkdir()

    def call(name, mode, *args, data=None, work=BUDGET, code=0):
        data = data or neutral()
        inputs = write_inputs(root, data, dag=len(data[0]) > 2)
        out = root / name
        invoke(
            [
                binary,
                "joint",
                "--root-repair",
                "--source",
                inputs[0],
                "--donor",
                inputs[1],
                "--out",
                out,
                "--root-work",
                str(work),
                "--neutral-mode",
                mode,
                *args,
            ],
            root,
            code,
        )
        result = json.loads((out / "RESULT.json").read_bytes())
        witness = out / "witness.pb"
        fields(result, verified=not code)
        require(result["work"] <= work and witness.exists() == (not code), result)
        if code:
            fields(result, stop="work_cap", total=None, ua=None)
            return
        stats = result["neutral"]
        oracle = Oracle(*data)
        _, marks, _ = oracle.witness(witness, data[1], data[2], result)
        fields(stats, mode=mode, total=result["total"], marks=list(marks))
        require(stats["work"] <= result["work"], stats)

        # Compare optional panel and fallback costs against all parses,
        # including those omitting the hub or any zero-gain contact.
        def best(ids, degree):
            return min(
                c
                for _, m, c, _ in oracle.prices.values()
                if len(m) <= degree and set(m) <= ids
            )

        fields(stats, base_total=best(set(range(oracle.counts[1])), 2))
        if stats["panel_total"] is not None:
            allowed = {stats["hub"], *stats["panel"]}
            fields(
                stats,
                panel_total=min(
                    c
                    for _, m, c, _ in oracle.prices.values()
                    if set(m) <= allowed and len(set(m) - {stats["hub"]}) <= 3
                ),
            )
        for a, b, c, value in stats["trials"]:
            require(
                a < b < c
                and best({a, b, c}, 2) == oracle.baseline
                and best({a, b, c}, 3) == value,
                stats,
            )
        return stats, result["work"]

    slots, used = call("slots", "slots")
    fields(
        slots,
        hub=0,
        positive=1,
        zero=2,
        panel=[1, 2, 3],
        base_total=19,
        panel_total=18,
        total=18,
        winner="panel",
        marks=[0, 1, 2, 3],
    )
    require(len(slots["trials"]) == 4, slots)
    # Leave only the base chart and publication allowance. Even when
    # discovery stops, the verified two-contact gain must survive.
    fallback, _ = call("reserve", "slots", work=used - slots["work"] + 100)
    fields(fallback, complete=False, winner="base", total=19, marks=[0, 1])
    call("tiny", "slots", work=1, code=3)
    off = ["--neutral-triples", "0"]
    positive, _ = call("positive", "positive", *off)
    fields(positive, panel=[1], zero=0, trials=[], winner="base", total=19)
    # A two-element panel has room only for the two exploratory zeroes.
    small, _ = call("two", "slots", "--neutral-panel", "2", *off)
    fields(small, panel=[2, 3], positive=0, zero=2, total=19)
    for seed, ids, total in ((1, [1, 6, 2], 19), (70, [1, 2, 3], 18)):
        rand, _ = call(f"seed{seed}", "random", "--seed", str(seed), *off)
        fields(rand, panel=ids, total=total, trials=[])
    # Each parent has three slots with two possible missing children.
    # A rotating pass reaches all eight assignments at each parent.
    trees, leaves, ref = uphill_fixture()
    trees.append((*(((a, c), b) for a, b, c in ("abc", "def", "ghi")), ("q", "r"), "p"))
    rotated, _ = call(
        "rotated",
        "slots",
        "--neutral-triples",
        "64",
        "--neutral-rotate",
        data=(trees, leaves, ref),
    )
    require(len({tuple(t[:3]) for t in rotated["trials"]}) >= 24, rotated)
    fields(rotated, total=7)
    # A triple unreachable from any positive pair, in every panel mode.
    for mode in ("positive", "slots", "random"):
        triple, _ = call(
            "triple-" + mode, mode, "--neutral-triples", "2", data=uphill_fixture()
        )
        fields(
            triple,
            hub=None,
            panel=[],
            trials=[[3, 4, 5, 8], [0, 1, 2, 7]],
            triple=1,
            base_total=8,
            total=7,
            winner="triple",
            marks=[0, 1, 2],
        )


def token(
    version="r2", threshold=0, scores=(1, 2, 0, 4, 5), costs=(0, 0, 0, 0, 0), slope=None
):
    raw = [threshold]
    for i, (cost, value) in enumerate(zip(costs, scores, strict=True)):
        weights = [0] * (12 if version == "g1" else 48)
        if slope and i == slope[0]:
            weights[slope[1]] = slope[2]
        raw.extend([cost, value, *weights])
    return version + "," + ",".join(map(str, raw))


def check_watch(decisions):
    first, second = [e["rank"] for e in decisions[:2]]
    panels = []
    for i, r in enumerate((first, second)):
        watched = r["watch"]
        contacts = watched["contacts"]
        panels.append(contacts)
        fields(
            watched,
            complete=True,
            initial=i == 0,
            baseline=r["baseline"],
            count=len(contacts),
        )
        require(0 < watched["work"] <= r["work"], watched)
        for state in ("present", "missing", "absent", "ambiguous"):
            fields(watched, **{state: sum(c["status"] == state for c in contacts)})
        for j, c in enumerate(contacts):
            require((c["mark"] is not None) == (c["status"] == "missing"), c)
            if not j:
                fields(c, conditional_gain=None)
            if c["status"] == "present":
                fields(c, single_gain=0)
            elif c["status"] in ("absent", "ambiguous"):
                fields(c, single_gain=None, conditional_gain=None)
    before, after = panels
    require([c["mark"] for c in before] == [first["hub"], *first["ids"]], before)
    require([c["conditional_gain"] for c in before[1:]] == first["gains"], before)
    require(
        all(c["status"] == "missing" and c["single_gain"] == 0 for c in before), before
    )
    for old, new in zip(before, after, strict=True):
        fields(new, hi=old["hi"], lo=old["lo"])
    for kind in ("single", "conditional"):
        field = kind + "_gain"
        changed = sum(
            a[field] != b[field] and None not in (a[field], b[field])
            for a, b in zip(before, after, strict=True)
        )
        fields(second["watch"], **{"changed_" + kind: changed})


def shared(binary, root):
    root.mkdir()

    def exercise(
        name,
        policy,
        choice,
        reason="fixed",
        *,
        watch=False,
        work=PILOT,
        model_token=None,
        gate=None,
        rounds=2,
    ):
        data = neutral() if policy == "discover" else planted(bonus=2)
        source, donor = write_inputs(root, data)
        flags = ["--rank-work", str(work)] if work else []
        if watch:
            flags.append("--rank-watch")
        if model_token:
            flags.extend(["--route-model", model_token])
        if gate:
            flags.extend(["--rank-gate", gate])
        if policy == "discover":
            flags.extend(["--neutral-mode", "slots"])
        out, result, events = run(
            binary,
            root,
            source,
            name,
            "--donor",
            donor,
            "--route",
            policy,
            "--proof-work",
            "1000000",
            "--request-work",
            "10000",
            "--route-work",
            str(BUDGET),
            *flags,
            status="bounded",
            rounds=rounds,
        )
        config = result["settings"]
        require(
            config.get("rank_watch", False) == watch
            and config.get("rank_gate") == gate,
            config,
        )
        calls, decisions = [], []
        spent = measured = 0
        for e in events:
            kind = e["event"]
            if kind == "route":
                i = len(decisions)
                selected = choice.removeprefix("wait-") if i else choice
                fields(e, id=i, selected=selected, policy=policy, budget=BUDGET - spent)
                require(("gate" in e) == bool(gate and not i), e)
                if i and (policy == "rank" or choice.startswith("wait-")):
                    fields(e, reason="continuation")
                if "rank" in e:
                    check_features(e)
                    rank = e["rank"]
                    require(rank["work"] <= work and rank["work"] <= e["work"], rank)
                    measured += rank["work"]
                decisions.append(e)
            elif kind in (
                "root_repair",
                "exchange",
                "uphill",
                "retention",
                "condition",
                "request",
            ):
                fields(e, route=len(decisions) - 1)
                if kind not in ("condition", "request"):
                    arm = decisions[-1]["selected"]
                    require(arm in ("wide", "exchange", "discover"), e)
                    fields(
                        e,
                        event="exchange" if arm == "exchange" else "root_repair",
                        allowance=BUDGET - spent,
                    )
                    calls.append(e)
            else:
                continue
            spent += e["work"]
            require(spent <= BUDGET, e)
        fields(
            result,
            route_work=spent,
            route_remaining=BUDGET - spent,
            routes=rounds,
            decision_work=sum(e["work"] for e in decisions),
        )
        require(result.get("rank_work", 0) == measured, result)
        first = decisions[0]
        fields(first, reason=reason)
        paid = work and (not gate or first["gate"]["buy"])
        expected = [0] if paid else []
        if watch and first["rank"]["complete"]:
            expected.append(1)
            check_watch(decisions)
        require(
            [i for i, d in enumerate(decisions) if "rank" in d] == expected, decisions
        )
        if choice == "abstain" or (rounds == 1 and choice.startswith("wait-")):
            require(not calls, calls)
        elif choice.startswith("wait-"):
            require(calls and calls[0]["route"] == 1, calls)
            require(
                any(e["event"] == "request" and e["route"] == 0 for e in events), events
            )
        if policy == "discover":
            fields(config, neutral_mode="slots", neutral_panel=8, neutral_triples=4)
            fields(calls[0], verified=True, total=18, producer="discover")
            fields(calls[0]["neutral"], winner="panel", marks=[0, 1, 2, 3])
            require(
                any(
                    e["event"] == "commit" and e.get("accepted") and e["total"] == 18
                    for e in events
                ),
                events,
            )
        return first, (out / "witness.pb").read_bytes()

    exercise("discover", "discover", "discover", work=0)
    exercise("last", "wait-wide", "wait-wide", work=0, rounds=1)
    for arm in ARMS:
        _, before = exercise("raw-" + arm, arm, arm, work=0, rounds=3)
        decision, after = exercise("watch-" + arm, arm, arm, watch=True, rounds=3)
        require(before == after, decision)
    exercise("short-watch", "abstain", "abstain", watch=True, work=1)

    # Equal scores prefer the earlier schedule. A strict margin is needed
    # to displace abstention. The final row uses a signed spectral response.
    ranked = token(scores=(1, 2, -1, 4, 0), slope=(4, 44, 5))
    high, _ = exercise("r2", "rank", "wait-exchange", "rank_model", model_token=ranked)
    fields(high["rank"], scores=["1", "2", "-1", "4", "5"])
    for name, choice, margin, why in (
        ("tied", "wait-wide", 0, "rank_model"),
        ("margin", "abstain", 4, "rank_abstain"),
    ):
        exercise(
            name,
            "rank",
            choice,
            why,
            model_token=token(threshold=margin, scores=(1, 2, 0, 4, 4)),
        )

    available = BUDGET - high["work"] + high["rank"]["work"]
    # A slope on site count, one of the twelve ordinary pre-pilot inputs,
    # leaves a gap of one. Test both sides of the purchase threshold.
    for name, threshold, choice, reason, limit, cost in [
        ("skip", 0, "wait-wide", "gate", PILOT, 1),
        ("buy", 1, "wait-exchange", "rank_model", PILOT, 1),
        ("failed", 1, "wait-wide", "gate_incomplete", 1, 1),
        ("over", 1, "abstain", "gate_budget", high["rank"]["work"] - 1, available),
    ]:
        cheap = token(
            "g1",
            threshold,
            (0, -2, -1, -12, 4),
            costs=(0, 0, 0, cost, 0),
            slope=(3, 2, 1),
        )
        first, _ = exercise(
            name, "rank", choice, reason, model_token=ranked, gate=cheap, work=limit
        )
        fields(
            first["gate"],
            threshold=str(threshold),
            scores=["0", "-2", "-1", "5", "4"],
            choice="wait-wide",
            gap=1,
            available=available,
            buy=threshold == 1,
            estimate=cost,
        )
    # Only abstention is affordable in the cheap menu.
    costs = (BUDGET, BUDGET, 0, BUDGET, BUDGET)
    for threshold in (-1, ALWAYS):
        buy = threshold == ALWAYS
        first, _ = exercise(
            "single" + str(threshold),
            "rank",
            "wait-exchange" if buy else "abstain",
            "rank_model" if buy else "gate",
            model_token=ranked,
            gate=token("g1", threshold, costs=costs),
        )
        fields(first["gate"], choice="abstain", gap=ALWAYS, buy=buy)


def invalid(binary, root):
    root.mkdir()
    src, donor = write_inputs(root, neutral())
    shared = ["--shared-grammar", "--rounds", "2", "--route-work", "1000", "--route"]
    pilot = ["--rank-work", "1000"]
    rank = [*shared, "rank", *pilot]
    watch = ["--rank-watch"]
    mode = ["--neutral-mode", "slots"]
    frozen = ["--root-repair", *mode]
    bad = [
        [*shared, "discover"],
        [*shared, "discover", *mode, *pilot],
        [*shared, "wide", *mode],
        ["--root-repair", "--neutral-mode", "typo"],
        ["--root-repair", "--neutral-panel", "4"],
        [*frozen, *pilot],
        [*frozen, "--root-expand", "3"],
        [*frozen, "--root-trials", "1"],
        [*frozen, "--root-combinations", "100"],
        [*frozen, "--neutral-triples", "65"],
        [*frozen, "--neutral-triples", "0", "--neutral-rotate"],
        ["--root-repair", "--neutral-rotate"],
        *([*frozen, "--neutral-panel", n] for n in ("1", "13")),
        [*rank, *watch],
        [*shared, "abstain", *watch],
        ["--root-repair", *pilot, *watch],
        [
            "--shared-grammar",
            "--rounds",
            "1",
            "--route-work",
            "1000",
            "--route",
            "wide",
            *pilot,
            *watch,
        ],
        [*rank, "--rank-gate", token("g1")],
        [*rank, "--rank-gate", token("g1"), "--route-model", model()],
        [*shared, "wide", *pilot, "--rank-gate", token("g1")],
    ]
    for version in ("g1", "r2"):
        prefix = (
            [*rank, "--route-model", token(), "--rank-gate"]
            if version == "g1"
            else [*rank, "--route-model"]
        )
        valid = token(version)
        for malformed in (
            valid + ",0",
            valid.rsplit(",", 1)[0],
            token(version, costs=(0, 0, 1, 0, 0)),
            token(version, threshold=-2),
            token(version, threshold=ALWAYS + 1),
            token(version, scores=(0, 0, 0, 0, 10**9 + 1)),
        ):
            bad.append([*prefix, malformed])
    for i, flags in enumerate(bad):
        out = root / f"bad{i}"
        invoke(
            [binary, "joint", "--source", src, "--donor", donor, "--out", out, *flags],
            root,
            2,
        )
        require(not out.exists(), flags)


if __name__ == "__main__":
    with tempfile.TemporaryDirectory(prefix="joint-wait-") as directory:
        root, binary = Path(directory), Path(sys.argv[1]).resolve(strict=True)
        invalid(binary, root / "bad")
        discover(binary, root / "frozen")
        shared(binary, root / "shared")
    print(
        "deferred routes, rank gates, repeat measurements and neutral discovery passed"
    )
