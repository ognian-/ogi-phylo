"""B37 named changes and refreshed licensed images, using V as local origin."""
from pathlib import Path
import sys
from optimal import check
from b36_distance import prepare,frontiers,mixed,card,rows,hashed,total
from b36_delta import compile_delta,verify
from b36_price import compile_price
from b36_next import prepare as future,report,labels,records,screen
from unittest.mock import patch
import b36_next
from c37_sources import A36,PUB

PICKS=(9770,36314,36683,37041)
ANCHORS=(1949,11485,43716)
ORIGIN=40654


def inputs(data,number,previous,origin,picks,anchors):
    src=data/previous
    prev=number-1
    base=src/f'distance/batch/{origin}-all.tsv'
    enc=src/'enrichment'
    grammar=enc/'full/restricted.tsv'
    prior=PUB/f'A{prev}-B{prev}'
    pins={q['file']:q['sha256']for q in rows(prior/f'b{prev}-enrich-pins.tsv')}
    before,=rows(prior/'d10-distance-union.tsv')
    current,=rows(prior/f'b{prev}-enrich-result.tsv')
    step,=filter(lambda q:q['branch']=='batch'and int(q['state'])==origin,
                 rows(prior/'d10-distance-stages.tsv'))
    check(card(base)==step['after']and hashed(grammar)==pins['full/restricted.tsv']
          and total(enc)==card(grammar)==current['total'] and not int(current['lost'])
          and int(current['common'])==int(before['trees'])+int(before['uncertified_at_three']),
          'wrong previous chart')
    candidates={int(q['state']):q for q in rows(src/'distance/V-candidates.tsv')}
    used=[]
    for j,key in enumerate(picks+anchors):
        item=candidates[key]
        check(int(item['full'])>int(item['inside']),'no gain')
        m=int(item['mask'],16)
        for k,r in enumerate(used):
            check(bool(m&r and m&~r and r&~m) if 0<k<j<4 else not m&r,
                  'not the intended crossing panel')
        used.append(m)
    return grammar,base


def orient(out,verify,picks,anchors):
    """Put the small family on the explicit side without changing its cells."""
    def ordered(*args):
        ids,(a,b),menu=labels(*args)
        return ids,(b,a),menu

    def transpose(path):
        values=records(path)
        if path.name=='V-interactions.tsv':
            for v in values:
                v['left'],v['right']=v['right'],v['left']
        return values

    with patch.object(b36_next,'labels',ordered),patch.object(screen,'records',transpose):
        return report(out,verify,picks,anchors)


def measure(number,previous,origin,picks,anchors,out,data,mode,*args):
    if mode=='prepare':
        prepare(out,data,*inputs(data,number,previous,origin,picks,anchors),picks,anchors)
    elif mode=='compile':
        compile_price(out)
        compile_delta(out)
    elif mode=='delta':
        for k in args or anchors:
            verify(out,data,int(k),picks)
    elif mode=='next':
        if args:
            future(out,Path(args[0]),picks,anchors)
            orient(out,False,picks,anchors)
        orient(out,True,picks,anchors)
    else:
        branch,*states=args
        ids=list(map(int,states))
        check(branch in ('duo','batch'),'unknown branch')
        if mode=='frontiers':
            frontiers(out,data,branch,ids or anchors)
        elif mode=='anchors':
            mixed(out,data,branch,ids or anchors,True)
        elif mode=='literal':
            mixed(out,data,branch,ids or (picks[:2] if branch=='duo' else picks[2:]),False)
        else:
            raise ValueError(mode)


if __name__=='__main__':
    out,data=map(Path,sys.argv[1:3])
    measure(37,A36,ORIGIN,PICKS,ANCHORS,out,data,*sys.argv[3:])
