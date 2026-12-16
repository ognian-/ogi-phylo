"""Forecast extra chart gains, proof changes and new continuations before admission."""

import argparse
import json
from collections import defaultdict
from pathlib import Path

import frontier_trials as ft
import geo_panel as ep
from construct_spectral_graph import MODELS, Landscape
from construct_spectral_model import CAPS, HIST, features, fit, history, holdout
from directed_geometry import check
from frontier_actions import digest
from phase_tie_repair import snapshot
from survive_predict import read_rows

SEED = 7719313
ARMS = ("ordered", "lookahead", "wide")
PLAN = {
    "chart": "All 592 historical immediate admissions tracked the donor price. Forecast zero extra on every arm. Score each residual separately, keep zero targets.",
    "proof": "Fit three signed floor changes at 3M,12M,48M vs ordered on 28 archived paired words. One unit of weight per founder, level-free RMS scaled ridge 1. Include unchanged-floor control. Grade both diagonals where available.",
    "future": "At each proposal tree enumerate exact strict binary nearest-neighbor gains over two steps. The first step value is gain + best successor plus estimated tail from second and third best successor. Graph uses common new named splits across first actions. Compare direct tail, half raw normalized propagation, half 2 lambda/(1+lambda), same filter after permuting first-action adjacency. Compare four later rounds in the independent policy panel when available.",
    "novel": "For each fresh founder consider one wide continuation whose projected next two moves differ across selectors. Prefer spectral-direct disagreements, then spectral vs no-tail two-step disagreements, then lexical representative. At most eight founders, ranked by the same criteria. Keep all distinct donors selected by the four models, greedy and exact two-step. Grade ties, donor and later outcomes under identical restarts. One donor from this checkpoint, four further two-job rounds, seed 788039, 3M proof work, independent replay. Exploratory, selected on disagreement.",
}


def shape_id(t):
    return ep.sha(ep.encode(t))


def nominate(groups, known):
    per_case = defaultdict(list)
    for (case, candidate), pair in groups.items():
        modes = pair["wide"]["offers"]
        ids = {m: shape_id(v[1]) for m, v in modes.items()}
        if len(set(ids.values())) < 2:
            continue
        key = (ids["spectral"] == ids["direct"], ids["spectral"] == ids["two"])
        per_case[case].append((key, candidate))
    eligible = sorted((min(v)[0], case, min(v)[1]) for case, v in per_case.items())
    nominations = []
    for _, case, name in eligible[:8]:
        r = groups[case, name]["wide"]
        for method, (forecast, tree, gain) in r["offers"].items():
            nominations.append(
                {
                    "case": case,
                    "candidate_id": name,
                    "selection": method,
                    "cost": r["cost"] - gain,
                    "estimated": forecast,
                    "shape": shape_id(tree),
                    "outside_donor_menu": shape_id(tree) not in known[case],
                    "tree": tree,
                }
            )
    return nominations, len(eligible)


def measure(q, inputs):
    tables = {}
    groups = defaultdict(dict)
    known = defaultdict(set)
    excluded = []
    for r in read_rows(q / "panel/donors.tsv"):
        case, name, mode = r["case"], r["candidate_id"], r["mode"]
        if mode not in ARMS or r["status"] not in ("offered", "skip"):
            excluded.append([case, name, mode, r["status"]])
            continue
        path = Path(r["donor"]) if r["donor"] else Path(r["snapshot"]) / "witness.pb"
        inputs[str(path)] = digest(path)
        shape, _, score = snapshot(path)
        if r["donor"]:
            check(
                r["donor_sha256"] == digest(path) and score == int(r["terminal"]),
                "donor price or SHA",
            )
        else:
            check(score == int(r["start"]), "skipped donor")
        known[case].add(shape_id(shape))
        key = case, shape
        if key not in tables:
            l = Landscape(ft.data(f"literal-{SEED}/{case}"))
            check(l.score(shape) == score, "packed price mismatch")
            tables[key] = l.features(shape)
        offers, common = tables[key]
        check(mode not in groups[case, name], "duplicate mode")
        groups[case, name][mode] = {
            "cost": score,
            "offers": offers,
            "common": common,
            "donor": shape_id(shape),
            "x": features(score, offers, common),
            "status": r["status"],
        }
    for key in list(groups):
        if set(groups[key]) != set(ARMS):
            excluded.append([*key, "incomplete", sorted(groups[key])])
            del groups[key]
    return groups, known, excluded


def predict(groups, beta):
    rows = []
    for (case, name), menu in sorted(groups.items()):
        for mode, r in menu.items():
            for model in MODELS:
                x = r["x"][model] - menu["ordered"]["x"][model]
                proof = x @ beta[model]
                rows.append(
                    {
                        "case": case,
                        "candidate_id": name,
                        "method": mode,
                        "model": model,
                        "status": r["status"],
                        "cost": r["cost"],
                        "donor": r["donor"],
                        "chart": 0,
                        "moves": int(r["common"][0]),
                        "two": int(r["common"][-1]),
                        "chosen": shape_id(r["offers"][model][1]),
                        "two_choice": shape_id(r["offers"]["two"][1]),
                        "greedy_choice": shape_id(r["offers"]["greedy"][1]),
                        "chosen_gain": r["offers"][model][2],
                        "future": r["offers"][model][0],
                        **{
                            f"shift_{k}": round(float(v), 9)
                            for k, v in zip(CAPS, proof, strict=True)
                        },
                    }
                )
    return rows


def freeze(q, verify):
    root = q / "spectral"
    launch = json.loads((q / "schedule/producer/start.json").read_bytes())
    plan = root / "plan.json"
    check(launch[str(plan)] == digest(plan), "missing initial design")
    sample, inputs = history(q.parent / HIST)
    beta = fit(sample)
    path = q / "panel/donors.tsv"
    inputs.update(
        {
            str(f): digest(f)
            for f in (
                path,
                plan,
                q / "panel/snapshots.tsv",
                q / "schedule/producer/start.json",
            )
        }
    )
    groups, known, excluded = measure(q, inputs)
    nominees, eligible = nominate(groups, known)
    files = {
        "predictions.tsv": ep.tsv(predict(groups, beta)),
        "training.tsv": ep.tsv(holdout(sample)),
        "nominations.json": ep.encode(nominees),
    }
    meta = {
        "seed": SEED,
        "inputs": inputs,
        "plan": PLAN,
        "menus": len(groups),
        "excluded": excluded,
        "contest_founders": eligible,
        "beta": {k: v.tolist() for k, v in beta.items()},
        "source": ep.pins(
            ep.SOURCE,
            [
                "construct_spectral.py",
                "construct_spectral_graph.py",
                "construct_spectral_model.py",
                "next_paid_quartet.py",
                "response_intervene_bits.py",
                "phase_tie_repair.py",
                "frontier_trials.py",
            ],
        ),
        "files": {k: ep.sha(v) for k, v in files.items()},
    }
    files["freeze.json"] = ep.encode(meta)
    ep.publish(root, files, verify)
    print(
        "sealed",
        digest(root / "freeze.json"),
        "menus",
        len(groups),
        "excluded",
        len(excluded),
        "eligible contests",
        eligible,
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    freeze(args.archive.resolve(), args.check)
