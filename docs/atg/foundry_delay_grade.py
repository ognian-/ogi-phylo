"""Reconcile the delayed receipts, including shared sunk cost and donor byte identity."""

import argparse
from collections import defaultdict
from pathlib import Path

import numpy as np

from construct_panel_donors import seal
from directed_oracle import native, parse_tree
from foundry_panel_audit import segment
from foundry_panel_grade import CAPS, SEED, WORK, grade
from frontier_actions import digest, ledger, require, table
from reach_panel_runs import pin
from survive_predict import read_rows


def clades(path):
    graph = native(path)
    _, children, root, _, _ = parse_tree(graph, literal=True)
    found = set()

    def descend(i):
        if not children[i]:
            return frozenset([graph.names[i]])
        taxa = frozenset().union(*(descend(j) for j in children[i]))
        found.add(taxa)
        return taxa

    descend(children[root][0])
    return found


def controls(root):
    by_arm = {(r["case"], r["arm"]): r for r in read_rows(root / "results.tsv")}
    calls = {
        r["case"]: r
        for r in read_rows(root / "controls-calls.tsv")
        if r["arm"] == "path-first" and r["stage"] == "0"
    }
    return by_arm, calls


def grade_one(q, s, original, first, paid):
    case = s["case"]
    baseline = original[case, "compensation"]
    paths = original[case, "path-first"]
    graph = native(Path(s["source"]))
    named, *_ = parse_tree(graph, literal=True)
    basis = graph.reference, named
    cp = {}
    jobs = {}
    segments = []
    previous = Path(s["snapshot"])
    for name, r in zip(("step0", "step2", "tail4"), [first, *paid], strict=True):
        folder = Path(r["folder"])
        require(
            digest(folder / "run/LEDGER.jsonl") == r["ledger"]
            and digest(folder / "check.stdout") == r["receipt"],
            "wrong receipt",
        )
        row, states, steps, previous = segment(folder, s, previous, basis)
        require(
            int(r["cap"]) == 5000000
            and r["after"] == "0"
            and row["work"] == sum(row[k] for k in WORK),
            "price disagreement",
        )
        cp[r["folder"]] = states
        jobs[r["folder"]] = steps
        segments.append({**r, **row, "segment": name})
    result = grade(s, "delay", "delay", float(baseline["menu_cpu"]), segments, cp, jobs)
    require(
        result["score2"] == int(paths["score2"]) == segments[1]["before"]
        and segments[1]["parent"] == baseline["nomination"],
        "different timing input",
    )
    delayed = Path(paid[0]["folder"]) / "run"
    early = q / "panel/branches" / case / baseline["actual"] / "step0/run"
    reference = q / "panel/branches" / case / "path-first"
    union = set()
    for i in range(2):
        label = f"donor-{i:06}.pb"
        require(digest(delayed / label) == digest(early / label), "foreign donor")
        union.update(clades(delayed / label))
    events = [e for e in ledger(delayed) if e["event"] == "commit"]
    offers = [e for e in events if e["reason"] == "donor"]
    require(len(offers) == 2, "missing delivery")
    novel = union - clades(Path(first["folder"]) / "run/search-000000/witness.pb")
    result.update(
        {
            "delivered": len(offers),
            "accepted": sum(e["accepted"] for e in offers),
            "novel": len(novel),
            "new_edges": offers[-1]["edges"] - events[0]["edges"],
            "changed_witness": int(
                offers[-1]["witness_sha256"] != events[0]["witness_sha256"]
            ),
            "first_admission": offers[0]["total"],
            "both_admission": offers[1]["total"],
            "strict": int(result["admission_gain"] > 0),
            "new_proofs": sum(r["proofs"] for r in segments[1:]),
            "without_proof": sum(not r["proofs"] for r in segments[1:]),
        }
    )
    for n, stage, snap in (
        (4, "step2", "search-000000"),
        (6, "tail4", "search-000000"),
        (8, "tail4", "search-000001"),
    ):
        path = Path(stage) / "run" / snap / "witness.pb"
        donor = clades(delayed.parent.parent / path)
        control = clades(reference / path)
        result[f"used{n}"] = len(novel & donor)
        result[f"exclusive{n}"] = len((novel & donor) - control)
        result[f"changed{n}"] = int(donor != control)
    for name, other in (("now", baseline), ("none", paths)):
        for field in (
            "score2",
            "score4",
            "score6",
            "score",
            "lower_gain",
            "work",
            "verify_work",
            "producer_work",
            *(f"{label}{cap}" for cap in CAPS for label in ("score", "funded", "full")),
        ):
            result[name + "_" + field] = int(other[field]) - result[field]
    return result, segments, cp, jobs


def main(q, check):
    root = q / "delay"
    base = q / "panel"
    pin(root / "start.json")
    original, first = controls(base)
    calls = defaultdict(list)
    for r in read_rows(root / "calls.tsv"):
        calls[r["case"]].append(r)
    out = []
    segments = []
    checkpoints = []
    jobs = []
    for spec in read_rows(base / "roster.tsv"):
        case = spec["case"]
        result, purchases, states, steps = grade_one(
            q, spec, original, first[case], calls[case]
        )
        out.append(result)
        for seg in purchases:
            segments.append(seg)
            index = {"case": case, "segment": seg["segment"]}
            checkpoints.extend({**index, **r} for r in states[seg["folder"]])
            jobs.extend({**index, **r} for r in steps[seg["folder"]])
    require(
        len(out) == 64 and len(jobs) == 512 and len(segments) == 192,
        "incomplete delay trial",
    )
    summary = []
    indices = np.random.default_rng(SEED).integers(64, size=(5000, 64))
    for k in out[0]:
        if not k.startswith(("now_", "none_")):
            continue
        vector = np.array([r[k] for r in out])
        lo, hi = np.percentile(vector[indices].sum(axis=1), [2.5, 97.5])
        summary.append(
            {
                "comparison": k,
                "sum": int(vector.sum()),
                "positive": int(sum(vector > 0)),
                "zero": int(sum(vector == 0)),
                "negative": int(sum(vector < 0)),
                "low": float(lo),
                "high": float(hi),
            }
        )
    files = [root / "calls.tsv", root / "start.json", Path(__file__)]
    for name, records in (
        ("results", out),
        ("segments", segments),
        ("checkpoints", checkpoints),
        ("jobs", jobs),
        ("summary", summary),
    ):
        path = root / (name + ".tsv")
        table(path, records, check=check or path.exists())
        files.append(path)
    seal(root / "audit.json", files, check)
    print(len(checkpoints), digest(root / "audit.json"))


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("q", type=Path)
    p.add_argument("--check", action="store_true")
    a = p.parse_args()
    main(a.q.resolve(), a.check)
