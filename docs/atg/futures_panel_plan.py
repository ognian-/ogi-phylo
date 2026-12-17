"""Prespecify fresh held founders, decisions and exact branch payment before all outcomes."""

import argparse
from pathlib import Path

from construct_panel_donors import seal
from foundry_policy import assign, encode_source, ft, snapshot
from frontier_actions import digest, read, require
from geo_actions import observations
from response_schedule import save

SEED = 7719463
PREVIOUS = "atg-stitches.OhN7cZKH"
BOOT = 160_000_000
CAP = 256_000_000
ARMS = ("shared", "compensation", "none")
PREDICT_NS = 375_000_000
OLD_DATA = ft.data
DESIGN = {
    "population": "Fresh original 0.pb sources. 64 new founder templates under seed 7719463. Same first 16 with four added columns carrying all four bases, paired sensitivity. Report separately. No post-selection.",
    "payment": "256M hard per founder per policy including actual initialization up to 160M, measured menu tariff and 375ms planning at 12.5M work per CPU second. Same prior release, seed 788039 paths-first 5M, two jobs per slice. Charge all imported profiles, producer, publication, verification and failed attempts. External replay CPU separate. Require 12M before search, retain published owners on truncation.",
    "rank": "Stitches three two-job openings in shared,compensation,none order. The earlier calibrated linear rank of both challengers, with leader by score then lexical. Guarded split-count, double (higher linear challenger), and trial of delayed third branch. After buying leader and first challenger to four, freeze third-probe orders before revealing it. Triggered unresolved initial cases continue all three as before with protected 5M short proof. Paired multiallelic subjects inherit base donor structures only, independently assigned and scored.",
    "primary": "Buy third fourth-job call only if Stitches median suppressed work gate admits. Finish the first pair before selecting third tail. Dispatch only when remaining covers 90th percentile forecast and 16M reserve. Compare with double, guarded, with skipping the last tail after the same probes, and with an equally funded extension of the best paid winner at that fork. Use identical tail job counts and same available work. Also compare extending double by the same nominal 2+4 extra jobs. Record actual charged cost and hard-capped work separately.",
    "proof": "Unresolved bootstrap without ownership buys 128k/1M,256k/1M on best. Ordinary deferred after opening. At 8M minimum charge a 3M/1M proof, separately compare new winner only, owner immediately before extension, and both when distinct and affordable. Compare one extra literal from the other branch at job4 if winner first appeared on tail, job2 otherwise. Retain all stronger proofs independently.",
    "analysis": "Whole-founder paired bootstrap (5000, seed 7719463), no extension across founder groups. Rank gate variants direct, residual, shuffled, deterministic uniform with common eligibility. Distinguish probe displacement and final retention. Additional comparisons exploratory.",
}


def install(q):
    return q.parents[2] / PREVIOUS / "release/final"


def cases(q):
    require(q.name in ("base", "four"), "cohort")
    return tuple(f"test-{i:03d}" for i in range(64 if q.name == "base" else 16))


def data(case, four=False):
    x = OLD_DATA(f"literal-{SEED}/{case}")
    if four:
        x["reference"] += "ACGT"
        for i, k in enumerate(sorted(x["leaves"])):
            x["leaves"][k] += "".join("ACGT"[(i + n) % 4] for n in range(4))
    return x


def run(q, check):
    root = q / "panel"
    target = root / "fresh"
    meta = target / "actions/held"
    meta.mkdir(exist_ok=True, parents=True)
    (q / "race").mkdir(exist_ok=True)
    plan = {**DESIGN, "seed": SEED, "cohort": q.name, "cases": list(cases(q))}
    save(q / "race/plan.json", plan, check)
    save(root / "plan.json", plan, check)
    save(
        root / "generator.json", {"seed": SEED, "script": digest(Path(__file__))}, check
    )
    prior = q.parents[2] / PREVIOUS / "panel/fresh/actions/held/founders.json"
    old = read(prior)
    seen = set(old["fresh"].values())
    for batch in old["previous"].values():
        seen.update(batch.values())
    require(len(seen) == 2688, "wrong prior")
    if q.name == "four":
        seen.update(
            read(q.parent / "base/panel/fresh/actions/held/founders.json")[
                "fresh"
            ].values()
        )
    new = {}
    sources = []
    for case in cases(q):
        x = data(case, q.name == "four")
        tree = ft.tree(x, 0, 0)
        states, price = assign(x, tree)
        path = target / "physical/inputs" / case / "0.pb"
        if not check:
            path.parent.mkdir(parents=True, exist_ok=True)
            require(not path.exists(), "prior subject")
            encode_source(path, x["reference"].encode(), [(tree, states)])
        require(snapshot(path)[2] == price, "first literal")
        new[case] = observations(path)
        sources.append(path)
    require(
        not seen.intersection(new.values()) and len(set(new.values())) == len(cases(q)),
        "overlap",
    )
    save(
        meta / "founders.json",
        {"seed": SEED, "prior": str(prior), "count": len(seen), "fresh": new},
        check,
    )
    save(meta / "PLAN.json", plan, check)
    seal(
        root / "registration.json",
        [
            Path(__file__),
            prior,
            root / "generator.json",
            root / "plan.json",
            q / "race/plan.json",
            meta / "founders.json",
            meta / "PLAN.json",
            install(q) / "bin/larch3",
            install(q) / "share/larch3/larch3_joint_replay.py",
            *sources,
        ],
        check,
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("q", type=Path)
    cli.add_argument("--check", action="store_true")
    a = cli.parse_args()
    run(a.q.resolve(), a.check)
