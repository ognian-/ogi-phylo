"""Small exact regression checks and overlap audit of physical prefixes."""
from fractions import Fraction as Q
from pathlib import Path
import sys
from a15_founder import check,table
from a15_founder_native import digest,read
from t25_acquire import GROUPS,BINARY,TOOL
from t25_install import A18
from t25_report import select
from t25_tariff import area,bill

PRIOR=("larch3-A21-B21.zMYXFzug/temporal",
       "larch3-A23-B23.7YViPMG3/temporal",
       "larch3-A23-B23.7YViPMG3/temporal/replication",
       "larch3-A24-B24.zSsgzIxi/temporal",
       "larch3-strassen-xxxviii-xli.uNjCte8P/held")


def overlap(root,folder,publish):
    live=read(folder/"lineages.tsv")
    keys={r["key"]for r in live}
    seeds={r["seed"]for r in live}
    check(len(keys)==12*GROUPS and len(seeds)==4*GROUPS and digest(root/BINARY)==TOOL,
          "invalid fresh panel or tool")
    overlap=[]
    files=[BINARY,A18+"/dictionary.tsv",
           "larch3-A4-B4.VoyOAP9S/run/search/warm/original/search/source.pb"]
    files+=["larch3-A13-B13.Qmik1IPg/run/broad/target-d10/"+name for name in
            ("RESULT.json","disjoint.json","hierarchy.tsv","visits.tsv","trials.tsv","boxes.tsv")]
    for item in PRIOR:
        rel=item+"/lineages.tsv"
        files.append(rel)
        past=read(root/rel)
        old={r["seed"]for r in past}
        records={r["key"]for r in past}
        check(not seeds&old and not keys&records,"overlapping panel")
        overlap.append([item,len(old),len(records),len(seeds&old),len(keys&records)])
    table(publish/"t25-overlap.tsv","panel seeds sources shared_seeds shared_sources",overlap)
    (publish/"t25-inputs.sha256").write_text("".join(
        digest(root/k)+"  "+k+"\n"for k in files))


def small():
    # A decision optimal only strictly inside. Its supporting triangle is
    # T,P,G <= 1/2, with relative area exactly one fourth.
    costs=[(0,2,2),(2,0,2),(2,2,0),(1,1,1),(2,2,2)]
    check([area(costs,c)[0]for c in costs]==[Q(1,4)]*4+[0],"mixed tariff")
    check(area([(0,2,0),(2,0,0),(1,1,0)],(1,1,0))[0]==0,"boundary only")
    opening=dict(tbr=8000000,profile=5000000,chart=9999997,screen=1,quotes=1,probe=1)
    beyond=dict(opening,probe=2)
    check(bill(opening)==(8000000,5000000,10000000) and
          select([opening,beyond],"cap1")==opening and select([beyond],"cap1")is None and
          select([opening,beyond],"cap2")==beyond,"budget accounting")
    print("mixed tariffs and vector caps verified")


if __name__=="__main__":
    small()
    if len(sys.argv)>1:
        overlap(*map(Path,sys.argv[1:]))
