"""Audit the sealed T31 fallback, both physical controls and their two-probe handoff."""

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
from t26_live import seal as opening_seal
from t27_search import ROLLOUT
from t28_founder_report import ENDPOINT, PARENT, donations, records
from t31_founders import (GROUPS, START, SEEDS, HERE, SCRIPTS, manifest, inputs, price_lock, probe_lock,
                          PHASES, policy, draws_lock, select, overlap, prefix)
from t29_founder_ledger import FIELDS, POLICIES, COMPARISON, SUMMARY, PAIR, controls, quartet, paired
from t31_founder_replay import compare as compare_xlvii, verify_exports
from t31_founder_states import STATE, GRANT, LANE, NAMES, histories
import t26_audit
import t28_founder_fees as fees
import t28_founder_report as prior
import t29_founder_ledger as ledger
import t29_founder_report as held

PUBLIC = HERE.parent.parent/"publication"/"A31-B31"
LOCKS = ("t31-founder-policy.sha256", "t31-founder-protocol.sha256", "t31-founder-inputs.sha256",
         "t31-founder-decisions.sha256", "opening.sha256", "t31-founder-draws.sha256",
         "t31-founder-probes.sha256")
LITERAL = "t31-founder-names.tsv"
CONTROL = ("fees", "summary", "groups", "value", "envelope", "native")
HEADERS = dict(sources=SOURCE, overlap="panel seeds keys shared_seeds shared_keys",
               ancestry=PARENT, offers=fees.OFFERS, screens=SCREEN,
               probes="lane " + ROLLOUT.replace("added", "new_free"),
               endpoints="lane " + ENDPOINT, fallback=COMPARISON, charges=SUMMARY, paired=PAIR,
               states=STATE, grants=GRANT, lanes=LANE)
DRIVERS = (*held.DRIVERS, *SCRIPTS, "t31_founder_report.py", "t31_founder_states.py",
           "t31_founder_replay.py", "t30_founder_states.py")


def attest(root, out):
    for name, actual in zip(LOCKS, (policy(out), manifest(HERE, SCRIPTS), inputs(root),
                                   price_lock(out), opening_seal(out), draws_lock(out),
                                   probe_lock(out)), strict=True):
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
    data, names = [], {}
    totals = {policy:Counter() for policy in POLICIES}
    # Preserve the T29 charge convention while shifting the seed map.
    with patch.object(prior, "START", START), patch.object(t26_audit, "prefix", prefix), \
         patch.object(ledger, "START", START), patch.object(ledger, "prefix", prefix):
        for g in range(GROUPS):
            costs, rows = prior.founders(e, rank, out, g, results)
            data.extend(rows)
            quartet(e, out, g, rank, rows, costs, results, totals)
            for phase in ("open", "main"):
                donations(e, out/f"{phase}-{g}")
            paths, banks, screens, history = t26_audit.main(e, out, g, costs)
            results["paired"].append(paired(g, paths, banks))
            results["screens"] += screens
            histories(e, out, g, paths, history, results, names)
    table(dest/LITERAL, NAMES, [(k, len(rules), value or "-") for k,(rules,value) in sorted(names.items())])
    for name in ("offers", "ancestry"):
        for row in results[name]:
            row[0] = "T31"
    for policy, values in totals.items():
        results["charges"].append(["all", policy, len(SEEDS), *[values[k] for k in FIELDS.split()]])
    with patch.object(fees, "SEEDS", SEEDS):
        fees.fees(e, data, dest)
    for tag in CONTROL:
        (dest/f"t28-founder-{tag}.tsv").replace(dest/f"t31-founder-{tag}.tsv")
    for tag, header in HEADERS.items():
        check(all(len(x) == len(header.split()) for x in results[tag]), "malformed " + tag)
        table(dest/f"t31-founder-{tag}.tsv", header, results[tag])
    for row in read(dest/"t31-founder-summary.tsv"):
        if row["policy"] == "all":
            check(int(row["net"]) == totals["all"]["net"+row["reward"]], "full admission ledger drift")
    print("held cutoff", dict(totals["cutoff"]), flush=True)


def run(root, out, verify):
    attest(root, out)
    folder = out/"founder-release"
    evidence = "t31-founder-evidence.sha256"
    with patch.object(prior, "PHASES", PHASES):
        files = manifest(out, records(out))
    if verify:
        check((out/evidence).read_text() == files, "changed archived payload")
    else:
        folder.mkdir(exist_ok=True)
        (out/evidence).write_text(files)
    reports = [f"t31-founder-{tag}.tsv" for tag in (*CONTROL, *HEADERS)]
    with TemporaryDirectory() as work:
        dest = Path(work)
        collect(root, out, dest)
        tables = manifest(dest, reports)
        if verify:
            check(digest(dest/LITERAL) == digest(folder/LITERAL), "different reconstructed rules")
        if not verify:
            for name in [*reports, LITERAL]:
                (folder/name).write_bytes((dest/name).read_bytes())
            (out/"t31-founder-tables.sha256").write_text(tables)
    release = manifest(out, [*LOCKS, evidence, "t31-founder-tables.sha256", "founder-release/"+LITERAL])
    drivers = manifest(HERE, DRIVERS)
    for tag, value in (("archive", release), ("driver", drivers)):
        name = f"t31-founder-{tag}.sha256"
        if verify:
            check(value == (PUBLIC/name).read_text() == (folder/name).read_text(), "changed " + name)
        else:
            (folder/name).write_text(value)
    check(tables == manifest(folder, reports), "changed archived founder tables")
    if verify:
        check(tables == (out/"t31-founder-tables.sha256").read_text() ==
              manifest(PUBLIC, reports), "wrong public founder tables")
        compare_xlvii(out, json.loads((PUBLIC/"t31-founder-xlvii.json").read_bytes()))
        verify_exports(out, PUBLIC/"t31-founder-normalized.tsv")
        for item in ("t31-founder-xlvii.json", "t31-founder-normalized.tsv"):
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
