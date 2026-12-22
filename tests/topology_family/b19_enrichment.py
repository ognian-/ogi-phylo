"""Reproduce the independent product audit. Arguments AUDIT WORK A18_ARCHIVE ENRICHMENT.
Run before b19_native.py. Reuse an existing receipt only in an unchanged directory.
"""
import csv
from pathlib import Path
import subprocess
import sys
from b17_rectangles import digest


def main(binary, work, a18, enrich):
    work.mkdir(parents=True, exist_ok=True)
    old = "M"
    prev = a18 / "pool/M.q.tsv"
    prior = subprocess.check_output(["tail", "-1", prev]).split(b"\t")[2].decode()
    build = "states rules spans splits count classes products signatures comparisons rss_kib elapsed_ms".split()
    changes = ("classes_a classes_b matches unseen_before split_before split_spans_before max_before "
               "unseen_after split_after split_spans_after max_after equal more fewer crossed retained "
               "lost gained absent old_contexts fresh new_contexts novel positive best extra_old one two "
               "tail rss_kib elapsed_ms").split()
    with (work / "enrichment.tsv").open("w") as stream, (work / "evolution.tsv").open("w") as delta:
        a = csv.writer(stream, delimiter="\t", lineterminator="\n")
        b = csv.writer(delta, delimiter="\t", lineterminator="\n")
        a.writerow(["panel", *build, "grammar_sha256", "classes_sha256", "supports_sha256"])
        b.writerow(["old", "new", *changes])
        for name in ("first", "wave", "third"):
            raw = enrich / name / ("repriced.tsv" if name == "first" else "closure.tsv")
            expected = (raw.parent / "batches.tsv").read_text().splitlines()[-1].split("\t")[7]
            base = work / name
            receipt = base.with_suffix(".audit")
            current = base.with_suffix(".q.tsv")
            if not receipt.exists():
                args = [binary, "build", a18 / "acceptance/obs.txt", raw, expected, base, "support"]
                receipt.write_bytes(subprocess.check_output(args))
            result = dict(zip(build, receipt.read_text().split(), strict=True))
            assert result["count"] == expected
            a.writerow([name, *result.values(), digest(raw), digest(current),
                        digest(base.with_suffix(".support.tsv"))])
            pair = work / (old + "-" + name + ".tsv")
            if not pair.exists():
                args = [binary, "compare", prev, prior, current, expected]
                pair.write_bytes(subprocess.check_output(args))
            relation = dict(zip(changes, pair.read_text().split(), strict=True))
            assert relation["retained"] == prior and relation["lost"] == "0"
            assert int(relation["gained"]) + int(prior) == int(expected)
            b.writerow([old, name, *relation.values()])
            old, prev, prior = name, current, expected


if __name__ == "__main__":
    if not __debug__:
        sys.exit("assertions required")
    main(*map(Path,sys.argv[1:]))
