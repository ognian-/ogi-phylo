"""Settle projection sharing by ordered leaves, exterior and exact named support."""
from collections import defaultdict
from hashlib import sha256
from pathlib import Path
import sys
from campaign import table
from optimal import check
from u29_region import encode
from u30_oracle import decode
from u30_run import rows
from u31_windows import Local
from u36_inputs import Frame,GROUPS
from u36_steer import run,projection
from u37_frame import PREVIOUS


def replay(frame,folder,dest,write=True):
    run(frame,folder,dest,write)
    name=f'u{frame.n}-'
    inputs={(g,z['region']):z for g in GROUPS for z in rows(folder/g/'inputs.tsv')}
    paid={}
    ledger=[]
    seen={}
    saved=defaultdict(int)
    for z in rows(dest/(name+'projections.tsv')):
        k=z['group'],z['region']
        r=Local(inputs[k])
        p,_,mask=projection(r,decode(z['seed'],r.all),frame.label+'/'+r.name)
        key=(r.size,mask,p.width,p.offset,p.above,tuple(p.tips.items()),encode(p.start),p.score)
        result=tuple(z[h] for h in ('optimum','count','visits','signature'))
        check(key and mask==int(z['focus']) and p.score==int(z['initial']) and
              paid.setdefault(key,result)==result,'unlicensed projection')
        address=sha256(repr(key).encode()).hexdigest()
        check(seen.setdefault(address,key)==key,'projection digest collision')
        fee=int(z['setup'])+int(z['solve'])
        ledger.append((*k,address,*result,fee))
        saved[k]=fee
    # Conditions for sharing all five projection queues at a common
    # deadline. Rank and restriction costs are never refunded. Separate
    # trials on the same seed do not get free access to another queue.
    plans=defaultdict(list)
    for z in rows(dest/(name+'steering.tsv')):
        if z['arm']!='refund':
            plans[z['group'],z['region'],z['ceiling']].append(z)
    settled=[]
    for (g,r,h),items in plans.items():
        charge=saved[g,r]
        check(len({z['arm'] for z in items})==len(items)==5 and
              all(int(z['work'])-int(z['sunk'])==charge for z in items),'projection billing drift')
        work=sum(int(z['work']) for z in items)
        settled.append((g,r,h,charge,work,work-4*charge,sum(int(z['reads']) for z in items)))
    table(dest/(name+'projection-keys.tsv'),'group region key optimum count visits signature fee',ledger)
    table(dest/(name+'sharing.tsv'),'group region ceiling fee independent shared rank_reads',settled)


if __name__=='__main__':
    replay(Frame(None,PREVIOUS),*map(Path,sys.argv[1:]))
