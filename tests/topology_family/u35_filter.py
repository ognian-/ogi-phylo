"""Retrospective partial-profile filter. Leave the primary walk and all its charts intact."""
from argparse import ArgumentParser
import os
from pathlib import Path
import subprocess
from campaign import table
from optimal import check
from u30_oracle import decode
from u30_run import rows
from u30_suffix import expand
from u31_check import ints, digest
from u31_windows import Local
from u32_center import orient
from u34_walk import CHARGES, TRIPLES
from u35_walk import solve, WORK, CLOCKS

HERE=Path(__file__).resolve().parent
FILTER="rows inserts queries columns lookups steps offered excluded"


def build(root):
    folder=root/"filter"
    folder.mkdir(exist_ok=True)
    source=(root/"u35_core.hpp").read_text()
    edits={
        "struct Bucket { Profile allowed{}; std::vector<const Cell*> values; };":
            '#include "u35_filter.hpp"',
        "for (auto z : w.values) {":"matches(w,x.p,cap-subtotal,[&](auto z) {",
        "root.count += arena[x.node].count*arena[z->node].count;\n                }\n            }":
            "root.count += arena[x.node].count*arena[z->node].count;\n                }\n            });"
    }
    for old,new in edits.items():
        check(source.count(old)==1,"old chart changed")
        source=source.replace(old,new)
    (folder/"u35_core.hpp").write_text(source)
    subprocess.run([os.environ.get("CXX","g++"),"-std=c++20","-O3","-march=native","-Wall","-Wextra","-Werror",
                    "-I",folder,"-I",HERE,HERE/"u35_native.cpp","-o",folder/"solver"],check=True)


def trial(root,r,mode,cap,limit):
    words=" ".join(format(v,"x") for v in [*r.tips.values(),r.above])
    p=subprocess.run([root/"filter/solver",TRIPLES],text=True,check=True,capture_output=True,
        env={**os.environ,"U34_CATALOG":str(root/"prices.bin")},
        input=f"{r.size} {r.width} {mode} {cap-r.offset} {limit} 0 {words}\n")
    header,*body=p.stdout.splitlines()
    z=dict(zip(("price count "+WORK+" rss "+CLOCKS).split(),map(int,header.split()),strict=True))
    bill=sum(z[k] for k in CHARGES.split())
    tag,*values=p.stderr.splitlines()[0].split()
    meter=dict(zip(FILTER.split(),map(int,values),strict=True))
    check(tag=="filter" and z["probes"]>=meter["queries"] and z["checks"]>=meter["rows"] and
          bill<=limit and bool(body)==bool(z["count"]),"guard receipt")
    dag=[]
    for row in body:
        j,m,n,v=row.split()
        dag.append((int(j),int(m),int(n),v))
    return z,bill,dag,meter


def run(root,out):
    evidence=[]
    clocks=[]
    raw=rows(root/"random/inputs.tsv")
    for x,label in zip(reversed(raw),reversed(rows(root/"verified-random.tsv")),strict=True):
        r=Local(x)
        best,count=ints(label,"optimum count")
        for arm in ("follow","restart","select"):
            z,=rows(root/"random"/r.name/arm/"runs.tsv")
            mode,cap,fee,extra=ints(z,"depth cap prefix extra")
            check(cap==r.price(decode(z["seed"],r.all)),"unknown cap")
            paid=fee+extra
            meta,prior,dag,_=solve(root,r,mode,cap,4096*r.quota)
            filt,bill,lines,stats=trial(root,r,mode,cap,4096*r.quota)
            check(lines==dag and (filt["price"],filt["count"])==(best,count)==
                  (meta["price"],meta["count"]),"changed derivation or score")
            check(meta["exact"]-filt["exact"]==stats["excluded"] and
                  prior+stats["queries"]+stats["rows"]==bill+stats["excluded"],"incorrect savings")
            ceiling=216*r.quota
            if z["complete"]=="0":
                names={orient(t,r.all+1) for t in expand(dag,str(len(dag)),2*r.all+1)}
                check(len(names)==count and all(r.price(t)==best for t in names) and
                      digest(names)==label["digest"],"fresh recovery")
                stop,cost,partial,_=trial(root,r,mode,cap,ceiling-paid)
                check((not partial and paid+bill>ceiling) or
                      (partial==dag and cost==bill and stop["count"]==count),"bad cutoff")
            evidence.append((r.name,arm,mode,ceiling,paid,cap,best,count,paid+prior,paid+bill,
                             int(paid+prior<=ceiling),int(paid+bill<=ceiling),*stats.values()))
            clocks.append((r.name,arm,*(v[k] for v in (meta,filt) for k in ("trace_cpu","trace_wall","rss"))))
            print(*evidence[-1],flush=True)
    table(out/"u35-filter.tsv","region arm depth ceiling paid cap best count reference filtered before after "+FILTER,evidence)
    table(out/"u35-filter-time.tsv","region arm ref_cpu ref_wall ref_rss cpu wall rss",clocks)


if __name__=="__main__":
    p=ArgumentParser(description=__doc__)
    p.add_argument("root",type=Path)
    p.add_argument("dest",type=Path)
    a=p.parse_args()
    build(a.root)
    run(a.root,a.dest)
