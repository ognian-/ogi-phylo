"""Derive each decision from its paid prefix before joining terminal outcomes."""

import argparse
from pathlib import Path
from time import process_time_ns

from alternatives_rights import read_rows, verify_pins
from construct_panel_donors import seal
from frontier_actions import digest, ledger, require
from futures_hold_grade import packed, path, snapshot
from futures_tail_grade import decision, quotes
from reversals_panel_start import inputs
from reversals_steer_open import PRIOR
from stitches_rights import fee, owner, save

METHODS = ("price", "local", "forecast", "greedy4")


def prefix(run, order):
    latest = [None, None]
    observations = []
    for i, index in enumerate(order):
        phase = run / f"search-{i:06d}"
        if not phase.exists():
            break
        records = ledger(phase)
        jobs = [e for e in records if e["event"] == "enrichment-job"]
        steps = [e for e in records if e["event"] == "cursor"]
        position = int(index)
        current = latest[position]
        if current is None:
            start = run / f"cursor-{position:06d}.pb"
            local = snapshot(start)[2]
        else:
            local, _, start = current
        history = []
        for job, step in zip(jobs, steps, strict=True):
            require(
                step["index"] == position
                and job["input_TOTAL"] == step["before"] == local >= step["after"],
                "unmatched probe",
            )
            history.append(
                [
                    local - step["after"],
                    *(
                        job.get(k, 0)
                        for k in (
                            "repair_strict",
                            "repair_open",
                            "repair_quotes",
                            "debit",
                        )
                    ),
                ]
            )
            local = step["after"]
            start = Path(step["path"])
            require(
                start.is_relative_to(run) and ".." not in start.parts, "cursor path"
            )
        require(len(history) <= 2, "excess jobs")
        latest[position] = (local, history, start)
        observations.append(
            (position, local, history, digest(start), digest(phase / "witness.pb"))
        )
    return latest, observations


def alternatives(pair, key, models):
    g, c = key
    physical = []
    data = inputs(c, g == "multi")
    for price, _, file in pair:
        tree, _, literal = snapshot(file)
        trajectory = path(tree, packed(data))
        require(price == literal == trajectory[0], "physical score")
        physical.append(trajectory[-1])
    samples = [(price, hist) for price, hist, _ in pair]
    votes = quotes(samples, models, key)
    votes["greedy4"] = physical[0] - physical[1]
    return {
        method: (decision(samples, votes[method]), votes[method]) for method in METHODS
    }


def code(period, first, second):
    return "01" + str(first) * period + str(second) * period


def review(key, source, models, period):
    def read(order, n):
        return prefix(source / order / "run", order[:n])

    paths = [code(period, i, i) for i in (0, 1)]
    tic = process_time_ns()
    pair, base = read(paths[0], 2)
    require(len(base) == 2, "missing purchases")
    votes = alternatives(pair, key, models)
    initial = fee(process_time_ns() - tic)
    routes = {}
    for i, k in enumerate(paths):
        begin = process_time_ns()
        latest, history = read(k, 2 + period)
        require(history[:2] == base, "unequal scheduled observations")
        reached = len(history) == 2 + period
        bids = alternatives(latest, key, models) if reached else {}
        price = fee(process_time_ns() - begin)
        other = code(period, i, 1 - i)
        _, same = read(other, 2 + period)
        require(same == history, "divergent prefix before review")
        routes[i] = (latest, bids, price)
    for method, (choice, margin) in votes.items():
        updated, new, work = routes[choice]
        revised, second = new.get(method, (choice, 0))
        yield (
            {
                "group": key[0],
                "case": key[1],
                "method": method,
                "gap": pair[0][0] - pair[1][0],
                "margin": margin,
                "first": choice,
                "gap_after": updated[0][0] - updated[1][0],
                "reviewed": int(bool(new)),
                "margin_after": second,
                "last": revised,
                "change": int(choice != revised),
                "fixed": paths[choice],
                "adaptive": code(period, choice, revised),
            },
            initial,
            work,
        )


def freeze(study, long, check):
    root = study / "steer"
    panel = study / "panel"
    verify_pins(root / "lock.json")
    period = 3 if long else 1
    if long:
        panel = panel / "long"
        root = root / "long"
        root.mkdir(exist_ok=True)
    file = study.parent / PRIOR / "tail/models.tsv"
    models = {r["name"]: r["token"] for r in read_rows(file)}
    roster = [
        owner(r)
        for r in read_rows(panel / "schedule.tsv")
        if r["policy"] == code(period, 0, 0)
    ]
    require(len(roster) == len(set(roster)) == (32 if long else 80), "cohort")
    decisions = []
    clocks = []
    for key in roster:
        for record, start, extra in review(
            key, panel / "live" / key[0] / key[1], models, period
        ):
            decisions.append(record)
            clocks.append(
                {
                    "group": key[0],
                    "case": key[1],
                    "method": record["method"],
                    "initial": start,
                    "extra": extra,
                }
            )
    save(root / "choices.tsv", decisions, check)
    if not check and not (root / "fees.tsv").exists():
        save(root / "fees.tsv", clocks, False)
    charges = read_rows(root / "fees.tsv")
    require(
        len(charges) == len(decisions)
        and all(
            owner(a) == owner(b) and a["method"] == b["method"]
            for a, b in zip(charges, decisions, strict=True)
        ),
        "charges",
    )
    max_fee = max(int(r["initial"]) + int(r["extra"]) for r in charges)
    print("review fees", period, max_fee)
    require(max_fee + 1_250_000 <= 4_000_000, "review cost beyond reserve")
    frozen = root / "decisions.json"
    seal(
        frozen,
        [
            Path(__file__).resolve(),
            file,
            study / "steer/lock.json",
            panel / "launch.json",
            root / "fees.tsv",
            root / "choices.tsv",
        ],
        check or frozen.exists(),
    )


def options():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("study", type=Path)
    cli.add_argument("--check", action="store_true")
    cli.add_argument("--long", action="store_true")
    return cli.parse_args()


if __name__ == "__main__":
    opts = options()
    freeze(opts.study.resolve(), opts.long, opts.check)
