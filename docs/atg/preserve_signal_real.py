"""Audit only the never-before-priced derivations on actual two-job publications."""

import argparse
import time
from pathlib import Path

from bundles_probe import compressed
from preserve_signal import (
    TEST,
    TRAIN,
    digest,
    ft,
    ledger,
    native,
    outcomes,
    prior,
    read_rows,
    require,
    rights,
    table,
)
from preserve_signal_delta import Delta


def ledger_prices(r, tips, tip, weights, index_in_run=0):
    path = Path(r["folder"]) / f"search-{index_in_run:06d}"
    current = rights(native(Path(r["snapshot"]) / "source.pb"), tips)
    incumbent = int(r["admission"])
    rows = []
    for event in ledger(path):
        if event["event"] != "enrichment-offer" or not event.get("settled"):
            continue
        donor = Path(event["path"])
        require(
            event["admitted"]
            and donor.parent == path
            and incumbent == event["start_TOTAL"],
            "unexpected paid event",
        )
        candidate = rights(native(donor), tips)
        index = Delta(current, candidate)
        cost = index.prices(tip, weights)
        cached = min(incumbent, event["TOTAL"])
        score = min(cached, int(cost.min(initial=cached)))
        require(score == event["settled_TOTAL"], ("price", path, event, score))
        require(index.count[None].get(1, 0) == 1, "candidate already present")
        rows.append(
            {
                "case": r["case"],
                "arm": r["arm"],
                "step": len(rows) + 1,
                "offer_sha": digest(donor),
                "input": incumbent,
                "literal": event["TOTAL"],
                "score": score,
                "skipped": index.total - index.mixed,
                "mixed": index.mixed,
                "total": index.total,
                "reused_states": len(index.count) - len({u for u, _ in index.priced}),
                "ties": int((cost == cached).sum()),
                "better": int((cost < cached).sum()),
                "surplus": cached - score,
            }
        )
        incumbent = score
        current = current | candidate
    require(
        incumbent == int(r["job2"])
        and current == rights(native(path / "source.pb"), tips),
        "terminal state differs",
    )
    return rows


def fresh(root):
    data = {(r["case"], r["arm"]): r for r in read_rows(root / "rights/native.tsv")}
    inputs = read_rows(root / "rights/roster.tsv")
    for r in inputs:
        u = data[r["case"], r["arm"]]
        r.update(
            folder=str(Path(u["folder"]) / "run"),
            job2=u["job2"],
            producer=u["producer"],
        )
    return inputs


def run(root, training, check=False):
    started = time.process_time()
    out = root / "signal"
    seed = TRAIN if training else TEST
    rows = prior(root) if training else fresh(root)
    src = out / ("train.tsv" if training else "predictions.tsv")
    records = {(r["case"], r["arm"]): r for r in read_rows(src)}
    audits = []
    totals = []
    for r in rows:
        c = r["case"]
        if r["arm"] not in ("thin", "broad"):
            continue
        obs = records[c, r["arm"]]
        require(
            obs["bank"] == digest(Path(r["snapshot"]) / "source.pb")
            and obs["witness"] == digest(Path(r["witness"])),
            "input mismatch",
        )
        tips, tip, weights = compressed(ft.data(f"literal-{seed}/{c}"))
        offers = ledger_prices(r, tips, tip, weights)
        audits.extend(offers)
        result = outcomes(
            Path(r["folder"]),
            int(obs["paths"]),
            int(r["admission"]),
            tips,
            int(r["job2"]),
            int(r["producer"]),
        )
        require(
            result["residual"] == sum(v["mixed"] for v in offers)
            and result["surplus"] == sum(v["surplus"] for v in offers),
            "coverage mismatch",
        )
        totals.append(
            {
                "case": c,
                "arm": r["arm"],
                **result,
                "ties": sum(v["ties"] for v in offers),
                "better": sum(v["better"] for v in offers),
            }
        )
    label = "old" if training else "fresh"
    for suffix, data in (("coverage", audits), ("actual", totals)):
        dst = out / f"{label}-{suffix}.tsv"
        table(dst, data, check=check or dst.exists())
    print(label, len(totals), len(audits), time.process_time() - started, flush=True)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("root", type=Path)
    cli.add_argument("--train", action="store_true")
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.root.resolve(), args.train, args.check)
