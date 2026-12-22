"""Check the public endpoints from both R21 starts on the campaign binary."""
import csv
import json
from pathlib import Path
import subprocess
import sys

binary, out, archive = map(lambda x: Path(x).resolve(), sys.argv[1:])
out.mkdir()
pub = Path(__file__).resolve().parents[2] / "publication"
pairs = {}
with (pub / "R21-replay.tsv").open() as source:
    for r in csv.DictReader(source, delimiter="\t"):
        case, panel = r["case"], r["panel"]
        suite = "public" if case == "d10" else "validation"
        d = archive / "larch3-r21.e5SIe8JE/candidate/panels" / suite / panel / case
        raw = subprocess.check_output([binary, "verify", "--certificate", d / "solution/certificate",
                                       "--verify-work", "120000000000", "--memory-mib", "8192",
                                       "--seconds", "1200"], env={"LC_ALL": "C", "PATH": "/nonexistent"})
        (out / f"{panel}-{case}.json").write_bytes(raw)
        x = json.loads(raw)
        if not (x["verified"] and x["ua_available"] and x["proof_sha256"] == r["proof_sha256"]
                and x["source_sha256"] == r["witness_sha256"]
                and all(x[key] == int(r[field]) for key, field in (
                    ("lower_bound", "lower"), ("upper_bound", "tree"), ("gap", "gap"),
                    ("actual_ua", "UA"), ("proof_version", "version")))):
            raise ValueError(f"{case} {panel} differs from R21")
        pairs[case, panel] = x
with (out / "scores.tsv").open("w") as stream:
    writer = csv.writer(stream, delimiter="\t", lineterminator="\n")
    writer.writerow("case lower tree gap cold_verify_work repeat_verify_work".split())
    for i in range(1, 11):
        case = f"d{i}"
        a, b = [pairs[case, key] for key in ("cold", "repeat")]
        if any(a[f] != b[f] for f in ("observations_sha256", "reference_sha256", "lower_bound", "upper_bound")):
            raise ValueError(f"mismatched pair at {case}")
        writer.writerow([case, a["lower_bound"], a["upper_bound"], a["gap"], a["verify_work"], b["verify_work"]])
