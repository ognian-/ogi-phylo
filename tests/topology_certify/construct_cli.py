"""Check constructive exchanges through the public controller and saved TREE interface."""

import argparse
import json
from pathlib import Path
from tempfile import TemporaryDirectory

from joint_cli import check_literal, invoke, replay
from repl import load_fixture, require, score_tree
from replay import native, parse_tree


def independent(path, leaves, ref):
    graph = native(path)
    _, children, root, score, _ = parse_tree(graph, literal=True)

    def tree(i):
        if not children[i]:
            return graph.names[i].decode()
        return tuple(tree(j) for j in children[i])

    shape = tree(children[root][0])
    require(
        score == score_tree(shape, leaves, ref)[0] and ref == graph.reference,
        "Sankoff score",
    )
    return score


def run(exe, root):
    ref = b"GAGCCGTC"
    leaves = dict(
        zip("abcd", (b"GATATCGC", b"TTTCTCTC", b"TTGATCGA", b"TTGCCGTA"), strict=True)
    )
    balanced = (("a", "b"), ("c", "d"))
    src = load_fixture(root / "input.pb", ref, leaves, [balanced])
    require(independent(src, leaves, ref) == 14, "input total")
    limit = 1_000_000

    def donor(tree, mode, output, work=limit, memory=1 << 26, code=0):
        line = invoke(
            [
                exe,
                "joint",
                "--construct-donor",
                tree,
                mode,
                output,
                str(work),
                str(memory),
                "30000",
            ],
            root,
            code,
        )
        if not line and code:
            return {}
        name, *values = line.split()
        require(name == "construct", line)
        row = dict(x.split("=", 1) for x in values)
        require(
            len(row) == len(values)
            and int(row["work"]) <= work
            and int(row["peak_bytes"]) <= memory,
            row,
        )
        if not code and row["status"] == "offered":
            require(
                independent(output, leaves, ref)
                == int(row["terminal"])
                < int(row["literal"]),
                row,
            )
            require(
                parse_tree(native(output), literal=True)[0]
                == parse_tree(native(tree), literal=True)[0],
                "observations",
            )
        return row

    quotes = {}
    for mode in ("ordered", "lookahead", "wide", "auto", "cross"):
        output = root / (mode + ".pb")
        r = donor(src, mode, output)
        quotes[mode] = r
        require(r["status"] == "offered", r)
    a, b = quotes["ordered"], quotes["lookahead"]
    require(a["ties"] == b["ties"] == "2" and a["sixth"] == b["sixth"] == "13", quotes)
    require(a["terminal"] == "13" and b["terminal"] == "12", quotes)
    require(
        quotes["wide"]["terminal"] == quotes["auto"]["terminal"]
        and quotes["cross"]["crossings"] == "2"
        and int(quotes["cross"]["terminal"]) <= int(quotes["wide"]["terminal"]) <= 12,
        quotes,
    )
    # Both cap stops leave the directory free of proposals. A valid repeat
    # at the exact cap may publish once and cannot overwrite the result.
    work = int(b["work"])
    cap = root / "cap.pb"
    for w, m in ((work - 1, 1 << 26), (work, 1024)):
        r = donor(src, "lookahead", cap, w, m, 2)
        require(not cap.exists() and r["status"] == "limit", r)
    donor(src, "lookahead", cap, work)
    saved = cap.read_bytes()
    donor(src, "ordered", cap, code=2)
    require(
        saved == cap.read_bytes() == (root / "lookahead.pb").read_bytes(), "overwrite"
    )
    absent = root / "absent.pb"
    donor(src, "bad", absent, code=2)
    invalid = load_fixture(
        root / "dag.pb", ref, leaves, [balanced, ("b", ("a", ("c", "d")))]
    )
    donor(invalid, "wide", absent, code=2)
    require(
        donor(src, "direct", absent)["reason"] == "shape" and not absent.exists(),
        "inapplicable",
    )
    ternary = load_fixture(root / "ternary.pb", ref, leaves, [("a", "b", ("c", "d"))])
    for mode in ("ordinary", "resolve", "direct"):
        q = donor(ternary, mode, root / (mode + ".pb"))
        require(q["reason"] in ("strict", "no_gain"), q)
    star = load_fixture(root / "star.pb", ref, leaves, [tuple("abcd")])
    for mode in ("refine", "auto", "cross"):
        row = donor(star, mode, root / ("star-" + mode + ".pb"))
        require(row["refinements"] == "8" and row["status"] == "offered", row)

    def shared(name, *options):
        dest = root / name
        cmd = [
            exe,
            "joint",
            "--source",
            src,
            "--out",
            dest,
            "--rounds",
            "0",
            "--shared-grammar",
            "--proof-candidates",
            "0",
            "--unguided",
            "--proof-work",
            "1000000",
            *options,
        ]
        import subprocess

        res = subprocess.run(
            cmd, capture_output=True, check=False, text=True, timeout=60
        )
        require(res.returncode in (0, 3), (res.stdout, res.stderr))
        summary = json.loads((dest / "RESULT.json").read_text())
        replay(exe, dest, summary)
        ledger = [
            json.loads(line)
            for line in (dest / "LEDGER.jsonl").read_text().splitlines()
        ]
        require(
            check_literal(dest / "witness.pb", summary)[0]
            == summary["best_checked"]["TOTAL"],
            "best witness",
        )
        return dest, summary, ledger

    base, _, events = shared("limit", "--construct", "wide", "--construct-work", "1")
    require(
        [e["status"] for e in events if e["event"] == "construct"] == ["limit"],
        "construction limit",
    )
    require(not list(base.glob("construct-*.pb")), "uncommitted proposal")
    dest, s, events = shared(
        "held",
        "--grammar-snapshot",
        base / "grammar-000000",
        "--construct",
        "lookahead",
        "--construct-passes",
        "3",
        "--construct-retain",
    )
    proposals = [e for e in events if e["event"] == "construct"]
    require(proposals[0]["imported"] and proposals[0]["terminal"] == 12, proposals)
    require(
        len(proposals[0]["moves"]) == 2
        and (dest / "construct-000000.pb").read_bytes() == saved,
        "order",
    )
    require(
        s["best_checked"]["TOTAL"] <= 12 and s["searches"] == 0 and not s["pending"], s
    )
    require(
        any(
            e.get("reason") == "construct" and e["event"] == "commit" and e["accepted"]
            for e in events
        ),
        events,
    )
    require(
        any(
            e.get("reason") == "pre_construct" and e["event"] == "proof" for e in events
        ),
        events,
    )
    for extra in (
        ["--construct-work", "10"],
        ["--construct-retain"],
        ["--construct", "unknown"],
        ["--construct", "ordered", "--construct-passes", "17"],
        ["--construct", "wide", "--construct-work", "0"],
    ):
        invoke(
            [
                exe,
                "joint",
                "--shared-grammar",
                "--source",
                src,
                "--out",
                root / "bad",
                *extra,
            ],
            root,
            2,
        )
        require(not (root / "bad").exists(), "invalid configuration accepted")

    # Each site asks for a different cherry. Neither can be built by
    # one strict NNI. A single crossing realizes both on the same tree.
    ref = b"AA"
    leaves = {"a": b"CA", "b": b"AC", "c": b"CA", "d": b"AC"}
    src = load_fixture(root / "crossing.pb", ref, leaves, [balanced])
    require(donor(src, "wide", absent)["reason"] == "no_gain", "strict stall")
    path = root / "crossed.pb"
    row = donor(src, "cross", path)
    require(row["crossed"] == "1" and row["terminal"] == "2", row)
    dest, result, events = shared("both", "--construct", "cross")
    event = next(e for e in events if e["event"] == "construct")
    require(event["crossed"] and event["moves"] == [] and event["count"] == 1, event)
    require(result["best_checked"]["TOTAL"] == 2, result)
    require((dest / "construct-000000.pb").read_bytes() == path.read_bytes(), "cross")

    # Invariant runs can be skipped while pricing, but traceback must
    # emit the mutations at the original 1-based positions.
    def pad(s):
        return b"G" * 70 + s[:1] + b"T" * 80 + s[1:] + b"C" * 13

    ref = pad(ref)
    leaves = {name: pad(seq) for name, seq in leaves.items()}
    padded = load_fixture(root / "spaced.pb", ref, leaves, [balanced])
    spaced = donor(padded, "cross", root / "spaced-donor.pb")
    for key in ("terminal", "start", "debit", "crossed", "crossings", "ties"):
        require(spaced[key] == row[key], (key, spaced))
    constant = load_fixture(
        root / "constant.pb", ref, dict.fromkeys(leaves, ref), [balanced]
    )
    require(donor(constant, "cross", absent)["reason"] == "no_gain", "constant")


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("binary", type=Path)
    with TemporaryDirectory() as temp:
        run(cli.parse_args().binary.resolve(), Path(temp))
