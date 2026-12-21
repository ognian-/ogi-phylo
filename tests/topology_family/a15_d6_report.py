"""Recompose A15 d6 bounds by disjoint box and exterior, checking A14 exactly."""

from argparse import ArgumentParser
from collections import Counter
from pathlib import Path

from a6_report import ratio
from a13_disjunction import rows
from campaign import table
from joint import read
from optimal import check


def main():
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("prior", type=Path)
    parser.add_argument("run", type=Path)
    parser.add_argument("out", type=Path)
    args = parser.parse_args()
    args.out.mkdir(parents=True, exist_ok=True)
    summary, detail, comparisons = [], [], []
    columns = ["minimum_placement", "overlap_forest", "plain", "conditional", "intersection"]
    for mode in ("palette", "reroot"):
        root = args.run / mode
        report = read(root / "regions.json")
        check(report["scope"] == "unrestricted_optimum_count_upper" and report["score"] == 853, mode)
        check(report["reroot"] == (mode == "reroot"), mode)
        prior = rows(args.prior / mode / "uppers.tsv")
        steps = rows(root / "uppers.tsv")
        check(len(prior) == 15 and steps[:-3] == prior, "A14 prefix")
        denom = int(report["candidates"])
        check(all(int(s["denominator"]) == denom for s in steps), mode)
        boxes = {int(r["box"]): Counter() for r in rows(root / "regions.tsv")}
        check(len(boxes) == report["boxes"] == 216, "box coverage")
        classes = set()
        for row, mark in zip(rows(root / "refined.tsv"), rows(root / "distinguish.tsv"), strict=True):
            i, j = int(row["box"]), int(row["class"])
            check((i, j) == (int(mark["box"]), int(mark["class"])) and (i, j) not in classes, row)
            classes.add((i, j))
            ways, prev, forest, cond, joint = (int(row[k]) for k in
                                                ("ways", "previous", "forest", "conditional", "intersection"))
            plain = min(prev, int(mark["plain"]) * int(mark["interiors"]))
            check(ways > 0 and 0 <= forest <= prev and 0 <= cond <= plain, row)
            check(cond == min(prev, int(mark["upper"])) and joint == min(forest, cond), row)
            boxes[i]["classes"] += 1
            for key, amount in zip(columns, (prev, forest, plain, cond, joint), strict=True):
                boxes[i][key] += ways * amount
        total = sum(boxes.values(), Counter())
        check(total["classes"] == 552 and sum(bool(c["classes"]) for c in boxes.values()) == 157, mode)
        for key, step in zip((columns[0], columns[1], *columns[-2:]), steps[-4:], strict=True):
            check(key == step["method"] and total[key] == int(step["upper"]), key)
        check(total["intersection"] == int(report["upper"]), mode)
        for key in columns:
            amount = total[key]
            summary.append((mode, key, amount, denom, ratio(amount, denom), ratio(total[columns[0]], amount)))
        for i, c in boxes.items():
            detail.append((mode, i, c["classes"], *(c[k] for k in columns),
                           ratio(c["intersection"], total["intersection"])))
        pairs = rows(root / "stem-prices.tsv")
        check(Counter(p["decision"] for p in pairs) == {"equal": 8, "separate": 298}, mode)
        comparisons.extend((mode, *p.values()) for p in pairs)
    table(args.out / "d6-marked.tsv", "mode method upper denominator fraction_of_A12 gain_over_A14", summary)
    table(args.out / "d6-marked-boxes.tsv", "mode box classes " + " ".join(columns) + " share", detail)
    table(args.out / "d6-stems.tsv", "mode " + " ".join(pairs[0]), comparisons)


if __name__ == "__main__":
    main()
