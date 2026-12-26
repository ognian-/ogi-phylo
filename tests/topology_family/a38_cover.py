"""Exact covers of signed leaves cut by up to three paid coordinates.

A vertex is a consistent list of answers to integer threshold questions.
The simplex maximizes the possible mass on those vertices. Its two primal
and dual vectors are checked independently by a38_counter.py.
"""
from fractions import Fraction as Q
from functools import cache
from itertools import combinations,product
from optimal import check

METHODS=('axes2','grid2','old','axes3','pairs','cube','cover','fractional','sums','best','mixed')
TICKETS=('fractional','mixed')


def groups(n):
    return [s for k in range(1,n+1)for s in combinations(range(n),k)]


def code(ids):
    return ''.join(map(str,ids))


def compatible(n):
    # Include every combination that respects additivity of disjoint
    # coordinates. Extra impossible sign patterns would only weaken the bound.
    keys=groups(n)
    for answer in product((0,1),repeat=len(keys)):
        table=dict(zip(keys,answer,strict=True))
        if all(table[a]!=table[b]or table[tuple(sorted(a+b))]==table[a]
               for a,b in combinations(keys,2)if set(a).isdisjoint(b)):
            yield answer


def matrix(n,prices,with_sums):
    keys=groups(n)
    vertices=list(compatible(n)) if with_sums else list(product((0,1),repeat=n))
    names=['root']
    fees=[prices['root']]
    tests=[(1,)*len(vertices)]
    for key in keys:
        for index,bits in enumerate(product((0,1),repeat=len(key))):
            name='g'+code(key)
            tests.append(tuple(int(tuple(v[i]for i in key)==bits)for v in vertices))
            fees.append(prices[name][index])
            names.append(name+'.'+str(index))
        if with_sums and len(key)>1:
            for index in (0,1):
                name='s'+code(key)
                tests.append(tuple(int(v[keys.index(key)]==index)for v in vertices))
                fees.append(prices[name][index])
                names.append(name+'.'+str(index))
    return list(map(code,vertices)),names,tests,fees


def simplex(tests,fees):
    m,n=len(fees),len(tests[0])
    check(all(len(t)==n for t in tests)and min(fees)>=0,'infeasible origin')
    one=Q(1)
    tableau=[list(map(Q,t))+[Q(int(i==j))for j in range(m)]+[Q(b)]
             for i,(t,b)in enumerate(zip(tests,fees,strict=True))]
    price=[-one]*n+[Q(0)]*(m+1)
    basis=list(range(n,n+m))
    pivots=0
    # Bland's rule. Keep exact arithmetic even when every optimal
    # solution sits on a proper face or some constraints have cost zero.
    while any(v<0 for v in price[:-1]):
        enter=next(j for j,v in enumerate(price[:-1])if v<0)
        _,_,i=min((r[-1]/r[enter],basis[k],k)for k,r in enumerate(tableau)if r[enter]>0)
        pivot=tableau[i][enter]
        row=[v/pivot for v in tableau[i]]
        tableau[i]=row
        basis[i]=enter
        for k,r in enumerate([*tableau,price]):
            if k!=i and r[enter]:
                mult=r[enter]
                for j,v in enumerate(row):
                    if v:r[j]-=mult*v
        pivots+=1
    mass=[Q(0)]*n
    for i,r in zip(basis,tableau,strict=True):
        if i<n:mass[i]=r[-1]
    weight=price[n:-1]
    check(min(mass+weight)>=0 and sum(mass)==price[-1]==sum(v*t for v,t in zip(fees,weight,strict=True)),
          'unfinished pivot')
    return price[-1],mass,weight,pivots


def whole(tests,fees):
    # An upper bound remains valid with overlapping nonnegative cells.
    masks=[sum(v<<j for j,v in enumerate(r)) for r in tests]
    @cache
    def best(remaining):
        if not remaining:return 0
        lead=remaining&-remaining
        return min(b+best(remaining&~m)for m,b in zip(masks,fees,strict=True)if lead&m)
    return best((1<<len(tests[0]))-1)


def nesting(n,prices,start,width):
    # Restrict to actual binary trees. Different branches may split
    # different coordinates or stop at different depths.
    @cache
    def best(fixed):
        paid=tuple(i for i,v in enumerate(fixed)if v>=0)
        bound=prices['root']
        if paid:
            position=int(''.join(str(fixed[i])for i in paid),2)
            bound=min(bound,prices['g'+code(paid)][position])
        if len(paid)<width:
            for i in range(start):
                if fixed[i]<0:
                    bound=min(bound,sum(best(fixed[:i]+(v,)+fixed[i+1:])for v in (0,1)))
        return bound
    return best((-1,)*n)


def packed(keys,values):
    return ','.join(f'{k}={v}'for k,v in zip(keys,values,strict=True)if v)or '-'


def compute(n,prices):
    check(1<=n<=3,'threshold width')
    bound=prices['root']
    def grid(limit,depth):
        return nesting(n,prices,min(n,limit),depth)
    val=dict(axes2=grid(2,1),grid2=grid(2,2))
    val['old']=min(val['grid2'],sum(prices.get('s01',[bound])))
    val.update(axes3=grid(3,1),pairs=grid(3,2),cube=grid(3,3))
    val['sums']=min([bound]+[sum(v)for k,v in prices.items()if k.startswith('s')])
    receipts=[]
    for label in TICKETS:
        codes,names,matrix0,fees=matrix(n,prices,label=='mixed')
        if label=='fractional':val['cover']=whole(matrix0,fees)
        answer,mass,weight,pivots=simplex(matrix0,fees)
        val[label]=int(answer)
        receipts.append((label,len(codes),len(names),pivots,packed(codes,mass),packed(names,weight),
                         answer.numerator,answer.denominator))
    val['best']=min(val['fractional'],val['sums'])
    check(0<=val['mixed']<=val['best']<=val['old']<=bound and
          val['fractional']<=val['cover']<=val['cube']<=val['pairs']<=val['grid2']<=val['axes2'],
          'nonmonotone coverage')
    return val,receipts


def uses(method,name):
    family=name[0]
    digits=name[1:]
    if method in ('best','mixed'):return True
    if method=='sums':return family=='s'
    if method=='old':return '2'not in digits
    if family!='g':return False
    if method=='axes2':return len(digits)==1 and '2'not in digits
    if method=='grid2':return '2'not in digits
    if method=='axes3':return len(digits)==1
    if method=='pairs':return len(digits)<=2
    check(method in ('cube','cover','fractional'),'unknown method')
    return True
