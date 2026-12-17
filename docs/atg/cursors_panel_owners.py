"""Reconcile each budget, guard, arm, optional terminal purchase, and endpoint owner."""

import argparse
from collections import defaultdict
from hashlib import sha256
from pathlib import Path

from construct_panel_donors import seal
from cursors_panel_plan import ARMS, CASES, FINAL, LIVE_CAP, METHODS
from frontier_actions import digest, ledger, read, require, table
from preserve_panel_owners import credential
from reach_panel_runs import pin
from response_work import intake
from survive_predict import read_rows


def exposure(rows, keep):
    def first_score(rs):
        return min(rs, key=lambda r: int(r["score"]))

    def first_proof(rs):
        return max(rs, key=lambda r: int(r["lower"]))

    available = [r for r in rows if r["arm"] == "initial" or r["arm"] in keep]
    best = first_score(rows)
    proof = first_proof(rows)
    return (
        best,
        proof,
        int(first_score(available)["score"]),
        int(first_proof(available)["lower"]),
    )


def verified_envelope(path):
    lines = path.read_bytes().splitlines(keepends=True)
    checksum = sha256(b"".join(lines[:4])).hexdigest()
    require(
        len(lines) == 5 and lines[4] == (checksum + "\n").encode(), "commit envelope"
    )
    return checksum


def verify_call(r, spec, offers):
    folder = Path(r["folder"])
    run = folder / "run"
    arm, step = r["arm"], r["step"]
    events = ledger(run)
    request = read(folder / "request.json")
    commits = [e for e in events if e["event"] == "commit"]
    receipt = read(folder / "check.stdout")
    result = read(run / "RESULT.json")
    require(
        request["limit"] == int(r["limit"]) == result["online_work"]
        and result["online_used"] == int(r["work"]) <= request["limit"],
        "native limit",
    )
    require(
        digest(run / "LEDGER.jsonl") == r["ledger"]
        and digest(folder / "check.stdout") == r["receipt"]
        and digest(Path(r["witness"])) == r["literal"]
        and receipt["best_checked"]["TOTAL"] == int(r["score"]),
        "receipt drift",
    )
    require(
        receipt["reference_sha256"] == spec["reference"]
        and receipt["observations_sha256"] == spec["alignment"],
        "wrong problem",
    )
    if r["proof"]:
        owned, _ = credential(Path(r["proof"]), spec["alignment"], spec["reference"])
        require(owned == int(r["lower"]) == receipt["lower_bound"], "wrong proof")
    else:
        require(receipt["lower_bound"] is None and not int(r["lower"]), "lost proof")
    proof = [p for p in events if p["event"] == "proof"]
    require(
        all(
            (
                c["commit_sha256"]
                == verified_envelope(run / c["snapshot"] / "COMMIT.txt")
            )
            for c in commits
        ),
        "commit identity",
    )
    by = {c["snapshot"]: c["commit_sha256"] for c in commits}
    require(
        all(by[p["snapshot"]] == p["commit_sha256"] for p in receipt["evidence"]),
        "stale proof ancestry",
    )
    donors = [c for c in commits if c["reason"] == "donor"]
    require(
        len(donors) == 2 * int(step == "step0" and arm != "none")
        and all(c["accepted"] for c in donors),
        "missing admission",
    )
    if donors:
        if arm == "shared":
            require(
                digest(run / "unpaired-000000.pb")
                == offers[r["case"], "natural"]["neutral_sha"],
                "unpaired source",
            )
        else:
            for i, k in enumerate(("neutral", "child")):
                require(
                    digest(run / f"donor-{i:06}.pb")
                    == offers[r["case"], arm][k + "_sha"],
                    "donor mismatch",
                )
    if int(r["deferred"]):
        require(
            not proof
            and not result["fresh_verify_work"]
            and not result["fresh_proof_work"],
            "unfunded proof",
        )
    # Reconstruct the native cumulative meter at every publication, including fees
    # already paid for earlier proof attempts in the same invocation.
    attempted = 0
    prior = []
    imported = sum(f.stat().st_size for f in (run / "import").glob("*"))
    for i, e in enumerate(events):
        if e["event"] == "commit":
            prior.append(e)
            bill = (
                sum(
                    e[k]
                    for k in (
                        "producer_work",
                        "chart_work",
                        "trace_work",
                        "publication_work",
                        "membership_work",
                    )
                )
                + attempted
                + imported
                + intake(run, events[: i + 1], prior)
                + int(r["coordinate"])
            )
            require(e["online_used"] == bill, "checkpoint disagrees with final bill")
        elif e["event"] == "proof":
            attempted += e["work"] + e["guide_work"] + e["verify_work"]
    require(attempted == int(r["proof_work"]) + int(r["verify_work"]), "proof costs")
    return request


def inspect(r, spec, calls, requests, usages, menu, share, root):
    case, method = r["case"], r["method"]
    decision = read(root / case / "choices.json")
    entry = read(root / case / "opening.json")
    keep = decision["choices"][method]
    rows = [calls[b["folder"]] for b in usages]
    first = rows[0]
    defer = int(first["unresolved"])
    require(
        int(r["defer"]) == defer == decision["trigger"]
        and r["continuation"] == ",".join(keep),
        "unsealed choices",
    )
    expected = [("initial", "initial")]
    opening = ARMS[:1] if method == "single" and not defer else ARMS
    expected.extend((a, "step0") for a in opening)
    expected.extend((a, s) for s in ("step2", "tail4") for a in keep)
    start = (menu + share + 79) // 80
    require(start == int(r["fee"]) == decision["fee"], "tariff")
    spent = start
    count = len(rows) - defer

    def estimate(a, s):
        if s == "initial":
            return 0
        if s == "step0":
            return entry["quotes"][a]
        if s == "terminal":
            return FINAL
        return decision["quotes"][a][
            "deadline_first" if s == "step2" else "deadline_tail"
        ]

    if r["stop"]:
        status, a, s = r["stop"].split("/")
        if status == "guard":
            require(
                expected[count] == (a, s),
                "bad paused action",
            )
            require(
                LIVE_CAP
                - start
                - sum(int(x["work"]) for x in rows[:count])
                - defer * FINAL
                < max(12000000, estimate(a, s)),
                "affordable action withheld",
            )
        else:
            require(
                status == "partial"
                and expected[count - 1] == (a, s)
                and not int(rows[count - 1]["complete"]),
                "partial call",
            )
    else:
        require(count == len(expected), "missing invocation")
    best = min(rows[:count], key=lambda item: int(item["score"]))
    order = expected[:count] + ([(best["arm"], "terminal")] if defer else [])
    latest = {}
    for i, ((a, s), x, b) in enumerate(zip(order, rows, usages, strict=True)):
        require(
            x["case"] == case
            and x["arm"] == b["arm"] == a
            and x["step"] == b["step"] == s
            and int(b["index"]) == i,
            "wrong route",
        )
        target = (
            spec["source_sha"]
            if i == 0
            else best["commit"]
            if s == "terminal"
            else first["commit"]
            if s == "step0"
            else latest[a]
        )
        require(target == requests[x["folder"]]["owner"], "foreign parent")
        latest[a] = x["commit"]
        limit = (
            FINAL if s == "terminal" else LIVE_CAP - spent - (defer * FINAL if i else 0)
        )
        require(
            int(x["deferred"]) == int(bool(defer and i and s != "terminal")),
            "different reserve",
        )
        require(
            spent == int(b["before"])
            and limit == int(b["limit"]) == int(x["limit"])
            and int(b["bill"]) == int(x["work"]) <= limit,
            "debit",
        )
        require(
            int(b["estimate"]) == estimate(a, s) <= limit
            and (s == "terminal" or limit >= 12000000),
            "underfunded dispatch",
        )
        spent += int(x["work"])
        require(spent == int(b["after"]) <= LIVE_CAP, "overspent")
    winner, proof, kept, retained = exposure(rows, keep)
    require(
        spent == int(r["used"])
        and int(r["score"]) == int(winner["score"]) <= kept
        and winner["witness"] == r["witness"]
        and proof["proof"] == r["proof"]
        and int(r["lower"]) == int(proof["lower"]) >= retained,
        "endpoint ownership",
    )
    require(bool(proof["proof"]) == bool(int(r["lower"])), "unbacked claim")
    return {
        "case": case,
        "method": method,
        "used": spent,
        "score": r["score"],
        "lower": r["lower"],
        "retained_score": kept,
        "retained_lower": retained,
        "upper_saved": kept - int(r["score"]),
        "proof_saved": int(r["lower"]) - retained if retained else 0,
        "proof_recovered": int(not retained and bool(r["proof"])),
        "cross_owner": int(bool(r["proof"]) and winner["folder"] != proof["folder"]),
        "proof_sha": digest(Path(r["proof"])) if r["proof"] else "",
        "witness_sha": winner["literal"],
    }


def run(w, check):
    root = w / "panel/live"
    lock = root / "summary.json"
    pin(lock)
    pin(root / "lock.json")
    offers = {(r["case"], r["method"]): r for r in read_rows(w / "paired/offers.tsv")}
    specs = {r["case"]: r for r in read_rows(w / "panel/roster.tsv")}
    calls = {r["folder"]: r for r in read_rows(root / "calls.tsv")}
    requests = {k: verify_call(v, specs[v["case"]], offers) for k, v in calls.items()}
    bills = defaultdict(list)
    for r in read_rows(root / "usages.tsv"):
        bills[r["case"], r["method"]].append(r)
    require(set(bills) == {(c, m) for c in CASES for m in METHODS}, "missing policy")
    require(
        {b["folder"] for bs in bills.values() for b in bs} == set(calls),
        "unbilled call",
    )
    menu = {r["case"]: int(r["process_ns"]) for r in read_rows(w / "paired/cost.tsv")}
    share = round(read(w / "race/cost.json")["cpu_s"] * 1e9 / len(specs))
    out = [
        inspect(
            r,
            specs[r["case"]],
            calls,
            requests,
            bills[r["case"], r["method"]],
            menu[r["case"]],
            share,
            root,
        )
        for r in read_rows(root / "results.tsv")
    ]
    require(
        len(out) == len(bills) == len({(r["case"], r["method"]) for r in out}),
        "coverage",
    )
    path = root / "owners.tsv"
    table(path, out, check=check or path.exists())
    seal(root / "owners.json", [Path(__file__), lock, path], check)
    print("portfolio audit", len(out), len(calls), digest(path))


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("q", type=Path)
    p.add_argument("--check", action="store_true")
    args = p.parse_args()
    run(args.q.resolve(), args.check)
