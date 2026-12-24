"""Separate accuracy run for missed challenge cases, never used in capped outcomes."""
from pathlib import Path
import sys

from campaign import table
from optimal import check
from u30_run import rows
from u32_center import run


def rescue(folder):
    missed = {z["region"] for z in rows(folder/"center.tsv") if z["status"]=="refused"}
    dest = folder/"larger"
    dest.mkdir()
    for part in ("inputs","ledger","runs"):
        data = rows(folder/(part+".tsv"))
        table(dest/(part+".tsv")," ".join(data[0]),
              [tuple(z.values()) for z in data if z["region"] in missed])
    run(dest,4096,"center")
    check(all(z["status"]=="complete" for z in rows(dest/"center.tsv")),"incomplete accuracy run")


if __name__=="__main__":
    rescue(Path(sys.argv[1]))
