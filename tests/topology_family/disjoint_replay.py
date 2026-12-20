#!/usr/bin/env python3
"""Black-box disjoint-box, cutoff and replay tests on d5 and d8.

Run python3 -B tests/topology_family/disjoint_replay.py LARCH3 R21_ARCHIVE A9_RUN.
Use trusted A9 inputs. Temporary plans include synthetic seeds built before
the old pair exclusions, so even these small cases have nontrivial trials.
"""

import json
import subprocess
import sys
import tempfile
from collections import Counter
from hashlib import sha256
from itertools import combinations
from pathlib import Path

from extension_replay import PLAN, VERIFY, edit, pin, snapshot, table
from propagation_replay import joint_seed


EVIDENCE = ("RESULT.json", "propagation.json", "rounds.tsv", "deductions.tsv",
            "cross.tsv", "best.tsv", "variants.tsv", "common.tsv")
FILES = ("boxes.tsv", "visits.tsv", "trials.tsv", "best.tsv", "variants.tsv", "common.tsv", "disjoint.json")
MODES = ("--focus", "--pair-focus", "--limited-focus", "--split-focus")


def digest(folder):
    return sha256(b"".join((folder / name).read_bytes() for name in EVIDENCE)).hexdigest()


def fixture(prior, folder, two):
    header = ("node leaf parent site branch required forbidden mass arity types max_cells active "
              "constant lp_rejected projection_rejected split status score trees\n").replace(" ", "\t")
    joint_seed({**prior, "adaptive.tsv": header.encode()}, folder)
    if two:
        # Split an independent free trifurcation into the presence/absence
        # of one cherry. Both seeds retain all four d5 questions.
        path = folder / "adaptive.tsv"
        row, = table(path.read_bytes())
        assert "70000000" in row["required"].split(",")
        n, remainder = divmod(int(row["mass"]), 3)
        assert not remainder
        yes = dict(row, required=row["required"] + ",30000000", mass=str(n))
        no = dict(row, node="2", leaf="2", forbidden="30000000", mass=str(2 * n))
        path.write_text(header + "".join("\t".join(r.values()) + "\n" for r in (yes, no)))
    return folder


def check_receipts(files, prior, flags):
    assert files.keys() >= set(FILES)
    assert not files.keys() & {"propagation.json", "extension.json", "rounds.tsv", "cross.tsv"}
    report = json.loads(files["disjoint.json"])
    frontier = json.loads(files["frontier.json"])
    assert frontier["disjoint"] is True and frontier["reused"] is True
    expected = flags[flags.index("--extend") + 1]
    assert report["premise_sha256"] == frontier["extension_premise_sha256"] == expected
    for mode in MODES:
        assert report[mode[2:].replace("-", "_")] == (flags[flags.index(mode) + 1] if mode in flags else "")
    budget = int(flags[flags.index("--probe-work") + 1]) if "--probe-work" in flags else 0
    assert report["probe_work"] == budget
    if "--partitioned" in flags:
        previous = json.loads(prior["propagation.json"])
        assert (report["score"], report["trees"]) == (previous["score"], previous["trees"])
    visits, boxes, trials = (table(files[k]) for k in ("visits.tsv", "boxes.tsv", "trials.tsv"))
    assert len(visits) == report["roots"] and len(boxes) == report["boxes"]
    assert sum(int(v["residual"]) for v in visits) == int(report["residual"])
    for visit in visits:
        rows = [r for r in trials if r["parent"] == visit["parent"]]
        assert len(rows) == int(visit["tests"])
        assert [int(r["test"]) for r in rows] == list(range(1, len(rows) + 1))
        assert sum(int(r["work"]) for r in rows) == int(visit["work"])
        assert int(visit["residual"]) <= int(visit["inherited"]) <= int(visit["initial"])


def run(tool, r21, a9, tmp):
    counts = Counter()
    plans = {case: a9 / f"plan-{case}" for case in ("d5", "d8")}
    trusted = {case: snapshot(path) for case, path in plans.items()}
    cold = r21 / "candidate/panels/validation/cold"

    def base(case, path):
        return ["--certificate", cold / case / "solution/certificate", "--frontier", "--reuse", path]

    def disjoint(case, path):
        return [*base(case, path), "--extend", digest(path), "--disjoint"]

    def invoke(label, case, flags, expected="accepted", op=PLAN, folder=None, work=200_000_000_000):
        folder = folder or tmp / f"out-{sum(counts.values())}"
        before = snapshot(folder) if folder.exists() else None
        args = [tool, op, "--source", cold / case / "solution/witness.pb",
                "--result" if op == VERIFY else "--out", folder, "--work", str(work), "--seconds", "300", *flags]
        p = subprocess.run(args, capture_output=True, timeout=330)
        detail = (label, case, op, flags, p.returncode, p.stdout[:400], p.stderr[:400])
        assert p.returncode == {"accepted": 0, "limited": 3, "rejected": 2, "usage": 2}[expected], detail
        if expected == "usage":
            assert not p.stdout and b"--disjoint" in p.stderr, detail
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

    def replay(case, flags):
        folder, report = invoke("write", case, flags)
        files = snapshot(folder)
        check_receipts(files, trusted[case], flags)
        invoke("clean verification", case, flags, op=VERIFY, folder=folder)
        return folder, files, report

    def propagate(case, label, extra=(), two=False):
        seed = fixture(trusted[case], tmp / label, two)
        flags = [*base(case, seed), "--extend", pin(snapshot(seed)), "--propagate", *extra]
        folder, _ = invoke("prepare propagation", case, flags)
        invoke("verify propagation", case, flags, op=VERIFY, folder=folder)
        return folder

    d5 = disjoint("d5", plans["d5"])
    d8 = disjoint("d8", plans["d8"])
    budget = ["--probe-work", "1"]
    for bad in [[*base("d5", plans["d5"]), "--disjoint"], [*d5[:-1], "--split-focus", "1"],
                [*d5, "--propagate"], [*d5, "--disjoint"], [*d5, "--pairs", "1"],
                [*d5, "--limited-focus", "1"], [*d5, "--focus", "1", *budget],
                [*d5, "--pair-focus", "1", *budget, *budget]]:
        invoke("incompatible options", "d5", bad, "usage")
    for value in ("0", "-1", "1.5", str(1 << 64)):
        invoke("invalid probe work", "d5", [*d5, "--pair-focus", "1", "--probe-work", value], "usage")
    for a, b in combinations(MODES, 2):
        extra = budget if "--limited-focus" in (a, b) else []
        invoke("overlapping targets", "d5", [*d5, a, "1", b, "1", *extra], "rejected")
    for bad in ("0", "01", "1,", "1,1", "2,1", "1,3", str(1 << 64)):
        invoke("invalid seed list", "d5", [*d5, "--split-focus", bad], "rejected")
    invoke("rejected seed", "d8", [*d8, "--focus", "2", "--partitioned"], "rejected")
    invoke("tight ceiling", "d5", [*d5, "--if-better"], "rejected")
    replay("d5", [*d5, "--partitioned"])
    replay("d8", [*d8, "--partitioned", "--multiset"])

    # Compare adding all six pair tests now with inheriting the same six
    # from a separately verified propagation over the full d5 hierarchy.
    carried = propagate("d5", "carried")
    paired = propagate("d5", "paired", ["--focus", "1", "--pair-focus", "1"])
    inherited = disjoint("d5", paired)
    _, restored, _ = replay("d5", inherited)
    previous, = table(restored["visits.tsv"])
    assert int(previous["clauses"]) > 0 and int(previous["boxes"]) == 2
    all_pairs = [*disjoint("d5", carried), "--pair-focus", "1"]
    _, full, _ = replay("d5", all_pairs)
    tested = table(full["trials.tsv"])
    visit, = table(full["visits.tsv"])
    assert len(tested) == 6 and visit["stopped"] == "0"
    assert visit["residual"] == previous["residual"] == json.loads(trusted["d5"]["propagation.json"])["residual"]

    # Stop before a new trial when the previous charge equals the limit.
    # One extra unit admits the entire next trial. Untested cells remain.
    first = int(tested[0]["work"])
    partial = [*all_pairs, "--probe-work", str(first)]
    folder, files, meter = replay("d5", partial)
    assert table(files["trials.tsv"]) == tested[:1]
    one, = table(files["visits.tsv"])
    retained = sum(int(tested[0][key + "_mass"]) for i, key in enumerate(("yy", "yn", "ny", "nn"))
                   if not int(tested[0]["rejected"]) & (1 << i))
    assert one["stopped"] == "1" and int(one["residual"]) == retained
    _, more, _ = replay("d5", [*all_pairs, "--probe-work", str(first + 1)])
    assert table(more["trials.tsv"]) == tested[:2]
    assert int(visit["residual"]) <= int(json.loads(more["disjoint.json"])["residual"]) <= retained
    invoke("unchanged prefix, different budget", "d5", [*all_pairs, *budget], "rejected", VERIFY, folder)
    invoke("changed operation", "d5", [*disjoint("d5", carried), "--limited-focus", "1",
                                      "--probe-work", str(first)], "rejected", VERIFY, folder)
    invoke("one unit short", "d5", partial, "limited", work=meter["work"] - 1)
    exact, _ = invoke("exact allowance", "d5", partial, work=meter["work"])
    assert snapshot(exact) == files

    # Every file in the inherited proof participates in the external pin.
    # Then pin several malformed records afresh to reach the structural checks.
    original = snapshot(paired)
    for name in EVIDENCE:
        path = paired / name
        path.write_bytes(original[name] + b"\n")
        invoke(f"stale pin for {name}", "d5", inherited, "rejected")
        path.write_bytes(original[name])
    for name, field in [("rounds.tsv", "mass"), ("deductions.tsv", "yes_mass"),
                        ("cross.tsv", "yn_mass"), ("best.tsv", "rejected"), ("variants.tsv", "proof")]:
        (paired / name).write_bytes(edit(original[name], field))
        invoke(f"inconsistent {name}", "d5", disjoint("d5", paired), "rejected")
        (paired / name).write_bytes(original[name])

    for name, field in [("boxes.tsv", "mass"), ("visits.tsv", "tests"), ("trials.tsv", "yy_mass"),
                        ("best.tsv", "packed_n"), ("variants.tsv", "n0"), ("common.tsv", "required"),
                        ("disjoint.json", "probe_work")]:
        raw = files[name]
        if name.endswith(".json"):
            obj = json.loads(raw)
            obj[field] += 1
            changed = (json.dumps(obj, separators=(",", ":")) + "\n").encode()
        else:
            changed = edit(raw, field)
        path = folder / name
        for altered in (changed, raw[:-1], None):
            if altered is None:
                path.unlink()
            else:
                path.write_bytes(altered)
            invoke(f"damaged {name}", "d5", partial, "rejected", VERIFY, folder)
            path.write_bytes(raw)

    # The per-seed limit must reset, even after the first trial overshoots it.
    two = propagate("d5", "two", two=True)
    _, limited, _ = replay("d5", [*disjoint("d5", two), "--limited-focus", "1,2", *budget])
    visits = table(limited["visits.tsv"])
    assert len(visits) == 2 and all(r["tests"] == r["stopped"] == "1" for r in visits)
    assert all(int(r["work"]) > 1 and r["initial"] == r["residual"] for r in visits)

    # d8 has a genuinely one-sided optimum. A split must still emit and
    # independently reprice both children, including the rejected side.
    seed = propagate("d8", "unsplit")
    flags = [*disjoint("d8", seed), "--partitioned", "--multiset"]
    _, split, _ = replay("d8", [*flags, "--split-focus", "1"])
    parent, yes, no = table(split["boxes.tsv"])
    assert yes["parent"] == no["parent"] == parent["id"]
    assert sorted([yes["rejected"], no["rejected"]]) == ["0", "1"]
    assert int(yes["mass"]) + int(no["mass"]) == int(parent["mass"])
    assert int(yes["trees"]) + int(no["trees"]) == int(parent["trees"]) == 162
    _, single, _ = replay("d8", [*flags, "--focus", "1"])
    assert len(table(single["trials.tsv"])) == 9
    assert json.loads(single["disjoint.json"])["residual"] == "72900"
    assert all(snapshot(folder) == trusted[case] for case, folder in plans.items())
    print(json.dumps(dict(counts), sort_keys=True))


if __name__ == "__main__":
    if len(sys.argv) != 4 or not __debug__:
        sys.exit("Run python3 -B tests/topology_family/disjoint_replay.py LARCH3 R21_ARCHIVE A9_RUN")
    with tempfile.TemporaryDirectory(prefix="larch3-disjoint-") as workdir:
        run(*(Path(arg).resolve(strict=True) for arg in sys.argv[1:]), Path(workdir))
