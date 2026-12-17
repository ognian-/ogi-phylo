"""Evaluate the locked choices, charging even discarded prefixes and retaining every proof."""

import argparse
from collections import defaultdict
from pathlib import Path

import numpy as np

from bundles_panel_continue import choices
from bundles_panel_starts import ARMS, CAPS, CASES, METHODS, SEED
from construct_panel_donors import seal
from frontier_actions import digest, read, require, table
from reach_panel_runs import pin
from response_schedule_lock import tariff
from survive_predict import read_rows

TRAINED = ("dmd", "spectral", "verified")


def order(prefix, suffix, extra=False):
    """Prefix and look-ahead order is independent of every suffix outcome."""
    return [
        *(("step0", a) for a in prefix),
        *((s, a) for s in ("step2", "tail4") for a in suffix),
        *((s, a) for s in ("tail8", "tail12", "tail16") for a in suffix if extra),
    ]


def bought(at, initial, checks, endpoint):
    """Return the best verified price and independently the highest available proof."""
    completed = [p for p in checks if p[at] <= endpoint]
    best = min(completed, key=lambda r: r["price"], default=None)
    strongest = max(
        (p for p in completed if p["lower"]), key=lambda r: r["lower"], default=None
    )
    return {
        "score": best["price"] if best else initial,
        "witness": best["witness"] if best else "source",
        "lower": strongest["lower"] if strongest else "",
        "proof": strongest["evidence"] if strongest else "",
        "jobs": completed[-1]["jobs"] if completed else 0,
        "paid": completed[-1][at] if completed else 0,
    }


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
        cpu = acquired + (trained if s != "step0" else 0)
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
            if cap == 256 and clock == "native":
                result["winner256"] = state["witness"]
                result["owner256"] = state["proof"]
    return result


def outcomes(q, extended):
    root = q / "panel"
    label = "long-" if extended else ""
    lock = root / (label + "audit.json")
    pin(lock)
    leader, decision = choices(q)
    prefixes = {(r["case"], r["arm"]): r for r in read_rows(root / "prefix.tsv")}
    menu = {r["case"]: int(r["process_ns"]) for r in read_rows(q / "paired/cost.tsv")}
    model = round(read(q / "clock/cost.json")["cpu_s"] * 1e9 / len(CASES))
    states = defaultdict(list)
    for r in read_rows(root / (label + "checkpoints.tsv")):
        states[r["case"], r["arm"], r["segment"]].append(r)
    lookup = {}
    for r in read_rows(root / (label + "segments.tsv")):
        key = r["case"], r["arm"], r["segment"]
        require(key not in lookup and key in states, "bad ledger")
        lookup[key] = (r, states[key])
    records = []
    hypothetical = []
    for spec in read_rows(root / "roster.tsv"):
        c = spec["case"]
        current = leader[c]
        ranked = tuple(sorted(ARMS, key=lambda a: (int(prefixes[c, a]["score"]), a)))
        require(current == ranked[0], "leader drift")

        def pay(name, prefix, suffix, long=False, spec=spec, c=c):
            return score(spec, lookup, menu[c], model, name, prefix, suffix, long)

        records.extend(pay(a, (a,), (a,)) for a in ARMS)
        if extended:
            records.extend(pay(a + "-20", (a,), (a,), True) for a in ARMS)
        records.append(pay("leader", ARMS, (current,)))
        records.append(pay("all", ARMS, ranked))
        alternatives = [pay("try-" + a, ARMS, (current, a)) for a in ranked[1:]]
        hypothetical.extend(alternatives)
        for m in METHODS:
            challenger = decision[c, m]
            r = pay(m, ARMS, (current, challenger))
            require(r["jobs"] == 20, "opportunity mismatch")
            for key in ("score", *(f"score{cap}" for cap in CAPS)):
                r[key + "_regret"] = r[key] - min(a[key] for a in alternatives)
                require(r[key + "_regret"] >= 0, "unknown paired price")
            records.append(r)
    return records, hypothetical


def aggregate(records, extended):
    grouped = defaultdict(dict)
    for r in records:
        grouped[r["method"]][r["case"]] = r
    totals = []
    contrasts = []
    references = ("price", "leader", "compensation", "all", "random", "compensation-20")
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
        q / "clock/lock.json",
        q / "paired/lock.json",
        Path(__file__),
    ]
    for path in files[:-1]:
        pin(path)
    records, oracle = outcomes(q, extended)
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
        ("counterfactual", oracle),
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
