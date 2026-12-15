"""E3. Check how often structural replay obligations vary at fixed topology.
Observe native claims only. Never rewrite a signed or replayed receipt.
"""

import argparse
from collections import defaultdict
from pathlib import Path

import geo_work as g
from flow_lineage import OLD


def audit(base, folder, check):
    pins = g.read(folder / "audit.json")["tables"]

    def read(name):
        p = folder / f"{name}.tsv"
        g.require(g.digest(p) == pins[name], "lineage digest")
        return g.tsv(p)

    by = {(r["case"], r["candidate_id"], r["snapshot"]): r for r in read("commits")}
    path = base / "actions/held/runs"
    seen = defaultdict(list)
    rows = []
    for e in read("events"):
        if e["event"] != "proof":
            continue
        k = e["case"], e["candidate_id"], e["owner"]
        c = by[k]
        fn = path / k[0] / k[1] / "run" / e["receipt"]
        with (fn / "proof.txt").open() as stream:
            fields = stream.readline().split()
            raw = dict(w.split("=", 1) for w in fields if "=" in w)
        checked = dict(
            w.split("=", 1)
            for w in (fn / "verify.stdout").read_text().split()
            if "=" in w
        )
        g.require(
            checked["status"] == "verified" and e["verified"] == "True",
            "unverified proof",
        )
        g.require(
            all(
                raw[t] == checked[t]
                for t in ("lower_bound", "upper_bound", "proof_version")
            ),
            "bounds drift",
        )
        g.require(
            int(raw["work"]) + int(checked["work"]) == int(e["delta"]), "proof meter"
        )
        binding = int(raw["structural_binding_complete"])
        allocation = int(raw["structural_allocation_available"])
        intrinsic = int(raw["structural_intrinsic"])
        wanted = int(raw["structural_lower"])
        flag = int(wanted > intrinsic or binding or allocation)
        r = {
            "case": k[0],
            "candidate_id": k[1],
            "stage": c["stage"],
            "receipt": e["receipt"],
            "topology": c["topology"],
            "owner": k[2],
            "lower": int(raw["lower_bound"]),
            "upper": int(raw["upper_bound"]),
            "phase": raw["lower_phase"],
            "binding": binding,
            "allocation": allocation,
            "intrinsic": intrinsic,
            "structural": wanted,
            "surplus": flag,
            "production": int(raw["work"]),
            "verification": int(checked["work"]),
        }
        seen[k[0], c["stage"], c["topology"]].append(r)
        rows.append(r)
    grouped = []
    for (case, t, key), v in seen.items():
        if len(v) < 2:
            continue
        grouped.append(
            {
                "case": case,
                "stage": t,
                "topology": key,
                "size": len(v),
                **{
                    k + "_span": max(r[k] for r in v) - min(r[k] for r in v)
                    for k in (
                        "lower",
                        "upper",
                        "surplus",
                        "structural",
                        "production",
                        "verification",
                    )
                },
            }
        )
    g.store(folder / "receipts.tsv", g.table(rows), check)
    g.store(folder / "receipt_groups.tsv", g.table(grouped), check)
    print(
        "receipts",
        len(rows),
        "cheap",
        sum(r["phase"] == "cheap" for r in rows),
        "trigger",
        sum(r["surplus"] for r in rows),
        "groups",
        len(grouped),
        "differ",
        sum(r["surplus_span"] != 0 for r in grouped),
        "bracket changes",
        sum(bool(r["lower_span"] or r["upper_span"]) for r in grouped),
    )
    for flag in (0, 1):
        values = [r["verification"] for r in rows if r["surplus"] == flag]
        if values:
            print(
                "surplus",
                flag,
                len(values),
                sum(values),
                sorted(values)[len(values) // 2],
            )


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("epoch", choices=["old", "fresh"])
    parser.add_argument("--check", action="store_true")
    a = parser.parse_args()
    audit(
        OLD if a.epoch == "old" else a.archive / "fresh",
        a.archive / "lineage" / a.epoch,
        a.check,
    )
