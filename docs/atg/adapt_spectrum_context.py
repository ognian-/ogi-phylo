"""Conditional audit of frozen word-level forecasts on realized arrivals.

The arrival bytes are read here only after native execution. Reconstruct the
same forecast using the historical fit, integrate it, require agreement with
the decision lock, then index a single scenario. No decision is replaced.
"""

import argparse
import json
from pathlib import Path

import numpy as np

import adapt_spectrum as fit
import adapt_spectrum_grade as grade
import adapt_spectrum_menu as menu
import adapt_spectrum_word as word
import geo_panel as ep
import survive_predict as sp
from directed_geometry import check
from diverge_labels_prefix import named_topology
from flow_lineage import topology
from response_intervene_grade import decode_scenario


def predict(q, f, proxy):
    prior = q.parent / menu.PRIOR
    before = fit.read(prior / "intervene/preview.npz")
    arrays = {k: np.concatenate([before[k], proxy[k]]) for k in before}
    pure = fit.stage_y(prior / fit.TRAIN_FILES[-2], fit.TR)
    mixed = fit.stage_y(prior / fit.TRAIN_FILES[-1], fit.MIX)
    old = sp.read_rows(prior / fit.TRAIN_FILES[0])
    ids = {
        (r["case"], r["candidate_id"]): int(r["scenarios"].split(",")[0]) for r in old
    }
    realized = np.array([ids[f"test-{n:03}", "hold"] for n in range(fit.MIX)])
    keys = {
        "direct": ["direct"],
        "raw": ["direct", "raw"],
        "spectral": ["direct", "raw", "spectral"],
        "shuffle": ["direct", "raw", "shuffle"],
    }
    n = fit.SCOPES["producer"]
    path = proxy["scores"][:n, :, :, -1]
    result = {"law": path[:, :, [-1]] - path}
    for model, raw in word.forecasts(
        arrays, mixed - pure[: fit.MIX], realized, fit.TR, keys, fit.shuffled
    ):
        result[model] = np.round(raw[:n], 9)
    for name, value in result.items():
        w = proxy["weights"][:n]
        g, p, j, _ = grade.extract(f, "producer", name)
        for actual, forecast in [
            (g, value),
            (p, value > 0),
            (j, np.maximum(value[:, :, fit.I], value[:, :, fit.J])),
        ]:
            rebuilt = np.einsum("ns,nsa->na", w, forecast)
            check(
                np.allclose(actual, rebuilt, rtol=0, atol=1e-8), "lost frozen marginals"
            )
    return result


def lookup(q, proxy, y):
    base = q / "fresh/physical"
    n = fit.SCOPES["producer"]
    rows = sp.read_rows(q / "spectrum/cases.tsv")
    used = []
    evidence = []
    for i, raw in enumerate((base / "test.jsonl").read_bytes().splitlines()[:n]):
        record = ep.capture((base, menu.SEED, json.loads(raw)))
        case = record["row"]["case"]
        check(
            rows[i]["literals"] == ep.sha(ep.encode(record["literals"])),
            "input literals",
        )
        suffix = (base / "inputs" / case / "4.pb").read_bytes()
        idx = decode_scenario(record, suffix, False)
        used.append(idx[0])
        codes = proxy["codes"][i, idx[0]]
        check(
            (proxy["codes"][i, idx] == codes[None]).all(),
            "inconsistent duplicate donors",
        )
        profile = proxy["scores"][i, idx[0]]
        labels = {}
        for a, name in enumerate(sp.ALL):
            run = q / "schedule/producer/actions/held/runs" / case / name / "run"
            ordinal = 3 + len(
                next(t["paths"] for t in record["row"]["candidates"] if t["id"] == name)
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
            check(
                ep.sha(witness) == receipt["witness_sha256"], "invalid witness digest"
            )
            actual = topology(witness)[1]
            word_id = codes[a]
            if actual != named_topology(record["data"], codes[a]):
                if not labels:
                    labels = {named_topology(record["data"], v): v for v in range(512)}
                word_id = labels[actual]
            evidence.append(
                {
                    "case": case,
                    "candidate_id": name,
                    "donor": ep.sha(suffix),
                    "scenarios": ",".join(map(str, idx)),
                    "word": codes[a],
                    "actual_word": word_id,
                    "actual_arrival": y["arrival"][i, a],
                    "actual_2": y["search1"][i, a],
                    "actual_4": y["search2"][i, a],
                    **{f"job{t}": v for t, v in enumerate(profile[a])},
                    "job8": y["search4"][i, a],
                }
            )
    return np.array(used), evidence


def contrasts(q, verify):
    f, proxy = grade.load(q)
    y = grade.panel_data(q, "producer", proxy)
    estimates = predict(q, f, proxy)
    realized, evidence = lookup(q, proxy, y)
    index = np.arange(len(realized))
    observed = y["search4"][:, [-1]] - y["search4"]
    selected = np.array([r["actual_word"] for r in evidence]).reshape(len(index), -1)
    preview = proxy["scores"][index, realized]
    i, j = fit.I, fit.J
    same = selected[:, i] == selected[:, j]
    equal = (preview[:, i] == preview[:, j]).all(2)
    same_y = observed[:, i] == observed[:, j]
    pure = y["search2"][:, [-1]] - y["search2"]
    switch = (observed > 0) != (pure > 0)
    panels = []
    scores = {}
    for mode, cube in estimates.items():
        forecasts = cube[index, realized]
        errors = (forecasts - observed)[:, : sp.H]
        picks = np.where(forecasts.max(1) > 0, forecasts.argmax(1), sp.H)
        summaries = {
            "mse": np.mean(errors**2, 1),
            "mae": np.mean(abs(errors), 1),
            "sign_errors": ((forecasts > 0) != (observed > 0)).sum(1),
            "recovered": (switch & ((forecasts > 0) == (observed > 0))).sum(1),
            "regret": observed.max(1) - observed[index, picks],
        }
        scores[mode] = summaries
        panels.append(
            {
                "model": mode,
                **{
                    k: (v.mean() if k in ("mse", "mae") else v.sum())
                    for k, v in summaries.items()
                },
            }
        )
    pairs = []
    sample = np.random.default_rng(8155).integers(
        len(realized), size=(5000, len(realized))
    )
    for a, b in (
        ("word_spectral", "word_raw"),
        ("word_spectral", "word_shuffle"),
        ("word_spectral", "word_direct"),
        ("word_spectral", "law"),
        ("word_direct", "law"),
    ):
        for k, u in scores[a].items():
            diff = scores[b][k] - u
            if k in ("mse", "mae"):
                diff = diff / len(realized)
            lo, hi = np.quantile(diff[sample].sum(1), [0.025, 0.975])
            pairs.append(
                {
                    "challenger": a,
                    "base": b,
                    "metric": k,
                    "gain": diff.sum(),
                    "lo": lo,
                    "hi": hi,
                }
            )
    info = {
        "branches": len(evidence),
        "word_errors": int(sum(v["actual_word"] != v["word"] for v in evidence)),
        "job4_errors": int(sum(v["job4"] != v["actual_4"] for v in evidence)),
        "word_alias": int(same.sum()),
        "word_alias_diff": int((same & ~same_y).sum()),
        "price_alias_distinct": int((equal & ~same).sum()),
        "price_alias_diff": int((equal & ~same & ~same_y).sum()),
        "switches": int(switch.sum()),
        "changed": int((observed != pure).sum()),
        "hashes": ep.pins(
            q, ["spectrum/freeze.json", "schedule/producer/actions/held.tsv"]
        ),
        "source": ep.pins(
            ep.SOURCE,
            [
                "adapt_spectrum_context.py",
                "adapt_spectrum_grade.py",
                "response_intervene_grade.py",
            ],
        ),
    }
    files = {
        f"{k}.tsv": ep.tsv(v)
        for k, v in (("evidence", evidence), ("profiles", panels), ("contrasts", pairs))
    }
    info["files"] = {k: ep.sha(v) for k, v in files.items()}
    files["report.json"] = ep.encode(info)
    ep.publish(q / "spectrum/context", files, verify)
    print(info)
    print(files["profiles.tsv"].decode())


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("q", type=Path)
    cli.add_argument("--verify", action="store_true")
    args = cli.parse_args()
    contrasts(args.q.resolve(), args.verify)
