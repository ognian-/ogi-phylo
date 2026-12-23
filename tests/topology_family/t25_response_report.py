"""Held donor quality, pairwise observability and exact tariff regions."""
from collections import Counter, defaultdict
from fractions import Fraction as Q
from itertools import combinations
from math import log2
from pathlib import Path
import sys

from a15_founder import check,table
from a15_founder_native import read
from t25_response_acquire import HERE, cases, checkpins, writepins
from t25_response_fit import BILLS,GROUP

FILES=('results','endpoints','rates','cells','menus','collisions','pairs')
VERTICES=((Q(0),Q(0)),(Q(1),Q(0)),(Q(0),Q(1)))
FEE=('tbr','profile','grammar')


def cost(xy,b):
    x,y=xy
    return x*b[0]+y*b[1]+(1-x-y)*b[2]


def cell(fees,k):
    """Clip a rational triangle against all alternatives, retaining ties."""
    poly=list(VERTICES)
    for b in fees:
        if not poly: break
        new=[]
        def gap(pt): return cost(pt,k)-cost(pt,b)
        for a,t in enumerate(poly):
            s=poly[a-1]
            u,v=gap(s),gap(t)
            if u*v<0: new.append(tuple(x+(y-x)*u/(u-v) for x,y in zip(s,t)))
            if v<=0: new.append(t)
        poly=new
    for pt in poly:
        check(min(pt)>=0 and sum(pt)<=1 and cost(pt,k)==min(cost(pt,b) for b in fees),
              'unsupported cell')
    share=sum((poly[j-1][0]*v-poly[j-1][1]*u for j,(u,v) in enumerate(poly)),Q(0))
    check(0<=share<=1,'invalid share')
    return share,poly


def frontier(rows,best,vol,paid,scale):
    by=defaultdict(list)
    for m,r in rows.items():
        if r['score']!=best or vol and r['volume']!=vol: continue
        x=[r[k] for k in FEE]
        if not paid: x[-1]-=r['information']
        by[tuple(Q(v,u) for v,u in zip(x,scale))].append(m)
    check(by,'empty frontier')
    total=Q(0)
    for b,methods in sorted(by.items()):
        area,poly=cell(by,b)
        total+=area
        pure=''.join(c for i,c in enumerate('TPG') if b[i]==min(t[i] for t in by))
        center=sum(b)==min(map(sum,by))
        yield methods,b,area,poly,pure,int(center)
    check(total==1,'simplex not tiled')


def tariffs(labels,unique):
    cells=[]
    counts=defaultdict(Counter)
    for (p,i,s),f in labels.items():
        best,vol=unique[p,i,s]
        for objective in ('score','count'):
            for paid in (0,1):
                for kind,scale in (('raw',(1,1,1)),('scaled',(8000000,5000000,10000000))):
                    z=(s,objective,paid,kind)
                    c=counts[z]
                    c['cases']+=1
                    extra=need=ident=chosen=quiet=winner=False
                    options=frontier(f,best,vol if objective=='count' else 0,paid,scale)
                    for methods,b,area,poly,pure,eq in options:
                        if area>0:
                            c['cells']+=1
                            c['hidden']+=not pure
                            extra|=not pure
                            has=all('p' in BILLS[m] for m in methods)
                            need|=has
                            ident|=all('i' in BILLS[m] for m in methods)
                            quiet|=all('c' in BILLS[m] for m in methods)
                            chosen|=has and eq
                            winner|=all(m=='resAll' for m in methods)
                            # Split credit only between identical bills, once per cell.
                            for m in methods:
                                c[m]+=area/len(methods)
                        cells.append([p,i,*z,','.join(methods),best,vol,*b,pure or '-',eq,area,
                                      '|'.join(f'{x},{y}' for x,y in poly) or '-'])
                    c['hidden_cases']+=extra
                    c['profile_cases']+=need
                    c['name_cases']+=ident
                    c['child_cases']+=quiet
                    c['resAll_cases']+=winner
                    c['at_center']+=chosen
    data=[]
    for z,c in sorted(counts.items()):
        check(sum(c[m] for m in BILLS)==c['cases'],'incomplete cell accounting')
        data.append([*z,*[int(c[k]) for k in ('cases','cells','hidden','hidden_cases',
                           'profile_cases','name_cases','child_cases','resAll_cases','at_center')],
                     *[f"{float(c[m]/c['cases']):.6f}" for m in BILLS]])
    return cells,data


def diff(x,y):
    return int(x>y)-int(x<y)


def held(out,groups=None,source='outcomes.tsv'):
    forecasts=read(out/'forecast.tsv')
    features=read(out/'features.tsv')
    predictions={}
    for r in forecasts:
        key=r['panel'],int(r['seed']),int(r['step']),r['method']
        check(key not in predictions,'repeated forecast')
        predictions[key]=r
    check(len(predictions)==len(cases('held'))*2*len(BILLS),'incomplete forecasts')
    labels={}
    unique={}
    endpoints=[]
    menus=[]
    ambiguity=[]
    for p,i in groups or cases('held'):
        info=[r for r in features if (r['panel'],int(r['seed']))==(p,i)]
        check(len(info)==GROUP,'wrong opening')
        folder=out/'held'/f'{p}-{i}'
        rows=read(folder/source)
        first={}
        for s in (1,2):
            q=[r for r in rows if int(r['step'])==s]
            check([int(r['slot']) for r in q]==list(range(GROUP)),'missing donor')
            fees=[Counter({k:int(a[k]) for k in ('profile','tbr','chart_work')}) for a in q]
            if s==1:
                running=fees
            else:
                running=[a+b for a,b in zip(running,fees,strict=True)]
            value=[(-int(r['recipient']),int(r['volume'])) for r in q]
            physical=[int(r['physical']) for r in q]
            if s==1: first=value
            best,vol=max(value)
            unique[p,i,s]=-best,vol
            pairs=list(combinations(range(GROUP),2))
            numeric=[j for j in info[0] if j[1:2]=='_']
            for title,keys in (('direct','dn'),('current','dpnqc'),('anon','dpnqch')):
                fields=[j for j in numeric if j[0] in keys]
                eq=[(a,b) for a,b in pairs if all(info[a][k]==info[b][k] for k in fields)]
                ambiguity.append([p,i,s,title,len(pairs),len(eq),
                                  sum(value[a][0]!=value[b][0] for a,b in eq),
                                  sum(value[a]!=value[b] for a,b in eq)])
            rev=sum(diff(first[a],first[b])*diff(value[a],value[b])==-1 for a,b in pairs)
            rev_score=sum(diff(first[a][0],first[b][0])*diff(value[a][0],value[b][0])==-1
                          for a,b in pairs)
            menus.append([p,i,s,int(q[0]['before']) if s==1 else opening,-best,vol,
                          len({v for v,c in value}),len(set(value)),max(value)[0]-min(value)[0],
                          sum(value[a][0]!=value[b][0] for a,b in pairs),
                          sum(value[a]!=value[b] for a,b in pairs),rev_score,rev,
                          sum(physical[j]>-value[j][0] for j in range(GROUP))])
            if s==1: opening=int(q[0]['before'])
            f={}
            for m in BILLS:
                forecast=predictions[p,i,s,m]
                j=int(forecast['slot'])
                vals=list(map(float,forecast['values'].split(',')))
                check(len(vals)==GROUP and j==max(range(GROUP),key=lambda j:vals[j]),'argmax drift')
                v,c=value[j]
                concord=concord_score=denom=dscore=0
                for a,b in pairs:
                    pred=diff(vals[a],vals[b])
                    if value[a]!=value[b]:
                        denom+=2
                        concord+=1+pred*diff(value[a],value[b])
                    if value[a][0]!=value[b][0]:
                        dscore+=2
                        concord_score+=1+pred*diff(value[a][0],value[b][0])
                cost=running[j]
                discovery=int(forecast['discovery'])
                lookup=int(forecast['lookups'])
                info_bill=discovery+lookup
                stats=dict(slot=j,score=-v,volume=c,score_hit=int(v==best),
                     joint_hit=int((v,c)==(best,vol)),regret=best-v,
                     phys_regret=physical[j]-min(physical),physical=physical[j],
                     bits=log2(vol/c) if v==best else 0.,
                     concord=concord,pairs=denom,svote=concord_score,spairs=dscore,
                     tbr=cost['tbr'],profile=cost['profile'],grammar=cost['chart_work']+info_bill,
                     chart=cost['chart_work'],discovery=discovery,lookups=lookup,information=info_bill)
                f[m]=stats
                endpoints.append([p,i,s,m,*stats.values()])
            labels[p,i,s]=f
    return labels,unique,endpoints,list(stats),menus,ambiguity


def summary(labels):
    aggregates=[]
    paired=[]
    for step in (1,2):
        for name,panels in (('all',None),('seen',('d2','d10')),('new',('d5','d6')),
                            *((p,(p,)) for p in ('d2','d5','d6','d10'))):
            dataset=[v for (p,i,s),v in labels.items() if s==step and (not panels or p in panels)]
            if not dataset: continue
            for m in BILLS:
                totals=Counter()
                for v in dataset: totals.update(v[m])
                def ratio(k,d):
                    return f'{totals[k]/totals[d]:.6f}' if totals[d] else '-'
                row=[name,step,m,len(dataset),*[totals[k] for k in ('score_hit','joint_hit',
                      'regret','phys_regret')],f"{totals['bits']:.6f}",
                     ratio('svote','spairs'),ratio('concord','pairs'),
                     *[totals[k] for k in (*FEE,'chart','discovery','lookups')]]
                aggregates.append(row)
                for base in ('direct','anchor','current','anon','combined'):
                    def result(a,b):
                        return diff((-a['score'],a['volume']),(-b['score'],b['volume']))
                    comp=Counter(result(v[m],v[base]) for v in dataset)
                    strict=Counter(diff(v[base]['score'],v[m]['score']) for v in dataset)
                    changed=sum(v[m]['slot']!=v[base]['slot'] for v in dataset)
                    paired.append([name,step,m,base,changed,*[strict[k] for k in (1,0,-1)],
                                   *[comp[k] for k in (1,0,-1)]])
    return aggregates,paired


def report(out,save,groups=None,source='outcomes.tsv'):
    checkpins(HERE,out/'code.sha256')
    for section in ('prefix','features','train','forecast','held'):
        checkpins(out,out/(section+'.sha256'))
    labels,unique,endpoints,keys,menus,ambiguity=held(out,groups,source)
    aggregates,paired=summary(labels)
    cells,rates=tariffs(labels,unique)
    def write(name,s,values):
        table(save/(name+'.tsv'),s,values)
    write('results','cohort step method cases score_hits joint_hits regret physical_regret '
          'bits_lost_on_score_hits score_pair joint_pair tbr profile grammar chart discovery lookups',aggregates)
    write('pairs','cohort step method vs changed score_w score_t score_l joint_w joint_t joint_l',paired)
    write('endpoints','panel seed step method '+' '.join(keys),endpoints)
    write('menus','panel seed step opening best volume scores distinct span score_pairs joint_pairs '
          'score_reversals reversals recombinations',menus)
    write('collisions','panel seed step block pairs equal score_conflicts joint_conflicts',ambiguity)
    write('rates','step objective paid units cases cells hidden hidden_cases profile_cases '
          'name_cases child_cases resAll_cases at_center '+' '.join(BILLS),rates)
    write('cells','panel seed step objective paid units methods best max_count tbr profile grammar '
          'corners equal_rates area vertices',cells)
    files=[f'{k}.tsv' for k in FILES]
    (save/'report.sha256').write_text(writepins(save,files))


if __name__=='__main__':
    out=Path(sys.argv[1]).resolve()
    report(out,out)
