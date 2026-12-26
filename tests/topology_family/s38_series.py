"""Rank the ordinary forest by its actual number of components.

Every exceptional skeleton with s leaves has 2s-1 stems. A stem takes
0, 1 or at least 2 ordinary trees, with series 1, t, t^2/(1-t).
Store the sum over skeletons over the common denominator (1-t)^(2s-1).
The numerator is signed. Each production itself has nonnegative
coefficients, so exact intervals can still be used for physical ranks.
"""
from itertools import accumulate
from math import comb
from optimal import check
from s32_intersect import Limit
from s36_orbit import divide,locate


def multiply(x,y,h,meter):
    out=[0]*min(h+1,len(x)+len(y)-1)
    for i,a in enumerate(x):
        if not a:continue
        for j,b in enumerate(y[:h+1-i]):
            if b:
                out[i+j]+=a*b
                meter['integer_products']+=1
    return out


class Series:
    def __init__(self,nums,h,meter,budget):
        self.nums,self.h,self.meter,self.budget=nums,h,meter,budget
        self.power=2*sum(nums)-1
        self.poly=[0]*min(2*self.power+1,h+1)
        self.edges=[]

    def put(self,x,y,p,width,numer):
        self.meter['productions']+=1
        if self.meter['productions']>self.budget:raise Limit('series production budget')
        # The two daughter powers add to power-1. Supply the missing
        # (1-t) unless the outer stem uses its geometric tail.
        edge=[0]*(min(self.h+1,len(numer)+p+int(p<2)))
        for j,v in enumerate(numer[:self.h+1-p],p):
            edge[j]+=v*width
            if p<2 and j<self.h:edge[j+1]-=v*width
        for j,v in enumerate(edge):self.poly[j]+=v
        self.edges.append((x,y,p,width,tuple(edge)))
        self.meter['stored']+=len(edge)

    def finish(self):
        a=self.poly+[0]*(self.h+1-len(self.poly))
        for _ in range(self.power):
            a=list(accumulate(a))
            self.meter['coefficients']+=len(a)
        check(min(a)>=0 and max(a)>0,'nonpositive series')
        self.ways=a
        self.prefix=list(accumulate(a))
        self.low=next(i for i,v in enumerate(a)if v)

    def size(self,poly,q):
        return sum(v*comb(q-j+self.power-1,self.power-1)for j,v in enumerate(poly[:q+1])if v)

    @staticmethod
    def pairs(x,y,p,n):
        # Split an actual length. With a saturated stem the unassigned
        # components attach above this vertex and have a unique order.
        for a in range(x.low,n-y.low-p+1):
            if not x.ways[a]:continue
            bound=n-p-a
            yield a,bound,x.ways[a]*(y.prefix[bound] if p==2 else y.ways[bound])

    def emit(self,scope,pool,q,i):
        for x,y,p,width,poly in self.edges:
            length=self.size(poly,q)
            if i>=length:
                i-=length
                continue
            if y is None:
                mask=sum(map(sum,pool))
                check(min(q,2)==p,'leaf stem')
                return mask,[(q,mask,scope[mask][x].unrank(i))]
            r,i=divmod(i,length//width)
            left,right=divide(pool,x.nums,r)
            for a,bound,size in self.pairs(x,y,p,q):
                if i>=size:
                    i-=size
                    continue
                for b in (range(y.low,bound+1) if p==2 else (bound,)):
                    z=x.ways[a]*y.ways[b]
                    if i>=z:
                        i-=z
                        continue
                    u,v=divmod(i,y.ways[b])
                    m,A=x.emit(scope,left,a,u)
                    n,B=y.emit(scope,right,b,v)
                    return m|n,(A+B if m<n else B+A)+[(q-a-b,None,())]
            raise ValueError('bad series coefficient')
        raise ValueError('outside row')

    def index(self,scope,pool,shape,key,volume,memo):
        tag=self,pool
        if tag in memo:
            if memo[tag] is None:raise ValueError('outside series')
            return memo[tag]
        memo[tag]=None
        memo[tag]=self.find(scope,pool,shape,key,volume,memo)
        return memo[tag]

    def find(self,scope,pool,shape,key,volume,memo):
        mask=sum(map(sum,pool))
        u,v,stem=shape[mask]
        q=volume[mask]
        if u:
            anchor=next(g[0]for g in pool if g)
            left,right,k=locate(pool,u if u&anchor else v)
            nums=tuple(map(len,left))
            a,b=volume[sum(map(sum,left))],volume[sum(map(sum,right))]
        offset=0
        for x,y,p,width,poly in self.edges:
            length=self.size(poly,q)
            if length and min(stem,2)==p:
                try:
                    if y is None:
                        return offset+scope[mask][x].rank(key)
                    if u and nums==x.nums:
                        l=x.index(scope,left,shape,key,volume,memo)
                        r=y.index(scope,right,shape,key,volume,memo)
                        prior=sum(size for z,bound,size in self.pairs(x,y,p,q)if z<a)
                        if p==2 and b:prior+=x.ways[a]*y.prefix[b-1]
                        j=prior+l*y.ways[b]+r
                        check(0<=j<length//width,'bad split rank')
                        return offset+k*(length//width)+j
                except ValueError:
                    pass
            offset+=length
        raise ValueError('outside series')


class Block:
    def __init__(self,assembly,row,scope,pool):
        self.a,self.row,self.scope,self.pool=assembly,row,scope,pool
        self.mask=assembly.mask
        self.count=sum(v*w for v,w in zip(row.ways,assembly.forest.ways,strict=True))*assembly.multiplier

    def unrank(self,i):
        masks=set()
        for z in self.a.ordinary:
            i,j=divmod(i,z.count)
            masks.update(z.unrank(j))
        for q,(v,w) in enumerate(zip(self.row.ways,self.a.forest.ways,strict=True)):
            if i<v*w:break
            i-=v*w
        else:raise ValueError('bad length rank')
        j,i=divmod(i,w)
        _,steps=self.row.emit(self.scope,self.pool,q,j)
        roots,inner=self.a.forest.unrank(q,i)
        masks.update(inner)
        stack=[]
        forest=iter(roots)
        for size,x,child in steps:
            if x is None:
                x=stack.pop()|stack.pop()
                masks.add(x)
            else:
                masks.update(child)
            for _ in range(size):
                x|=next(forest)
                masks.add(x)
            stack.append(x)
        check(stack==[self.mask] and next(forest,None)is None,'bad assembly')
        return tuple(sorted(masks))

    def rank(self,key):
        shape,roots,inner=self.a.extract(key)
        volume={0:0}
        for m in sorted(shape):
            a,b,k=shape[m]
            volume[m]=volume[a]+volume[b]+k
        q=len(roots)
        if not self.row.ways[q]:raise ValueError('absent volume')
        j=self.row.index(self.scope,self.pool,shape,key,volume,{})
        forest=self.a.forest
        offset=sum(x*y for x,y in zip(self.row.ways[:q],forest.ways[:q],strict=True))
        i=offset+j*forest.ways[q]+forest.rank(roots,inner)
        for z in reversed(self.a.ordinary):i=i*z.count+z.rank(key)
        return i


class Union:
    def __init__(self,mask):
        self.mask=mask
        self.blocks=[]
        self.count=0

    def unrank(self,i):
        for block in self.blocks:
            if i<block.count:return block.unrank(i)
            i-=block.count
        raise ValueError('outside price')

    def rank(self,key):
        offset=0
        for block in self.blocks:
            try:
                return offset+block.rank(key)
            except ValueError:
                offset+=block.count
        raise ValueError('outside price')
