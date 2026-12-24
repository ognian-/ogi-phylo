"""Audit T28 admission and regenerate the price and physical history tables."""

from argparse import ArgumentParser
from collections import Counter
import json
from pathlib import Path
from tempfile import TemporaryDirectory

from a15_founder import Experiment, check, table
from a15_founder_native import digest, read
from t18_founder_addresses import TRAIN, PINS
from t21_acquire import literal
from t22_audit import physical
from t25_audit import same
from t26_acquire import ACTIONS
from t26_audit import COST, SOURCE, SCREEN, main, hash_rules
from t26_live import MODES, seal as opening_seal
from t27_audit import probe_path
from t27_search import ROLLOUT
from t28_founders import (GROUPS, START, SEEDS, HERE, SCRIPTS, PHASES, POLICY, PLEDGE,
                          manifest, inputs, price_lock, probe_lock, select, quote, overlap)
from t28_founder_fees import OFFERS, fallback, fees, named, offers, ranking, verify_training
from t28_founder_xlvii import compare as compare_xlvii
import t26_branches

PUBLIC = HERE.parent.parent/"publication"/"A28-B28"
LOCKS = ("t28-founder-protocol.sha256", "t28-founder-inputs.sha256", "t28-founder-decisions.sha256",
         "opening.sha256", "t28-founder-probes.sha256")
REPORTS = ("sources", "overlap", "ancestry", "offers", "fees", "summary", "groups", "value",
           "envelope", "native", "fallback", "screens", "probes", "endpoints")
DRIVERS = (*SCRIPTS, "t28_founder_fees.py", "t28_founder_report.py", "t28_founder_replay.py",
           "t28_founder_xlvii.py", "t26_audit.py", "t26_collect.py", "t26_replay.py",
           "t27_audit.py", "t25_audit.py", "t25_replay.py", "t25_small.py", "t25_acquire.py",
           "t24_acquire.py", "t23_acquire.py", "t22_audit.py", "t22_replay.py", "t21_menu.py",
           "t20_menu.py", "t19_native.py", "t19_replan.py", "t18_policy.py")
PARENT = "cohort seed group donor construction stage parent key score profile tbr screen sha256"
ENDPOINT = "group method wave price count pending rules key grammar held " + " ".join(COST)


def attest(root, out):
    """The probe cutoff covers only the shared prefixes. Later trials live elsewhere."""
    check((out/LOCKS[0]).read_text() == manifest(HERE, SCRIPTS), "protocol drift")
    check((out/LOCKS[1]).read_text() == inputs(root), "input drift")
    check((out/LOCKS[2]).read_text() == price_lock(out), "decision lock drift")
    check((out/LOCKS[3]).read_text() == opening_seal(out), "opening drift")
    check((out/LOCKS[4]).read_text() == probe_lock(out), "probe drift")


def records(out):
    """Pin the deterministic physical files. Wall clocks are not part of a decision."""
    for phase in PHASES:
        for g in range(GROUPS):
            for item in (out/f"{phase}-{g}").rglob("*"):
                if item.suffix in (".pb", ".in", ".tsv", ".sha256") and item.is_file():
                    yield item.relative_to(out)


def verify_donation(src, job, start, end, profile, tbr, before, after):
    doc = json.loads((job/"RESULT.json").read_bytes())
    check(digest(src) == start == digest(job/"source.pb") and digest(job/"witness.pb") == end and
          doc["status"] == "completed" and doc["terminal_chart_exact"] and
          doc["settings"]["tbr_passes"] == doc["settings"]["threads"] == 1 and
          doc["tbr_work"] == int(tbr) and doc["profile_work"] == int(profile) and
          doc["upper_bound"] == int(after) <= int(before) == doc["opening_total"], "physical receipt")


def donations(e, path):
    ledger = {}
    for d in read(path/"donors.tsv"):
        src = d["source"]
        check(src not in ledger, "duplicate physical proposal")
        folder = path/"donor"/src
        verify_donation(folder/"start.pb", folder/"offer", d["start_pb"], d["witness_pb"],
                        d["profile"], d["tbr"], d["price"], d["after"])
        physical(e, d)
        ledger[src] = d
    if path.name.startswith("prefix"):
        required = {r["key"] for r in read(path/"actions.tsv")}
    else:
        required = {r["source"] for r in read(path/"runs.tsv")} - {"-"}
    check(ledger.keys() == required, "unused donation or unpriced source")
    return ledger


def founders(e, rank, out, g, results):
    folder = out/f"prefix-{g}"
    direct = read(folder/"direct.tsv")
    history = read(folder/"native.tsv")
    check(direct == history[::3] and len(history) == 12, "direct input mismatch")
    check([(int(r["seed"]), int(r["group"]), int(r["donor"]), int(r["step"])) for r in history] ==
          [(START+4*g+j, g, j, s) for j in range(4) for s in range(3)], "wrong cohort")
    same(folder/"actions.tsv", ACTIONS, [quote(e, row, rank)[1] for row in direct])
    check((folder/"actions.sha256").read_text() == manifest(folder, ["actions.tsv"]), "action hash")
    locks = read(folder/"pledges.tsv")
    check(len(locks) == 4*len(POLICY) and list(locks[0]) == PLEDGE.split(), "missing decisions")
    donors = donations(e, folder)
    costs = {m:Counter() for m in MODES}
    data = []
    for j, a in enumerate(read(folder/"actions.tsv")):
        seed = a["seed"]
        r,u,v = history[j*3:j*3+3]
        check(seed == r["seed"], "wrong quote")
        base = folder/"parents"/seed
        witness = base/"direct"/"witness.pb"
        source = base/"initial.pb"
        d = json.loads((base/"direct"/"RESULT.json").read_bytes())
        audit = d["trajectory"]
        check(digest(source) == digest(base/"direct"/"source.pb") and digest(witness) == r["sha256"]
              and d["upper_bound"] == int(r["score"]) and audit["audited"] and audit["literal_start"]
              and audit["work"] + audit["audit_work"] == int(r["work"]) <= 50000000, "direct receipt")
        for record in (r,u,v):
            physical(e, record)
        for prev, rec in ((r,u),(u,v)):
            target = base/rec["step"]
            verify_donation(witness, target, prev["sha256"], rec["sha256"],
                            rec["work"], rec["tbr"], prev["score"], rec["score"])
            witness = target/"witness.pb"
        b = donors[a["key"]]
        check(a["score"] == b["price"], "wrong physical parent")
        n_tbr = int(u["tbr"]) + int(v["tbr"])
        n_profile = int(u["work"]) + int(v["work"])
        costs["native"].update(tbr=n_tbr, profile=n_profile)
        costs["shortcut"].update(tbr=int(b["tbr"]), profile=int(b["profile"]), screen=int(a["fee"]))
        results["sources"].append([seed,g,a["id"],a["joins"],a["fee"],a["score"],u["score"],
                                  int(a["key"] == u["key"]),b["after"],v["score"],
                                  int(b["key"] == v["key"]),n_tbr-int(b["tbr"]),
                                  n_profile-int(b["profile"]),r["work"],b["key"],v["key"]])
        pledge = locks[j*len(POLICY):(j+1)*len(POLICY)]
        item = offers(r, pledge, a, e, rank)
        results["offers"].append(item)
        data.append((named(OFFERS, [item])[0], {int(l["reward"]):l for l in pledge}, r,u,v,b))
        line = ["T28",seed,g,j,"de-novo"]
        initial = literal(e, source)
        check(e.score(initial) == int(r["entry"]), "entry score")
        key = initial.key.hex()
        results["ancestry"].extend([
            [*line,"entry","-",key,r["entry"],0,0,0,digest(source)],
            [*line,"direct",key,r["key"],r["score"],r["work"],0,0,r["sha256"]],
            [*line,"native1",r["key"],u["key"],u["score"],u["work"],u["tbr"],0,u["sha256"]],
            [*line,"native2",u["key"],v["key"],v["score"],v["work"],v["tbr"],0,v["sha256"]],
            [*line,"action",r["key"],a["key"],a["score"],0,0,a["fee"],b["start_pb"]],
            [*line,"follow",a["key"],b["key"],b["after"],b["profile"],b["tbr"],0,b["witness_pb"]],
        ])
    return costs, data


def endpoint(r, menu, held):
    return [*(r[k] for k in ENDPOINT.split()[:8]), hash_rules(menu), hash_rules(held),
            *(r[k] for k in COST)]


def collect(root, out, dest):
    select()
    t26_branches.DEPTH = 2
    e = Experiment(root)
    rank = ranking(root)
    verify_training(root, e, rank)
    results = {k:[] for k in REPORTS}
    data = []
    records = [r for g in range(GROUPS) for r in read(out/f"prefix-{g}/native.tsv")]
    results["overlap"].extend(overlap(root, records))
    # Verify the original A17 founders behind the A18 dictionary as well.
    for arm, pin in sorted(PINS.items()):
        path = root/TRAIN/arm/"parent-history.tsv"
        check(digest(path) == pin, "training history pin")
        past = read(path)
        keys = {r["key"] for r in past}
        ids = {int(r["lineage"].split("-")[0]) for r in past}
        check(not ids.intersection(SEEDS) and not keys.intersection(r["key"] for r in records),
              "training leakage")
        results["overlap"].append([TRAIN+"/"+arm,len(ids),len(keys),0,0])
    for g in range(GROUPS):
        costs, rows = founders(e, rank, out, g, results)
        data.extend(rows)
        for phase in ("open","main","branches"):
            donations(e, out/f"{phase}-{g}")
        paths, _, screens, _ = main(e, out, g, costs)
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
    for name, header in (("sources", SOURCE), ("offers", OFFERS), ("ancestry", PARENT),
                         ("overlap", "panel seeds keys shared_seeds shared_keys"),
                         ("screens", SCREEN), ("probes", ROLLOUT), ("endpoints", ENDPOINT)):
        check(all(len(x) == len(header.split()) for x in results[name]), "malformed " + name)
        table(dest/f"t28-founder-{name}.tsv", header, results[name])
    fees(e, data, dest)
    fallback(e, data, dest)


def run(root, out, verify):
    attest(root, out)
    folder = out/"founder-release"
    name = "t28-founder-evidence.sha256"
    files = manifest(out, records(out))
    if verify:
        check((out/name).read_text() == files, "changed archived payload")
    else:
        folder.mkdir(exist_ok=True)
        (out/name).write_text(files)
    reports = [f"t28-founder-{tag}.tsv" for tag in REPORTS]
    with TemporaryDirectory() as work:
        dest = Path(work) if verify else folder
        collect(root, out, dest)
        tables = manifest(dest, reports)
    if verify:
        check(tables == manifest(folder, reports), "changed archived founder tables")
    else:
        (out/"t28-founder-tables.sha256").write_text(tables)
    release = manifest(out, [*LOCKS, name, "t28-founder-tables.sha256"])
    drivers = manifest(HERE, DRIVERS)
    if verify:
        for suffix, value in (("archive",release), ("driver",drivers)):
            path = f"t28-founder-{suffix}.sha256"
            check(value == (PUBLIC/path).read_text() == (folder/path).read_text(), "changed " + path)
        check(tables == (out/"t28-founder-tables.sha256").read_text() ==
              manifest(PUBLIC, reports), "wrong public founder tables")
        compare_xlvii(out, json.loads((PUBLIC/"t28-founder-xlvii.json").read_bytes()))
        for item in ("t28-founder-xlvii.json", "t28-founder-normalized.tsv"):
            copy = out/"independent"/item
            if copy.exists():
                check(digest(copy) == digest(PUBLIC/item), "changed independent replay")
    else:
        (folder/"t28-founder-archive.sha256").write_text(release)
        (folder/"t28-founder-driver.sha256").write_text(drivers)
    print("verified founders", len(SEEDS), "evidence files", len(files.splitlines()),
          "tables", len(reports), flush=True)


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    cli.add_argument("out", type=Path)
    cli.add_argument("root", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.root.resolve(), args.out.resolve(), args.check)
