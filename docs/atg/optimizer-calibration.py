"""Regrade the frozen menu and connector panels with the opt-in host producer."""

import json
import sys
from collections import Counter
from pathlib import Path
from time import monotonic

from spectral_probe import deck

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT))
from tools.larch3_shared import adaptive_pairs as paid
from tools.larch3_shared import repair

ARCHIVE = ROOT.parent / "ogi-phylo-results"


def grades(old, cases, *, paired, only_paid=False):
    meter = paid.Meter(100_000_000, monotonic() + 30, 2 << 30)
    budget = repair.Budget(meter, repair.RepairPolicy(paired=paired, resolve=paired))
    rows, selected = [], []
    for site, masks, outside, price, floor, bought in cases:
        assert paid.cost(old, masks, outside) == price
        row = (
            site - 1,
            tuple(masks),
            outside,
            price,
            paid.cost(tuple(range(len(masks))), masks, outside),
            floor,
        )
        rows.append(row)
        if bought or not only_paid:
            selected.append(row)
    result = {"direct": {}, "restore": {}, "resolve": {}}
    for stage, sites, shape in repair.proposals(old, selected, budget):
        changes = paid.quote_layout(shape, rows, len(rows[0][1]), meter, "grade")
        result[stage][shape] = (sum(changes.values()), sites, changes)
    return result


def menus():
    data = ARCHIVE / "hierarchical-spectral-3h/coherence/DATA.json"
    assert (
        paid.worker.pin(data)["sha256"]
        == "72d8909989244b2bfcdc7d93ac08640a9e59a112a481ff5d53ea9d03d47268f3"
    )
    known = json.loads(Path(__file__).with_name("repair.json").read_text())
    winners = set()
    for name, dataset in json.loads(data.read_bytes())["datasets"].items():
        counts = Counter()
        for key, frame in dataset["frames"].items():
            counts["menus"] += 1
            cases = [
                (
                    site,
                    row["mask"],
                    row["out"],
                    row["incumbent"],
                    row["floor"],
                    row["paid"],
                )
                for row in frame["rows"]
                for site in row["positions"]
            ]
            assert (
                len(cases)
                == len({row[0] for row in cases})
                == sum(r["weight"] for r in frame["rows"])
            )
            menu = min(
                sum(
                    paid.cost(c["shape"], masks, outside) - price
                    for _, masks, outside, price, *_ in cases
                )
                for c in frame["candidates"]
            )
            all_rows = grades(frame["old"], cases, paired=False)
            limited = grades(frame["old"], cases, paired=False, only_paid=True)
            for label, rows in (
                ("direct", all_rows["direct"]),
                ("restore", all_rows["restore"]),
                ("paid_only", limited["restore"]),
            ):
                counts[label + "_grades"] += len(rows)
                matched = False
                for shape, (delta, sites, changes) in rows.items():
                    if delta < menu:
                        winners.add(key)
                        assert (
                            known[key]["delta"] == delta and known[key]["menu"] == menu
                        )
                        matched |= json.loads(json.dumps(shape)) == known[key]["shape"]
                        counts[label + "_win"] += 1
                        print(name, known[key]["carrier"], label, sites, changes)
                if key in known and label != "paid_only":
                    assert matched
        print(name, dict(counts))
    assert winners == set(known)


def references():
    found = set()
    counts = Counter()
    for name in ("FROZEN-59442", "EARLY", "EARLY-WIDE", "LATE", "PLATEAU"):
        data = ARCHIVE / (
            f"late-arity-and-bundles/quotient/{name}-REFERENCE.json"
            if name != "PLATEAU"
            else "spectral-raised-cap-late/exact/PROSPECTIVE-59434-ACTIVE-QUOTIENT.json"
        )
        basis = json.loads(data.read_bytes())
        panel = deck(ARCHIVE, basis["deck"])
        for request in basis["scopes"]:
            counts[request["status"]] += 1
            case = panel[request["scope"]]
            cases = []
            for site, masks, outside, price, *_ in case["terms"]:
                floor = next(
                    s.bit_count() - 1
                    for s in paid.HITTING_SETS
                    if s & outside and all(s & m for m in masks)
                )
                cases.append((site, masks, outside, price, floor, True))
            assert (
                sum(r[3] for r in cases) + case["absolute_fixed_connector_offset"]
                == case["incumbent"]
            )
            layouts = grades(case["old_shape"], cases, paired=True)
            best = min([0] + [v[0] for rows in layouts.values() for v in rows.values()])
            if request["status"] == "complete":
                assert best == request["whole_score"] - case["incumbent"]
            if best < 0:
                winner = next(
                    label
                    for label, rows in layouts.items()
                    if any(v[0] == best for v in rows.values())
                )
                found.add((case["carrier"], winner))
                print(
                    name,
                    case["carrier"],
                    winner,
                    [v for v in layouts[winner].values() if v[0] == best],
                )
    print("reference scopes", dict(counts))
    assert found == {(15265, "resolve"), (8700, "direct"), (4121, "restore")}


if __name__ == "__main__":
    if not __debug__:
        raise RuntimeError("Run with assertions enabled")
    menus()
    references()
