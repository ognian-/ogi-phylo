"""Publish an overlapping pair union through the shared writer and verify it."""

import json
import sys
import tempfile
from pathlib import Path

from joint_cli import check_literal, invoke, replay
from joint_g4 import run
from repl import require
from root_expand import alternatives, overlap, write_inputs


def exercise(binary, root):
    source, donor = write_inputs(root, overlap())
    flags = ["--donor", donor, "--root-work", "10000000", "--root-expand", "0"]
    cold = None
    for name, options in [
        ("cold", ["--root-cold"]),
        ("reuse", []),
        ("local-cap", ["--root-expand-work", "1"]),
    ]:
        out, result, events = run(
            binary, root, source, name, *flags, *options, status="bounded", rounds=1
        )
        settings = result["settings"]
        require(
            settings["root_cold"] == (name == "cold") and settings["root_expand"] == 0,
            settings,
        )
        (event,) = [e for e in events if e["event"] == "root_repair"]
        require(
            event["scope"] == "advisory" and event["eligible"] and event["verified"],
            event,
        )
        expansion = event["expansion"]
        trace_file = out / "root-000000.json"
        trace = json.loads(trace_file.read_bytes())["expansion"]
        require(all(trace[k] == v for k, v in expansion.items()), trace)
        require(event["incumbent"] == 54 and expansion["before"] == 53, event)
        if name == "local-cap":
            # Subsequent producers remain free to improve on this literal.
            price = 53
            require(
                expansion["stop"] == "work_cap" and expansion["winner"] is None,
                expansion,
            )
        else:
            price = 52
            require(
                expansion["stop"] == "complete" and expansion["pivot"] == 1, expansion
            )
            row = trace["frontier"][expansion["winner"]]
            require(row["marks"] == [0, 1, 5] and row["total"] == 52, row)
            if name == "cold":
                cold = trace
                require(not expansion["reused"], expansion)
            else:
                require(cold["frontier"] == trace["frontier"], trace)
                require(
                    expansion["reused"] and expansion["products"] < cold["products"],
                    trace,
                )
        require(check_literal(out / "root-000000.pb", result) == (price, 3), event)
        commit, evidence = [e for e in events if e.get("reason") == "root_repair"]
        require(
            commit["event"] == "commit"
            and commit["accepted"]
            and commit["total"] == price,
            commit,
        )
        require(
            evidence["event"] == "proof"
            and evidence["verified"]
            and evidence["upper_bound"] == price,
            evidence,
        )
        require(result["lower_bound"] < result["upper_bound"] <= price, result)
        # Advisory mode scores cannot supply a replay endpoint.
        trace_file.write_text('{"expansion":{"best":0,"winner":0}}')
        replay(binary, out, result)

    panel = root / "modes"
    panel.mkdir()
    source, donor = write_inputs(panel, alternatives(), dag=True)
    _, result, events = run(
        binary,
        panel,
        source,
        "spectral",
        "--donor",
        donor,
        "--root-work",
        "10000000",
        "--root-expand",
        "3",
        "--root-order",
        "spectral",
        rounds=1,
    )
    (event,) = [e for e in events if e["event"] == "root_repair"]
    x = event["expansion"]
    require(
        result["settings"]["root_order"] == x["order"] == "spectral"
        and x["iterations"] == 6,
        event,
    )
    require(
        0 < x["mode_work"] <= x["selection_work"] and x["added"] == 3 < x["neighbors"],
        event,
    )
    require(result["lower_bound"] == result["upper_bound"] == 21, result)
    for i, bad in enumerate(
        [
            ["--root-expand", "0"],
            ["--root-work", "100", "--root-cold"],
            ["--root-work", "100", "--root-order", "residual"],
            ["--root-work", "100", "--root-expand-work", "2"],
        ]
    ):
        out = panel / f"bad{i}"
        invoke(
            [
                binary,
                "joint",
                "--source",
                source,
                "--out",
                out,
                "--shared-grammar",
                *bad,
            ],
            panel,
            2,
        )
        require(not out.exists(), bad)


if __name__ == "__main__":
    with tempfile.TemporaryDirectory(prefix="joint-expand-") as tmp:
        exercise(Path(sys.argv[1]).resolve(strict=True), Path(tmp))
    print("incremental repair admission, proof separation and local work cap passed")
