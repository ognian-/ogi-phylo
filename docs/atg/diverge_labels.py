"""E4 labels from independent graded, replayed native four-job branches.

Train reads only E0 and E3. Test requires a prediction seal and external grading
of all 2,880 new branches. No labels are needed by diverge_labels_prefix.
"""

import argparse
import json
from pathlib import Path

import geo_work as g
from flow_lineage import topology

PRIOR = (
    (7719303, "atg-geometry.ymScrxGV", 60, "old"),
    (7719304, "atg-flow.32u9r9gL", 120, "fresh"),
)
FRESH = 7719306
ACTIONS = g.ACTION[3:] + g.ACTION[1:3] + ["hold"]
SCORES = ("action", "arrival", "search1", "search2", "search3", "search4", "literal")
BILLS = (
    "work",
    "upper",
    "floor",
    "ua",
    "prefix",
    "donors",
    "proof_work",
    "verify_work",
    "chart_work",
    "membership_work",
    "producer_work",
    "profile_work",
)


def pins(base, n):
    folder = base / "actions/held"
    doc = g.read(folder / "SUMMARY.json")
    g.require(
        doc["rows"] == n * 12 and doc["founders"] == n and doc["errors"] == 0,
        "partial grade",
    )
    g.require(
        doc["plan"] == g.digest(folder / "PLAN.json")
        and doc["table"] == g.digest(folder.with_suffix(".tsv")),
        "grade digests",
    )
    g.require(
        doc["choices"]
        == g.digest(base / "predict/choices.tsv")
        == g.read(base / "predict/freeze.json")["choices_sha256"],
        "forecast seal",
    )
    g.require(doc["search"] == g.digest(base / "actions/search.tsv"), "search digest")
    return doc


def old_commits(folder, doc):
    spec = g.read(folder / "audit.json")
    path = folder / "commits.tsv"
    g.require(
        spec["pins"] == doc and spec["tables"]["commits"] == g.digest(path),
        "lineage pins",
    )
    return {
        (r["case"], r["candidate_id"], r["stage"]): r
        for r in g.tsv(path)
        if r["stage"] in ("action", "arrival", "prefix")
    }


def fresh_commits(base, r, cache):
    case, a = r["case"], r["candidate_id"]
    folder = base / "actions/held/runs" / case / a
    g.event_ladder(folder, r, 4)
    run = folder / "run"
    rows = [
        json.loads(line) for line in (run / "LEDGER.jsonl").read_text().splitlines()
    ]
    steps = [e for e in rows if e["event"] == "commit" and e["reason"] != "search"]
    g.require(len(steps) == 5 + int(r["donors"]), "commit count")
    result = {}
    for i, stage in ((3, "prefix"), (-2, "action"), (-1, "arrival")):
        e = steps[i]
        p = run / e["snapshot"] / "witness.pb"
        digest = g.digest(p)
        g.require(digest == e["witness_sha256"], "native witness")
        if digest not in cache:
            cache[digest] = topology(p.read_bytes())[1]
        result[case, a, stage] = {
            "literal": e["total"],
            "topology": cache[digest],
            "witness": digest,
            "source": e["source_sha256"],
        }
    return result


def cohort(base, seed, n, lineage=None):
    doc = pins(base, n)
    historical = old_commits(lineage, doc) if lineage else None
    data = g.tsv(base / "actions/held.tsv")
    search = {
        (r["case"], r["candidate_id"]): r for r in g.tsv(base / "actions/search.tsv")
    }
    by = {(r["case"], r["candidate_id"]): r for r in data}
    g.require(len(data) == len(by) == n * 12 and set(by) == set(search), "branch keys")
    result = []
    for i in range(n):
        case = f"test-{i:03}"
        cache = {}
        prefix = None
        for a in ACTIONS:
            r = by[case, a]
            g.require(
                int(r["ok"]) == 1
                and int(r["jobs"]) == 4
                and r["literal"] == r["search4"]
                and int(r["floor"]) <= int(r["upper"]) <= int(r["literal"]),
                "grade endpoints",
            )
            lookup = historical or fresh_commits(base, r, cache)
            path = {}
            for t in ("prefix", "action", "arrival"):
                step = lookup[case, a, "prefix" if t == "action" and a == "hold" else t]
                g.require(int(step["literal"]) == int(r[t]), "checkpoint")
                path[t] = step
            if prefix is None:
                prefix = path["prefix"]["witness"]
            g.require(prefix == path["prefix"]["witness"], "matched prefix")
            result.append(
                {
                    "uid": f"{seed}/{case}",
                    "candidate_id": a,
                    **{k: int(r[k]) for k in (*SCORES, *BILLS)},
                    "topology": path["arrival"]["topology"],
                    "action_topology": path["action"]["topology"],
                    "prefix_topology": path["prefix"]["topology"],
                    "arrival_witness": path["arrival"]["witness"],
                    "action_witness": path["action"]["witness"],
                    "search_work": int(search[case, a]["search_work"]),
                    "search_session": int(search[case, a]["search_session"]),
                }
            )
    return result, doc


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("split", choices=["train", "test"])
    parser.add_argument("--check", action="store_true")
    a = parser.parse_args()
    base = a.archive.resolve()
    rows = []
    sources = {}
    if a.split == "train":
        for seed, key, n, sub in PRIOR:
            folder = base.parent / PRIOR[1][1] / "lineage" / sub
            data, sources[str(seed)] = cohort(
                base.parent / key / "fresh", seed, n, folder
            )
            rows.extend(data)
    else:
        rows, sources[str(FRESH)] = cohort(base / "fresh", FRESH, 240)
    out = base / "labels"
    if not a.check:
        out.mkdir(exist_ok=True)
    file = out / (a.split + ".tsv")
    g.store(file, g.table(rows), a.check)
    manifest = {"tables": sources, "sha256": g.digest(file), "rows": len(rows)}
    g.store(file.with_suffix(".json"), g.encode(manifest), a.check)
    print(file, len(rows), manifest["sha256"])


if __name__ == "__main__":
    main()
