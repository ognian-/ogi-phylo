"""Literal file reversals and count-only payment collisions in named grammars."""
from collections import Counter
from functools import cache
from itertools import combinations
from pathlib import Path
import sys
from campaign import table
from optimal import check
from u29_region import encode, productions
from u35_census import Panel, alignment, text
from u35_temporal import rules



import subprocess
from u30_run import rows


def replay(out,binary):
    counts,found=[],{}
    for r in rows(out/'files-audit.tsv'):
        n,width=map(int,(r['n'],r['width']))
        panel=Panel(n)
        trees=panel.full
        req=[frozenset(productions(t)) for t in trees]
        ids={k:j for j,k in enumerate(sorted(set.union(set(),*req)))}
        masks,prices,_=panel.inputs(width)
        data=[f'{n} {len(trees)} {len(masks)}']
        for production in req:
            code=sum(1<<ids[p] for p in production)
            data.append(f'{code%(1<<64)} {code>>64}')
        data.extend(' '.join(map(str,row)) for row in prices)
        result=subprocess.run([binary],input='\n'.join(data)+'\n',text=True,
                              check=True,stdout=subprocess.PIPE).stdout.splitlines()
        label,*stats=result.pop().split()
        check(label=='result' and stats==[r[k] for k in ('files','unique','reverse','same_price')],
              'different order counts')
        counts.append((n,width,*stats))
        for line in result:
            tag,*record=line.split()
            index,b,x,y,room,*ranks=map(int,record)
            check(tag=='witness' and x<y and b not in (x,y),'wrong episode')
            price=prices[index]
            def rank(g):
                values=[int(price[i]) for i,p in enumerate(req) if p<=g]
                return min(values),-values.count(min(values))
            def buy(g):
                return min((*rank(g|p),len(p-g),i) for i,p in enumerate(req) if len(p-g)<=room)
            left,right=req[b]|req[x],req[b]|req[y]
            a,c=rank(left),rank(right)
            first,second=buy(left),buy(right)
            check([128*(s[0]+1)+s[1] for s in (a,c,first,second)]==ranks and first[0]==second[0]
                  and ((a<c and first[:2]>second[:2]) or (c<a and second[:2]>first[:2])),'order witness')
            cols=masks[index]
            sample=(n,width,text(cols),','.join(alignment(n,cols)),
                    *(encode(trees[i]) for i in (b,x,y)),room,'-',
                    a[0],-a[1],c[0],-c[1],first[0],-first[1],second[0],-second[1],
                    first[2],second[2],encode(trees[first[3]]),encode(trees[second[3]]),
                    rules(req[first[3]]-left),rules(req[second[3]]-right))
            for key in (('refill','same-price') if a[0]==c[0]==first[0] else ('refill',)):
                found.setdefault(key,(key,*sample))
    table(out/'files-direct.tsv','n width files unique reverse same_price',counts)
    return found


def run(out,binary):
    stats=[]
    found=replay(out,binary)
    for n in (3,4):
        panel=Panel(n)
        trees=panel.full
        req=[frozenset(productions(t)) for t in trees]
        @cache
        def family(g):
            return tuple(i for i,v in enumerate(req) if v<=g)
        for width in range(1,5):
            detail=Counter()
            masks,prices,_=panel.inputs(width)
            for cols,price in zip(masks,prices,strict=True):
                @cache
                def rank(g):
                    best=min(int(price[i]) for i in family(g))
                    return best,-sum(int(price[i])==best for i in family(g))
                for b in range(len(trees)):
                    initial=req[b]
                    for x,y in combinations((i for i in range(len(trees)) if b!=i),2):
                        detail['pairs']+=1
                        left,right=initial|req[x],initial|req[y]
                        active=left|right
                        bills=(active-left,active-right)
                        slots=len(bills[0])
                        if slots==0 or slots!=len(bills[1]):
                            continue
                        detail['equal']+=1
                        a=rank(active)
                        for donor in family(active):
                            if int(price[donor])!=a[0]:
                                continue
                            room=tuple(slots-len(p-req[donor]) for p in bills)
                            if room[0]==room[1]:
                                continue
                            for q,new in enumerate(req):
                                need=new-active
                                if not min(room)<len(need)<=max(room):
                                    continue
                                detail['release']+=1
                                c=rank(active|need)
                                if c[0]!=a[0] or c>=a or any(rank((active|need)-{k})!=a for k in need):
                                    continue
                                detail['count']+=1
                                yes,no=(c,a) if room[0]>room[1] else (a,c)
                                found.setdefault('count',('count',n,width,text(cols),','.join(alignment(n,cols)),
                                    *(encode(trees[i]) for i in (b,x,y)),slots,encode(trees[donor]),
                                    a[0],-a[1],a[0],-a[1],yes[0],-yes[1],no[0],-no[1],
                                    *room,encode(trees[q]),encode(trees[q]),rules(need),rules(need)))
                rank.cache_clear()
            row=(n,width,len(masks),*(detail[k] for k in 'pairs equal release count'.split()))
            stats.append(row)
            print(*row,flush=True)
            if 'count' in found:
                break
        if 'count' in found:
            break
    check(len(found)==3,'no complete witness set')
    table(out/'files.tsv','n width alignments episodes equal release count',stats)
    table(out/'files-examples.tsv','type n width masks tips start file_a file_b slots grant '
          'immediate_a count_a immediate_b count_b final_a winners_a final_b winners_b '
          'used_or_room_a used_or_room_b target_a target_b rights_a rights_b',found.values())


if __name__=='__main__':
    run(*map(Path,sys.argv[1:]))
