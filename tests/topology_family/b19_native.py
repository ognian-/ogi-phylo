"""Reproduce the native separator audit on d10. Arguments LARCH3 WORK A18_ARCHIVE ENRICHMENT [panels]."""
import csv
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys


def digest(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def main():
    exe, work, a18, enrich = map(Path, sys.argv[1:5])
    root = Path(os.environ.get("A14_DATA", a18.parent))
    a16 = root / "larch3-A16-B16.MlbTX4vQ"
    a17 = root / "larch3-A17-B17.qrfvZtIE"
    source = (a16 / "pool/pool.list").read_text().splitlines()[0]
    common = ["--source", source, "--shared-sides", "--separators", "--memory-mib", "3072",
              "--work", "80000000000", "--seconds", "3600"]
    paths = dict(M=a18 / "pool/panel-640/closure.tsv", first=enrich / "first/repriced.tsv",
                 wave=enrich / "wave/closure.tsv", J=a17 / "acceptance/joint-result/repriced.tsv",
                 A=a18 / "acceptance/J-full/repriced.tsv", K=a18 / "pool/panel-629/repriced.tsv",
                 L=a18 / "pool/panel-640/repriced.tsv")
    work.mkdir(parents=True, exist_ok=True)
    stats = ("states rules classes class_products uniform_transitions class_pairs prefix_joins "
             "complete_joins separator_work grammar_sha256 named_count").split()
    with (work / "native.tsv").open("w") as stream:
        table = csv.writer(stream, delimiter="\t", lineterminator="\n")
        table.writerow(["panel", *stats, "classes_sha256", "separators_sha256", "work", "peak_bytes",
                        "elapsed_ns", "verify_work", "verify_peak_bytes", "verify_elapsed_ns"])
        for name in sys.argv[5:] or ["M", "first", "wave"]:
            print(name, flush=True)
            out = work / name
            raw = paths.get(name, enrich / name / "closure.tsv")
            if name in ("K", "L", "M"):
                oracle = a18 / "pool" / name
            elif name in ("J", "A"):
                oracle = a18 / "acceptance" / ("J-before" if name == "J" else "J-after")
            else:
                oracle = work / name
                if not oracle.with_suffix(".audit").exists():
                    target = (raw.parent / "batches.tsv").read_text().splitlines()[-1].split("\t")[7]
                    result = subprocess.check_output([a18 / "acceptance/audit", "build",
                                                      a18 / "acceptance/obs.txt", raw, target,
                                                      oracle, "support"])
                    oracle.with_suffix(".audit").write_bytes(result)
            for cmd, dest, log in [("symbolic-topologies", "--out", ".json"),
                                   ("verify-symbolic", "--result", ".verify.json")]:
                path = work / (name + log)
                if not path.exists():
                    path.write_bytes(subprocess.check_output([exe, cmd, *common, "--rectangles", raw,
                                                              dest, out]))
                assert digest(out / "classes.tsv") == digest(oracle.with_suffix(".q.tsv"))
                assert digest(out / "rectangles-support.tsv") == digest(oracle.with_suffix(".support.tsv"))
            results = [json.loads((work / (name + ext)).read_bytes()) for ext in (".json", ".verify.json")]
            info = json.loads((out / "RESULT.json").read_bytes())
            assert info["grammar_sha256"] == digest(raw) and info["score"] == 629
            table.writerow([name, *(info[k] for k in stats), digest(out / "classes.tsv"),
                            digest(out / "separators.tsv"), *(r[k] for r in results
                            for k in ("work", "peak_bytes", "elapsed_ns"))])
            stream.flush()


if __name__ == "__main__":
    if not __debug__:
        sys.exit("assertions required")
    main()
