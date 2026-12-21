#!/usr/bin/env python3
"""Exercise the native reader of verified v2 continuations.

Run python3 -B tests/topology_family/a13_replay.py LARCH3 R21_ARCHIVE A12_RUN
[--responses A13_PLAN_D6] [--protected] [--chain A13_FIRST_PRESENT_PLAN].
The longer d10 checks cover protected and first-present sweeps. Repeat
--chain to check more d2 or d10 plans. Use verified A13 plans for read-back.
All writes are confined to temporary directories.
"""

import argparse
import json
import subprocess
import tempfile
from collections import Counter
from hashlib import sha256
from pathlib import Path

from continued import A12_PINS, PINS, V2, live, source
from extension_replay import PLAN, VERIFY, edit, snapshot, table
from grammar import PUBLICATION
from resumed import checked_digest, terminals


def digest(files, names=A12_PINS):
    return sha256(b"".join(files[key] for key in names)).hexdigest()


def replace(raw, column, value, row=1):
    lines = raw.splitlines()
    fields = lines[row].split(b"\t")
    i = lines[0].split(b"\t").index(column.encode())
    assert fields[i] != value
    fields[i] = value
    lines[row] = b"\t".join(fields)
    return b"\n".join([*lines, b""])


def run(args, tmp):
    counts = Counter()

    def invoke(case, parent, key, *, output=None, expected="accepted", work=200_000_000_000, probe=False):
        panel = "public" if case == "d10" else "validation"
        sol = args.r21 / "candidate/panels" / panel / "cold" / case / "solution"
        op, option = (VERIFY, "--result") if output else (PLAN, "--out")
        out = output or tmp / f"result-{sum(counts.values())}"
        before = snapshot(out) if output else None
        cmd = [args.tool, op, "--source", sol / "witness.pb", "--certificate", sol / "certificate",
               "--frontier", "--reuse", parent, "--continue-boxes", "--extend", key,
               "--work", str(work), "--seconds", "1800", option, out]
        if case == "d10":
            cmd.append("--if-better")
        if probe:
            # Exercise the entire reader without repeating a large sweep.
            # Only a successfully parsed input can reach seed selection.
            cmd += ["--focus", "999999"]
        proc = subprocess.run(cmd, capture_output=True, timeout=1830)
        detail = (cmd, expected, proc.returncode, proc.stdout[:300], proc.stderr[:300])
        assert proc.returncode == {"accepted": 0, "limited": 3, "rejected": 2}[expected], detail
        report = json.loads(proc.stdout if not proc.returncode else proc.stderr)
        assert report["operation"] == op and report["complete"] is (not proc.returncode), detail
        if proc.returncode:
            assert report["error"], detail
            assert ("focus IDs must name available seeds" in report["error"]) is probe, detail
        if output or proc.returncode:
            assert (snapshot(out) if out.exists() else None) == before, detail
        assert not list(tmp.glob("*.tmp.*")), detail
        counts["parsed" if probe else expected] += 1
        return out, report

    def carry(case, parent, key, roots):
        out, meter = invoke(case, parent, key)
        invoke(case, parent, key, output=out)
        files = snapshot(out)
        report = json.loads(files["disjoint.json"])
        assert report["premise_sha256"] == key and report["schema"] == V2
        assert report["tests"] == 0 and report["roots"] == report["open"] == len(roots)
        assert "profile_upper" not in report and "optimal_upper" not in report
        actual = table(files["schedule.tsv"])
        assert [(int(row["box"]), row["seed"], row["mode"]) for row in actual] == [
            (i, root["seed"], "carry") for i, root in roots.items()]
        assert [row["mass"] for row in table(files["boxes.tsv"])] == [r["mass"] for r in roots.values()]
        return out, meter["work"]

    def reject(case, name, changed, *, repin=True, message=None):
        path = copy / name
        original = path.read_bytes()
        assert changed != original
        old_key = digest(snapshot(copy))
        if changed is None:
            path.unlink()
        else:
            path.write_bytes(changed)
        _, result = invoke(case, copy, digest(snapshot(copy)) if repin else old_key, expected="rejected")
        if message:
            assert message in result["error"], (name, result)
        path.write_bytes(original)

    def clone(folder):
        files = snapshot(folder)
        copy = tmp / f"copy-{sum(counts.values())}"
        copy.mkdir()
        for name, raw in files.items():
            (copy / name).write_bytes(raw)
        return copy, files

    d5 = source(args.a12, "d5", True)
    key, roots = live(d5, True)  # checks each file against the A12 publication
    out, cost = carry("d5", d5, key, roots)
    invoke("d5", d5, key, work=cost - 1, expected="limited")
    exact, _ = invoke("d5", d5, key, work=cost)
    assert snapshot(out) == snapshot(exact)
    carry("d5", out, digest(snapshot(out)), roots)

    copy, files = clone(d5)
    assert digest(files) == key
    for names in (PINS, (*PINS, *reversed(A12_PINS[len(PINS):]))):
        _, error = invoke("d5", copy, digest(files, names), expected="rejected")
        assert "digest mismatch" in error["error"]
    for name in A12_PINS[len(PINS):]:
        reject("d5", name, None, repin=False)
        reject("d5", name, files[name] + b"\n", repin=False, message="digest mismatch")
        reject("d5", name, files[name] + b"\n")
    for name, field in (("schedule.tsv", "carry"), ("passes.tsv", "available"),
                        ("visits.tsv", "residual"), ("boxes.tsv", "mass"),
                        ("variants.tsv", "work"), ("variants.tsv", "winner"),
                        ("variants.tsv", "n1"), ("best.tsv", "direct_n")):
        reject("d5", name, edit(files[name], field))
    reject("d5", "schedule.tsv", replace(files["schedule.tsv"], "seed", b"0"))
    for field in ("max_cells", "pricing_work", "roots"):
        meta = json.loads(files["disjoint.json"])
        meta[field] = type(meta[field])(int(meta[field]) + 1)
        reject("d5", "disjoint.json", (json.dumps(meta, separators=(",", ":")) + "\n").encode())
    assert snapshot(copy) == files
    print("v2 pin, linked prices, coverage, exact work and two generations of d5 passed", flush=True)

    d2 = source(args.a12, "d2", True)
    key = checked_digest(d2, A12_PINS, PUBLICATION / "benchmark-a12-b12.sha256", "joint/plan-d2")
    invoke("d2", d2, key, expected="rejected", probe=True)
    copy, files = clone(d2)
    reject("d2", "trials.tsv", edit(files["trials.tsv"], "yy_mass"))
    print("d2 pair sweep passed", flush=True)

    d6 = source(args.a12, "d6", True)
    key, roots = live(d6, True)
    carry("d6", d6, key, roots)
    copy, files = clone(d6)
    for name, field in (("inside.tsv", "trees"), ("inside.tsv", "profile"),
                        ("conditional.tsv", "lower"), ("conditional.tsv", "inside_trees")):
        reject("d6", name, edit(files[name], field))
    for name, field in (("inside.tsv", "states"), ("conditional.tsv", "outside_states")):
        masks = table(files[name])[0][field]
        reject("d6", name, replace(files[name], field, b"0" + masks[1:].encode()))
    reject("d6", "conditional.tsv", replace(files["conditional.tsv"], "source", b"0", 2))
    reject("d6", "conditional.tsv", replace(files["conditional.tsv"], "joins", b"1", 2))
    print("d6 profiles, cache and origin replay passed", flush=True)

    if args.responses:
        copy, files = clone(args.responses)
        meta = json.loads(files["disjoint.json"])
        assert meta["responses"] and meta["schema"] == V2 and meta["premise_sha256"] == key
        new_key = digest(files)
        origins = {r["box"]: r["seed"] for r in table(files["schedule.tsv"])}
        current = terminals(copy)
        for root in current.values():
            root["seed"] = origins[root["seed"]]
        # Response witnesses are separate diagnostics. No bound from them
        # can become a premise of the next generation of disjoint boxes.
        for name in ("response.tsv", "parents.tsv", "junction.tsv", "optimal.tsv"):
            (copy / name).unlink()
        carry("d6", copy, new_key, current)
        print("fresh d6 response diagnostics remained outside the terminal premise", flush=True)

    if args.protected:
        d10 = args.a12 / "target-d10"
        key = checked_digest(d10, A12_PINS, PUBLICATION / "benchmark-a12-b12.sha256", "target-d10")
        invoke("d10", d10, key, expected="rejected", probe=True)
        copy, files = clone(d10)
        rows = table(files["passes.tsv"])
        i, row = next((i, r) for i, r in enumerate(rows, 1) if int(r["first"]) and int(r["extra"]))
        for field in ("first", "share"):
            value = str(int(row[field]) + 1).encode()
            reject("d10", "passes.tsv", replace(files["passes.tsv"], field, value, i))
        print("d10 protected prefix and pooled share passed", flush=True)

    for path in args.chain:
        case = path.name.split("-")[-1]
        assert case in ("d2", "d10")
        prior = source(args.a12, case, True)
        key = checked_digest(prior, A12_PINS, PUBLICATION / "benchmark-a12-b12.sha256",
                             prior.relative_to(args.a12))
        copy, files = clone(path)
        meta = json.loads(files["disjoint.json"])
        assert meta["absence_prefix"] and meta["schema"] == V2 and meta["premise_sha256"] == key
        assert any(row["mode"] == "chain" for row in table(files["visits.tsv"]))
        for name in ("absence.tsv", "absence-best.tsv"):
            (copy / name).unlink()
        invoke(case, copy, digest(files), expected="rejected", probe=True)
        # A first-present child cannot absorb any of the later branches.
        rows = table(files["boxes.tsv"])
        first = next(i for i, row in enumerate(rows, 1) if int(row["parent"]))
        value = str(int(rows[first - 1]["mass"]) + 1).encode()
        reject(case, "boxes.tsv", replace(files["boxes.tsv"], "mass", value, first),
               message="replacement mass")
        print(f"{case} first-present partition read-back passed", flush=True)
    print(json.dumps(counts, sort_keys=True))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for arg in ("tool", "r21", "a12", "--responses"):
        parser.add_argument(arg, type=lambda s: Path(s).resolve(strict=True))
    parser.add_argument("--chain", action="append", default=[], type=lambda s: Path(s).resolve(strict=True))
    parser.add_argument("--protected", action="store_true")
    if not __debug__:
        parser.error("run without -O")
    with tempfile.TemporaryDirectory(prefix="larch3-a13-") as directory:
        run(parser.parse_args(), Path(directory))
