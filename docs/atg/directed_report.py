"""Check receipts and summarize paired four-job native trials.

python3 -B docs/atg/directed_report.py STUDY REPORT

Positive paired savings favor the first arm. The 95% intervals are percentile
bootstraps of summed, paired founder differences stratified by generator family.
The priced endpoint adds 0.2 per million route units, excluding the separately
reported proof, replay and search costs. Neither the fee nor the exploratory
pairwise intervals constitute a claim of superiority on natural tree data.
"""

import argparse
import csv
import json
from itertools import combinations
from pathlib import Path

import numpy as np
from directed_trials import (
    ACCESS,
    CAP,
    command,
    digest,
    options,
    read,
    receipt,
    tools,
    validate,
)

SEED, DRAWS, FEE = 899897, 10000, 0.2


def write(path, rows):
    rows = list(rows)
    if not rows:
        return
    with path.open("w", newline="") as stream:
        writer = csv.DictWriter(
            stream,
            fieldnames=list(dict.fromkeys(k for r in rows for k in r)),
            delimiter="\t",
            lineterminator="\n",
        )
        writer.writeheader()
        writer.writerows(rows)


def collect(folder, pins, case, arm, access, priorities):
    path = folder / "runs" / case / arm
    solve, replay = (read(path / name) for name in ("solve.json", "check.json"))
    cmd = command(folder, pins, case, arm)
    if (
        solve["argv"] != cmd
        or read(path / "argv.json") != cmd
        or solve["returncode"] not in (0, 3)
        or replay["returncode"] != 0
        or replay["argv"][1:]
        != ["-B", pins["helper"], str(path), "--larch3", pins["exe"]]
    ):
        raise ValueError(f"unmatched command {path}")
    r, events = receipt(path)

    def all_of(kind, **cond):
        return [
            e
            for e in events
            if e["event"] == kind and all(e.get(k) == v for k, v in cond.items())
        ]

    def first(kind, **cond):
        return next(iter(all_of(kind, **cond)), {})

    route = first("route")
    initial = first("commit", snapshot=route["snapshot"])
    search = all_of("search")
    proof = all_of("proof")
    root = first("exchange" if arm == "exchange" else "root_repair", route=0)
    request = first("request", route=0)
    req_commit = first("commit", reason="request", request=0)
    post = first("commit", reason="post_request")
    seen = all_of("access")
    charged = first("access", stage="request")
    neutral = root.get("neutral", {})
    priority = [p["proof_priority"] for p in proof if "proof_priority" in p]
    for e in seen:
        extra = {}
        if e["complete"]:
            trace = read(path / e["trace"])
            env = trace["envelope"]
            if trace["mode"] == "new_single":
                trace["mode"] = "new"
            if (
                any(
                    trace[k] != e[k]
                    for k in ("marks", "newly", "mode", "screened", "prior")
                )
                or env["curve"] != e["curve"]
            ):
                raise ValueError(f"unmatched access trace {path}")
            chosen = trace["selected"]
            if (
                bool(chosen) != e["eligible"]
                or chosen
                and (
                    chosen["total"] != e["total"]
                    or chosen["ua"] != e["actual_ua"]
                    or chosen["marks"] != e["selected"]
                )
            ):
                raise ValueError(f"unmatched quote {path}")
            winner = next(
                root for root in trace["roots"] if root["root"] == env["winners"][0]
            )
            extra = {
                "winner_hi": winner["hi"],
                "winner_lo": winner["lo"],
                "winner_new": winner["new"],
                "winner_ambiguous": winner["ambiguous"],
                "a0_ties": env["ties"][0],
                "censored": sum(root["censored"] for root in trace["roots"]),
                "priced": env["priced"],
                "priced_single": sum(c is not None for c in env["single"]),
                "tracked": len(trace["contacts"]),
                "screen_survivors": trace.get("screen", {}).get("survivors"),
                "screen_live_roots": trace.get("screen", {}).get("live_roots"),
                "source": first("commit", snapshot=e["snapshot"])["source_sha256"],
            }
        access.append(
            {
                "case": case,
                "arm": arm,
                **{k: v for k, v in e.items() if not isinstance(v, (dict, list))},
                **{f"a{i}": v for i, v in enumerate(e.get("curve", []))},
                "selected": ",".join(map(str, e.get("selected", []))),
                **extra,
            }
        )
    for p in proof:
        q = p.get("proof_priority", {})
        if q and (q["mode"] != arm or q["work"] > q["allowance"]):
            raise ValueError(f"proof priority mismatch {path}")
        priorities.append(
            {
                "case": case,
                "arm": arm,
                **{
                    k: p.get(k)
                    for k in (
                        "dir",
                        "reason",
                        "snapshot",
                        "verified",
                        "lower_gain",
                        "upper_gain",
                        "lower_bound",
                        "upper_bound",
                        "grammar_cases",
                        "grammar_excluded",
                        "grammar_receipt_cases",
                        "grammar_work",
                        "work",
                        "verify_work",
                    )
                },
                **{f"priority_{k}": v for k, v in q.items() if not isinstance(v, list)},
            }
        )
    if bool(priority) != (arm in ("changed", "shuffle")):
        raise ValueError(f"missing or unexpected proof priorities {path}")
    if len(search) != r["searches"] or len(search) > 4:
        raise ValueError(f"search count mismatch {path}")
    quote = charged.get("total")
    req = req_commit.get("total")
    post_price = post.get("total")
    return {
        "case": case,
        "family": case.split("-")[0],
        "arm": arm,
        "observation": r["observations_sha256"],
        "initial_grammar": initial["source_sha256"],
        "initial_literal": initial["witness_sha256"],
        "incumbent": route["incumbent"],
        "repair": root.get("total"),
        "repair_complete": int(root.get("complete", False)),
        "repair_eligible": int(root.get("eligible", False)),
        "first_work": root.get("work"),
        "degree2": neutral.get("base_total"),
        "panel": neutral.get("panel_total"),
        "fallback": neutral.get("fallback_total"),
        "winner": neutral.get("winner"),
        "panel_size": len(neutral.get("panel", [])),
        "panel_work": neutral.get("panel_work", 0),
        "fallback_work": neutral.get("fallback_work", 0),
        "context_work": neutral.get("context_work", 0),
        "context_arrows": neutral.get("arrow_count", 0),
        "context_checks": neutral.get("checks", 0),
        "first_context": json.dumps(neutral.get("targets", []), separators=(",", ":")),
        "hub": neutral.get("hub"),
        "first_request": request.get("total"),
        "request_checked": int(request.get("verified", False)),
        "committed_request": req,
        "quote": quote,
        "post": post_price,
        "post_accepted": int(post.get("accepted", False)),
        "post_gain": charged["incumbent"] - post_price if post_price is not None else 0,
        "search_start": search[0]["start_total"] if search else None,
        **{f"search_{i + 1}": e["total"] for i, e in enumerate(search)},
        "searches": len(search),
        "post_repairs": r.get("post_repairs", 0),
        "access_calls": len(seen),
        "request_access_complete": int(charged.get("complete", False)),
        "access_screen_work": sum(e["screen_work"] for e in seen),
        "access_quote_work": sum(e["quote_work"] for e in seen),
        "access_publish_work": sum(e["publication_work"] for e in seen),
        "access_complete": sum(e["complete"] for e in seen),
        "access_eligible": sum(e["eligible"] for e in seen),
        "proofs": len(r["proofs"]),
        "proof_attempts": len(proof),
        "priority_work": sum(p["work"] for p in priority),
        "nominated": sum(p["nominated"] for p in priority),
        "changed_nominated": sum(p["changed_nominated"] for p in priority),
        "probe_cases": sum(p["probe_cases"] for p in priority),
        "receipt_cases": sum(p["receipt_cases"] for p in priority),
        "proof_work": sum(e["work"] for e in proof),
        "verify_work": sum(e["verify_work"] for e in proof),
        "guide_work": sum(e["guide_work"] for e in proof),
        "profile_work": r["profile_work"],
        "chart_work": sum(e.get("chart_work", 0) for e in all_of("commit")),
        "publication_work": sum(e.get("publication_work", 0) for e in all_of("commit")),
        "search_wall_ns": sum(e["elapsed_ns"] for e in search),
        "proof_ns": sum(
            e["production_ns"] + e["verification_ns"] + e["guidance_ns"] for e in proof
        ),
        "proof_post_work": sum(
            e["work"] for e in proof if e["reason"] == "post_request"
        ),
        "verify_post_work": sum(
            e["verify_work"] for e in proof if e["reason"] == "post_request"
        ),
        "access_work": r.get("access_work", 0),
        "work": r["route_work"],
        "capped": int(r["route_work"] == CAP),
        "wall_ns": r["wall_ns"],
        "solve_cpu": solve["cpu_s"],
        "replay_cpu": replay["cpu_s"],
        "solve_rss_kib": solve["rss_kib"],
        "replay_rss_kib": replay["rss_kib"],
        "total": r["best_checked"]["TOTAL"],
        "ua": r["best_checked"]["actual_UA"],
        "floor": r["lower_bound"],
        "upper": r["upper_bound"],
        "gap": r["gap"],
        "literal": r["best_checked"]["literal_sha256"],
        "grammar": r["grammar"]["source_sha256"],
    }


SUMS = [
    "panel_work",
    "fallback_work",
    "context_work",
    "context_arrows",
    "context_checks",
    "request_access_complete",
    "access_screen_work",
    "access_quote_work",
    "access_publish_work",
    "total",
    "ua",
    "floor",
    "upper",
    "gap",
    "work",
    "capped",
    "wall_ns",
    "solve_cpu",
    "replay_cpu",
    "searches",
    "proofs",
    "proof_attempts",
    "proof_work",
    "verify_work",
    "guide_work",
    "profile_work",
    "chart_work",
    "publication_work",
    "search_wall_ns",
    "proof_ns",
    "proof_post_work",
    "verify_post_work",
    "priority_work",
    "nominated",
    "changed_nominated",
    "probe_cases",
    "receipt_cases",
    "repair_complete",
    "repair_eligible",
    "request_checked",
    "post_accepted",
    "post_repairs",
    "post_gain",
    "access_calls",
    "access_complete",
    "access_eligible",
    "access_work",
]


def total(rows):
    out = {k: sum(r[k] for r in rows) for k in SUMS}
    out["priced"] = round(out["gap"] + FEE * out["work"] / 1e6, 6)
    for k in ("solve_rss_kib", "replay_rss_kib"):
        out["peak_" + k] = max(r[k] for r in rows)
    for k in ("repair", "first_request", "search_start", "search_1"):
        present = [r[k] for r in rows if r.get(k) is not None]
        out[k + "_n"] = len(present)
        out[k + "_sum"] = sum(present)
    return out


def contrast(a, b, draws):
    def delta(k):
        return np.array([y[k] - x[k] for x, y in zip(a, b, strict=True)])

    gap = delta("gap")
    priced = gap + FEE * delta("work") / 1e6
    row = {
        "wins": int(sum(gap > 0)),
        "ties": int(sum(gap == 0)),
        "losses": int(sum(gap < 0)),
        "total_saved": sum(delta("total")),
        "floor_added": -sum(delta("floor")),
        "upper_saved": sum(delta("upper")),
        "gap_saved": sum(gap),
        "work_saved": sum(delta("work")),
        "priced_saved": round(sum(priced), 6),
        "solve_cpu_saved": round(sum(delta("solve_cpu")), 6),
        "proof_work_saved": sum(delta("proof_work")),
        "verify_work_saved": sum(delta("verify_work")),
        "loo_min": sum(gap) - gap.max(),
        "loo_max": sum(gap) - gap.min(),
        "max_save": max(0, gap.max()),
        "max_loss": max(0, -gap.min()),
        **{
            f"changed_{k}": sum(x[k] != y[k] for x, y in zip(a, b, strict=True))
            for k in (
                "literal",
                "grammar",
                "floor",
                "repair",
                "first_request",
                "search_start",
                "search_1",
            )
        },
    }
    for k, values in (("gap", gap), ("priced", priced)):
        lo, hi = np.quantile(values[draws].sum(axis=1), [0.025, 0.975])
        row[k + "_lo95"] = round(lo, 6)
        row[k + "_hi95"] = round(hi, 6)
    return row


def stages(access, arms, n):
    """Report only observed curves. Missing and capped attempts stay separate."""
    for arm in arms:
        if arm not in ACCESS:
            continue
        for stage in ("before", "repair", "request", "search"):
            calls = [r for r in access if r["arm"] == arm and r["stage"] == stage]
            ok = [r for r in calls if r["complete"]]
            yield {
                "arm": arm,
                "stage": stage,
                "n": n,
                "not_called": n - len(calls),
                "incomplete": len(calls) - len(ok),
                "complete": len(ok),
                "eligible": sum(r["eligible"] for r in calls),
                "work": sum(r["work"] for r in calls),
                "screen_work": sum(r["screen_work"] for r in calls),
                "chart_work": sum(r["chart_work"] for r in calls),
                "quote_work": sum(r["quote_work"] for r in calls),
                "publish_work": sum(r["publication_work"] for r in calls),
                "peak_bytes": max((r["peak_bytes"] for r in calls), default=None),
                **{
                    k: sum(r[k] for r in ok)
                    for k in (
                        "roots",
                        "censored",
                        "marks",
                        "newly",
                        "tracked",
                        "priced_single",
                        "priced",
                        "a0",
                        "a1",
                        "a2",
                    )
                },
                "new_winner": sum(r["winner_new"] is True for r in ok),
                "winner_unknown": sum(r["winner_new"] is None for r in ok),
                "multiple_winners": sum(r["a0_ties"] > 1 for r in ok),
                "strict_one": sum(r["a0"] > r["a1"] for r in ok),
                "strict_two": sum(r["a1"] > r["a2"] for r in ok),
                "screen_survivors": sum(r["screen_survivors"] for r in ok)
                if arm == "screened"
                else None,
            }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    parser.add_argument("report", type=Path)
    args = parser.parse_args()
    folder = args.folder.resolve()
    out = args.report
    plan = validate(folder)
    lock = read(folder / "run.json")
    cases, arms, pins = lock["cases"], lock["arms"], lock["tools"]
    if (
        lock["plan"] != digest(folder / "PLAN.json")
        or lock["driver"] != digest(Path(__file__).with_name("directed_trials.py"))
        or cases != plan["cases"][: len(cases)]
        or lock["options"] != {a: options(a) for a in arms}
        or tools(Path(pins["exe"]).parents[1]) != pins
    ):
        raise ValueError("changed plan or native executable")
    access, priorities = [], []
    data = {
        a: [collect(folder, pins, c, a, access, priorities) for c in cases]
        for a in arms
    }
    for rows in zip(*data.values(), strict=True):
        if any(
            len({r[k] for r in rows}) != 1
            for k in (
                "case",
                "observation",
                "initial_grammar",
                "initial_literal",
                "incumbent",
            )
        ):
            raise ValueError(f"unmatched founders {rows[0]['case']}")
    strata = {c.split("-")[0] for c in cases}
    totals, contrasts = [], []
    rng = np.random.default_rng(SEED)
    for label in ["all", *sorted(strata)]:
        idx = [
            i
            for i, c in enumerate(cases)
            if label == "all" or c.startswith(label + "-")
        ]
        sub = {a: [data[a][i] for i in idx] for a in arms}
        groups = [
            [k for k, i in enumerate(idx) if cases[i].startswith(s + "-")]
            for s in sorted(strata)
        ]
        draws = np.hstack([rng.choice(g, size=(DRAWS, len(g))) for g in groups if g])
        for a in arms:
            totals.append({"family": label, "arm": a, "n": len(idx), **total(sub[a])})
        for b, a in combinations(arms, 2):
            contrasts.append(
                {
                    "family": label,
                    "arm": a,
                    "reference": b,
                    "n": len(idx),
                    **contrast(sub[a], sub[b], draws),
                }
            )
    out.mkdir(parents=True, exist_ok=True)
    write(out / "runs.tsv", (r for a in arms for r in data[a]))
    write(out / "totals.tsv", totals)
    write(out / "contrasts.tsv", contrasts)
    write(out / "access.tsv", access)
    write(out / "stages.tsv", stages(access, arms, len(cases)))
    write(out / "proof.tsv", priorities)
    audit = {
        "arms": arms,
        "cases": len(cases),
        "runs": len(arms) * len(cases),
        "proofs": sum(r["proofs"] for a in arms for r in data[a]),
        "access": len(access),
        "seed": SEED,
        "draws": DRAWS,
        "fee": FEE,
        "run": digest(folder / "run.json"),
        "report": digest(Path(__file__)),
    }
    (out / "audit.json").write_text(json.dumps(audit, indent=2) + "\n")
    print(json.dumps(audit))


if __name__ == "__main__":
    main()
