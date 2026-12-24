"""Audit the sealed T29 fallback, both physical controls and their two-probe handoff."""

from argparse import ArgumentParser
from collections import Counter
import json
from pathlib import Path
from tempfile import TemporaryDirectory
from unittest.mock import patch

from a15_founder import Experiment, check, table
from a15_founder_native import digest, read
from t18_founder_addresses import TRAIN, PINS
from t26_audit import SOURCE, SCREEN
from t26_live import MODES, seal as opening_seal
from t27_audit import probe_path
from t27_search import ROLLOUT
from t28_founder_report import ENDPOINT, PARENT, donations, endpoint, records
from t29_founders import (GROUPS, START, SEEDS, HERE, SCRIPTS, manifest, inputs, price_lock, probe_lock,
                          select, overlap, prefix)
from t29_founder_ledger import FIELDS, POLICIES, COMPARISON, SUMMARY, PAIR, controls, quartet, paired
from t29_founder_replay import compare as compare_xlvii
import t26_audit
import t26_branches
import t28_founder_fees as fees
import t28_founder_report as prior

PUBLIC = HERE.parent.parent/"publication"/"A29-B29"
LOCKS = ("t29-founder-protocol.sha256", "t29-founder-inputs.sha256", "t29-founder-decisions.sha256",
         "opening.sha256", "t29-founder-probes.sha256")
CONTROL = ("fees", "summary", "groups", "value", "envelope", "native")
HEADERS = dict(sources=SOURCE, overlap="panel seeds keys shared_seeds shared_keys",
               ancestry=PARENT, offers=fees.OFFERS, screens=SCREEN, probes=ROLLOUT,
               endpoints=ENDPOINT, fallback=COMPARISON, charges=SUMMARY, paired=PAIR)
DRIVERS = (*prior.DRIVERS, *SCRIPTS, "t29_founder_report.py", "t29_founder_ledger.py",
           "t29_founder_replay.py", "t25_recombine.py", "t27_depth.py", "t26_mix.py",
           "t22_live.py", "t23_forecast.py", "t25_paths.py", "t25_live.py")


def attest(root, out):
    for name, actual in zip(LOCKS, (manifest(HERE, SCRIPTS), inputs(root), price_lock(out),
                                   opening_seal(out), probe_lock(out)), strict=True):
        check((out/name).read_text() == actual, "drift in " + name)


def training(root, out, results):
    history = [r for g in range(GROUPS) for r in read(out/f"prefix-{g}/native.tsv")]
    results["overlap"].extend(overlap(root, history))
    for arm, pin in sorted(PINS.items()):
        path = root/TRAIN/arm/"parent-history.tsv"
        check(digest(path) == pin, "training history pin")
        past = read(path)
        keys = {r["key"] for r in past}
        ids = {int(r["lineage"].split("-")[0]) for r in past}
        check(not ids.intersection(SEEDS) and not keys.intersection(r["key"] for r in history),
              "training leakage")
        results["overlap"].append([TRAIN+"/"+arm, len(ids), len(keys), 0, 0])


def collect(root, out, dest):
    controls()
    select()
    e = Experiment(root)
    rank = fees.ranking(root)
    fees.verify_training(root, e, rank)
    results = {k:[] for k in HEADERS}
    training(root, out, results)
    data = []
    totals = {policy:Counter() for policy in POLICIES}
    # Reuse the exact paired source audits and fee rules. Only the seed
    # range and the path selected for the opening change in T29.
    with patch.object(prior, "START", START), patch.object(t26_audit, "prefix", prefix), \
         patch.object(t26_branches, "DEPTH", 2):
        for g in range(GROUPS):
            costs, rows = prior.founders(e, rank, out, g, results)
            data.extend(rows)
            quartet(e, out, g, rank, rows, costs, results, totals)
            for phase in ("open", "main", "branches"):
                donations(e, out/f"{phase}-{g}")
            paths, banks, screens, _ = t26_audit.main(e, out, g, costs)
            results["paired"].append(paired(g, paths, banks))
            results["screens"] += screens
            for method in MODES:
                x = paths[method][-1]
                results["endpoints"].append(endpoint(x["row"], x["menu"], x["held"]))
            x = paths["shortcut"][-1]
            branch = out/f"branches-{g}"
            check((branch/"draw.sha256").read_text() == manifest(branch, ["draw.tsv"]), "draw hash")
            trace, probes = probe_path(e, branch, g, x)
            check(len(probes) == min(2, x["count"]-1), "premature or extra probe")
            results["probes"] += probes
            results["endpoints"].extend(endpoint(*item) for item in trace[1:])
            print("verified group", g, "prices", *[row["price"] for row,_,_ in trace],
                  "final winners", trace[-1][0]["count"], flush=True)
    for name in ("offers", "ancestry"):
        for row in results[name]:
            row[0] = "T29"
    for policy, values in totals.items():
        results["charges"].append(["all", policy, len(SEEDS), *[values[k] for k in FIELDS.split()]])
    with patch.object(fees, "SEEDS", SEEDS):
        fees.fees(e, data, dest)
    for tag in CONTROL:
        (dest/f"t28-founder-{tag}.tsv").replace(dest/f"t29-founder-{tag}.tsv")
    for tag, header in HEADERS.items():
        check(all(len(x) == len(header.split()) for x in results[tag]), "malformed " + tag)
        table(dest/f"t29-founder-{tag}.tsv", header, results[tag])
    for row in read(dest/"t29-founder-summary.tsv"):
        if row["policy"] == "all":
            check(int(row["net"]) == totals["all"]["net"+row["reward"]], "full admission ledger drift")
    print("held cutoff", dict(totals["cutoff"]), flush=True)


def run(root, out, verify):
    attest(root, out)
    folder = out/"founder-release"
    evidence = "t29-founder-evidence.sha256"
    files = manifest(out, records(out))
    if verify:
        check((out/evidence).read_text() == files, "changed archived payload")
    else:
        folder.mkdir(exist_ok=True)
        (out/evidence).write_text(files)
    reports = [f"t29-founder-{tag}.tsv" for tag in (*CONTROL, *HEADERS)]
    with TemporaryDirectory() as work:
        dest = Path(work)
        collect(root, out, dest)
        tables = manifest(dest, reports)
        if not verify:
            for name in reports:
                (folder/name).write_bytes((dest/name).read_bytes())
            (out/"t29-founder-tables.sha256").write_text(tables)
    release = manifest(out, [*LOCKS, evidence, "t29-founder-tables.sha256"])
    drivers = manifest(HERE, DRIVERS)
    for tag, value in (("archive", release), ("driver", drivers)):
        name = f"t29-founder-{tag}.sha256"
        if verify:
            check(value == (PUBLIC/name).read_text() == (folder/name).read_text(), "changed " + name)
        else:
            (folder/name).write_text(value)
    check(tables == manifest(folder, reports), "changed archived founder tables")
    if verify:
        check(tables == (out/"t29-founder-tables.sha256").read_text() ==
              manifest(PUBLIC, reports), "wrong public founder tables")
        compare_xlvii(out, json.loads((PUBLIC/"t29-founder-xlvii.json").read_bytes()))
        for item in ("t29-founder-xlvii.json", "t29-founder-normalized.tsv"):
            copy = out/"independent"/item
            if copy.exists():
                check(digest(copy) == digest(PUBLIC/item), "changed independent replay")
    print("verified founders", len(SEEDS), "evidence files", len(files.splitlines()),
          "tables", len(reports), flush=True)


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    cli.add_argument("out", type=Path)
    cli.add_argument("root", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.root.resolve(), args.out.resolve(), args.check)
