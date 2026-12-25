"""Independent grading. Graft every distinct returned physical name.

Check the full physical move charges via restriction and insertion rather
than the walk's direct subtree replacement. The input labels are read here
only after the chart and its payments have been recorded.
"""
from argparse import ArgumentParser
from pathlib import Path
from campaign import table
from optimal import check
from u29_region import encode, volume
from u30_oracle import decode
from u30_run import rows
from u30_walk import Engine
from u31_check import ints
from u31_windows import Local
from u32_check import move_set
from u32_inputs import boundary
from u32_support import support, signature
from u33_check import graft
from u34_check import names
from u34_walk import CHARGES
from u35_inputs import GROUPS, donors, windows, fresh
from u35_walk import sequence, continuation, solve, depth, RECEIPTS


def prefix(r):
    e=Engine(r,False)
    _,state=e.execute("P")
    b=e.boards["P"]
    paid={t:r.price(t) for t in e.seen}
    scans=[]
    for _ in range(3):
        if b.score==state.lower:
            break
        t=b.best
        scans.append((None,)*4+(encode(t),))
        before=b.score
        for x in move_set(t)-paid.keys():
            paid[x]=r.price(x)
            b.admit(x,paid[x])
        if b.score==before:
            break
    return paid,b.best,scans


def records(root,group,r,arm):
    folder=root/group/r.name/arm
    out=[]
    for name in RECEIPTS:
        data=rows(folder/(name+".tsv"))
        check(all((z["group"],z["region"],z["arm"])==(group,r.name,arm) for z in data),"case address")
        if name not in ("moves","dag"):
            z,=data
            out.append(z)
        else:
            out.append(data)
    return out


def graph(data):
    return tuple((*ints(v,"node mask count"),v["edges"]) for v in data)


def inspect(r,lines,witness,price,count,known):
    heads=str(len(lines))
    check(lines[-1][1:3]==(2*r.all+1,count),"wrong full tree count")
    if lines not in known["graphs"]:
        names(r,lines,price,count,known)
        known["graphs"].add(lines)
    freq=support(lines,heads,r.all+1)
    check(freq==known["freq"] and (not witness or witness in known["names"]),"wrong support or name")
    return signature(*freq)


def charges(r,arm,z,c,clocks,lines,moves,best,count):
    mode=depth(r,arm)
    fee,extra,total,entry,cap,value=ints(z,"prefix extra spent entry cap score")
    bill=sum(ints(c,CHARGES))
    check(mode==int(z["depth"]) and fee==r.size*int(z["dictionary"]) and
          extra==r.size*int(z["new_prices"])<=18*r.quota and
          fee+extra+bill==total<=216*r.quota and
          r.lower<=best<=value<=cap<=entry<=r.score and
          r.price(decode(z["witness"],r.all))==value and r.price(decode(z["seed"],r.all))==cap,
          "incorrect debit or price")
    check(len(moves)==int(z["steps"]) and
          (not moves or ints(moves[-1],"extra best")== (extra,cap)) and
          (moves or extra==0) and bool(moves)==(arm in ("follow","restart")),"continuation ledger")
    check(int(z["complete"])==bool(lines) and
          int(z["proven"])==bool(lines or int(c["empty"]) or value==r.lower) and
          (not int(z["proven"]) or value==best),"wrong proof")
    if lines:
        clades,rules=support(lines,str(len(lines)),r.all+1)
        check(value==best and int(z["count"])==count and signature(clades,rules)==z["signature"] and
              ints(z,"clades rules visits")== (len(clades),len(rules),len(lines)+r.size+
                  sum(line[3].count("/") for line in lines)),"returned trace")
    else:
        check(value==cap and z["signature"]=="-" and
              not any(ints(z,"count visits rules clades")),"partial publication")
    if int(c["empty"]):
        check(arm=="strict" and cap==best and 0<=int(c["proof_fee"])<=bill,"bad strict exclusion")
    if arm=="strict" and cap==best and lines:
        check(int(c["empty"]),"no equality recovery")
    if moves:
        for i,v in enumerate(moves):
            check(int(v["stop"])==0 or i==len(moves)-1,"continued after refusal")
    for kind in ("cpu","wall"):
        a,b,d,f=ints(clocks,f"prefix_{kind} search_{kind} {kind} support_{kind}")
        check(0<=a<=b<=d<=f,"nonmonotone clock")
    check(int(clocks["native_rss"])>0 and int(clocks["python_rss"])>0,"resident memory")


def grade(root,data,group):
    tests,receipts=[],[]
    raw=rows(root/group/"inputs.tsv")
    labels=rows(root/group/"oracle.tsv")
    source={"real":lambda:windows(data),"donor":lambda:donors(data,receipts),"random":fresh}[group]()
    for i,(row,original,truth) in enumerate(zip(raw,source,labels,strict=True)):
        r=Local(row)
        best,count=ints(truth,"optimum count")
        physical=group!="random"
        obs=boundary(original) if physical else original
        check(tuple(map(str,obs))==tuple(row.values()) and r.name==truth["region"] and
              0<count<=int(truth["tested"])<=int(truth["total"])==volume((r.all,)) and
              r.lower<=best<=int(truth["cap"])<=r.score,"independent problem")
        if not physical or not i%2:
            known={"graphs":set()}
            if physical:
                known["graft"]=graft(original)
        paid,seed,scans=prefix(r)
        completed=proved=recovered=0
        for arm in sequence(group,i):
            z,c,clocks,dag,moves=records(root,group,r,arm)
            lines=graph(dag)
            charges(r,arm,z,c,clocks,lines,moves,best,count)
            check(ints(z,"dictionary entry")== (len(paid),paid[seed]),"different PR")
            if arm in ("follow","restart"):
                prices=paid.copy()
                result,cost,history=continuation(r,arm,prices,seed,scans,move_set)
                check((cost,prices[result])==ints(z,"extra cap") and encode(result)==z["seed"] and
                      [tuple(map(str,x)) for x in history]==[tuple(x.values())[3:] for x in moves],
                      "neighborhood mismatch")
            else:
                check(z["seed"]==encode(seed),"changed PR seed")
            proved+=int(z["proven"])
            if lines:
                check(inspect(r,lines,z["witness"],best,count,known)==z["signature"],"wrong counts")
                completed+=1
        # A refusal does not license a grammar. Only if every transaction
        # refused do we need a separate large-budget fill to check the family.
        if not completed:
            meta,used,lines,_=solve(root,r,depth(r,"select"),paid[seed],4096*r.quota)
            check(meta["price"]+r.offset==best and meta["count"]==count,"recovery")
            inspect(r,tuple(lines),None,best,count,known)
            recovered=used
        tests.append((group,r.name,r.panel,r.size,int(original.fresh) if physical else "-",best,count,
                      len(sequence(group,i)),completed,proved,recovered,known["sha256"]))
        print(*tests[-1][:-1],flush=True)
    if group=="donor":
        check([tuple(map(str,x)) for x in receipts]==[tuple(z.values())
              for z in rows(root/"u35-conditions.tsv")],"pregrant identity")
    table(root/("verified-"+group+".tsv"),
          "group region panel n fresh optimum count runs complete proven recovery digest",tests)


if __name__=="__main__":
    p=ArgumentParser(description=__doc__)
    p.add_argument("data",type=Path)
    p.add_argument("root",type=Path)
    p.add_argument("group",choices=GROUPS)
    a=p.parse_args()
    grade(a.root,a.data,a.group)
