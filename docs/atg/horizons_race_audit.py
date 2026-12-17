"""Audit conditional join labels on complete, matched and physically priced forced pairs."""

import argparse
from pathlib import Path

from alternatives_rights import read_rows, verify_pins
from frontier_actions import digest, ledger, read, require, table
from futures_tail_fit import probe
from horizons_race_events import CLOCKS, cohort, key, paths, resolve
from horizons_race_fit import forecast
from horizons_race_history import compress, decode
from preserve_race_lock import seal
from reversals_race_grade import bindings
from stitches_rights import fee, owner

RESERVE = 4_000_000


def account(ancestors, trial, cap, files):
    folder = Path(trial["folder"])
    receipt = folder / "check.stdout"
    require(digest(receipt) == trial["receipt"], "wrong grade")
    files.append(receipt)
    start = sum(int(p["work"]) + int(p.get("charge", 0)) for p in ancestors) + int(
        ancestors[0]["generator"]
    )
    require(
        start == int(trial["spent"])
        and start + RESERVE + int(trial["limit"]) == cap
        and start + RESERVE + int(trial["work"]) == int(trial["total"]) <= cap,
        "unpaid path",
    )
    evidence = [*ancestors, trial]
    require(
        max(int(r.get("lower") or 0) for r in evidence)
        == int(trial["floor"])
        <= int(trial["price"])
        == min(int(r["price"]) for r in evidence)
        and any(
            r["folder"] == trial["issuer"]
            and int(r["lower"] or 0) == int(trial["floor"])
            for r in evidence
        ),
        "owner drift",
    )
    return {
        "price": int(trial["price"]),
        "floor": int(trial["floor"]),
        "retained": int(int(trial["floor"]) > int(trial["lower"] or 0)),
        "jobs": int(trial["jobs"]),
        "total": int(trial["total"]),
        "spent": start,
        "issuer": trial["issuer"],
        **{
            name: sum(int(r[name] or 0) for r in evidence)
            for name in ("producer", "proof_work", "verify", "other")
        },
    }


def mark(trial, row, files):
    folder = Path(trial["folder"])
    a = [
        e
        for e in ledger(folder / "run")
        if e["event"] == "commit" and e["reason"] == "search"
    ][:2]
    require(
        len(a) == 2 and a[-1]["jobs"] == 4 and trial["order"].startswith("01"),
        "truncated probes",
    )
    require(
        row["probes"] == [list(v) for v in probe(folder)]
        and row["pins"] == bindings(folder),
        "physical cursor mismatch",
    )
    files.append(folder / "run/LEDGER.jsonl")
    return [
        [
            q[k]
            for k in (
                "witness_sha256",
                "source_sha256",
                "total",
                "online_used",
                "generation",
                "jobs",
            )
        ]
        for q in a
    ]


def labels(h, check):
    root = h / "race"
    verify_pins(root / "lock.json")
    files = [root / "lock.json", Path(__file__).resolve()]
    design = decode(root / "design.json.gz")
    model = read(root / "model.json")
    p = [forecast(q, model) for q in design]
    for name, i in (("decisions", 0), ("joins", 1)):
        table(
            root / (name + ".tsv"),
            [entry for rows in p for entry in rows[i]],
            check=True,
        )
    costs = {key(r): r for r in read_rows(root / "cost.tsv")}

    def index(path):
        files.append(path)
        return {owner(r): r for r in read_rows(path)}

    starts = [
        index(h / "panel/rights" / (s + ".tsv")) for s in ("opening", "tbr", "label")
    ]
    results = []
    for period in CLOCKS:
        cap = 56_000_000 if period == 1 else 88_000_000
        d = cohort(h, period)
        trials = [index(d / f"live-{policy}.tsv") for policy in ("01", *paths(period))]
        for row in design:
            if row["period"] != period:
                continue
            k = owner(row)
            a, b, c = [m[k] for m in trials]
            ancestry = [m[k] for m in starts]
            fingerprints = mark(a, row, files)
            require(
                all(mark(r, row, files) == fingerprints for r in (b, c)),
                "chart prefix mismatch",
            )
            prefix = account(ancestry, a, cap, files)
            cost = costs[key(row)]
            bid = fee(int(cost["extract_ns"]) + int(cost["forecast_ns"]))
            require(int(cost["work"]) == bid, "unpriced forecast")
            outputs = []
            for trial, name in zip((b, c), paths(period), strict=True):
                require(
                    trial["policy"] == name
                    and name.startswith(trial["order"])
                    and int(trial["jobs"]) <= 2 * len(name),
                    "invalid continuation",
                )
                paid = account(ancestry, trial, cap, files)
                outcome = resolve(row, trial, files)
                outputs.append(
                    {
                        **paid,
                        **outcome,
                        "policy": name,
                        "full": int(paid["jobs"] == 2 * len(name)),
                    }
                )
            header = {
                s: row[s]
                for s in ("case", "group", "period", "kinds", "names", "prices")
            }
            results.append(
                {
                    **header,
                    "outcomes": outputs,
                    "work": bid,
                    "admissible": int(bid <= RESERVE),
                    "start": prefix["spent"] + RESERVE + fingerprints[-1][3],
                    "stop": prefix,
                }
            )
        print("checked", len(results), flush=True)
    require(len(results) == len(design) == 160, "coverage")
    path = root / "truth.json.gz"
    compress(path, results, check)
    seal(root, [*files, path], "outcomes", check)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("h", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    labels(args.h.resolve(), args.check)
