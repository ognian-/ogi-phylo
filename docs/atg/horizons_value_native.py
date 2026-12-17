"""Recompute native choices from the observed cursor history and match paid paths."""

import argparse
from pathlib import Path

from alternatives_rights import read_rows, verify_pins
from construct_panel_donors import seal
from frontier_actions import digest, ledger, require
from horizons_value_fit import STOP, decode, history, quote
from horizons_value_grade import matched
from horizons_value_open import signature
from reversals_panel_grade import frontier, key
from stitches_rights import owner, save
from stitches_rights_grade import verify_call

METHODS = ("native_stop", "native_review", "native_fixed", "native_fixed_stop")


def decision(event, mark, token, jobs, stopping):
    heads = (
        [quote(token, mark.inputs(i), jobs) for i in (0, 1)]
        if mark.complete()
        else [(0, 0, 0)] * 2
    )
    chosen = min(range(2), key=lambda j: (-heads[j][2], mark.prices[j], j))
    expected = {
        "searches": len(mark.order),
        "snapshot": f"search-{len(mark.order) - 1:06d}",
        "total": mark.total,
        "jobs": jobs,
        "horizon": jobs,
        "complete": mark.complete(),
        "cursor": chosen,
        "stop": bool(stopping and mark.complete() and heads[chosen][2] <= STOP),
    }
    for i, head in enumerate(heads):
        expected[f"age{i}"] = mark.order[::-1].index(str(i))
        for field, x in zip(("probability", "size", "return"), head, strict=True):
            expected[field + str(i)] = x
    require(all(event[k] == v for k, v in expected.items()), "decision recomputation")
    return expected


def reconcile(study, token, period, record, forced, plan, account):
    k = owner(record)
    cap = int(plan["cap"])
    method = record["method"]
    source = Path(record["folder"])
    order = record["order"]
    actual = verify_call(record, forced)
    require(
        source
        == study
        / "dispatch/live"
        / ("short" if period == 1 else "long")
        / method
        / k[0]
        / k[1],
        "native archive",
    )
    total = int(record["total"])
    require(
        int(record["spent"]) == int(plan["spent"])
        and total == actual["work"] + int(plan["spent"]) + int(plan["reserve"]) <= cap
        and actual["limit"] == int(plan["remaining"]),
        "paid native cap",
    )
    oldseq = history(forced["folder"], forced["policy"])
    seq = history(source, record["policy"])
    require(
        [signature(x) for x in seq] == [signature(x) for x in oldseq],
        "native path drift",
    )
    require(
        order == forced["order"] == seq[-1].order and order.startswith("01"),
        "native prefix",
    )
    for f in ("price", "floor", "jobs", "alignment", "reference", "limit"):
        require(record[f] == forced[f], "native endpoint " + f)
    for file in ("source.pb", "witness.pb"):
        require(
            digest(Path(record["checkpoint"]) / file)
            == digest(Path(forced["checkpoint"]) / file),
            "owner bytes",
        )
    log = ledger(source / "run")
    revoked = False
    n = 0
    count = 0
    planned = 2 + 2 * period
    for e in log:
        if e["event"] == "cursor-decision":
            require(
                not revoked
                and count == (2 + period * n)
                and (not n or method in ("native_stop", "native_review")),
                "unexpected review",
            )
            d = decision(
                e,
                seq[count - 1],
                token,
                2 * (planned - count),
                method.endswith("_stop"),
            )
            revoked = d["stop"]
            if not revoked and count < len(order):
                require(str(d["cursor"]) == order[count], "misrouted")
            n += 1
        if e["event"] == "search":
            require(not revoked, "unpaid continuation")
            count += 1
    require(
        count == len(order)
        and bool(int(record["stopped"])) == revoked
        and n == int(record["decisions"]),
        "decision count",
    )
    for run in (forced, record):
        require(
            int(run["floor"])
            == max(
                actual["lower"], int(account["start_floor"]), int(account["tbr_floor"])
            ),
            "carried proof",
        )
    original = frontier(plan, forced, account)
    realized = frontier(plan, record, account)
    ceiling, x, y = matched(realized, original)
    return {
        "group": k[0],
        "case": k[1],
        "method": method,
        "policy": record["policy"],
        "order": order,
        "decisions": n,
        "stopped": int(revoked),
        "jobs": int(record["jobs"]),
        "score": actual["total"],
        "lower": int(record["floor"]),
        "work": total,
        "forced": int(forced["total"]),
        "delta": total - int(forced["total"]),
        "matched_cap": ceiling,
        "matched_gain": y[1] - x[1],
        "matched_floor": x[2] - y[2],
        "receipt": actual["receipt"],
        "ledger": digest(source / "run/LEDGER.jsonl"),
    }


def audit(root, period, methods, check):
    tag = "short" if period == 1 else "long"
    q = root / "value" / tag
    panel = root / "panel" if period == 1 else root / "panel/long"
    files = [
        root / "dispatch/native.json",
        panel / "audit.json",
        q / "choices.json",
        q.parent / "training.json",
    ]
    for f in files:
        verify_pins(f)
    token = decode((q.parent / "native.txt").read_text())
    indexed = lambda name: {key(r): r for r in read_rows(panel / (name + ".tsv"))}
    plans, accounts, forced = (indexed(s) for s in ("schedule", "accounts", "live-all"))
    expected = {
        (*owner(r), r["method"]): r["policy"] for r in read_rows(q / "choices.tsv")
    }
    for m in methods:
        src = root / "dispatch" / tag / f"{m}.tsv"
        rows = read_rows(src)
        require(len(rows) == len(set(map(owner, rows))) == 80, "dispatch denominator")
        checked = []
        for r in rows:
            k = owner(r)
            p = (
                expected[*k, m]
                if m != "native_fixed_stop"
                else (
                    "01"
                    if expected[*k, "native_stop"] == "01"
                    else expected[*k, "native_fixed"]
                )
            )
            require(r["method"] == m and r["policy"] == p, "unfrozen policy")
            i = key(r)
            checked.append(
                reconcile(root, token, period, r, forced[i], plans[i], accounts[i])
            )
        path = q / f"dispatch-{m}.tsv"
        save(path, checked, check)
        files.extend((src, path))
        print(
            tag,
            m,
            len(checked),
            sum(r["decisions"] for r in checked),
            sum(r["delta"] for r in checked),
            flush=True,
        )
    if tuple(methods) == METHODS:
        seal(q / "dispatch.json", [Path(__file__).resolve(), *files], check)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("methods", nargs="*")
    cli.add_argument("--check", action="store_true")
    cli.add_argument("--long", action="store_true")
    args = cli.parse_args()
    audit(
        args.archive.resolve(),
        3 if args.long else 1,
        args.methods or METHODS,
        args.check,
    )
