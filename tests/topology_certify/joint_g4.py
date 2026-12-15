"""Public round trips for bounded contact construction and shared topology proofs."""

import json
import sys
import tempfile
from pathlib import Path

from grammar_joint_cli import instance
from joint_cli import check_literal, invoke, replay
from repl import binary_shapes, load_fixture, require, score_tree


def run(binary, root, source, tag, *args, status="optimal", rounds=0):
    out = root / tag
    command = [
        binary,
        "joint",
        "--shared-grammar",
        "--source",
        source,
        "--out",
        out,
        "--seconds",
        "60",
        "--rounds",
        str(rounds),
        "--slice-jobs",
        "1",
        "--proof-candidates",
        "0",
        *args,
    ]
    invoke(command, root, 0 if status == "optimal" else 3)
    result = json.loads((out / "RESULT.json").read_bytes())
    require(result["status"] == status, result)
    events = [
        json.loads(line) for line in (out / "LEDGER.jsonl").read_bytes().splitlines()
    ]
    replay(binary, out, result)
    total, ua = check_literal(out / "witness.pb", result)
    require(
        (total, ua)
        == (result["best_checked"]["TOTAL"], result["best_checked"]["actual_UA"]),
        result,
    )
    return out, result, events


def reject_changes(binary, folder, event):
    """The verifier has to reconstruct every cell on a fresh process."""

    def verify(units, code):
        return invoke(
            [binary, "joint", "--verify-g4", folder, str(units), "268435456", "60000"],
            folder.parent,
            code,
        )

    budget = event["verify_work"]
    require(json.loads(verify(budget, 0))["work"] == budget, event)
    verify(budget - 1, 2)
    receipt = folder / "proof.txt"
    original = receipt.read_bytes()
    lines = original.splitlines(keepends=True)
    changes = [original.replace(b"G4-1", b"G4-2"), original[:-1], original + b"\n"]
    for row in (1, 2, 3, 5, 6, len(lines) - 1):
        changed = lines.copy()
        digit = changed[row][:1]
        changed[row] = (b"0" if digit != b"0" else b"1") + changed[row][1:]
        changes.append(b"".join(changed))
    if event["method"] == "shape":
        # Repeated originals, fewer shape cells and missing rows.
        changes.extend(
            [
                b"".join(lines[:7] + [lines[6]] + lines[8:]),
                b"".join(lines[:-1]) + lines[-1].rsplit(b" ", 1)[0] + b"\n",
                b"".join(lines[:-1]),
            ]
        )
    try:
        for bad in changes:
            require(bad != original, bad)
            receipt.write_bytes(bad)
            verify(100_000_000, 2)
    finally:
        receipt.write_bytes(original)


def coverage(binary, root):
    source, donor, _, _ = instance(root, 1)
    args = [
        "--proof-work",
        "1",
        "--shape-work",
        "100000000",
        "--coverage-work",
        "100000000",
    ]
    out, result, events = run(binary, root, donor, "coverage", *args)
    require(
        result["lower_bound"]
        == result["upper_bound"]
        == result["grammar"]["total"]
        == 6,
        result,
    )
    panel, split = [x for x in events if x.get("format") == "g4-v1"]
    require(panel["independent"] == 5 and panel["totals"] == [6, 6, 7], panel)
    require(split["inside_count"] == 3 and split["outside_count"] == 102, split)
    require(split["inside_minimum"] == 7 and split["outside_minimum"] == 6, split)
    for event in (panel, split):
        reject_changes(binary, out / event["dir"], event)
    replay(binary, out, result)
    # A different grammar may use the complete proof on the same basis.
    prior = out / split["dir"]
    _, imported, _ = run(binary, root, source, "import", "--prior-g4", prior)
    require(
        imported["best_checked"]["TOTAL"] == 6
        and imported["proofs"] == ["proof-000000"],
        imported,
    )
    # Capped production or verification cannot contribute to either endpoint.
    for tag, stopped in [
        (
            "price-stop",
            ["--proof-work", "1", "--shape-work", "1", "--coverage-work", "1"],
        ),
        ("replay-stop", [*args, "--verify-work", "1"]),
    ]:
        _, summary, rows = run(binary, root, source, tag, *stopped, status="unresolved")
        require(summary["lower_bound"] is None and not summary["proofs"], summary)
        require(not any(x.get("verified") for x in rows), rows)
    # A complete proof and the recovered literal have different budgets.
    _, capped, _ = run(binary, root, source, "tree-stop", *args, "--recovery-work", "1")
    require(capped["upper_bound"] == 6 and capped["witness_gap"] == 1, capped)
    # Neither a modified scope nor an extra witness can turn into an attainment.
    ledger = out / "LEDGER.jsonl"
    original = ledger.read_bytes()
    ledger.write_bytes(original.replace(b'"method":"shape"', b'"method":"coverage"'))
    replay(binary, out, None)
    ledger.write_bytes(original)
    forged = prior / "witness.pb"
    forged.write_bytes(source.read_bytes())
    replay(binary, out, None)
    forged.unlink()
    replay(binary, out, result)
    return prior


def fixture(root, name, columns, optimal=False):
    """Selected synthetic controls 10, 17 and 27 from seed 9165."""
    names = [f"x{j:02}" for j in range(18)]
    ref = b"A" * len(columns)
    leaves = {
        n: bytes(col[j] for col in columns) if j < len(columns[0]) else ref
        for j, n in enumerate(names)
    }
    if optimal:
        # Projecting away reference tips cannot increase the optimum.
        # Attaching them back at the fixed reference costs zero.
        cases = [
            (score_tree(t, leaves, ref)[0], t) for t in binary_shapes(tuple(names[:6]))
        ]
        require(len(cases) == 945, len(cases))
        score, tree = min(cases, key=lambda x: x[0])
        require(score == 33, score)
        rest = names[6:]
    else:
        tree, rest = names[0], names[1:]
    for n in rest:
        tree = tree, n
    return load_fixture(root / name, ref, leaves, [tree])


def closure(binary, root, stale):
    source = fixture(
        root,
        "close.pb",
        [
            b"ACCGCC",
            b"CCACTA",
            b"CACGAT",
            b"ACCCTA",
            b"CACACG",
            b"CACTCC",
            b"CCATTC",
            b"ACCCAT",
            b"CCACGT",
            b"CACGGT",
            b"ACCCAA",
        ],
        optimal=True,
    )
    _, result, events = run(
        binary,
        root,
        source,
        "close",
        "--shape-work",
        "30000000",
        "--coverage-work",
        "10000000",
    )
    regular, shape, outside = [x for x in events if x["event"] == "proof"]
    require(regular["upper_bound"] == result["lower_bound"] == 33, regular)
    require(shape["totals"] == [33, 33, 33] and shape["independent"] == 29, shape)
    require(not outside["verified"] and outside["lower_bound"] is None, outside)
    invoke(
        [
            binary,
            "joint",
            "--shared-grammar",
            "--source",
            source,
            "--out",
            root / "stale",
            "--prior-g4",
            stale,
        ],
        root,
        2,
    )


def construct(binary, root):
    source = fixture(
        root,
        "construct.pb",
        [
            b"ACCTTC",
            b"CACCAA",
            b"ACCCGT",
            b"CACGTG",
            b"CACGCA",
            b"ACCTAG",
            b"CCACGG",
            b"CCAATT",
            b"ACCCTC",
            b"ACCCAT",
            b"CACGTC",
            b"CACGAC",
            b"CACGGC",
            b"CCACTT",
            b"ACCAGC",
        ],
    )
    baseline = None
    for mode in ("direct", "bank", "check"):
        out, result, events = run(
            binary,
            root,
            source,
            mode,
            "--shape-work",
            "30000000",
            "--contacts",
            "4",
            "--bundle-trials",
            "64",
            "--bundle-order",
            "signed",
            "--bundle-pricing",
            mode,
            status="bounded",
            rounds=1,
        )
        panel = next(x for x in events if x.get("method") == "shape")
        request = next(x for x in events if x["event"] == "request")
        detail = json.loads((out / "request-000000.json").read_bytes())
        q = detail["bundles"]
        require(
            q["induced_triple"] == [1, 2, 0] and request["shape_proof"] == panel["dir"],
            q,
        )
        require(panel["totals"] == [48, 47, 46] and result["lower_bound"] >= 46, panel)
        require(q["trials"] > 4 and q["contacts"] == 4, q)
        require(bool(q["bank_hits"]) == (mode != "direct"), q)
        require(bool(q["direct_work"]) == (mode != "bank"), q)
        require(
            request["verified"] and request["total"] == 50 and request["eligible"],
            request,
        )
        require(result["grammar"]["total"] <= 50, result)
        require(q["saved"] - q["lost"] == 2, q)
        prices = [(p["ids"], p["total"], p["ua"], p["triple"]) for p in q["prices"]]
        actual = prices, (out / "request-000000.pb").read_bytes()
        if baseline is not None:
            require(actual == baseline, mode)
        baseline = actual

    out, _, _ = run(
        binary,
        root,
        source,
        "exposure",
        "--contacts",
        "4",
        "--bundle-order",
        "exposure",
        "--bundle-pricing",
        "check",
        status="bounded",
        rounds=1,
    )
    q = json.loads((out / "request-000000.json").read_bytes())["bundles"]
    estimates = [p for p in q["prices"] if p["method"] == "exposure"]
    require(estimates and all(p["fanout"] >= p["exposure"] for p in estimates), q)

    for args in [
        ["--contacts", "0"],
        ["--contacts", "5"],
        ["--bundle-trials", "4"],
        ["--contacts", "1", "--bundle-pricing", "maybe"],
        ["--shape-work", "0"],
        ["--contacts", "3", "--bundle-order", "maybe"],
        ["--contacts", "3", "--unguided"],
        ["--contacts", "1", "--bundle-trials", "4097"],
        ["--preserve-clade"],
        ["--contacts", "4", "--preserve-clade", "--bundle-order", "random"],
    ]:
        invoke(
            [
                binary,
                "joint",
                "--source",
                source,
                "--shared-grammar",
                "--out",
                root / "bad",
                *args,
            ],
            root,
            2,
        )
        require(not (root / "bad").exists(), args)


def shared_request(binary, root):
    # No ordinary cut was selected. A projection weaker than the already
    # verified lower still gives a useful, independently checked proposal.
    source = fixture(
        root,
        "feedback.pb",
        [
            b"CTTCG",
            b"TTTGA",
            b"GCATC",
            b"GCTTT",
            b"CCTTC",
            b"ACGCG",
            b"AAGAT",
            b"GTATC",
            b"TTGTG",
            b"TCTTC",
            b"CAACT",
            b"GTTAC",
        ],
    )
    common = ["--contacts", "4", "--bundle-trials", "64", "--bundle-pricing", "check"]
    _, base, _ = run(
        binary, root, source, "no-feedback", *common, status="bounded", rounds=1
    )
    require((base["lower_bound"], base["upper_bound"]) == (34, 38), base)
    _, final, events = run(
        binary, root, source, "feedback", *common, "--shape-work", "100000000", rounds=1
    )
    panel = next(x for x in events if x.get("method") == "shape")
    request = next(x for x in events if x["event"] == "request")
    require(panel["lower_bound"] == 32 and panel["lower_gain"] == 0, panel)
    require(
        request["cut_words"] == 0 and request["shape_proof"] == panel["dir"], request
    )
    require(request["contacts"] == 2 and request["triple_realized"], request)
    require(
        request["total"] == final["lower_bound"] == final["grammar"]["total"] == 34,
        final,
    )


if __name__ == "__main__":
    executable = Path(sys.argv[1]).resolve()
    with tempfile.TemporaryDirectory() as tmp:
        base = Path(tmp)
        closure(executable, base, coverage(executable, base))
        construct(executable, base)
        shared_request(executable, base)
