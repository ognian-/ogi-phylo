"""Reconcile wave-19 caps, wave-20 signed indicators and exclusions in their own units."""
from argparse import ArgumentParser
from collections import Counter
from pathlib import Path
from tempfile import TemporaryDirectory
from a19_repack import table
from a25_balance import key, require, rows, unique
from a26_balance import check_leaves
from a27_budget import PREV,summaries

STAGES = ['A26','queue','base','lift','chain','reserve','follow','moment','original_tail','licensed','tail','blocks','soft']
PRICES = ['eighths'+str(j) for j in (4,5,6,7,8)]


def exposures(moment,old):
    base = unique(moment/'events.tsv')
    trial = unique(moment/'trial.tsv')
    keys = sorted(old,key=lambda k:(-old[k],k))
    require(list(base)==keys==list(trial),'changed moment population')
    caps = []
    for field in PRICES:
        caps.append({})
    for n,k in enumerate(keys,1):
        r = base[k]
        amount = int(r['upper'])
        raw,level = int(r['partition']),int(r['threshold'])
        readings = [int(r[x]) for x in PRICES]
        require(int(r['rank'])==n==int(trial[k]['rank']) and int(r['incoming'])==old[k],
                'changed original exposure')
        require(raw>=0 and level>=0 and raw>>level==amount==min(readings)
                and amount>=0 and int(r['scale'])==4+readings.index(amount),'wrong exposure price')
        for d,v in zip(caps,readings,strict=True):
            d[k] = min(v,old[k])
    first = {k:min(d[k] for d in caps) for k in keys}
    hist,licensed,best = first.copy(),first.copy(),first.copy()
    selected = sorted(keys,key=first.get,reverse=True)[:64]
    extra = unique(moment/'d10-targets.tsv')
    other = unique(moment/'residual'/'trial.tsv')
    require(list(extra)==selected==list(other),'wrong residual order')
    entries = iter(rows(moment/'d10-tails.tsv'))
    for i,k in enumerate(selected,1):
        x = extra[k]
        require(int(x['position'])==i and x['rank']==base[k]['rank']==other[k]['rank']
                and x['incoming']==base[k]['incoming'] and x['exponential']==base[k]['upper'],
                'unmatched address')
        for tag in ('original','licensed'):
            choices = []
            for scale in (8,16):
                event = next(entries)
                require(key(event)==k and int(event['position'])==i and event['rank']==x['rank']
                        and event['bank']==tag and int(event['scale'])==scale,'incorrect tail trial')
                if event['tail']!='-':
                    choices.append(int(event['tail']))
            require(x[tag+'_tail']==(str(min(choices)) if choices else '-'),'uncharged tail')
        def change(v,field):
            return v if x[field]=='-' else min(v,int(x[field]))
        hist[k] = change(first[k],'original_tail')
        licensed[k] = change(hist[k],'licensed_moment')
        best[k] = change(licensed[k],'licensed_tail')
        require(0<=best[k]==int(x['best']),'incorrect residual bound')
    require(next(entries,None) is None,'unaccounted tail')
    return caps,first,hist,licensed,best


def blocks(moment,old,prices,soft=False):
    coupled = prices.copy()
    before = sorted(prices,key=lambda k:(-old[k],k))
    selected = sorted(before,key=lambda k:-prices[k])[:96]
    verified = unique(moment/('d10-soft.tsv' if soft else 'd10-block-events.tsv'))
    trials = unique(moment/('soft-prices.tsv' if soft else 'block-prices.tsv'))
    require(list(verified)==list(trials)==selected,'wrong block population')
    for z,k in enumerate(selected,1):
        x = verified[k]
        require(int(x['position'])==z and before[int(x['rank'])-1]==k and
                trials[k]['rank']==x['rank'] and int(x['before'])==prices[k] and
                x['pivots']==trials[k]['pivots'],'wrong block trial')
        v = min(prices[k],int(x['exponential']))
        if x['tail']!='-':
            v = min(v,int(x['tail']))
        require(0<=v==int(x['best']),'incorrect block limit')
        coupled[k] = v
    return coupled


def assemble(root,data,out):
    old,arithmetic = summaries(root,data,out)
    boxes = sorted({k[0] for k in old})
    def total(group,b):
        return sum(m for k,m in group.items() if k[0]==b)
    address = {k:'-' for k in old}
    series = [old,arithmetic]
    mode = root.parent/'modes'
    for tag in ('base','lift','chain','reserve'):
        live = series[-1].copy()
        drop = set(unique(mode/(tag+'-excluded.tsv')))
        if tag=='reserve':
            # This receipt includes every deep LP closure as well.
            chain = {k for k in address if address[k]=='chain'}
            require(chain<=drop,'missing deep exclusion')
            drop -= chain
        for k in drop:
            require(k in address and address[k]=='-','duplicate or unscoped exclusion')
            live[k] = 0
            address[k] = tag
        series.append(live)
    closed = unique(mode/'excluded.tsv')
    require(closed.keys()=={k for k in old if address[k]!='-'},'unmatched exclusion')
    live = series[-1].copy()
    for k in unique(mode/'follow'/'excluded.tsv'):
        require(k in address and address[k]=='-','extra exclusion out of scope')
        live[k] = 0
        address[k] = 'follow'
    series.append(live)
    all_scales,first,hist,licensed,tails = exposures(root.parent/'moment',old)
    coupled = blocks(root.parent/'moment',old,tails)
    best = blocks(root.parent/'moment',old,coupled,soft=True)
    for d in (first,hist,licensed,tails,coupled,best):
        series.append({k:min(v,d[k]) for k,v in series[-1].items()})
    final = series[-1]
    require(all(v>=0 for v in final.values()),'negative upper')
    leaves = unique(root/'origins-20.tsv')
    children = Counter()
    for x,r in leaves.items():
        parent = (*x[:2],r['origin'])
        require(parent in old,'changed parent')
        children[parent] += 1
    table(out/'d10-boxes.tsv','box roots children positive '+' '.join(STAGES)+
          ' moment_alone best_alone effective',
          ((b,sum(k[0]==b for k in old),total(children,b),sum(bool(v) for k,v in final.items() if k[0]==b),
            *(total(d,b) for d in series),total(first,b),total(best,b),total(final,b)) for b in boxes))
    # Reconstruct the physical counts from signs, separately from all scalar limits.
    table(out/'d10-physical.tsv','box effective',((b,total(arithmetic,b)) for b in boxes))
    check_leaves(data/PREV/'leaves-19.tsv',root,arithmetic,20,'+',out/'d10-physical.tsv')
    table(out/'d10-frontier.tsv','stage parents children boxes effective',
          ((name,sum(v>0 for v in d.values()),sum((1 if name=='A26' else children[k]) for k,v in d.items() if v),
            len({k[0] for k,v in d.items() if v}),sum(d.values()))
           for name,d in zip(STAGES,series,strict=True)))
    def measures(tag,d):
        return (tag,sum(v<old[k] for k,v in d.items()),sum(not v for v in d.values()),
                len({k[0] for k,v in d.items() if v}),sum(d.values()),
                sum(min(series[6][k],v) for k,v in d.items()))
    table(out/'d10-exposure.tsv','policy improved excluded open_boxes alone with_other_proofs',
          [measures(tag,d) for tag,d in zip(PRICES+['minimum','original_tail','licensed','tail','blocks','soft'],
                                           all_scales+[first,hist,licensed,tails,coupled,best],strict=True)])
    table(out/'d10-attribution.tsv','method parents original arithmetic exponential best',
          ((tag,sum(v==tag for v in address.values()),
            *(sum(d[k] for k,x in address.items() if x==tag) for d in (old,arithmetic,first,best)))
           for tag in ('base','lift','chain','reserve','follow','-')))
    # A numeric parent cap can be charged only once, on the sum of all of
    # its surviving children. Nothing here changes the signed coefficients.
    table(out/'limits.tsv','box piece path children original arithmetic closed exposure effective',
          ((*k,children[k],old[k],arithmetic[k],address[k],best[k],final[k]) for k in sorted(old)))
    require(sum(final.values())<=min(sum(arithmetic.values()),sum(best.values())),'missed a proof')
    print('d10 candidate factor',sum(old.values())/sum(final.values()) if any(final.values()) else 'empty',
          'remaining parents',sum(bool(m) for m in final.values()),'boxes',len({k[0] for k,m in final.items() if m}))


if __name__=='__main__':
    p = ArgumentParser(description=__doc__)
    p.add_argument('root',type=Path)
    p.add_argument('data',type=Path)
    p.add_argument('--check',action='store_true')
    a = p.parse_args()
    if a.check:
        with TemporaryDirectory() as tmp:
            assemble(a.root,a.data,Path(tmp))
            for f in Path(tmp).iterdir():
                require(f.read_bytes()==(a.root/f.name).read_bytes(),'changed '+f.name)
    else:
        assemble(a.root,a.data,a.root)
