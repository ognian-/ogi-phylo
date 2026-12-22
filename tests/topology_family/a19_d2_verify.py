#!/usr/bin/env python3
"""Compare every native d2 cut, component count and signed histogram to the independent audit."""
import argparse
from collections import Counter
import json
from pathlib import Path
from tempfile import TemporaryDirectory

from optimal import check
from projections import records


def verify(run, data):
    archive = data/"larch3-A18-B18.gDtsiCTc/d2"
    source = run/"all"
    for src in sorted((archive/"all").glob("*.tsv")):
        check(src.read_bytes() == (source/src.name).read_bytes(), "changed A18 premise "+src.name)
    prior = {int(r["box"]): int(r["combined"]) for r in records(source/"spectrum-cover.tsv")
             if r["arm"] == "conditional"}
    signed = {(b, s): v for b, s, v in json.loads((run/"signed.json").read_text())}
    check(len(prior) == 97 and len(signed) == 17, "incomplete oracle")
    raw, tested = [], []
    sums = {}
    stats = Counter()
    for box, value in prior.items():
        name = run/"oracle"/(str(box)+".json")
        expected = json.loads(name.read_text())
        raw.extend(expected["decisions"])
        base = total = 0
        for item in expected["stages"]:
            row = item["row"]
            key = row[0], row[1]
            check(key[0] == box, "foreign branch")
            exact = key in signed and not row[-1]
            estimate = 0 if row[-1] else signed.get(key, item["cover"])
            check(0 <= estimate <= item["cover"], "invalid conditional count")
            tested.append([*row, int(exact), item["cover"], estimate])
            base += item["cover"]
            total += estimate
            stats["forced"] += row[5]
            stats["firm"] += row[6]
            stats["empty"] += row[-1]
            stats["exact"] += int(exact)
        sums[box] = [value, base, total, min(value, total)]
    tests = [[int(v, 16 if k == "cut" else 10) for k, v in r.items()]
             for r in records(source/"compatible-search.tsv")]
    check(sorted(tests) == sorted(raw), "incorrect deletion")
    stages = []
    for r in records(source/"compatible-stages.tsv"):
        joins = int(r.pop("joins"))
        check(bool(joins) == bool(int(r["exact"])), "unexpected signed work")
        stages.append([int(v) for v in r.values()])
    check(sorted(stages) == sorted(tested), "incorrect stage")
    totals = {}
    for r in records(source/"compatible-cover.tsv"):
        box = int(r.pop("box"))
        check(box not in totals and int(r.pop("work")) > 0, "duplicate box")
        totals[box] = [int(v) for v in r.values()]
    check(sums == totals, "incorrect assembly")
    old = list(records(archive/"d2-compatible.tsv"))
    for ref in old[:-1]:
        check(sums[int(ref["box"])][1] == int(ref["supplemental"]), "changed compatibility pilot")
    check(sum(v[1] if i in (3, 107) else v[0] for i, v in sums.items()) == int(old[-1]["supplemental"]),
          "changed A18 total")
    print("verified all A18 tables,", len(tests), "split tests,", len(stages), "stages,",
          len(sums), "box totals and", stats["exact"], "signed histograms")
    print("forced", stats["forced"], "firm", stats["firm"], "empty", stats["empty"])
    print("d2 upper", sum(v[-1] for v in sums.values()))


def tamper(run, data):
    run = run.resolve()
    for prefix, field, reason in (("search", "omitted", "incorrect deletion"),
                                  ("stages", "debit", "incorrect stage"),
                                  ("cover", "upper", "incorrect assembly")):
        with TemporaryDirectory() as name:
            path = Path(name)
            (path/"all").mkdir()
            (path/"oracle").symlink_to(run/"oracle", target_is_directory=True)
            (path/"signed.json").symlink_to(run/"signed.json")
            for src in (run/"all").glob("*.tsv"):
                dst = path/"all"/src.name
                if src.name == "compatible-"+prefix+".tsv":
                    lines = src.read_text().splitlines()
                    index = lines[0].split("\t").index(field)
                    row = lines[1].split("\t")
                    row[index] = str(int(row[index])+1)
                    lines[1] = "\t".join(row)
                    dst.write_text("\n".join(lines)+"\n")
                else:
                    dst.symlink_to(src)
            try:
                verify(path, data)
            except AssertionError as error:
                check(str(error) == reason, "unexpected rejection")
                print("rejected altered", field)
            else:
                raise AssertionError("accepted altered "+field)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("data", type=Path)
    parser.add_argument("run", type=Path)
    parser.add_argument("--tamper", action="store_true")
    args = parser.parse_args()
    (tamper if args.tamper else verify)(args.run, args.data)
