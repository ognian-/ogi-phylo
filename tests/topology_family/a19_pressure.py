"""Compare the native proof replay with the independent projected-tree construction."""
from collections import Counter
import csv
import json
from pathlib import Path
import sys


def rows(path):
    with path.open() as stream:
        return list(csv.DictReader(stream, delimiter="\t"))


def expect(condition, context):
    if not condition:
        raise ValueError(context)


def normalize(item):
    return () if item == "-" else tuple(sorted(item.split(",")))


def ensure_equal(native, reference, columns, key):
    for field in columns.split():
        a, b = native[field], reference[field]
        if field in {"additions", "new_clades", "forced_blocks"}:
            a, b = normalize(a), normalize(b)
        expect(a == b, (key, field, a, b))


def check_arm(directory, oracle, name, arm):
    path = directory / name
    header = json.loads((path / "RESULT.json").read_text())
    complete = {"bridge": 0, "once42": 42, "fixed42": 42, "once47": 47, "fixed47": 47}[arm]
    expect(header["conditional"] and header["arm"] == name and header["complete_graphs"] == complete and
           header["domains_sha256"] == "1c01aeb3d0fbf77601b00be729e1c88e59f8dbddde365bef195b18978a8f38c8",
           (name, header))
    for k, (a, b) in enumerate(zip(rows(path / "pressure-families.tsv"), rows(oracle / "blocks.tsv"), strict=True)):
        ensure_equal(a, b, "block sites weight vertices edges", (arm, k))
        full = complete and int(b["subsets" if complete == 42 else "trees"]) <= 5000
        expect((a["mode"] == "complete") == bool(full), (arm, k, a))
        if full:
            expect(a["trees_seen"] == b["trees"] == a["options"], (arm, k, a))
        else:
            expect(a["options"] == "1", (arm, k, a))
    proof = rows(path / "pressure.tsv")
    trace = rows(path / "pressure-steps.tsv")
    expect(len(proof) == header["pieces"] == 2231 and len(trace) == header["rounds"], arm)
    for k, (a, b) in enumerate(zip(proof, rows(oracle / f"{arm}.tsv"), strict=True)):
        ensure_equal(a, b, "box piece rounds outcome mass max_cells additions left", (arm, k))
    for k, (a, b) in enumerate(zip(trace, rows(oracle / f"trace-{arm}.tsv"), strict=True)):
        ensure_equal(a, b, "box piece round site_debit graph_debit left forced_blocks new_clades", (arm, k))
        expect(int(a["cross"]) == (b["contradiction"] != "-"), (arm, k))
    if arm == "once42":
        expect(max((int(r["left"]), int(r["box"]), int(r["piece"])) for r in proof if r["outcome"] == "debit")
               == (-716419, 96, 52), "closest strict debit")
    counts = Counter(row["outcome"] for row in proof)
    for key in ("debit", "cross", "narrow"):
        expect(header[key] == counts[key], (arm, key))
    metrics = [json.loads((directory / f"{name}.{op}.json").read_text()) for op in ("plan", "verify")]
    expect(all(m["complete"] for m in metrics), name)
    return [name, complete, counts["same"], counts["debit"], counts["cross"], counts["narrow"],
            len(trace), max(int(r["rounds"]) for r in proof), sum(int(r["mass"]) for r in proof),
            max(int(r["max_cells"]) for r in proof),
            *(m[k] for m in metrics for k in ("work", "peak_bytes", "elapsed_ns"))]


def main(directory, oracle):
    pub = Path(__file__).resolve().parents[2] / "publication"
    for r in rows(pub / "A19-plan/pressure.tsv"):
        data = r["case"]
        result = json.loads((directory / data / "RESULT.json").read_text())
        for a, b in zip("ceiling blocks denominator scaled_gap guaranteed_tight individual".split(),
                        "ceiling paid_blocks denominator hybrid_gap guaranteed_tight fixed_tight".split(), strict=True):
            expect(result[a] == int(r[b]), (data, a))
    arms = [("bridge", "bridge"), ("once-subsets", "once42"), ("fixed-subsets", "fixed42"),
            ("once", "once47"), ("fixed", "fixed47")]
    report = [check_arm(directory, oracle, name, arm) for name, arm in arms]
    with (directory / "d10-pressure.tsv").open("w") as stream:
        writer = csv.writer(stream, delimiter="\t", lineterminator="\n")
        writer.writerow("arm complete same debit cross narrow steps longest mass max_cells work bytes ns "
                        "verify_work verify_bytes verify_ns".split())
        writer.writerows(report)
    print("Validated three pressure censuses,", len(report) * 2231, "pieces and", sum(r[6] for r in report), "steps")


if __name__ == "__main__":
    main(*map(Path, sys.argv[1:]))
