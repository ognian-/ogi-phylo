"""Intervene on each physical omission and follow its own donor proposals."""
from argparse import ArgumentParser
from collections import defaultdict
from pathlib import Path

from a15_founder import Experiment, check, parse, proper, table, tags
from a15_founder_native import digest, read
from t17_founder_starts import assignments
from t19_replan import literal_tree
from t20_live import ALL, argmax
from t20_menu import Quotes
from t21_acquire import TOOL, donor
from t21_menu import PINS, four, uncode

WAVES=8
MODES=("adaptive","fixed","scout")
RUN_FIELDS=("case mode method arm step start source source_price donor physical add price count key "
            "profile tbr work joins audit rules idle")


def get_donor(e,tool,source,out,memo,rows):
    """Reuse identical proposals, bill each stream for the complete call."""
    if source.key in memo:
        return memo[source.key]
    token=source.key.hex()
    folder=out/"donor"/token
    folder.mkdir(parents=True,exist_ok=True)
    literal=folder/"start.pb"
    e.export(source,literal)
    t,profile,tbr=donor(e,tool,literal,folder/"offer")
    check(e.score(t)<=e.score(source),"uphill native step")
    rows.append([token,e.score(source),t.key.hex(),e.score(t),profile,tbr,
                 digest(literal),digest(folder/"offer"/"witness.pb"),tags(proper(t))])
    memo[source.key]=t,profile,tbr
    return memo[source.key]


def execute(root,tool,out):
    check(digest(tool)==TOOL and (out/"lock.sha256").read_text()==assignments(out,PINS),
          "changed acquisition")
    (out/"execution.txt").write_text(digest(Path(__file__))+"\n"+digest(out/"lock.sha256")+"\n")
    e=Experiment(root)
    packets=defaultdict(dict)
    for r in read(out/"offers.tsv"):
        packets[r["case"]][r["method"]]=uncode(r["a"]),uncode(r["b"])
    informed={(r["case"],r["method"]):r for r in read(out/"choices.tsv")}
    seeds={(r["case"],r["arm"]):r for r in read(out/"pair.tsv")}
    steps,donors,witnesses,ablations=[],[],{},[]
    for start in read(out/"opens.tsv"):
        case=start["case"]
        base=uncode(start["rules"])
        tables=packets[case]
        payload={}
        for m,(x,y) in tables.items():
            for mode in MODES:
                if mode=="scout" and m!="uphill":
                    continue
                for arm,rights in zip(ALL,(frozenset(),x,y,x|y),strict=True):
                    payload[mode,m,arm]=rights
        control="adaptive",next(iter(tables)),"base"
        acquired={k:base for k in payload}
        startpair={arm:e.read(parse(seeds[case,arm]["clades"])) for arm in ALL}
        for arm,t in startpair.items():
            check(t.key.hex()==seeds[case,arm]["key"] and e.score(t)==int(seeds[case,arm]["price"]),
                  "modified scout")
        bills={k:[0]*5 for k in payload}
        final={}
        memo={}
        charts={}
        verified=defaultdict(set)
        stopped=set()
        for step in range(WAVES+1):
            notes={}
            idle=set()
            for k,rights in payload.items():
                mode,m,arm=k
                if step:
                    t=final[control if mode=="fixed" else k][0]
                    if mode=="scout" and step==1:
                        t=startpair[arm]
                    check(mode=="fixed" or literal_tree(t)<=acquired[k]|rights,"scout outside grammar")
                    # A proposal which added nothing and leaves exactly
                    # the same next source will repeat deterministically.
                    if k in stopped:
                        idle.add(k)
                        u=t
                        inc=0
                    else:
                        u,profile,tbr=get_donor(e,tool,t,out,memo,donors)
                        verified[e.score(u)].add(proper(u))
                        before=acquired[k]|rights
                        acquired[k]|=literal_tree(u)
                        inc=len((acquired[k]|rights)-before)
                        bills[k][0]+=profile
                        bills[k][1]+=tbr
                    notes[k]=[t.key.hex(),e.score(t),u.key.hex(),e.score(u),inc]
                else:
                    notes[k]=["-",0,"-",0,0]
            jobs={k:acquired[k]|v for k,v in payload.items()}
            needed={k:v for k,v in jobs.items() if v not in charts}
            if needed:
                res=argmax(tool,out,case+"-wave-"+str(step),e,needed)
                for k,v in res.items():
                    charts[jobs[k]]=v
            last=final
            final={k:charts[x] for k,x in jobs.items()}
            for k,(t,p,z,joins,work,a) in final.items():
                mode,m,arm=k
                verified[p].add(proper(t))
                if t.key not in witnesses:
                    witnesses[t.key]=[t.key.hex(),p,tags(proper(t))]
                if k not in idle:
                    bills[k][2]+=work
                    bills[k][3]+=joins
                    bills[k][4]+=a
                if not step:
                    source=informed[case,m]
                    f,c={"base":("base","count0"),"a":("left","countA"),
                         "b":("right","countB"),"both":("price","count")}[arm]
                    check((p,z)==(int(source[f]),int(source[c])),"purchase quote mismatch")
                else:
                    check(p<=last[k][1] and p<=notes[k][3],"worse than purchased donor")
                    origin=control if mode=="fixed" else k
                    if not notes[k][-1] and final[origin][0].key.hex()==notes[k][0]:
                        stopped.add(k)
                if arm=="base":
                    check((t.key,p,z)==(final[control][0].key,*final[control][1:3]),
                          "different control trajectory")
                steps.append([case,*k,step,start["base"],*notes[k],p,z,t.key.hex(),*bills[k],
                              len(jobs[k]),int(k in idle)])
        for k,(t,p,n,*_) in final.items():
            mode,m,arm=k
            if arm!="both":
                continue
            x,y=tables[m]
            tape=acquired[k]
            q=Quotes(e,tape)
            # The realized donor may itself supply an originally
            # purchased right. Omit only the remainder in this replay.
            proof=four(e,tape,x-tape,y-tape,q)
            check(tuple(proof[6:8])==(p,n),"held tape changed incumbent")
            ablations.append([case,mode,m,len(x-tape),len(y-tape),*proof,q.bill["joins"]])
        e.verify(verified)
        print("donors",case,len(memo),len(charts),flush=True)
        for name,head,rows in (
              ("runs",RUN_FIELDS,steps),
              ("donors","source price key after profile tbr start_pb witness_pb clades",donors),
              ("witnesses","key price clades",witnesses.values()),
              ("ablation","case mode method slotsA slotsB base count0 left countA right countB "
                          "price count joint reach audit",ablations)):
            table(out/(name+".tsv"),head,rows)


if __name__=="__main__":
    cli=ArgumentParser(description=__doc__)
    for x in ("root","tool","out"):
        cli.add_argument(x,type=Path)
    a=cli.parse_args()
    execute(a.root,a.tool,a.out)
