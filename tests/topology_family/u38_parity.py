"""Two paid NNI reads on equal pair marginals. Each continuation sees only paid prices."""
from collections import defaultdict
from pathlib import Path
from functools import cache as memoize
import subprocess as sp
import sys
import numpy as np
from campaign import table
from optimal import check
from u29_region import encode
from u35_census import Panel,measure,text
from u37_parity import assignments,words
from u37_witness import prices,smaller,drop

WEIGHTS=((1,1),(1,0),(0,1),(7,1),(1,7))
LABELS=('pooled','even','odd','positive-even','positive-odd')
NAMES='seed one fixed optional adaptive perfect'
METRICS='pair stop target second gap informed first later one_law'
POINTS=('second','target','informed','first','later','one_law')


def literal(n,p,fees,law):
    # Enumerate each response cell directly from the two purchases.
    d=p.shape[1]
    mass=[law[j//4]for j in range(len(p))]
    z=[int(p[j,0])for j in range(len(p))]
    def cost(j,a,b):
        cap=min(z[j],int(p[j,a]),int(p[j,b]))
        return int(fees[j,cap])+n*(1+len({a,b}-{0}))
    perfect=sum(w*min(cost(i,j,0)for j in range(d))for i,w in enumerate(mass))
    seed=sum(w*cost(i,0,0)for i,w in enumerate(mass))
    fixed=optional=one=seed
    initial=[seed]
    replies=['-']
    for j in range(1,d):
        parts=defaultdict(list)
        for k,w in enumerate(mass):
            if w:parts[int(p[k,j])].append(k)
        after={}
        for val,subset in sorted(parts.items()):
            after[val]={h:sum(mass[i]*cost(i,j,h)for i in subset)
                        for h in range(d)if h!=j}
        for h in range(d):
            if h==j:continue
            val=sum(q[h]for q in after.values())
            fixed=min(fixed,val)
            optional=min(optional,sum(min(q[0],q[h])for q in after.values()))
            if h==0:one=min(one,val)
        initial.append(sum(min(q.values())for q in after.values()))
        replies.append(','.join(f'{v}/{min(q,key=q.get)}'for v,q in after.items()))
    act=min(range(d),key=initial.__getitem__)
    return (seed,one,fixed,optional,initial[act],perfect,*initial),act,replies[act]


def setup():
    cases=[]
    for n in range(3,7):
        p=Panel(n)
        sent=0
        for a in assignments(n):
            c=words(a)
            same=np.flatnonzero(np.ptp(p.base[c],axis=0)==0)
            sent+=1
            if len(same):
                check(n==6,'earlier constant-price input')
                cases.extend((a,c,int(k))for k in same)
        check(sent=={3:1,4:20,5:260,6:2800}[n],'missing assignments')
    check(len(cases)==6615,'missing price cells')
    return p,cases


def census(binary,policy,p,cases,width):
    backgrounds=range(64)if width==2 else (-1,)
    inputs=np.array([[i]if width==1 else [i,j]for j in backgrounds for i in range(64)])
    s=p.base[inputs].sum(1)
    _,_,fees,_,_=measure(binary,6,inputs,s)
    fees=fees[:,:,1]
    fan=p.own[[seed for a,c,seed in cases]]
    carriers=np.array([c for a,c,seed in cases])
    result=[]
    for j in backgrounds:
        src=carriers+64*max(0,j)
        vals=s[src[:,:,None],fan[:,None,:]]
        lower=np.minimum(vals,vals[:,:,:1])
        bills=fees[src[:,:,None],lower]+6
        buf=np.asarray(np.stack((vals,bills),axis=1),dtype=np.int32,order='C')
        run=sp.run([policy],input=buf.tobytes(),stdout=sp.PIPE,check=True)
        a=np.frombuffer(run.stdout,dtype=np.int32).reshape(len(cases),5,15)
        k=(1891*max(0,j)+5981)%len(cases)
        for l,law in enumerate(WEIGHTS):
            check(tuple(a[k,l])==literal(6,vals[k],fees[src[k]],law)[0],'different decision recurrence')
        result.append(a)
    data=np.concatenate(result,axis=0)
    check(np.all(np.diff(data[:,:,:6],axis=2)<=0)and
          np.array_equal(data[:,:,6:].min(axis=2),data[:,:,4]),'inconsistent optimized costs')
    return data


def comparison(data,choice):
    pooled=data[:,0,:]
    if choice==0:
        zero=np.zeros(len(data),dtype=np.int32)
        law=pooled[:,:6]
        prior=first=one=zero
        scale=1
    else:
        a,b=(data[:,choice,:],data[:,choice+1,:])
        scale=1 if choice==1 else 8
        law=a[:,:6]+b[:,:6]
        prior=scale*pooled[:,4]-law[:,4]
        first=(a[:,6:]+b[:,6:]).min(axis=1)-law[:,4]
        one=scale*pooled[:,1]-law[:,1]
    _,single,fixed,stop,adapt,perfect=law.T
    changes=np.array([single-fixed,fixed-stop,stop-adapt,single-adapt,adapt-perfect,prior,first,prior-first,one])
    check(np.all(changes>=0),'inconsistent right to stop')
    return law,changes,8*scale


def report(binary,policy,build,out):
    p,cases=setup()
    summaries=[]
    examples=[]
    audit=[]
    controls=[]
    cache={}
    direct=np.array([sorted(a)==list(range(2,8))for a,c,seed in cases])
    for width in (1,2):
        data=census(binary,policy,p,cases,width)
        for choice,label in ((0,'unknown'),(1,'halves'),(3,'positive')):
            values,changes,den=comparison(data,choice)
            for name,ids in (('all',np.arange(len(data))),('pairs',np.flatnonzero(
                    np.tile(direct,len(data)//len(cases))))):
                summaries.append((width,label,name,len(ids),den,*values[ids].sum(0,dtype=np.int64),
                          *(int(x[ids].sum(dtype=np.int64))for x in changes),
                          *(int((x[ids]>0).sum())for x in changes),
                          *(int(x[ids].max())for x in changes)))
            for measure_name,delta in zip(METRICS.split(),changes,strict=True):
                if measure_name not in POINTS or not delta.max(): continue
                addr=int(delta.argmax())
                index=addr%len(cases)
                a,carrier,seed=cases[index]
                fixed=addr//len(cases) if width==2 else -1
                cols=[[v,fixed]if width==2 else [v]for v in carrier]
                key=width,addr
                tag=f'{width}-{addr}'
                if key not in cache:
                    observed,fees=prices(build,p,p.full[seed],cols)
                    check(not np.ptp(observed[:,0]),'price leak')
                    for l,(k,law) in enumerate(zip(LABELS,WEIGHTS,strict=True)):
                        costs,act,reply=literal(6,observed,fees,law)
                        check(tuple(data[addr,l])==costs,'wrong branch')
                        audit.append((tag,k,*costs[:6],text(costs[6:]),act,reply))
                    cache[key]=observed,fees
                examples.append((width,label,measure_name,tag,den,int(delta[addr]),text(a),fixed,
                                 text(carrier),seed,encode(p.full[seed]),text(p.own[seed]),*values[addr]))
                # Keep the first strict optimum for each width and
                # informational regime. Remove every tip and column.
                if measure_name not in ('target','second'):continue
                for cut,t,digits in [('tip'+str(j),smaller(p.full[seed],j),
                         [[drop(m,j)for m in row]for row in cols])for j in range(6)]+[
                         ('column'+str(j),p.full[seed],[row[:j]+row[j+1:]for row in cols])
                         for j in range(width)if width>1]:
                    n=t[0].bit_length()
                    panel=p if n==6 else five()
                    flat=len({tuple(z)for z in digits})
                    address=(tag,cut)
                    if address not in cache:
                        cache[address]=prices(build,panel,t,digits)
                    observed,fees=cache[address]
                    variable=int(np.ptp(observed[:,0]))
                    strict=0
                    eligible=int(flat==8 and not variable)
                    if eligible:
                        # Pair equality is inherited by projection.
                        picks=[0]if not choice else [choice,choice+1]
                        result=np.array([literal(n,observed,fees,WEIGHTS[k])[0][:6]for k in picks]).sum(0)
                        strict=int(result[3 if measure_name=='target' else 1]-result[4])
                    controls.append((tag,label,measure_name,cut,n,len(digits[0]),flat,variable,eligible,strict))
                    check(not eligible or n==6 and len(digits[0])==1,'earlier constant-price group')
        print(width,len(data),'graded',flush=True)
    table(out/'parity-two.tsv','width law panel cells denominator '+NAMES+' '+
          ' '.join(k+'_'+m for k in ('sum','cases','max')for m in METRICS.split()),summaries)
    table(out/'parity-two-max.tsv','width law metric witness denominator loss assignment background masks tree_index tree actions '+NAMES,examples)
    table(out/'parity-two-branches.tsv','witness law '+NAMES+' candidates first follow',audit)
    table(out/'parity-two-drop.tsv','witness law metric cut n width distinct range eligible loss',controls)


@memoize
def five():
    return Panel(5)


if __name__=='__main__':
    report(*map(Path,sys.argv[1:]))
