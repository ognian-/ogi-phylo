#!/usr/bin/env python3
"""Exercise A9 frontier propagation, exact controls and adversarial replay.

Run python3 -B tests/topology_family/propagation_replay.py LARCH3 R21_ARCHIVE A7_RUN.
Point A7_RUN at a trusted run. All writes are confined to a temporary directory.
"""

import json
import subprocess
import sys
import tempfile
from collections import Counter
from pathlib import Path

from extension_replay import PLAN, PROOFS as A8, VERIFY, edit, pin, snapshot, table


FILES = ("best.tsv", "variants.tsv", "rounds.tsv", "deductions.tsv", "cross.tsv",
         "common.tsv", "propagation.json")


def joint_seed(prior, folder):
    """Make a synthetic one-root fixture containing the entire joint residual.

    The archived exact controls already resolve every live binary question.
    Stop before their pair exclusions here to exercise nonempty question and
    pair traces. Both d5 and d8 have no binary decisions at the joint stage.
    """
    plan = json.loads(prior["RESULT.json"])
    frontier = json.loads(prior["frontier.json"])
    assert not prior["binary.tsv"] and not frontier["forbidden_clades"]
    masks = sorted(int(line.split()[1], 16) for line in prior["hierarchy.tsv"].splitlines())
    assert masks.pop() == (1 << plan["leaves"]) - 1
    assert len(masks) == frontier["required_clades"]
    required = ",".join(f"{mask:x}" for mask in masks)
    row = [1, 1, 0, 0, "root", required, "-", plan["residual_refinements"], frontier["max_arity"],
           frontier["max_types"], frontier["max_cells"], frontier["active_sites"], frontier["constant"],
           0, 0, 0, "open", "-", "-"]
    header = prior["adaptive.tsv"].splitlines(keepends=True)[0]
    folder.mkdir()
    for name in ("RESULT.json", "joint.tsv", "binary.tsv", "hierarchy.tsv"):
        (folder / name).write_bytes(prior[name])
    (folder / "adaptive.tsv").write_bytes(header + ("\t".join(map(str, row)) + "\n").encode())
    return folder


def check_receipts(files, prior, flags):
    assert files.keys() >= set(FILES) and not files.keys() & set(A8)
    for name in ("RESULT.json", "hierarchy.tsv", "joint.tsv", "binary.tsv", "profiles.tsv"):
        assert files[name] == prior[name], name
    frontier = json.loads(files["frontier.json"])
    report = json.loads(files["propagation.json"])
    assert frontier["propagated"] is True and frontier["reused"] is True
    digest = flags[flags.index("--extend") + 1]
    assert frontier["extension_premise_sha256"] == digest == report["premise_sha256"]
    for flag in ("--focus", "--pair-focus"):
        value = flags[flags.index(flag) + 1] if flag in flags else ""
        assert report[flag[2:].replace("-", "_")] == value
    assert report["partitioned"] is ("--partitioned" in flags)
    if report["partitioned"]:
        prior_score = json.loads(prior["adaptive.json"])
        assert (report["score"], report["trees"]) == (prior_score["score"], prior_score["trees"])
        if "--multiset" in flags:
            control = frontier["multiset"]
            assert (control["score"], control["trees"]) == (report["score"], report["trees"])
    prices = table(files["best.tsv"])
    variants = table(files["variants.tsv"])
    assert len(prices) == len(variants) == report["proofs"]
    assert [int(r["proof"]) for r in variants] == list(range(1, len(prices) + 1))


def cross_control(files, prior):
    """Compare every d5 four-way split mass with its independently pinned A7 value."""
    singles = table(files["deductions.tsv"])
    pairs = table(files["cross.tsv"])
    old = {(p["first"], p["second"]): p for p in table(prior["masses.tsv"])}
    assert len(singles) == 4 and len(pairs) == len(old) == 6
    sites = {q["index"]: q["site"] for q in singles}
    for pair in pairs:
        expected = old.pop((sites[pair["first"]], sites[pair["second"]]))
        for side, key in zip(("yy", "yn", "ny", "nn"), ("pp", "px", "xp", "xx")):
            assert pair[side + "_mass"] == expected[key], pair
            assert bool(int(pair[side + "_proof"])) == bool(int(expected[key])), pair
    assert not old


def run(tool, r21, a7, tmp):
    counts = Counter()
    plans = {d: a7 / f"plan-{d}" for d in ("d5", "d7", "d8")}
    trusted = {d: snapshot(path) for d, path in plans.items()}
    cold = r21 / "candidate/panels/validation/cold"

    def base(case, path=None):
        digest = pin(snapshot(path) if path else trusted[case])
        return ["--certificate", cold / case / "solution/certificate", "--frontier",
                "--reuse", path or plans[case], "--extend", digest]

    def invoke(label, case, flags, expected="accepted", op=PLAN, folder=None, work=200_000_000_000):
        verify = op.startswith("verify-")
        folder = folder or tmp / f"out-{sum(counts.values())}"
        before = snapshot(folder) if folder.exists() else None
        args = [tool, op, "--source", cold / case / "solution/witness.pb",
                "--result" if verify else "--out", folder, "--work", str(work), "--seconds", "600", *flags]
        p = subprocess.run(args, capture_output=True, timeout=630)
        detail = (label, case, op, flags, p.returncode, p.stdout[:400], p.stderr[:400])
        assert p.returncode == {"accepted": 0, "limited": 3, "rejected": 2, "usage": 2}[expected], detail
        if expected == "usage":
            assert not p.stdout and b"--propagate" in p.stderr, detail
            report = None
        else:
            report = json.loads(p.stdout if expected == "accepted" else p.stderr)
            assert report["complete"] is (expected == "accepted") and report["operation"] == op, detail
            if expected != "accepted":
                assert report.get("error"), detail
        if verify or expected != "accepted":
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

    def damage(folder, flags, name, altered):
        path = folder / name
        original = path.read_bytes()
        assert altered != original
        if altered is None:
            path.unlink()
        else:
            path.write_bytes(altered)
        invoke(f"damaged {name}", "d5", flags, "rejected", VERIFY, folder)
        path.write_bytes(original)

    legacy = base("d5")
    plain = [*legacy, "--propagate"]
    singles = [*plain, "--focus", "1,2"]
    pairs = [*singles, "--pair-focus", "1"]
    for bad in [[*legacy[:-2], "--propagate"], [*legacy, "--focus", "1", "--pair-focus", "1"],
                [*plain, "--propagate"], [*plain, "--pair-focus", "1"],
                [*singles, "--pair-focus"], [*singles, "--pair-focus", ""],
                [*pairs, "--pair-focus", "2"], [*plain, "--pairs", "1"], [*plain, "--adaptive", "1"]]:
        invoke("incompatible options", "d5", bad, "usage")
    invoke("direct chart", "d8", ["--direct", "--propagate"], "usage", "optimal-topologies")
    for bad in ("0", "01", "-1", "+1", "1 ", "1,", ",1", "1,,2", "1,1", "2,1", "3", str(1 << 64)):
        invoke("malformed pair selection", "d5", [*singles, "--pair-focus", bad], "rejected")
    invoke("not a subset", "d5", [*plain, "--focus", "1", "--pair-focus", "2"], "rejected")
    invoke("foreign pin", "d5", [*legacy[:-1], pin(trusted["d8"]), "--propagate"], "rejected")
    invoke("tight ceiling", "d5", [*plain, "--if-better"], "rejected")
    invoke("split seed", "d8", [*base("d8"), "--propagate", "--focus", "1"], "rejected")
    invoke("rejected seed", "d8", [*base("d8"), "--propagate", "--focus", "2"], "rejected")

    # Each mode must require its own proof, even with no focused seeds.
    old, _ = invoke("ordinary A8", "d5", legacy)
    assert snapshot(old).keys() >= set(A8)
    invoke("missing propagation", "d5", plain, "rejected", VERIFY, old)
    carried, _, _ = replay("d5", plain)
    invoke("omitted propagation", "d5", legacy, "rejected", VERIFY, carried)
    folder, files, report = replay("d5", pairs)
    invoke("omitted pair focus", "d5", singles, "rejected", VERIFY, folder)
    invoke("changed pair focus", "d5", [*singles, "--pair-focus", "2"], "rejected", VERIFY, folder)
    invoke("no overwrite", "d5", pairs, "rejected", folder=folder)
    invoke("one unit short", "d5", pairs, "limited", work=report["work"] - 1)
    exact, _ = invoke("exact allowance", "d5", pairs, work=report["work"])
    assert snapshot(exact) == files

    for name in FILES:
        damage(folder, pairs, name, None)
        damage(folder, pairs, name, files[name][:-1])
    for name, field in [("best.tsv", "packed_n"), ("variants.tsv", "n0"),
                        ("rounds.tsv", "mass"), ("common.tsv", "required")]:
        damage(folder, pairs, name, edit(files[name], field))
    summary = json.loads(files["propagation.json"])
    summary["proofs"] += 1
    damage(folder, pairs, "propagation.json", (json.dumps(summary, separators=(",", ":")) + "\n").encode())

    # Both sides of all four d5 questions have optimal witnesses. This gets
    # past the single-question deductions and exercises the cross table.
    seed = joint_seed(trusted["d5"], tmp / "joint-d5")
    full = [*base("d5", seed), "--propagate", "--focus", "1", "--pair-focus", "1"]
    folder, files, _ = replay("d5", full)
    cross_control(files, trusted["d5"])
    damage(folder, full, "deductions.tsv", edit(files["deductions.tsv"], "no_mass"))
    damage(folder, full, "cross.tsv", edit(files["cross.tsv"], "yn_mass"))

    # d8 has the opposite behavior. The first pass reduces the full residual,
    # so it must restart before pairing. The sole surviving question has
    # optimal trees on both sides.
    seed = joint_seed(trusted["d8"], tmp / "joint-d8")
    _, files, _ = replay("d8", [*base("d8", seed), "--propagate", "--partitioned",
                                "--multiset", "--focus", "1", "--pair-focus", "1"])
    rounds = table(files["rounds.tsv"])
    assert [row["status"] for row in rounds] == ["reduce", "fixed"]
    assert not table(files["cross.tsv"])
    assert rounds[-1]["mass"] == json.loads(trusted["d8"]["adaptive.json"])["residual"]

    # Limit the more expensive charts to one scored round trip per case.
    replay("d5", [*singles, "--partitioned"])
    for case, focus in (("d8", "2,3"), ("d7", "1,8")):
        replay(case, [*base(case), "--propagate", "--partitioned", "--multiset", "--focus", focus])
    assert all(snapshot(folder) == trusted[case] for case, folder in plans.items())
    print(json.dumps(dict(counts), sort_keys=True))


if __name__ == "__main__":
    if len(sys.argv) != 4 or not __debug__:
        sys.exit("Run python3 -B tests/topology_family/propagation_replay.py LARCH3 R21_ARCHIVE A7_RUN")
    with tempfile.TemporaryDirectory(prefix="larch3-propagation-") as workdir:
        run(*(Path(arg).resolve(strict=True) for arg in sys.argv[1:]), Path(workdir))
