"""Reconcile native paid checkpoints for the geometry intervention study.

Use PLAN before opening any fresh outcomes. PLAN reads only the two older
two-job archives. Grade and check require sealed choices and graded slates.
"""

import argparse
import csv
import hashlib
import io
import json
from pathlib import Path

import numpy as np

LOCAL = ("chart_work", "membership_work", "producer_work")
SESSION = (*LOCAL, "publication_work", "trace_work")
METERS = ("total", "nonproof", "search")
ACTION = [
    "hold",
    "anchor",
    "cross",
    *(f"{i}-{pack}" for i in range(3) for pack in ("packed", "split", "graft")),
]
PLAN = {
    "scope": "Four actual unguided search jobs on the locked 60-founder slate. No ranking changes. Every comparison uses the entire set of founders.",
    "contrast": "Combined minus direct in savings, positive favors combined. Also compare both against hold. Four-job endpoint is the fixed-horizon primary.",
    "paid": "Retrospective last affordable completed checkpoint, including any associated proof. Sum direct cost minus combined cost in literal-score units. Also retain independently verified upper, lower and gap on common coverage only.",
    "thresholds": "Nearest-rank historical 25th, 50th and 75th percentiles for each job and meter. Set C3,C4 = C2 + (j-2)*(C2-C1) for historical cut locations only. Integrate exactly from Q25(C1) to Q75(C4). Secondary historical-only range uses pooled Q25 and Q75 of C1 and C2.",
    "fallback": "Before first affordable arrival checkpoint use the common physical prefix as a literal score reference and count the verified bracket unavailable. No incomplete jobs earn credit.",
    "meters": {
        "search": "Cumulative chart, membership, producer deltas since arrival.",
        "nonproof": "Session plus profile including snapshots, excluding proof production and verification.",
        "total": "Nonproof plus fresh proof work and in-process verification. All counters in native work units. External process checks and nomination excluded.",
    },
    "bootstrap": 4000,
    "seed": 722403,
}


def require(ok, label):
    if not ok:
        raise ValueError(label)


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def read(path):
    return json.loads(path.read_text())


def tsv(path):
    with path.open(newline="") as stream:
        return list(csv.DictReader(stream, delimiter="\t"))


def encode(obj):
    return (json.dumps(obj, indent=2, sort_keys=True, allow_nan=False) + "\n").encode()


def table(rows):
    stream = io.StringIO()
    writer = csv.DictWriter(
        stream, fieldnames=list(rows[0]), delimiter="\t", lineterminator="\n"
    )
    writer.writeheader()
    for row in rows:
        writer.writerow(
            {
                k: round(float(v), 8) if isinstance(v, (float, np.floating)) else v
                for k, v in row.items()
            }
        )
    return stream.getvalue().encode()


def store(file, data, check):
    if not check and not file.exists():
        file.write_bytes(data)
    require(file.read_bytes() == data, "changed " + str(file))


def event_ladder(folder, r, jobs):
    """Match immutable snapshots and the separately replayed proof sequence."""
    run = folder / "run"
    result = read(run / "RESULT.json")
    verified = read(folder / "check.stdout")
    for step in ("solve", "check"):
        stats = read(folder / (step + ".json"))
        require(np.isclose(stats["cpu_s"], float(r[step + "_cpu"])), "process charge")
        r[step + "_rss"] = int(stats["rss_kib"])
        r[step + "_wall_s"] = stats["wall_ns"] * 1e-9
    evidence = {e["dir"]: e for e in verified["evidence"]}
    require(not any(int(r[k]) for k in ("price_work", "recovery_work")), "extra work")
    require(
        result["searches"] == jobs == int(r["jobs"]) and not result["pending"],
        "incomplete",
    )
    require(
        not result["requests"] and result["settings"]["unguided"], "unexpected policy"
    )
    points = []
    profiles = proof = replay = attempts = admitted = 0
    lower = upper = None
    start = None
    last = None
    for line in (run / "LEDGER.jsonl").read_text().splitlines():
        e = json.loads(line)
        kind = e["event"]
        if kind == "profile":
            profiles += e["work"]
        elif kind == "commit":
            last = e
            f = run / e["snapshot"]
            profiles += sum(
                (f / name).stat().st_size
                for name in ("source.pb", "witness.pb", "trace.jsonl")
            )
            # Capture immediately, before any cost of the next search.
            if e["reason"] == "search":
                require(e["jobs"] == len(points) and start is not None, "job order")
                points.append(point(e, start, profiles, proof, replay, lower, upper))
            elif e["reason"] == "donor":
                require(not points and e["jobs"] == 0, "donor ordering")
                start = e
            else:
                require(
                    e["reason"] == "bootstrap" and start is None, "unexpected commit"
                )
        elif kind == "proof":
            attempts += 1
            require(
                e["snapshot"] == last["snapshot"] and not e["guide_work"], "proof owner"
            )
            proof += e["work"]
            replay += e["verify_work"]
            if e["verified"]:
                admitted += 1
                receipt = evidence[e["dir"]]
                require(
                    all(
                        receipt[k] == e[k]
                        for k in ("lower_bound", "upper_bound", "snapshot")
                    )
                    and receipt["commit_sha256"] == last["commit_sha256"],
                    "unreconciled replay",
                )
                lower = (
                    e["lower_bound"] if lower is None else max(lower, e["lower_bound"])
                )
                upper = (
                    e["upper_bound"] if upper is None else min(upper, e["upper_bound"])
                )
            q = point(last, start, profiles, proof, replay, lower, upper)
            if points:
                require(points[-1]["jobs"] == last["jobs"], "late proof")
                points[-1] = q
            else:
                require(last is start and last["jobs"] == 0, "arrival")
                points.append(q)
        else:
            require(
                kind == "search" and last["total"] == e["total"],
                "unaccounted event " + kind,
            )
    require(
        len(points) == jobs + 1
        and attempts == int(r["attempts"])
        and admitted == len(evidence),
        "ladder size",
    )
    end = points[-1]
    require(
        profiles == int(r["profile_work"]) == result["profile_work"]
        and proof == int(r["proof_work"])
        and replay == int(r["verify_work"])
        and end["total"] == int(r["work"]),
        "meter reconciliation",
    )
    require(all(int(r[k]) == last[k] for k in SESSION), "session mismatch")
    require(
        (lower, upper)
        == (int(r["floor"]), int(r["upper"]))
        == (verified["lower_bound"], verified["upper_bound"]),
        "terminal interval",
    )
    require(
        end["literal"] == int(r["literal"]) == verified["best_checked"]["TOTAL"],
        "literal",
    )
    for j, p in enumerate(points):
        key = "arrival" if j == 0 else f"search{j}"
        if key in r:
            require(p["literal"] == int(r[key]), "checkpoint price " + key)
        if j:
            require(all(p[m] > points[j - 1][m] for m in METERS), "meter monotonicity")
    return points


def point(e, start, profiles, proof, replay, lower, upper):
    nonproof = sum(e[k] for k in SESSION) + profiles
    return {
        "jobs": e["jobs"],
        "literal": e["total"],
        "ua": e["ua"],
        "lower": lower,
        "upper": upper,
        "search": sum(e[k] - start[k] for k in LOCAL),
        "session": sum(e[k] - start[k] for k in SESSION),
        "profile": profiles,
        "nonproof": nonproof,
        "production": proof,
        "verification": replay,
        "total": nonproof + proof + replay,
    }


def cohort(base, split, n, jobs):
    folder = base / "actions" / split
    path = folder.with_suffix(".tsv")
    summary = read(folder / "SUMMARY.json")
    require(digest(path) == summary["table"], "slate pin")
    plan = read(folder / "PLAN.json")
    settings = plan["settings"]
    require(
        settings
        == [
            "--unguided",
            "--rounds",
            str(jobs),
            "--slice-jobs",
            "1",
            "--proof-candidates",
            "0",
            "--proof-work",
            "250000",
            "--seconds",
            "120",
            "--search-seconds",
            "16",
            "--seed",
            "788039",
        ],
        "incompatible native settings",
    )
    by = {(r["case"], r["candidate_id"]): r for r in tsv(path)}
    cases = sorted({c for c, _ in by})
    require(len(cases) == n and len(by) == len(plan["jobs"]) == n * 12, "case roster")
    points = {}
    for c in cases:
        for a in ACTION:
            key = (c, a)
            r = by[key]
            require(
                r["ok"] == "1"
                and r["prefix_sha"] == by[c, "hold"]["prefix_sha"]
                and r["prefix"] == by[c, "hold"]["prefix"],
                "unmatched case",
            )
            points[key] = event_ladder(folder / "runs" / c / a, r, jobs)
    return cases, by, points


def cuts(prior):
    paths = {}
    rows = []
    for i, base in enumerate(prior):
        for split, n in [("train", 80), ("held", 60)] if i == 0 else [("held", 60)]:
            _, _, panel = cohort(base, split, n, 2)
            fn = base / "actions" / f"{split}.tsv"
            paths[f"{i}/{split}"] = digest(fn)
            rows.extend(panel.values())
    require(len(rows) == 2400, "development coverage")
    spec = {"plan": PLAN, "slates": paths, "runs": len(rows), "meters": {}}

    def q(v):
        return [
            int(x) for x in np.quantile(v, [0.25, 0.5, 0.75], method="inverted_cdf")
        ]

    for m in METERS:
        c1, c2 = np.array([[p[1][m], p[2][m]] for p in rows]).T
        bins = {f"job{j}": q(c2 + (j - 2) * (c2 - c1)) for j in range(1, 5)}
        spec["meters"][m] = {**bins, "pooled": q(np.concatenate((c1, c2)))}
    return spec


def paired(delta):
    """Resample whole founders. A row is the difference of the two decisions."""
    n = len(delta)
    boot = np.random.default_rng(PLAN["seed"]).integers(n, size=(PLAN["bootstrap"], n))
    lo, hi = np.quantile(delta[boot].sum(1), [0.025, 0.975])
    return {
        "saved": delta.sum(),
        "lo95": lo,
        "hi95": hi,
        "wins": sum(delta > 0),
        "ties": sum(delta == 0),
        "losses": sum(delta < 0),
    }


def arrays(keys, by, points):
    """Index 0 is the prefix fallback and 1 is the completed arrival."""
    data = {}
    for key in ("literal", "lower", "upper", *METERS):
        arr = np.array([[p[key] for p in points[k]] for k in keys], dtype=float)
        prior = (
            [int(by[k]["prefix"]) for k in keys]
            if key == "literal"
            else np.full(len(keys), np.nan)
        )
        data[key] = np.column_stack((prior, arr))
    data["gap"] = data["upper"] - data["lower"]
    return data


def positions(a, m, budgets):
    return (a[m][:, 1:, None] <= budgets[:, None, :]).sum(1)


def paired_metrics(a, b, i, j, width):
    """Compare arrays on common, possibly unequal checkpoint partitions."""

    def sample(data, idx, k):
        return np.take_along_axis(data[k], idx, axis=1)

    def weighted(x):
        return (x * width).sum(1)

    reference = sample(a, i, "literal")
    current = sample(b, j, "literal")
    saved = reference - current
    u0, u1 = sample(a, i, "upper"), sample(b, j, "upper")
    common = np.isfinite(u0) & np.isfinite(u1)
    gap0, gap1 = sample(a, i, "gap"), sample(b, j, "gap")
    # Keep before-arrival exposure separate from a genuine zero-job arrival.
    jobs0 = (i - 1).clip(min=0)
    jobs1 = (j - 1).clip(min=0)
    return {
        "ref_literal": weighted(reference),
        "arm_literal": weighted(current),
        "saved": weighted(saved),
        "same_stage": weighted(saved * (i == j)),
        "further": weighted(saved * (j > i)),
        "earlier": weighted(saved * (j < i)),
        "more_jobs": weighted((jobs1 - jobs0).clip(min=0)),
        "foregone_jobs": weighted((jobs0 - jobs1).clip(min=0)),
        "ref_jobs": weighted(jobs0),
        "arm_jobs": weighted(jobs1),
        "ref_missing": weighted(~np.isfinite(u0)),
        "arm_missing": weighted(~np.isfinite(u1)),
        "paired_covered": weighted(common),
        "one_uncovered": weighted(np.isfinite(u0) != np.isfinite(u1)),
        "saved_one_uncovered": weighted(saved * (np.isfinite(u0) != np.isfinite(u1))),
        "changed_jobs": weighted(jobs1 != jobs0),
        "saved_changed_jobs": weighted(saved * (jobs1 != jobs0)),
        "upper_saved_covered": weighted(np.where(common, u0 - u1, 0)),
        "lower_gain_covered": weighted(
            np.where(common, sample(b, j, "lower") - sample(a, i, "lower"), 0)
        ),
        "gap_saved_covered": weighted(np.where(common, gap0 - gap1, 0)),
    }


def comparison(data):
    require(
        np.allclose(
            data["same_stage"] + data["earlier"] + data["further"], data["saved"]
        ),
        "stage decomposition",
    )
    require(
        np.allclose(
            data["gap_saved_covered"],
            data["upper_saved_covered"] + data["lower_gain_covered"],
        ),
        "gap",
    )
    return {
        **paired(data["saved"]),
        **{k: v.sum() for k, v in data.items() if k != "saved"},
    }


def integral(a, b, m, lo, hi):
    """Explicitly integrate the right-continuous step functions and cross-check."""
    n = len(a["literal"])
    cuts = np.sort(
        np.column_stack(
            (np.full(n, lo), a[m][:, 1:], b[m][:, 1:], np.full(n, hi))
        ).clip(lo, hi),
        axis=1,
    )
    width = np.diff(cuts, axis=1)
    ends = cuts[:, :-1]
    result = paired_metrics(a, b, positions(a, m, ends), positions(b, m, ends), width)
    for k, data in (("ref_literal", a), ("arm_literal", b)):
        scores = data["literal"]
        value = scores[:, 0] * (hi - lo) + (
            np.diff(scores, axis=1) * (hi - data[m][:, 1:].clip(lo, hi))
        ).sum(1)
        require(np.array_equal(result[k], value), "integral check")
    return {k: x / (hi - lo) for k, x in result.items()}


def summaries(cases, by, points, picks, plan):
    totals = []
    labels = {}
    for model, keys in picks.items():
        labels[model] = arrays(keys, by, points)
        bills = {
            k: sum(float(by[t][k]) for t in keys)
            for k in ("solve_cpu", "check_cpu", "solve_wall_s", "check_wall_s")
        }
        totals.append(
            {
                "model": model,
                "nonhold": sum(t[1] != "hold" for t in keys),
                "immediate": sum(int(by[t]["action"]) for t in keys),
                **{
                    f"job{j}": sum(points[t][j]["literal"] for t in keys)
                    for j in range(5)
                },
                **{
                    k: sum(points[t][-1][k] for t in keys)
                    for k in ("lower", "upper", *METERS, "production", "verification")
                },
                **bills,
                **{
                    f"max_{k}_kib": max(by[t][k] for t in keys)
                    for k in ("solve_rss", "check_rss")
                },
            }
        )
    areas = []
    detail = []
    ceilings = []
    by_job = []
    n = len(cases)
    unit = np.ones((n, 1))
    for base, arm in (("direct", "combined"), ("hold", "direct"), ("hold", "combined")):
        tag = {"base": base, "arm": arm}
        a, b = labels[base], labels[arm]
        for j in range(5):
            pos = np.full((n, 1), j + 1)
            rows = paired_metrics(a, b, pos, pos, unit)
            by_job.append(
                {
                    **tag,
                    "jobs": j,
                    **comparison(rows),
                    **{
                        f"{k}_saved": (a[k][:, j + 1] - b[k][:, j + 1]).sum()
                        for k in METERS
                    },
                }
            )
        for m, cuts in plan["meters"].items():
            for kind, levels in cuts.items():
                for quantile, cap in zip((25, 50, 75), levels, strict=True):
                    budgets = np.full((n, 1), cap)
                    i, j = positions(a, m, budgets), positions(b, m, budgets)
                    rows = paired_metrics(a, b, i, j, unit)
                    bins = {
                        f"{role}_{index - 1}": sum(idx[:, 0] == index)
                        for role, idx in (("ref", i), ("arm", j))
                        for index in range(6)
                    }
                    ceilings.append(
                        {
                            **tag,
                            "meter": m,
                            "sample": kind,
                            "quantile": quantile,
                            "cap": cap,
                            **comparison(rows),
                            **bins,
                        }
                    )
            for window, low, high in (
                ("extended", cuts["job1"][0], cuts["job4"][2]),
                ("historical", cuts["pooled"][0], cuts["pooled"][2]),
            ):
                rows = integral(a, b, m, low, high)
                item = {**tag, "meter": m, "window": window, "low": low, "high": high}
                areas.append({**item, **comparison(rows)})
                detail.extend(
                    {
                        **item,
                        "case": c,
                        "ref_id": picks[base][idx][1],
                        "arm_id": picks[arm][idx][1],
                        **{k: v[idx] for k, v in rows.items()},
                    }
                    for idx, c in enumerate(cases)
                )
    return {
        "totals": totals,
        "horizons": by_job,
        "caps": ceilings,
        "area": areas,
        "founders": detail,
    }


def grade(fresh, out, plan, check):
    path = fresh / "predict/choices.tsv"
    seal = read(fresh / "predict/freeze.json")
    summary = read(fresh / "actions/held/SUMMARY.json")
    require(digest(path) == seal["choices_sha256"] == summary["choices"], "choice lock")
    cases, by, points = cohort(fresh, "held", 60, 4)
    search = fresh / "actions/search.tsv"
    require(digest(search) == summary["search"], "search pin")
    rows = tsv(search)
    require(
        len(rows) == len(points)
        and {(r["case"], r["candidate_id"]) for r in rows} == set(points),
        "search coverage",
    )
    for r in rows:
        last = points[r["case"], r["candidate_id"]][-1]
        require(
            int(r["search_work"]) == last["search"]
            and int(r["search_session"]) == last["session"],
            "search deltas",
        )
    choices = tsv(path)
    chosen = {(r["case"], r["model"]): r["candidate_id"] for r in choices}
    models = sorted({m for _, m in chosen})
    require(
        len(choices) == len(chosen) == len(models) * len(cases)
        and {"direct", "combined"} <= set(models),
        "decision roster",
    )
    picks = {m: [(c, chosen[c, m]) for c in cases] for m in models}
    baseline = [(c, "hold") for c in cases]
    require(picks.setdefault("hold", baseline) == baseline, "invalid hold")
    records = summaries(cases, by, points, picks, plan)
    # Descriptive runtime of the existing extraction passes. Each module also
    # computes comparison features, so it is not the marginal deployment cost.
    times = []
    for module in ("direct", "hull", "stars", "sheaf"):
        cpu_rows = tsv(fresh.parent / "panel" / f"{module}-time.tsv")
        held = {
            r["uid"]: int(r["cpu_ns"])
            for r in cpu_rows
            if r["uid"].startswith("7719303/")
        }
        require(
            len(cpu_rows) == 260 and set(held) == {"7719303/" + c for c in cases},
            "timing coverage",
        )
        ns = sum(int(r["cpu_ns"]) for r in cpu_rows)
        times.append(
            {
                "module": module,
                "development_s": (ns - sum(held.values())) * 1e-9,
                "fresh_s": sum(held.values()) * 1e-9,
            }
        )
    records["extract"] = times
    records["checkpoints"] = [
        {"case": c, "candidate_id": a, "prefix": by[c, a]["prefix"], **p}
        for c, a in sorted(points)
        for p in points[c, a]
    ]
    for name, data in records.items():
        store(out / f"{name}.tsv", table(data), check)
    facts = {
        "cases": len(cases),
        "runs": len(points),
        "choices": summary["choices"],
        "table": summary["table"],
        "search": summary["search"],
        "models": len(models),
        "slate_cpu": {
            k: sum(float(r[k]) for r in by.values()) for k in ("solve_cpu", "check_cpu")
        },
        "changed": sum(
            a != b for a, b in zip(picks["direct"], picks["combined"], strict=True)
        ),
        "checkpoints": len(records["checkpoints"]),
        "missing": sum(p["upper"] is None for p in records["checkpoints"]),
        "upper_lag": sum(
            p["upper"] is not None and p["upper"] != p["literal"]
            for p in records["checkpoints"]
        ),
        "attempts": sum(int(r["attempts"]) for r in by.values()),
        "verified": sum(int(r["proofs"]) for r in by.values()),
    }
    store(out / "audit.json", encode(facts), check)
    print(facts)
    for row in records["area"]:
        if row["base"] == "direct":
            print(row["meter"], row["window"], row["saved"], row["lo95"], row["hi95"])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("mode", choices=("plan", "grade", "check"))
    parser.add_argument("--prior", nargs=2, type=Path, metavar=("REALIZE", "SURVIVE"))
    args = parser.parse_args()
    base = args.archive.resolve()
    prior = args.prior or [
        base.parent / s for s in ("atg-realize.tKbsBRi2", "atg-survive.CYM2Q0qV")
    ]
    out = base / "efficiency"
    plan = cuts(prior)
    if args.mode == "plan":
        out.mkdir(exist_ok=True)
    store(out / "plan.json", encode(plan), args.mode != "plan")
    print("Historical ceilings", plan["meters"], flush=True)
    if args.mode != "plan":
        grade(base / "fresh", out, plan, args.mode == "check")


if __name__ == "__main__":
    main()
