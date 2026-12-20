#!/usr/bin/env python3
"""Check extension pins, seed selection, replay and tamper rejection.

Run python3 -B tests/topology_family/extension_replay.py LARCH3 R21_ARCHIVE A7_RUN.
Use a trusted A7 run. All mutations and native writes use temporary copies.
"""

import csv
import json
import shutil
import subprocess
import sys
import tempfile
from collections import Counter
from hashlib import sha256
from pathlib import Path


PLAN, VERIFY = "plan-topologies", "verify-plan"
PROOFS = ("wide.tsv", "triangles.tsv", "pooled.tsv", "families.tsv", "questions.tsv", "extension.json")


def snapshot(folder):
    return {f.name: f.read_bytes() for f in folder.iterdir()}


def table(data):
    return list(csv.DictReader(data.decode().splitlines(), delimiter="\t"))


def pin(plan):
    return sha256(plan["RESULT.json"] + plan["adaptive.tsv"]).hexdigest()


def edit(raw, field):
    header, row, *rest = raw.splitlines()
    fields = row.split(b"\t")
    i = header.split(b"\t").index(field.encode())
    fields[i] = str(int(fields[i]) + 1).encode()
    return b"\n".join([header, b"\t".join(fields), *rest, b""])


def check_receipts(output, prior, flags):
    files = snapshot(output)
    assert files.keys() >= set(PROOFS)
    for name in ("RESULT.json", "hierarchy.tsv", "joint.tsv", "binary.tsv", "profiles.tsv"):
        assert files[name] == prior[name], name
    frontier = json.loads(files["frontier.json"])
    assert frontier["reused"] and frontier["extension_premise_sha256"] == pin(prior)
    assert "pair_budget" not in frontier and "adaptive_budget" not in frontier
    partitioned = "--partitioned" in flags
    adaptive = json.loads(prior["adaptive.json"])
    extension = json.loads(files["extension.json"])
    assert extension["premise_sha256"] == pin(prior)
    assert extension["partitioned"] is partitioned
    assert ("multiset" in frontier) == ("--multiset" in flags)
    if "multiset" in frontier:
        result = frontier["multiset"]
        assert (result["score"], result["trees"]) == (adaptive["score"], adaptive["trees"])
    if partitioned:
        assert (extension["score"], extension["trees"]) == (adaptive["score"], adaptive["trees"])
    seeds = {row["node"]: row for row in table(prior["adaptive.tsv"])
             if row["status"] == "open" or (partitioned and row["status"] == "rejected")}
    roots = [r for r in table(files["families.tsv"]) if r["branch"] == "root"]
    assert [r["seed"] for r in roots] == list(seeds)
    for name in ("triangles.tsv", "pooled.tsv"):
        assert len(table(files[name])) == len(seeds)
    focus = flags[flags.index("--focus") + 1] if "--focus" in flags else ""
    assert extension["focus"] == focus
    # Each retained question partitions its seed. Both answers have distinct
    # receipts even for questions the planner did not ultimately choose.
    proofs = table(files["wide.tsv"])
    seen = {int(r["proof"]) for r in roots}
    for q in table(files["questions.tsv"]):
        assert q["seed"] in focus.split(","), q
        yes, no = int(q["yes_mass"]), int(q["no_mass"])
        assert min(yes, no) > 0 and yes + no == int(seeds[q["seed"]]["mass"]), q
        for side in ("yes", "no"):
            proof = int(q[side + "_proof"])
            assert 0 < proof <= len(proofs) and proof not in seen, q
            assert proofs[proof - 1]["rejected"] == q[side + "_rejected"], q
            seen.add(proof)
    assert seen == set(range(1, len(proofs) + 1)) and extension["proofs"] == len(proofs)
    return files


def run(tool, r21, a7, tmp):
    counts = Counter()
    cases = ("d5", "d7", "d8")
    plans = {c: a7 / f"plan-{c}" for c in cases}
    # Compute trusted pins before preparing *any* editable test inputs.
    prior = {c: snapshot(plans[c]) for c in cases}
    pins = {c: pin(prior[c]) for c in cases}
    sources = {c: r21 / "candidate/panels/validation/cold" / c / "solution" for c in cases}

    def base(case, path=None):
        return ["--certificate", sources[case] / "certificate", "--frontier", "--reuse", path or plans[case]]

    def extension(case, path=None):
        return [*base(case, path), "--extend", pins[case]]

    def invoke(label, case, flags, expected="accepted", op=PLAN, folder=None, work=200_000_000_000):
        verify = op.startswith("verify-")
        folder = folder or tmp / f"out-{sum(counts.values())}"
        before = snapshot(folder) if folder.exists() else None
        cmd = [tool, op, "--source", sources[case] / "witness.pb", "--seconds", "600",
               "--work", str(work), "--result" if verify else "--out", folder, *flags]
        p = subprocess.run(cmd, capture_output=True, timeout=630)
        detail = (label, case, op, flags, p.returncode, p.stdout[:400], p.stderr[:400])
        assert p.returncode == {"accepted": 0, "limited": 3, "usage": 2, "rejected": 2}[expected], detail
        if expected == "usage":
            assert not p.stdout and b"--extend" in p.stderr, detail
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
        files = check_receipts(folder, prior[case], flags)
        invoke("clean verification", case, flags, op=VERIFY, folder=folder)
        return folder, files, report

    ordinary = base("d5")
    valid = extension("d5")
    hashed = ["--extend", pins["d5"]]
    for bad in [[*ordinary, "--extend"], [*ordinary, "--focus", "1"],
                [*ordinary[:-2], *hashed], [*valid, *hashed], [*valid, "--focus"],
                [*valid, "--focus", "1", "--focus", "2"], [*valid, "--focus", ""],
                [*valid, "--pairs", "1"], [*valid, "--adaptive", "1"],
                [*valid, "--pairs", "1", "--adaptive", "1"]]:
        invoke("invalid option combination", "d5", bad, "usage")
    for op in ("optimal-topologies", "verify-topologies"):
        invoke("direct chart", "d8", [*extension("d8"), "--direct"], "usage", op)

    reversed_pin = sha256(prior["d5"]["adaptive.tsv"] + prior["d5"]["RESULT.json"]).hexdigest()
    for bad in [pins["d5"].upper(), pins["d5"][:-1], "g" + pins["d5"][1:], pins["d5"] + "0",
                "0" * 64, pins["d8"], reversed_pin, sha256(prior["d5"]["adaptive.tsv"]).hexdigest()]:
        invoke("invalid or foreign pin", "d5", [*ordinary, "--extend", bad], "rejected")
    for bad in ["0", "01", "-1", "+1", "1 ", "1,", ",1", "1,,2", "1,1", "2,1", "1,3", str(1 << 64)]:
        invoke("invalid focus", "d5", [*valid, "--focus", bad], "rejected")
    invoke("unavailable rejected seed", "d8", [*extension("d8"), "--focus", "2"], "rejected")
    invoke("split node", "d8", [*extension("d8"), "--partitioned", "--focus", "1"], "rejected")
    invoke("tight conditional ceiling", "d5", [*valid, "--if-better"], "rejected")

    # Reuse a private copy under the original pin. Include an edit to a valid
    # score field to test raw-byte binding independently of TSV syntax.
    copy = shutil.copytree(plans["d5"], tmp / "prior")
    flags = extension("d5", copy)
    folder, files, report = replay("d5", flags)
    assert not table(files["questions.tsv"])
    for name, altered in [("RESULT.json", prior["d5"]["RESULT.json"] + b"\n"),
                          ("adaptive.tsv", edit(prior["d5"]["adaptive.tsv"], "trees")),
                          ("adaptive.tsv", prior["d8"]["adaptive.tsv"]),
                          ("adaptive.tsv", prior["d5"]["adaptive.tsv"][:-1]),
                          ("adaptive.tsv", None), ("binary.tsv", None), ("joint.tsv", b"")]:
        path = copy / name
        if altered is None:
            path.unlink()
        else:
            path.write_bytes(altered)
        invoke("modified premise", "d5", flags, "rejected")
        invoke("modified verification premise", "d5", flags, "rejected", VERIFY, folder)
        path.write_bytes(prior["d5"][name])

    # Pin deliberately malformed tables to exercise the record parser after
    # the digest comparison. A syntactically valid pin alone is insufficient.
    raw = prior["d5"]["adaptive.tsv"]
    for bad in [raw[:-1], edit(raw, "node"), edit(raw, "parent"),
                raw.replace(b"\topen\t", b"\trejected\t", 1), raw + raw.splitlines(keepends=True)[-1]]:
        assert bad != raw
        (copy / "adaptive.tsv").write_bytes(bad)
        digest = sha256(prior["d5"]["RESULT.json"] + bad).hexdigest()
        invoke("malformed adaptive record", "d5", [*base("d5", copy), "--extend", digest], "rejected")
    (copy / "adaptive.tsv").write_bytes(raw)

    invoke("no overwrite", "d5", flags, "rejected", folder=folder)
    invoke("omitted extension", "d5", ordinary, "rejected", VERIFY, folder)
    invoke("different pin", "d5", [*ordinary, "--extend", pins["d8"]], "rejected", VERIFY, folder)
    invoke("one unit short", "d5", flags, "limited", work=report["work"] - 1)
    exact, _ = invoke("exact allowance", "d5", flags, work=report["work"])
    assert snapshot(exact) == files

    # A header-only questions.tsv is required even with no eligible split.
    for name in PROOFS:
        path = folder / name
        damage = [None, files[name][:-1]]
        if name in ("triangles.tsv", "pooled.tsv"):
            damage.append(edit(files[name], "packed_n"))
        for altered in damage:
            if altered is None:
                path.unlink()
            else:
                path.write_bytes(altered)
            invoke(f"damaged {name}", "d5", flags, "rejected", VERIFY, folder)
            path.write_bytes(files[name])

    replay("d5", [*valid, "--partitioned", "--focus", "1"])
    scored = ["--partitioned", "--multiset"]
    # d8 seed 2 is a rejected control with a two-sided question at site 8442.
    with_controls = [*extension("d8"), *scored]
    focused = [*with_controls, "--focus", "2,3"]
    folder, files, _ = replay("d8", focused)
    assert any(q["seed"] == "2" and q["site"] == "8442" for q in table(files["questions.tsv"]))
    invoke("changed focus", "d8", [*with_controls, "--focus", "3,4"], "rejected", VERIFY, folder)
    for name, field in [("wide.tsv", "packed_n"), ("families.tsv", "mass"), ("questions.tsv", "no_mass")]:
        (folder / name).write_bytes(edit(files[name], field))
        invoke(f"altered {name}", "d8", focused, "rejected", VERIFY, folder)
        (folder / name).write_bytes(files[name])
    summary = json.loads(files["extension.json"])
    summary["score"] += 1
    (folder / "extension.json").write_text(json.dumps(summary, separators=(",", ":")) + "\n")
    invoke("altered score", "d8", focused, "rejected", VERIFY, folder)
    _, files, _ = replay("d7", [*extension("d7"), *scored, "--focus", "1"])
    assert len(table(files["questions.tsv"])) == 2
    assert all(snapshot(plans[c]) == prior[c] for c in cases)
    print(json.dumps(dict(counts), sort_keys=True))


if __name__ == "__main__":
    if len(sys.argv) != 4 or not __debug__:
        sys.exit("Run python3 -B tests/topology_family/extension_replay.py LARCH3 R21_ARCHIVE A7_RUN")
    with tempfile.TemporaryDirectory(prefix="larch3-extension-") as workdir:
        run(*(Path(arg).resolve(strict=True) for arg in sys.argv[1:]), Path(workdir))
