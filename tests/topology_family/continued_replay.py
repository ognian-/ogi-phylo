#!/usr/bin/env python3
"""Adversarial A12 CLI checks on archived d5/d8 and temporary full menus.

Run python3 -B tests/topology_family/continued_replay.py LARCH3 R21_ARCHIVE A11_RUN.
Append --closures for a separate, longer d10 regression on A11's chart variant.
All generated plans and damaged copies are confined to a temporary directory.
"""

import json
import subprocess
import sys
import tempfile
from collections import Counter
from hashlib import sha256
from pathlib import Path

from continued import PINS, live, source
from grammar import PUBLICATION
from resumed import checked_digest
from resumed_replay import PLAN, VERIFY, digest, edit, pin, premise, snapshot, synthetic, table


def nested_pin(folder):
    return sha256(b"".join((folder / name).read_bytes() for name in PINS)).hexdigest()


def audit(files, flags):
    """Reconstruct the signed pool from atomic trial charges in output order."""
    meta = json.loads(files["disjoint.json"])
    frontier = json.loads(files["frontier.json"])
    assert meta["schema"] == "larch3.continuation.v2" and frontier["continued_boxes"] is True
    expected = flags[flags.index("--extend") + 1]
    assert meta["premise_sha256"] == frontier["extension_premise_sha256"] == expected
    assert meta["chart_split"] is ("--chart-split" in flags)
    k = int(flags[flags.index("--reserve-tests") + 1]) if "--reserve-tests" in flags else 0
    budget = int(flags[flags.index("--probe-work") + 1]) if "--probe-work" in flags else 0
    assert meta["reserve_tests"] == k and meta["probe_work"] == budget
    visits, schedule, passes, trials = (table(files[k]) for k in (
        "visits.tsv", "schedule.tsv", "passes.tsv", "trials.tsv"))
    assert len(visits) == len(schedule) == len(passes) == meta["roots"]
    groups = []
    pool = eligible = 0
    for v, s, p in zip(visits, schedule, passes, strict=True):
        assert p["box"] == s["box"] == v["seed"]
        assert int(p["menu"]) + int(p["order"]) == int(s["setup"])
        rows = [t for t in trials if t["parent"] == v["parent"]]
        costs = [int(t["work"]) for t in rows]
        assert len(costs) == int(v["tests"]) and sum(costs) == int(s["trials"]) == int(v["work"])
        assert int(s["spent"]) == int(s["setup"]) + sum(costs) + int(s["finish"])
        targeted = bool(k and v["mode"] == "limited")
        n = int(v["questions"])
        first = min(k, n) if targeted else 0
        if targeted:
            closed = [t["rejected"] == "5" for t in rows]  # both nonempty answers excluded
            assert (s["closed"] == "1") == any(closed)
            assert not any(closed[:-1])
        if s["closed"] == "1":
            first = min(first, len(costs))
        assert int(p["first"]) == first and int(p["first_work"]) == sum(costs[:first])
        assert int(p["extra"]) == len(costs[first:]) and int(p["extra_work"]) == sum(costs[first:])
        if targeted:
            pool += budget - int(s["setup"]) - sum(costs[:first])
            assert (v["stopped"] == "1") == (len(costs) < n and s["closed"] == "0")
        pending = targeted and first < n and not (s["closed"] == "1" and first == len(costs))
        eligible += pending
        groups.append((p, s, costs[first:], targeted, pending))
    for p, s, extra, targeted, pending in groups:
        assert (int(p["available"]), int(p["deficit"])) == (max(0, pool), max(0, -pool))
        share = max(0, pool) // eligible if pending else 0
        assert int(p["share"]) == share
        eligible -= pending
        if targeted:
            assert int(s["allowance"]) == int(s["setup"]) + int(p["first_work"]) + share
            if extra:
                assert sum(extra[:-1]) < share
            pool -= sum(extra) + int(s["finish"])
        if k:
            if not targeted:
                assert s["spent"] == s["allowance"] == "0"
            assert (int(s["carry"]), int(s["debt"])) == (max(0, pool), max(0, -pool))
    return passes


def run(tool, r21, a11, tmp):
    counts = Counter()
    cold = r21 / "candidate/panels/validation/cold"
    plans = {case: source(a11, case) for case in ("d5", "d8")}
    # live checks all ten input hashes against benchmark-a11-b11.sha256
    # before mapping an A11 terminal through its A10 parent to its A7 origin.
    trusted = {case: live(path) for case, path in plans.items()}

    def base(case, path, key):
        return ["--certificate", cold / case / "solution/certificate", "--frontier",
                "--reuse", path, "--extend", key]

    def continued(case, path):
        return [*base(case, path, nested_pin(path)), "--continue-boxes"]

    def invoke(label, case, flags, expected="accepted", op=PLAN, folder=None, work=200_000_000_000):
        folder = folder or tmp / f"out-{sum(counts.values())}"
        before = snapshot(folder) if folder.exists() else None
        args = [tool, op, "--source", cold / case / "solution/witness.pb",
                "--result" if op == VERIFY else "--out", folder, "--work", str(work), "--seconds", "300", *flags]
        p = subprocess.run(args, capture_output=True, timeout=330)
        detail = (label, case, op, flags, p.returncode, p.stdout[:400], p.stderr[:400])
        assert p.returncode == {"accepted": 0, "limited": 3, "rejected": 2, "usage": 2}[expected], detail
        if expected == "usage":
            assert not p.stdout and b"--continue-boxes" in p.stderr, detail
            report = None
        else:
            report = json.loads(p.stdout if expected == "accepted" else p.stderr)
            assert report["complete"] is (expected == "accepted") and report["operation"] == op, detail
            if expected != "accepted":
                assert report.get("error"), detail
        if op == VERIFY or expected != "accepted":
            assert (snapshot(folder) if folder.exists() else None) == before, detail
        assert not list(tmp.glob("*.tmp.*")), detail
        counts[expected] += 1
        return folder, report

    def prepare(case):
        # Generate the earlier native stages on the pre-pair joint residual.
        # d5 is divided into three disjoint pieces by a free trifurcation.
        seed = synthetic(case, snapshot(plans[case]), tmp / case)
        a9, _ = invoke("synthetic propagation", case, [*base(case, seed, pin(snapshot(seed))), "--propagate"])
        a10, _ = invoke("synthetic boxes", case, [*base(case, a9, digest(a9)), "--disjoint"])
        flags = [*base(case, a10, premise(a10)), "--resume-boxes"]
        if case == "d5":
            flags.extend(["--focus", "1", "--local-focus", "2"])
        path, _ = invoke("synthetic continuation", case, flags)
        invoke("verify synthetic continuation", case, flags, op=VERIFY, folder=path)
        return path

    def replay(case, flags):
        folder, meter = invoke("write", case, flags)
        files = snapshot(folder)
        passes = audit(files, flags)
        invoke("clean verification", case, flags, op=VERIFY, folder=folder)
        return folder, files, passes, meter

    old = continued("d5", plans["d5"])
    limited = ["--limited-focus", "1", "--probe-work", "1"]
    reserve = ["--early-stop", "--reserve-tests", "1"]
    for bad in [["--propagate"], ["--disjoint"], ["--resume-boxes"], ["--continue-boxes"],
                ["--chart-split"], ["--split-focus", "1", "--chart-split", "--chart-split"],
                [*limited, "--reserve-tests", "1"], ["--pair-focus", "1", "--probe-work", "1", *reserve],
                ["--limited-focus", "1", *reserve], [*limited, *reserve, "--recycle"],
                [*limited, *reserve, "--focus", "2"], [*limited, *reserve, "--pair-focus", "2"],
                [*limited, *reserve, "--split-focus", "2"], [*limited, *reserve, "--reserve-tests", "2"]]:
        invoke("incompatible options", "d5", [*old, *bad], "usage")
    for bad in ("0", "-1", "1.5", str(1 << 64)):
        invoke("invalid reserve", "d5", [*old, *limited, *reserve[:-1], bad], "usage")
    for bad in [[*limited, *reserve], ["--split-focus", "1", "--chart-split"]]:
        invoke("A11 flags", "d5", [*old[:-1], "--resume-boxes", *bad], "usage")
    invoke("old pin length", "d5", [*base("d5", plans["d5"], premise(plans["d5"])), "--continue-boxes"],
           "rejected")

    for case, path in plans.items():
        digest11, live_boxes = trusted[case]
        assert digest11 == nested_pin(path)
        flags = [*continued(case, path), "--partitioned"]
        if case == "d8":
            # Both archived A11 boxes have empty menus. Charge their setup
            # without fabricating a protected trial or a budget stop.
            flags.extend(["--multiset", "--local-focus", "1,2", "--limited-focus", "1,2",
                          "--probe-work", "1", "--early-stop", "--reserve-tests", "5"])
        _, files, _, _ = replay(case, flags)
        origins = [(int(r["box"]), r["seed"]) for r in table(files["schedule.tsv"])]
        assert origins == [(i, box["seed"]) for i, box in live_boxes.items()]
        if case == "d8":
            assert origins == [(1, "3"), (2, "4")]
            assert all(v["questions"] == v["tests"] == v["stopped"] == "0" for v in table(files["visits.tsv"]))
            assert all(int(s["setup"]) > 1 and int(s["debt"]) > 0 for s in table(files["schedule.tsv"]))
        before = json.loads((path / "disjoint.json").read_bytes())
        after = json.loads(files["disjoint.json"])
        assert (before["score"], before["trees"]) == (after["score"], after["trees"])

    control = prepare("d5")
    flags = continued("d5", control)
    original = snapshot(control)
    for name in PINS:
        path = control / name
        path.write_bytes(original[name] + b"\n")
        invoke(f"stale {name}", "d5", flags, "rejected")
        path.write_bytes(original[name])
    for name, field in (("schedule.tsv", "box"), ("schedule.tsv", "spent"), ("schedule.tsv", "closed"),
                        ("schedule.tsv", "debt"), ("local.tsv", "box"), ("local.tsv", "tips")):
        path = control / name
        path.write_bytes(edit(original[name], field))
        invoke(f"mislinked {name} {field}", "d5", continued("d5", control), "rejected")
        path.write_bytes(original[name])

    # An allowance of one unit cannot pay for setup. Protected trials must
    # still execute on both targets, with the original middle box carried.
    mode = [*flags, "--limited-focus", "1,3", "--early-stop", "--priority", "9899/2"]
    invoke("overflow in aggregate credit", "d5",
           [*mode, "--probe-work", str(1 << 63), "--reserve-tests", "1"], "rejected")
    tiny = [*mode, "--probe-work", "1", "--reserve-tests", "1"]
    _, first, rows, _ = replay("d5", tiny)
    assert [r["first"] for r in rows] == ["1", "0", "1"]
    assert all(r["extra"] == "0" and int(r["deficit"]) > 0 for r in rows)
    assert [r["first_site"] for r in table(first["trials.tsv"])] == ["9899", "9899"]
    # Give the first eligible box a single unit of second-pass credit.
    # Its atomic trial costs more, leaving the last box no extra work.
    cost = sum(int(r["menu"]) + int(r["order"]) + int(r["first_work"]) for r in rows)
    budget = (cost + 3) // 2
    _, _, shared, _ = replay("d5", [*mode, "--probe-work", str(budget), "--reserve-tests", "1"])
    assert shared[0]["share"] == "1" and [r["extra"] for r in shared] == ["1", "0", "0"]
    # With ample credit both targets finish their menus and the last
    # receives all unused credit after the first target's finish cost.
    _, _, surplus, _ = replay("d5", [*mode, "--probe-work", "1000000000", "--reserve-tests", "1"])
    assert [r["extra"] for r in surplus] == ["3", "0", "3"]
    assert int(surplus[-1]["share"]) > int(surplus[0]["share"])

    # K exceeds both menus. Every proof must agree with the ordinary run,
    # which has enough credit for all the same trials.
    diagnostics = ["--local-focus", "1,2,3"]
    full = [*mode, "--probe-work", "1", "--reserve-tests", "9", *diagnostics]
    folder, files, rows, meter = replay("d5", full)
    assert [r["first"] for r in rows] == ["4", "0", "4"]
    assert all(v["stopped"] == "0" for v in table(files["visits.tsv"]))
    _, ordinary, _, _ = replay("d5", [*mode, "--probe-work", "1000000000", *diagnostics])
    for name in ("best.tsv", "variants.tsv", "boxes.tsv", "common.tsv", "local.tsv", "conditional.tsv", "inside.tsv"):
        assert ordinary[name] == files[name], name
    # Storing protected receipts is billed to each trial. Compare everything
    # except that work field, including proof IDs and all answer counts.
    for a, b in zip(table(ordinary["trials.tsv"]), table(files["trials.tsv"]), strict=True):
        a.pop("work")
        b.pop("work")
        assert a == b
    local, conditional, inside = (table(files[k]) for k in ("local.tsv", "conditional.tsv", "inside.tsv"))
    assert [r["source"] for r in conditional] == ["1", "1", "1"]
    assert int(conditional[0]["joins"]) > 0 and conditional[1]["joins"] == conditional[2]["joins"] == "0"
    assert inside and {r["source"] for r in inside} == {"1"}
    for a, b in zip(local, conditional, strict=True):
        assert (a["box"], a["mask"], a["score"], a["trees"]) == (
            b["box"], b["mask"], b["reference"], b["reference_trees"])
        assert sum(t["source"] == b["source"] for t in inside) == int(b["responses"])
        assert int(b["source"]) <= int(b["box"])
    invoke("changed K", "d5", [*mode, "--probe-work", "1", "--reserve-tests", "8", *diagnostics],
           "rejected", VERIFY, folder)
    invoke("hard limit", "d5", full, "limited", work=meter["work"] - 1)
    exact, _ = invoke("exact hard limit", "d5", full, work=meter["work"])
    assert snapshot(exact) == files

    for name, field in [("passes.tsv", "first_work"), ("schedule.tsv", "spent"), ("trials.tsv", "yy_mass"),
                        ("best.tsv", "packed_n"), ("variants.tsv", "n0"), ("local.tsv", "work"),
                        ("conditional.tsv", "source"), ("inside.tsv", "trees"), ("disjoint.json", None)]:
        raw = files[name]
        if name.endswith(".json"):
            obj = json.loads(raw)
            obj["reserve_tests"] += 1
            altered = (json.dumps(obj, separators=(",", ":")) + "\n").encode()
        else:
            altered = edit(raw, field)
        path = folder / name
        path.write_bytes(altered)
        invoke(f"edited {name}", "d5", full, "rejected", VERIFY, folder)
        path.unlink()
        invoke(f"missing {name}", "d5", full, "rejected", VERIFY, folder)
        path.write_bytes(raw)

    # The best balanced and chart-size splits differ on the same d5 root.
    split = [*flags, "--split-focus", "1"]
    _, balanced, _, _ = replay("d5", split)
    chart_folder, chart, _, _ = replay("d5", [*split, "--chart-split"])
    a, = table(balanced["trials.tsv"])
    b, = table(chart["trials.tsv"])
    assert (a["first_site"], b["first_site"]) == ("13172", "15256")
    invoke("omitted chart ranking", "d5", split, "rejected", VERIFY, chart_folder)

    # A protected trial on d8 rules out one side, even on a tiny allowance.
    # Its complementary child must preserve all 162 optimal trees.
    prior = prepare("d8")
    scored = [*continued("d8", prior), "--partitioned", "--multiset", *limited, *reserve, "--priority", "2572/4"]
    _, cut, _, _ = replay("d8", scored)
    trial, = table(cut["trials.tsv"])
    assert trial["first_site"] == "2572" and trial["rejected"] == "1"
    result = json.loads(cut["disjoint.json"])
    assert (result["score"], result["trees"]) == (2217, "162")
    assert all(nested_pin(path) == trusted[case][0] for case, path in plans.items())
    print(json.dumps(dict(counts), sort_keys=True))


def closures(tool, r21, a11, tmp):
    """Revisit boxes eliminated in A11 early but retained by the chart experiment."""
    label = "chart/target-d10"
    prior = a11 / label
    key = checked_digest(prior, PINS, PUBLICATION / "benchmark-a11-b11.sha256", label)
    sol = r21 / "candidate/panels/public/cold/d10/solution"
    out = tmp / "protected-closures"
    flags = ["--source", sol / "witness.pb", "--certificate", sol / "certificate", "--if-better",
             "--frontier", "--reuse", prior, "--extend", key, "--continue-boxes", "--early-stop",
             "--limited-focus", "85,86,87,90", "--reserve-tests", "2", "--probe-work", "1000000000",
             "--priority", "525/2", "--work", "26000000000", "--seconds", "3600"]
    for op, option in ((PLAN, "--out"), (VERIFY, "--result")):
        subprocess.run([tool, op, *flags, option, out], check=True, timeout=3630)
    files = {f.name: f.read_bytes() for f in out.iterdir()}
    passes = {p["box"]: p for p in audit(files, flags)}
    closed = {s["box"] for s in table(files["schedule.tsv"]) if s["closed"] == "1"}
    assert closed == {"86", "87", "90"}
    for v in table(files["visits.tsv"]):
        i = v["seed"]
        if i in closed:
            assert passes[i]["first"] == "1" and passes[i]["share"] == "0"
            assert v["tests"] == "1" and v["open"] == v["residual"] == "0"
    only = passes["85"]
    assert only["first"] == "2" and only["share"] == only["available"] and int(only["extra"]) > 0
    print("Three first-trial closures. Box 85 received the entire second-pass balance.")


if __name__ == "__main__":
    if len(sys.argv) < 4 or sys.argv[4:] not in ([], ["--closures"]) or not __debug__:
        sys.exit("Run python3 -B tests/topology_family/continued_replay.py LARCH3 R21_ARCHIVE A11_RUN [--closures]")
    with tempfile.TemporaryDirectory(prefix="larch3-continued-") as workdir:
        check = closures if sys.argv[4:] else run
        check(*(Path(arg).resolve(strict=True) for arg in sys.argv[1:4]), Path(workdir))
