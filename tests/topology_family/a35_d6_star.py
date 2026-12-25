"""Resolve the nested children before applying an allowance at the top star."""
from collections import Counter
from itertools import product
from math import prod
from subprocess import run

from a26_marked import check,table
from a26_marked_prices import hierarchy
from a31_d6 import LEFT
from a33_d6_tail import SITES

PANEL=LEFT+SITES+(1671,)


def pack(bits,digits):
    return sum(v<<(bits*i)for i,v in enumerate(digits))


def exact_children(info,side,w,sites,reverse=False):
    _,_,ids,_,q,_,factors=info
    nodes,total=hierarchy(factors[side],w)
    check(sum(len(t)for d,t,c in nodes)<=31,'wide nested scores')
    columns=[q[ids.index(s)]for s in sites]
    packed=[pack(2,row)for row in zip(*columns,strict=True)]
    menus=[]
    for i,(degree,tips,children)in enumerate(nodes):
        blocks=[{(packed[t],0):1}for t in tips]+[menus[k]for k in children]
        if reverse:blocks.reverse()
        if i==len(nodes)-1:
            raw=Counter()
            for terms in product(*(a.items()for a in blocks)):
                masks=tuple(sorted(k[0]for k,v in terms))
                raw[masks,sum(k[1]for k,v in terms)]+=prod(v for k,v in terms)
            check(sum(raw.values())*prod(range(1,2*degree-2,2))==total,'wrong star volume')
            return total,sorted(raw.items())
        check(degree<=9,'unbounded child degree')
        part={1<<i:group for i,group in enumerate(blocks)}
        for mask in range(1,1<<degree):
            if mask in part:continue
            entries=Counter()
            j=(mask-1)&mask
            while j:
                if j&mask&-mask:
                    for (m,s),v in part[j].items():
                        for (n,t),u in part[j^mask].items():
                            common=m&n
                            missing=[not common&(3<<(2*k))for k in range(len(sites))]
                            root=common|3*pack(2,missing)
                            entries[root,s+t+pack(4,missing)]+=u*v
                j=(j-1)&mask
            part[mask]=entries
        menus.append(part[(1<<degree)-1])


def emit(options):
    lines=[]
    for masks,paid,cap,opposite,room in options:
        lines.append(' '.join(map(str,(len(masks),len(cap),room,pack(2,opposite),paid,*cap,*masks))))
    return ('\n'.join(lines)+'\n').encode()


def key_data(infos,quotes,contexts,replay):
    from a35_d6 import LI
    groups={}
    for t,c in zip(quotes,contexts,strict=True):
        if not t.previous:continue
        groups.setdefault(t.measured,{}).setdefault((t.r,t.x),[]).append((t,c))
    inventory={}
    for key,words in groups.items():
        by_probe={}
        for (r,x),rows in words.items():
            nodes,_=hierarchy(infos[r][-1][0],x)
            if max((d for d,t,c in nodes[:-1]),default=0)>9 or nodes[-1][0]>21:continue
            volume,current=exact_children(infos[r],0,x,PANEL,replay)
            probe=tuple(current)
            by_probe.setdefault(probe,[]).extend(rows)
        inventory[key]=[]
        for probe,rows in by_probe.items():
            mass=Counter()
            for t,c in rows:
                cap=tuple(c.fees[i]-c.R[6][i]//4 for i in LI)
                opp=tuple(c.R[6][i]&3 for i in LI)
                mass[cap,opp,t.room]+=t.previous*t.weight
            ordered=sorted(mass,key=lambda k:(-mass[k],k))
            topcap=ordered[0][0]
            max_room=max(k[2]for k in mass)
            total=sum(mass.values())
            estimate=sum(prod((n+1)*(n+2)//2 for n in Counter(masks).values())
                         for (masks,s),count in probe)
            inventory[key].append((total,estimate,max_room,probe,rows,mass,topcap))
        inventory[key].sort(key=lambda obj:(-obj[0],obj[3]))
    return inventory


def request(probe,cap,opposite,room):
    check(max(cap)+room<=7 and min(cap)>=0,'invalid detached thresholds')
    return [(m,s,cap,opposite,room)for (m,s),v in probe]

# Coarse opposite masks on 960 include both root colors for each focus.
PRIMARY=(24,83)
DEFAULT_OPPOSITE=(2,2,2,1,3,2,2,1,1,1,1,1,2)


def main_profiles(inv):
    for k in PRIMARY:
        z=inv[k][0]
        caps=tuple(1 if k==83 and j==1 else 2 for j in range(len(PANEL)))
        yield k,0,z,caps,DEFAULT_OPPOSITE,3


def queries(programs):
    return [t for k,i,z,cap,opposite,room in programs
            for t in request(z[3],cap,opposite,room)]


def normalized(q):
    """A coordinate common to every child makes no junction payment.

    Every submultiset has a deterministic root there. Its intersection
    with the exterior equals the common mask intersected with the
    opposite. Preserve the number of child colors for the subset check.
    """
    masks,paid,caps,opposite,room=q
    common=masks[0]
    for m in masks[1:]:common&=m
    variable=sum(3<<(2*j)for j in range(len(caps))if not common&(3<<(2*j)))
    canonical=tuple(sorted((m&variable)|common for m in masks))
    if len(set(canonical))!=len(set(masks)):canonical=masks
    return canonical,paid,caps,opposite,room


def solve(build,programs,label,target,replay):
    raw=target/f'd6-{label}.txt'
    log=target/f'{label}.log'
    work=queries(programs)
    if not replay:
        with raw.open('wb')as stream,log.open('wb')as trace:
            run([build/'star','0'],input=emit(work),stdout=stream,stderr=trace,check=True)
        return
    selected={}
    cases=[]
    index=[]
    for q in work:
        i=selected.setdefault(normalized(q),len(cases))
        index.append(i)
        if i==len(cases):cases.append(q)
    print('d6 independent cases',label,len(cases),'of',len(work),flush=True)
    with (build/'distinct.txt').open('wb')as stream,(build/'distinct.log').open('wb')as trace:
        run([build/'star','1'],input=emit(cases),stdout=stream,stderr=trace,check=True)
    lines=(build/'distinct.txt').read_bytes().splitlines(keepends=True)
    stats=[s for s in (build/'distinct.log').read_bytes().splitlines(keepends=True)
           if s.startswith(b'measured ')]
    check(len(lines)==len(stats)==len(cases),'incomplete reverse cases')
    # Expand only in the temporary replay directory. Published product
    # counts always refer to the unmerged primary acquisition.
    with raw.open('wb')as stream,log.open('wb')as trace:
        for i in index:
            stream.write(lines[i])
            trace.write(stats[i])


def combine(build,target,programs,inputs,work):
    from a32_d6 import cells
    records=[]
    lookup={}
    summaries=[]
    with (build/'joint').open('w')as stream:
        for i,(k,j,z,caps,opp,room)in enumerate(programs):
            total,estimate,max_room,probe,rows,mass,topcap=z
            aggregate=Counter()
            for item,((m,paid),weight)in enumerate(probe):
                metrics=next(work)
                block=cells(next(inputs))
                check(len(block)==metrics[-1],'incomplete joint profile')
                summaries.append((i,item,len(m),weight,*metrics))
                for (root,score),n in block.items():
                    check(sum(max(0,(score>>(4*d)&15)+int(not (root>>(2*d))&o)-c)
                              for d,(c,o)in enumerate(zip(caps,opp,strict=True)))<=room,
                          'excess joint charge')
                    aggregate[root,score]+=n*weight
            for t,c in rows:
                check((t.r,t.i)not in lookup,'duplicate star')
                lookup[t.r,t.i]=i
            volume=rows[0][1].L[-1]
            check(sum(aggregate.values())<=volume,'too many star trees')
            check(all(c.L[-1]==volume for t,c in rows),'nonuniform hierarchy')
            print(room,pack(2,opp),pack(4,caps),len(aggregate),
                  *(w for (m,s),v in sorted(aggregate.items())for w in (m,s,v)),file=stream)
            records.append((i,k,j,room,''.join(map(str,caps)),''.join(map(str,opp)),
                            len(rows),total,len(probe),len(aggregate),volume,sum(aggregate.values())))
    check(next(inputs,None)is None and next(work,None)is None,'unexpected response')
    table(target/'d6-queries.tsv','profile measured_key variant room allowances opposite '
          'rows weight cases cells volume priced',records)
    table(target/'d6-products.tsv','profile case degree copies subsets splits retained '
          'products tested passed cells',summaries)
    return lookup


def read_joint(build,out,programs,parts):
    def responses():
        for label in parts:
            with (out/f'd6-{label}.txt').open()as stream:yield from stream
    def stats():
        for label in parts:
            with (out/f'{label}.log').open()as stream:
                for line in stream:
                    if line.startswith('measured '):yield tuple(map(int,line.split()[1:]))
    return combine(build,out,programs,responses(),stats())

# Compare the leading exposures at the modal soft allowances. The cost
# budget applies again to every *actual* right reading before use.
ADDITIONAL=(87,90,159,153,242,75)


def additional(inv):
    for k in ADDITIONAL:
        z=inv[k][0]
        yield k,0,z,z[-1],DEFAULT_OPPOSITE,min(z[2],3)


def extension(inv):
    for k in (17,30,46,43,84,7,50,238,109):
        z=inv[k][0]
        yield k,0,z,z[-1],DEFAULT_OPPOSITE,min(z[2],3)


def batches(inv):
    return {'focus':list(main_profiles(inv)),'extra':list(additional(inv)),
            'extension':list(extension(inv))}
