#!/usr/bin/env python3
"""Black-box continuation, scheduling, early-stop and proof corruption tests.

Run python3 -B tests/topology_family/resumed_replay.py LARCH3 R21_ARCHIVE A10_RUN.
Use trusted A10 inputs. All generated controls and mutations are temporary.
"""

import json
import subprocess
import sys
import tempfile
from collections import Counter
from hashlib import sha256
from pathlib import Path

from disjoint_replay import FILES, PLAN, VERIFY, digest, edit, fixture, pin, snapshot, table


INPUTS = ("RESULT.json", "disjoint.json", "boxes.tsv", "trials.tsv", "visits.tsv",
          "best.tsv", "variants.tsv", "common.tsv")


def premise(folder):
    return sha256(b"".join((folder / name).read_bytes() for name in INPUTS)).hexdigest()


def synthetic(case, prior, folder):
    """Reconstruct small test families before the earlier sweep decisions."""
    if case == "d6":
        # Retain ALL incoming boxes, including parents that A10 replaced.
        # Their disjoint union is the pre-probe family. The unused diagnostic
        # fields active and constant are placeholders in this synthetic table.
        folder.mkdir()
        for name in ("RESULT.json", "joint.tsv", "binary.tsv", "hierarchy.tsv"):
            (folder / name).write_bytes(prior[name])
        header = ("node leaf parent site branch required forbidden mass arity types max_cells active "
                  "constant lp_rejected projection_rejected split status score trees\n").replace(" ", "\t")
        rows = []
        for r in table(prior["boxes.tsv"]):
            if r["parent"] == "0":
                data = [r[k] for k in ("required", "forbidden", "mass", "arity", "types", "max_cells")]
                row = [r["id"], r["id"], "0", "0", "root", *data, "0", "0", "0", "0", "0", "open", "-", "-"]
                rows.append(row)
        # A7 node IDs are consecutive, while the leaf column retains the old
        # pre-probe ID. Target later by the verified masks, not row numbers.
        for i, row in enumerate(rows, 1):
            row[0] = str(i)
        (folder / "adaptive.tsv").write_text(header + "".join("\t".join(r) + "\n" for r in rows))
        return folder
    fixture(prior, folder, case == "d5")
    if case == "d5":
        # Resolve the independent trifurcation into three equal pieces.
        # The middle one separates the two visits with work allowances.
        path = folder / "adaptive.tsv"
        header = path.read_text().splitlines(keepends=True)[0]
        first, _ = table(path.read_bytes())
        prefix, cherry = first["required"].rsplit(",", 1)
        assert cherry == "30000000"
        cherries = ("30000000", "50000000", "60000000")
        rows = [dict(first, node=str(i + 1), leaf=str(i + 1), required=prefix + "," + mask,
                     forbidden=",".join(cherries[:i]) or "-") for i, mask in enumerate(cherries)]
        path.write_text(header + "".join("\t".join(r.values()) + "\n" for r in rows))
    return folder


def accounting(files, flags):
    assert files.keys() >= set(FILES) | {"schedule.tsv", "local.tsv"}
    report = json.loads(files["disjoint.json"])
    frontier = json.loads(files["frontier.json"])
    assert frontier["resumed_boxes"] is True and frontier["reused"] is True
    assert report["schema"] == "larch3.continuation.v1"
    assert report["premise_sha256"] == frontier["extension_premise_sha256"] == flags[flags.index("--extend") + 1]
    for key in ("--early-stop", "--recycle"):
        assert report[key[2:].replace("-", "_")] is (key in flags)
    for key in ("--local-focus", "--priority", "--focus", "--limited-focus", "--split-focus", "--pair-focus"):
        assert report[key[2:].replace("-", "_")] == (flags[flags.index(key) + 1] if key in flags else "")
    local = [r["box"] for r in table(files["local.tsv"])]
    assert local == (report["local_focus"].split(",") if report["local_focus"] else [])
    visits, schedule, trials = (table(files[k]) for k in ("visits.tsv", "schedule.tsv", "trials.tsv"))
    assert len(visits) == len(schedule) == report["roots"]
    balance = 0
    for v, s in zip(visits, schedule, strict=True):
        assert v["seed"] == s["box"] and v["mode"] == s["mode"]
        assert v["clauses"] == "0" and v["boxes"] == "1"
        rows = [r for r in trials if r["parent"] == v["parent"]]
        assert len(rows) == int(v["tests"])
        assert sum(int(r["work"]) for r in rows) == int(s["trials"]) == int(v["work"])
        spent = sum(int(s[k]) for k in ("setup", "trials", "finish"))
        assert spent == int(s["spent"])
        allowance = report["probe_work"] if s["mode"] in ("limited", "pair") else 0
        if allowance:
            assert int(s["allowance"]) == max(0, allowance + balance)
            charged = int(s["setup"])
            for row in rows:
                assert charged < int(s["allowance"])
                charged += int(row["work"])
            if v["stopped"] == "1":
                assert charged >= int(s["allowance"])
            if report["recycle"]:
                balance += allowance - spent
        else:
            assert s["allowance"] == "0"
        assert int(s["carry"]) == max(balance, 0) and int(s["debt"]) == max(-balance, 0)
    return schedule


def run(tool, r21, a10, tmp):
    cold = r21 / "candidate/panels/validation/cold"
    counts = Counter()
    plans = {case: a10 / f"plan-{case}" for case in ("d5", "d6", "d8")}
    trusted = {case: snapshot(folder) for case, folder in plans.items()}

    def base(case, path, digest):
        return ["--certificate", cold / case / "solution/certificate", "--frontier",
                "--reuse", path, "--extend", digest]

    def resume(case, path):
        return [*base(case, path, premise(path)), "--resume-boxes"]

    def invoke(label, case, flags, expected="accepted", op=PLAN, folder=None, work=200_000_000_000):
        folder = folder or tmp / f"out-{sum(counts.values())}"
        before = snapshot(folder) if folder.exists() else None
        args = [tool, op, "--source", cold / case / "solution/witness.pb",
                "--result" if op == VERIFY else "--out", folder, "--work", str(work), "--seconds", "300", *flags]
        p = subprocess.run(args, capture_output=True, timeout=330)
        detail = (label, case, op, flags, p.returncode, p.stdout[:400], p.stderr[:400])
        assert p.returncode == {"accepted": 0, "limited": 3, "rejected": 2, "usage": 2}[expected], detail
        if expected == "usage":
            assert not p.stdout and b"--resume-boxes" in p.stderr, detail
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

    def prepare(case, extra=()):
        root = synthetic(case, trusted[case], tmp / case)
        flags = [*base(case, root, pin(snapshot(root))), "--propagate"]
        prior, _ = invoke("make synthetic propagation", case, flags)
        flags = [*base(case, prior, digest(prior)), "--disjoint", *extra]
        path, _ = invoke("make temporary A10 control", case, flags)
        return path

    def replay(case, flags):
        folder, meter = invoke("write", case, flags)
        files = snapshot(folder)
        schedule = accounting(files, flags)
        invoke("clean verification", case, flags, op=VERIFY, folder=folder)
        return folder, files, schedule, meter

    old = resume("d5", plans["d5"])
    limited = ["--limited-focus", "1,3", "--probe-work"]
    recycle = ["--early-stop", "--recycle"]
    for bad in [["--disjoint"], ["--propagate"], ["--resume-boxes"], ["--recycle"],
                [*recycle], [*limited, "1", "--recycle"], ["--priority"], ["--local-focus"],
                ["--early-stop", "--early-stop"], ["--priority", "1/1", "--priority", "2/2"]]:
        invoke("incompatible flags", "d5", [*old, *bad], "usage")
    for flag in [["--early-stop"], ["--priority", "1/1"], ["--local-focus", "1"]]:
        invoke("A10 option mismatch", "d5", [*old[:-1], "--disjoint", *flag], "usage")
    for bad in ("1", "0/1", "1/0", "1/15", "01/2", "1/02", "1/1,", "1/1,1/1", "999999/1"):
        invoke("invalid priority", "d5", [*old, "--priority", bad], "rejected")
    for bad in ("2,1", "1,1", "3", "0", "01"):
        invoke("invalid diagnostic box", "d5", [*old, "--local-focus", bad], "rejected")

    # Archived controls distinguish the A10 box ID from its ancestral seed.
    for case in ("d5", "d8"):
        flags = [*resume(case, plans[case]), "--partitioned"]
        if case == "d8":
            flags.append("--multiset")
        _, files, schedule, _ = replay(case, flags)
        original = json.loads(trusted[case]["disjoint.json"])
        report = json.loads(files["disjoint.json"])
        assert (report["score"], report["trees"]) == (original["score"], original["trees"])
        assert [(r["box"], r["seed"]) for r in schedule] == [
            (b["id"], b["seed"]) for b in table(trusted[case]["boxes.tsv"])]

    # Three disjoint d5 roots have the same menu. Use the incoming balanced
    # single order as a reference, then deliberately promote its last entry.
    control = prepare("d5", ["--focus", "1"])
    base5 = resume("d5", control)
    source = snapshot(control)
    rank = [r["first_site"] + "/" + r["first_states"] for r in table(source["trials.tsv"])]
    assert len(rank) == 4
    promoted = [rank[-1], rank[-2]]
    priority = ["--priority", ",".join(promoted)]
    modes = ["--pair-focus", "1", "--focus", "2", "--split-focus", "3"]
    flags = [*base5, *modes, *priority, "--local-focus", "1,3"]
    folder, files, schedule, meter = replay("d5", flags)
    trials = table(files["trials.tsv"])
    key = lambda t, side: t[side + "_site"] + "/" + t[side + "_states"]
    order = [(rank[i], rank[j]) for j in range(1, 4) for i in range(j)]
    order.sort(key=lambda pair: not set(pair).intersection(promoted))
    assert [(key(t, "first"), key(t, "second")) for t in trials[:6]] == order
    assert [key(t, "first") for t in trials[6:]] == promoted + rank[:2] + rank[:1]
    _, bare, costs, cheaper = replay("d5", [*base5, *modes, *priority])
    assert costs == schedule and cheaper["work"] < meter["work"]
    for name in FILES:
        if name != "disjoint.json":
            assert bare[name] == files[name], name
    invoke("omitted diagnostics", "d5", [*base5, *modes, *priority], "rejected", VERIFY, folder)
    invoke("omitted priority", "d5", [*base5, *modes, "--local-focus", "1,3"], "rejected", VERIFY, folder)
    invoke("one unit short", "d5", flags, "limited", work=meter["work"] - 1)
    exact, _ = invoke("exact allowance", "d5", flags, work=meter["work"])
    assert snapshot(exact) == files

    for name in INPUTS:
        path = control / name
        path.write_bytes(source[name] + b"\n")
        invoke(f"stale {name}", "d5", flags, "rejected")
        path.write_bytes(source[name])

    # Give the reader an updated digest each time. This exercises its
    # structural checks independently of the stale-input test above.
    def repinned(name, altered, label):
        path = control / name
        path.write_bytes(altered)
        invoke(label, "d5", resume("d5", control), "rejected")
        path.write_bytes(source[name])

    for name, field in [("boxes.tsv", "parent"), ("boxes.tsv", "mass"),
                        ("trials.tsv", "yy_mass"), ("trials.tsv", "yy_proof"),
                        ("visits.tsv", "tests"), ("visits.tsv", "final"),
                        ("best.tsv", "rejected"), ("variants.tsv", "proof")]:
        repinned(name, edit(source[name], field), f"mislinked {name} {field}")
    prior = json.loads(source["disjoint.json"])
    prior["ceiling"] += 1
    repinned("disjoint.json", (json.dumps(prior, separators=(",", ":")) + "\n").encode(),
             "changed ceiling")
    # The independent trifurcation above has three equally sized branches.
    # Copying the first into the second preserves every mass and proof ID.
    rows = table(source["boxes.tsv"])
    assert len(rows) == 3 and rows[0]["mass"] == rows[1]["mass"]
    for field in ("required", "forbidden"):
        rows[1][field] = rows[0][field]
    header = source["boxes.tsv"].splitlines(keepends=True)[0]
    repinned("boxes.tsv", header + "".join("\t".join(r.values()) + "\n" for r in rows).encode(),
             "overlapping equal-size terminals")

    for name, field in [("schedule.tsv", "spent"), ("local.tsv", "work"), ("visits.tsv", "tests"),
                        ("boxes.tsv", "mass"), ("trials.tsv", "yy_mass"), ("best.tsv", "packed_n"),
                        ("variants.tsv", "n0"), ("common.tsv", "required"), ("disjoint.json", "proofs")]:
        raw = files[name]
        if name.endswith(".json"):
            changed = json.loads(raw)
            changed[field] += 1
            changed = (json.dumps(changed, separators=(",", ":")) + "\n").encode()
        else:
            changed = edit(raw, field)
        path = folder / name
        for altered in ([changed, raw[:-1], None] if name in ("schedule.tsv", "local.tsv") else [changed]):
            if altered is None:
                path.unlink()
            else:
                path.write_bytes(altered)
            invoke(f"changed {name}", "d5", flags, "rejected", VERIFY, folder)
            path.write_bytes(raw)

    # Setup alone may exhaust a box allowance. The first atomic trial can
    # overshoot by more than the next allowance. Row 2 carries the balance
    # through untouched in either direction.
    limits = [*base5, *priority, *limited]
    _, zero, initial, _ = replay("d5", [*limits, "1"])
    setups = [int(s["setup"]) for s in initial if s["mode"] == "limited"]
    assert min(setups) > 1 and not table(zero["trials.tsv"])
    _, equal, _, _ = replay("d5", [*limits, str(min(setups))])
    assert not table(equal["trials.tsv"])
    one_each = str(max(setups) + 1)
    _, fixed, _, _ = replay("d5", [*limits, one_each])
    assert [key(t, "first") for t in table(fixed["trials.tsv"])] == promoted[:1] * 2
    _, over, debt, _ = replay("d5", [*limits, one_each, *recycle])
    assert len(table(over["trials.tsv"])) == 1 and debt[2]["allowance"] == "0"
    _, under, credit, _ = replay("d5", [*limits, "1000000000", *recycle])
    assert int(credit[2]["allowance"]) > 1_000_000_000 and len(table(under["trials.tsv"])) == 8

    # A10 split a d8 parent into a losing and a winning child. Only the
    # surviving child can be targeted in the continuation.
    split = prepare("d8", ["--split-focus", "1"])
    old_boxes = table((split / "boxes.tsv").read_bytes())
    live, = [b["id"] for b in old_boxes if b["parent"] != "0" and b["rejected"] == "0"]
    base8 = resume("d8", split)
    for row in old_boxes:
        if row["id"] != live:
            invoke("nonterminal or rejected", "d8", [*base8, "--focus", row["id"]], "rejected")
    _, _, schedule, _ = replay("d8", [*base8, "--local-focus", live, "--partitioned", "--multiset"])
    assert len(schedule) == 1 and schedule[0]["box"] == live

    # Replay the complete d6 pre-probe family. The archived trials show a
    # real contradiction on the second question of these two incoming boxes.
    before = prepare("d6")
    lookup = {(b["required"], b["forbidden"]): b["id"] for b in table((before / "boxes.tsv").read_bytes())}
    lost = [b for b in table(trusted["d6"]["boxes.tsv"]) if b["id"] in ("19", "21")]
    targets = [lookup[b["required"], b["forbidden"]] for b in lost]
    assert len(targets) == 2
    flags = [*resume("d6", before), "--limited-focus", ",".join(targets),
             "--probe-work", "1000000000", *recycle, "--priority", "2241/1"]
    _, closed, schedule, _ = replay("d6", flags)
    assert [s["box"] for s in schedule if s["closed"] == "1"] == targets
    for v in table(closed["visits.tsv"]):
        if v["seed"] in targets:
            assert v["tests"] == "1" and v["stopped"] == v["residual"] == "0"
    assert all(snapshot(folder) == trusted[case] for case, folder in plans.items())
    print(json.dumps(dict(counts), sort_keys=True))


if __name__ == "__main__":
    if len(sys.argv) != 4 or not __debug__:
        sys.exit("Run python3 -B tests/topology_family/resumed_replay.py LARCH3 R21_ARCHIVE A10_RUN")
    with tempfile.TemporaryDirectory(prefix="larch3-resumed-") as workdir:
        run(*(Path(arg).resolve(strict=True) for arg in sys.argv[1:]), Path(workdir))
