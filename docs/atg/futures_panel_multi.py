"""Reassign paired donor shapes under the expanded alignment and enumerate the admitted DNA grammar."""

import json
from functools import cache
from pathlib import Path
from time import process_time_ns

import numpy as np

from construct_panel_donors import seal
from foundry_policy import assign, encode_source, ft, native, rights, snapshot
from foundry_policy_common import pair_assignment
from frontier_actions import digest, require, table
from futures_panel_plan import cases, data
from preserve_signal_quotient import language
from repairs_rights_chart import DNA
from survive_predict import read_rows


def coherent(x, paths):
    dna = DNA(x)
    edges = set().union(*(rights(native(p), dna.tips) for p in paths))

    @cache
    def visit(t):
        if isinstance(t, int):
            return dna.leaves[t]
        sums = sum(visit(v) for v in t)
        return np.minimum(sums, sums.min(axis=1, keepdims=True) + 1)

    return min(dna.price(visit(t) + dna.root) for t in language(edges))


def main(d, check):
    def freeze(x):
        return x if isinstance(x, int) else tuple(map(freeze, x))

    root = d / "panel/paired"
    sibling = d.parent / "base/panel/paired"
    templates = {
        r["case"]: r
        for r in read_rows(sibling / "labels.tsv")
        if r["method"] == "natural"
    }
    old = {
        r["case"]: r
        for r in read_rows(sibling / "offers.tsv")
        if r["method"] == "compensation"
    }
    costs = {r["case"]: int(r["process_ns"]) for r in read_rows(sibling / "cost.tsv")}
    sources = {
        r["case"]: Path(r["snapshot"]) / "source.pb"
        for r in read_rows(d / "panel/roster.tsv")
    }
    records = []
    bills = []
    files = [
        Path(__file__),
        sibling / "lock.json",
        sibling / "cost.tsv",
        sibling / "labels.tsv",
        sibling / "offers.tsv",
        d / "panel/roster.tsv",
        root / "plan.json",
    ]
    for case in cases(d):
        start = process_time_ns()
        x = data(case, True)
        tpl = templates[case]
        a, k = int(tpl["anchor"]), int(tpl["orientation"])
        stars = [ft.tree(x, a, j) for j in (k, k ^ 255)]
        shape = freeze(json.loads(tpl["scaffold"]))
        for method in ("natural", "shared", "compensation"):
            if method == "compensation":
                trees = [
                    snapshot(Path(old[case][kind]))[0] for kind in ("neutral", "child")
                ]
                states = [assign(x, t)[0] for t in trees]
            else:
                trees, states, _, _ = pair_assignment(x, shape, stars, method)
            paths = []
            for j, (tree, row) in enumerate(zip(trees, states, strict=True)):
                path = root / "files" / case / method / f"{j}.pb"
                if not check and not path.exists():
                    path.parent.mkdir(exist_ok=True, parents=True)
                    encode_source(path, x["reference"].encode(), [(tree, row)])
                paths.append(path)
                files.append(path)
            records.append(
                {
                    "case": case,
                    "method": method,
                    "admission": coherent(x, [sources[case], *paths]),
                    "neutral": str(paths[0]),
                    "child": str(paths[1]),
                    "neutral_sha": digest(paths[0]),
                    "child_sha": digest(paths[1]),
                }
            )
        bills.append(
            {
                "case": case,
                "base_ns": costs[case],
                "process_ns": costs[case] + process_time_ns() - start,
            }
        )
    table(root / "offers.tsv", records, check=check or (root / "offers.tsv").exists())
    if not check and not (root / "cost.tsv").exists():
        table(root / "cost.tsv", bills)
    require(
        [int(r["base_ns"]) for r in read_rows(root / "cost.tsv")]
        == [r["base_ns"] for r in bills],
        "donor debit",
    )
    seal(root / "lock.json", [*files, root / "offers.tsv", root / "cost.tsv"], check)
