"""Price forced neutral donors on frozen inputs and replay paired live d4 runs."""

import argparse
import csv
import os
import sys
from collections import defaultdict
from concurrent.futures import ThreadPoolExecutor
from itertools import combinations, product
from math import prod
from pathlib import Path

from d1_contacts import ARCHIVE
from expand_frozen import SEED, history, sources
from paired_clades import join, reduce_pool, stabilize
from qualify_joint import REPLAY, digest, ledger, read, require, table, write
from root_qualify import Menu, Union, verify_witness
from temporal_frozen import MANIFEST, ORDER, PANEL, controls, invoke, lineage

WORK = 5_000_000_000
LIVE = ("skip", "triple")


def command(binary, folder, paths, arm=None, seed=SEED):
    cmd = [
        binary,
        "joint",
        "--shared-grammar" if arm else "--root-repair",
        "--source",
        paths[0],
        "--out",
        folder / "run",
        "--seconds",
        120,
        "--memory-mib",
        4096,
        "--seed",
        seed,
        "--retain",
        3 if arm else 1,
        "--retain-panel",
        16 if arm else 32,
        "--retain-degree",
        3,
        "--retain-order",
        "triple",
        "--retain-work",
        WORK,
    ]
    for p in paths[1:]:
        cmd += ["--donor", p]
    if arm:
        cmd += [
            "--retain-batch",
            3,
            "--root-work",
            60_000_000_000,
            "--search-seconds",
            16,
            "--slice-jobs",
            1,
            "--rounds",
            1,
            "--proof-work",
            500_000_000,
            "--proof-candidates",
            0,
        ]
    if arm == "skip":
        cmd += ["--retain-plan", "-,-,-"]
    return cmd


def run(out, binary, cpus):
    require(
        set(cpus) <= os.sched_getaffinity(0) and len(set(cpus)) == len(cpus) == 2,
        "two CPUs",
    )
    require(sorted(PANEL) == sorted(ORDER), "incomplete panel")
    files = {case: sources(case) for case in PANEL}
    inputs = {p for paths in files.values() for p in paths}
    pins = {str(p): digest(p) for p in [binary, REPLAY, *sorted(inputs)]}
    posthoc = positive_seed()
    out.mkdir(parents=True)
    (out / "runner.py").write_bytes(Path(__file__).read_bytes())
    write(
        out / "PLAN.json",
        {
            "argv": sys.argv,
            "pins": pins,
            "driver": digest(Path(__file__)),
            "posthoc_FH": posthoc,
            "cases": ORDER,
            "live": LIVE,
            "controls": MANIFEST,
            "seed": SEED,
            "work": WORK,
            "files": {k: list(map(str, paths)) for k, paths in files.items()},
        },
    )

    def solve(case, cpu, arm=None, seed=SEED):
        d = out / "live" / case / arm if arm else out / "native" / case
        if seed != SEED:
            d = out / "posthoc" / case
        d.mkdir(parents=True)
        cmd = command(binary, d, files[case], arm, seed)
        t = invoke(d, cmd, cpu, "solve", (0, 3))
        r = read(d / "run/RESULT.json")
        print(
            cpu,
            case,
            arm or "-",
            r.get("stop"),
            r.get("total", r.get("upper_bound")),
            round(t["cpu_s"], 3),
            flush=True,
        )
        if arm:
            invoke(
                d,
                [sys.executable, "-B", REPLAY, d / "run", "--larch3", binary],
                cpu,
                "replay",
                (0,),
            )

    def lane(i):
        for case in ORDER[i::2]:
            solve(case, cpus[i])
        solve("d4", cpus[i], LIVE[i])
        if i == 0:
            solve("FH", cpus[i], seed=posthoc)

    with ThreadPoolExecutor(max_workers=2) as pool:
        list(pool.map(lane, (0, 1)))
    require(all(digest(Path(p)) == h for p, h in pins.items()), "input changed")


def forced(menu, allowed):
    """Price exact use of each specified singleton and the empty support.

    For a fixed used contact its parent belongs to just one child slot or
    is the current node. Combine that slot's exact messages with unmarked
    messages everywhere else. Reduction never mixes distinct obligations.
    """
    ref = menu.ref
    weights = menu.weights(range(len(ref)))
    messages = {}

    def add(pool, mask, cost):
        if mask not in pool or pool[mask][0] > cost:
            pool[mask] = (cost, None)

    def reduce(candidates):
        return [
            (m, c, t) for m, (c, t) in reduce_pool(candidates, ref, weights).items()
        ]

    def combine(pools):
        if prod(map(len, pools)) > 128:
            pools = stabilize(pools, ref, weights)
        require(prod(map(len, pools)) <= 50_000, "large independent product")
        merged = {}
        for choice in product(*pools):
            mask, cost, *_ = join([(m, c) for m, c, _ in choice], ref, weights)
            add(merged, mask, cost)
        return reduce(merged)

    for node in menu.order:
        if node not in menu.slots:
            m = tuple(
                sorted((s, b) for s, b in menu.u.states[node].items() if s in weights)
            )
            messages[node] = {None: [(m, 0, None)]}
            continue
        pools, forced_slots = [], {}
        for j, slot in enumerate(menu.slots[node]):
            candidates = defaultdict(dict)
            for child, mark in slot:
                if mark is not None and mark not in allowed:
                    continue
                choices = messages[child]
                uses = choices.items() if mark is None else [(mark, choices[None])]
                for key, rows in uses:
                    for m, cost, _ in rows:
                        add(candidates[key], m, cost)
            pools.append(reduce(candidates.pop(None)))
            for key, rows in candidates.items():
                require(key not in forced_slots, "forced contact in two siblings")
                forced_slots[key] = (j, reduce(rows))
        data = {None: combine(pools)}
        for key, (j, pool) in forced_slots.items():
            data[key] = combine([*pools[:j], pool, *pools[j + 1 :]])
        messages[node] = data
    costs = {}
    for top in menu.tops:
        for key, rows in messages[top].items():
            for mask, cost, _ in rows:
                total = cost + sum(weights[s] for s, b in mask if not b & ref[s])
                costs[key] = min(total, costs.get(key, total))
    return costs


def price(scores, subset):
    return min(
        scores.get(t, scores[()])
        for n in range(len(subset) + 1)
        for t in combinations(sorted(subset), n)
    )


def opportunities(scores):
    """Strict supports identify all potentially useful orientations before the tie test."""
    base = scores[()]
    for support, exact in scores.items():
        if len(support) not in (2, 3, 4):
            continue
        for a in support:
            if price(scores, [a]) != base:
                continue
            other = tuple(b for b in support if b != a)
            if any(
                price(scores, [a, *t]) < price(scores, t)
                for n in range(1, len(other))
                for t in combinations(other, n)
            ):
                continue
            delta = price(scores, other) - exact
            if delta > 0:
                yield a, other, delta


TEMPORAL = ARCHIVE / "atg-temporal.CjBMtnKj/frozen"
KEYS = "7bdf609c6e2c9d5bc55543e048d684e9139111d0e8b3f95b53757e7793457aea"
MASK = (1 << 64) - 1


def identities(case):
    manifest = TEMPORAL / "SHA256SUMS"
    require(digest(manifest) == KEYS, "changed lineage manifest")
    pins = {
        TEMPORAL / name: h
        for h, name in (r.split("  ", 1) for r in manifest.read_text().splitlines())
    }
    path = TEMPORAL / "native" / case / "measured/run/trace.json"
    require(digest(path) == pins[path], "changed lineage control")
    return {i: key for key, i in lineage(read(path)).items() if i is not None}


def mix(x):
    x = ((x ^ (x >> 30)) * 0xBF58476D1CE4E5B9) & MASK
    x = ((x ^ (x >> 27)) * 0x94D049BB133111EB) & MASK
    return x ^ (x >> 31)


def priority(key, seed):
    h, l = key
    return mix(l ^ mix(h ^ seed))


def sample(keys, seed, size=32):
    return set(sorted(keys, key=lambda m: (priority(keys[m], seed), m))[:size])


def positive_seed():
    """Post-hoc control. Require a known productive FH pair to be visible."""
    keys = identities("FH")
    partners = {6042, 6183, 13705}
    # Screen cheaply before reranking all 13,734 marks.
    for seed in range(1, 1_000_001):
        if priority(keys[7898], seed) >> 55 or all(
            priority(keys[m], seed) >> 55 for m in partners
        ):
            continue
        ids = sample(keys, seed)
        if 7898 in ids and partners & ids:
            return seed
    raise ValueError("positive-control seed unavailable")


def retry(out, binary, cpu):
    plan = read(out / "PLAN.json")
    require(digest(binary) == plan["pins"][str(binary)], "binary changed")
    (out / "retry").mkdir()
    (out / "retry.py").write_bytes(Path(__file__).read_bytes())
    cases = [
        case
        for case in PANEL
        if read(out / "native" / case / "run/RESULT.json")["stop"] == "width_cap"
    ]
    write(
        out / "retry/PLAN.json",
        {"cases": cases, "panel": 8, "seed": SEED, "driver": digest(Path(__file__))},
    )
    for case in cases:
        d = out / "retry" / case
        d.mkdir()
        cmd = command(binary, d, sources(case))
        cmd[cmd.index("--retain-panel") + 1] = 8
        invoke(d, cmd, cpu, "solve", (0, 3))
        print("retry", case, read(d / "run/RESULT.json")["stop"], flush=True)


def menu_for(paths):
    u = Union()
    for path in paths:
        u.add(path)
    return Menu(u)


def check_trace(t, r, costs, scores, skip=False):
    """Check exact singletons, optional pair prices and oriented savings."""
    base = t["baseline"]
    ids = [row["mark"] for row in t["rights"]]
    require(
        t["scope"] == "advisory" and t["degree"] == 3 and t["order"] == "triple",
        "wrong retention mode",
    )
    require(
        base == costs[None] == r["baseline"] == r["unmarked"], "changed empty price"
    )
    require(
        ids == sorted(set(ids)) and len(ids) == r["panel"] == t["panel"], "wrong panel"
    )
    joins = {(a, b): (x, y, z) for a, b, x, y, z in t["pairs"]}
    require(
        len(joins) == len(t["pairs"]) and list(joins) == list(combinations(ids, 2)),
        "pair domain",
    )
    for (a, b), (x, y, z) in joins.items():
        require(
            x == min(base, costs[a]) and y == min(base, costs[b]) and z <= min(x, y),
            "wrong pair corners",
        )
        if scores:
            require(z == price(scores, (a, b)), "wrong optional pair")
    eligible = []
    for row in t["rights"]:
        a = row["mark"]
        require(
            costs[a] == row["cost"] and row["single"] == min(base, costs[a]),
            "wrong forced cost",
        )
        if row["cost"] == base:
            eligible.append(row)
        partners = ()
        for kind, n in (("pair", 1), ("triple", 2)):
            if not scores:
                continue
            wins = []
            if costs[a] == base:
                for other in combinations((i for i in ids if i != a), n):
                    if n == 2 and any(
                        price(scores, (a, b)) < price(scores, (b,)) for b in other
                    ):
                        continue
                    delta = price(scores, other) - price(scores, (a, *other))
                    if delta > 0:
                        wins.append((delta, other))
            best = max((x for x, _ in wins), default=0)
            require(
                (row[kind + "_best"], row[kind + "_sum"], row[kind + "_count"])
                == (best, sum(x for x, _ in wins), len(wins)),
                "wrong oriented price",
            )
            if wins:
                partners = min(v for x, v in wins if x == best)
        if scores:
            require(
                (row["partner"], row["other"]) == (partners + (None, None))[:2],
                "wrong partner tie-break",
            )
    require(len(eligible) == r["eligible"] == t["eligible"], "wrong eligibility")
    chosen = None
    if eligible and not skip:
        chosen = min(
            eligible,
            key=lambda v: (
                -v["triple_best"],
                -v["triple_sum"],
                -v["pair_best"],
                -v["pair_sum"],
                v["mark"],
            ),
        )
    require(
        t["mark"] == r["mark"] == (chosen["mark"] if chosen else None), "wrong choice"
    )
    require(r["skipped"] == t["skipped"] == (chosen is None), "skip mismatch")
    return chosen


def assess(case):
    """Historical strict rows are read only by this post-run grading stage."""
    old = read(dict(controls())[case] / "RESULT.json")
    keys = identities(case)
    scores = history()[0][case][0] if case != "cross" else None
    offers = list(opportunities(scores)) if scores else []
    specs = [("native", SEED)]
    if case == "FH":
        specs.append(("posthoc", positive_seed()))
    allowed = {k for k, _, _ in offers}
    for _, seed in specs:
        allowed.update(sample(keys, seed))
    if len(keys) <= 128:
        allowed.update(keys)
    menu = menu_for(sources(case))
    require(len(menu.contact) == len(keys) == old["marks"], "changed contact catalog")
    costs = forced(menu, allowed)
    require(
        set(costs) == allowed | {None} and costs[None] == old["baseline"],
        "missing price",
    )
    if scores:
        require(
            all(price(scores, (k,)) == min(costs[k], scores[()]) for k in allowed),
            "conflicting singleton prices",
        )
    return old, keys, scores, offers, specs, menu, costs


def standalone(out, case):
    old, keys, scores, offers, specs, menu, costs = assess(case)
    if (out / "retry" / case).exists():
        specs.append(("retry", SEED))
    rows, orientation, evidence = [], [], []
    base = old["baseline"]
    for a, other, gain in offers:
        orientation.append(
            {
                "case": case,
                "mark": a,
                "degree": len(other) + 1,
                "partners": ",".join(map(str, other)),
                "gain": gain,
                "forced": costs[a],
                "penalty": costs[a] - base,
                "before": price(scores, other),
                "after": price(scores, (*other, a)),
            }
        )
    for group, seed in specs:
        d = out / group / case
        r, timing = read(d / "run/RESULT.json"), read(d / "solve.json")
        witness = d / "run/witness.pb"
        require(
            r["verified"] == (timing["returncode"] == 0) == witness.is_file(),
            "witness status",
        )
        require(
            r["scope"] == "witness_only"
            and r["work"] <= WORK
            and r["settings"]["seed"] == seed,
            "wrong command",
        )
        require(
            all(r[k] == old[k] for k in ("marks", "roots", "partitions")),
            "changed domain",
        )
        if r["stop"] == "width_cap":
            require(
                not r["verified"] and not (d / "run/trace.json").exists(),
                "partial panel published",
            )
            rows.append(
                {
                    "case": case,
                    "group": group,
                    "seed": seed,
                    "marks": len(keys),
                    "panel": r["panel"],
                    "baseline": base,
                    "eligible": None,
                    "uphill": None,
                    "downhill": None,
                    "pairs": None,
                    "triples": None,
                    "stop": r["stop"],
                    "mark": None,
                    "total": None,
                    "ua": None,
                    "root": None,
                    "work": r["work"],
                    "peak_bytes": r["peak_bytes"],
                    "cpu_s": round(timing["cpu_s"], 6),
                    "wall_s": timing["wall_ns"] / 1e9,
                    "witness_sha256": None,
                }
            )
            continue
        t = read(d / "run/trace.json")
        ids = sample(keys, seed, 8 if group == "retry" else 32)
        require(
            {v["mark"]: (v["hi"], v["lo"]) for v in t["rights"]}
            == {i: keys[i] for i in ids},
            "wrong lineage sample",
        )
        if scores is None:
            scores = local_frontier(menu, ids)
        chosen = check_trace(t, r, costs, scores)
        require(
            (chosen is not None) == r["verified"]
            and r["stop"] == ("verified" if chosen else "no_neutral"),
            "incomplete retention",
        )
        root = sha = None
        if chosen:
            require(r["forced_cost"] == base == r["total"], "nonneutral tree")
            root, marks = verify_witness(menu, witness, r["total"], r["ua"])
            require(marks == (chosen["mark"],), "wrong exact support in literal")
            sha = digest(witness)
        for v in t["rights"]:
            evidence.append(
                {
                    "case": case,
                    "group": group,
                    "mark": v["mark"],
                    "cost": v["cost"],
                    "penalty": v["cost"] - base,
                    "selected": v["mark"] == r["mark"],
                    "pair_sum": v["pair_sum"],
                    "triple_sum": v["triple_sum"],
                }
            )
        rows.append(
            {
                "case": case,
                "group": group,
                "seed": seed,
                "marks": len(keys),
                "panel": len(ids),
                "baseline": base,
                "eligible": t["eligible"],
                "uphill": sum(costs[i] > base for i in ids),
                "downhill": sum(costs[i] < base for i in ids),
                "pairs": sum(v["pair_count"] for v in t["rights"]),
                "triples": sum(v["triple_count"] for v in t["rights"]),
                "stop": r["stop"],
                "mark": r["mark"],
                "total": r["total"],
                "ua": r["ua"],
                "root": root,
                "work": r["work"],
                "peak_bytes": r["peak_bytes"],
                "cpu_s": round(timing["cpu_s"], 6),
                "wall_s": timing["wall_ns"] / 1e9,
                "witness_sha256": sha,
            }
        )
    print("checked", case, flush=True)
    return rows, orientation, evidence


def local_frontier(menu, ids):
    """Check optional prices with a separate subset-dominance chart."""
    from copy import copy

    from d1_frontier import frontier

    reduced = copy(menu)
    reduced.slots = {
        p: [
            [(child, mark) for child, mark in slot if mark is None or mark in ids]
            for slot in slots
        ]
        for p, slots in menu.slots.items()
    }
    return frontier(reduced, 3)[0]


def live(out):
    rows, visits = [], []
    parent = []
    original = identities("d4")
    names = {key: i for i, key in original.items()}
    for arm in LIVE:
        d = out / "live/d4" / arm
        run = d / "run"
        r = read(run / "RESULT.json")
        validation = read(d / "replay.stdout")
        settings = r["settings"]
        require(
            settings["retain_order"] == "triple"
            and settings.get("retain_plan") == ("-,-,-" if arm == "skip" else None),
            "live arm mismatch",
        )
        require(
            all(
                r[k] == validation[k]
                for k in (
                    "lower_bound",
                    "upper_bound",
                    "gap",
                    "status",
                    "globally_optimal",
                    "observations_sha256",
                    "reference_sha256",
                    "grammar",
                )
            ),
            "mismatched replay",
        )
        best = validation["best_checked"]
        require(
            all(
                best[k] == r["best_checked"][k]
                for k in ("TOTAL", "actual_UA", "literal_sha256")
            ),
            "wrong checked tree",
        )
        require(
            read(d / "replay.json")["returncode"] == 0
            and validation["proofs"] == len(r["proofs"]),
            "proof replay",
        )
        log = ledger(run)
        events = defaultdict(list)
        for event in log:
            events[event["event"]].append(event)
        (request,) = events["request"]
        (root,) = events["root_repair"]
        (condition,) = events["condition"]
        (search,) = events["search"]
        (bootstrap,) = [c for c in events["commit"] if c["reason"] == "donor"]
        # Receipt bytes also include wall-clock stage timings.
        first = validation["evidence"][0]
        require(
            first["commit_sha256"] == bootstrap["commit_sha256"]
            and first["proof_sha256"] == digest(run / first["dir"] / "proof.txt"),
            "wrong parent proof",
        )
        parent.append({k: v for k, v in first.items() if k != "proof_sha256"})
        profiles = {x["index"]: x for x in events["profile"]}
        decisions = events["retention"]
        commits = {
            c["retention"]: c for c in events["commit"] if c["reason"] == "retention"
        }
        require(
            len(decisions) == r["retentions"] == 3
            and sum(e["work"] for e in decisions) == r["retention_work"],
            "wrong retention batch",
        )
        require(
            log.index(decisions[-1])
            < log.index(root)
            < log.index(request)
            < log.index(search),
            "wrong intervention order",
        )
        remaining = original.copy()
        for i, event in enumerate(decisions):
            require(
                event["id"] == i and event["complete"] and event["searches"] == 0,
                "missing attempt",
            )
            t = read(run / f"retain-{i:06}.json")
            ids = {v["mark"] for v in t["rights"]}
            expected = dict(enumerate(remaining.values()))
            sample_ids = sample(expected, SEED, 16)
            require(
                {v["mark"]: (v["hi"], v["lo"]) for v in t["rights"]}
                == {j: expected[j] for j in sample_ids},
                "wrong live lineage",
            )
            owner = Path(profiles[event["candidate"]]["file"])
            paths = [
                run / owner.parent.name / owner.name,
                run / event["snapshot"] / "source.pb",
                run / "donor-000000.pb",
            ]
            menu = menu_for(paths)
            require(
                len(menu.contact) == t["marks"] == len(remaining), "wrong live catalog"
            )
            costs = forced(menu, ids)
            scores = local_frontier(menu, ids)
            chosen = check_trace(t, event, costs, scores, arm == "skip")
            require(
                (chosen is not None) == event["verified"] == (i in commits),
                "unconfirmed donor",
            )
            before = event["incumbent"]
            mark = source_mark = sha = None
            if chosen:
                require(before == event["total"] == costs[None], "nonneutral donor")
                mark = chosen["mark"]
                source_mark = names[expected[mark]]
                del remaining[source_mark]
                witness = run / f"retain-{i:06}.pb"
                _, marks = verify_witness(menu, witness, before, event["ua"])
                require(marks == (mark,), "wrong live forced support")
                require(
                    commits[i]["accepted"]
                    and commits[i]["generation"] == event["generation"] + 1,
                    "missing live admission",
                )
                sha = digest(witness)
            visits.append(
                {
                    "arm": arm,
                    "id": i,
                    "generation": event["generation"],
                    "marks": event["marks"],
                    "eligible": t["eligible"],
                    "pairs": sum(v["pair_count"] for v in t["rights"]),
                    "triples": sum(v["triple_count"] for v in t["rights"]),
                    "total": before,
                    "local_mark": mark,
                    "original_mark": source_mark,
                    "work": event["work"],
                    "stop": event["stop"],
                    "witness_sha256": sha,
                }
            )
        require(root["marks"] == len(remaining), "missing root transport")
        rows.append(
            {
                "arm": arm,
                "admissions": len(commits),
                "generation": r["grammar"]["generation"],
                "edges": r["grammar"]["edges"],
                "missing": root["marks"],
                "root_stop": root["stop"],
                "request_total": request["total"],
                "actions": condition["actions"],
                "minimum": condition["minimum"],
                "search_total": search["total"],
                "retention_work": r["retention_work"],
                "proofs": validation["proofs"],
                "lower": validation["lower_bound"],
                "upper": validation["upper_bound"],
                "total": best["TOTAL"],
                "ua": best["actual_UA"],
                "cpu_s": round(read(d / "solve.json")["cpu_s"], 6),
                "replay_cpu_s": round(read(d / "replay.json")["cpu_s"], 6),
                "literal_sha256": best["literal_sha256"],
            }
        )
    require(parent[0] == parent[1], "different initial grammar or proof")
    return rows, visits


def reprice(out):
    """What does physically adding the selected positive-control donor expose?"""
    run = out / "posthoc/FH/run"
    mark = read(run / "RESULT.json")["mark"]
    require(mark == 7898, "positive control missed known pair")
    first = menu_for(sources("FH"))
    catalog = [r[1:4] for r in first.catalog()]
    first.u.add(run / "witness.pb")
    second = Menu(first.u)
    require(
        [r[1:4] for r in second.catalog()] == catalog[:mark] + catalog[mark + 1 :],
        "unexpected production change",
    )
    scores = history()[0]["FH"][0]
    partners = (6042, 6183, 13705)
    local = {p: p - (p > mark) for p in partners}
    after = forced(second, set(local.values()))
    current = local_frontier(second, set(local.values()))
    rows = []
    for n in range(4):
        for other in combinations(partners, n):
            ids = tuple(local[p] for p in other)
            expected = price(scores, (mark, *other))
            require(price(current, ids) == expected, "recomposition mismatch")
            if n == 1:
                require(after[ids[0]] == expected, "forced partner mismatch")
            rows.append(
                {
                    "installed": mark,
                    "partners": ",".join(map(str, other)),
                    "new_ids": ",".join(map(str, ids)),
                    "before": price(scores, other),
                    "after": expected,
                }
            )
    return rows


def diversity(orientations):
    """Retrospective coverage control on the FHB +1 obligations."""
    from fractions import Fraction

    support = {3: defaultdict(set), 4: defaultdict(set)}
    for row in orientations:
        if row["case"] == "FHB" and row["degree"] in support and row["penalty"] == 1:
            require(row["gain"] == 1, "expected binary interaction matrix")
            support[row["degree"]][row["mark"]].add(row["partners"])
    result = []
    classes = []
    for degree, rows in support.items():
        by_support = defaultdict(set)
        for k, r in rows.items():
            by_support[frozenset(r)].add(k)
        classes.append({frozenset(c) for c in by_support.values()})
        cols = sorted(set().union(*rows.values()))
        vectors = {k: [Fraction(int(c in s)) for c in cols] for k, s in rows.items()}
        pivot = []

        def dot(u, v):
            return sum(a * b for a, b in zip(u, v, strict=True))

        while vectors:
            k = min(vectors, key=lambda i: (-dot(vectors[i], vectors[i]), i))
            basis = vectors.pop(k)
            norm = dot(basis, basis)
            if not norm:
                break
            pivot.append(k)
            for i, v in vectors.items():
                multiplier = dot(basis, v) / norm
                vectors[i] = [x - multiplier * y for x, y in zip(v, basis, strict=True)]
        rank = len(pivot)
        direct = sorted(rows, key=lambda i: (-len(rows[i]), i))
        unique = [i for i in direct if min(by_support[frozenset(rows[i])]) == i]
        greedy = []
        seen = set()
        while len(greedy) < rank:
            k = min(rows.keys() - set(greedy), key=lambda i: (-len(rows[i] - seen), i))
            greedy.append(k)
            seen.update(rows[k])
        for method, order in (
            ("sum", direct),
            ("distinct", unique),
            ("pivot", pivot),
            ("cover", greedy),
        ):
            for b, k in enumerate(order[:rank], 1):
                prefix = order[:b]
                result.append(
                    {
                        "degree": degree,
                        "rows": len(rows),
                        "classes": len(by_support),
                        "rank": rank,
                        "order": method,
                        "budget": b,
                        "mark": k,
                        "pairs": len(set().union(*(support[3][i] for i in prefix))),
                        "triples": len(set().union(*(support[4][i] for i in prefix))),
                    }
                )
    require(classes[0] == classes[1], "row equivalence changed across orders")
    return result


def reports(out, results):
    panel = [r for p, _, _ in results for r in p]
    orientations = [r for _, o, _ in results for r in o]
    evidence = [r for _, _, e in results for r in e]
    runs, visits = live(out)
    for name, rows in [
        ("panel", panel),
        ("orientations", orientations),
        ("coverage", diversity(orientations)),
        ("forced", evidence),
        ("live", runs),
        ("visits", visits),
        ("reprice", reprice(out)),
    ]:
        path = out / f"{name}.tsv"
        if not path.exists():
            table(path, rows)
            continue
        expected = [
            {k: "" if v is None else str(v) for k, v in row.items()} for row in rows
        ]
        with path.open(newline="") as stream:
            require(
                list(csv.DictReader(stream, delimiter="\t")) == expected,
                f"changed {name}",
            )


def grade(out):
    from concurrent.futures import ProcessPoolExecutor

    plan = read(out / "PLAN.json")
    require(
        digest(out / "runner.py") == plan["driver"]
        and digest(out / "retry.py") == read(out / "retry/PLAN.json")["driver"],
        "changed capture",
    )
    for case in PANEL:
        require(
            all(plan["pins"][str(p)] == digest(p) for p in sources(case)),
            "changed inputs",
        )
    with ProcessPoolExecutor(max_workers=2) as pool:
        results = list(pool.map(standalone, [out] * len(PANEL), PANEL))
    reports(out, results)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("stage", choices=("run", "retry", "grade"))
    parser.add_argument("out", type=Path)
    parser.add_argument("--binary", type=Path)
    parser.add_argument("--cpus", default="9,11")
    a = parser.parse_args()
    if a.stage in ("run", "retry") and not a.binary:
        parser.error("--binary is required for run and retry")
    if a.stage == "retry":
        retry(a.out.resolve(), a.binary.resolve(strict=True), int(a.cpus.split(",")[0]))
    elif a.stage == "run":
        run(
            a.out.resolve(),
            a.binary.resolve(strict=True),
            tuple(map(int, a.cpus.split(","))),
        )
    else:
        grade(a.out.resolve())


if __name__ == "__main__":
    main()
