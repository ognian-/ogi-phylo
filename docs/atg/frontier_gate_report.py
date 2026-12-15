"""Audit the post-request gate and compare its decisions with the always arm.

Run python3 -B docs/atg/frontier_gate_report.py FOLDER after frontier_gate.py.
Positive savings favor the first arm. The fresh sample is primary and the old
sample is a separate diagnostic. Bootstrap draws preserve family counts and
pair all policies for the same founder. Recall conditions on a completed
always quote on the same committed source and literal. A missing opportunity
label is unknown, never a negative. Gate and quote costs count once inside
the route budget. Gate totals include the nested novelty capture in exchange.
Net route spend can include later work enabled by a skip. The optional priced
diagnostic weights a million units of route work as one fifth of a gap point.
"""

import argparse
import csv
import json
from collections import Counter, defaultdict
from functools import cache
from itertools import combinations
from pathlib import Path

import numpy as np
from directed_report import write
from expand_generated import native
from frontier_gate import CAP, DRAWS, PPM, SEED, digest, freeze, read, receipt


def grammar(paths):
    """Direct set of named productions and physically installed pairs."""
    productions, installed = set(), set()

    def add(path):
        graph = native(path)
        children = defaultdict(list)
        roots = set(graph.names)
        for parent, _, child, _ in graph.edges:
            children[parent].append(child)
            roots.discard(child)
        (root,) = roots

        @cache
        def visit(v):
            if not children[v]:
                return frozenset([graph.names[v]]), None
            below = [visit(c) for c in children[v]]
            rule = frozenset(cover for cover, _ in below)
            if v != root:
                productions.add(rule)
                installed.update((rule, p) for _, p in below if p is not None)
            return frozenset.union(*rule), rule

        names, _ = visit(root)
        visit.cache_clear()
        return names

    (names,) = {add(path) for path in paths}
    return productions, installed, names


def verify_gate(path, gate, profiles, exchange, request):
    """Rebuild the Cartesian set of contact pairs and the literal site scores."""
    if not gate.get("complete"):
        return 0
    files = {
        i: path / Path(e["file"]).relative_to(Path(profiles[0]["file"]).parent)
        for i, e in profiles.items()
    }
    inputs = [
        files[exchange["candidate"]],
        path / exchange["snapshot"] / "source.pb",
        files[1],
        files[2],
    ]
    old, _, names = grammar(inputs)
    current, installed, new_names = grammar([path / gate["snapshot"] / "source.pb"])
    added = current - old
    rules = current | old
    covers = {p: frozenset.union(*p) for p in rules}
    pairs = {
        (p, q)
        for p in rules
        for q in rules
        if (p in added or q in added) and covers[q] in p
    }
    if (
        not exchange["novelty_valid"]
        or names != new_names
        or gate["novel"] != bool(added)
        or gate["new_rules"] != len(added)
        or gate["new_roots"] != sum(covers[p] == names for p in added)
        or gate["opportunities"] != len(pairs - installed)
        or gate["prior_candidate"] != request["candidate"]
    ):
        raise ValueError(f"unmatched named grammar at {path}")
    if gate["mode"] == "transfer":

        def sites(i):
            tree = native(files[i])
            counts = Counter(j for _, _, _, edits in tree.edges for j, _ in edits)
            if (
                sum(counts.values()) != profiles[i]["total"]
                or len(tree.reference) != gate["profile_work"]
            ):
                raise ValueError(f"unmatched tree profile at {path}")
            return counts

        before, after = sites(gate["prior_candidate"]), sites(gate["candidate"])
        if gate["lost"] != sum((after - before).values()) or gate["gained"] != sum(
            (before - after).values()
        ):
            raise ValueError(f"unmatched transfer at {path}")
    return 1


def collect(folder, plan, case, arm, cohort):
    r, events, solve, replay = receipt(folder, plan, case, arm)

    def first(kind, **fields):
        return next(
            (
                e
                for e in events
                if e["event"] == kind and all(e.get(k) == v for k, v in fields.items())
            ),
            {},
        )

    initial = first("commit", snapshot=first("route")["snapshot"])
    req = first("request", route=0)
    installed = first("commit", reason="request", request=0)
    call = first("access")
    post = first("commit", reason="post_request")
    gate = first("access_gate")
    checked = verify_gate(
        folder / "runs" / case / arm,
        gate,
        {e["index"]: e for e in events if e["event"] == "profile"},
        first("exchange"),
        req,
    )
    prior = None
    if cohort == "prior" and arm in ("exchange", "always"):
        old_arm = "exchange-single-reserve" if arm == "always" else "exchange-reserve"
        old = read(
            Path(plan["prior"]) / "reserve/runs" / case / old_arm / "RESULT.json"
        )
        prior = int(
            all(
                old[k] == r[k]
                for k in ("lower_bound", "upper_bound", "gap", "observations_sha256")
            )
            and all(
                old["best_checked"][k] == r["best_checked"][k]
                for k in ("TOTAL", "actual_UA", "literal_sha256")
            )
        )
    searches = [e for e in events if e["event"] == "search"]
    if (
        bool(post) != bool(call.get("eligible"))
        or post
        and post["total"] > call["total"]
    ):
        raise ValueError(f"unmatched admission {case}/{arm}")
    capture = r.get("novelty_work", 0)
    gate_cost = gate.get("work", 0) + capture
    quote_cost = call.get("work", 0)
    return {
        "cohort": cohort,
        "case": case,
        "family": case.split("-")[0],
        "arm": arm,
        "matches_archived_endpoint": prior,
        "founder_topologies": ",".join(
            sorted(first("profile", index=i)["topology_sha256"] for i in range(3))
        ),
        "observation": r["observations_sha256"],
        "initial_source": initial["source_sha256"],
        "initial_tree": initial["witness_sha256"],
        "incumbent": first("route")["incumbent"],
        "request": req.get("total"),
        "request_cut": req.get("cut"),
        "request_source": installed.get("source_sha256"),
        "request_tree": installed.get("witness_sha256"),
        "request_verified": int(req.get("verified", False)),
        "committed": int(installed.get("accepted", False)),
        "called": int(bool(call)),
        "complete": int(call.get("complete", False)),
        "eligible": int(call.get("eligible", False)),
        "accepted": int(post.get("accepted", False)),
        "curve": call.get("curve"),
        "quote": call.get("total"),
        "gate": int(bool(gate)),
        "realized_gain": call["incumbent"] - post["total"]
        if post.get("accepted")
        else 0,
        "access_work": quote_cost,
        "gate_work": gate_cost,
        "capture_work": capture,
        "test_work": gate.get("work", 0),
        "gate_complete": int(gate.get("complete", False)),
        "gate_checked": checked,
        "novel": int(gate.get("novel", False)),
        "bought": int(gate.get("buy", False)),
        "explored": int(gate.get("explore", False)),
        "combined_work": quote_cost + gate_cost,
        "work": r["route_work"],
        "capped": int(r["route_work"] == CAP),
        "proof_work": r["fresh_proof_work"],
        "verify_work": r["fresh_verify_work"],
        "deferred": r["proof_deferrals"],
        "proofs": len(r["proofs"]),
        "failed": r["attempts"] - len(r["proofs"]),
        "proof_skips": r["proof_skips"],
        "search_start": searches[0]["start_total"],
        "search_1": searches[0]["total"],
        "searches": len(searches),
        "total": r["best_checked"]["TOTAL"],
        "upper": r["upper_bound"],
        "floor": r["lower_bound"],
        "gap": r["gap"],
        "lag": r["upper_bound"] - r["best_checked"]["TOTAL"],
        "source": r["grammar"]["source_sha256"],
        "literal": r["best_checked"]["literal_sha256"],
        "solve_cpu": solve["cpu_s"],
        "replay_cpu": replay["cpu_s"],
        "wall_ns": r["wall_ns"],
        "peak_rss": solve["rss_kib"],
        **{
            f"decision_{k}": v
            for k, v in gate.items()
            if isinstance(v, (str, int, bool))
        },
    }


def label(row, control):
    if any(
        row[k] != control[k]
        for k in ("case", "observation", "initial_source", "initial_tree", "incumbent")
    ):
        raise ValueError("unmatched initial founder")
    matched = bool(
        row["committed"]
        and control["committed"]
        and all(
            row[k] == control[k]
            for k in ("request_tree", "request_source", "request_cut", "request")
        )
    )
    known = matched and bool(control["complete"])
    target = known and bool(control["eligible"])
    if (
        known
        and row["complete"]
        and (row["curve"], row["quote"]) != (control["curve"], control["quote"])
    ):
        raise ValueError(f"inconsistent price {row['case']}/{row['arm']}")
    return {
        "matched": int(matched),
        "known": int(known),
        "unknown": int(not known),
        "targets": int(target),
        "hits": int(target and row["eligible"]),
        "misses": int(target and not row["eligible"]),
        "missed_gain": control["realized_gain"]
        if target and not row["eligible"]
        else 0,
        "declined_positive": int(target and not row["called"]),
        "declined_negative": int(known and not target and not row["called"]),
        "quoted_negative": int(known and not target and row["called"]),
        "extra_gap_vs_always": row["gap"] - control["gap"],
        "extra_total_vs_always": row["total"] - control["total"],
        "gross_saved": control["access_work"] - row["access_work"],
        "pricing_saved": control["combined_work"] - row["combined_work"],
        "route_saved": control["work"] - row["work"],
    }


def totals(rows):
    out = {}
    for k in rows[0]:
        if k.startswith("decision_") or k in (
            "request_cut",
            "request",
            "quote",
            "peak_rss",
        ):
            continue
        if all(isinstance(r[k], (int, float)) for r in rows):
            out[k] = sum(r[k] for r in rows)
    out["peak_rss"] = max(r["peak_rss"] for r in rows)
    out["recall"] = out["hits"] / out["targets"] if out["targets"] else None
    out["priced"] = round(out["gap"] + 0.2 * out["work"] / 1e6, 6)
    return out


def contrast(a, b, draws):
    res = {}
    delta = {
        k: np.array([y[k] - x[k] for x, y in zip(a, b, strict=True)])
        for k in (
            "total",
            "gap",
            "lag",
            "upper",
            "floor",
            "gate_work",
            "access_work",
            "combined_work",
            "work",
            "proof_work",
            "verify_work",
            "solve_cpu",
            "replay_cpu",
            "search_start",
            "search_1",
        )
    }
    delta["priced"] = delta["gap"] + 0.2 * delta["work"] / 1e6
    for key, v in delta.items():
        if key == "floor":
            res["floor_added"] = -v.sum()
            continue
        res[key + "_saved"] = round(v.sum(), 6)
        if key in ("gap", "total", "combined_work", "work", "priced"):
            lo, hi = np.quantile(v[draws].sum(axis=1), [0.025, 0.975])
            res[key + "_lo95"] = round(lo, 6)
            res[key + "_hi95"] = round(hi, 6)
        if key in ("gap", "total"):
            res[key + "_wins"] = sum(v > 0)
            res[key + "_ties"] = sum(v == 0)
            res[key + "_losses"] = sum(v < 0)
            res[key + "_loo_min"] = v.sum() - v.max()
            res[key + "_loo_max"] = v.sum() - v.min()
    for k in ("source", "literal", "accepted", "floor"):
        res["changed_" + k] = sum(x[k] != y[k] for x, y in zip(a, b, strict=True))
    return res


def summarize(data, cohort, summary, contrasts):
    ref = data["always"]
    families = sorted({r["family"] for r in ref})
    rng = np.random.default_rng(SEED)
    for family in ["all", *families]:
        ids = [i for i, r in enumerate(ref) if family in ("all", r["family"])]
        rows = {a: [values[i] for i in ids] for a, values in data.items()}
        groups = [
            [i for i, r in enumerate(rows["always"]) if r["family"] == f]
            for f in families
        ]
        draws = np.hstack([rng.choice(g, size=(DRAWS, len(g))) for g in groups if g])
        for a, values in rows.items():
            summary.append(
                {
                    "cohort": cohort,
                    "family": family,
                    "arm": a,
                    "n": len(ids),
                    **totals(values),
                }
            )
        for b, a in combinations(rows, 2):
            contrasts.append(
                {
                    "cohort": cohort,
                    "family": family,
                    "arm": a,
                    "reference": b,
                    "n": len(ids),
                    **contrast(rows[a], rows[b], draws),
                }
            )


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    folder = parser.parse_args().folder.resolve()
    plan = read(folder / "PLAN.json")
    freeze(
        folder,
        Path(plan["prior"]),
        Path(plan["tools"]["exe"]).parents[1],
        plan["pilot"],
    )
    rows, summary, contrasts = [], [], []
    for key, cohort in (("fresh", "fresh"), ("prior_cases", "prior")):
        if not plan[key]:
            continue
        data = {
            a: [collect(folder, plan, c, a, cohort) for c in plan[key]]
            for a in plan["options"]
        }
        if "transfer" in data:
            for base, sample in zip(
                data["transfer"], data["transfer-explore"], strict=True
            ):
                if not base["gate"] or not sample["gate"]:
                    continue
                if any(
                    base[k] != sample[k]
                    for k in (
                        "request_source",
                        "request_tree",
                        "decision_draw",
                        "gate_complete",
                        "novel",
                    )
                ):
                    raise ValueError(f"unmatched transfer decision {base['case']}")
                if (
                    not base["gate_complete"]
                    or base["test_work"] == base["decision_allowance"]
                ):
                    continue
                sampled = not base["bought"] and sample["decision_draw"] < PPM
                if sample["explored"] != sampled or sample["bought"] != (
                    base["bought"] or sampled
                ):
                    raise ValueError(f"unmatched exploration {base['case']}")
        for values in data.values():
            for r, control in zip(values, data["always"], strict=True):
                r.update(label(r, control))
                rows.append(r)
        summarize(data, cohort, summary, contrasts)
    if len({r["observation"] for r in rows}) != len(plan["cases"]):
        raise ValueError("duplicate observation or unmatched controls")
    write(folder / "runs.tsv", rows)
    write(folder / "totals.tsv", summary)
    write(folder / "contrasts.tsv", contrasts)
    gated = [r for r in rows if r["arm"] in ("transfer-explore", "transfer", "novelty")]
    if gated:
        write(folder / "gates.tsv", gated)
        with (folder / "misses.tsv").open("w") as stream:
            out = csv.DictWriter(
                stream,
                fieldnames=list(dict.fromkeys(k for r in gated for k in r)),
                delimiter="\t",
                lineterminator="\n",
            )
            out.writeheader()
            out.writerows(r for r in gated if r["misses"] or r["unknown"])
    audit = {
        "plan": digest(folder / "PLAN.json"),
        "driver": digest(Path(__file__)),
        "runs": len(rows),
        "founders": len(plan["cases"]),
        "distinct_topology_triples": len({r["founder_topologies"] for r in rows}),
        "historical_endpoints": sum(
            r["matches_archived_endpoint"] is not None for r in rows
        ),
        "historical_matches": sum(r["matches_archived_endpoint"] or 0 for r in rows),
        **{
            k: sum(r[k] for r in rows)
            for k in (
                "searches",
                "proofs",
                "failed",
                "proof_skips",
                "called",
                "gate",
                "gate_checked",
            )
        },
    }
    (folder / "audit.json").write_text(json.dumps(audit, indent=2) + "\n")
    print(json.dumps(audit))


if __name__ == "__main__":
    main()
