"""Cross-check all prospective allocations and price complete response partitions.

This is a post-run audit. Only the scheduler can claim prospective savings.
A distinguishing set preserves response classes on this particular menu.
Finding it from all response codes does not avoid pricing those codes.
"""

import argparse
import csv
import json
from concurrent.futures import ProcessPoolExecutor
from functools import cache
from itertools import combinations
from pathlib import Path

import numpy as np
from diverge_donor import scenarios
from diverge_labels_prefix import named_topology
from flow_lineage import topology
from frontier_actions import digest, ledger, read, require, table, write
from geo_actions_grade import confirm_install
from geo_hull import Messages
from geo_panel import capture, decode
from realize_geometry import literal
from response_audit_lock import ALL, CASES, EXTRA, SEED, differences, triple
from response_schedule import PANELS, panel_plan, validate


def minimum(pairs):
    """Minimum columns witnessing every pair separated by some column."""
    options = {frozenset(map(int, np.flatnonzero(row))) for row in pairs if row.any()}
    # A requirement that contains another is automatic once the latter is hit.
    keep = [x for x in options if not any(y < x for y in options)]
    order = sorted(keep, key=lambda x: (len(x), sorted(x)))

    @cache
    def solve(todo):
        if not todo:
            return ()
        return min(
            (
                tuple(
                    sorted(
                        (
                            choice,
                            *solve(tuple(i for i in todo if choice not in order[i])),
                        )
                    )
                )
                for choice in order[todo[0]]
            ),
            key=lambda result: (len(result), result),
        )

    pick = solve(tuple(range(len(order))))
    require(
        np.array_equal(pairs.any(axis=1), pairs[:, pick].any(axis=1)),
        "incomplete cover",
    )
    return pick


def summarize(case, forecast, alternate, order, panel, observed):
    names = forecast["queue"]["full"]
    scores = {r["name"]: r["score"] for r in observed}
    work = {r["name"]: r["work"] for r in observed}
    topology = {r["name"]: r["arrival"] for r in observed}
    trajectory = {r["name"]: r["trajectory"] for r in observed}
    codes = forecast["codes"]
    full = codes["response"]
    basis = minimum(differences(full))
    groups = {**codes, "actual": {a: [topology[a]] for a in names}}
    for method, keep in (
        ("ten", order[:10]),
        ("historical", order),
        ("graft", range(0, 50, 2)),
        ("basis", basis),
    ):
        groups[method] = {a: [full[a][i] for i in keep] for a in names}
    if panel == "triple":
        groups["matched"] = alternate
    ret = []
    for method, values in groups.items():
        seen = {}
        for name in names:
            seen.setdefault(tuple(values[name]), name)
        pairs = [(u, v) for u, v in combinations(names, 2) if values[u] == values[v]]
        reps = list(seen.values())
        if method in ("sample", "response", "current"):
            require(reps == forecast["queue"][method], "mismatched selection")
        loss = min(scores[a] for a in reps) - min(scores.values())
        ret.append(
            {
                "case": case,
                "key": method,
                "columns": len(values[names[0]]),
                "pairs": len(pairs),
                "arrival_different": sum(topology[u] != topology[v] for u, v in pairs),
                "trajectory_different": sum(
                    trajectory[u] != trajectory[v] for u, v in pairs
                ),
                "final_different": sum(scores[u] != scores[v] for u, v in pairs),
                "work_different": sum(work[u] != work[v] for u, v in pairs),
                "merged": sum(full[u] != full[v] for u, v in pairs),
                "kept": len(reps),
                "loss": loss,
                "miss": int(loss > 0),
                "work": sum(work[a] for a in reps),
                "basis": ",".join(map(str, basis)) if method == "basis" else "",
            }
        )
    return ret


def assess(packet):
    src, line, expected, base, plan, forecast, alternate, order, panel, prices = packet
    case = line["case"]
    record = capture((src, SEED, line))
    require(record["prefix_key"] == forecast["prefix"], "foreign prefix")
    _, x, prefix, _ = decode(record)
    code = alternate if panel == "triple" else forecast["codes"]["response"]
    bank = Messages(x)
    law = triple if panel == "triple" else scenarios
    rows = []
    for a in ALL:
        key = case + "/" + a
        j = plan[a]
        run = base / "actions/held/runs" / key / "run"
        commits = [e for e in ledger(run) if e["event"] == "commit"]
        before, current, arrival = commits[3], commits[-6], commits[-5]
        installed = confirm_install(run, before, current, arrival, j)
        candidate = next(c for c in line["candidates"] if c["id"] == a)
        require(
            before["total"] == candidate["physical"]["before"]
            and current["total"] == candidate["physical"]["after"]
            and arrival["total"] == expected[a],
            "physical prices",
        )
        folder = run.parent
        actual = run / f"donor-{len(j['actions']) + 3:06}.pb"
        require(digest(actual) == digest(Path(j["next"])), "wrong external donor")
        visitor = literal(actual.read_bytes(), x)
        compatible = [
            i
            for i, (r, b, g, _, _) in enumerate(law(prefix, bank))
            if (r, b, g) == (visitor.r, visitor.bits, visitor.genome)
        ]
        require(len(compatible) in (1, 2), "unrecognized external donor")
        predicted = {code[a][i] for i in compatible}
        require(len(predicted) == 1, "duplicated donor with unequal predicted words")
        pred = predicted.pop()
        now = forecast["codes"]["current"][a][0]

        def topo(c, run=run):
            return topology((run / c["snapshot"] / "witness.pb").read_bytes())[1]

        forecast_current = named_topology(x, now)
        forecast_arrival = named_topology(x, pred)
        observed_current, observed_arrival = topo(current), topo(arrival)
        r = prices[a]
        checked = read(folder / "check.stdout")
        result = read(run / "RESULT.json")
        raw = ledger(run)
        work = (
            result["profile_work"]
            + sum(
                commits[-1][f + "_work"]
                for f in ("chart", "membership", "producer", "publication", "trace")
            )
            + sum(
                e["work"] + e["verify_work"] + e["guide_work"]
                for e in raw
                if e["event"] == "proof"
            )
        )
        require(
            result["price_work"]
            == result["recovery_work"]
            == result["request_work"]
            == 0
            and work == int(r["work"]),
            "budget mismatch",
        )
        score = checked["best_checked"]["TOTAL"]
        require(score == int(r["score"]) == commits[-1]["total"], "TREE mismatch")
        rows.append(
            {
                "case": case,
                "name": a,
                "prefix": before["source_sha256"],
                "installed": installed,
                "current": observed_current,
                "arrival": observed_arrival,
                "scenarios": ",".join(map(str, compatible)),
                "donor": digest(actual),
                "current_ok": int(forecast_current == observed_current),
                "arrival_ok": int(forecast_arrival == observed_arrival),
                "trajectory": ",".join(str(c["total"]) for c in commits[-5:]),
                "work": work,
                "score": score,
            }
        )
    require(len({(r["prefix"], r["donor"]) for r in rows}) == 1, "unmatched inputs")
    return rows, summarize(case, forecast, alternate, order, panel, rows)


def allocations(base, prices, forecasts, plan):
    output = []
    for case, data in prices.items():
        f = forecasts[case]
        seen = {}
        events = []
        for mode, (ceiling, gate) in plan["ceilings"].items():
            for policy in plan["controls"]:

                def charge(ns):
                    return -(-ns * plan["rate"] // 1_000_000_000)

                total = charge(f["forecast_ns"][policy])
                k = 0
                for name in f["queue"][policy]:
                    if ceiling - total < gate:
                        break
                    seen.setdefault(
                        name, {"budget": mode, "policy": policy, "before": total}
                    )
                    record = data[name]
                    bill = int(record["work"])
                    if mode == "joint":
                        bill += charge(round(1e9 * float(record["check_cpu"])))
                    require(total + bill <= ceiling, "policy overrun")
                    events.append(
                        {
                            "budget": mode,
                            "policy": policy,
                            "index": k,
                            "name": name,
                            "before": total,
                            "bill": bill,
                            "after": total + bill,
                        }
                    )
                    k += 1
                    total += bill
                output.append(
                    {
                        "case": case,
                        "budget": mode,
                        "policy": policy,
                        "n": k,
                        "total": total,
                        "remaining": ceiling - total,
                    }
                )
        saved = read(base / "dispatch" / (case + ".json"))
        # JSON encoding sorts keys in the lock, so compare policies by key.
        key = lambda r: (r["budget"], r["policy"], r["index"])
        require(
            sorted(events, key=key) == sorted(saved["events"], key=key)
            and set(seen) == set(saved["requests"]),
            "dispatch mismatch",
        )
        for a in ALL:
            actual = read(base / "dispatch" / f"{case}-{a}.json")
            require(
                (a in seen) == (actual.get("policy") != "oracle"),
                "wrong purchase phase",
            )
    return output


def study(root, panel, workers, check):
    dest = root / "audit" / panel
    base = root / "schedule" / panel
    src = root / "fresh/physical"
    manifest = src / "test.jsonl"
    future = (base / "physical" if panel == "triple" else src) / "test-next.jsonl"
    extra = read(root / "audit/forecast.json")
    forecasts = {r["case"]: r for r in read(root / "schedule/forecast.json")}
    job = panel_plan(root, panel)
    cases = CASES if panel == "oracle" else EXTRA
    names = [case + "/" + a for case in cases for a in ALL]
    require(
        read(base / "start.json") == validate(root)
        and read(base / "complete.json")["runs"] == len(names),
        "partial launch",
    )
    plan = read(root / "schedule/freeze.json")
    with (base / "actions/held.tsv").open() as stream:
        raw = list(csv.DictReader(stream, delimiter="\t"))
    prices = {c: {r["candidate_id"]: r for r in raw if r["case"] == c} for c in cases}
    require(len(raw) == sum(map(len, prices.values())) == len(names), "branch coverage")
    purchased = allocations(base, prices, forecasts, plan)
    inputs = {r["case"]: r for r in map(json.loads, manifest.read_bytes().splitlines())}
    expected = {
        r["case"]: {x["id"]: x["physical"] for x in r["next"]}
        for r in map(json.loads, future.read_bytes().splitlines())
    }
    packets = [
        (
            src,
            inputs[c],
            expected[c],
            base,
            {a: job["jobs"][c + "/" + a] for a in ALL},
            forecasts[c],
            extra["triple"].get(c),
            extra["order"],
            panel,
            prices[c],
        )
        for c in cases
    ]
    with ProcessPoolExecutor(workers) as pool:
        tests = list(pool.map(assess, packets))
    observed = [r for rows, _ in tests for r in rows]
    pairs = [r for _, rows in tests for r in rows]
    if not check:
        dest.mkdir()
    tables = {"classes": pairs, "witnesses": observed, "budgets": purchased}
    for key, rows in tables.items():
        table(dest / f"{key}.tsv", rows, check)
    summary = {}
    for method in dict.fromkeys(r["key"] for r in pairs):
        group = [r for r in pairs if r["key"] == method]
        summary[method] = {
            k: sum(r[k] for r in group) for k, v in group[0].items() if type(v) is int
        }
    seal = {
        "counts": {
            k: sum(r[k] for r in observed)
            for k in ("installed", "current_ok", "arrival_ok", "work")
        },
        "sums": summary,
        "max_branch": max(r["work"] for r in observed),
        "inputs": {
            p.name: digest(p)
            for p in (
                Path(__file__),
                base / "actions/held.tsv",
                base / "complete.json",
                root / "audit/forecast.json",
                future,
            )
        },
        "outputs": {k: digest(dest / f"{k}.tsv") for k in tables},
    }
    file = dest / "summary.json"
    if check:
        require(seal == read(file), "audit drift")
    else:
        write(file, seal)
    print(panel, seal["counts"], summary)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--workers", type=int, default=3)
    cli.add_argument("--panels", nargs="+", choices=PANELS, default=PANELS)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    for name in args.panels:
        study(args.archive.resolve(), name, args.workers, args.check)
