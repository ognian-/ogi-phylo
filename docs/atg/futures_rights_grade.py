"""Reconcile online meters, retained owners and tariffs for each paid intervention."""

from pathlib import Path

from alternatives_rights import read_rows, verify_pins
from construct_panel_donors import seal
from frontier_actions import digest, ledger, read, require
from futures_rights import CAP, FORECAST, RESERVE, configuration, cost
from futures_rights_run import POLICIES, proposal, update_order
from stitches_rights import SCAN, collection, owner, save
from stitches_rights_grade import inspect, verify_call

STAGES = tuple(f"job{k}" for k in range(2, 13, 2))
COST = (
    "generation",
    "scanner",
    "menu_paid",
    "producer",
    "proof_work",
    "verify",
    "other",
)


def quote_tariff(stage, buy, menu):
    require(stage in ("early", "menu") and buy in (0, 1), "invalid predictor")
    fee = FORECAST + (menu if stage == "menu" and not buy else 0)
    require(fee <= RESERVE, "uncovered tariff")
    return fee


def evaluate(components, r):
    start, tbr, label, scan, timing = components
    m = r["mode"]
    plan = proposal(m, start, tbr, label, scan)
    require(all(str(v) == r[k] for k, v in plan.items()), "route")
    dual = m in ("race", "both")
    selected = [start, tbr]
    if dual and label["folder"]:
        selected.append(label)
    selected.append(r)
    receipts = [verify_call(v, start) for v in selected]
    # The forecast cannot consume money needed by acquisition or final search.
    scan_cost = int(scan["work"])
    generation = int(start["generator"])
    menu = cost(timing)
    require(
        scan_cost == int(tbr["charge"]) <= SCAN
        and int(label["charge"]) == menu
        and digest(Path(scan["path"])) == scan["pin"],
        "external charges",
    )
    pre = generation
    for j, item in enumerate(receipts):
        if j == 1:
            require(pre + SCAN + RESERVE <= CAP, "scanner grant")
            pre += scan_cost
        if dual and j == 2:
            pre += menu
        if j == len(receipts) - 1:
            require(
                pre == int(r["spent"]) and pre + item["limit"] + RESERVE == CAP,
                "continuation grant",
            )
        require(pre + item["limit"] + RESERVE <= CAP, "budget")
        pre += item["work"]
    charges = {
        "generation": generation,
        "scanner": scan_cost,
        "menu_paid": menu if dual else 0,
        **{field: sum(int(v[field]) for v in selected) for field in COST[3:]},
    }
    require(sum(charges.values()) == pre == int(r["total"]), "total")
    best = min(receipts, key=lambda x: x["total"])
    low = max(receipts, key=lambda x: x["lower"])
    terminal = receipts[-1]["lower"]
    initial, prior = receipts[0]["lower"], receipts[1]["lower"]
    require(best["total"] == int(r["price"]) >= low["lower"], "retained bracket")
    events = ledger(Path(r["folder"]) / "run")
    order = update_order(r, events)
    require(order == r["order"], "cursor order")
    probes = {
        e["cursor"]: e["cursor_after"]
        for e in [s for s in events if s["event"] == "search" and "cursor" in s][:2]
    }
    probes_by_name = {r["cursor"][i]: q for i, q in probes.items()}
    for n, key in [(0, "admission")] + list(zip(range(2, 13, 2), STAGES, strict=True)):
        require(
            min(e["total"] for e in events if e["event"] == "commit" and e["jobs"] <= n)
            == int(r[key]),
            "stage",
        )
    return {
        "group": r["group"],
        "case": r["case"],
        "mode": m,
        **{
            k: int(r[k])
            for k in (
                "opening",
                "admission",
                *STAGES,
                "price",
                "total",
                "jobs",
                "spent",
                "remaining",
            )
        },
        "attempts": sum(
            e["event"] == "proof"
            for v in selected
            for e in ledger(Path(v["folder"]) / "run")
        ),
        "verified": sum(int(v["proofs"]) for v in selected),
        "requested": 2 * POLICIES[m],
        "order": order,
        "cursor": r["cursor"],
        "floor": low["lower"],
        "retained": int(low["lower"] > terminal),
        "opening_floor": initial,
        "predecessor_floor": prior,
        "final_floor": terminal,
        "predecessor_gain": max(0, prior - max(initial, terminal)),
        "predecessor_work": int(tbr["proof_work"]) + int(tbr["verify"]),
        "current": int(tbr["price"]),
        "challenger": int(label["price"]),
        "current_probe": probes_by_name.get("t", ""),
        "label_probe": probes_by_name.get("l", ""),
        "menu_fee": menu,
        **charges,
        "tree": best["witness"],
        "proof": low["proof"],
        "folder": r["folder"],
        "stop": r["stop"],
        "paid_cpu": sum(float(v["paid_cpu"]) for v in selected) + float(scan["cpu_s"]),
        "replay_cpu": sum(float(v["replay_cpu"]) for v in selected),
        "peak_kib": max(int(v["peak_kib"]) for v in selected),
    }


def acquire(root):
    names = ["opening", "tbr", "label", "scans", "entry/timing"]
    sources = [collection(root, f) for f in names]
    return {key: [s[key] for s in sources] for key in sources[0]}


def run(archive, check):
    root = archive / "rights"
    inputs = [
        root / k
        for k in (
            "start.json",
            "opening.json",
            "tbr-dispatch.json",
            "tbr.json",
            "menu.json",
            "entry/menu.json",
            "label-dispatch.json",
            "label.json",
            "dispatch.json",
            "ready.json",
        )
    ]
    inputs.append(archive / "race/lock.json")
    for p in inputs:
        verify_pins(p)
    fees = read(archive / "race/cost.json")
    require(fees["cpu_s"] <= fees["prepaid"] <= 8, "forecast cost")
    components = acquire(root)
    rows = read_rows(root / "runs.tsv")
    require(len(rows) == len({(*owner(r), r["mode"]) for r in rows}) == 400, "coverage")
    results = [evaluate(components[owner(r)], r) for r in rows]
    outcomes = root / "contrasts.tsv"
    save(outcomes, results, check)
    data = {(*owner(r), r["mode"]): r for r in results}
    decisions = read_rows(archive / "race/decisions.tsv")
    audit = []
    for d in decisions:
        buy = int(d["buy"])
        m = "race" if buy else "tbr8"
        trial = data[*owner(d), m]
        charge = quote_tariff(d["stage"], buy, trial["menu_fee"])
        total = trial["total"] + charge
        require(total <= CAP, "forecast overrun")
        audit.append(
            {
                **d,
                "mode": m,
                "tariff": charge,
                "total": total,
                "price": trial["price"],
                "floor": trial["floor"],
            }
        )
    require(
        len(audit)
        == len({(*owner(x), x["stage"], x["method"]) for x in audit})
        == 1600,
        "decisions",
    )
    selection = root / "billed.tsv"
    save(selection, audit, check)
    seal(
        root / "grade.json",
        [
            Path(__file__).resolve(),
            Path(__file__).resolve().with_name("stitches_rights_grade.py"),
            *inputs,
            outcomes,
            selection,
        ],
        check,
    )
    print(len(results), len(audit), inspect.cache_info(), flush=True)


if __name__ == "__main__":
    args = configuration().parse_args()
    run(args.archive.resolve(), args.check)
