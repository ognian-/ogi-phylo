"""Static rank diagnostics on legacy donor menus and a one-fork d4 replay."""

import argparse
import csv
import os
import sys
from itertools import combinations
from pathlib import Path

from d1_contacts import ARCHIVE
from expand_frozen import SEED, history, sources
from qualify_joint import REPLAY, digest, ledger, read, require, write
from retention_frozen import price
from route_frozen import WORK, cells, report
from route_oracle import panels
from temporal_frozen import ORDER, invoke

OLD = ARCHIVE / "atg-route.tAtovJ2i"
PINS = {
    "frozen/controls.tsv": "80838545e539e9520da87cfde7168e124bfdd365c08e49f64f6adddbe6861f5b",
    "oracle/inputs.tsv": "ee0c714923a7467eaef8b70f910563655fd3283427a7a95b36c56d2d4dabe0cc",
    "oracle/fixtures.json": "d33a15cd9dd39d2386f8e39eda43338ea965945caa4aefe21e8c35a9ea5d7f80",
    "oracle/exact.tsv": "02f0b5b2e224e9ea050abb54b6f95c2cd32ef89822eb5fb3fe2746d8aa20dd55",
    "oracle/native/calls.tsv": "fd0864fbe86b6a89eff3e83807077dae9606f8e2f3c016d7a9ca056e7fad0cc0",
}
MODES = ("votes", "interaction")
LIVE = ("rank", "wide", "exchange", "abstain", "plain")
LIMIT = {"historical": WORK, "small": 100_000_000, "live": 50_000_000}


def old_table(name):
    with (OLD / name).open(newline="") as stream:
        return list(csv.DictReader(stream, delimiter="\t"))


def cases(stage):
    if stage == "live":
        yield "d4", sources("d4"), LIVE
    elif stage == "historical":
        for key in ORDER:
            extra = (
                ("short", "broad", "cap")
                if key == "FHB"
                else ("short", "broad")
                if key == "FH"
                else ()
            )
            yield key, sources(key), (*MODES, *extra)
    else:
        for key, _, paths, _ in panels(OLD / "oracle"):
            yield key, paths, MODES


def settings(stage, tag):
    return (
        100_000_000 if tag == "cap" else LIMIT[stage],
        {"short": 2, "broad": 12}.get(tag, 8),
    )


def command(binary, d, paths, stage, tag):
    live = stage == "live"
    argv = [
        binary,
        "joint",
        "--shared-grammar" if live else "--root-repair",
        "--source",
        paths[0],
        "--out",
        d / "run",
        "--seconds",
        30 if stage == "small" else 180,
        "--memory-mib",
        1024 if stage == "small" else 4096,
    ]
    for path in paths[1:]:
        argv += ["--donor", path]
    if live:
        argv += [
            "--seed",
            SEED,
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
            "--route",
            "wide" if tag == "plain" else tag,
            "--route-work",
            WORK,
        ]
    if tag != "plain":
        limit, k = settings(stage, tag)
        argv += ["--rank-work", limit, "--rank-panel", k]
        if tag == "interaction":
            argv += ["--rank-hub", "interaction"]
    return list(map(str, argv))


def capture(out, stage, binary, cpu):
    require(cpu in os.sched_getaffinity(0), "unavailable cpu")
    dest = out / stage
    dest.mkdir(parents=True)
    (dest / "runner.py").write_bytes(Path(__file__).read_bytes())
    inputs = {k: (paths, tags) for k, paths, tags in cases(stage)}
    files = {p for paths, _ in inputs.values() for p in paths} | {binary}
    if stage == "live":
        files.add(REPLAY)
    plan = {
        f"{k}/{tag}": command(binary, dest / k / tag, paths, stage, tag)
        for k, (paths, tags) in inputs.items()
        for tag in tags
    }
    write(
        dest / "PLAN.json",
        {
            "argv": sys.argv,
            "binary": str(binary),
            "pins": {str(p): digest(p) for p in sorted(files)},
            "driver": digest(Path(__file__)),
            "commands": plan,
        },
    )
    for i, (job, cmd) in enumerate(plan.items()):
        d = dest / job
        d.mkdir(parents=True)
        timing = invoke(d, cmd, cpu, "solve", (0, 3))
        r = read(d / "run/RESULT.json")
        if stage == "live":
            invoke(
                d,
                [sys.executable, "-B", REPLAY, d / "run", "--larch3", binary],
                cpu,
                "replay",
                (0,),
            )
        q = r.get("rank", {})
        if stage != "small" or i % 40 == 0 or timing["returncode"]:
            print(
                job,
                r.get("stop"),
                q.get("stop"),
                q.get("hub"),
                q.get("rank"),
                r.get("work", r.get("route_work")),
                round(timing["cpu_s"], 3),
                flush=True,
            )


def exact_spectrum(matrix):
    """Integer row elimination over Q, and an independent symmetric eigensolve."""
    import numpy as np

    if not matrix:
        return {
            key: 0
            for key in (
                "positive",
                "negative",
                "rank",
                "modular",
                "distinct",
                "mass",
                "participation_ppm",
                "largest_ppm",
                "stable_ppm",
            )
        }
    n = len(matrix)
    a = [row.copy() for row in matrix]
    pivot = 0
    for j in range(n):
        k = next((k for k in range(pivot, n) if a[k][j]), None)
        if k is None:
            continue
        a[k], a[pivot] = a[pivot], a[k]
        for i in range(pivot + 1, n):
            x = a[i][j]
            if x:
                a[i] = [
                    u * a[pivot][j] - v * x for u, v in zip(a[i], a[pivot], strict=True)
                ]
        pivot += 1
    eig = np.linalg.eigvalsh(matrix)
    peak = max(abs(eig))
    threshold = 1e-10 * peak
    pos = int((eig > threshold).sum())
    neg = int((eig < -threshold).sum())
    norm = sum(x * x for row in matrix for x in row)
    fourth = sum(
        sum(x * y for x, y in zip(a, b, strict=True)) ** 2
        for a in matrix
        for b in matrix
    )
    return {
        "rank": pos + neg,
        "modular": pivot,
        "positive": pos,
        "negative": neg,
        "mass": sum(row[i] for i, row in enumerate(matrix)),
        "distinct": len(set(map(tuple, matrix))),
        "participation_ppm": (1_000_000 * norm**2 + fourth // 2) // fourth,
        "largest_ppm": round(1_000_000 * peak**2 / norm),
        "stable_ppm": round(1_000_000 * norm / peak**2),
    }


def oracle(scores, marks, tag):
    """Enumerate pairs, predict a third increment and look up its realized price."""
    base = scores[()]
    # All marks outside the productive endpoints give identical zero single
    # gains and no strict pair. The lowest ID represents their hub choice.
    ids = {
        a
        for support, v in scores.items()
        if len(support) <= 2 and v < base
        for a in support
    }
    if len(ids) < marks:
        ids.add(next(a for a in range(marks) if a not in ids))
    singles = {a: price(scores, [a]) for a in ids}
    voters = {a: {} for a in ids}
    cheapest = min([base, *singles.values()])
    strict = joint = 0
    for a, b in combinations(ids, 2):
        c = price(scores, [a, b])
        cheapest = min(cheapest, c)
        if c < min(singles[a], singles[b]):
            strict += 1
            joint += singles[a] == singles[b] == base
        if c < singles[a]:
            voters[a][b] = singles[a] - c
        if c < singles[b]:
            voters[b][a] = singles[b] - c
    excess = {
        a: sum(max(0, g + singles[b] - base) for b, g in row.items())
        for a, row in voters.items()
    }
    active = [a for a in ids if voters[a]]
    h = min(
        active,
        key=lambda a: (
            -excess[a] if tag == "interaction" else 0,
            -len(voters[a]),
            -sum(voters[a].values()),
            a,
        ),
        default=None,
    )
    k = settings("historical", tag)[1]
    pool = voters.get(h, {})
    panel = sorted(pool, key=lambda a: (-pool[a], a))[:k]

    def f(*subset):
        return price(scores, {h, *subset}) if h is not None else base

    matrix = [[f(a, b) - f(a) - f(b) + f() for b in panel] for a in panel]
    expected = {
        "baseline": base,
        "cheapest": cheapest,
        "root_gain": base - cheapest,
        "single_gain": base - min(singles.values(), default=base),
        "singles": sum(v < base for v in singles.values()),
        "strict": strict,
        "joint_only": joint,
        "hub": h,
        "hub_cost": singles.get(h),
        "votes": len(pool),
        "vote_gain": sum(pool.values()),
        "ids": panel,
        "gains": [pool[a] for a in panel],
        "matrix": matrix,
        **exact_spectrum(matrix),
    }
    picked = []
    forecast = []
    for _ in range(3):
        options = {
            a: pool[a] - sum(matrix[i][panel.index(b)] for b in picked)
            for i, a in enumerate(panel)
            if a not in picked
        }
        a = min(options, key=lambda a: (-options[a], a), default=None)
        if a is None or options[a] <= 0:
            break
        picked.append(a)
        forecast.append(options[a])
    expected.update(
        picks=picked,
        predicted=forecast,
        count=len(panel),
        chosen=len(picked),
        lift=excess.get(h, 0),
        complements=sum(g + singles[a] > base for a, g in pool.items()),
    )
    # Evaluation only. Omitted h is legal in this probe.
    actual = f(*picked)
    joint_menu = [s for n in range(4) for s in combinations(panel, n)]
    attainable = min(f(*s) for s in joint_menu)
    extra = {
        "synergy": excess.get(h, 0),
        "dependent_votes": sum(f(a) < singles[a] for a in pool),
        "forecast": f() - sum(forecast),
        "actual": actual,
        "panel_best": attainable,
        "without_hub": price(scores, picked),
        "through4": min(v for s, v in scores.items() if len(s) <= 4),
    }

    # Search all up-to-three voter subsets against the same quadratic,
    # including exact pairs. No new prices enter the ranking.
    def quadratic(s):
        return (
            f()
            - sum(pool[a] for a in s)
            + sum(matrix[panel.index(a)][panel.index(b)] for a, b in combinations(s, 2))
        )

    def choose(cap):
        return min(
            (s for s in joint_menu if len(s) <= cap),
            key=lambda s: (quadratic(s), len(s), sorted(s)),
        )

    pair = choose(2)
    full = choose(3)
    require(f(*pair) == quadratic(pair), "incorrect pair forecast")
    extra.update(
        first_three=f(*panel[:3]),
        pair=f(*pair),
        full_picks=cells(full),
        full_forecast=quadratic(full),
        full=f(*full),
        both=min(actual, f(*full)),
    )
    return expected, extra


def small_scores(lookup):
    out = {}
    for _, support, total, _ in lookup.values():
        key = tuple(sorted(support))
        out[key] = min(total, out.get(key, total))
    return out


def audit_plan(out, stage):
    d = out / stage
    plan = read(d / "PLAN.json")
    require(digest(d / "runner.py") == plan["driver"], "driver changed")
    require(all(digest(Path(p)) == h for p, h in plan["pins"].items()), "capture pin")
    require(
        plan["commands"]
        == {
            f"{k}/{tag}": command(plan["binary"], d / k / tag, paths, stage, tag)
            for k, paths, tags in cases(stage)
            for tag in tags
        },
        "wrong plan",
    )
    for job, cmd in plan["commands"].items():
        require(
            read(d / job / "solve.json")["argv"][-len(cmd) :] == cmd, "wrong command"
        )


def check(q, scores, n, tag):
    expect, extras = oracle(scores, n, tag)
    matrix = [[int(x) for x in row] for row in q["matrix"]]
    require(matrix == expect.pop("matrix"), "incorrect conditional prices")
    for k, v in expect.items():
        require(
            q[k] == v or (k in ("stable_ppm", "largest_ppm") and abs(q[k] - v) <= 1),
            (k, q[k], v),
        )
    require(
        q["hub_policy"] == ("interaction" if tag == "interaction" else "votes"),
        "wrong hub rule",
    )
    require(
        q["stop"]
        == (
            "no_hub"
            if not q["count"]
            else "degenerate"
            if q["count"] == 1
            else "complete"
        ),
        "wrong completion",
    )
    require(
        q["prefix_work"] + q["probe_work"] <= q["work"]
        and q["structure"]["work"] == q["structure_work"],
        "missing work",
    )
    return extras


def controls(stage):
    small = stage == "small"
    raw = old_table("oracle/native/calls.tsv" if small else "frozen/controls.tsv")
    result = {}
    for r in raw:
        arm = r["tag" if small else "arm"]
        if arm not in ("repair3", "repair", "wide", "exchange"):
            continue
        row = result.setdefault(r["case"], {})
        row[arm] = int(r["total"])
        row[arm + "_work"] = int(r["work"])
    return result


def static_inputs(stage):
    if stage == "historical":
        old = history()[0]
        for k, _, tags in cases(stage):
            s, path, _ = old[k]
            yield k, "historical", s, read(path / "RESULT.json")["marks"], tags, None
    else:
        exact = {r["case"]: r for r in old_table("oracle/exact.tsv")}
        for k, _, _, lookup in panels(OLD / "oracle"):
            x = exact[k]
            s = small_scores(lookup)
            require(
                s[()] == int(x["base"]) and min(s.values()) == int(x["best"]),
                "wrong decomposition",
            )
            yield k, x["group"], s, int(x["marks"]), MODES, lookup


def static_grade(out, stage):
    audit_plan(out, stage)
    costs = controls(stage)
    rows = []
    for case, group, scores, n, tags, lookup in static_inputs(stage):
        refuse = []
        for tag in tags:
            folder = out / stage / case / tag
            r, t = read(folder / "run/RESULT.json"), read(folder / "solve.json")
            q = r["rank"]
            limit, panel = settings(stage, tag)
            require(
                r["scope"] == "diagnostic"
                and not r["verified"]
                and r["work"] == q["work"]
                and not (folder / "run/witness.pb").exists()
                and q["work"] <= q["allowance"] == limit
                and t["returncode"] == (0 if q["complete"] else 3),
                "probe outcome",
            )
            if not q["complete"]:
                require(
                    tag == "cap" and not q["matrix"] and not any(q["features"][12:]),
                    "unexpected cap",
                )
                refuse.append(
                    {
                        "case": case,
                        "tag": tag,
                        "stop": q["stop"],
                        "work": q["work"],
                        "limit": limit,
                    }
                )
                continue
            require(n == q["marks"], "wrong marks")
            ex = check(q, scores, n, tag)
            struct = q["structure"]
            if lookup:
                for key, cap in (
                    ("observed_bits", 0),
                    ("degree2_bits", 2),
                    ("wide_bits", 4),
                    ("exchange_bits", n),
                ):
                    total = sum(len(m) <= cap for _, m, _, _ in lookup.values())
                    require(
                        struct[key] == total.bit_length(),
                        (case, key, total, struct[key]),
                    )
                require(
                    costs[case]["exchange"] == min(scores.values()),
                    "unrestricted price",
                )
            fields = (
                "baseline",
                "cheapest",
                "marks",
                "root_replies",
                "root_width",
                "near_cheapest",
                "single_gain",
                "singles",
                "strict",
                "joint_only",
                "hub",
                "hub_cost",
                "votes",
                "vote_gain",
                "lift",
                "complements",
                "count",
                "distinct",
                "rank",
                "modular",
                "positive",
                "negative",
                "participation_ppm",
                "largest_ppm",
                "stable_ppm",
                "prefix_work",
                "probe_work",
                "chart_work",
                "spectrum_work",
                "work",
            )
            rows.append(
                {
                    "case": case,
                    "group": group,
                    "tag": tag,
                    "panel": panel,
                    "stop": q["stop"],
                    **{k: q[k] for k in fields},
                    "picks": cells(q["picks"]),
                    "predicted": cells(q["predicted"]),
                    **ex,
                    **{
                        k: struct[k]
                        for k in (
                            "exchange_bits",
                            "degree2_bits",
                            "wide_bits",
                            "observed_bits",
                        )
                    },
                    **costs[case],
                    "cpu_s": round(t["cpu_s"], 6),
                }
            )
        if refuse:
            report(out, "capped", refuse)
    report(out, stage, rows)
    return rows


def summarize(out, rows):
    totals = []
    for group in ("prior", "asym", "stress", "control", "all"):
        arm = {
            t: [r for r in rows if r["tag"] == t and group in ("all", r["group"])]
            for t in MODES
        }
        for tag, V in arm.items():
            n = len(V)
            totals.append(
                {
                    "group": group,
                    "tag": tag,
                    "n": n,
                    "no_hub": sum(r["hub"] is None for r in V),
                    "dispensable": sum(
                        r["hub"] is not None and r["without_hub"] == r["actual"]
                        for r in V
                    ),
                    "indefinite": sum(r["negative"] > 0 for r in V),
                    "forecast_errors": sum(r["forecast"] != r["actual"] for r in V),
                    "full_errors": sum(r["full_forecast"] != r["full"] for r in V),
                    "changed_hub": sum(
                        r["hub"] != v["hub"]
                        for r, v in zip(V, arm["votes"], strict=True)
                    ),
                    "beats_votes": sum(
                        r["actual"] < v["actual"]
                        for r, v in zip(V, arm["votes"], strict=True)
                    ),
                    "loses_votes": sum(
                        r["actual"] > v["actual"]
                        for r, v in zip(V, arm["votes"], strict=True)
                    ),
                    "full_wins": sum(r["full"] < r["actual"] for r in V),
                    "full_losses": sum(r["full"] > r["actual"] for r in V),
                    "exchange_wins": sum(r["exchange"] < r["wide"] for r in V),
                    "exchange_cheaper": sum(
                        r["exchange_work"] < r["wide_work"] for r in V
                    ),
                    **{
                        name: sum(r[name] for r in V)
                        for name in (
                            "baseline",
                            "cheapest",
                            "pair",
                            "first_three",
                            "actual",
                            "full",
                            "both",
                            "panel_best",
                            "through4",
                            "repair3",
                            "wide",
                            "exchange",
                            "prefix_work",
                            "probe_work",
                            "work",
                            "wide_work",
                            "exchange_work",
                        )
                    },
                }
            )
    report(out, "totals", totals)


def evaluate(out, rows):
    """Fixed ridge probe with fold-local standardization and no family labels."""
    import numpy as np

    stats = []
    predictions = []
    for tag in MODES:
        cohort = [r for r in rows if r["tag"] == tag]
        design = []
        for r in cohort:
            p = out / "small" / r["case"] / tag / "run/RESULT.json"
            design.append(read(p)["rank"]["features"])
        # First twelve shared-grammar demand features are absent here.
        x = np.asarray(design, dtype=float)
        require(x.shape == (312, 48) and not x[:, :12].any(), "feature shape")
        y = np.array(
            [
                [
                    np.log2(r["wide_work"] / r["exchange_work"]),
                    r["wide"] - r["exchange"],
                ]
                for r in cohort
            ]
        )
        for setting in ("index", "family"):
            folds = np.array(
                [
                    r["group"]
                    if setting == "family"
                    else str(int(r["case"].split("-")[-1]) % 5)
                    for r in cohort
                ]
            )
            for block, width in (("structure", 32), ("response", 42), ("spectrum", 48)):
                a = x[:, 12:width]
                hat = np.zeros_like(y)
                for key in sorted(set(folds)):
                    train = folds != key
                    m = a[train].mean(axis=0)
                    sd = a[train].std(axis=0)
                    z = (a - m) / np.where(sd > 0, sd, 1)
                    z[:, sd == 0] = 0
                    X = z[train]
                    intercept = y[train].mean(axis=0)
                    w = np.linalg.solve(
                        X.T @ X + 0.25 * len(X) * np.eye(X.shape[1]),
                        X.T @ (y[train] - intercept),
                    )
                    hat[~train] = intercept + z[~train] @ w
                err = np.abs(y - hat)
                for i, r in enumerate(cohort):
                    predictions.append(
                        {
                            "case": r["case"],
                            "tag": tag,
                            "split": setting,
                            "block": block,
                            "log2_work": round(float(y[i, 0]), 6),
                            "pred_work": round(float(hat[i, 0]), 6),
                            "gap": int(y[i, 1]),
                            "pred_gap": round(float(hat[i, 1]), 6),
                        }
                    )
                masks = {
                    g: np.array([r["group"] == g for r in cohort])
                    for g in sorted({r["group"] for r in cohort})
                }
                masks["all"] = np.ones(len(cohort), dtype=bool)
                for label, use in masks.items():
                    stats.append(
                        {
                            "tag": tag,
                            "split": setting,
                            "block": block,
                            "group": label,
                            "mae_log2_work": round(float(err[use, 0].mean()), 6),
                            "mae_gap": round(float(err[use, 1].mean()), 6),
                            "work_sign_errors": int(
                                ((y[use, 0] > 0) != (hat[use, 0] > 0)).sum()
                            ),
                        }
                    )
    report(out, "predictions", predictions)
    report(out, "evaluation", stats)


def live_grade(out):
    audit_plan(out, "live")
    results = []
    parents = []
    for tag in LIVE:
        folder = out / "live" / "d4" / tag
        r = read(folder / "run/RESULT.json")
        checked = read(folder / "replay.stdout")
        require(
            read(folder / "replay.json")["returncode"] == 0
            and len(r["proofs"]) == checked["proofs"],
            "replay",
        )
        require(
            all(
                checked[k] == r[k]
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
            "replay mismatch",
        )
        b = checked["best_checked"]
        require(
            all(
                b[k] == r["best_checked"][k]
                for k in ("TOTAL", "actual_UA", "literal_sha256")
            ),
            "wrong witness",
        )
        events = ledger(folder / "run")
        (route,) = [e for e in events if e["event"] == "route"]
        parents.append((checked["evidence"][0]["commit_sha256"], route["features"]))
        charged = (
            "decision",
            "root",
            "exchange",
            "uphill",
            "retention",
            "request",
            "conditional",
        )
        require(
            sum(r.get(k + "_work", 0) for k in charged)
            == r["route_work"]
            == WORK - r["route_remaining"]
            and route["work"] == r["decision_work"],
            "unreconciled route",
        )
        path = [e for e in events if e["event"] in ("root_repair", "exchange")]
        q = route.get("rank", {})
        if tag == "plain":
            require(not q, "unexpected probe")
        else:
            require(
                q["complete"]
                and q["work"] == r["rank_work"] <= LIMIT["live"]
                and q["features"][:12] == route["features"],
                "wrong live rank",
            )
        reused = any(e.get("reused_rank", False) for e in path)
        require(reused == (bool(q) and route["selected"] == "wide"), "prefix reuse")
        require(
            route["selected"] != "abstain" or not path, "abstention produced a call"
        )
        results.append(
            {
                "arm": tag,
                "selected": route["selected"],
                "stop": q.get("stop"),
                "reused": reused,
                "rank_work": q.get("work", 0),
                "prefix": q.get("prefix_work", 0),
                **{k + "_work": r.get(k + "_work", 0) for k in charged},
                "route_work": r["route_work"],
                "lower": checked["lower_bound"],
                "upper": checked["upper_bound"],
                "ua": b["actual_UA"],
                "sha": b["literal_sha256"],
            }
        )
    require(all(v == parents[0] for v in parents), "changed fork")
    report(out, "live", results)


def cold_control(out, rows):
    """Apply the untrained routing comparison only to the initial static menu."""
    totals = []
    for tag in MODES:
        controls = [r for r in rows if r["tag"] == tag]
        for group in ("all", "prior", "asym", "stress", "control"):
            cohort = [r for r in controls if group in ("all", r["group"])]
            action = []
            for r in cohort:
                if r["baseline"] == r["cheapest"]:
                    action.append("baseline")
                elif r["modular"] >= 2 or r["exchange_bits"] > r["wide_bits"] + 2:
                    action.append("wide")
                else:
                    action.append("exchange")
            results = list(zip(cohort, action, strict=True))
            totals.append(
                {
                    "tag": tag,
                    "group": group,
                    "abstain": action.count("baseline"),
                    "wide": action.count("wide"),
                    "exchange": action.count("exchange"),
                    "missed_at_abstention": sum(
                        r["baseline"] > r["exchange"]
                        for r, m in results
                        if m == "baseline"
                    ),
                    "abstention_regret": sum(
                        r["baseline"] - r["exchange"]
                        for r, m in results
                        if m == "baseline"
                    ),
                    "total": sum(r[m] for r, m in results),
                    "regret": sum(r[m] - r["exchange"] for r, m in results),
                }
            )
    report(out, "static_choice", totals)


def grade(out):
    static_grade(out, "historical")
    rows = static_grade(out, "small")
    summarize(out, rows)
    evaluate(out, rows)
    cold_control(out, rows)
    live_grade(out)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("stage", choices=(*LIMIT, "grade"))
    parser.add_argument("out", type=Path)
    parser.add_argument("--binary", type=Path)
    parser.add_argument("--cpu", type=int, default=8)
    args = parser.parse_args()
    require(all(digest(OLD / p) == h for p, h in PINS.items()), "prior archive changed")
    if args.stage == "grade":
        grade(args.out.resolve())
    else:
        if args.binary is None:
            parser.error("--binary required")
        capture(args.out.resolve(), args.stage, args.binary.resolve(), args.cpu)


if __name__ == "__main__":
    main()
