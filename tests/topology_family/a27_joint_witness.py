"""Locate the verified tree in the actual named boxes, independently of menus."""
import json
from a15_d2_report import table
from a15_d2 import parts
from a24_joint_report import PUB,records
from a16_d2 import dataset,measurements,terminals,family
from a23_joint_mixed import check


def witness(data,out,ledger):
    src = data/'larch3-r21.e5SIe8JE/candidate/panels/validation/cold/d2/solution/witness.pb'
    plan = data/'larch3-A13-B13.Qmik1IPg/run/plan-d2'
    names,cols,_,_,identity = dataset(src,plan)
    cost,_,shown,_ = measurements(src,{s.encode():i for i,s in enumerate(names)},identity,cols)
    seeds = {j:family(len(names),r)for j,r in terminals(plan).items()}
    boxes = json.loads((data/'larch3-A19-B19.eMcgLgLA/d2/names.json').read_text())
    check(cost==493 and [b for b,(a,r,_)in seeds.items()if a<=shown and not r&shown]==[52],
          'unexpected witness location')
    check(set(map(int,boxes))==ledger.keys(),'changed panel')
    rows = []
    for b in sorted(ledger):
        row = boxes[str(b)]
        required,banned = set(row['required']),set(row['banned'])
        check(seeds[b][0]<=required and seeds[b][1]<=banned,'loosened condition')
        rows.append((b,len(required-shown),len(banned&shown),len(set(row['units'])-shown)))
    check([b for b,x,y,z in rows if x==y==0]==[52] and ledger[52]>0,'witness rejected')
    check((107,0,11,0) in rows,'witness no longer separated from 107')
    # A18's two constructed families borrow these 88 menus but relax the
    # bans. Check for an explicitly forbidden requirement in BOTH families.
    units = boxes['107']['units']
    bans = set(boxes['107']['banned'])
    wide = sum(units)
    source = {sum(1<<j for j,v in enumerate(units)if v&m==v)
              for m in shown if m&wide==m and not any(m&v==m for v in units)}
    masks = list(records(PUB/'A17-B17/d2-requirements.tsv'))
    def clade(r):
        return (int(r['high'])<<64)|int(r['low'])
    check({clade(r)for r in masks}==source,'new 107 chart order')
    a16 = source.copy()
    for x in sorted(source-{max(source)}):
        if max(map(len,parts(88,a16-{x}).values()))<=10:
            a16.remove(x)
    a17 = {clade(r) for r in masks if r['domain']=='meet' and int(r['kept'])}
    forbidden = {x for x in a16&a17 if sum(v for j,v in enumerate(units)if x>>j&1) in bans}
    check(forbidden,'no common exclusion of A18 optima')
    print('common ban of the A16 and A17 constructive charts',sorted(forbidden))
    table(out/'d2-witness.tsv','box missing_required displayed_banned missing_units',rows)


if __name__=='__main__':
    from a27_joint_report import records
    from pathlib import Path
    import sys
    data,out = map(Path,sys.argv[1:])
    witness(data,out,{int(r['box']):int(r['best'])for r in records(out/'d2-upper.tsv')
                      if r['box'].isdigit()})
