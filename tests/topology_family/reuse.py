#!/usr/bin/env python3
"""Replay archived frontier proofs and reject damage to their premises or outputs.

Run python3 -B tests/topology_family/reuse.py LARCH3 R21_ARCHIVE A5_RUN A6_RUN.
Only the temporary directory is written. No price search or founder solve is needed.
"""

import json
import shutil
import subprocess
import sys
import tempfile
from collections import Counter
from pathlib import Path


FILES = ("RESULT.json", "hierarchy.tsv", "joint.tsv", "binary.tsv")


def canonical(obj):
    return (json.dumps(obj, separators=(",", ":")) + "\n").encode()


def change(raw, path, value):
    obj = json.loads(raw)
    assert canonical(obj) == raw
    item = obj
    for key in path[:-1]:
        item = item[key]
    item[path[-1]] = value
    return canonical(obj)


def mutations(plan, foreign, case):
    data = {name: (plan / name).read_bytes() for name in FILES}
    if case == "d7":
        # A nonempty hierarchy price proof and both kinds of binary decision.
        raw = data["RESULT.json"]
        row = json.loads(raw)["repacking"][0]
        terms = row["terms"]
        for label, field, value in [
                ("inflated price", "numerator", row["numerator"] + 1),
                ("duplicate term", "terms", [terms[0], *terms]),
                ("overweight term", "terms", [[terms[0][0], row["denominator"] + 1], *terms[1:]]),
                ("omitted term", "terms", terms[1:]),
                ("wrong round", "round", row["round"] + 1)]:
            yield label, "RESULT.json", change(raw, ("repacking", 0, field), value)
        binary = data["binary.tsv"]
        assert b"forbidden\t" in binary and b"required\t" in binary
        yield "flipped ban", "binary.tsv", binary.replace(b"forbidden\t", b"required\t", 1)
        yield "missing decision", "binary.tsv", binary.split(b"\n", 1)[1]
        yield "emptied", "binary.tsv", b""
        return

    # d5 is inexpensive and has a mandatory, legitimately empty binary.tsv.
    assert not data["binary.tsv"]
    for name, raw in data.items():
        yield "absent", name, None
        yield "symlink", name, plan / name
        yield "foreign", name, (foreign / name).read_bytes()
        yield "trailing bytes", name, raw + b"\n"
        if raw:
            yield "truncated", name, raw[:-1]
            yield "emptied", name, b""

    raw = data["RESULT.json"]
    for path, value in [
            (("complete",), False), (("source_sha256",), "0" * 64),
            (("certificate", "proof_sha256"), "0" * 64),
            (("upper",), json.loads(raw)["upper"] - 1),
            (("residual_refinements",), "1"), (("rounds", 0, "added"), 0)]:
        yield str(path), "RESULT.json", change(raw, path, value)
    yield "duplicate proof", "RESULT.json", raw[:-2] + b',"repacking":[]}\n'
    first, rest = data["hierarchy.tsv"].split(b"\n", 1)
    index, mask = first.split(b"\t")
    yield "changed clade", "hierarchy.tsv", index + b"\t" + f"{int(mask, 16) ^ 1:x}\n".encode() + rest

    lines = data["joint.tsv"].splitlines(keepends=True)
    yield "omitted point", "joint.tsv", b"".join(lines[:1] + lines[2:])
    yield "reordered points", "joint.tsv", b"".join(lines[:1] + lines[2:0:-1] + lines[3:])
    yield "duplicate point", "joint.tsv", b"".join(lines[:2] + lines[1:])
    yield "missing summary", "joint.tsv", b"".join(lines[:-1])
    fields = lines[0].decode().strip().split("\t")
    point = dict(zip(fields, lines[1].decode().strip().split("\t")))
    terms = point["packing"].split(",")
    assert len(terms) >= 2
    for label, key, value in [
            ("wrong site", "site", "0"), ("wrong probe", "record", "positive"),
            ("wrong bound", "direct_n", "0"), ("inflated bound", "packed_n", str(int(point["packed_n"]) + 1)),
            ("zero denominator", "packed_d", "0"), ("wrong decision", "rejected", "1"),
            ("wrong index", "tested", "2"), ("duplicate term", "packing", ",".join([terms[0], *terms])),
            ("unknown endpoint", "packing", "0+1=1"), ("omitted term", "packing", terms[0])]:
        edited = dict(point, **{key: value})
        line = ("\t".join(edited[k] for k in fields) + "\n").encode()
        yield label, "joint.tsv", b"".join(lines[:1] + [line] + lines[2:])


def run(tool, r21, a5, a6, tmp):
    counts = Counter()
    panels = r21 / "candidate/panels"

    def invoke(label, case, operation, expected, reuse, result=None, options=(), frontier=True, cert=True):
        source = panels / ("public" if case == "d10" else "validation") / "cold" / case / "solution"
        args = [tool, operation, "--source", source / "witness.pb", "--seconds", "900",
                "--work", "100000000000"]
        if cert:
            args.extend(["--certificate", source / "certificate"])
        if frontier:
            args.append("--frontier")
        args.extend(["--reuse", reuse])
        output = tmp / f"out-{sum(counts.values())}"
        args.extend(["--result", result] if result else ["--out", output])
        p = subprocess.run([*args, *options], capture_output=True, timeout=930)
        detail = (case, operation, label, p.returncode, p.stdout[:500], p.stderr[:500])
        assert p.returncode == (0 if expected == "accepted" else 2), detail
        if expected == "usage":
            assert not p.stdout and b"plan-topologies" in p.stderr, detail
        else:
            report = json.loads(p.stdout if expected == "accepted" else p.stderr)
            assert report["operation"] == operation and report["complete"] is (expected == "accepted"), detail
            if expected == "rejected":
                assert report.get("error"), detail
        if not result:
            assert output.exists() == (expected == "accepted"), detail
        counts[expected] += 1
        return output

    for case in ("d5", "d7"):
        plan = a5 / f"plan-{case}"
        copy = tmp / case
        copy.mkdir()
        for name in FILES:
            shutil.copyfile(plan / name, copy / name)
        output = invoke("valid four-file plan", case, "plan-topologies", "accepted", copy)
        assert json.loads((output / "frontier.json").read_bytes())["reused"] is True
        for name in FILES:
            assert (output / name).read_bytes() == (plan / name).read_bytes(), (case, name)
        for label, name, replacement in mutations(plan, a5 / "plan-d7", case):
            path = copy / name
            original = path.read_bytes()
            path.unlink()
            if isinstance(replacement, Path):
                path.symlink_to(replacement)
            elif replacement is not None:
                assert replacement != original, (case, label, name)
                path.write_bytes(replacement)
            invoke(f"{label} {name}", case, "plan-topologies", "rejected", copy)
            path.unlink(missing_ok=True)
            path.write_bytes(original)

    direct = ["--direct", "--factor"]
    invoke("foreign plan", "d5", "plan-topologies", "rejected", a5 / "plan-d8")
    invoke("foreign plan", "d8", "optimal-topologies", "rejected", a5 / "plan-d5", options=direct)
    # d10 exceeds the direct tip cap. Exercise the conditional premise separately
    # via an unrestricted planner so that the size guard cannot mask scope reuse.
    invoke("conditional direct", "d10", "optimal-topologies", "rejected", a5 / "target-d10", options=direct)
    invoke("conditional scope", "d10", "plan-topologies", "rejected", a5 / "target-d10")

    # First replay each unmodified A6 result with its original options, then
    # change only a result file. The supplied A5 proof stays valid throughout.
    report = json.loads((a6 / "plan-d5/frontier.json").read_bytes())
    options = []
    if "pair_budget" in report:
        options.extend(["--pairs", str(report["pair_budget"])])
    for flag in ("partitioned", "multiset"):
        if flag in report:
            options.append("--" + flag)
    for case, op, folder, flags in [
            ("d5", "verify-plan", "plan-d5", options),
            ("d8", "verify-topologies", "d8", direct)]:
        result = tmp / folder
        shutil.copytree(a6 / folder, result)
        plan = a5 / f"plan-{case}"
        invoke("clean verification", case, op, "accepted", plan, result, flags)
        for path in sorted(result.iterdir()):
            if path.suffix not in (".json", ".tsv"):
                continue
            raw = path.read_bytes()
            if path.suffix == ".json" and "source_sha256" in json.loads(raw):
                path.write_bytes(change(raw, ("source_sha256",), "0" * 64))
            elif raw:
                path.write_bytes(raw[:-1])
            else:
                path.unlink()
            invoke(f"damaged {path.name}", case, op, "rejected", plan, result, flags)
            path.write_bytes(raw)

    plan = a5 / "plan-d5"
    invoke("missing frontier", "d5", "plan-topologies", "usage", plan, frontier=False)
    invoke("missing certificate", "d5", "plan-topologies", "usage", plan, cert=False)
    for bad in [("--reuse", plan), ("--frontier",), ("--reuse",), ("--probes", "1"),
                ("--slack",), ("--joint",), ("--residual",), ("--partitioned",), ("--pairs", "0"),
                ("--pairs", "-1"), ("--pairs", "1", "--pairs", "2")]:
        invoke(bad, "d5", "plan-topologies", "usage", plan, options=bad)
    for bad in [(), ("--direct", "--if-better"), ("--direct", "--pairs", "1")]:
        invoke(bad, "d8", "optimal-topologies", "usage", a5 / "plan-d8", options=bad)
    print(json.dumps(dict(counts), sort_keys=True))


if __name__ == "__main__":
    if len(sys.argv) != 5 or not __debug__:
        sys.exit("Run python3 -B tests/topology_family/reuse.py LARCH3 R21_ARCHIVE A5_RUN A6_RUN")
    with tempfile.TemporaryDirectory(prefix="larch3-reuse-") as work:
        run(*(Path(arg).resolve(strict=True) for arg in sys.argv[1:]), Path(work))
