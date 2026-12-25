"""Fast readback against fixture names and independent large-family counts."""
from pathlib import Path
import sys

from optimal import check
from s34_separator_lab import table
from s35_positive_trials import copies, ordered


def verify(out):
    old = Path(__file__).resolve().parents[2]/"publication/A33-B33/s33-fixtures.tsv"
    prior = table(old)
    for x,y in zip(prior, table(out/"s35-positive-fixtures.tsv"), strict=True):
        check((x["id"],x["count"],x["score"],x["digest"],x["excess"])==
              (y["id"],y["names"],y["score"],y["digest"],y["allocations"]),"fixture mismatch")
    for x in table(out/"s35-positive-large.tsv"):
        k,r,n = (int(x[p]) for p in ("k","r","n"))
        ua,tips,score,count = copies(k,r,n) if r else ordered(k,n)
        check((len(ua),len(tips),score,count)==(int(x["width"]),n,int(x["score"]),int(x["count"])),
              "large reference disagreement")
        check(int(x["peak_degree"])>10 and int(x["multiple"])>0,"not a variable large vertex")
    for x in table(out/"s35-positive-refusals.tsv"):
        k,n = int(x["k"]),int(x["n"])
        _,_,score,count = ordered(k,n)
        check((score,count)==(int(x["score"]),int(x["reference_count"])),"budget control")
    print("S35 positive receipts and independent counts verified")


if __name__=="__main__":
    verify(Path(sys.argv[1]))
