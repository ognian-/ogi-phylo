"""Exploratory conditional forecasts after one pair, using only pair-one traces."""

import argparse
from pathlib import Path

import frontier_trials as ft
import geo_panel as ep
import numpy as np
from construct_spectral_graph import Landscape
from frontier_actions import digest, ledger, require
from phase_tie_repair import snapshot
from shift_spectral_data import HISTORY, SEED
from shift_spectral_graph import clades, incidence, message, select
from survive_predict import read_rows

CAP = 50_000_000
TRAIN = range(SEED - 4, SEED)
TARGETS = ("residual", "work_m", "paths", "path_gain", "affordable")
METHODS = ("clock", "trace", "direct", "spectral", "shuffle")


def geometric(graph, initial, t):
    recent = clades(t) - clades(initial)
    edges = graph.moves(t)
    band, probe = select(edges)
    rows = band + probe
    gains = np.array([edges[k][0] for k in rows], float)
    children = [graph.moves(edges[k][1]) for k in rows]
    labels = sorted(set().union(*children))
    a = np.zeros((len(rows), len(labels)))
    reply = np.zeros_like(a)
    for i, menu in enumerate(children):
        first = edges[rows[i]][1]
        new = clades(first) - clades(t)
        for j, k in enumerate(labels):
            if k not in menu:
                continue
            gain, y = menu[k]
            # Measure branch retention and contact with newly admitted clades.
            kept = clades(y)
            carried = int(new <= kept)
            fresh = clades(y) - clades(first)
            contact = int(any(bool(c & d) for c in fresh for d in recent))
            a[i, j] = gain * (1 + carried + contact)
            reply[i, j] = gain
    _, op, shuffle = incidence(a)
    no = a > 0
    pair = gains + reply.max(axis=1, initial=0)
    base = [
        len(recent),
        sum(map(len, recent)),
        len(edges),
        int(no.sum()),
        int(gains.max(initial=0)),
        int(pair.max(initial=0)),
    ]
    features = {
        m: base + message(z, reply, no, gains)
        for m, z in (
            ("direct", np.ones_like(a)),
            ("spectral", op),
            ("shuffle", shuffle),
        )
    }
    return features


def prefix(seed, case, arm, admission, run, inputs):
    end = run / "search-000000"
    before = admission / "witness.pb"
    after = end / "witness.pb"
    for f in (before, after, end / "LEDGER.jsonl"):
        inputs[str(f)] = digest(f)
    initial, basis, start = snapshot(before)
    t, other, score = snapshot(after)
    events = ledger(end)
    jobs = [j for j in events if j["event"] == "enrichment-job"]
    (state,) = [j for j in events if j["event"] == "plateau-snapshot"]
    work = sum(j["work"] for j in jobs)
    require(
        basis == other
        and state["jobs"] == len(jobs) == 2
        and state["producer_work"] == work
        and jobs[0]["input_TOTAL"] == start,
        "prefix",
    )
    graph = Landscape(ft.data(f"literal-{seed}/{case}"))
    require(graph.score(t) == score, "prefix price")
    x = geometric(graph, initial, t)
    calls = sum(j["kind"] == "paths" for j in jobs)
    cursor = state["menu_cursor"]
    clock = [cursor, calls, max(0, CAP - work) / CAP]
    trace = [*clock, start - score, work / CAP]
    for key in (
        "offers",
        "candidate_quotes",
        "pair_eligible",
        "path_nominated",
        "path_joins",
        "repair_strict",
        "repair_duplicates",
    ):
        trace.append(sum(j.get(key, 0) for j in jobs))
    return {
        "case": case,
        "seed": seed,
        "arm": arm,
        "start": start,
        "score": score,
        "spent": work,
        "paths": calls,
        "cursor": cursor,
        "recent": x["direct"][0],
        "x": {"clock": clock, "trace": trace, **{m: trace + v for m, v in x.items()}},
    }


def target(run, score, spent):
    jobs = []
    available = 0
    total = spent
    final = score
    for i in range(1, 4):
        folder = run / f"search-{i:06}"
        chunk = [j for j in ledger(folder) if j["event"] == "enrichment-job"]
        require(len(chunk) == 2 and chunk[0]["input_TOTAL"] == final, "late jobs")
        jobs.extend(chunk)
        total += sum(j["work"] for j in chunk)
        _, _, final = snapshot(folder / "witness.pb")
        if total <= CAP:
            available = score - final
    gains = [j["input_TOTAL"] for j in jobs] + [final]
    path_gains = [
        gains[i] - gains[i + 1] for i, j in enumerate(jobs) if j["kind"] == "paths"
    ]
    return [
        score - final,
        (total - spent) / 1e6,
        int(bool(path_gains)),
        sum(path_gains),
        available,
    ]


def fit(train, test, m):
    x = np.array([r["x"][m] for r in train], float)
    y = np.array([r["y"] for r in train], float)
    mu = x.mean(0)
    scale = x.std(0)
    scale[scale < 1e-8] = 1
    z = (x - mu) / scale
    b = np.linalg.solve(z.T @ z + 25 * np.eye(z.shape[1]), z.T @ (y - y.mean(0)))
    return (
        np.clip(y.mean(0) + (test["x"][m] - mu) / scale @ b, 0, y.max(0))
        .round(8)
        .tolist()
    )


def prepare(q, check):
    root = q / "spectral"
    values = []
    inputs = {}
    for seed in TRAIN:
        folder = q.parent / HISTORY / "policy" / str(seed)
        roster = folder / "history.tsv"
        inputs[str(roster)] = digest(roster)
        for r in read_rows(roster):
            if r["method"] != "wide":
                continue
            run = folder / r["case"] / "wide/run"
            entry = prefix(
                seed, r["case"], "ordinary", run / r["admission"], run, inputs
            )
            entry["y"] = target(run, entry["score"], entry["spent"])
            values.append(entry)
    fresh = []
    for r in read_rows(q / "policy/roster.tsv"):
        case = r["case"]
        if case == "test-000":
            continue
        for arm in ("ordinary", "advance"):
            run = q / "policy/runs" / case / arm / "run"
            entry = prefix(SEED, case, arm, run / "grammar-000000", run, inputs)
            if arm == "ordinary":
                entry["pred"] = {m: fit(values, entry, m) for m in METHODS}
            fresh.append(entry)
    require(len(values) == 256 and len(fresh) == 126, "late coverage")
    files = {
        "inputs": inputs,
        "training": values,
        "fresh": fresh,
        "script": digest(Path(__file__)),
        "scope": "Exploratory. Historical ordinary predicts ordinary late response. Exclude first fresh case inspected for schema. For immediate paths use separate fresh leave-one-founder-out after release. Producer cap 50M. Zero affordable remaining if already over cap.",
    }
    ep.publish(root, {"conditional.json": ep.encode(files)}, check)
    print(digest(root / "conditional.json"))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    prepare(args.archive.resolve(), args.check)
