"""Reconcile the paired proof study and compare matched endpoints.

The primary contrasts are exchange-single vs exchange and exchange-observe,
slots-single vs slots and slots-observe, exchange-single vs slots-single,
and obligation vs exchange-single and obligation-shuffle. Other contrasts,
subgroups and tail summaries are descriptive. Positive savings favor the arm.
All intervals resample complete paired differences by founder, preserving the
count of each generator family. No adjustment for multiple tests is implied.

gap is the certified interval width. total is the independently checked tree
score. lag = upper - total can be positive if a new tree could no longer be
certified, or negative for a stronger score-only upper. Route and fresh proof
work are separate meters. The historical 0.2 fee applies only to route units.
"""

import argparse
import json
from itertools import combinations
from pathlib import Path

import numpy as np
from directed_report import write
from obligation_trials import CAP, PRIORITY, PROOF, VERIFY, digest, receipt, validate

SEED, DRAWS, FEE = 869929, 10000, 0.2


def record(folder, plan, case, arm, evidence):
    r, events, solve, check = receipt(folder, plan, case, arm)

    def first(kind, **attrs):
        return next(
            (
                e
                for e in events
                if e["event"] == kind and all(e.get(k) == v for k, v in attrs.items())
            ),
            {},
        )

    proof = [p for p in events if p["event"] == "proof"]
    searches = [e for e in events if e["event"] == "search"]
    routes = [e for e in events if e["event"] == "route"]
    first_route = routes[0]
    initial = first("commit", snapshot=first_route["snapshot"])
    last = next(e for e in reversed(events) if e["event"] == "commit")

    repair = first("root_repair" if arm.startswith("slots") else "exchange", route=0)
    request = first("request", route=0)
    commit = first("commit", reason="request", request=0)
    access = first("access")
    post = first("commit", reason="post_request")
    if len(searches) != r["searches"] or len(searches) != 4:
        raise ValueError(f"searches {case}/{arm}")
    if post and (not access.get("eligible") or post["total"] > access["total"]):
        raise ValueError(f"unmatched intervention {case}/{arm}")
    priorities = [e["proof_priority"] for e in proof if e.get("proof_priority")]
    if bool(priorities) != (arm in PRIORITY) or any(
        p["mode"] != arm for p in priorities
    ):
        raise ValueError(f"priority mismatch {case}/{arm}")
    for p in events:
        if p["event"] not in ("proof", "proof_skip"):
            continue
        priority = p.get("proof_priority", {})
        costs = priority.get("obligation", {})
        evidence.append(
            {
                "case": case,
                "arm": arm,
                **{k: v for k, v in p.items() if not isinstance(v, (dict, list))},
                **{
                    f"obligation_{k}": v
                    for k, v in costs.items()
                    if not isinstance(v, (dict, list))
                },
                **{
                    f"priority_{k}": v
                    for k, v in priority.items()
                    if not isinstance(v, (dict, list))
                },
            }
        )
    curve = access.get("curve")
    quote = (curve[0] - curve[1]) if curve else None
    work = sum(p["work"] + p["guide_work"] for p in proof)
    verify = sum(p["verify_work"] for p in proof)
    total = r["best_checked"]["TOTAL"]
    lag = r["upper_bound"] - total
    return {
        "case": case,
        "family": case.split("-")[0],
        "arm": arm,
        "observation": r["observations_sha256"],
        "initial_source": initial["source_sha256"],
        "initial_tree": initial["witness_sha256"],
        "incumbent": first_route["incumbent"],
        "repair": repair.get("total"),
        "request": request.get("total"),
        "request_cut": request.get("cut"),
        "request_source": commit.get("source_sha256"),
        "request_tree": commit.get("witness_sha256"),
        "after_request": commit.get("total"),
        "access": int(bool(access)),
        "complete": int(access.get("complete", False)),
        "quote_gain": quote,
        "curve0": curve[0] if curve else None,
        "curve1": curve[1] if curve else None,
        "curve2": curve[2] if curve else None,
        "opportunity": int(bool(quote)),
        "eligible": int(access.get("eligible", False)),
        "accepted": int(post.get("accepted", False)),
        "realized_gain": access["incumbent"] - post["total"]
        if post.get("accepted")
        else 0,
        "search_start": searches[0]["start_total"],
        **{f"search_{i + 1}": s["total"] for i, s in enumerate(searches)},
        "searches": r["searches"],
        "search_ns": sum(s["elapsed_ns"] for s in searches),
        "total": total,
        "floor": r["lower_bound"],
        "upper": r["upper_bound"],
        "gap": r["gap"],
        "lag": lag,
        "lagged": int(lag > 0),
        "score_only": int(lag < 0),
        "literal": r["best_checked"]["literal_sha256"],
        "source": r["grammar"]["source_sha256"],
        "work": r["route_work"],
        "route_exhausted": int(r["route_work"] == CAP),
        "access_work": access.get("work", 0),
        "access_screen_work": access.get("screen_work", 0),
        "access_publish_work": access.get("publication_work", 0),
        "access_peak": access.get("peak_bytes", 0),
        "proof_work": work,
        "verify_work": verify,
        "proof_exhausted": int(work == PROOF),
        "verify_exhausted": int(verify == VERIFY),
        "proof_skips": r.get("proof_skips", 0),
        "attempts": len(proof),
        "verified": len(r["proofs"]),
        "skipped_production": sum(
            e.get("event") == "proof_skip" and e["stop"] == "proof_total_work"
            for e in events
        ),
        "skipped_verification": sum(
            e.get("event") == "proof_skip" and e["stop"] == "verify_total_work"
            for e in events
        ),
        "failed": len(proof) - len(r["proofs"]),
        "unverified_work": sum(
            p["work"] + p["guide_work"] for p in proof if not p["verified"]
        ),
        "post_proof_work": sum(
            p["work"] + p["guide_work"] for p in proof if p["reason"] == "post_request"
        ),
        "post_verify_work": sum(
            p["verify_work"] for p in proof if p["reason"] == "post_request"
        ),
        **{
            f"obligation_{k}": sum(p["obligation"][k] for p in priorities)
            for k in (
                "work",
                "probe_updates",
                "receipt_updates",
                "rounds",
                "ranked",
                "feedback",
                "moved",
                "competitive",
                "reordered",
            )
        },
        **{
            k: last.get(k, 0)
            for k in (
                "chart_work",
                "membership_work",
                "trace_work",
                "producer_work",
                "publication_work",
            )
        },
        "profile_work": r["profile_work"],
        "priority_work": sum(p["work"] for p in priorities),
        "nominated": sum(p["nominated"] for p in priorities),
        "priority_probes": sum(p["probe_cases"] for p in priorities),
        "priority_receipt_cases": sum(p["receipt_cases"] for p in priorities),
        "proof_floor_added": sum(p["lower_gain"] for p in proof),
        "wall_ns": r["wall_ns"],
        "solve_cpu": solve["cpu_s"],
        "replay_cpu": check["cpu_s"],
        "solve_rss": solve["rss_kib"],
        "replay_rss": check["rss_kib"],
    }


def totals(rows):
    out = {}
    for k in rows[0]:
        present = [r[k] for r in rows if r[k] is not None]
        if (
            not present
            or not isinstance(present[0], (int, float))
            or k == "request_cut"
        ):
            continue
        if k in ("quote_gain", "repair", "request", "after_request"):
            out[k + "_n"] = len(present)
        out[k] = max(present) if k.endswith(("_rss", "_peak")) else sum(present)
    out["priced"] = round(out["gap"] + FEE * out["work"] / 1e6, 6)
    return out


def attribution(a, b):
    if any(
        a[k] != b[k]
        for k in ("case", "observation", "initial_source", "initial_tree", "incumbent")
    ):
        raise ValueError(f"unmatched founder {a['case']}")
    d = {
        k: b[k] - a[k]
        for k in (
            "gap",
            "upper",
            "total",
            "lag",
            "work",
            "access_work",
            "proof_work",
            "verify_work",
            "post_proof_work",
            "post_verify_work",
            "verified",
            "proof_skips",
            "solve_cpu",
            "replay_cpu",
            "search_start",
            "search_1",
            "search_2",
            "search_3",
            "search_4",
        )
    }
    added = a["floor"] - b["floor"]
    if d["gap"] != d["total"] + d["lag"] + added:
        raise ValueError("unreconciled endpoint")
    return {
        "arm": a["arm"],
        "reference": b["arm"],
        "case": a["case"],
        "same_request_source": int(
            bool(a["request_source"]) and a["request_source"] == b["request_source"]
        ),
        "same_request_tree": int(
            bool(a["request_tree"]) and a["request_tree"] == b["request_tree"]
        ),
        "same_quote": int(
            a["quote_gain"] is not None and a["quote_gain"] == b["quote_gain"]
        ),
        "accepted": a["accepted"],
        "accepted_ref": b["accepted"],
        "realized_gain": a["realized_gain"],
        "floor_added": added,
        "literal_changed": int(a["literal"] != b["literal"]),
        "source_changed": int(a["source"] != b["source"]),
        **{k + "_saved": v for k, v in d.items()},
        "priced_saved": d["gap"] + FEE * d["work"] / 1e6,
    }


def contrast(diffs, draws):
    result = {
        k: round(sum(r[k] for r in diffs), 6)
        for k in diffs[0]
        if k not in ("case", "arm", "reference")
    }
    for label, key in (
        ("gap", "gap_saved"),
        ("total", "total_saved"),
        ("lag", "lag_saved"),
        ("floor", "floor_added"),
        ("priced", "priced_saved"),
    ):
        v = np.array([r[key] for r in diffs])
        lo, hi = np.quantile(v[draws].sum(axis=1), [0.025, 0.975])
        result[label + "_lo95"] = round(lo, 6)
        result[label + "_hi95"] = round(hi, 6)
        if label not in ("gap", "total"):
            continue
        result.update(
            {
                label + "_wins": sum(v > 0),
                label + "_ties": sum(v == 0),
                label + "_losses": sum(v < 0),
                label + "_gains": v[v > 0].sum(),
                label + "_loss": -v[v < 0].sum(),
                label + "_best": v.max(),
                label + "_worst": v.min(),
                label + "_loo_min": v.sum() - v.max(),
                label + "_loo_max": v.sum() - v.min(),
                label + "_best_case": diffs[v.argmax()]["case"] if v.max() > 0 else "",
                label + "_worst_case": diffs[v.argmin()]["case"] if v.min() < 0 else "",
            }
        )
    return result


def compare(data, cases, out):
    groups = sorted({c.split("-")[0] for c in cases})
    summary, contrasts, paired = [], [], []
    rng = np.random.default_rng(SEED)
    for family in ["all", *groups]:
        ids = [
            i
            for i, c in enumerate(cases)
            if family == "all" or c.startswith(family + "-")
        ]
        strata = [
            [j for j, i in enumerate(ids) if cases[i].startswith(g + "-")]
            for g in groups
        ]
        draws = np.hstack([rng.choice(s, size=(DRAWS, len(s))) for s in strata if s])
        sub = {a: [rows[i] for i in ids] for a, rows in data.items()}
        for arm, rows in sub.items():
            summary.append(
                {"family": family, "arm": arm, "n": len(rows), **totals(rows)}
            )
        for ref, arm in combinations(sub, 2):
            diffs = [attribution(a, b) for a, b in zip(sub[arm], sub[ref], strict=True)]
            if family == "all":
                paired.extend(diffs)
            contrasts.append(
                {
                    "family": family,
                    "arm": arm,
                    "reference": ref,
                    "n": len(ids),
                    **contrast(diffs, draws),
                }
            )
    write(out / "totals.tsv", summary)
    write(out / "contrasts.tsv", contrasts)
    write(out / "attribution.tsv", paired)


def split_effects(data):
    """Fixed-path differences decompose exposure and permission to intervene."""
    for producer in ("slots", "exchange"):
        refs, obs, treat = (data[producer + tag] for tag in ("", "-observe", "-single"))
        for base, probe, repair in zip(refs, obs, treat, strict=True):
            row = {
                "case": base["case"],
                "producer": producer,
                "same_request": int(
                    bool(base["request_source"])
                    and base["request_source"]
                    == probe["request_source"]
                    == repair["request_source"]
                    and base["request_tree"]
                    == probe["request_tree"]
                    == repair["request_tree"]
                ),
                "complete": probe["complete"] * repair["complete"],
                "same_curve": int(
                    probe["complete"]
                    and repair["complete"]
                    and all(
                        probe[k] == repair[k] for k in ("curve0", "curve1", "curve2")
                    )
                ),
                "quote_gain": probe["quote_gain"],
                "accepted": repair["accepted"],
                "realized_gain": repair["realized_gain"],
            }
            for k in (
                "gap",
                "total",
                "lag",
                "work",
                "access_work",
                "proof_work",
                "verify_work",
                "search_start",
                "search_1",
            ):
                row["monitor_" + k] = base[k] - probe[k]
                row["repair_" + k] = probe[k] - repair[k]
                row["combined_" + k] = base[k] - repair[k]
            yield row


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    parser.add_argument("out", type=Path)
    args = parser.parse_args()
    folder = args.folder.resolve()
    out = args.out.resolve()
    plan = validate(folder)
    evidence = []
    cases = plan["cases"]
    data = {
        a: [record(folder, plan, c, a, evidence) for c in cases] for a in plan["arms"]
    }
    rows = [r for group in data.values() for r in group]
    if len({r["observation"] for r in rows}) != len(cases):
        raise ValueError("unmatched or duplicate observations")
    out.mkdir(parents=True, exist_ok=True)
    compare(data, cases, out)
    write(out / "runs.tsv", rows)
    write(out / "proof.tsv", evidence)
    write(out / "effects.tsv", split_effects(data))
    audit = {
        "arms": plan["arms"],
        "cases": len(cases),
        "runs": len(rows),
        "seed": SEED,
        "draws": DRAWS,
        "fee": FEE,
        "plan": digest(folder / "PLAN.json"),
        "driver": digest(Path(__file__)),
        **{
            k: sum(r[k] for r in rows)
            for k in (
                "verified",
                "failed",
                "attempts",
                "proof_skips",
                "access",
                "accepted",
                "lagged",
                "searches",
            )
        },
    }
    (out / "audit.json").write_text(json.dumps(audit, indent=2) + "\n")
    print(json.dumps(audit))


if __name__ == "__main__":
    main()
