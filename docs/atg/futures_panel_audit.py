"""Audit funding, selected branches, global proof claims and native charges independently."""

import argparse
from collections import defaultdict
from pathlib import Path

from construct_panel_donors import seal
from frontier_actions import digest, ledger, require, table
from futures_panel_plan import BOOT, CAP, PREDICT_NS, cases
from futures_panel_run import CORE, GATES
from preserve_panel_owners import credential
from reach_panel_runs import pin
from repairs_panel_final import steps
from stitches_panel_audit import terminal_owner
from stitches_panel_plan import FINISH, SHORT
from survive_predict import read_rows
from turns_panel_audit import itemize

RULES = ("winner", "prior", "both", "alternate")


def names(text):
    return text.split(",") if text else []


def audit(route, spec, usage, purch, requests, plans, gate, tariff):
    c = spec["case"]
    m = route["method"]
    rule = route["rule"]
    trigger = int(spec["trigger"])
    reserve = 5_000_000 * trigger
    paid = [purch[x["folder"]] for x in usage]
    search = [x for x in paid if x["step"] != "terminal"]
    proofs = paid[len(search) :]
    require(all(x["step"] == "terminal" for x in proofs), "late search")
    fee = (tariff + PREDICT_NS + 79) // 80
    require(fee == int(route["fee"]) and int(route["trigger"]) == trigger, "coverage")
    opening = plans[c, "double"]
    keep = names(plans[c, "guarded" if m == "guarded" else "double"]["continuation"])
    order = names(plans[c, "triple"]["continuation"])
    safe = bool(gate and int(gate[m if m in GATES else "median"]))
    if safe:
        require(
            gate["other"] == order[2] and int(gate["left"]) >= int(gate["median_work"]),
            "unsafe probe",
        )
    require(int(route["gate"]) == safe, "wrong vote")
    cursor = 0
    used = fee
    latest = {}
    earlier = []
    stop = ""

    def best():
        return min(earlier, key=lambda x: int(x["score"]))

    def post(role, arm, step, owner):
        nonlocal used, cursor, stop
        if stop:
            return False
        limit = BOOT if step == "initial" else CAP - used - reserve
        if step != "initial" and limit < 12_000_000:
            stop = "minimum/" + role
            return False
        x = search[cursor]
        b = usage[cursor]
        req = requests[x["folder"]]
        require(
            (role, arm, step) == (b["role"], x["arm"], x["step"])
            and req["owner"] == owner
            and req["limit"] == int(x["limit"]) == limit,
            "incorrect search parent",
        )
        if step in ("step2", "tail4"):
            require(
                req["purse"] == [1, 1, 1] and x["deferred"] == "1", "unplanned proof"
            )
        if role in ("probe0", "probe1") and safe and m != "guarded":
            require(
                x["receipt"] == gate["receipt1" if role == "probe0" else "receipt2"],
                "vote used wrong job-four receipt",
            )
            if role == "probe1":
                require(
                    int(gate["left"]) == limit - int(x["work"]), "wrong gate budget"
                )
        used += int(x["work"])
        require(used + reserve <= CAP, "reserve spent")
        earlier.append(x)
        latest[arm] = x
        cursor += 1
        if not int(x["complete"]):
            stop = "partial/" + role
        return not stop

    post("initial", "initial", "initial", spec["source_sha"])
    for a in names(opening["prefix"]):
        post("opening", a, "step0", search[0]["commit"])
    for i, a in enumerate(keep):
        post("probe" + str(i), a, "step2", latest[a]["commit"])
    third = False
    if safe and not trigger and m not in ("double", "extend6", "guarded"):
        a = order[2]
        third = post("third", a, "step2", latest[a]["commit"])
        if (
            third
            and m == "race"
            and int(latest[a]["score"]) < int(latest[keep[1]]["score"])
        ):
            keep[1] = a
    require(int(route["third"]) == third and keep == names(route["keep"]), "wrong race")
    for i, a in enumerate(keep):
        post("tail" + str(i), a, "tail4", latest[a]["commit"])

    def leading_call(tag, step):
        a = best()["arm"]
        require(latest[a]["score"] == best()["score"], "lost incumbent")
        return post(tag, a, step, latest[a]["commit"])

    eligible = safe and not trigger and not stop
    if eligible and m == "extend6":
        eligible = leading_call("extra2", "step2")
    previous = best()
    room = 0
    funded = False
    if eligible and m in ("delay", "extend", "extend6", *GATES):
        room = CAP - used
        if room >= max(12_000_000, int(gate["high_tail"]) + 16_000_000):
            funded = True
            if m in ("extend", "extend6"):
                leading_call("extra4", "tail4")
            else:
                a = order[2]
                post("extra4", a, "tail4", latest[a]["commit"])
    require(
        cursor == len(search)
        and used == int(route["preproof"])
        and stop == route["stop"]
        and int(route["extra"]) == funded
        and room == int(route["fork_room"]),
        "call timing",
    )
    winner = best()
    require(
        winner["score"] == route["score"]
        and winner["witness"] == route["witness"]
        and previous["witness"] == route["prior_path"],
        "wrong score owner",
    )
    selection = [winner]
    if not trigger:
        if rule == "prior":
            selection = [previous]
        elif rule == "both":
            selection = [previous, winner]
        elif rule == "alternate":
            others = [
                r for r in search if r["arm"] in keep and r["arm"] != winner["arm"]
            ]
            if others:
                partner = min(others, key=lambda x: int(x["score"]))["arm"]
                checkpoint = "step2" if winner["step"] == "tail4" else "step0"
                selection += [
                    x for x in others if x["step"] == checkpoint and x["arm"] == partner
                ][:1]
    billed = set()
    bound = []
    aliases = 0
    for target in selection:
        allowance = 5_000_000 if trigger else 8_000_000
        if CAP - used < allowance or target["literal"] in billed:
            continue
        x = proofs[len(bound)]
        req = requests[x["folder"]]
        aliases += terminal_owner(target, x, req)
        require(req["limit"] == int(x["limit"]) == allowance, "wrong terminal purse")
        used += int(x["work"])
        billed.add(target["literal"])
        bound.append(target["commit"])
    require(
        bound == names(route["proof_inputs"]) and len(proofs) == len(bound),
        "proof mismatch",
    )
    charged = fee
    for i, (b, x) in enumerate(zip(usage, paid, strict=True)):
        require(
            i == int(b["index"])
            and x["case"] == c
            and x["arm"] == b["arm"]
            and x["step"] == b["step"]
            and int(x["work"])
            == int(b["bill"])
            <= int(b["limit"])
            == int(x["limit"])
            <= CAP - charged
            and charged == int(b["before"]),
            "ledger mismatch",
        )
        charged += int(x["work"])
        require(charged == int(b["after"]), "invoice")
    lower = max(paid, key=lambda r: int(r["lower"]))
    require(
        used == charged == int(route["used"]) <= CAP
        and int(lower["lower"]) <= int(route["score"])
        and lower["lower"] == route["lower"]
        and lower["proof"] == route["proof"],
        "stale owner",
    )
    require(
        all(
            sum(int(x[k]) for x in paid) == int(route[k])
            for k in (
                "jobs",
                "producer_work",
                "verify_work",
                "proof_work",
                "coordinate",
            )
        ),
        "different work",
    )
    proof_sha = ""
    if route["proof"]:
        n, proof_sha = credential(
            Path(route["proof"]), spec["alignment"], spec["reference"]
        )
        require(n == int(route["lower"]), "misbound proof")
    return {
        "case": c,
        "method": m,
        "rule": rule,
        "score": winner["score"],
        "lower": lower["lower"],
        "tree_sha": winner["literal"],
        "proof_sha": proof_sha,
        "charged": charged,
        "external_aliases": aliases,
        "cross_owner": int(winner["folder"] != lower["folder"]),
    }


def key(x):
    return x["case"], x["method"], x["rule"]


def run(d, check):
    root = d / "panel"
    out = root / "paid"
    files = [
        out / "lock.json",
        out / "summary.json",
        d / "race/gate.json",
        root / "four.json",
        root / "fees.json",
    ]
    for path in files:
        pin(path)
    specs = {r["case"]: r for r in read_rows(root / "roster.tsv")}
    offers = {
        (r["case"], r["method"]): r for r in read_rows(root / "paired/offers.tsv")
    }
    tariff = {
        r["case"]: int(r["process_ns"]) for r in read_rows(root / "paired/cost.tsv")
    }
    plans = {(r["case"], r["method"]): r for r in read_rows(d / "race/decisions.tsv")}
    gates = {r["case"]: r for r in read_rows(d / "race/gate.tsv")}
    calls = {r["folder"]: r for r in read_rows(out / "calls.tsv")}
    requests = {}
    marks = []
    for f, r in calls.items():
        requests[f], partial = itemize(r, specs[r["case"]], offers)
        if r["step"] == "terminal":
            steps(
                ledger(Path(f) / "run"),
                SHORT if int(r["limit"]) == 5_000_000 else FINISH,
            )
        marks.extend(partial)
    usage = defaultdict(list)
    for b in read_rows(out / "usages.tsv"):
        usage[key(b)].append(b)
    require(
        set(calls) == {x["folder"] for batch in usage.values() for x in batch},
        "unbilled calls",
    )
    required = {(c, m, r) for c in cases(d) for m in CORE + GATES for r in RULES}
    require(set(usage) == required, "missing schedules")
    owners = []
    for r in read_rows(out / "results.tsv"):
        c = r["case"]
        owners.append(
            audit(
                r,
                specs[c],
                usage[key(r)],
                calls,
                requests,
                plans,
                gates.get(c),
                tariff[c],
            )
        )
    require(
        {key(x) for x in owners} == required and len(owners) == len(required),
        "accounting gap",
    )
    for name, batch in (("marks", marks), ("owners", owners)):
        path = out / (name + ".tsv")
        table(path, batch, check=check or path.exists())
        files.append(path)
    seal(
        out / "audit.json",
        [
            *files,
            Path(__file__),
            Path(__file__).with_name("turns_panel_audit.py"),
            Path(__file__).with_name("stitches_panel_audit.py"),
        ],
        check,
    )
    print(d.name, len(owners), len(marks), digest(out / "audit.json"))


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("q", type=Path)
    p.add_argument("--check", action="store_true")
    a = p.parse_args()
    run(a.q.resolve(), a.check)
