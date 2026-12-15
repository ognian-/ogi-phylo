"""Reprice common partners on real donors, then grade the emitted named trees."""

import argparse
import csv
import os
import sys
from concurrent.futures import ProcessPoolExecutor, ThreadPoolExecutor
from itertools import combinations
from pathlib import Path

from d1_contacts import ARCHIVE
from expand_frozen import SEED, history, sources
from qualify_joint import digest, read, require, write
from retention_frozen import forced, identities, menu_for, price
from root_qualify import verify_witness
from route_frozen import ORDERS, WORK, cells, command, compact, oracle, report
from temporal_frozen import invoke

PREVIOUS = "f2b89e1554fb5ba9cc9e8b60eee99a0f425433a282f4efc630a1137bc57880ce"
FORECAST = "fa780a0c6d828406d1433aa5844833e733d4a336799e4fbba88b29b698a5908c"
CASES = ("FHB", "FH", "FBH")
PREFIX = {"seven": 7, "eight": 8, "twelve": 12}


def jobs(second=False):
    if second:
        for case, n in (
            ("FHB", 8),
            ("FH", 32),
            ("FHB", 32),
            ("FH", 4),
            ("FHB", 7),
            ("FBH", 32),
            ("FHB", 12),
            ("FH", 3),
            ("FHB", 6),
        ):
            yield case, f"panel-{n}"
        yield "FHB", "hidden"
        return
    for order in ORDERS:
        yield "FHB", order
        yield "FH", order
    yield "FBH", "residual"
    yield "FH", "sum-open"
    for arm in PREFIX:
        yield "FHB", arm
    yield "FHB", "open"


def settings(arm):
    if arm.startswith("panel-"):
        return "conditional", int(arm.split("-")[-1])
    if arm == "hidden":
        return "conditional", len(compact("FHB")) - 1
    order = "sum" if arm == "sum-open" else arm if arm in ORDERS else "residual"
    return order, PREFIX.get(arm, 32)


def arguments(binary, out, paths, case, arm):
    order, n = settings(arm)
    cmd = (
        command(binary, out / case / arm, paths, case, "hidden", "targeted")
        if arm == "hidden"
        else command(binary, out / case / arm, paths, case, "auto", "automatic")
    )
    cmd[cmd.index("--uphill") + 1] = 2 if case == "FH" else 1
    cmd[cmd.index("--uphill-order") + 1] = order
    cmd[cmd.index("--uphill-panel") + 1] = n
    if not arm.endswith("open"):
        cmd.append("--uphill-close")
    return list(map(str, cmd))


def capture(out, binary, cpus, second):
    require(
        set(cpus) <= os.sched_getaffinity(0)
        and len(set(cpus)) == len(cpus)
        and len(cpus) in (1, 2),
        "one or two distinct CPUs required",
    )
    out.mkdir(parents=True)
    (out / "runner.py").write_bytes(Path(__file__).read_bytes())
    inputs = {case: sources(case) for case in CASES}
    files = {path for paths in inputs.values() for path in paths} | {binary}
    commands = {
        f"{case}/{arm}": arguments(binary, out, inputs[case], case, arm)
        for case, arm in jobs(second)
    }
    write(
        out / "PLAN.json",
        {
            "argv": sys.argv,
            "driver": digest(Path(__file__)),
            "binary": str(binary),
            "jobs": list(jobs(second)),
            "conditional": second,
            "commands": commands,
            "pins": {str(p): digest(p) for p in sorted(files)},
            "seed": SEED,
            "work": WORK,
        },
    )

    def lane(i):
        for name in list(commands)[i :: len(cpus)]:
            d = out / name
            d.mkdir(parents=True)
            timer = invoke(d, commands[name], cpus[i], "solve", (0, 3))
            r = read(d / "run/RESULT.json")
            print(
                cpus[i],
                name,
                r.get("stop"),
                r.get("total"),
                r.get("work"),
                round(timer["cpu_s"], 3),
                r.get("uphill", {}).get("closure"),
                flush=True,
            )

    with ThreadPoolExecutor(max_workers=len(cpus)) as pool:
        list(pool.map(lane, range(len(cpus))))


def common_partner(scores, ids, chosen):
    """Two or more strict singleton gains, then summed gain and ID."""
    ranked = []
    for hub in ids:
        before = price(scores, [hub])
        votes = [a for a in chosen if a != hub and price(scores, [hub, a]) < before]
        if len(votes) < 2:
            continue
        saving = sum(before - price(scores, [hub, a]) for a in votes)
        ranked.append((-len(votes), -saving, hub, votes[:3]))
    return min(ranked)[2:] if ranked else (None, [])


def conditional_oracle(ids, costs, scores, debit):
    """Use optional prices only through degree three for ranking."""
    base = scores[()]
    active = [a for a in ids if 0 < costs[a] - base <= debit]
    hub, _ = common_partner(scores, ids, active)
    proposal = oracle(ids, costs, scores, "best", debit)
    proposal.update(
        order="conditional",
        fallback=hub is None,
        conditional_hub=hub,
        conditional_votes=0,
        predicted=[],
    )
    if hub is None:
        return proposal

    def f(*marks):
        return price(scores, {hub, *marks})

    available = {a for a in active if f(a) < f()}
    proposal["conditional_votes"] = len(available)
    chosen = []

    def estimate(a):
        return f() - f(a) - sum(f(a, b) - f(a) - f(b) + f() for b in chosen)

    while len(chosen) < 3 and available:
        a = min(available, key=lambda a: (-estimate(a), a))
        gain = estimate(a)
        if gain <= 0:
            break
        proposal["predicted"].append(gain)
        chosen.append(a)
        available.remove(a)
    # Restrict the ordinary comparison to those rows while retaining
    # every contact as a possible partner.
    subset = oracle(
        ids, {a: costs[a] if a in chosen else base for a in ids}, scores, "sum", debit
    )
    for k in ("covered", "marks", "anchor", "debit", "gain", "cost"):
        proposal[k] = subset[k]
    masses = dict(zip(subset["anchors"], subset["masses"], strict=True))
    proposal.update(anchors=chosen, masses=[masses[a] for a in chosen])
    return proposal


def check_run(r, t, scores, costs, keys, case, arm):
    u = r["uphill"]
    order, cap = settings(arm)
    closed = not arm.endswith("open")
    require(
        r["verified"]
        and r["scope"] == "witness_only"
        and r["work"] <= WORK
        and r["settings"].get("uphill_close", False) == closed,
        "publication or settings",
    )
    ids = t["seed_ids"]
    if arm == "hidden":
        require(not ids and not t["seed_work"], "pilot on explicit marks")
        ids = [a for a in compact(case) if a != 10572]
    require(
        t["seed_ids"] == r["seed_ids"]
        and len(set(ids)) == len(ids) == cap == r["panel"]
        and t["uphill"] == u
        and t["baseline"] == r["baseline"] == scores[()] == costs[None],
        "panel mismatch",
    )
    require([v["mark"] for v in t["rights"]] == sorted(ids), "rights")
    for v in t["rights"]:
        a = v["mark"]
        require(
            (v["hi"], v["lo"]) == keys[a]
            and v["cost"] == costs[a]
            and v["single"] == min(costs[a], scores[()]) == price(scores, [a]),
            "incorrect singleton",
        )
    require(
        t["pairs"]
        == [
            [a, b, price(scores, [a]), price(scores, [b]), price(scores, [a, b])]
            for a, b in combinations(sorted(ids), 2)
        ],
        "pair mismatch",
    )
    debit = 2 if case == "FH" else 1
    proposal = (
        conditional_oracle(ids, costs, scores, debit)
        if order == "conditional"
        else {**oracle(ids, costs, scores, order, debit), "fallback": False}
    )
    require(
        all(u[k] == v for k, v in proposal.items()),
        "incorrect proposal",
    )
    hub, anchors = (
        common_partner(scores, ids, proposal["anchors"]) if closed else (None, [])
    )
    c = u.get("closure", {})
    if not closed:
        require(not c.get("attempted") and not c.get("selected"), "disabled closure")
    else:
        require(
            c["hub"] == hub and c["anchors"] == anchors and c["votes"] == len(anchors),
            "wrong hub",
        )
        if hub is None:
            require(
                c["stop"] == "no_common_partner"
                and not c["attempted"]
                and not c["selected"],
                "unexpected closure",
            )
        else:
            ids = [hub, *anchors]
            # In these fixtures the optional optimum beats every singleton and pair.
            # It is valid for this compelled hub query only if a minimizing support
            # uses the hub and at least two anchors.
            best = price(scores, ids)
            eligible = [
                list(s)
                for s, v in scores.items()
                if v == best and hub in s and len(s) >= 3 and set(s) <= set(ids)
            ]
            require(
                c["attempted"]
                and c["complete"]
                and c["marks"] in eligible
                and c["total"] == best,
                "wrong closure",
            )
            require(
                c["selected"] == (best < u["cost"])
                and c["savings"] == max(0, u["cost"] - best),
                "wrong acceptance",
            )
    solution = c if c.get("selected") else u
    require(
        r["total"]
        == solution.get("total", u["cost"])
        == price(scores, solution["marks"]),
        "incorrect price",
    )
    return solution["marks"]


def grade_case(job):
    out, case, plan = job
    scores = history()[0][case][0]
    keys = identities(case)
    paths = sources(case)
    menu = menu_for(paths)
    runs = {}
    for label, arm in plan["jobs"]:
        if label != case:
            continue
        d = out / case / arm
        timing = read(d / "solve.json")
        cmd = arguments(plan["binary"], out, paths, case, arm)
        require(
            timing["returncode"] == 0
            and timing["argv"][-len(cmd) :] == plan["commands"][f"{case}/{arm}"] == cmd,
            "wrong command",
        )
        runs[arm] = (
            read(d / "run/RESULT.json"),
            read(d / "run/trace.json"),
            timing,
            d / "run/witness.pb",
        )
    costs = forced(
        menu, {v["mark"] for _, t, _, _ in runs.values() for v in t["rights"]}
    )
    cache = {}
    rows = []
    for arm, (r, t, timing, witness) in runs.items():
        expected = check_run(r, t, scores, costs, keys, case, arm)
        sha = digest(witness)
        if sha not in cache:
            cache[sha] = (
                *verify_witness(menu, witness, r["total"], r["ua"]),
                r["total"],
                r["ua"],
            )
        root, marks, total, ua = cache[sha]
        require(
            (total, ua, list(marks)) == (r["total"], r["ua"], expected),
            "incorrect realized support",
        )
        u = r["uphill"]
        c = u.get("closure", {})
        rows.append(
            {
                "case": case,
                "arm": arm,
                "panel": r["panel"],
                "contexts": u["contexts"],
                "anchors": cells(u["anchors"]),
                "hub": c.get("hub"),
                "voters": cells(c.get("anchors", [])),
                "before": u["cost"],
                "after": total,
                "ua": ua,
                "root": root,
                "used": cells(marks),
                "stop": c.get("stop", "off"),
                "closure_rows": c.get("rows", 0),
                "closure_work": c.get("work", 0),
                "work": r["work"],
                "peak_bytes": r["peak_bytes"],
                "cpu_s": round(timing["cpu_s"], 6),
                "sha256": sha,
            }
        )
        if plan.get("conditional"):
            rows[-1].update(
                conditional_hub=u["conditional_hub"],
                conditional_votes=u["conditional_votes"],
                predicted=cells(u["predicted"]),
                fallback=u["fallback"],
            )
    print(case, len(rows), "trees checked,", len(cache), "unique", flush=True)
    return rows


def conditional(out):
    """Retrospective check of the conditional pair matrix on singleton voters."""
    rows = []
    archive = history()[0]
    for case in ("FHB", "FH"):
        t = read(out / case / "residual" / "run/trace.json")
        k = 1 if case == "FHB" else 2
        eligible = [
            v["mark"] for v in t["rights"] if 0 < v["cost"] - t["baseline"] <= k
        ]
        scores = archive[case][0]
        hub, _ = common_partner(scores, t["seed_ids"], eligible)
        require(hub is not None, "no singleton cohort")

        def f(*marks, scores=scores, hub=hub):
            return price(scores, {hub, *marks})

        voters = [a for a in eligible if f(a) < f()]
        matrix = {a: tuple(f(a, b) - f(a) - f(b) + f() for b in voters) for a in voters}
        for a in voters:
            for b, d in zip(voters, matrix[a], strict=True):
                require(d == int(matrix[a] == matrix[b]), "non-partition interaction")
        # Only degree <= 3 entries (hub plus zero, one or two voters)
        # have been used so far. Check every triple against degree four.
        for n in range(4):
            for subset in combinations(voters, n):
                predicted = f() - len({matrix[a] for a in subset})
                actual = f(*subset)
                require(actual == predicted, "class-count prediction failed")
                rows.append(
                    {
                        "case": case,
                        "hub": hub,
                        "voters": cells(voters),
                        "subset": cells(subset),
                        "row_if_single": cells(matrix[subset[0]]) if n == 1 else "",
                        "predicted": predicted,
                        "actual": actual,
                    }
                )
    report(out, "conditional", rows)


def grade(out):
    plan = read(out / "PLAN.json")
    require(
        digest(out / "runner.py") == plan["driver"]
        and all(digest(Path(p)) == h for p, h in plan["pins"].items()),
        "capture pin",
    )
    second = plan.get("conditional", False)
    require(plan["jobs"] == list(map(list, jobs(second))), "changed jobs")
    with ProcessPoolExecutor(
        max_workers=min(len(CASES), len(os.sched_getaffinity(0)))
    ) as pool:
        rows = [
            r
            for group in pool.map(grade_case, [(out, c, plan) for c in CASES])
            for r in group
        ]
    frozen = ARCHIVE / "atg-route.tAtovJ2i/frozen"
    manifest = frozen / "SHA256SUMS"
    require(digest(manifest) == PREVIOUS, "historical archive")
    pins = {
        frozen / p: h
        for h, p in (s.split("  ", 1) for s in manifest.read_text().splitlines())
    }

    def previous(name):
        p = frozen / name
        require(digest(p) == pins[p], str(p))
        with p.open(newline="") as stream:
            return list(csv.DictReader(stream, delimiter="\t"))

    predictions = {r["order"]: r for r in previous("closure.tsv")}
    direct = {r["case"]: r for r in previous("controls.tsv") if r["arm"] == "repair"}
    for row in rows:
        case, arm = row["case"], row["arm"]
        ctrl = direct[case]
        row.update(
            ordinary=int(ctrl["total"]),
            extra_work=row["work"] - int(ctrl["work"]),
            same_tree=row["sha256"] == ctrl["sha256"],
        )
        if case == "FHB" and arm in ORDERS:
            old = predictions[arm]
            require(
                (row["anchors"], row["before"], row["after"])
                == (old["anchors"], int(old["published"]), int(old["optional_union"])),
                "unexpected forecast error",
            )
    report(out, "results", rows)
    if second:
        # The earlier pilot traces and degree-three oracle were used to
        # freeze these predictions before running the native order.
        index = {(r["case"], r["arm"]): r for r in rows}
        observed = []
        for case, arm in jobs(True):
            row = index[case, arm]
            trace = read(out / case / arm / "run/trace.json")
            ids = trace["seed_ids"] or [v["mark"] for v in trace["rights"]]
            observed.append(
                {
                    "case": case,
                    "arm": arm,
                    "ids": cells(ids),
                    "hub": row["conditional_hub"],
                    "anchors": row["anchors"],
                    "predicted": row["predicted"],
                    "before": row["before"],
                    "after": row["after"],
                }
            )
        report(out, "realized", observed)
        require(digest(out / "realized.tsv") == FORECAST, "forecast differs")
    else:
        conditional(out)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("stage", choices=("run", "run-conditional", "grade"))
    parser.add_argument("out", type=Path)
    parser.add_argument("--binary", type=Path)
    parser.add_argument("--cpus", default="4,6")
    args = parser.parse_args()
    if args.stage != "grade":
        if args.binary is None:
            parser.error("run requires --binary")
        capture(
            args.out.resolve(),
            args.binary.resolve(),
            list(map(int, args.cpus.split(","))),
            args.stage == "run-conditional",
        )
    else:
        grade(args.out.resolve())


if __name__ == "__main__":
    main()
