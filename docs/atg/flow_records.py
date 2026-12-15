"""Consolidate d1–d10 proofs with fresh native processes on pinned receipt bytes.

From the checkout run
python3 -B docs/atg/flow_records.py ../ogi-phylo-results OUT
with a new OUT directory. An optional --binary checks the files against a
different trusted verifier. No proposal logs or stored verification scripts
supply endpoints. This is a fixed historical comparison, not a discovery run.
"""

import argparse
import csv
import hashlib
import json
import subprocess
import tempfile
from fractions import Fraction
from math import ceil
from pathlib import Path

OLD = "atg-ab.AcpRA1PF/proofs"
NEW = "atg-flow.32u9r9gL/banks"
STABLE = "atg-realize.tKbsBRi2/final/install/bin/larch3"
STABLE_PIN = "590c223ab0bb5891342c2658f471570307243fa9a881df8c1bc38e246ff37a48"
OLD_MANIFEST = "45e45ac7297eb69c284fafdf2d49fea41ddc3b3f1aacc3b8ca9c906c1441c905"
# The first d4 candidate is the designated record owner. The second ties via
# different arithmetic and has its own independent replay.
CANDIDATES = {
    "d1": [
        (
            "wide/check1",
            10999,
            "a8a2fa6391e39afd7bca96b2ac02b68575a99cbc54732a16b153f2e435a75dcc",
        )
    ],
    "d3": [
        (
            "deep/check3",
            7931,
            "87b54184f0bef5356368c5d0c6eed0f2d1de0d777cb9f4db2f68a41b60fac627",
        )
    ],
    "d4": [
        (
            "deep/check4",
            11039,
            "5aac9a0c7e4bec8bf5e0476b8dc57ed964bcf2271972d053c095029908d861eb",
        ),
        (
            "wide/check4",
            11039,
            "e40230ec14c31431d4253f2f4d7a0dd337505bc80fad6f6c99d24d42b5956494",
        ),
    ],
}
CASES = [f"d{i}" for i in range(1, 11)]
PINS = ["observations_sha256", "reference_sha256"]
FIELDS = [
    "proof_version",
    "lower_bound",
    "upper_bound",
    "actual_ua",
    "globally_optimal",
]
HYBRID = [
    "prior",
    "rows",
    "prime",
    "lower",
    "numerator",
    "denominator",
    "extra_numerator",
    "extra_denominator",
]
SCRIPT = 'load(S,"source.pb");\ntopology_verify(S,"proof.txt",120000000000,4294967296,300000);\n'


def require(ok, where):
    if not ok:
        raise ValueError(where)


def sha(data):
    return hashlib.sha256(data).hexdigest()


def read(path, pin):
    data = path.read_bytes()
    require(sha(data) == pin, f"changed bytes: {path}")
    return data


def table(path, rows):
    with path.open("x", newline="") as f:
        writer = csv.DictWriter(f, delimiter="\t", fieldnames=list(rows[0]))
        writer.writeheader()
        writer.writerows(rows)


def parse(text, command):
    lines = [line for line in text.splitlines() if line.startswith(command + " S ")]
    require(len(lines) == 1, command)
    pairs = [word.split("=", 1) for word in lines[0].split()[2:]]
    values = dict(pairs)
    require(len(values) == len(pairs), command + " duplicate field")
    return values


def manifest(archive):
    base = archive / OLD
    files = {
        path: h
        for h, path in (
            line.split("  ", 1)
            for line in read(base / "SHA256SUMS", OLD_MANIFEST).decode().splitlines()
        )
    }
    raw = read(base / "intervals.tsv", files["intervals.tsv"])
    rows = list(csv.DictReader(raw.decode().splitlines(), delimiter="\t"))
    require([r["case"] for r in rows] == [*CASES, "Startmat"], "historical roster")
    return files, rows[:-1]


def verify(archive, binary, out, spec, owner, source_sha, proof_sha):
    folder = archive / owner
    source = read(folder / "source.pb", source_sha)
    proof = read(folder / "proof.txt", proof_sha)
    header = parse(proof.decode(), "topology_certify")
    require(
        header["scope"] == "all_topologies"
        and header["scoring"] == "unit_free_internal_fixed_reference_ua",
        owner,
    )
    require(all(header[k] == spec[k] for k in PINS), owner + " wrong dataset")
    require(
        header["source_pin_available"] == "1"
        and header["witness_pin_available"] == "0",
        owner,
    )
    require(
        header["source_total_available"] == "1"
        and header["source_total"] == header["upper_bound"],
        owner,
    )
    require(
        header["source_ua_available"] == "1"
        and header["source_actual_ua"] == header["actual_ua"],
        owner,
    )
    with tempfile.TemporaryDirectory() as d:
        path = Path(d)
        (path / "source.pb").write_bytes(source)
        (path / "proof.txt").write_bytes(proof)
        (path / "verify.l3").write_text(SCRIPT)
        result = subprocess.run(
            [binary, "--script-mode", "submission", "--script", "verify.l3"],
            text=True,
            cwd=path,
            capture_output=True,
            timeout=360,
            check=False,
        )
    stem = owner.replace("/", "_")
    (out / "logs" / (stem + ".stdout")).write_text(result.stdout)
    (out / "logs" / (stem + ".stderr")).write_text(result.stderr)
    require(result.returncode == 0, (owner, result.returncode, result.stderr))
    v = parse(result.stdout, "topology_verify")
    require(
        (v["accepted"], v["status"], v["stop"], v["code"])
        == ("1", "verified", "none", "0"),
        owner,
    )
    require(
        all(
            v[k] == header[k] == "1"
            for k in ["lower_available", "upper_available", "ua_available"]
        ),
        owner,
    )
    require(all(v[k] == header[k] for k in FIELDS), owner)
    lo, hi = int(v["lower_bound"]), int(v["upper_bound"])
    require(0 <= lo <= hi and int(v["globally_optimal"]) == int(lo == hi), owner)
    if v["proof_version"] == "5":
        h = {k: int(header["hybrid_" + k]) for k in HYBRID}
        main = Fraction(h["numerator"], h["denominator"])
        extra = Fraction(h["extra_numerator"], h["extra_denominator"])
        require(ceil(main + extra) == h["lower"] == lo >= h["prior"], owner)
    print(spec["case"], owner, lo, hi, v["work"], flush=True)
    return {
        "case": spec["case"],
        "owner": owner,
        "lower": lo,
        "upper": hi,
        "UA": int(v["actual_ua"]),
        "version": int(v["proof_version"]),
        "work": int(v["work"]),
        "peak_bytes": int(v["peak_bytes"]),
        **{k: header[k] for k in ["scope", "scoring", *PINS, "source_sha256"]},
        "source_file_sha256": source_sha,
        "proof_sha256": proof_sha,
        **{"hybrid_" + k: header.get("hybrid_" + k) for k in HYBRID},
    }


def consolidate(spec, old, new):
    name = spec["case"]
    prev = old[0]
    tree = min(old, key=lambda row: row["upper"])
    require(prev["lower"] == max(r["lower"] for r in old) == int(spec["lower"]), name)
    require(tree["upper"] == int(spec["upper"]) and tree["UA"] == int(spec["UA"]), name)
    require(
        tree["upper"] - prev["lower"] == int(spec["gap"])
        and prev["version"] == int(spec["version"]),
        name,
    )
    for r in new:
        require(r["version"] == 5 and r["lower"] > prev["lower"], name)
        require(
            all(
                r[k] == prev[k]
                for k in ["source_file_sha256", "source_sha256", "upper", "UA"]
            ),
            name,
        )
    best = max([*old, *new], key=lambda row: row["lower"])
    lo = best["lower"]
    hi = tree["upper"]
    require(lo <= hi == min(r["upper"] for r in [*old, *new]), name)
    return {
        "case": name,
        "lower": lo,
        "upper": hi,
        "gap": hi - lo,
        "UA": tree["UA"],
        "version": best["version"],
        **{k: best[k] for k in PINS},
        "previous_lower": prev["lower"],
        "improvement": lo - prev["lower"],
        "lower_owner": best["owner"],
        "tree_owner": tree["owner"],
        "previous_lower_owner": prev["owner"],
        "lower_work": best["work"],
        "tree_work": tree["work"],
        "previous_lower_work": prev["work"],
        "lower_proof_sha256": best["proof_sha256"],
        "tree_proof_sha256": tree["proof_sha256"],
        "previous_lower_proof_sha256": prev["proof_sha256"],
        "lower_source_file_sha256": best["source_file_sha256"],
        "tree_source_file_sha256": tree["source_file_sha256"],
        "scope": best["scope"],
        "scoring": best["scoring"],
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("out", type=Path)
    parser.add_argument("--binary", type=Path)
    args = parser.parse_args()
    archive = args.archive.resolve()
    out = args.out.resolve()
    binary = (args.binary or archive / STABLE).resolve()
    pin = sha(binary.read_bytes())
    require(
        args.binary is not None or pin == STABLE_PIN, "unexpected historical verifier"
    )
    files, specs = manifest(archive)
    out.mkdir(exist_ok=True, parents=True)
    (out / "logs").mkdir()
    (out / "verify.l3").write_text(SCRIPT)
    (out / "run.json").write_text(
        json.dumps(
            {
                "binary": str(binary),
                "binary_sha256": pin,
                "prior_manifest_sha256": OLD_MANIFEST,
                "prior_intervals_sha256": files["intervals.tsv"],
                "script_sha256": sha(SCRIPT.encode()),
            },
            indent=2,
        )
        + "\n"
    )
    receipts = []
    summary = []
    for spec in specs:
        name = spec["case"]
        current = []
        new = []
        source = files[f"{name}/lower/source.pb"]
        for sub in ["lower", "tree"] if name in ["d7", "d8"] else ["lower"]:
            key = f"{name}/{sub}"
            current.append(
                verify(
                    archive,
                    binary,
                    out,
                    spec,
                    OLD + "/" + key,
                    files[key + "/source.pb"],
                    files[key + "/proof.txt"],
                )
            )
        for directory, target, proof in CANDIDATES.get(name, []):
            receipt = verify(
                archive, binary, out, spec, NEW + "/" + directory, source, proof
            )
            require(receipt["lower"] == target, directory)
            new.append(receipt)
        summary.append(consolidate(spec, current, new))
        receipts.extend([*current, *new])
    require(
        len(receipts) == 16 and sha(binary.read_bytes()) == pin, "incomplete replay"
    )
    table(out / "receipts.tsv", receipts)
    table(out / "intervals.tsv", summary)


if __name__ == "__main__":
    main()
