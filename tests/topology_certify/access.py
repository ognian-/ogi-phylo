"""Public composition of neutral proposals, stage measurements and proof priorities."""

import json
import sys
import tempfile
from collections import defaultdict
from functools import cache
from itertools import combinations
from pathlib import Path

from grammar_joint_cli import shapes
from joint_cli import invoke, replay
from joint_g4 import run
from rank import BUDGET, fields, planted
from repl import require
from replay import native
from root_expand import splitmix, write_inputs
from root_repair import Oracle, patterns


def delayed():
    """Marks 2,3 distract from two jointly useful neutral contacts 4,5."""
    groups = ["abc", "def", "ghi", "jkl", "mno", "pqr"]
    first = (*map(tuple, groups), ("y", "z"), "x")
    second = (*(((a, b), c) for a, b, c in groups), ("x", "y"), "z")
    cols = ["abdeghijklx", "abmnpqghixy", *groups, *(["yz"] * 8)]
    return [first, second], patterns("abcdefghijklmnopqrxyz", *cols), b"A" * len(cols)


def menus(binary, root):
    root.mkdir()

    def call(name, mode, data, panel=3, work=BUDGET, code=0):
        src, donor = write_inputs(root, data)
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
                "--root-work",
                str(work),
                "--neutral-mode",
                mode,
                "--neutral-panel",
                str(panel),
                "--neutral-triples",
                "0",
            ],
            root,
            code,
        )
        result = json.loads((out / "RESULT.json").read_bytes())
        witness = out / "witness.pb"
        require(result["work"] <= work and witness.exists() == (not code), result)
        if code:
            fields(result, verified=False, total=None, ua=None)
            return
        stats = result["neutral"]
        oracle = Oracle(*data)
        _, marks, _ = oracle.witness(witness, data[1], data[2], result)
        fields(
            stats, mode=mode, total=result["total"], marks=list(marks), complete=True
        )
        hub = stats["hub"]

        def price(*enabled):
            return min(
                c
                for _, m, c, _ in oracle.prices.values()
                if set(m).issubset(enabled) and len(set(m) - {hub}) <= 3
            )

        fields(stats, panel_total=price(hub, *stats["panel"]))
        if mode in ("parent", "context"):
            fields(stats, fallback_total=price(hub, *stats["fallback"]))
            require(
                0 < stats["fallback_work"] <= stats["panel_work"] <= stats["work"],
                stats,
            )
        if mode == "context":
            require(0 < stats["context_work"] <= stats["selection_work"], stats)
            for i, j, hi, ij, hij in stats["arrows"]:
                require(
                    hij < hi
                    and (hi, ij, hij) == (price(hub, i), price(i, j), price(hub, i, j)),
                    stats,
                )
        return stats

    data = delayed()
    for mode in ("slots", "parent"):
        ordinary = call(mode, mode, data)
        fields(ordinary, hub=0, panel=[1, 2, 3], total=26)
    selected = call("context", "context", data)
    fields(
        selected,
        hub=0,
        panel=[1, 4, 5],
        total=25,
        winner="panel",
        fallback=[1],
        fallback_total=26,
        marks=[0, 1, 4, 5],
    )
    require(
        sorted(selected["arrows"]) == [[4, 5, 27, 27, 26], [5, 4, 27, 27, 26]], selected
    )
    # Here all three positive voters matter. Displacing two would lose
    # the strict four-contact gain, so the positive prefix has to survive.
    for mode in ("context", "parent"):
        fallback = call("all-" + mode, mode, planted(bonus=2))
        fields(
            fallback,
            hub=3,
            fallback=[0, 1, 2],
            winner="fallback",
            marks=[0, 1, 2, 3],
            total=61,
            fallback_total=61,
        )
        call("limited-" + mode, mode, data, work=1, code=3)


def named_covers(path):
    graph = native(path)
    children = defaultdict(list)
    for parent, _, child, _ in graph.edges:
        children[parent].append(child)

    @cache
    def names(v):
        if not children[v]:
            return frozenset([graph.names[v]])
        return frozenset().union(*(names(c) for c in children[v]))

    n = sum(v not in children for v in graph.names)
    return {v: names(v) for v in graph.names if 1 < len(names(v)) < n}


def check_priority(out, events, policy):
    exercised = False
    for event in events:
        if event["event"] != "proof":
            continue
        priority = event["proof_priority"]
        covers = named_covers(out / event["snapshot"] / "source.pb")
        current = set(covers.values())
        require(priority["work"] <= priority["allowance"], priority)
        fields(
            priority,
            mode=policy,
            status="complete" if "previous_snapshot" in event else "initial",
        )
        if "previous_snapshot" in event:
            previous = set(
                named_covers(out / event["previous_snapshot"] / "source.pb").values()
            )
            changed = priority["changed_nodes"]
            selected = priority["selected_nodes"]
            fields(
                priority,
                previous_covers=len(previous),
                current_covers=len(current),
                added=len(current - previous),
                removed=len(previous - current),
                count=len(selected),
            )
            require(len(changed) == len(set(selected)) == len(selected), priority)
            require(all(covers[v] not in previous for v in changed), priority)
            require(all(v in covers for v in selected), priority)
            if policy == "changed":
                require(selected == changed, priority)
            if event["reason"] == "incumbent":
                # The first fork has no explicit request competing for a
                # place. Rebuild both schedules from named descendant sets.
                names = sorted(frozenset().union(*current))
                reps = {c: min(v for v in covers if covers[v] == c) for c in current}

                def mix(x):
                    return splitmix(x - 0x9E3779B97F4A7C15)

                def key(c, names=names):
                    return mix(0x9E3779B97F4A7C15 ^ sum(1 << names.index(i) for i in c))

                born = sorted(
                    current - previous,
                    key=lambda c: (-min(len(c), len(names) - len(c)), key(c)),
                )
                blind = sorted(current, key=lambda c: mix(key(c) ^ priority["seed"]))
                order = born if policy == "changed" else blind[: len(born)]
                fields(
                    priority,
                    changed_nodes=[reps[c] for c in born],
                    selected_nodes=[reps[c] for c in order],
                    nominated=len(born),
                    changed_nominated=len(set(order) - previous),
                )
            exercised |= bool(changed)
    require(exercised, policy)


def check_quotes(trace, data):
    """Enumerate all named trees for the first fork, then minimize by support."""
    oracle = Oracle(*data)
    fields(
        trace, version=1, scope="advisory", prior=False, newly=0, marks=oracle.counts[1]
    )
    ids = [c["mark"] for c in trace["contacts"]]
    require(ids == list(range(min(oracle.counts[1], trace["panel"]))), trace)
    envelope = trace["envelope"]
    censored = any(root["censored"] for root in trace["roots"])

    def verify(row, roots):
        rows = [
            (cost, len(m), m, root)
            for root, m, cost, _ in oracle.prices.values()
            if root in roots
        ]
        best = [min(t for t in rows if t[1] <= k) for k in range(3)]
        curve = [v for v, _, _, _ in best]
        supports = [list(m) for _, _, m, _ in best]
        if row is envelope:
            ties = [
                sum(
                    any(t[0] == curve[k] and t[1] <= k and t[3] == r for t in rows)
                    for r in roots
                )
                for k in range(3)
            ]
            fields(
                row,
                winners=[r for _, _, _, r in best],
                ties=[ties[0], None, None] if censored else ties,
            )
            reachable = [True] * len(ids)
        else:
            reachable = [any(i in m for _, _, m, _ in rows) for i in ids]
            if row["bound"] is not None:
                require(row["bound"] <= min(rows)[0], row)
            if row["censored"]:
                fields(
                    row,
                    curve=[curve[0], None, None],
                    supports=[[], None, None],
                    single=[None] * len(ids),
                    pairs=[],
                    priced=0,
                )
                return
            fields(
                row,
                reachable=reachable,
                margin=[c - v for c, v in zip(curve, envelope["curve"], strict=True)],
            )

        def quote(*enabled):
            return min(c for c, _, m, _ in rows if set(m).issubset(enabled))

        costs = [quote(i) if reachable[i] else None for i in ids]
        pairs = []
        for i, j in combinations((i for i in ids if reachable[i]), 2):
            c = quote(i, j)
            pairs.append(
                [
                    i,
                    j,
                    c,
                    str(costs[i] + costs[j] - curve[0] - c),
                    costs[i] - c,
                    costs[j] - c,
                ]
            )
        fields(
            row,
            curve=curve,
            supports=supports,
            single=costs,
            pairs=pairs,
            priced=len(pairs),
        )

    require({r["root"] for r in trace["roots"]} == set(oracle.roots), trace)
    verify(envelope, oracle.roots)
    for root in trace["roots"]:
        verify(root, [root["root"]])


def request_fixture():
    # The request lowers the cost from 95 to 65, exposing a new local
    # replacement. That last singleton can save one further change.
    trees, leaves, ref = planted(bonus=2)
    cols = ["abcdfghijkl"] * 3 + ["cdegjkqrst", "acghjks", "pqs"]
    extra = patterns(leaves, *cols)
    return trees, {k: v + extra[k] for k, v in leaves.items()}, ref + b"A" * len(cols)


def shared(binary, root):
    root.mkdir()

    def exercise(
        name,
        *,
        data=None,
        post=None,
        request_only=False,
        screen=False,
        priority=None,
        panel=32,
        limit=5000000,
        rounds=1,
        proof=1000000,
        discover=None,
    ):
        data = data or request_fixture()
        src, donor = write_inputs(root, data)
        flags = [
            "--access-work",
            str(limit),
            "--access-panel",
            str(panel),
            "--access-rounds",
            "1",
            "--route-work",
            str(BUDGET),
            "--route",
            "discover" if discover else "abstain",
        ]
        if discover:
            flags.extend(
                [
                    "--neutral-mode",
                    discover,
                    "--neutral-panel",
                    "3",
                    "--neutral-triples",
                    "0",
                ]
            )
        if post:
            flags.extend(["--post-request", post])
        if request_only:
            flags.append("--access-request-only")
        if screen:
            flags.append("--access-screen")
        if priority:
            flags.extend(["--proof-priority", priority])
        out, result, events = run(
            binary,
            root,
            src,
            name,
            "--donor",
            donor,
            "--proof-work",
            str(proof),
            "--request-work",
            "2000000",
            *flags,
            status="bounded" if proof > 1 else "unresolved",
            rounds=rounds,
        )
        config = result["settings"]
        fields(
            config,
            access_work=limit,
            access_panel=panel,
            access_rounds=1,
            access_screen=screen,
        )
        require(
            config.get("post_request") == post
            and config.get("access_request_only", False) == request_only
            and config.get("proof_priority") == priority,
            config,
        )
        if priority and proof > 1:
            check_priority(out, events, priority)
        spent = measured = repairs = 0
        stages = []
        traces = {}
        prior = None
        for e in events:
            kind = e["event"]
            if kind not in ("route", "root_repair", "request", "condition", "access"):
                continue
            left = BUDGET - spent
            spent += e["work"]
            require(spent <= BUDGET, e)
            if kind == "route":
                fields(e, budget=left)
            if kind != "access":
                continue
            stage = e["stage"]
            mode = post if stage == "request" and post else "observe"
            fields(
                e,
                id=len(stages),
                scope="advisory",
                round=0,
                mode=mode,
                screened=screen,
                allowance=min(left, limit),
                remaining=BUDGET - spent,
                prior=bool(prior),
            )
            require(e["work"] <= e["allowance"], e)
            measured += e["work"]
            stages.append(stage)
            witness = out / f"access-{e['id']:06}.pb"
            require(witness.exists() == e["verified"] == e["eligible"], e)
            if not e["complete"]:
                require("trace" not in e and not e["verified"], e)
                require(not witness.with_suffix(".json").exists(), e)
                prior = None
                continue
            path = out / e["trace"]
            trace = json.loads(path.read_bytes())
            traces[stage] = trace
            fields(
                trace,
                panel=panel,
                mode="new_single" if mode == "new" else mode,
                prior=bool(prior),
                newly=e["newly"],
                screened=screen,
            )
            fields(e, curve=trace["envelope"]["curve"])
            if stage == "before":
                check_quotes(trace, data)
            if prior:
                known = {(hi, lo) for _, hi, lo in prior["catalog"]}
                fields(
                    trace,
                    newly=sum(
                        m is not None and (hi, lo) not in known
                        for m, hi, lo in trace["catalog"]
                    ),
                )
                keys = [(c["hi"], c["lo"]) for c in prior["contacts"]]
                require(
                    keys
                    == [(c["hi"], c["lo"]) for c in trace["contacts"][: len(keys)]],
                    trace,
                )
            if screen:
                saved = trace["screen"]
                fields(
                    saved,
                    marks=e["marks"],
                    roots=e["roots"],
                    threshold=e["incumbent"],
                    work=e["screen_work"],
                )
                require(saved["survivors"] <= saved["reachable"] <= e["marks"], saved)
            prior = trace
            selected = trace["selected"]
            if not selected:
                fields(e, selected=[], eligible=False, total=None, actual_ua=None)
                continue
            fields(
                e,
                selected=selected["marks"],
                total=selected["total"],
                actual_ua=selected["ua"],
                eligible=True,
            )
            require(e["total"] < min(e["incumbent"], e["curve"][0]), e)
            # Check the literal against the complete named grammar at the
            # request barrier, before the admission changes the local IDs.
            basis = list(shapes(out / e["snapshot"] / "source.pb"))
            oracle = Oracle(basis, *data[1:])
            _, marks, _ = oracle.witness(witness, *data[1:], selected)
            require(list(marks) == e["selected"], e)
            repairs += 1
            for event in ("commit", "proof"):
                (accepted,) = [
                    v
                    for v in events
                    if v["event"] == event and v["reason"] == "post_request"
                ]
                fields(accepted, access=e["id"], request=e["request"])
                require(accepted.get("accepted", accepted.get("verified")), accepted)
        fields(
            result,
            access_calls=len(stages),
            route_work=spent,
            access_work=measured,
            post_repairs=repairs,
        )
        expected = ["before", "repair", "search"]
        if proof > 1:
            expected.insert(2, "request")
        if request_only:
            expected = [s for s in expected if s == "request"]
        require(stages == expected, stages)
        if limit == 5000000:
            require(list(traces) == expected, traces.keys())
        return out, result, traces, events

    plain, _, rows, _ = exercise("observe", priority="changed", rounds=2)
    fields(rows["before"]["envelope"], curve=[95, 93, 92])
    fields(rows["request"]["envelope"], curve=[65, 64, 64])
    fields(rows["request"], newly=3, selected=None)
    _, _, observed, _ = exercise("observe-request", request_only=True)
    fields(observed["request"], prior=False, newly=0, selected=None)
    fields(observed["request"]["envelope"], curve=[65, 64, 64])
    watched, _, screened, _ = exercise(
        "screened", priority="shuffle", screen=True, rounds=2
    )
    require(
        (plain / "witness.pb").read_bytes() == (watched / "witness.pb").read_bytes(),
        plain,
    )
    require(any(r["censored"] for r in screened["before"]["roots"]), screened["before"])
    for stage, raw in rows.items():
        # Screening can censor expensive per-root curves but must preserve
        # every global price, including directed signed pair effects.
        for key in ("curve", "supports", "single", "pairs", "winners"):
            require(
                raw["envelope"][key] == screened[stage]["envelope"][key], (stage, key)
            )
    for mode in ("new", "single"):
        out, result, traces, events = exercise(
            "post-" + mode,
            post=mode,
            screen=mode == "single",
            panel=2 if mode == "single" else 32,
        )
        fields(traces["request"]["selected"], marks=[8], total=64)
        fields(result, post_repairs=1)
        if mode == "single":
            # With no earlier measurements, mark 8 is still affordable
            # and eligible even though it lies outside the tracked pair.
            only, cheaper, measured, _ = exercise(
                "single-request", post=mode, screen=True, request_only=True, panel=2
            )
            fields(cheaper, post_repairs=1, access_calls=1)
            fields(
                measured["request"],
                prior=False,
                newly=0,
                selected=traces["request"]["selected"],
            )
            require(cheaper["access_work"] < result["access_work"], cheaper)
            require(
                (only / "access-000000.pb").read_bytes()
                == (out / "access-000002.pb").read_bytes(),
                only,
            )
        if mode == "new":
            # Stop one unit short of publishing the request-stage winner.
            # The next observation starts with no usable prior.
            cap = next(
                e["work"] for e in events if e["event"] == "access" and e["verified"]
            )
            _, limited, partial, _ = exercise("squeeze", post=mode, limit=cap - 1)
            fields(limited, post_repairs=0)
            require(set(partial) == {"before", "repair", "search"}, partial.keys())
            fields(partial["search"], prior=False, newly=0)
    # Mutating a measurement cannot change a proof endpoint.
    sidecar = out / "access-000002.json"
    sidecar.write_text(json.dumps({"envelope": {"curve": [0, 0, 0]}}))
    replay(binary, out, result)
    _, _, traces, _ = exercise("pair", data=planted(bonus=2), post="pair")
    fields(traces["request"]["selected"], marks=[0, 3], total=65)
    _, _, only, _ = exercise(
        "pair-request", data=planted(bonus=2), post="pair", request_only=True
    )
    fields(only["request"], selected=traces["request"]["selected"])
    _, result, tiny, events = exercise(
        "cap", limit=1, post="pair", priority="changed", proof=1
    )
    require(not tiny and result["post_repairs"] == 0, result)
    for e in events:
        if e["event"] == "proof":
            fields(e["proof_priority"], count=0, selected_nodes=[], changed_nodes=[])
    for mode, total in (("parent", 26), ("context", 25)):
        _, _, _, events = exercise("route-" + mode, discover=mode, data=delayed())
        first = next(e for e in events if e["event"] == "root_repair")
        fields(first, verified=True, total=total)


def invalid(binary, root):
    root.mkdir()
    src, donor = write_inputs(root, delayed())
    shared = ["--shared-grammar", "--rounds", "1"]
    route = [*shared, "--route", "abstain", "--route-work", "1000"]
    work = ["--access-work", "100"]
    priority = ["--proof-priority", "changed"]
    bad = [
        [*shared, *work],
        ["--root-repair", *work],
        [*route, "--access-screen"],
        [*route, "--access-request-only"],
        [*route, *work, "--access-request-only", "--unguided"],
        [*route, *work, "--access-request-only", "--post-request", "new"],
        [*route, "--access-panel", "2"],
        [*route, "--access-rounds", "1"],
        [*route, "--post-request", "pair"],
        [*route, *work, "--post-request", "unknown"],
        [*route, *work, "--post-request", "new", "--unguided"],
        [*route, *work, "--access-rounds", "2"],
        [*shared, *priority, "--unguided"],
        ["--root-repair", *priority],
        [*shared, "--proof-priority", "wrong"],
        *([*route, "--access-work", v] for v in ("0", str(2**64 - 1))),
        *([*route, *work, "--access-panel", v] for v in ("0", "65")),
        *([*route, "--neutral-mode", v] for v in ("parent", "context")),
    ]
    for i, flags in enumerate(bad):
        out = root / f"bad{i}"
        invoke(
            [binary, "joint", "--source", src, "--donor", donor, "--out", out, *flags],
            root,
            2,
        )
        require(not out.exists(), flags)


if __name__ == "__main__":
    with tempfile.TemporaryDirectory(prefix="joint-access-") as directory:
        root, binary = Path(directory), Path(sys.argv[1]).resolve(strict=True)
        invalid(binary, root / "bad")
        menus(binary, root / "frozen")
        shared(binary, root / "shared")
    print(
        "neutral contexts, access measurements, new proposals and proof priority passed"
    )
