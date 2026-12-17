"""Explain score differences after tied admissions using topology and job-level receipts."""

import argparse
from collections import Counter
from pathlib import Path

from bundles_paired import (
    SEED,
    digest,
    ft,
    identify,
    native,
    read_rows,
    require,
    rooted,
    table,
)
from directed_oracle import parse_tree
from frontier_actions import ledger


def ordered(filename):
    graph = native(filename)
    _, children, root, total, _ = parse_tree(graph, literal=True)

    def visit(k):
        if not children[k]:
            return graph.names[k].decode()
        return tuple(visit(child) for child in children[k])

    return visit(children[root][0]), total


def bundle(path):
    admitted = path / "grammar-000002/witness.pb"
    code = ordered(admitted)
    trace = ledger(path / "search-000000")
    jobs = [r for r in trace if r["event"] == "enrichment-job"]
    require(len(jobs) == 2 and jobs[0]["input_TOTAL"] == code[1], "jobs")
    offers = [r for r in trace if r["event"] == "enrichment-offer" and r.get("settled")]
    return (
        code,
        digest(admitted),
        jobs[1]["input_TOTAL"],
        tuple((r["TOTAL"], r["settled_TOTAL"]) for r in offers),
    )


def run(archive, check):
    root = archive / "paired/cuts"
    prefix = read_rows(archive / "panel/prefix.tsv")
    base = {r["case"]: r for r in prefix if r["arm"] == "shared"}
    sparse = {r["case"]: r for r in read_rows(root / "native.tsv")}
    labels = {
        r["case"]: r
        for r in read_rows(root.parent / "labels.tsv")
        if r["method"] == "shared"
    }
    results = []
    for entry in read_rows(root / "antichains.tsv"):
        c = entry["case"]
        x = ft.data(f"literal-{SEED}/{c}")
        a, ash, first_a, offers_a = bundle(Path(base[c]["folder"]) / "run")
        b, bsh, first_b, offers_b = bundle(root / "continuation" / c / "run")
        require(a[1] == b[1] == int(entry["admission"]), "mismatch")
        _, anchor_a, oa = identify(x, a[0])
        _, anchor_b, ob = identify(x, b[0])
        require(anchor_a == anchor_b == int(labels[c]["anchor"]), "wrong anchor")
        v = int(labels[c]["orientation"])
        results.append(
            {
                "case": c,
                "optima": entry["targets"],
                "shared_target": oa ^ v,
                "sparse_target": ob ^ v,
                "requested": entry["target_witness"],
                "same_topology": int(rooted(a[0]) == rooted(b[0])),
                "same_order": int(a[0] == b[0]),
                "same_bytes": int(ash == bsh),
                "delta1": first_b - first_a,
                "delta2": int(sparse[c]["job2"]) - int(base[c]["score"]),
                "offers_shared": str(offers_a),
                "offers_sparse": str(offers_b),
                "same_offers": int(offers_a == offers_b),
                "rights": entry["actual"],
                "work_delta": int(sparse[c]["work"]) - int(base[c]["work"]),
            }
        )
    file = root / "witness.tsv"
    table(file, results, check=check or file.exists())
    for key in ["same_topology", "same_order", "same_bytes", "same_offers"]:
        for v in [0, 1]:
            group = [r for r in results if r[key] == v]
            print(
                key,
                v,
                len(group),
                sum(r["delta2"] for r in group),
                Counter((r["delta2"] > 0) - (r["delta2"] < 0) for r in group),
            )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), args.check)
