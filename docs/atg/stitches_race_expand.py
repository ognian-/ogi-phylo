"""Exploratory checkpoint replay. Buy an optional final tail after the first two finish.

Reuse only already paid native calls with a valid remaining lease and the same
source literal and predecessor. Verification attempts come after all search.
"""

import time
from pathlib import Path

import frontier_trials as ft
from alternatives_race_model import CASES
from foundry_time_data import Physical
from frontier_actions import digest, read, require, write
from repairs_race_model import MINIMUM, UNIT
from stitches_race_gate import history, quote
from stitches_race_grade import CAP, comparison, data, run, totals
from stitches_race_model import SEED
from stitches_race_train import witness
from survive_predict import read_rows

LEASE = 8 * UNIT


def proof_bound(row, winner):
    request = read(Path(row["folder"]) / "request.json")
    require(
        request["owner"] == winner["commit"]
        and request["step"] == "terminal"
        and request["arm"] == winner["arm"] == row["arm"]
        and request["limit"] == int(row["limit"]) == LEASE
        and request["sequence"] == "3000000/1000000"
        and digest(Path(row["source"])) == digest(Path(winner["witness"]))
        and row["score"] == winner["score"]
        and row["case"] == winner["case"],
        "wrong physical predecessor",
    )


def emit(search, fee, attempts):
    paid = fee + sum(int(r["work"]) for r in search)
    bills = []
    for row, winner in attempts:
        if CAP - paid < LEASE:
            continue
        proof_bound(row, winner)
        require(int(row["work"]) <= LEASE, "overdrawn proof")
        bills.append(row)
        paid += int(row["work"])
    rows = search + bills
    upper = min(rows, key=lambda r: int(r["score"]))
    lower = max(rows, key=lambda r: int(r["lower"]))
    require(
        int(upper["score"]) >= int(lower["lower"]) > 0 and paid <= CAP,
        "invalid paid owners",
    )
    return {
        "score": upper["score"],
        "lower": lower["lower"],
        "witness": upper["witness"],
        "proof": lower["proof"],
        "used": paid,
        "stop": "",
        "terminal": len(bills),
        "final_work": sum(int(r["work"]) for r in bills),
        **{
            k: sum(int(r[k]) for r in rows)
            for k in ("producer_work", "verify_work", "jobs")
        },
    }, rows


def opportunities(price, first, leader, strict, amount, dynamic, regular, limit, high):
    funded = limit >= max(MINIMUM, high + 2 * LEASE)
    # First and leader are already published. Price is still the third job-four price.
    incumbent = min(price, first, leader)
    threshold = leader - incumbent
    competitive = price - amount <= incumbent
    return {
        "all": funded,
        "price": funded and price <= incumbent,
        "strict": funded and competitive,
        "dynamic": funded and dynamic >= threshold,
        "quarter": funded and regular >= threshold,
        "either": funded and (competitive or dynamic >= threshold),
        "strict-arm": funded and strict >= threshold,
    }


def acquire(s):
    _, _, pairs, gates, results, paid = data(s)
    t0 = time.process_time()
    bank = history(s, [])
    starts = {(r["case"], r["arm"]): r for r in read_rows(s / "panel/prefix.tsv")}
    supplemental = []
    planned = {}
    for c, r in gates.items():
        if not int(r["median"]):
            continue
        common = [p for p in paid[c, "fixed"] if p["step"] != "terminal"]
        require(
            [p["step"] for p in common[-2:]] == ["tail4", "tail4"]
            and all(int(p["complete"]) for p in common),
            "cut prefix",
        )
        leader, first = (int(p["score"]) for p in common[-2:])
        price = int(common[-3]["score"])
        require(
            common[-3]["arm"] == r["other"] and common[-3]["step"] == "step2",
            "last probe",
        )
        room = (
            CAP - int(results[c, "fixed"]["fee"]) - sum(int(p["work"]) for p in common)
        )
        third = starts[c, r["other"]]
        high = int(quote(bank["tail4"], third)[1])
        q = pairs[c][1]
        require(q["parent"] == third["arm"], "opportunity order")
        # Reuse q's measured contrast to recover the remaining challenger gain.
        # The leader's opening gain cannot stand in for its fourth-job gain.
        form = next(
            p for p in common if p["step"] == "step2" and p["arm"] == r["leader"]
        )

        state = witness(Physical(ft.data(f"literal-{SEED}/{c}")), form, [], {})
        amount = int(q["strict"] - q["hold"]) + sum(state["keys"].values())
        require(amount >= 0, "negative gain")
        rules = opportunities(
            price,
            first,
            leader,
            q["strict"],
            amount,
            q["dynamic8"],
            q["quarter8"],
            room,
            high,
        )
        planned[c] = rules
        supplemental.append(
            {
                "case": c,
                "arm": r["other"],
                "leader": leader,
                "first": first,
                "four": price,
                "available": room,
                "high": high,
                "amount": amount,
                **{k: int(v) for k, v in rules.items()},
            }
        )
    cost = s / "race/expand_cpu.json"
    if not cost.exists():
        write(cost, {"cpu": time.process_time() - t0})
    totals_cpu = read(cost)["cpu"] + read(s / "race/gate_cpu.json")["total"]
    require(totals_cpu <= 16, "supplement beyond prepaid reserve")
    details = []
    comparisons = []
    names = list(next(iter(planned.values())))
    for criterion in names:
        for clock in ("new", "old", "both"):
            treated = {}
            audit = []
            for c in CASES:
                if c not in planned:
                    treated[c] = results[c, "double"]
                    continue
                fixed = paid[c, "fixed"]
                require(fixed[-1]["step"] == "terminal", "first attempt unavailable")
                previous = fixed[:-1]
                prior = min(previous, key=lambda r: int(r["score"]))
                fee = int(results[c, "fixed"]["fee"])
                extended = planned[c][criterion]
                search = previous
                current = prior
                selected = [(fixed[-1], prior)]
                protect = False
                if extended:
                    triple = paid[c, "triple"]
                    require(triple[: len(previous)] == previous, "changed paid path")
                    extra = triple[len(previous)]
                    require(
                        extra["step"] == "tail4"
                        and int(extra["limit"])
                        == CAP - fee - sum(int(r["work"]) for r in previous),
                        "tail lease",
                    )
                    search = previous + [extra]
                    current = min(search, key=lambda r: int(r["score"]))
                    protect = current["commit"] != prior["commit"]
                    if protect:
                        if clock == "new":
                            selected = []
                        if clock != "old" and triple[-1]["step"] == "terminal":
                            selected.append((triple[-1], current))
                final, invoices = emit(search, fee, selected)
                ref = results[c, "triple" if extended else "fixed"]
                require(final["score"] == ref["score"], "lost terminal incumbent")
                if clock == "new":
                    require(
                        all(
                            int(final[k]) == int(ref[k])
                            for k in ("score", "lower", "used", "jobs")
                        ),
                        "baseline drift",
                    )
                treated[c] = final
                row = {
                    "case": c,
                    "policy": criterion,
                    "proofs": clock,
                    "extra": int(extended),
                    "changed": int(protect),
                    "fee": fee,
                    "old_owner": prior["commit"],
                    "new_owner": current["commit"],
                    "orders": "|".join(z["folder"] for z in invoices),
                    **final,
                }
                details.append(row)
                audit.append(row)
            base = {c: results[c, "double"] for c in CASES}
            comp = comparison(treated, base, criterion, "double")
            comparisons.append(
                {
                    "policy": criterion,
                    "timing": clock,
                    "upgrades": sum(v["extra"] for v in audit),
                    "changed": sum(v["changed"] for v in audit),
                    **totals(treated),
                    **{
                        k: v
                        for k, v in comp.items()
                        if k not in ("method", "control", "jobs")
                    },
                    "weak": sum(
                        int(treated[c]["lower"]) < int(base[c]["lower"]) for c in CASES
                    ),
                }
            )
    return {"remaining": supplemental, "expanded": comparisons, "owners": details}


if __name__ == "__main__":
    run(acquire)
