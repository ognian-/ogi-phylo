"""Run and compare independently priced D2 orders on the shared grammar.

Pass the usual qualify_bundles.py arguments with --arms spectral,
--arms contraction or --arms pilot to run one campaign per directory.
The short Startmat fixture keeps a single job but allows 60 seconds. Then run

    python3 -B docs/atg/qualify_d2.py report HISTORY --out NEW

HISTORY has one subdirectory per arm. The report hashes ordered contact
identities separately from their grades. The archived trials already have
grades, so this is a retrospective audit of independently generated orders.
"""

import argparse
import csv
import sys
from itertools import combinations
from pathlib import Path

import qualify_bundles as bundles
from qualify_joint import ROOT, digest, ledger, read, require, table, write

PILOTS = ("spectral", "contraction", "pilot")
ORDERS = {
    "check": "signed",
    "order-direct": "direct",
    "exposure": "exposure",
    **{k: k for k in PILOTS},
}
PANEL = (
    "pilot_positions",
    "pilot_sites",
    "pilot_base",
    "pilot_eligible",
    "pilot_triples",
    "positive_triples",
    "pilot_complete",
)
bundle_settings = bundles.settings


def d2_settings(args, spec, arm):
    settings = bundle_settings(args, spec, arm)
    if spec["case"] == "Startmat" and not args.full:
        # A single exchange can exceed the old 16-second slice. Keep the
        # same deterministic one-job limit and let settlement finish.
        settings["search_seconds"] = 60
    return settings


def grouped(path, arm):
    with path.open() as stream:
        return {
            r["case"]: r
            for r in csv.DictReader(stream, delimiter="\t")
            if r["arm"] == arm
        }


def key(price):
    """IDs are local to the fixed inputs and unranked contact catalogue."""
    ids = price["ids"]
    require(len(ids) == len(set(ids)) == price["contacts"], "malformed contacts")
    return "fallback" if ids == [None] else "+".join(map(str, sorted(ids)))


def pilot_cost(path, positions):
    """Count changes on the listed original positions, including the UA edge."""
    from replay import native

    graph = native(path)
    require(
        len(set(positions)) == len(positions)
        and all(1 <= i <= len(graph.reference) for i in positions),
        "bad pilot panel",
    )
    return sum(i in positions for *_, changes in graph.edges for i, _ in changes)


def inspect_run(root, spec, arm, case, rows, pin):
    folder = root / case / arm
    run = folder / "run"
    out = rows[case]
    receipt = read(folder / "replay.stdout")
    require(
        (out["literal_sha256"], int(out["lower"]), int(out["upper"]))
        == (
            receipt["best_checked"]["literal_sha256"],
            receipt["lower_bound"],
            receipt["upper_bound"],
        ),
        "stale endpoint",
    )
    limits = spec["arms"][arm].copy()
    require(
        limits.pop("bundle_order") == ORDERS[arm]
        and limits["bundle_pricing"] == "check",
        "wrong arm",
    )
    trace = run / "request-000000.json"
    basis = {
        "limits": limits,
        "basis": spec["basis"],
        "founder": digest(run / "source.pb"),
        "donor": digest(run / "donor-000000.pb"),
    }
    entry = {
        "case": case,
        "arm": arm,
        "lower": int(out["lower"]),
        "upper": int(out["upper"]),
        "checked": int(out["checked"]),
        "ua": int(out["ua"]),
        "literal": out["literal_sha256"],
        "receipts": int(out["replayed"]),
        "request_work": int(out["request_work"]),
        "decision": out["decision"],
        "stop": out["stop"],
    }
    if not int(out["requests"]):
        require(not trace.exists(), "unexpected trace")
        return basis, entry, {}
    require(int(out["requests"]) == 1, "expected a single historical request")
    records = ledger(run)
    request = next(r for r in records if r["event"] == "request")
    pin[str(trace)] = digest(trace)
    trial = read(trace)
    basis.update(
        {
            k: trial[k]
            for k in (
                "generation",
                "literal_sha256",
                "source_structure_sha256",
                "direction",
                "named_ranks",
                "positions",
                "cutoff",
                "present",
                "absent",
                "input_total",
                "input_ua",
            )
        }
    )
    b = trial["bundles"]
    require(
        b["order"] == ORDERS[arm]
        and b["pricing"] == "check"
        and b["trials"] == len(b["prices"]) <= limits["bundle_trials"]
        and b["work"]
        <= request["work"]
        == entry["request_work"]
        <= limits["request_work"],
        "mismatched quote budget",
    )
    require(request["verified"] and b["prices"][0]["ids"] == [None], "missing control")
    winner = b["prices"][b["winner"]]
    require(
        winner["total"] == min(r["total"] for r in b["prices"]) == int(out["proposal"]),
        "wrong winner",
    )
    if arm in PILOTS:
        require(
            b["pilot_sites"] == len(b["pilot_positions"])
            and 0 <= b["positive_triples"] <= b["pilot_triples"] <= b["pilot_eligible"]
            and b["pilot_work"] <= b["work"],
            "pilot totals",
        )
        before = next(
            e
            for e in records
            if e["event"] == "profile" and e["index"] == request["candidate"]
        )
        pos = b["pilot_positions"]
        if pos:
            require(
                pilot_cost(Path(before["file"]), pos) == b["pilot_base"], "pilot base"
            )
            if winner.get("pilot_total") is not None:
                require(
                    pilot_cost(run / "request-000000.pb", pos) == winner["pilot_total"],
                    "pilot quote",
                )
        for p in b["prices"]:
            total = p.get("pilot_total")
            if total is not None:
                require(
                    p["contacts"] == 3
                    and (total < b["pilot_base"]) == (p.get("mode_rank") is not None),
                    "invalid pilot rank",
                )
    return basis, entry, b


def assess(case, data, panels, pairs, union):
    evidence = {}
    hashes = {}
    for arm, (_, entry, b) in data.items():
        prices = b.get("prices", [])
        if arm in PILOTS:
            for p in prices:
                for i, h in zip(p["ids"], p["key_hashes"], strict=True):
                    require(
                        hashes.setdefault(i, h) == h, "inconsistent contact fingerprint"
                    )
        current = evidence[arm] = {key(p): p for p in prices}
        require(len(current) == len(prices), "repeated action in a single menu")
        extra = prices[1:]
        incumbent = data[arm][0].get("input_total")
        panels.append(
            dict(
                **entry,
                input=incumbent,
                fallback=prices[0]["total"] if prices else None,
                proposal=entry_price(prices),
                best_extra=entry_price(extra),
                winner=b.get("winner"),
                trials=len(prices),
                menu_work=b.get("work"),
                work_capped=b.get("work_capped"),
                bank_fallbacks=b.get("bank_fallbacks"),
                **{k: b.get(k) for k in (*PANEL, "pilot_work", "mode_iterations")},
                promoted=sum(p.get("mode_rank") is not None for p in prices),
                best_promoted=entry_price(
                    [p for p in prices if p.get("mode_rank") is not None]
                ),
            )
        )
    if not any(evidence.values()):
        return
    require(all(evidence.values()), "unmatched request")
    for x, y in combinations([k for k in PILOTS if k in data], 2):
        a, b = data[x][2], data[y][2]
        if a["pilot_complete"] and b["pilot_complete"]:
            require(all(a[k] == b[k] for k in PANEL), "pilot panel differs")
    for a, b in combinations(evidence, 2):
        x, y = evidence[a], evidence[b]
        shared = x.keys() & y.keys()
        left, right = x.keys() - shared, y.keys() - shared
        x_ids, y_ids = (
            {i for p in menu.values() for i in p["ids"] if i is not None}
            for menu in (x, y)
        )
        pairs.append(
            {
                "case": case,
                "first": a,
                "second": b,
                "common": len(shared),
                "first_only": len(left),
                "second_only": len(right),
                "first_only_ids": len(x_ids - y_ids),
                "second_only_ids": len(y_ids - x_ids),
                "first_only_threes": sum(x[k]["contacts"] == 3 for k in left),
                "second_only_threes": sum(y[k]["contacts"] == 3 for k in right),
                "same_order": list(x) == list(y),
                "first_min": entry_price([x[k] for k in left]),
                "second_min": entry_price([y[k] for k in right]),
                "first_work": data[a][1]["request_work"],
                "second_work": data[b][1]["request_work"],
            }
        )
    for label in sorted(set().union(*evidence.values())):
        seen = {a: d[label] for a, d in evidence.items() if label in d}
        result = next(iter(seen.values()))
        fields = (
            "total",
            "ua",
            "opening",
            "nested",
            "displaced",
            "restored",
            "credit",
            "debit",
        )
        for p in seen.values():
            require(
                all(p[k] == result[k] for k in fields),
                f"cross-price mismatch {case} {label}",
            )
        measured = {
            (data[a][2]["pilot_base"], p["pilot_total"])
            for a, p in seen.items()
            if p.get("pilot_total") is not None
        }
        require(len(measured) <= 1, "conflicting pilot cost")
        delta = result["total"] - data[next(iter(seen))][0]["input_total"]
        base, total = next(iter(measured), (None, None))
        union.append(
            dict(
                case=case,
                ids=label,
                **{k: result[k] for k in fields},
                pilot_total=total,
                pilot_delta=total - base if measured else None,
                outside_delta=delta - (total - base) if measured else None,
                delta=delta,
                **{k + "_rank": seen.get(k, {}).get("mode_rank") for k in PILOTS},
                **{
                    k: list(v).index(label) if label in v else None
                    for k, v in evidence.items()
                },
            )
        )


def entry_price(quotes):
    return min((p["total"] for p in quotes), default=None)


def campaigns(args):
    for arm in args.arms.split(","):
        yield arm, args.history / arm
        if args.startmat:
            yield arm, args.startmat / arm


def report(args):
    sys.path.insert(0, str(ROOT / "tests/topology_certify"))
    args.out.mkdir(parents=True)
    data, pin, tickets = {}, {}, {}
    for arm, root in campaigns(args):
        plan = read(root / "PLAN.json")
        require(not read(root / "failures.json"), f"{arm} has failed qualification")
        rows = grouped(root / "runs.tsv", arm)
        for f in ("PLAN.json", "runs.tsv", "requests.tsv", "failures.json"):
            pin[str(root / f)] = digest(root / f)
        for spec in plan["trials"]:
            case = spec["case"]
            if args.startmat and (case == "Startmat") != (root.parent == args.startmat):
                continue
            group = data.setdefault(case, {})
            basis, entry, b = inspect_run(root, spec, arm, case, rows, pin)
            if group:
                require(
                    basis == next(iter(group.values()))[0],
                    f"unmatched fixture {case} {arm}",
                )
            group[arm] = basis, entry, b
            tickets.setdefault(case, {"basis": basis, "orders": {}})["orders"][arm] = [
                key(p) for p in b.get("prices", [])
            ]
    orders = args.out / "orders.json"
    write(orders, tickets)
    pin[str(orders)] = digest(orders)
    panels, pairs, union = [], [], []
    for case, group in data.items():
        require(list(group) == args.arms.split(","), "incomplete comparison")
        assess(case, group, panels, pairs, union)
    for name, rows in [("panels", panels), ("pairs", pairs), ("union", union)]:
        table(args.out / f"{name}.tsv", rows)
    write(args.out / "pins.json", pin)


if __name__ == "__main__":
    if sys.argv[1:2] == ["report"]:
        parser = argparse.ArgumentParser(description=__doc__)
        parser.add_argument("history", type=Path)
        parser.add_argument("--out", type=Path, required=True)
        parser.add_argument("--arms", default=",".join(ORDERS))
        parser.add_argument(
            "--startmat", type=Path, help="use a separate Startmat campaign per arm"
        )
        report(parser.parse_args(sys.argv[2:]))
    else:
        bundles.ARMS += PILOTS
        bundles.ORDERS.update({k: k for k in PILOTS})
        bundles.settings = d2_settings
        sys.exit(bundles.main())
