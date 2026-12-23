"""Fresh T26.2 confirmation. This stage sees only the opening receipts."""
from collections import Counter
import json
from pathlib import Path
import sys

from a15_founder import check,table
from a15_founder_native import digest
from t19_replan import literal_tree
from t20_menu import encode
from t25_response_acquire import Physical,writepins,checkpins
from t26_response_core import HERE,conditional,summary,units,bits
import t26_live

SEED=48101
MODELS=('uniform','first','reverse','missing','merit','direct','source')
CODE=('t26_response_confirm.txt','t26_response_predict.py','t26_response_core.py',
      't26_live.py','t26_packets.py','t25_response_acquire.py')
FILES=('input.sha256','code.sha256','forecast.json','forecast.tsv')


def quote(e,base,options):
    bill=Counter()
    background=conditional(e,base,(),bill)
    records=[summary(e,base,p,background,bill)[0] for p in options]
    return background,records,units(e,bill)


def value(rec):
    return [-rec['score'],rec['extra']]


def predict(e,folder,g):
    _,menu,t,_,_,first=t26_live.load(e,folder,g)
    base=menu-first
    active=literal_tree(t)
    extra=active-base
    check(extra<=first,'source rights')
    rights=t26_live.packets(e,folder,g)[:8]
    check((rights and first==rights[0]) or (not rights and not first),'selector drift')
    check(len(set(rights))==len(rights) and not any(base&r for r in rights),'mixed rights')
    a,old,fee=quote(e,base,rights)
    _,granted,charge=quote(e,base|active,rights)
    scores=[]
    for j,(r,b,c) in enumerate(zip(rights,old,granted,strict=True)):
        if not j:check(b['score']==e.score(t),'wrong source score')
        m=a[0]-b['score']+.25*bits(b['extra'])/max(1,bits(b['count']))
        scores.append(dict(uniform=0,first=-j,reverse=j,missing=-len(active&r),
                           merit=round(m,10),direct=value(b),source=value(c)))
    return dict(group=g,base=encode(base),options=[encode(r) for r in rights],
                tree=t.key.hex(),claimed=encode(extra) or '-',scores=scores,direct=fee,
                source=charge+len(active)*((e.n+63)//64))


def lock(archive,folder):
    checkpins(archive,archive/'forecast.sha256')
    checkpins(HERE,archive/'code.sha256')
    checkpins(folder,archive/'input.sha256')


def freeze(root,folder,dest):
    t26_live.START=SEED
    dest.mkdir(exist_ok=True,parents=True)
    check(not (dest/'forecast.sha256').exists(),'closed confirmation')
    check((folder/'opening.sha256').read_text()==t26_live.seal(folder),'unsealed opening')
    (dest/'input.sha256').write_text(writepins(folder,['opening.sha256']))
    (dest/'code.sha256').write_text(writepins(HERE,CODE))
    e=Physical(root,'d10')
    frames=[predict(e,folder,g) for g in range(10)]
    (dest/'forecast.json').write_text(json.dumps(frames,sort_keys=True,separators=(',',':'))+'\n')
    rows=[]
    for r in frames:
        for j,s in enumerate(r['scores']):
            rows.append([r['group'],j,s['missing'],s['merit'],*s['direct'],*s['source']])
    table(dest/'forecast.tsv','group packet missing merit direct_neg_price direct_extra '
          'source_neg_price source_extra',rows)
    (dest/'forecast.sha256').write_text(writepins(dest,FILES))
    print('T26 source confirmation',len(rows),digest(dest/'forecast.sha256'),flush=True)


if __name__=='__main__':
    root,campaign=(Path(x).resolve() for x in sys.argv[1:3])
    freeze(root,campaign/'confirmation',campaign/'response/confirmation')
