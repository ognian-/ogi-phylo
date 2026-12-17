"""Pay the delayed trial, contemporaneous controls and proof purchases in sealed order."""

import argparse
from pathlib import Path

from construct_panel_donors import seal
from frontier_actions import digest, read, require
from futures_panel_plan import CAP, PREDICT_NS, cases, install
from futures_panel_probes import inputs, publish
from geo_actions import affinity
from reach_panel_runs import pin
from response_schedule import save
from stitches_panel_plan import FINAL, FINISH, SHORT
from stitches_panel_runs import EXTRA, Purchases
from survive_predict import read_rows
from turns_panel_native import workers

CORE = ("double", "guarded", "probe", "delay", "extend", "extend6", "race")
GATES = ("linear", "residual", "placebo", "uniform")
MINIMUM = 12_000_000


def winner(rows):
    return min(rows, key=lambda x: x["score"])


def current(rows):
    best = winner(rows)
    return next(
        x
        for x in reversed(rows)
        if x["arm"] == best["arm"] and x["score"] == best["score"]
    )


def affordable(remaining, quote):
    return remaining >= max(MINIMUM, int(quote) + 2 * EXTRA)


def partner(rows, selected, keep):
    other = set(keep) - {selected["arm"]}
    losers = [x for x in rows if x["arm"] in other]
    if not losers:
        return None
    arm = winner(losers)["arm"]
    stage = "step2" if selected["step"] == "tail4" else "step0"
    return next((x for x in losers if x["arm"] == arm and x["step"] == stage), None)


def trial(buyer, opened, plans, gate, method):
    trigger = bool(opened["initial"]["unresolved"])
    fee = opened["fee"]
    reserve = opened["reserve"]
    rows = [opened["initial"], *opened["records"]]
    labels = ["initial", *["opening"] * len(opened["records"])]
    latest = {x["arm"]: x for x in opened["records"]}
    stop = opened["stop"]

    def room():
        return CAP - fee - reserve - sum(x["work"] for x in rows)

    def buy(owner, step, role):
        nonlocal stop
        if stop:
            return False
        if room() < MINIMUM:
            stop = "minimum/" + role
            return False
        x = buyer.buy(owner["arm"], step, owner, room(), (1, 1, 1))
        rows.append(x)
        labels.append(role)
        latest[x["arm"]] = x
        if not x["complete"]:
            stop = "partial/" + role
        return not stop

    def names(kind):
        r = plans[kind]["continuation"]
        return r.split(",") if r else []

    keep = names("guarded" if method == "guarded" else "double")
    order = names("triple")
    safe = bool(gate and int(gate[method if method in GATES else "median"]))
    probe = safe and method not in ("double", "extend6", "guarded") and not trigger
    if trigger:
        require(order == keep, "unresolved order")
    for i, a in enumerate(keep):
        if not buy(latest[a], "step2", "probe" + str(i)):
            break
    third = None
    if probe and not stop:
        require(len(order) == 3 and order[:2] == keep, "changed middle")
        a = order[2]
        if buy(latest[a], "step2", "third"):
            third = latest[a]
    if method == "race" and third and third["score"] < latest[keep[1]]["score"]:
        keep = [keep[0], third["arm"]]
    for i, a in enumerate(keep):
        if not buy(latest[a], "tail4", "tail" + str(i)):
            break
    prior = winner(rows)
    ready = not stop and not trigger and safe
    opened_extra = False
    limit = 0
    if ready and method == "extend6":
        if buy(current(rows), "step2", "extra2"):
            prior = winner(rows)
        else:
            ready = False
    if ready and method in ("delay", "extend", "extend6", *GATES):
        limit = room()
        if affordable(limit, gate["high_tail"]):
            source = current(rows) if method in ("extend", "extend6") else third
            require(source is not None, "missing tail")
            opened_extra = True
            buy(source, "tail4", "extra4")
    best = winner(rows)
    details = {
        "case": best["case"],
        "method": method,
        "trigger": int(trigger),
        "gate": int(safe),
        "third": int(bool(third)),
        "extra": int(opened_extra),
        "fork_room": limit,
        "stop": stop,
        "keep": ",".join(keep),
        "prior": prior["score"],
        "prior_path": prior["witness"],
        "preproof": CAP - reserve - room(),
        "score": best["score"],
        "owner": best["arm"],
        "witness": best["witness"],
    }
    if trigger:
        proofs = {"winner": [best]}
    else:
        incumbent = prior if method in ("delay", "extend", "extend6", *GATES) else best
        rival = partner(rows, best, keep)
        proofs = {
            "winner": [best],
            "prior": [incumbent],
            "both": [incumbent, best],
            "alternate": [best, rival],
        }
    if trigger:
        proofs = {k: [best] for k in ("winner", "prior", "both", "alternate")}
    output = []
    for rule, targets in proofs.items():
        charged = list(rows)
        roles = list(labels)
        sources = []
        seen = set()
        held = CAP - fee - sum(x["work"] for x in rows)
        for owner in targets:
            lease = FINAL if trigger else EXTRA
            if owner is None or owner["literal"] in seen or held < lease:
                continue
            receipt = buyer.terminal(owner, SHORT if trigger else FINISH)
            require(receipt["score"] == owner["score"], "changed receipt")
            charged.append(receipt)
            roles.append("proof")
            sources.append(owner["commit"])
            seen.add(owner["literal"])
            held -= receipt["work"]
        paid = fee
        usage = []
        for i, (r, role) in enumerate(zip(charged, roles, strict=True)):
            require(
                paid + r["limit"] <= CAP and r["work"] <= r["limit"], "exceeded cap"
            )
            usage.append(
                {
                    "case": r["case"],
                    "method": method,
                    "rule": rule,
                    "index": i,
                    "role": role,
                    "arm": r["arm"],
                    "step": r["step"],
                    "folder": r["folder"],
                    "before": paid,
                    "bill": r["work"],
                    "after": paid + r["work"],
                    "limit": r["limit"],
                }
            )
            paid += r["work"]
        evidence = max(charged, key=lambda r: r["lower"])
        require(
            paid == CAP - held and 0 <= evidence["lower"] <= best["score"],
            "bad invoice",
        )
        output.append(
            (
                usage,
                {
                    **details,
                    "rule": rule,
                    "lower": evidence["lower"],
                    "proof": evidence["proof"],
                    "fee": fee,
                    "used": paid,
                    "room": held,
                    "proof_inputs": ",".join(sources),
                    "terminal": len(sources),
                    "calls": len(charged),
                    **{
                        k: sum(r[k] for r in charged)
                        for k in (
                            "jobs",
                            "producer_work",
                            "verify_work",
                            "proof_work",
                            "coordinate",
                            "solve_cpu",
                            "check_cpu",
                        )
                    },
                },
            )
        )
    return output


def run(d, cpus, check):
    root = d / "panel"
    out = root / "paid"
    out.mkdir(exist_ok=True)
    links = [
        d / "race/gate.json",
        d / "race/lock.json",
        root / "four.json",
        root / "probe-start.json",
        root / "prefix.json",
        root / "opening-start.json",
        root / "fees.json",
    ]
    for p in links:
        pin(p)
    seal(out / "lock.json", [*links, Path(__file__)], check)
    specs, fees, _, choices = inputs(d)
    gate = {r["case"]: r for r in read_rows(d / "race/gate.tsv")}
    require(
        sum(read(d / "race" / (k + "-cpu.json"))["ns"] for k in ("lock", "gate"))
        <= PREDICT_NS * len(cases(d)),
        "unpaid model",
    )

    def execute(s, cpu):
        c = s["case"]
        folder = root / "live" / c
        opening = read(folder / "opening.json")
        require(opening["fee"] == int(fees[c]["fee"]), "wrong fee")
        buyer = Purchases(d, s, {}, cpu, check, "extra")
        buyer.loc.path = install(d)
        buyer.reuse(read(folder / "probes.json"))
        results = []
        for m in CORE:
            results.extend(trial(buyer, opening, choices[c], gate.get(c), m))
        complete = len(buyer.cache)
        for m in GATES:
            results.extend(trial(buyer, opening, choices[c], gate.get(c), m))
        require(len(buyer.cache) == complete, "unpaid gate comparison")
        calls = [opening["initial"], *opening["records"], *buyer.cache.values()]
        save(folder / "paid.json", calls, check)
        print(c, len(calls), flush=True)
        return calls, [b for u, _ in results for b in u], [r for _, r in results]

    batches = workers(specs, cpus, execute)
    paths = []
    for i, tag in enumerate(("calls", "usages", "results")):
        p = out / (tag + ".tsv")
        publish(p, [r for b in batches for r in b[i]], check)
        paths.append(p)
    seal(
        out / "summary.json",
        [
            out / "lock.json",
            *paths,
            *(root / "live" / c / "paid.json" for c in cases(d)),
        ],
        check,
    )
    print(d.name, digest(out / "summary.json"))


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("q", type=Path)
    p.add_argument("--cpus", default="12,13,14")
    p.add_argument("--check", action="store_true")
    a = p.parse_args()
    run(a.q.resolve(), affinity(a.cpus), a.check)
