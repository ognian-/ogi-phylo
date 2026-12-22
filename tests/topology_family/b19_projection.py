"""Audit projected TV and individual context witnesses. Arguments PROJECTION WORK ROOT [transitions]."""
import csv
from collections import defaultdict
from pathlib import Path
import subprocess
import sys
from a15_founder import Experiment
from b18_rectangles import membership, table


def main():
    binary, work, root = map(Path, sys.argv[1:4])
    a17 = root / "larch3-A17-B17.qrfvZtIE/acceptance"
    a18 = root / "larch3-A18-B18.gDtsiCTc"
    paths = dict(P=a17 / "P.q.tsv", T=a17 / "T.q.tsv", J=a18 / "acceptance/J-before.q.tsv",
                 A=a18 / "acceptance/J-after.q.tsv", M=a18 / "pool/M.q.tsv",
                 F=work / "first.q.tsv", W=work / "wave.q.tsv", E=work / "third.q.tsv")
    e = Experiment(root)
    samples = defaultdict(set)
    metrics = ["clade", "anchor", "split", "sibling", "triple"]
    fields = ("classes_a classes_b matches unseen_before split_before split_spans_before max_before "
              "unseen_after split_after split_spans_after max_after equal more fewer crossed retained "
              "lost gained absent old_contexts fresh new_contexts denominator full_tv").split()
    fields.extend(v for m in metrics for v in (m + "_tv", m + "_cells"))
    fields.append("direct_cells")
    with (work / "projections.tsv").open("w") as stream:
        writer = csv.writer(stream, delimiter="\t", lineterminator="\n")
        writer.writerow(["panel", *fields])
        for name in sys.argv[4:] or ["JA", "PT"]:
            x, y = map(paths.get, name)
            def total(path):
                return subprocess.check_output(["tail", "-1", path]).split(b"\t")[2]
            ledger = work / (name + ".project")
            contexts = work / (name + ".context.tsv")
            if not ledger.exists():
                ledger.write_bytes(subprocess.check_output([binary, x, total(x), y, total(y), contexts]))
            values = list(map(int, ledger.read_text().split()))
            result = dict(zip(fields, values, strict=True))
            if name == "JA":
                assert result["split_before"] == 1 and result["more"] == 247022
            if name in ("JA", "PT"):
                expected = next(r for r in table(work / "sums/intersections.tsv") if r["panel"] == name)
                assert all(result[k] == int(expected[k]) for k in ("retained", "gained", "lost"))
            writer.writerow([name, *values])
            stream.flush()
            print(name, *(result[k+"_tv"] / result["denominator"] for k in metrics), flush=True)
            selected = {}
            tags = {"equal": 1, "gained": 2, "lost": 4}
            for r in table(contexts):
                label = tags[r["kind"]]
                mask = int(r["mark"], 16)
                m = frozenset(int(c,16) for c in r["clades"].split(","))
                assert len(m) == 295 and mask in m
                selected[label] = m | set(e.tips) | {e.full}
                samples[629].add(m)
            assert all((tags[k] in selected) == bool(result[k]) for k in tags)
            assert membership(x, selected, e.full) == sum(selected) & 5
            assert membership(y, selected, e.full) == sum(selected) & 3
    e.verify(samples)
    print("Repriced", len(samples[629]), "different named witnesses")


if __name__ == "__main__":
    if not __debug__:
        sys.exit("assertions required")
    main()
