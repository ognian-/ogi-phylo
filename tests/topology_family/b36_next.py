"""Select the next pair and crossing menu without assigning any new certification."""
from pathlib import Path
import sys
from unittest.mock import patch
from optimal import check
from b20_distance_report import records,emit
from b29_distance_report import table
from b36_distance import ANCHORS,HERE,PICKS,build,card,call
import b35_distance_screen as screen


def labels(out,picks,anchors):
    current,future = [table(out/(s+'-candidates.tsv')) for s in ('U','V')]
    target = []
    for i in anchors:
        j, = [j for j,v in future.items() if all(v[k]==current[i][k] for k in ('mask','inside'))]
        target.append(j)
    blocked = sum(future[i]['mask']for i in target)
    live = {i:x['mask'] for i,x in future.items() if not blocked&x['mask']}
    groups = []
    for i in picks[:2]:
        candidates = [j for j,x in live.items() if current[i]['mask']&x]
        g = next((j for j in candidates if all(live[j]&live[k]for k in candidates)),None)
        check(g is not None,'no central span')
        groups.append(g)
    return tuple(target),tuple(groups),future


def prepare(out,grammar,picks=PICKS,anchors=ANCHORS):
    prefix = out/f'batch/{picks[-1]}-all.tsv'
    args = [prefix,card(prefix),grammar,card(grammar)]
    call(out/'V-candidates.tsv',[out/'menu',*args])
    ids,seeds,menu = labels(out,picks,anchors)
    (out/'anchors.txt').write_text(''.join(f'V {i} {menu[i]["image"]}\n' for i in ids))
    build(out,HERE/'b29_distance_cost.cpp','cost')
    build(out,HERE/'b33_distance_joint.cpp','joint')
    call(out/'V-costs.tsv',[out/'cost',*args,out/'V-candidates.tsv',
                           *(str(z) for i in ids for z in (i,menu[i]['image']))])
    call(out/'V-interactions.tsv',[out/'joint',*args,out/'V-costs.tsv',*map(str,seeds),out/'anchors.txt','V'])


def report(out,verify=True,picks=PICKS,anchors=ANCHORS):
    ids,seeds,_ = labels(out,picks,anchors)
    prefix = out/f'batch/{picks[-1]}-all.tsv'
    replay = screen.replay
    def audit(unused,*args):
        replay(prefix,*args)
    with patch.multiple(screen,anchors=lambda *_:ids,seeds=lambda *_:seeds,replay=audit):
        results = screen.prepare(out,None,'V',verify=verify)
    results['selected'] = records(out/'V-selected.tsv')
    if not verify:
        for name,rows in results.items():
            emit(out/f'V-{name}.tsv',rows)
    else:
        for name,rows in results.items():
            check(records(out/f'V-{name}.tsv')==[{k:str(v) for k,v in r.items()} for r in rows],
                  'incorrect optional projection')
    return results


if __name__=='__main__':
    out = Path(sys.argv[1])
    if len(sys.argv)>2:
        prepare(out,Path(sys.argv[2]))
        report(out,False)
    report(out)
