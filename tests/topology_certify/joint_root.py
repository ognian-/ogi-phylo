"""Admission, exposure to independent proof replay and adaptive scheduling."""

import json
import sys
import tempfile
from pathlib import Path

from joint_cli import check_literal, invoke, replay
from joint_d2 import founder
from joint_g4 import run
from repl import load_fixture, require
from root_repair import patterns


def quartet(binary, tmp):
    # The first root starts three points behind the donor. No triple can beat
    # the donor's six. The four changes attain the independently proved five.
    names = ("abc", "def", "ghi", "jkl")
    first = (*map(tuple, names), ("p", "q"), "r")
    second = (*(((a, b), c) for a, b, c in names), ("p", "r"), "q")
    leaves = patterns("abcdefghijklpqr", "ab", "de", "gh", "jk", "pq")
    src, donor = [
        load_fixture(tmp / f"input-{i}.pb", b"AAAAA", leaves, [t])
        for i, t in enumerate((first, second))
    ]
    args = ("--donor", donor, "--root-degree", "1", "--root-work")
    out, summary, events = run(binary, tmp, src, "four", *args, "10000000", rounds=1)
    (event,) = [e for e in events if e["event"] == "root_repair"]
    require(
        event["scope"] == "advisory" and event["verified"] and event["eligible"], event
    )
    require(event["baseline"] == event["incumbent"] == 6 and event["total"] == 5, event)
    require(
        summary["root_requests"] == 1 and summary["root_work"] == event["work"], summary
    )
    require(check_literal(out / "root-000000.pb", summary) == (5, 0), event)
    trace = out / "root-000000.json"
    detail = json.loads(trace.read_bytes())
    (offer,) = detail["offers"]
    require(offer["baseline"] == 9 and len(offer["marks"]) == 4, offer)
    changes = [e for e in events if e.get("reason") == "root_repair"]
    commit, proof = changes
    require(
        commit["event"] == "commit"
        and commit["accepted"]
        and commit["root_request"] == 0,
        changes,
    )
    require(
        commit["generation"] == event["generation"] + 1 and commit["total"] == 5,
        changes,
    )
    require(
        proof["event"] == "proof" and proof["verified"] and proof["upper_bound"] == 5,
        changes,
    )
    require(summary["globally_optimal"] and summary["lower_bound"] == 5, summary)
    # Forecast diagnostics have no authority over either replay endpoint.
    trace.write_text('{"baseline": 0, "winner": 125}')
    replay(binary, out, summary)
    out, summary, events = run(
        binary, tmp, src, "limited", *args, "1", status="bounded", rounds=1
    )
    (event,) = [e for e in events if e["event"] == "root_repair"]
    require(
        event["stop"] == "work_cap"
        and not event["eligible"]
        and event["total"] is None,
        event,
    )
    require(
        summary["root_work"] <= 1 and not (out / "root-000000.pb").exists(), summary
    )
    require((summary["lower_bound"], summary["upper_bound"]) == (5, 6), summary)
    require(any(e["event"] == "request" for e in events), events)


def adaptive(binary, tmp):
    source, _ = founder(tmp)
    args = [
        "--contacts",
        "4",
        "--bundle-trials",
        "9",
        "--bundle-order",
        "spectral",
        "--bundle-pricing",
        "check",
        "--shape-work",
        "100000000",
        "--persistent-mib",
        "8",
    ]
    menus = []
    for mode in ("fixed", "adaptive"):
        extra = (
            ["--adaptive-profiles", "--root-work", "100000000"]
            if mode == "adaptive"
            else []
        )
        out, result, events = run(
            binary, tmp, source, mode, *args, *extra, rounds=2, status="bounded"
        )
        require(
            result["settings"].get("adaptive_profiles", False) == bool(extra), result
        )
        repairs = [e for e in events if e["event"] == "root_repair"]
        require(len(repairs) == (2 if extra else 0), repairs)
        for e in repairs:
            require(
                e["stop"] == "no_strict_gain"
                and not e["eligible"]
                and e["total"] is None,
                e,
            )
            require(not (out / f"root-{e['id']:06}.pb").exists(), e)
        rows = []
        for e in events:
            if e["event"] != "request":
                continue
            trace = json.loads((out / f"request-{e['id']:06}.json").read_bytes())
            b = trace["bundles"]
            for log in (e, b):
                if extra:
                    # Each successful admission changes the incumbent.
                    require(
                        log["reuse_policy"] == "local" and log["reuse_age"] == 1, log
                    )
                    require(log["persistent_hits"] == log["persistent_bytes"] == 0, log)
                else:
                    require("reuse_policy" not in log and "reuse_age" not in log, log)
            for price in b["prices"]:
                del price["work"]
            rows.append((b["prices"], b["winner"], e["total"], e["actual_ua"]))
        require(len(rows) == 2, rows)
        menus.append((rows, result["best_checked"]["literal_sha256"]))
    require(
        menus[0] == menus[1], "adaptive cold starts changed the prices or the winner"
    )

    for i, flags in enumerate(
        (
            ["--root-work", "2000"],
            ["--shared-grammar", "--root-degree", "1"],
            ["--root-repair", "--root-exchange"],
            ["--root-exchange", "--root-degree", "1"],
            ["--root-repair", "--root-work", "0"],
            ["--root-repair", "--rounds", "2"],
            ["--root-repair", "--root-degree", "3"],
            ["--root-repair", "--root-contacts", "5"],
            ["--root-repair", "--root-trials", "0"],
            ["--root-repair", "--root-combinations", "0"],
            ["--shared-grammar", "--adaptive-profiles", "--contacts", "2"],
            ["--root-repair", "--adaptive-profiles"],
        )
    ):
        out = tmp / f"invalid-{i}"
        invoke([binary, "joint", "--source", source, "--out", out, *flags], tmp, 2)
        require(not out.exists(), flags)


if __name__ == "__main__":
    binary = Path(sys.argv[1]).resolve(strict=True)
    with tempfile.TemporaryDirectory(prefix="joint-root-") as directory:
        quartet(binary, Path(directory))
        adaptive(binary, Path(directory))
    print("checked root-directed admission, proof replay and adaptive pricing")
