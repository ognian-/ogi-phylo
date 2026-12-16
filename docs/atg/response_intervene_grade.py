"""Honest evaluation and post-lock conditional checks of the intervention panel."""

import argparse
import json
from concurrent.futures import ProcessPoolExecutor
from itertools import combinations
from pathlib import Path
from unittest.mock import patch

import numpy as np

import diverge_donor
import diverge_exact
import diverge_grade as dg
import geo_panel as ep
import response_intervene as model
import survive_predict as sp
from directed_geometry import check
from diverge_labels_prefix import named_topology
from flow_lineage import topology
from geo_hull import Messages
from realize_geometry import literal, rights

H = sp.H
STAGES = ("arrival", "search1", "search2", "search3", "search4")
WORK = ("work", "proof_work", "verify_work", "producer_work", "solve_cpu", "check_cpu")
PANELS = {"oracle": model.SIZE, "triple": 32, "producer": 32}
CONTRASTS = [
    ("gate_partners", "gate_direct"),
    ("tie_spectral", "tie_partners"),
    ("gate_available", "gate_snapshot"),
    ("gate_activity", "gate_available"),
    ("gate_partners", "gate_activity"),
    ("gate_spectral", "gate_partners"),
    ("gate_spectral", "gate_shuffle"),
    ("tie_spectral", "tie_shuffle"),
    ("free_spectral", "free_partners"),
    ("free_spectral", "free_shuffle"),
    ("free_partners", "free_direct"),
    ("free_direct", "greedy"),
    ("gate_depth4", "gate_partners"),
    ("gate_depth4", "greedy"),
    ("tie_depth4", "tie_partners"),
    ("force_depth4", "greedy"),
    ("free_depth4", "gate_depth4"),
    ("free_depth4", "tie_depth4"),
    ("free_depth4", "free_depth0"),
    ("free_depth4", "free_depth1"),
    ("free_depth4", "free_depth2"),
    ("free_depth4", "free_depth3"),
    ("free_depth4", "free_risk"),
    ("free_depth4", "free_direct"),
    ("free_depth4", "free_spectral"),
    ("free_depth4", "greedy"),
    ("free_depth4", "hold"),
]


def triple(prefix, bank):
    """Post-lock diagnostic with a known three-flip law. Refit nothing."""
    seen = [0, 0]
    for v in prefix:
        seen[v.r] |= rights(v.bits)
    probes = []
    for r in range(2):
        template = next(t for t in prefix if t.r == r)
        missing = seen[1 - r] & ~seen[r]
        triples = list(
            combinations([i for i in range(8) if missing & (3 << (2 * i))], 3)
        )
        for slots in triples:
            bits = template.bits ^ sum(1 << i for i in slots)
            free = (1 << bank.states[r, bits]).astype(np.uint8).tobytes()
            for graft, genome in ((True, template.genome), (False, free)):
                probes.append((r, bits, genome, graft, 0.25 / len(triples)))
    return probes


def decode_scenario(record, raw, altered):
    _, x, prefix, _ = ep.decode(record)
    donor = literal(raw, x)
    law = triple if altered else diverge_donor.scenarios
    probes = law(prefix, Messages(x))
    indices = [
        s
        for s, (r, b, k, _, _) in enumerate(probes)
        if (r, b, k) == (donor.r, donor.bits, donor.genome)
    ]
    check(len(indices) in (1, 2), "suffix outside its law")
    return indices


def conditional(root, panel, records, current, table):
    """Locate the donor only after grading. Every branch must receive its bytes."""
    if panel == "triple":
        # Exploratory transfer diagnostic generated after opening the panel.
        with patch.object(diverge_exact, "scenarios", triple):
            data = [model.forecast(r) for r in records]
            w, c, s = (np.stack(v) for v in zip(*data, strict=True))
    else:
        n = len(records)
        w, c, s = (current[k][:n] for k in ("weights", "codes", "scores"))
    rows = []
    for i, r in enumerate(records):
        case = r["row"]["case"]
        inputs = root / ("schedule/triple" if panel == "triple" else "fresh")
        suffix = (inputs / "physical/inputs" / case / "4.pb").read_bytes()
        idx = decode_scenario(r, suffix, panel == "triple")
        code = c[i, idx[0]]
        check((c[i, idx] == code[None, :]).all(), "inconsistent duplicate donors")
        for a, name in enumerate(sp.ALL):
            run = root / "schedule" / panel / "actions/held/runs" / case / name / "run"
            ordinal = 3 + len(
                next(t["paths"] for t in r["row"]["candidates"] if t["id"] == name)
            )
            check(
                (run / f"donor-{ordinal:06}.pb").read_bytes() == suffix,
                "different donor",
            )
            commits = [
                e
                for line in (run / "LEDGER.jsonl").read_text().splitlines()
                if (e := json.loads(line))["event"] == "commit"
            ]
            receipt = commits[-5]
            witness = (run / receipt["snapshot"] / "witness.pb").read_bytes()
            branch = table[case, name]
            check(
                ep.sha(witness) == receipt["witness_sha256"] == branch["arrival_sha"],
                "witness",
            )
            observed = topology(witness)[1]
            predicted = named_topology(r["data"], code[a])
            rows.append(
                {
                    "case": case,
                    "candidate_id": name,
                    "donor": ep.sha(suffix),
                    "scenarios": ",".join(map(str, idx)),
                    "word": code[a],
                    "same_topology": int(observed == predicted),
                    **{
                        key: int(s[i, idx[0], a, j]) - int(branch[key])
                        for j, key in enumerate(STAGES)
                    },
                }
            )
    return rows, w, c, s


def tables(root, panel, cases, early):
    base = root / "schedule" / panel
    check(
        json.loads((base / "start.json").read_text())["intervention"]
        == ep.sha((root / "intervene/freeze.json").read_bytes()),
        "late lock",
    )
    raw = sp.read_rows(base / "actions/held.tsv")
    table = {(r["case"], r["candidate_id"]): r for r in raw}
    keys = [(k, a) for k in cases for a in sp.ALL]
    check(
        len(raw) == len(table) == len(keys) and set(table) == set(keys),
        "incomplete outcome panel",
    )

    def field(name, typ=int):
        return np.array([table[key][name] for key in keys], dtype=typ).reshape(
            len(cases), -1
        )

    check(
        np.all(field("prefix") == field("prefix")[:, [-1]])
        and np.array_equal(field("prefix")[:, :H] - field("action")[:, :H], early)
        and np.array_equal(field("action")[:, H], field("prefix")[:, H]),
        "mismatched branches",
    )
    y = {
        k: field(k, float if k.endswith("_cpu") else int)
        for k in ("action", *STAGES, *WORK)
    }
    check(
        np.array_equal(field("literal"), y["search4"])
        and np.array_equal(field("score"), y["search4"])
        and np.all(field("proof_work") + field("verify_work") <= field("work")),
        "bad totals",
    )
    return table, y


def compare(totals, picks):
    n = len(totals["greedy"]["search4"])
    draws = np.random.default_rng(851403).integers(n, size=(4000, n))
    weights = np.stack([np.bincount(d, minlength=n) for d in draws])
    rows = []
    for a, b in CONTRASTS:
        diff = {k: totals[b][k] - totals[a][k] for k in totals[b]}
        finish = diff["search4"]
        rows.append(
            {
                "challenger": a,
                "base": b,
                "changed": (picks[a] != picks[b]).sum(),
                "won": (finish > 0).sum(),
                "lost": (finish < 0).sum(),
                "tied": (finish == 0).sum(),
                "omit_min": finish.sum() - finish.max(),
                "omit_max": finish.sum() - finish.min(),
                **{k: v.sum() for k, v in diff.items()},
                **dg.comparison(finish, weights),
            }
        )
    return rows


def decision(picks, y):
    idx = np.arange(len(y["search4"]))
    totals = {}
    best = y["search4"].min(1)
    rows = []
    for name, p in picks.items():
        z = totals[name] = {k: v[idx, p] for k, v in y.items()}
        regret = z["search4"] - best
        rows.append(
            {
                "policy": name,
                "submit": (p != H).sum(),
                "regret": regret.sum(),
                "hits": (regret == 0).sum(),
                "worst": regret.max(),
                **{k: v.sum() for k, v in z.items()},
            }
        )
    return rows, compare(totals, picks)


def diagnostic(preds, picks, early, scores):
    gain = scores[:, [H]] - scores[:, :H]
    greedy = picks["greedy"]
    gate = picks["gate_partners"]
    index = np.arange(len(scores))
    rows = []
    for k, v in preds.items():
        # All comparisons are against hold. "risk" predicts the sign only.
        if k == "risk":
            continue
        masks = {
            "all": np.ones_like(gain, bool),
            "greedy": np.arange(H) == greedy[:, None],
            "admitted": (gate[:, None] != H) & (early == early.max(1, keepdims=True)),
            "flat": early == 0,
        }
        for key, mask in masks.items():
            x, y = v[mask], gain[mask]
            if not len(y):
                continue
            rows.append(
                {
                    "model": k,
                    "scope": key,
                    "n": len(y),
                    "founders": mask.any(1).sum(),
                    "positive": (y > 0).sum(),
                    "negative": (y < 0).sum(),
                    "mean": y.mean(),
                    "forecast": x.mean(),
                    "rmse": np.sqrt(np.mean((x - y) ** 2)),
                    "mae": np.mean(abs(x - y)),
                    "auc": dg.auc(y > 0, x),
                    "strict_direction": (
                        np.sign(x[y != 0]) == np.sign(y[y != 0])
                    ).mean()
                    if (y != 0).any()
                    else None,
                }
            )
    hold = scores[:, H]
    on = scores[index, greedy]
    offer = np.where(early == early.max(1, keepdims=True), scores[:, :H], np.inf).min(1)
    minima = scores.min(1)
    return rows, {
        "perfect_hold_or_greedy": int(np.minimum(on, hold).sum()),
        "perfect_ties_at_gate": int(np.where(gate == H, hold, offer).sum()),
        "perfect_ties_forced": int(offer.sum()),
        "perfect_any": int(minima.sum()),
        "can_improve": int((minima < hold).sum()),
        "greedy_better": int((on < hold).sum()),
        "greedy_worse": int((on > hold).sum()),
    }


def probability(rows, weights, predictions, picks):
    """Retention of the joint donor across offers changes P(any improvement)."""
    scores = rows["search4"]
    n = len(scores)
    i = np.arange(n)
    truth = scores < scores[:, [-1]]
    possible = predictions < predictions[:, :, [H]]
    empirical = truth.any(1)
    scenario = possible.any(2)
    tests = {
        "any": (empirical, (weights * scenario).sum(1)),
        "independent_any": (
            empirical,
            1 - np.prod(1 - np.einsum("ij,ijk->ik", weights, possible), 1),
        ),
    }
    for model_key in (
        "greedy",
        "free_direct",
        "free_partners",
        "free_spectral",
        "free_depth4",
    ):
        k = picks[model_key]
        tests[model_key] = (truth[i, k], (weights * possible[i, :, k]).sum(1))
    return [
        {
            "event": name,
            "positive": obs.sum(),
            "probability": p.mean(),
            "brier": np.mean((p - obs) ** 2),
            "auc": dg.auc(obs, p),
        }
        for name, (obs, p) in tests.items()
    ]


def evaluate(q, panel, records, locked, verify):
    cases, early, pred, picks, preview = locked
    n = PANELS[panel]
    cases = cases[:n]
    early = early[:n]
    pred = {k: v[:n] for k, v in pred.items()}
    picks = {k: v[:n] for k, v in picks.items()}
    check([r["row"]["case"] for r in records[:n]] == cases, "case order")
    table, y = tables(q, panel, cases, early)
    trace, prob, codes, paths = conditional(q, panel, records[:n], preview, table)
    # This counterfactual distribution is a model check. Only the realized
    # suffix has a full set of verified native responses for its founder.
    expected = np.einsum("ij,ijk->ik", prob, paths[:, :, :, -1])
    if panel == "triple":
        extra = np.round(expected[:, [-1]] - expected[:, :H], 10)
        picks["posthoc_triple"] = np.where(extra.max(1) > 0, extra.argmax(1), H)
        pred["posthoc_triple"] = extra
    choices, contrasts = decision(picks, y)
    index = np.arange(n)
    for row in choices:
        x = picks[row["policy"]]
        row.update(
            model_expected_total=expected[index, x].sum(),
            model_expected_regret=(expected[index, x] - expected.min(1)).sum(),
        )
    fit, limits = diagnostic(pred, picks, early, y["search4"])
    limits.update(
        {
            "panel": panel,
            "branches": len(trace),
            "founders": n,
            "unique_words": sum(len(np.unique(v)) for v in codes),
            "topology_hits": sum(t["same_topology"] for t in trace),
            "hits": {k: sum(t[k] == 0 for t in trace) for k in STAGES},
            "model_prior_min": float(expected.min(1).sum()),
            "model_revealed_min": float((prob * paths[:, :, :, -1].min(2)).sum()),
            "primary": contrasts[:2],
        }
    )
    files = {
        f"{k}.tsv": ep.tsv(v)
        for k, v in {
            "choices": choices,
            "contrasts": contrasts,
            "fit": fit,
            "trace": trace,
            "chance": probability(y, prob, paths[:, :, :, -1], picks),
        }.items()
    }
    limits["inputs"] = ep.pins(
        q,
        [
            "intervene/freeze.json",
            f"schedule/{panel}/actions/held.tsv",
            f"schedule/{panel}/start.json",
        ],
    )
    limits["outputs"] = {k: ep.sha(v) for k, v in files.items()}
    limits["source"] = ep.pins(
        ep.SOURCE,
        ["response_intervene_grade.py", "flow_lineage.py", "diverge_grade.py"],
    )
    files["summary.json"] = ep.encode(
        json.loads(json.dumps(limits, default=lambda v: v.item()))
    )
    ep.publish(q / "intervene" / panel, files, verify)
    print(files["summary.json"].decode())


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--panel", choices=list(PANELS))
    cli.add_argument("--verify", action="store_true")
    args = cli.parse_args()
    root = args.archive.resolve()
    data = model.load(root)
    with ProcessPoolExecutor(2) as pool:
        rec = model.fresh(root, pool, model.SEED)
    for p in [args.panel] if args.panel else PANELS:
        evaluate(root, p, rec, data, args.verify)
