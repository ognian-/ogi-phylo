"""Put physical paths in the B20 audit's endpoint roles, preserving the draw ID."""
import csv
from pathlib import Path
import shutil
import sys
from b18_rectangles import table


def prepare(work):
    rows = table(work / "paths.tsv")
    for arm in "NURS":
        dst = work / arm
        dst.mkdir(exist_ok=True)
        for t in "ab":
            shutil.copyfile(work/f"{arm}{t}.tsv",dst/f"{t.upper()}.tsv")
        with (dst/"paths.tsv").open("w") as stream:
            writer = csv.writer(stream,delimiter="\t",lineterminator="\n")
            writer.writerow([k for k in rows[0] if k not in ("arm","reverse","seen_neutral","mass_a","mass_b")])
            for r in rows:
                if r["arm"] != arm:
                    continue
                cols = list(r.values())
                before, a, b = cols[1:5],cols[5:10],cols[10:15]
                if int(r["reverse"]):
                    a,b = b,a
                writer.writerow(before+a+b+cols[15:18]+cols[19:21])


if __name__ == "__main__":
    prepare(Path(sys.argv[1]))
