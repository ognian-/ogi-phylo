"""Evaluate the locked choices, charging even discarded prefixes and retaining every proof."""

import argparse
from collections import defaultdict
from pathlib import Path

import numpy as np

from bundles_panel_grade import bought, order
from construct_panel_donors import seal
from frontier_actions import digest, ledger, read, require, table
from preserve_panel_continue import choices
from preserve_panel_starts import ARMS, CAPS, CASES, METHODS, OLD_ORDER, SEED
from reach_panel_runs import pin
from realize_actions import SESSION
from response_schedule_lock import tariff
from survive_predict import read_rows

TRAINED = ("linear", "residual", "shuffle")


def score(spec, lookup, menu, fit, method, prefix, suffix, extra=False):
    c = spec["case"]
    start = int(spec["admission"])
    work = int(spec["work"])
    replay = float(spec["check_cpu"])
    solve = float(spec["solve_cpu"])
    bootstrap = Path(spec["snapshot"])
    initial_proof = read(bootstrap.parent.parent / "check.stdout")
    evidence = max(
        (e for e in initial_proof["evidence"] if e["lower_bound"] is not None),
        key=lambda r: r["lower_bound"],
        default=None,
    )
    require(
        (evidence["lower_bound"] if evidence else 0) == int(spec["floor"] or 0),
        "initial owner mismatch",
    )
    checks = [
        {
            "native": work,
            "planned": work,
            "full": work + tariff(round(replay * 1e9)),
            "price": start,
            "jobs": 0,
            "witness": str(bootstrap / "witness.pb"),
            "lower": int(spec["floor"] or 0),
            "evidence": str(bootstrap.parent / evidence["dir"] / "proof.txt")
            if evidence
            else "",
        }
    ]
    acquired = 0 if prefix == ("none",) else menu
    trained = fit if method in TRAINED else 0
    prefix_bill = work
    producer = proof = verify = discard = discard_proof = 0
    jobs = 0
    for s, a in order(prefix, suffix, extra):
        r, states = lookup[c, a, s]
        replay += float(r["check_cpu"])
        solve += float(r["solve_cpu"])
        cpu = acquired + (trained if jobs else 0)
        run = Path(r["folder"]) / "run"
        for state in states:
            paid = work + int(state["work"])
            funded = paid + tariff(cpu)
            checks.append(
                {
                    "native": paid,
                    "planned": funded,
                    "full": funded + tariff(round(replay * 1e9)),
                    "price": int(state["price"]),
                    "jobs": jobs + int(state["jobs"]),
                    "witness": str(run / state["snapshot"] / "witness.pb"),
                    "lower": int(state["lower"] or 0),
                    "evidence": str(run / state["evidence"] / "proof.txt")
                    if state["evidence"]
                    else "",
                }
            )
        work += int(r["work"])
        producer += int(r["producer_work"])
        proof += int(r["proof_work"])
        verify += int(r["verify_work"])
        if s == "step0":
            prefix_bill = work
            if a not in suffix:
                discard += int(r["work"])
                discard_proof += int(r["proof_work"]) + int(r["verify_work"])
        jobs += int(states[-1]["jobs"])
        require(work == checks[-1]["native"], "unreconciled charged publication")
    final = bought("native", start, checks, work)
    require(
        final["jobs"] == jobs and (final["lower"] or 0) <= final["score"] <= start,
        "invalid final",
    )
    result = {
        "case": c,
        "method": method,
        "prefix": ",".join(prefix),
        "continuation": ",".join(suffix),
        "start": start,
        "initial_lower": spec["floor"],
        "work": work,
        "prefix_work": prefix_bill,
        "discarded": discard,
        "discarded_proof": discard_proof,
        "producer_work": producer,
        "proof_work": proof,
        "verify_work": verify,
        "menu_cpu": acquired / 1e9,
        "model_cpu": trained / 1e9,
        "solve_cpu": solve,
        "check_cpu": replay,
        "planned": checks[-1]["planned"],
        "full": checks[-1]["full"],
        **final,
    }
    result["owned"] = int(bool(final["lower"]))
    result["recovered"] = int(bool(final["lower"]) and not spec["floor"])
    result["floor_gain"] = final["lower"] - int(spec["floor"]) if spec["floor"] else 0
    result["dropped_owner"] = int(
        any(
            "/" + arm + "/step0/" in final["proof"] for arm in set(prefix) - set(suffix)
        )
    )
    result["dropped_winner"] = int(
        any(
            "/" + arm + "/step0/" in final["witness"]
            for arm in set(prefix) - set(suffix)
        )
    )
    for cap in CAPS:
        for clock in ("native", "planned", "full"):
            state = bought(clock, start, checks, cap * 1_000_000)
            tag = ("score" if clock == "native" else clock) + str(cap)
            result[tag] = state["score"]
            for field in ("jobs", "lower", "paid"):
                result[tag + "_" + field] = state[field]
            if clock == "native":
                result[f"witness{cap}"] = state["witness"]
                result[f"proof{cap}"] = state["proof"]
            if cap == 256 and clock == "native":
                result["winner256"] = state["witness"]
                result["owner256"] = state["proof"]
    return result


def intake(spec):
    """Include the original common bootstrap exactly once in the component bill."""
    root = Path(spec["snapshot"]).parent
    result = read(root / "RESULT.json")
    commit = next(e for e in ledger(root) if e["event"] == "commit")
    component = {
        **{k: int(commit[k]) for k in SESSION},
        "proof_work": int(result["fresh_proof_work"]),
        "verify_work": int(result["fresh_verify_work"]),
        "profile_work": int(result["profile_work"]),
        "construct_work": 0,
    }
    require(sum(component.values()) == int(spec["work"]), "bootstrap cost breakdown")
    return component


def outcomes(q, extended):
    root = q / "panel"
    label = "long-" if extended else ""
    lock = root / (label + "audit.json")
    pin(lock)
    leader, decision = choices(q)
    prefixes = {(r["case"], r["arm"]): r for r in read_rows(root / "prefix.tsv")}
    menu = {r["case"]: int(r["process_ns"]) for r in read_rows(q / "paired/cost.tsv")}
    model = round(read(q / "race/cost.json")["cpu_s"] * 1e9 / len(CASES))
    states = defaultdict(list)
    for r in read_rows(root / (label + "checkpoints.tsv")):
        states[r["case"], r["arm"], r["segment"]].append(r)
    lookup = {}
    for r in read_rows(root / (label + "segments.tsv")):
        key = r["case"], r["arm"], r["segment"]
        require(key not in lookup and key in states, "bad ledger")
        lookup[key] = (r, states[key])
    records = []
    schedules = []
    for spec in read_rows(root / "roster.tsv"):
        c = spec["case"]
        current = leader[c]
        ranked = tuple(sorted(ARMS, key=lambda a: (int(prefixes[c, a]["score"]), a)))
        require(current == ranked[0], "leader drift")

        initial = intake(spec)

        def pay(name, prefix, suffix, long=False, spec=spec, c=c, initial=initial):
            result = score(spec, lookup, menu[c], model, name, prefix, suffix, long)
            bill = dict(initial)
            for segment, arm in order(prefix, suffix, long):
                call = lookup[c, arm, segment][0]
                for key in bill:
                    bill[key] += int(call[key])
            require(sum(bill.values()) == result["work"], "unfinished cost breakdown")
            return {**result, **bill, "bootstrap_work": sum(initial.values())}

        records.extend(pay(a, (a,), (a,)) for a in ARMS)
        if extended:
            records.append(pay("shared-20", ("shared",), ("shared",), True))
        records.append(pay("leader", ARMS, (current,)))
        records.append(pay("all", ARMS, ranked))
        # Ordering comparison uses identical proposals, survivor order and publications.
        old = pay("price-previous", OLD_ORDER, ranked[:2])
        records.append(old)
        for m in METHODS:
            paid = {cap: pay(m, *decision[c, m, cap]) for cap in CAPS}
            for cap, r in paid.items():
                schedules.append({"cap": cap, **r})
                require(
                    r["jobs"]
                    == 2 * len(decision[c, m, cap][0])
                    + 6 * len(decision[c, m, cap][1]),
                    "opportunity mismatch",
                )
            record = dict(paid[256])
            # Base trajectory and work reflect the primary 256M decision throughout.
            # Budget-specific clocks are always read from that budget's own locked plan.
            for cap, r in paid.items():
                for key in r:
                    if key.startswith(
                        tuple(
                            f"{v}{cap}"
                            for v in ("score", "planned", "full", "proof", "witness")
                        )
                    ):
                        record[key] = r[key]
            if m == "price":
                require(
                    record["jobs"] == 20
                    and record["score"] == old["score"]
                    and record["work"] == old["work"]
                    and record["lower"] == old["lower"],
                    "price replay mismatch",
                )
            records.append(record)
    return records, schedules


def aggregate(records, extended):
    grouped = defaultdict(dict)
    for r in records:
        grouped[r["method"]][r["case"]] = r
    totals = []
    contrasts = []
    references = (
        "price",
        "price-previous",
        "shared",
        "fixed",
        "linear",
        "shuffle",
        "all",
        "shared-20",
    )
    keys = (
        "score",
        "work",
        "floor_gain",
        *(f"{clock}{cap}" for cap in CAPS for clock in ("score", "planned", "full")),
    )
    draws = np.random.default_rng(SEED).integers(len(CASES), size=(5000, len(CASES)))
    for m, values in grouped.items():
        require(set(values) == set(CASES), "incomplete cohort")
        row = {"method": m, "n": len(values)}
        for key in values[CASES[0]]:
            if key.endswith("_lower") or key in ("lower", "proof", "initial_lower"):
                continue
            if isinstance(values[CASES[0]][key], (int, float)):
                row[key] = sum(r[key] for r in values.values())
        row["strict_floor"] = sum(r["floor_gain"] > 0 for r in values.values())
        row["paired_floor"] = sum(
            int(r["lower"]) for r in values.values() if r["initial_lower"]
        )
        row["owned256"] = sum(bool(r["score256_lower"]) for r in values.values())
        totals.append(row)
        for ref in references:
            if ref == m or ref not in grouped:
                continue
            for key in keys:
                sign = -1 if key == "floor_gain" else 1
                delta = np.array(
                    [(grouped[ref][c][key] - values[c][key]) * sign for c in CASES]
                )
                lo, hi = np.percentile(delta[draws].sum(axis=1), [2.5, 97.5])
                contrasts.append(
                    {
                        "reference": ref,
                        "method": m,
                        "key": key,
                        "saving": int(delta.sum()),
                        "wins": int(sum(delta > 0)),
                        "ties": int(sum(delta == 0)),
                        "losses": int(sum(delta < 0)),
                        "low": float(lo),
                        "high": float(hi),
                    }
                )
    if extended:
        require(
            all(r["jobs"] == 20 for r in records if r["method"].endswith("-20")),
            "unmatched 20 jobs",
        )
    return totals, contrasts


def run(q, extended, check):
    root = q / "panel"
    label = "long-" if extended else ""
    files = [
        root / (label + "audit.json"),
        q / "race/lock.json",
        q / "paired/lock.json",
        Path(__file__),
    ]
    for path in files[:-1]:
        pin(path)
    files += [Path(__file__).with_name("bundles_panel_grade.py")]
    records, schedules = outcomes(q, extended)
    totals, contrasts = aggregate(records, extended)
    if extended:
        short = read_rows(root / "results.tsv")
        refreshed = [r for r in records if not r["method"].endswith("-20")]
        for row, new in zip(short, refreshed, strict=True):
            require(
                all(str(new.get(k, "")) == v for k, v in row.items()),
                "changed short schedule",
            )
    for name, data in (
        ("results", records),
        ("schedules", schedules),
        ("totals", totals),
        ("contrasts", contrasts),
    ):
        path = root / (label + name + ".tsv")
        table(path, data, check=check or path.exists())
        files.append(path)
        print(path.name, len(data), digest(path), flush=True)
    seal(root / (label + "grade.json"), files, check)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("q", type=Path)
    p.add_argument("--long", action="store_true")
    p.add_argument("--check", action="store_true")
    a = p.parse_args()
    run(a.q.resolve(), a.long, a.check)
