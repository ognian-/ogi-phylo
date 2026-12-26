"""Reprice one XLVII question reused at four rewards. No tree transfer."""
from itertools import combinations
from pathlib import Path
import sys
from optimal import check
from t37_depth import batches
from c38_sources import A35,A36,A37
from t38_forecast import read,save
from t36_reads import REWARDS

# Use the earlier sibling cuts as literal addresses. The first reward
# is six points per score unit and the action always gains two points.
R=tuple(2*r for r,_ in REWARDS)
ORDERS={'binary':((18,),('0111','0001')),
        'old':((15,18),('0111','0111','0001')),
        'middle':((17,19),('0111','0011','0001'))}


def apply(values,cuts,words=None):
    groups=[[]for _ in range(len(cuts)+1)]
    for v in values:
        groups[sum(v>k for k in cuts)].append(v)
    score=0
    chosen=[]
    for i,group in enumerate(groups):
        profit=[r*len(group)-sum(group)for r in R]
        action=words[i]if words else ''.join('01'[v>0]for v in profit)
        chosen.append(action)
        score+=sum(v for b,v in zip(action,profit,strict=True)if b=='1')
    return score,tuple(chosen)


def optimal(values,labels):
    choices=sorted(set(values))[:-1]
    result=[]
    for i in range(min(labels-1,len(choices))+1):
        for cuts in combinations(choices,i):
            v,actions=apply(values,cuts)
            result.append((-v,cuts,actions))
    price,cuts,actions=min(result)
    return -price,cuts,actions


def run(root,dest):
    studies=list(batches(root,(A35,A36,A37)))+[read(dest/'t38-founders.tsv')]
    controls={35:(368,412,412,412),36:(359,405,405,405),37:(449,463,464,464)}
    all_rows=[]
    for number,study in enumerate(studies,35):
        check(len(study)==40 and all(int(r['gain'])==2 and int(r['cost'])==
              int(r['destination'])+3==int(r['joins'])+1 for r in study),'changed first offer')
        for part in ('all','fresh','reserve'):
            values=[int(r['cost'])for r in study if part=='all' or
                    (int(r['group'])>=8)==(part=='reserve')]
            n=len(values)
            check(n in (8,32,40) and min(values)>=12 and max(values)<=24,'changed cost interval')
            full=sum(max(0,r-c)for r in R for c in values)
            options={f'best{i}':optimal(values,i)for i in (1,2,3)}
            baseline=options['best1'][0]
            if number in controls and part=='all':
                check((*[v[0]for v in options.values()],full)==controls[number],
                      'changed reference comparison')
            for tag,(cuts,actions)in ORDERS.items():
                options[tag]=(apply(values,cuts,actions)[0],cuts,actions)
            check(options['middle'][0]==options['best3'][0]==full,'lost strict instruction')
            for tag,(gross,cuts,actions) in options.items():
                bits=len(cuts).bit_length()
                gain=gross-baseline
                inspect=n if cuts else 0
                paid=inspect+bits*n
                gross_again=apply(values,cuts,actions)[0]
                check(gross_again==gross<=options[f'best{len(cuts)+1}'][0]<=full,
                      'invalid label credit')
                all_rows.append(dict(history=number,panel=part,policy=tag,n=n,
                    cuts=','.join(map(str,cuts))or '-',actions=','.join(actions),bits=bits,
                    constant=baseline,gross=gross,full=full,premium=gain,read=inspect,
                    storage=n*bits,after_read=gain-inspect,after_both=gain-paid,
                    cycles=paid//gain+1 if gain>0 else '-'))
    save(dest/'t38-lifetime.tsv',all_rows)


if __name__=='__main__':
    run(*map(Path,sys.argv[1:]))
