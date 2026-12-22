"""Verify retained/lost/gained, full grammar equivalence and named witness membership.
Pass LARCH3 NEW_WORK A18_ARCHIVE [directions]. Set A14_DATA for relocated archives.
"""
import csv
import os
from pathlib import Path
import subprocess
import sys
import b18_rectangles as prior


def main():
    exe, work, a18 = map(Path, sys.argv[1:4])
    root = Path(os.environ.get("A14_DATA", a18.parent))
    a16 = root / "larch3-A16-B16.MlbTX4vQ"
    a17 = root / "larch3-A17-B17.qrfvZtIE"
    donor = a16 / "acceptance/donors/pair"
    source = (a16 / "pool/pool.list").read_text().splitlines()[0]
    common = ["--source", source, "--shared-sides", "--intersection-sums", "--memory-mib", "3072",
              "--work", "80000000000", "--seconds", "3600"]
    paths = dict(W=donor / "wave-1.tsv", S=donor / "splice.tsv", R=donor / "reprice.tsv",
                 P=a16 / "pool/both/closure.tsv", J=a17 / "acceptance/joint-result/repriced.tsv",
                 T=a17 / "expansion/target/closure.tsv", A=a18 / "acceptance/J-full/repriced.tsv")
    labels = dict(W="wave-1", S="splice", R="reprice")
    full = {k: a18 / "rectangles" / (labels.get(k, k) + "-full") for k in paths}
    full["P"] = a17 / "rectangles/shared"
    plan = root / "larch3-A13-B13.Qmik1IPg/run/broad/target-d10"
    founder = root / "larch3-A4-B4.VoyOAP9S/run/search/warm/original/search/source.pb"
    names, cols, _, _, pin = prior.dataset(founder, plan)
    basis = {s.encode(): i for i, s in enumerate(names)}, pin, cols
    work.mkdir(parents=True, exist_ok=True)
    stats = ("mixed_rows common_embedded_pairs common_rectangles common_direct_pairs common_factors "
             "retained gained lost").split()
    with (work / "intersections.tsv").open("w") as stream:
        table = csv.writer(stream, delimiter="\t", lineterminator="\n")
        table.writerow(["panel", *stats, "baseline_work", "work", "peak_bytes", "elapsed_ns",
                        "verify_work", "verify_peak_bytes", "verify_elapsed_ns", "grammar_sha256"])
        for test in sys.argv[4:] or ["PT", "JA", "RW", "WS", "SR", "RR", "PJ"]:
            a, b = test
            print(test, flush=True)
            args = [*common, "--rectangle-base", paths[a], "--rectangles", paths[b]]
            old = a18 / "rectangles" / test
            for cmd, dest, log in [("symbolic-topologies", "--out", ".json"),
                                   ("verify-symbolic", "--result", ".verify.json")]:
                path = work / (test + log)
                if not path.exists():
                    path.write_bytes(subprocess.check_output([exe, cmd, *args, dest, work / test]))
            results = [prior.read(work / (test + ext)) for ext in (".json", ".verify.json")]
            for file in old.iterdir():
                if file.name != "RESULT.json":
                    assert prior.digest(file) == prior.digest(work / test / file.name)
            info = prior.audit(test, paths[b], paths[a], full[b], full[a], work / test, basis)
            table.writerow([test, *(info[k] for k in stats), prior.read(old.with_suffix(".json"))["work"],
                            *(r[k] for r in results for k in ("work", "peak_bytes", "elapsed_ns")),
                            info["grammar_sha256"]])
            stream.flush()


if __name__ == "__main__":
    if not __debug__:
        sys.exit("assertions required")
    main()
