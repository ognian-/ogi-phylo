"""Independent stage debits and permission checks on the two frozen grammars."""
from collections import Counter
from pathlib import Path
import sys
from optimal import check
from c36_tables import rows
from c37_debits import verify,accounts
from c38_sources import A37
from a38_proof import PANEL,BUDGET,SPLITS,incoming,init
from a38_d6 import previous,TASKS
from b38_witness import validate


def support(data,large):
    for tag,base in [('B37',data/A37),('B38',large)]:
        summary=large/f'replies/test-{tag}'
        validate(summary,summary,True)
        live=rows(summary/'access.tsv')
        old=rows(base/'replies/trim.tsv')[0]
        if tag=='B37':
            check(int(old['free'])==int(old['reached'])+1 and int(old['above'])==1,
                  'lost free unreachable control')
        for q,z in zip(rows(base/f'replies/{tag}/flow.tsv'),live,strict=True):
            check(q['stage']==z['stage']and z['free']==old['free'] and
                  int(q['active'])==int(z['active'])==int(z['reached'])+int(z['dead'])and
                  int(q['rights'])==int(z['paid'])==int(z['usable'])+int(z['dormant']) and
                  int(q['added'])==int(z['added']),'wrong visibility')
        check(live[0]['reached']==old['reached'] and live[1]['stage']=='P1','missing grant')
        prior={r['stage']:r for r in rows(summary/'reuse.tsv')}
        results=rows(summary/'witness.tsv')
        for q in rows(summary/'witness-total.tsv'):
            fields=('scope','base','quota')
            sums=Counter()
            stages=set()
            for r in results:
                if any(r[k]!=q[k]for k in fields):continue
                stage=r['stage']
                check(stage not in stages,'duplicated payment')
                stages.add(stage)
                p=prior[stage]
                x={k:int(v)for k,v in r.items()if k not in fields and k!='stage'}
                check(x['changed']==int(p['changed'])>=x['proved'] and
                      x['unchanged']==int(p['unchanged'])>=x['certain'] and
                      x['cells']==int(p['cells'])==x['reprice_clade']+x['safe_cells']
                      ==x['reprice_dense']+x['reusable'] and
                      0<=x['safe_cells']<=x['reusable']==int(p['saved_cells']) and
                      0<=x['proved_cells']<=x['changed_cells']<=x['reprice_dense'],'false credit')
                sums.update(x)
            check(stages=={s for s in prior if q['scope']=='all'or s.startswith('P')and int(s[1:])>=3}
                  and all(int(q[k])==v for k,v in sums.items()),'wrong chronology')


def main(mode,data,raw,large):
    if mode=='accounts':
        accounts(data,raw,large,A37,38,False)
    else:
        check(mode=='check','mode')
        verify(data,raw,large,A37,38,previous,TASKS,PANEL,BUDGET,SPLITS,incoming,init)
    support(data,large)


if __name__=='__main__':
    main(sys.argv[1],*map(Path,sys.argv[2:]))
