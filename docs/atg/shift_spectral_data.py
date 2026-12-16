"""Reconstruct prior producer increments and conditional geometry from sealed prefixes."""

from pathlib import Path

import frontier_trials as ft
from frontier_actions import digest, ledger, require
from phase_tie_repair import snapshot
from shift_spectral_graph import describe
from survive_predict import read_rows

SEED = 7719314
HISTORY = "atg-construct.Ds7nvgQZ"
MENU = [
    "pure0",
    "paid0",
    "repair0",
    "paid1",
    "repair1",
    "regional0",
    "paid2",
    "repair2",
]


def capture(inputs, folder, checkpoint, seed, case):
    p = folder / "import/witness.pb"
    z = checkpoint / "witness.pb"
    inputs.update({str(f): digest(f) for f in (p, z)})
    initial, basis, _ = snapshot(p)
    t, b, current = snapshot(z)
    require(basis == b, "mismatched observations")
    x = ft.data(f"literal-{seed}/{case}")
    features, audit = describe(x, initial, t)
    return {
        "case": case,
        "seed": seed,
        "score": current,
        "features": features,
        "audit": audit,
    }


def training(q, inputs):
    result = []
    for seed in range(SEED - 4, SEED):
        src = q.parent / HISTORY / "policy" / str(seed)
        path = src / "history.tsv"
        inputs[str(path)] = digest(path)
        for r in read_rows(path):
            if r["method"] != "wide":
                continue
            folder = src / r["case"] / "wide/run"
            checkpoint = folder / r["admission"]
            item = capture(inputs, folder, checkpoint, seed, r["case"])
            require(
                item["score"] == int(r["arrival"])
                and digest(checkpoint / "witness.pb") == r["witness_sha"],
                "wrong history",
            )
            jobs = []
            for n in range(4):
                base = folder / f"search-{n:06}"
                file = base / "LEDGER.jsonl"
                inputs[str(file)] = digest(file)
                jobs.extend(e for e in ledger(base) if e["event"] == "enrichment-job")
            prices = [j["input_TOTAL"] for j in jobs] + [int(r["score"])]
            require(
                len(jobs) == 8
                and prices[0] == item["score"]
                and sum(j["work"] for j in jobs) == int(r["producer_work"]),
                "producer coverage",
            )
            item["jobs"] = [
                (j["kind"] + str(j["depth"]), prices[i] - prices[i + 1], j["work"])
                for i, j in enumerate(jobs)
            ]
            item["proof"] = (
                int(r["best_lower"]) - int(r["floor"])
                if r["floor"] and r["best_lower"]
                else None
            )
            result.append(item)
    require(len(result) == 256, "incomplete training")
    return result


def held(q, inputs):
    path = q / "policy/roster.tsv"
    inputs[str(path)] = digest(path)
    items = []
    for r in read_rows(path):
        checkpoint = Path(r["snapshot"])
        item = capture(inputs, checkpoint.parent, checkpoint, SEED, r["case"])
        require(
            item["score"] == int(r["admission"])
            and digest(checkpoint / "COMMIT.txt") == r["commit"],
            "different admission",
        )
        item["candidate_id"] = r["candidate_id"]
        items.append(item)
    require(
        len({i["case"] for i in items}) == len(items) == 64, "incomplete fresh panel"
    )
    return items
