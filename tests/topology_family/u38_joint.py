"""Allow both sites of a tip to be functions of the same hidden bit.

Three, four and five tips use every carrier. At six tips require two
copies per bit, with the larger two-site symbol on opposite bit states
in each pair. The two sites are ordered throughout.
"""
from functools import cache
from itertools import combinations
from pathlib import Path
import subprocess as sp
import sys
import numpy as np

from campaign import table
from optimal import check
from u29_region import encode
from u35_census import Panel,measure,text
from u37_parity import assignments,words
from u37_witness import prices,smaller,drop
from u38_parity import comparison,literal,WEIGHTS,METRICS,LABELS,NAMES


@cache
def design(variable):
    opts=[list(combinations(range(4),2)) if z else [(0,0),(2,2)] for z in variable]
    dims=tuple(map(len,opts))
    ix=np.indices(dims,dtype=np.int16).reshape(len(opts),-1)
    return [np.array(x,dtype=np.int16)[j]for x,j in zip(opts,ix,strict=True)]


def samples(a):
    selector=words(a)
    alternatives=design(tuple(k>=2 for k in a))
    result=np.zeros((len(alternatives[0]),8),dtype=np.int16)
    n=len(a)
    for i,(k,x) in enumerate(zip(a,alternatives,strict=True)):
        y=x[:,[v>>i&1 for v in selector]]+(k if k<2 else 0)
        result+=((y&1)<<i)+((y>>1)<<(n+i))
    return result


def subsets(a,score):
    generated=samples(a)
    for start in range(0,len(generated),1024):
        rows=generated[start:start+1024]
        first=score[rows[:,0]]
        same=score[rows[:,1]]==first
        for j in range(2,8):
            same&=score[rows[:,j]]==first
        i,j=np.nonzero(same)
        yield len(rows),rows[i],j


def compare(policy,p,score,fee,indices,ix):
    n=p.n
    fan=p.own[ix]
    val=score[indices[:,:,None],fan[:,None,:]]
    if val.shape[2]<9:
        val=np.concatenate((val,np.repeat(val[:,:,:1],9-val.shape[2],axis=2)),axis=2)
    bills=fee[indices[:,:,None],np.minimum(val,val[:,:,:1])]+n
    buf=np.asarray(np.stack((val,bills),axis=1),dtype=np.int32,order='C')
    run=sp.run([policy,str(n)],input=buf.tobytes(),stdout=sp.PIPE,check=True)
    data=np.frombuffer(run.stdout,dtype=np.int32).reshape(len(indices),5,15)
    check(np.all(np.diff(data[:,:,:6],axis=2)<=0)and
          np.array_equal(data[:,:,6:].min(axis=2),data[:,:,4]),'inconsistent costs')
    return data


def census(binary,policy,n):
    p=Panel(n)
    inputs=np.array([[a,b]for b in range(1<<n)for a in range(1<<n)])
    score=p.base[inputs].sum(1,dtype=np.int16)
    _,_,fees,_,_=measure(binary,n,inputs,score)
    count=0
    cells=0
    pending=[]
    limit=0
    best={}
    totals={}
    def classify():
        nonlocal pending,limit
        inds,seeds=(np.concatenate(v)for v in zip(*pending))
        data=compare(policy,p,score,fees[:,:,1],inds,seeds)
        for choice,label in ((0,'unknown'),(1,'halves'),(3,'positive')):
            values,gain,den=comparison(data,choice)
            for k,delta in zip(METRICS.split(),gain,strict=True):
                key=label,k
                a,b=totals.get(key,(0,0))
                totals[key]=(a+int(np.count_nonzero(delta)),b+int(delta.sum(dtype=np.int64)))
                j=int(delta.argmax())
                if key not in best or best[key][0]<int(delta[j]):
                    best[key]=(int(delta[j]),den,inputs[inds[j]].tolist(),int(seeds[j]),
                               tuple(values[j]),data[j].copy())
        pending=[]
        limit=0
    for a in assignments(n):
        if n==6 and sorted(a)!=list(range(2,8)):continue
        for sent,inds,seeds in subsets(a,score):
            count+=sent
            if len(inds):
                cells+=len(inds)
                pending.append((inds,seeds))
                limit+=len(inds)
                if limit>=8192:classify()
    if pending:classify()
    check(count=={3:216,4:19008,5:1123200,6:699840}[n],'incomplete joint grid')
    print(n,count,cells,[(k,totals[k][0],v[0])for k,v in best.items()if k[1]=='target'],flush=True)
    return p,count,cells,best,totals


def run(binary,policy,build,out,through=6):
    summary=[]
    maxima=[]
    acts=[]
    deletions=[]
    seen=set()
    panels={}
    for n in range(3,through+1):
        p,num,total,wins,counts=census(binary,policy,n)
        panels[n]=p
        for law in ('unknown','halves','positive'):
            for metric in ('second','stop','target','first','later','informed'):
                key=law,metric
                cases,loss=counts.get(key,(0,0))
                summary.append((n,law,metric,num,num*len(p.full),total,64 if law=='positive' else 8,
                                cases,loss,wins[key][0]if total else 0))
                if not loss or metric not in ('target','second'):continue
                maximum,den,cols,seed,values,expected=wins[key]
                tag=n,law,metric
                tree=p.full[seed]
                for i,j in combinations(range(n),2):
                    mask=(1<<i)|(1<<j)
                    check(sorted((a&mask,b&mask)for a,b in cols[:4])==
                          sorted((a&mask,b&mask)for a,b in cols[4:]),'unequal pair law')
                maxima.append((*tag,den,maximum,seed,encode(tree),text(p.own[seed]),
                               text(x[0]for x in cols),text(x[1]for x in cols),*values))
                mat,costs=prices(build,p,tree,cols)
                for i,w in enumerate(WEIGHTS):
                    row,act,response=literal(n,mat,costs,w)
                    check(tuple(expected[i,:len(row)])==row,'lost conditional branch')
                    acts.append((*tag,LABELS[i],*row[:6],text(row[6:]),act,response))
                if key in seen:continue
                seen.add(key)
                for cut,t,digits in [('tip'+str(j),smaller(tree,j),
                         [[drop(m,j)for m in row]for row in cols])for j in range(n)if n>3]+[
                         ('column'+str(j),tree,[[row[1-j]]for row in cols])for j in range(2)]:
                    k=t[0].bit_length()
                    mat,costs=prices(build,panels[k],t,digits)
                    flat=len({tuple(v)for v in digits})
                    spread=int(np.ptp(mat[:,0]))
                    strict=0
                    if flat==8 and not spread:
                        index={'unknown':[0],'halves':[1,2],'positive':[3,4]}[law]
                        z=np.array([literal(k,mat,costs,WEIGHTS[q])[0][:6]for q in index]).sum(0)
                        strict=int(z[3 if metric=='target' else 1]-z[4])
                        check(strict==0,'smaller obstruction found')
                    deletions.append((*tag,cut,k,len(digits[0]),flat,spread,strict))
    table(out/'joint-two.tsv','n law metric carriers starts eligible denominator cases loss maximum',summary)
    table(out/'joint-two-max.tsv','n law metric denominator gain index tree actions left right '+NAMES,maxima)
    table(out/'joint-two-branches.tsv','n law metric prior '+NAMES+' candidates first follow',acts)
    table(out/'joint-two-drop.tsv','n law metric cut tips width distinct spread strict',deletions)


if __name__=='__main__':
    run(*map(Path,sys.argv[1:5]),*map(int,sys.argv[5:]))
