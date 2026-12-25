"""Check both reduction predicates, the final deletion sweeps and the payments."""
from argparse import ArgumentParser
from collections import defaultdict
from pathlib import Path
from campaign import table
from optimal import check
from u29_region import encode
from u30_oracle import decode
from u30_run import rows
from u31_check import ints
from u31_shrink import local
from u31_windows import Local
from u35_band import CASE, original
from u35_inputs import A34
from u35_reduce import FIELDS as INTRINSIC, sweep
from u35_stall import FIELDS as STALL, matches


def validate(data,root,dest):
    old=rows(data/A34/"unified/regression/inputs.tsv")
    prior={z["region"]:z for z in old}
    labels={z["region"]:ints(z,"price winners") for z in rows(root/"u35-oracles.tsv")}
    answers=[]
    for kind in ("stall","intrinsic"):
        paid=kind=="stall"
        fields=STALL if paid else INTRINSIC
        def name(z):
            return CASE if paid else z["region"]
        def holds(z):
            if paid:
                best,entry,count=ints(z,"optimum stall count")
                check(best<=entry and entry-best==int(z["gap"]),"score gap")
                ok=count==1 and entry-best==1 and int(z["component"])>1 and not int(z["exits"])
                check(int(z["held"])==ok,"lost gap")
            else:
                fee,cap,charge,ceiling,best=ints(z,"fee entry paid budget optimum")
                check(fee<=charge and best<=cap and int(z["winners"])>0,"invalid fees")
                ok=charge>ceiling and int(z["tight"])>ceiling
                check(int(z["holds"])==ok,"lost double refusal")
            return ok
        edits=defaultdict(list)
        for z in rows(root/("u35-stall-edits.tsv" if paid else "u35-edits.tsv")):
            edits[name(z),int(z["step"])].append(z)
        stages=defaultdict(list)
        for z in rows(root/f"u35-{kind}.tsv"):
            stages[name(z)].append(z)
        check(len(stages)==(1 if paid else 8),"reduction cohort")
        for key,chain in stages.items():
            src=original(data) if paid else prior[key]
            tips,sites=tuple(range(int(src["n"]))),tuple(range(int(src["width"])))
            for step,z in enumerate(chain):
                r=local(src,tips,sites)
                check((r.size,r.width,step,r.score)==ints(z,"n width step initial") and
                      encode(r.start)==z["start"] and
                      all([int(j)-1 for j in z[k].split(",")]==list(v)
                          for k,v in (("tips",tips),("sites",sites))),"wrong restriction")
                words=[format(v,"x").translate(str.maketrans("1248","ACGT")) for v in (r.above,*r.tips.values())]
                check(words==[z["ua"],*z["words"].split(",")],"changed alignment")
                trial=edits.pop((key,step),[])
                if not holds(z):
                    check(key=="test-11-20-2" and len(chain)==1 and not trial,"entry-only case")
                    break
                candidates=list(sweep(tips,sites))
                check(trial and len(trial)<=len(candidates),"missing sweep")
                for k,entry in enumerate(trial):
                    axis,index,x,y=candidates[k]
                    check(axis==entry["axis"] and (index+1,len(x),len(y))==ints(entry,"index n width"),
                          "different deletion")
                    if holds(entry):
                        check(k+1==len(trial) and step+1<len(chain) and
                              all(entry[f]==chain[step+1][f] for f in fields.split()),"incorrect selection")
                        tips,sites=x,y
                        break
                else:
                    check(len(trial)==len(candidates) and step+1==len(chain),"unfinished reduction")
                    if paid:
                        target=decode(z["winner"],r.all)
                        seed=decode(z["seed"],r.all)
                        component=[t for t in rows(root/"u35-stall-component.tsv") if int(t["step"])==step]
                        check(r.price(target)==int(z["optimum"])==r.price(seed)-1 and
                              (int(z["optimum"]),1)==ints(rows(root/"u35-stall-oracle.tsv")[0],"price winners") and
                              len(component)==int(z["component"]),"wrong plateau")
                        for obs in component:
                            t=decode(obs["name"],r.all)
                            check(r.price(t)==r.price(seed) and matches(t,target)==ints(obs,"clades rules"),"support")
                        answers.append((kind,key,step,r.size,r.width,len(trial),z["stall"],z["optimum"],1,
                                        z["component"],"-","-","-"))
                    else:
                        check(labels.pop(key)==ints(z,"optimum winners"),"independent labels")
                        answers.append((kind,key,step,r.size,r.width,len(trial),z["entry"],z["optimum"],z["winners"],
                                        "-",z["budget"],z["paid"],z["tight"]))
        check(not edits,"orphan trials")
    check(not labels and len(answers)==8,"lost final case")
    table(dest/"u35-minima.tsv","type region deletions n width neighbors cap best winners plateau limit paid ideal",answers)
    history=defaultdict(list)
    for z in rows(root/"u35-intervention-path.tsv"):
        key=z["origin"],z["allowance"],z["policy"]
        history[key].append(z)
    starts={"U34":original(data),"U35":next(z for z in rows(root/"random/inputs.tsv") if z["region"]==CASE)}
    for row in rows(root/"u35-interventions.tsv"):
        r=Local(starts[row["origin"]])
        prefix,bill,total,score,cap,entry=ints(row,"prefix paid total score cap entry")
        check(prefix<=bill<=total<=216*r.quota and score<=cap<=entry and
              r.price(decode(row["seed"],r.all))==cap and
              r.price(decode(row["origin_tree"],r.all))==entry,"wrong intervention")
        if row["origin"]=="U34":
            path=history[row["origin"],row["allowance"],row["policy"]]
            check(ints(path[-1],"paid score")== (bill,cap) and
                  all(int(t["step"])==j and int(t["paid"])-12*int(t["fresh"])==
                      (int(path[j-1]["paid"]) if j else 16128) for j,t in enumerate(path)),"debits")
    check(len(history)==6,"missing intervention")
    labels={(g,z["region"]):z for g in ("real","donor","random")
            for z in rows(root/g/"oracle.tsv")}
    budgets={(z["group"],z["region"],z["arm"]):z for z in rows(root/"u35-filter-controls.tsv")}
    full=rows(root/"u35-filter.tsv")
    check(len(labels)==84 and len(full)==108 and len(budgets)==252,"filter coverage")
    for z in full:
        ref,new,ceiling,index,probes,offered,excluded=ints(z,"reference filtered ceiling rows queries offered excluded")
        hit=budgets["random",z["region"],z["arm"]]
        check(0<=excluded<=offered and ref+index+probes-excluded==new and
              ints(z,"before after")==ints(hit,"before after")== (ref<=ceiling,new<=ceiling),"filter debit")
    for (group,name,arm),z in budgets.items():
        truth=labels[group,name]
        baseline,=rows(root/group/name/arm/"runs.tsv")
        spent,limit,complete,old=ints(z,"spent ceiling after before")
        check(arm in ("follow","restart","select") and spent<=limit and
              ints(z,"original before entry")==ints(baseline,"spent complete cap") and
              0<=old<=complete<=1 and int(z["count"])==complete*int(truth["count"]),"guard outcome")
        if complete:
            check(z["score"]==truth["optimum"],"guard price")
        if old:
            check(spent==int(z["original"])+int(z["rows"])+int(z["probes"])-int(z["excluded"]),
                  "guard accounting")
    print("checked reductions",len(answers),"neighbors",sum(z[5] for z in answers))


if __name__=="__main__":
    p=ArgumentParser(description=__doc__)
    for name in ("data","root","dest"):
        p.add_argument(name,type=Path)
    a=p.parse_args()
    validate(a.data,a.root,a.dest)
