"""Reprice fixed contacts and compare immediate and delayed commitments on old forks."""

import argparse
import csv
import os
import sys
from concurrent.futures import ThreadPoolExecutor
from itertools import product
from pathlib import Path
from queue import Empty, SimpleQueue

from d1_contacts import ARCHIVE
from expand_frozen import sources
from qualify_joint import digest, ledger, read, require, write
from rank_trials import CAP, PANEL, RANK_WORK, SETTINGS, tools
from route_frozen import report
from temporal_frozen import invoke

PREVIOUS = ARCHIVE / "atg-rank.Q7xS7tXe"
STUDY = PREVIOUS / "study"
ARMS = ("wide", "exchange", "wait-wide", "wait-exchange", "abstain")
HISTORY = {
    "study/PLAN.json": "7c99c3793094338dfc6edc14b41e4e9de846dde69f134256b24055ce05926e4d",
    "study/held.tsv": "fee0b3e92c12df7760d47746809893ecf70f9a15370d5e829ec07cbcfa4803a2",
    "frozen/live/PLAN.json": "3c0215823b899f4fa9bbbc46915035fb1472398f7426fe9fd185ff889675a96b",
    "frozen/live.tsv": "42aa33249ef8321d318901cdf23befa691ba9f603ff7367ce4c91d0e9f6f245b",
}
D4_WORK = 5_000_000_000
D4_PROBE = 50_000_000


def inputs():
    require(
        all(digest(PREVIOUS / p) == h for p, h in HISTORY.items()),
        "changed previous experiment",
    )
    prior = read(STUDY / "PLAN.json")
    require(
        (prior["settings"], prior["panel"], prior["rank_work"], prior["cap"])
        == (SETTINGS, PANEL, RANK_WORK, CAP),
        "changed settings",
    )
    keys = [f"fresh{k}-{i:03}" for i in range(30) for k in (5, 7)]
    require(prior["held"] == keys, "unexpected founders")
    paths = {"d4": sources("d4")}
    d4 = read(PREVIOUS / "frozen/live/PLAN.json")
    require(all(digest(p) == d4["pins"][str(p)] for p in paths["d4"]), "d4 inputs")
    for case in keys:
        paths[case] = [STUDY / "inputs" / case / f"{i}.pb" for i in range(3)]
        for p in paths[case]:
            require(prior["pins"][str(p.relative_to(STUDY))] == digest(p), str(p))
    return paths


def command(exe, paths, d, case, arm):
    cmd = [exe, "joint", "--shared-grammar", "--source", paths[0], "--out", d / "run"]
    for p in paths[1:]:
        cmd += ["--donor", p]
    settings = SETTINGS.copy()
    if case == "d4":
        for key, value in (
            ("--route-work", D4_WORK),
            ("--proof-work", 500_000_000),
            ("--rounds", 2),
            ("--seconds", 180),
        ):
            settings[settings.index(key) + 1] = str(value)
    cmd += [
        *settings,
        "--route",
        arm,
        "--rank-work",
        D4_PROBE if case == "d4" else RANK_WORK,
        "--rank-panel",
        PANEL,
        "--rank-hub",
        "votes",
        "--rank-watch",
    ]
    return list(map(str, cmd))


def plan(out, exe):
    files = inputs()
    return {
        f"{k}/{arm}": command(exe, files[k], out / k / arm, k, arm)
        for k, arm in product(files, ARMS)
    }


def run(out, install, cpus):
    require(
        set(cpus) <= os.sched_getaffinity(0) and len(set(cpus)) == len(cpus),
        "unavailable cpu",
    )
    pins = tools(install)
    cmds = plan(out, pins["exe"])
    out.mkdir(parents=True)
    (out / "runner.py").write_bytes(Path(__file__).read_bytes())
    write(
        out / "PLAN.json",
        {
            "argv": sys.argv,
            "tools": pins,
            "driver": digest(out / "runner.py"),
            "prior": HISTORY,
            "commands": cmds,
        },
    )
    tasks = SimpleQueue()
    for name in cmds:
        tasks.put(name)

    def lane(cpu):
        while True:
            try:
                name = tasks.get_nowait()
            except Empty:
                return
            d = out / name
            d.mkdir(parents=True)
            st = invoke(d, cmds[name], cpu, "solve", (0, 3))
            rp = invoke(
                d,
                [
                    sys.executable,
                    "-B",
                    pins["helper"],
                    d / "run",
                    "--larch3",
                    pins["exe"],
                ],
                cpu,
                "replay",
                (0,),
            )
            r = read(d / "run/RESULT.json")
            print(
                cpu,
                name,
                r["lower_bound"],
                r["upper_bound"],
                r.get("rank_work"),
                round(st["cpu_s"] + rp["cpu_s"], 3),
                flush=True,
            )

    with ThreadPoolExecutor(max_workers=len(cpus)) as pool:
        list(pool.map(lane, cpus))
    require(pins == tools(install), "capture build changed")


def catalog(m):
    """Match named partitions, including installed edges, independently of local numbering."""
    from retention_frozen import MASK, mix

    def word(seed):
        def tag(s, x):
            return mix((x & MASK) ^ (int.from_bytes(s.encode(), "big") << 32))

        cover = {
            c: sum(mix(i ^ seed) for i in c) & MASK for c in set(m.u.cover.values())
        }
        slot = {c: tag("SLOT", k) for c, k in cover.items()}
        rule = {}
        for v in m.aliases:
            parts = m.u.partitions[v]
            rule[v] = (
                tag("RULE", sum(slot[c] for c in parts) ^ len(parts))
                if parts
                else tag("LEAF", cover[m.u.cover[v]])
            )

        def edge(p, c):
            return tag("EDGE", tag("PORT", rule[p] + slot[m.u.cover[c]]) + rule[c])

        return edge

    hi, lo = map(word, (0x243F6A8885A308D3, 0xA4093822299F31D0))
    by_key, by_mark = {}, {}
    for p, slots in m.slots.items():
        for group in slots:
            for c, mark in group:
                key = hi(p, c), lo(p, c)
                desc = m.u.partitions[p], m.u.cover[c], m.u.partitions[c]
                require(key not in by_key, "ambiguous watch identity")
                by_key[key] = (mark, desc)
                if mark is not None:
                    by_mark[mark] = key
    return by_key, by_mark


def fixed_prices(m, marks, known):
    """Optional DP restricted to watched rights. Rebuild the old second difference matrix."""
    from rank_frozen import exact_spectrum
    from retention_frozen import local_frontier, price

    scores = local_frontier(m, set(marks) - {None})
    base = scores[()]

    def f(*indices):
        return price(scores, {marks[i] for i in indices} - {None})

    singles = [base - f(i) if ok else None for i, ok in enumerate(known)]
    gains = [
        f(0) - f(0, i) if i and ok and known[0] else None for i, ok in enumerate(known)
    ]
    if not all(known):
        return base, singles, gains, None, None, None
    voters = range(1, len(marks))
    a = [[f(0, i, j) - f(0, i) - f(0, j) + f(0) for j in voters] for i in voters]
    s = exact_spectrum(a if any(any(row) for row in a) else [])
    return base, singles, gains, a, s["modular"], s["negative"]


def measure(stage, paths, cache, descriptors, contacts):
    import contextlib
    import io

    from retention_frozen import menu_for

    p = stage["rank"]
    w = p["watch"]
    require(w["complete"] and p["complete"], "missing watch")
    records = w["contacts"]
    keys = [(r["hi"], r["lo"]) for r in records]
    marks = [r["mark"] for r in records]
    status = [r["status"] for r in records]
    known = [s in ("present", "missing") for s in status]
    voted = [p["hub"], *p["ids"]] if p["hub"] is not None else []
    ident = tuple(digest(f) for f in paths), tuple(voted)
    if ident not in cache:
        with contextlib.redirect_stdout(io.StringIO()):
            m = menu_for(paths)
            by_key, by_mark = catalog(m)
            old = fixed_prices(m, marks, known)
            current = (
                old if voted == marks else fixed_prices(m, voted, [True] * len(voted))
            )
            cache[ident] = (by_key, by_mark, keys, old, current)
    by_key, by_mark, prev, data, fresh = cache[ident]
    require(prev == keys and len(by_mark) == p["marks"], "source mismatch")
    for key, mark, s in zip(keys, marks, status, strict=True):
        if key in by_key:
            i, desc = by_key[key]
            require(
                mark == i
                and ("present" if i is None else "missing") == s
                and descriptors.setdefault(key, desc) == desc,
                "watch lineage",
            )
        else:
            require(s == "absent" and mark is None, "absent contact")
    base, singles, gains, _, rank, negative = data
    require(base == w["baseline"] == p["baseline"], "optional baseline")
    require(
        singles == [r["single_gain"] for r in records]
        and gains == [r["conditional_gain"] for r in records],
        "incorrect watch price",
    )
    require(
        all(
            status.count(s) == w[s]
            for s in ("missing", "present", "absent", "ambiguous")
        )
        and len(records) == w["count"],
        "incorrect watch status",
    )
    current = [by_mark[i] for i in voted]
    require(
        fresh[0] == base
        and fresh[2][1:] == p["gains"]
        and fresh[3] == [list(map(int, row)) for row in p["matrix"]]
        and fresh[4] == p["modular"]
        and fresh[5] == p["negative"],
        "current panel spectrum",
    )
    if w["initial"]:
        require(
            current == keys and all(s == "missing" for s in status),
            "wrong initial panel",
        )
        contacts.extend(records)
    require(len(records) == len(contacts), "incomplete repricing")
    for label, metric in (
        ("conditional", "conditional_gain"),
        ("single", "single_gain"),
    ):
        require(
            sum(
                x[metric] != y[metric] and None not in (x[metric], y[metric])
                for x, y in zip(contacts, records, strict=True)
            )
            == w["changed_" + label],
            "gain changes",
        )
    require(
        all((x["hi"], x["lo"]) == k for x, k in zip(contacts, keys, strict=True)),
        "watch identity changed",
    )
    return {
        "fixed_rank": rank,
        "fixed_negative": negative,
        "fixed_mass": sum(gains[1:]) if rank is not None else None,
        "same_hub": int(bool(current and keys[:1] == current[:1])),
        "common_voters": len(set(keys[1:]) & set(current[1:])),
        "common": len(set(keys) & set(current)),
    }


def receipt(d, cmd, case, arm):
    root = d / "run"
    r = read(root / "RESULT.json")
    proof = read(d / "replay.stdout")
    solve = read(d / "solve.json")
    replay = read(d / "replay.json")
    require(
        solve["argv"][7:] == cmd
        and solve["returncode"] in (0, 3)
        and replay["returncode"] == 0,
        "bad invocation",
    )
    require(
        all(
            r[k] == proof[k]
            for k in (
                "lower_bound",
                "upper_bound",
                "gap",
                "status",
                "globally_optimal",
                "grammar",
                "observations_sha256",
                "reference_sha256",
            )
        )
        and all(
            r["best_checked"][k] == proof["best_checked"][k]
            for k in ("TOTAL", "actual_UA", "literal_sha256")
        )
        and proof["proofs"] == len(r["proofs"]),
        "replay",
    )
    cap = D4_WORK if case == "d4" else CAP
    pilot = D4_PROBE if case == "d4" else RANK_WORK
    require(
        r["settings"]["route_work"] == cap
        and r["settings"]["rank_work"] == pilot
        and r["settings"]["rank_panel"] == PANEL
        and r["settings"]["rank_watch"],
        "protocol",
    )
    require(
        not r["pending"]
        and (
            r["globally_optimal"]
            or r["searches"] == (2 if case == "d4" else 4)
            and r["stop"] == "round_limit"
        ),
        "incomplete",
    )
    paid = probes = watch = lower = verified = 0
    upper = 10**30
    profiles, stages, paths = {}, [], []
    for e in ledger(root):
        kind = e["event"]
        if kind == "proof" and e["verified"]:
            k = proof["evidence"][verified]
            require(
                all(
                    k[f] == e[f]
                    for f in ("dir", "lower_bound", "upper_bound", "snapshot")
                ),
                "proof prefix",
            )
            verified += 1
            if k["lower_bound"] is not None:
                lower = max(lower, k["lower_bound"])
            if k["upper_bound"] is not None:
                upper = min(upper, k["upper_bound"])
            continue
        elif kind == "profile":
            profiles[e["index"]] = e
            continue
        elif kind == "commit":
            commit = e
            continue
        elif kind == "route":
            t = len(stages)
            require(
                e["id"] == t
                and e["policy"] == arm
                and e["budget"] == cap - paid
                and e["snapshot"] == commit["snapshot"],
                "route",
            )
            require(
                e["selected"] == (arm.removeprefix("wait-") if t else arm)
                or e["reason"] == "work_cap",
                "wrong action",
            )
            e.update(
                verified=verified,
                lower=lower,
                upper=upper,
                commit=commit["commit_sha256"],
                nodes=commit["nodes"],
                edges=commit["edges"],
                action="none",
                eligible=0,
                action_gain=0,
                request=0,
                paid=paid,
            )
            stages.append(e)
            if "rank" in e:
                q = e["rank"]
                w = q["watch"]
                require(
                    t < 2
                    and 0 <= q["work"] <= min(q["allowance"], pilot, e["work"])
                    and w["initial"] == (t == 0),
                    "bad paid pilot",
                )
                if q["complete"]:
                    require(
                        w["complete"]
                        and q["work"]
                        == q["prefix_work"]
                        + 256
                        + 3 * 48
                        + 2 * PANEL * PANEL
                        + q["probe_work"]
                        + w["work"],
                        "pilot cost",
                    )
                probes += q["work"]
                watch += w["work"]
                owner = e["candidate"]
                paths.append(
                    [
                        Path(profiles[owner]["file"]),
                        root / e["snapshot"] / "source.pb",
                        *(
                            Path(p["file"])
                            for i, p in profiles.items()
                            if i != owner
                            and p["kind"] == "donor"
                            and "duplicate" not in p
                        ),
                    ]
                )
        elif kind in (
            "exchange",
            "root_repair",
            "request",
            "condition",
            "retention",
            "uphill",
        ):
            require(
                e["route"] == len(stages) - 1
                and e["allowance"]
                == (
                    min(cap - paid, r["settings"]["request_work"])
                    if kind in ("request", "condition")
                    else cap - paid
                )
                and e["work"] <= e["allowance"],
                "incorrect budget",
            )
            cur = stages[-1]
            if kind in ("exchange", "root_repair"):
                cur["action"] = e["stop"]
                if e["eligible"]:
                    require(
                        e["verified"] and e["total"] < cur["incumbent"], "eligibility"
                    )
                    cur["eligible"] = 1
                    cur["action_gain"] = cur["incumbent"] - e["total"]
            elif kind == "request":
                cur["request"] += int(e.get("eligible", False))
        else:
            continue
        paid += e["work"]
        require(paid <= cap, "over cap")
    total = sum(
        r.get(k + "_work", 0)
        for k in (
            "decision",
            "root",
            "retention",
            "uphill",
            "exchange",
            "request",
            "conditional",
        )
    )
    require(
        total == paid == cap - r["route_remaining"] == r["route_work"]
        and probes == r["rank_work"],
        "final accounting",
    )
    require(
        lower == r["lower_bound"]
        and upper == r["upper_bound"]
        and verified == len(r["proofs"]),
        "trajectory",
    )
    summary = {
        "case": case,
        "arm": arm,
        "proofs": verified,
        "searches": r["searches"],
        "lower": lower,
        "upper": upper,
        "gap": r["gap"],
        "total": r["best_checked"]["TOTAL"],
        "ua": r["best_checked"]["actual_UA"],
        "generation": r["grammar"]["generation"],
        "nodes": r["grammar"]["nodes"],
        "edges": r["grammar"]["edges"],
        "pilot": probes,
        "watch": watch,
        "work": paid,
        "remaining": cap - paid,
        "eligible": sum(t["eligible"] for t in stages),
        "requests": sum(t["request"] for t in stages),
        "cpu": round(solve["cpu_s"], 6),
        "replay_cpu": round(replay["cpu_s"], 6),
        "owner": r["best_checked"]["literal_sha256"],
        "observation": r["observations_sha256"],
        "grammar": r["grammar"]["source_sha256"],
    }
    return summary, stages, paths


def evaluate(case, out, cmds):
    cache = {}
    runs, steps, observed = [], [], []
    for arm in ARMS:
        key = case + "/" + arm
        summary, stages, paths = receipt(out / key, cmds[key], case, arm)
        runs.append(summary)
        descriptors, contacts = {}, []
        for t, z in enumerate(stages):
            row = {"case": case, "arm": arm, "t": t}
            row.update(
                {
                    k: z[k]
                    for k in (
                        "selected",
                        "action",
                        "eligible",
                        "action_gain",
                        "request",
                        "paid",
                        "work",
                        "generation",
                        "nodes",
                        "edges",
                        "incumbent",
                        "verified",
                        "lower",
                        "upper",
                        "commit",
                    )
                }
            )
            steps.append(row)
            p = z.get("rank", {})
            w = p.get("watch", {})
            row.update(
                {
                    k: p.get(k)
                    for k in (
                        "complete",
                        "stop",
                        "marks",
                        "partitions",
                        "baseline",
                        "root_gain",
                        "hub",
                        "lift",
                        "modular",
                        "negative",
                        "mass",
                        "count",
                    )
                }
            )
            row.update(
                {
                    k: w.get(k)
                    for k in (
                        "missing",
                        "present",
                        "absent",
                        "ambiguous",
                        "changed_single",
                        "changed_conditional",
                    )
                }
            )
            row.update(
                {
                    "fixed_rank": None,
                    "fixed_negative": None,
                    "fixed_mass": None,
                    "same_hub": None,
                    "common_voters": None,
                    "common": None,
                }
            )
            if w.get("complete"):
                row.update(measure(z, paths[t], cache, descriptors, contacts))
                for i, (old, now) in enumerate(
                    zip(contacts, w["contacts"], strict=True)
                ):
                    observed.append(
                        dict(
                            case=case,
                            arm=arm,
                            t=t,
                            index=i,
                            **now,
                            old_mark=old["mark"],
                            old_single=old["single_gain"],
                            old_conditional=old["conditional_gain"],
                        )
                    )
    require(len({r["observation"] for r in runs}) == 1, "basis mismatch")
    for t, arms in ((0, ARMS), (1, ARMS[2:])):
        matched = [z for z in steps if z["t"] == t and z["arm"] in arms]
        require(
            len(matched) == len(arms)
            and len(
                {
                    (
                        z["commit"],
                        z["incumbent"],
                        z["lower"],
                        z["upper"],
                        z["modular"],
                        z["mass"],
                    )
                    for z in matched
                }
            )
            == 1,
            "prefix mismatch",
        )
    require(arm == "abstain", "order of timing arm")
    middle = timing(out, case, stages[0], stages[1], paths) if case != "d4" else None
    return runs, steps, observed, middle


def relaxed(m, baseline):
    """Single-site inside and outside costs. Keep one common top and one forced port."""
    import numpy as np

    # Process all distinct site patterns together. These fixtures fit int64 comfortably.
    sites = [group[0] for group in m.patterns]
    weights = np.array([len(group) for group in m.patterns], dtype=np.int64)
    dna = np.array([[1], [2], [4], [8]], dtype=np.int64)
    ua = np.array([m.ref[i] for i in sites], dtype=np.int64)

    def cross(cost):
        return np.minimum(cost, 1 + np.min(cost, axis=0))

    def total(cost):
        return int(weights @ np.min(cost, axis=0))

    inside, branch, best = {}, {}, {}
    for p in m.order:
        if p not in m.slots:
            seq = [m.u.states[p].get(i, m.ref[i]) for i in sites]
            inside[p] = (dna != seq).astype(np.int64)
            continue
        best[p] = [
            np.minimum.reduce([inside[c] for c, _ in group]) for group in m.slots[p]
        ]
        branch[p] = sum(best[p])
        inside[p] = cross(branch[p])
    stem = (dna != ua).astype(np.int64)
    tops = {p: total(stem + branch[p]) for p in m.tops}
    forced = {}
    visits = 0
    for root, score in tops.items():
        if score >= baseline:
            continue
        outside = {root: stem}
        for p in reversed(m.order):
            if p not in outside or p not in m.slots:
                continue
            whole = branch[p] + outside[p]
            for j, group in enumerate(m.slots[p]):
                other = whole - best[p][j]
                incoming = cross(other)
                for c, k in group:
                    visits += 1
                    if k is not None:
                        v = total(other + inside[c])
                        require(v >= score, "forced edge improved top")
                        forced[k] = min(v, forced.get(k, v))
                    if c in m.slots:
                        outside[c] = (
                            np.minimum(outside[c], incoming)
                            if c in outside
                            else incoming
                        )
    return tops, {k for k, v in forced.items() if v < baseline}, visits


def reachable(m, tops):
    seen = set(tops)
    for p in reversed(m.order):
        if p in seen and p in m.slots:
            for group in m.slots[p]:
                seen.update(c for c, _ in group)
    return {i for i, (p, _, _) in enumerate(m.contact) if p in seen}


def roots(paths, contacts, prior, voters=()):
    """Can any subset of the entire original panel (at any degree) beat the new baseline?"""
    import contextlib
    import io
    from copy import copy

    from d1_contacts import Chart
    from retention_frozen import menu_for

    with contextlib.redirect_stdout(io.StringIO()):
        m = menu_for(paths)
    keys, _ = catalog(m)
    marks = {keys[c["hi"], c["lo"]][0] for c in contacts} - {None}
    denied = set(range(len(m.contact)))
    baseline = Chart(m, range(len(m.ref)), denied).minimum()[0]
    active = Chart(m, range(len(m.ref)), denied - marks)
    score, trace = active.minimum()
    old = {m.u.partitions[v] for v in m.tops} if prior is None else prior
    sub = copy(m)
    sub.tops = [v for v in m.tops if m.u.partitions[v] in old]
    require(len(sub.tops) == len(old), "missing original root")
    active.menu = sub
    price = active.minimum()[0]
    # Reachability uses the whole contact catalog, including unpurchased alternatives.
    shared = reachable(m, set(m.tops) - set(sub.tops))
    relaxed_cost, possible, visits = relaxed(m, baseline)
    live = reachable(m, [p for p in m.tops if relaxed_cost[p] < baseline])
    require(possible <= live and set(voters) <= possible, "edge filter lost a gain")
    original_all = Chart(m, range(len(sub.ref))).minimum()[0]
    reduced_all = Chart(m, range(len(sub.ref)), denied - possible).minimum()[0]
    require(original_all == reduced_all, "edge filter lost best solution")
    optimistic = min(relaxed_cost[p] for p in sub.tops)
    full = Chart(sub, range(len(sub.ref))).minimum()[0]
    require(optimistic <= full <= price, "relaxed root order")
    return {
        "base": baseline,
        "open": score,
        "original": price,
        "n": len(marks),
        "paid": len(trace[1]),
        "shared": len(shared & marks),
        "relaxed": optimistic,
        "all": full,
        "live": len(live),
        "forced": len(possible),
        "visits": visits,
        "patterns": len(m.patterns),
        "alternatives": sum(len(s) for slots in m.slots.values() for s in slots),
        "global_open": original_all,
        "forced_old": len(possible & marks),
        "hub_eliminated": int(
            keys[contacts[0]["hi"], contacts[0]["lo"]][0] not in possible
        ),
        "live_old": len(live & marks),
        "marks": len(m.contact),
    }, old


def timing(out, case, first, second, paths):
    f = out / case / "abstain/run"
    events = ledger(f)
    profiles = {e["index"]: Path(e["file"]) for e in events if e["event"] == "profile"}
    req = next(
        (
            e
            for e in events
            if e["event"] == "proof"
            and e["verified"]
            and e["reason"] == "request"
            and e.get("request") == 0
        ),
        None,
    )
    watch = first["rank"]["watch"]["contacts"]
    start, prior = roots(paths[0], watch, None, first["rank"]["ids"])
    if req:
        called = [
            profiles[req["candidate"]],
            f / req["snapshot"] / "source.pb",
            *paths[0][2:],
        ]
        mid, _ = roots(called, watch, prior)
    else:
        require(not first["request"], "unpriced first request")
        mid = start
    end, _ = roots(paths[1], watch, prior, second["rank"]["ids"])
    require(
        start["base"] == first["rank"]["baseline"]
        and end["base"] == second["rank"]["baseline"],
        "restricted base",
    )
    return dict(
        case=case,
        request=int(bool(req)),
        **{
            t + "_" + k: v
            for t, stats in zip(
                ("first", "request", "search"), (start, mid, end), strict=True
            )
            for k, v in stats.items()
        },
    )


def grade(out):
    from concurrent.futures import ProcessPoolExecutor
    from itertools import repeat

    saved = read(out / "PLAN.json")
    pins = saved["tools"]
    cmds = plan(out, pins["exe"])
    require(
        pins == tools(Path(pins["exe"]).parents[1])
        and cmds == saved["commands"]
        and saved["prior"] == HISTORY
        and digest(out / "runner.py") == saved["driver"],
        "study controls",
    )
    runs, steps, contacts, bridge = [], [], [], []
    with ProcessPoolExecutor(max_workers=min(4, len(os.sched_getaffinity(0)))) as pool:
        for a, b, c, middle in pool.map(evaluate, inputs(), repeat(out), repeat(cmds)):
            runs.extend(a)
            steps.extend(b)
            contacts.extend(c)
            if middle:
                bridge.append(middle)
    with (STUDY / "held.tsv").open() as fh:
        historical = {
            (r["case"], r["arm"]): r for r in csv.DictReader(fh, delimiter="\t")
        }
    compare = []
    for r in runs:
        k = r["case"], r["arm"]
        if k not in historical:
            continue
        x = historical[k]
        require(x["observation"] == r["observation"], "prior observation mismatch")
        compare.append(
            {
                "case": k[0],
                "arm": k[1],
                "work": r["work"] - int(x["work"]),
                "upper": r["upper"] - int(x["upper"]),
                "lower": r["lower"] - int(x["floor"]),
                "owner": int(r["owner"] != x["literal"]),
                "grammar": int(r["grammar"] != x["grammar"]),
            }
        )
    require(len(compare) == 180, "historical controls")
    for name, rows in [
        ("runs", runs),
        ("trajectory", steps),
        ("contacts", contacts),
        ("filter", bridge),
        ("prior", compare),
    ]:
        report(out, name, rows)
        print(name, len(rows))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("stage", choices=("run", "grade"))
    parser.add_argument("out", type=Path)
    parser.add_argument("--install", type=Path)
    parser.add_argument("--cpus", default="11,13,14,15")
    args = parser.parse_args()
    if args.stage == "run":
        if not args.install:
            parser.error("--install required")
        run(
            args.out.resolve(),
            args.install.resolve(),
            list(map(int, args.cpus.split(","))),
        )
    else:
        grade(args.out.resolve())


if __name__ == "__main__":
    main()
