"""Measure the frozen feature blocks. Verify packed and dense stage previews."""

import argparse
import json
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path
from time import process_time_ns

import numpy as np

import diverge_exact
import geo_panel as ep
import response_intervene as model
import response_intervene_bits as packed
import response_intervene_pure as dense
import survive_predict as sp
from directed_geometry import check


def historical(q):
    with ProcessPoolExecutor(2) as pool:
        rec, _ = model.historical(q, pool)
    labels = q.parent / model.PREVIOUS / "labels"

    def entries(suffix):
        return {
            (r["uid"], r["candidate_id"]): r
            for tag in ("train", "test")
            for r in sp.read_rows(labels / f"{tag}{suffix}.tsv")
        }

    observed = entries("")
    replay = entries("_replay")
    rows = []
    for r in rec:
        uid = r["uid"]
        idx = int(replay[uid, "hold"]["scenarios"].split(",")[0])
        _, codes = diverge_exact.outcomes(r)
        preview = packed.predict(r["data"], codes[[idx]])[0]
        for j, k in enumerate(sp.ALL):
            v = observed[uid, k]
            check(replay[uid, k]["match"] == "1", "unknown historical donor")
            rows.append(
                {
                    "uid": uid,
                    "candidate_id": k,
                    "code": codes[idx, j],
                    **{
                        stage: int(preview[j, h]) - int(v[stage])
                        for h, stage in enumerate(
                            ("arrival", "search1", "search2", "search3", "search4")
                        )
                    },
                }
            )
    return rows


def benchmark(folder, row, i):
    start = process_time_ns()
    rec = ep.capture((folder, model.SEED, json.loads(row)))
    t = process_time_ns()
    features = model.measure(rec)
    u = process_time_ns()
    w, codes = diverge_exact.outcomes(rec)
    v = process_time_ns()
    times = {"capture": t - start, "temporal": u - t, "donor": v - u}
    outputs = {}
    x = rec["data"]
    for key in ("packed", "dense") if i % 2 else ("dense", "packed"):
        t = process_time_ns()
        if key == "packed":
            outputs[key] = packed.predict(x, codes)
        else:
            outputs[key] = dense.predict(x, codes, np.ravel(ep.ft.scores(x)))
        u = process_time_ns()
        reduction = np.einsum("i,ij->j", w, outputs[key][:, :, -1])
        times[key] = u - t
        times[key + "_average"] = process_time_ns() - u
        check(np.isfinite(reduction).all(), "invalid margin")
    check(
        np.array_equal(outputs["dense"], outputs["packed"]), "packed preview mismatch"
    )
    return features, w, codes, outputs["packed"], times


def run(q, verify):
    archive = q / "intervene"
    cases, _, _, _, pred = model.load(q)
    with np.load(archive / "features.npz", allow_pickle=False) as a:
        feature = dict(a)
    rows = []
    src = q / "fresh/physical"
    manifest = (src / "test.jsonl").read_bytes()
    for i, raw in enumerate(manifest.splitlines()):
        f, w, codes, s, times = benchmark(src, raw, i)
        check(
            np.array_equal(w, pred["weights"][i])
            and np.array_equal(codes, pred["codes"][i])
            and np.array_equal(s, pred["scores"][i]),
            "sealed stages",
        )
        check(
            all(
                np.array_equal(np.round(v, 10), feature[k][model.HISTORY + i])
                for k, v in f.items()
            ),
            "sealed features",
        )
        rows.append(
            {
                "case": cases[i],
                "words": len(np.unique(codes)),
                "stage_scores": s.size,
                **times,
            }
        )
    check(len(rows) == model.SIZE, "founders")
    elapsed = ep.tsv(rows)
    h = historical(q)
    files = {"history.tsv": ep.tsv(h)}
    if verify:
        past = (archive / "timing.tsv").read_bytes()
        files["timing.tsv"] = past
    else:
        files["timing.tsv"] = elapsed
    info = {
        "counts": {
            "case": len(rows),
            "words": sum(r["words"] for r in rows),
            "stage_scores": sum(r["stage_scores"] for r in rows),
        },
        "history": {
            "branches": len(h),
            "discrepancies": {
                k: sum(r[k] != 0 for r in h)
                for k in ("arrival", "search1", "search2", "search3", "search4")
            },
        },
        "pins": ep.pins(archive, ["freeze.json"]),
        "source": ep.pins(
            ep.SOURCE, ["response_intervene_speed.py", "response_intervene_bits.py"]
        ),
        "files": {k: ep.sha(v) for k, v in files.items()},
    }
    files["timing.json"] = ep.encode(info)
    ep.publish(archive, files, verify)
    print(info)
    print({k: sum(r[k] for r in rows) / 1e9 for k in times})


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("q", type=Path)
    cli.add_argument("--verify", action="store_true")
    args = cli.parse_args()
    run(args.q.resolve(), args.verify)
