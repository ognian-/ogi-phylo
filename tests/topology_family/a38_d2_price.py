"""Quote every arm and reconcile the structural split and all refusals."""
from collections import Counter
import json
from pathlib import Path
import sys
from optimal import check
from a15_d2_report import table
from a24_d2_verify import packed
from a35_d2 import records,solve_four
from a38_d2_pendant import divide
from a38_d2_screen import panels,original


def run(data,out,tool,verify=False):
    charts=out/'charts'
    fragments=out/'parts'
    for r,limit in zip(records(out/'d2-attempts.tsv'),(2560<<20,16<<30),strict=True):
        check((r['query'],r['status'],int(r['limit']))==('u11-1-a','memory',limit)and
              0<int(r['bytes'])<=limit and 0<int(r['work'])and 0<int(r['nanoseconds'])and
              not (out/(r['query']+'.json')).exists(),'incorrect control')
    charges=[]
    all_calls=[]
    parts=[]
    fragments.mkdir(parents=True,exist_ok=True)
    charts.mkdir(parents=True,exist_ok=True)
    rows=iter(records(out/'d2-native.tsv')) if verify else None
    for arm,t,kind,cuts in panels(data,out):
        name=f'{arm}-{t}-{kind}'
        costs=[]
        keep=[]
        for part,raw in divide(original(data,arm,cuts)):
            y=fragments/f'{name}-{part}.json'
            for limit in (2560<<20,16<<30):
                v=raw.split()
                v[1]=str(limit)
                if verify:
                    trial=next(rows)
                    status=trial['status']
                    row=(y.stem,status,*(int(trial[k])for k in ('work','bytes','nanoseconds')))
                    check(trial['query']==y.stem and int(trial['limit'])==limit and
                          status in ('ok','memory'),'changed query')
                else:
                    check(not y.exists(),'stale native part')
                    row=solve_four(tool,' '.join(v)+'\n',(),y)
                check(min(row[2:])>0 and row[3]<=limit,'storage ceiling')
                costs.append(row)
                all_calls.append((*row,limit))
                if not verify:
                    table(out/'d2-native.tsv','query status work bytes nanoseconds limit',all_calls)
                if row[1]=='ok':
                    keep.append(packed(y))
                    break
                check(row[1]=='memory' and limit<16<<30 and not y.exists(),'refused projection')
        whole=keep[0]
        used=keep[1]if len(keep)>1 else Counter()
        check(not used-whole,'excluded a missing bin')
        total=whole-used
        parts.append((name,len(keep),len(whole),len(used),sum(whole.values()),sum(used.values()),
                      sum(total.values())))
        file=charts/f'{name}.json'
        if verify:
            check(packed(file)==total,'lost reference cherry')
        else:
            file.write_text(json.dumps([[*k,v]for k,v in sorted(total.items())])+'\n')
        charges.append((name,'ok',sum(r[2]for r in costs),max(r[3]for r in costs),sum(r[4]for r in costs)))
    if verify:check(next(rows,None)is None,'extra trials')
    for key,fields,values in [('cost','query status work bytes nanoseconds',charges),
                              ('pendant','query parts bins removed_bins total removed kept',parts)]:
        path=out/f'd2-{key}.tsv'
        if verify:
            check([dict(zip(fields.split(),map(str,r),strict=True))for r in values]==list(records(path)),
                  'incorrect '+key)
        else:
            table(path,fields,values)


if __name__=='__main__':
    data,out=map(Path,sys.argv[1:3])
    if sys.argv[3]=='check':run(data,out,None,True)
    else:run(data,out,Path(sys.argv[3]))
