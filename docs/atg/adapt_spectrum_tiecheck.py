"""Post-lock audit of the replacement rule against the fresh pure witnesses."""

import argparse
import json
from pathlib import Path

import numpy as np

import adapt_spectrum_grade as grade
import adapt_spectrum_menu as menu
import adapt_spectrum_ties as ties
import geo_panel as ep
import survive_predict as sp
from directed_geometry import check
from diverge_labels_prefix import named_topology
from flow_lineage import topology
from response_intervene_grade import decode_scenario


def audit(q, verify):
    _, proxy = grade.load(q)
    base = q / "fresh/physical"
    branch = q / "schedule/oracle/actions/held/runs"
    rows = []
    differences = []
    actual = []
    wits = []
    for i, raw in enumerate((base / "test.jsonl").read_bytes().splitlines()):
        rec = ep.capture((base, menu.SEED, json.loads(raw)))
        case = rec["row"]["case"]
        w, c, p = ties.preview(rec)
        check(np.array_equal(w, proxy["weights"][i]), "weight change")
        suffix = (base / "inputs" / case / "4.pb").read_bytes()
        ids = decode_scenario(rec, suffix, False)
        ix = ids[0]
        check((c[ids] == c[ix]).all(), "duplicate donors")
        for j, k in zip(*np.where(c != proxy["codes"][i]), strict=True):
            differences.append(
                {
                    "case": case,
                    "donor": j,
                    "candidate_id": sp.ALL[k],
                    "old": proxy["codes"][i, j, k],
                    "new": c[j, k],
                    "observed": int(j in ids),
                }
            )
        actual.append(p[ix])
        for a, name in enumerate(sp.ALL):
            run = branch / case / name / "run"
            events = [
                e
                for line in (run / "LEDGER.jsonl").read_text().splitlines()
                if (e := json.loads(line))["event"] == "commit"
            ]
            receipt = events[-5]
            witness = (run / receipt["snapshot"] / "witness.pb").read_bytes()
            check(ep.sha(witness) == receipt["witness_sha256"], "wrong receipt")
            wits.append(receipt["witness_sha256"])
            data = rec["data"]
            tree = topology(witness)[1]
            old = int(proxy["codes"][i, ix, a])
            fixed = int(c[ix, a])
            bad = int(tree != named_topology(data, fixed))
            rows.append(
                {
                    "case": case,
                    "candidate_id": name,
                    "donor": ix,
                    "old": old,
                    "new": fixed,
                    "old_error": int(tree != named_topology(data, old)),
                    "new_error": bad,
                }
            )
    y = grade.panel_data(q, "oracle", proxy)
    labels = ["arrival", "search1", "search2", "search3", "search4"]
    wrong = np.array(actual) != np.stack([y[k] for k in labels], axis=2)
    for r, d in zip(rows, wrong.reshape(-1, 5), strict=True):
        r["stage_errors"] = d.sum()
    files = {"witness.tsv": ep.tsv(rows), "changed.tsv": ep.tsv(differences)}
    report = {
        "branches": len(rows),
        "changes": len(differences),
        "before": sum(r["old_error"] for r in rows),
        "after": sum(r["new_error"] for r in rows),
        "stage_errors": wrong.sum((0, 1)).tolist(),
        "inputs": ep.pins(
            q, ["spectrum/freeze.json", "schedule/oracle/actions/held.tsv"]
        ),
        "witnesses": ep.sha(ep.encode(wits)),
        "source": ep.pins(
            ep.SOURCE, ["adapt_spectrum_ties.py", "adapt_spectrum_tiecheck.py"]
        ),
        "files": {k: ep.sha(v) for k, v in files.items()},
    }
    files["report.json"] = ep.encode(report)
    ep.publish(q / "spectrum/ties", files, verify)
    print(report)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("q", type=Path)
    cli.add_argument("--verify", action="store_true")
    args = cli.parse_args()
    audit(args.q.resolve(), args.verify)
