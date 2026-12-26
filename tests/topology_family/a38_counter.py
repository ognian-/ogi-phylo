"""Independent sign covers and signed ancestry. All money is exact."""
from collections import Counter,defaultdict
from fractions import Fraction as F
from functools import cache
from itertools import product
from pathlib import Path
import sys
from optimal import check
from c36_tables import rows
from t29_live_open import save

LABELS=('axes2','grid2','old','axes3','pairs','cube','cover','fractional','sums','best','mixed')
PRICES=(4,8,10,6,18,26,26,26,8,34,34)
CODES=('0','1','2','01','02','12','012')


@cache
def vertices(full):
    if not full:
        return [''.join(v)for v in product('01',repeat=3)]
    def bits(x):
        return ''.join('1'if sum(x[int(h)]for h in ids)>0 else'0'for ids in CODES)
    seen={bits(p)for p in product(range(-4,5),repeat=3)}
    # Exhaustive upper bound by implication. Every entry is also
    # attained on a small integer triple, including equality at zero.
    allowed=set()
    for seq in product('01',repeat=7):
        a,b,c,ab,ac,bc,abc=seq
        if all(x!=y or x==v for x,y,v in ((a,b,ab),(a,c,ac),(b,c,bc),
                   (a,bc,abc),(b,ac,abc),(c,ab,abc))):
            allowed.add(''.join(seq))
    check(allowed==seen and len(seen)==32,'missing sign cells')
    return sorted(seen)


def unpack(text,allowed):
    vals={}
    for term in ([]if text=='-'else text.split(',')):
        k,value=term.split('=')
        price=F(value)
        check(k not in vals and k in allowed and price>0,'unaddressed price')
        vals[k]=price
    return Counter(vals)


def incidence(v,key):
    if key=='root':return True
    name,index=key.split('.')
    if name.startswith('s'):return v[CODES.index(name[1:])]==index
    return int(''.join(v[int(j)]for j in name[1:]),2)==int(index)


def verify(book,cert):
    full=cert['method']=='mixed'
    area=vertices(full)
    cap={k:v for k,v in book.items()if full or not k.startswith('s')}
    check(len(cap)==int(cert['constraints'])and len(area)==int(cert['vertices']),'wrong entitlement')
    x=unpack(cert['mass'],area)
    w=unpack(cert['weight'],cap)
    for k,value in cap.items():
        check(sum(m for v,m in x.items()if incidence(v,k))<=value,'excess assigned')
    for v in area:
        check(sum(m for k,m in w.items()if incidence(v,k))>=1,'uncovered vertex')
    answer=F(int(cert['numerator']),int(cert['denominator']))
    check(sum(x.values())==answer==sum(cap[k]*m for k,m in w.items()),'unpaid total')
    return int(answer)


def integer(book):
    # Build the set of possible unions one quote at a time.
    masks=vertices(False)
    values={0:0}
    for k,v in reversed(list(book.items())):
        if k.startswith('s'):continue
        support=sum(1<<j for j,t in enumerate(masks)if incidence(t,k))
        for cover,cost in list(values.items()):
            result=cover|support
            values[result]=min(values.get(result,cost+v),cost+v)
    return values[255]


def tree(book,count,width):
    def descend(fixed):
        bound=book['root']
        if fixed:
            name='g'+''.join(sorted(fixed))
            piece=int(''.join(fixed[k]for k in sorted(fixed)),2)
            bound=min(bound,book[f'{name}.{piece}'])
        if len(fixed)<width:
            for i in '012'[:count]:
                if i not in fixed:
                    bound=min(bound,sum(descend({**fixed,i:b})for b in '01'))
        return bound
    return descend({})


def alternatives(book,cert):
    def rowsum(k):
        return book[k+'.0']+book[k+'.1']
    costs=[tree(book,2,1),tree(book,2,2)]
    costs+=[min(costs[1],rowsum('s01')),tree(book,3,1),tree(book,3,2),tree(book,3,3),integer(book)]
    costs+=[verify(book,cert['fractional']),min([book['root']]+[rowsum('s'+k)for k in CODES[3:]])]
    costs+=[min(costs[-2:]),verify(book,cert['mixed'])]
    return dict(zip(LABELS,costs,strict=True))


def corrupt(book,cert):
    a=cert['mixed']
    faults=0
    for altered in (dict(a,weight='-'),dict(a,numerator=str(int(a['numerator'])+1)),
                dict(a,vertices='31'),dict(a,mass='999=1'),dict(a,weight='unknown=1')):
        try:verify(book,altered)
        except AssertionError:faults+=1
        else:raise ValueError('accepted damaged certificate')
    return faults


def replay(root):
    def load(name):
        return rows(root/('d10-'+name+'.tsv'))
    base={}
    kids=set()
    for r in load('refined'):
        a=r['rank'],r['group'],r['route']
        check(a not in base,'duplicate signed node')
        base[a]=int(r['best'])
    for r in load('actions'):
        a=r['rank'],r['group'],r['route']
        check(a not in kids and base[a]==int(r['prior']),'signed parent mismatch')
        kids.add(a)
        for i,k in enumerate(('first','second')):
            check(base[a[0],a[1],a[2]+str(i)]==int(r[k]),'wrong branch')
    panels=defaultdict(list)
    for r in load('groups'):
        n,j=r['rank'],r['group']
        check(base.get((n,j,'r'),0)==int(r['root'])and j not in panels[n],'wrong signed groups')
        panels[n].append(j)
    def address(r):
        return r['rank'],r['group'],r['path']
    books=defaultdict(dict)
    axes={}
    proofs=defaultdict(dict)
    for r in load('threshold-prices'):
        a=address(r)
        check(a not in kids and a in base and axes.setdefault(a,(r['sites'],r['cuts']))==
              (r['sites'],r['cuts']),'wrong signed leaf')
        quote=r['name']+'.'+r['piece']
        price=min(base[a],int(r['moment']),base[a]if r['tail']=='-'else int(r['tail']))
        check(quote not in books[a] and 0<=price==int(r['upper']),'bad price')
        books[a][quote]=price
    for r in load('threshold-dual'):
        a=address(r)
        check(a in books and axes[a]==(r['sites'],r['cuts'])and r['method']not in proofs[a],'bad address')
        proofs[a][r['method']]=r
    grid={f'g{k}.{j}'for k in CODES for j in range(1<<len(k))}
    sums={f's{k}.{j}'for k in CODES[3:]for j in (0,1)}
    by={}
    tests=Counter()
    for a,menu in books.items():
        check(set(menu)==grid|sums and set(proofs[a])=={'fractional','mixed'},'lost cells')
        book=dict(menu,root=base[a])
        by[a]=alternatives(book,proofs[a])
        tests[a[0]]+=corrupt(book,proofs[a])
    seen=set()
    for r in load('thresholds'):
        a,k=address(r),r['method']
        check(a in by and axes[a]==(r['sites'],r['cuts'])and (a,k)not in seen and
              int(r['initial'])==base[a] and int(r['prices'])==PRICES[LABELS.index(k)] and
              int(r['upper'])==by[a][k],'wrong threshold method')
        seen.add((a,k))
    check(len(seen)==len(books)*len(LABELS),'missing method')
    def aggregate(n,label):
        def walk(j,h):
            k=n,j,h
            if k not in base:
                check(h=='r','missing signed branch')
                return 0
            if k in kids:
                return min(base[k],walk(j,h+'0')+walk(j,h+'1'))
            return by.get(k,{}).get(label,base[k])
        return sum(walk(j,'r')for j in panels[n])
    result=[]
    for r in load('targets'):
        n=r['rank']
        before=int(r['signed'])
        check(min(int(r['prior']),aggregate(n,None))==before,'wrong signed balance')
        offers=sum(a[0]==n for a in books)
        for name,cost in zip(LABELS,PRICES,strict=True):
            new=min(before,aggregate(n,name))
            check(int(r['bands'])<=new<=before and(name!='mixed'or new==int(r['bands'])),'wrong parent')
            result.append(dict(rank=n,method=name,leaves=offers,prices=cost*offers,initial=before,after=new,
                               saved=before-new,missed=new-int(r['bands']),damaged=tests[n]if name=='mixed'else 0))
    return result


if __name__=='__main__':
    root=Path(sys.argv[1])
    target=root/'d10-counterfactual.tsv'
    result=replay(root)
    if '--check'in sys.argv:
        check(rows(target)==[{k:str(v)for k,v in q.items()}for q in result],'changed alternatives')
    else:
        save(target,result)
