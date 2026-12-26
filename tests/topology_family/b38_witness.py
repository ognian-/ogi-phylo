"""Positive term witnesses and a necessary clade test, judged on actual paid transitions."""
from collections import Counter, defaultdict
from pathlib import Path
import csv
import sys
import shutil
from optimal import check
from b29_reply_verify import emit, record, rows
from b36_siblings import native
from b37_round import inventory


def indices(mask):
    while mask:
        yield (mask&-mask).bit_length()-1
        mask&=mask-1


def queries(source,log,out,tmp):
    csv.field_size_limit(2**25)
    offers,_=inventory(source)
    history=list(rows(log/'flow.tsv'))
    stages=[r['stage'] for r in history[1:]]
    late=sum(1<<j for j,s in enumerate(stages) if s.startswith('P') and int(s[1:])>=3)
    check(late and history[0]['stage']=='start' and len(set(stages))==len(stages),'stages')
    keep=[0]*len(offers)
    for r,f in zip(rows(log/'kept.tsv'),history,strict=True):
        check(f['stage']==r['stage'],'wrong gates')
        if r['stage']=='start' or r['markets']=='-':continue
        bit=1<<stages.index(r['stage'])
        for m in r['markets'].split(','):
            i=int(m.split(':')[0])
            check(not keep[i]&bit,'repeated market')
            keep[i]|=bit
    owned=defaultdict(int)
    before=defaultdict(int)
    grant_reads=0
    with (tmp/'changes.txt').open()as f:
        check(int(next(f))==len(stages),'missing jobs')
        for j,r in enumerate(history[1:]):
            n=int(next(f))
            check(int(r['rights'])==n,'missing grants')
            bit=1<<j
            grant_reads+=n
            prev=0 if r['from']=='start' else 1<<stages.index(r['from'])
            for _ in range(n):
                x,v=map(int,next(f).split())
                check(not owned[x]&bit and bool(owned[x]&prev)==(v==0),'wrong transition')
                owned[x]|=bit
                if not v:before[x]|=bit
        check(not f.read(),'extra changes')
    sizes=[]
    active=[]
    bills=[Counter()for _ in stages]
    tested=0
    with (tmp/'queries.txt').open('w')as f:
        print(late,file=f)
        with (tmp/'menus.txt').open()as g:
            for i,line in enumerate(g):
                index,m,l,u,*keys=line.split()
                k=keep[i]
                check(i==int(index)and m in offers,'market order')
                keys=list(map(int,keys))
                l,u=int(l),int(u)
                lo,hi=keys[:l],keys[l:]
                check(sorted({x for x,y in offers[m]})==lo and sorted({y for x,y in offers[m]})==hi
                      and len(hi)==u,'lost roles')
                roles=defaultdict(int)
                changed=0
                for a,b in offers[m]:
                    tested+=1
                    now=k&~(owned.get(a,0)|owned.get(b,0))
                    old=k&~(before.get(a,0)|before.get(b,0))
                    check(not now&~old,'new eligibility')
                    changed|=now^old
                    roles[a]|=now
                    roles[b]|=now
                unchanged=k&~changed
                cells={}
                for j in indices(k):
                    bit=1<<j
                    x=sum(bool(roles[a]&bit)for a in lo)
                    y=sum(bool(roles[b]&bit)for b in hi)
                    check(x*y>=2,'ineligible role')
                    bill=bills[j]
                    bill['cells']+=x*y
                    bill['probes']+=x+y+2
                    bill['screened']+=1
                    bill['eligibility']+=int(bool(changed&bit))
                    if unchanged&bit:cells[j]=x*y
                print(i,m,l,u,unchanged,*(v for x in keys for v in (x,roles[x]&unchanged)),file=f)
                sizes.append(cells)
                active.append(unchanged)
    check(len(sizes)==len(offers),'incomplete tables')
    for s,b,r in zip(stages,bills,rows(out/'reuse.tsv'),strict=True):
        check(s==r['stage']and all(int(r[k])==b[k]for k in ('cells','probes','screened','eligibility')),
              'different menu costs')
    return stages,late,active,sizes,grant_reads,tested


def witness(out,tmp,verify,prepared):
    stages,late,active,sizes,reads,pairs=prepared
    dense=record(out/'passes.tsv')
    old=list(rows(out/'reuse.tsv'))
    observed=[Counter()for _ in stages]
    yes=[]
    no=[]
    tests=0
    for i,r in enumerate(rows(tmp/'necessary.tsv')):
        on,x,y=int(r['active']),int(r['changed']),int(r['possible'])
        check(int(r['market'])==i and on==active[i] and not x&~y and not y&~on,'impossible clade')
        yes.append(x)
        no.append(on&~y)
        tests+=int(r['tests'])
        for j,amount in sizes[i].items():
            b=observed[j]
            if x>>j&1:
                b['changed']+=1
                b['changed_cells']+=amount
            else:
                b['unchanged']+=1
                b['saved_cells']+=amount
            if not y>>j&1:
                b['certain']+=1
                b['safe_cells']+=amount
    check(len(active)==len(yes)==dense['menus'],'missing markets')
    for j,r in enumerate(old):
        check(all(int(r[k])==observed[j][k]for k in ('changed','unchanged','saved_cells')),
              'failed to reproduce dense pass')
    result=[]
    totals=[]
    prior={}
    with (tmp/'witness-mask.tsv').open()as f:
        it=iter(csv.DictReader(f,delimiter='\t'))
        for scope in ('all','late'):
            jobs=late if scope=='late' else (1<<len(stages))-1
            for quota in (1,4):
                for base in (0,1):
                    values=[]
                    freq=[Counter()for _ in stages]
                    for i,x in enumerate(yes):
                        r=next(it)
                        y=int(r['positive'])
                        check(int(r['market'])==i and r['scope']==scope and int(r['quota'])==quota
                              and int(r['base'])==base and not y&~(jobs&x),'false witness')
                        if base:check(not prior[scope,quota,0][i]&~y,'lost free proof')
                        if scope=='late':
                            check(y==prior['all',quota,base][i]&jobs,'future grant leakage')
                        values.append(y)
                        for j in indices(y):
                            freq[j]['proved']+=1
                            freq[j]['cells']+=sizes[i][j]
                    prior[scope,quota,base]=values
                    sums=Counter()
                    for j in indices(jobs):
                        z=observed[j]
                        q=freq[j]
                        b=int(old[j]['cells'])
                        payment=[b,z['changed'],z['changed_cells'],q['proved'],q['cells'],
                                 z['unchanged'],z['saved_cells'],z['certain'],z['safe_cells'],
                                 b-z['safe_cells'],b-z['saved_cells']]
                        result.append([scope,quota,base,stages[j],*payment])
                        sums.update(dict(enumerate(payment)))
                    totals.append([scope,quota,base,*(sums[i]for i in range(len(payment)))])
        check(next(it,None)is None,'extra witness')
    labels='cells changed changed_cells proved proved_cells unchanged reusable certain safe_cells reprice_clade reprice_dense'
    for title,extra,items in [('witness','stage ',result),('witness-total','',totals)]:
        emit(out/(title+'.tsv'),('scope quota base '+extra+labels).split(),items,verify)
    emit(out/'witness-input.tsv','grants pairs markets eligible clade_tests'.split(),
         [[reads,pairs,len(active),sum(x.bit_count()for x in active),tests]],verify)
    grouped=[]
    for j,(r,b)in enumerate(zip(rows(tmp/'grouped.tsv'),observed,strict=True)):
        line={k:int(v)for k,v in r.items()}
        check(line.pop('job')==j and line['nodes']==2*line['added']-1 and
              line['menus']==dense['menus'] and line['active']==b['changed']+b['unchanged']
              ==line['yes']+b['certain']and line['direct']>=line['active']and
              line['yes']<=line['leaves']<=line['probes']and line['bytes']>0,'wrong cluster counts')
        grouped.append(dict(stage=stages[j],**line))
    check(sum(v['direct']for v in grouped)==tests,'missing split comparisons')
    emit(out/'grouped.tsv',list(grouped[0]),[v.values()for v in grouped],verify)
    print(out.name,'late',totals[-1],'early repricing',
          sum(int(r['cells'])for j,r in enumerate(old)if not late>>j&1),flush=True)


def validate(out,tmp,verify):
    dense=record(out/'passes.tsv')
    bills=list(rows(tmp/'witness-bill.tsv'))
    check(len(bills)==8,'missing pass')
    for r in bills:
        z={k:int(v)for k,v in r.items()if k!='scope'}
        n=z['products']
        m=z['selected']
        check(0<z['enabled']<=z['tag_tests']<=n==dense['products'] and z['enabled']<=m<=n
              and z['setup']==(1+2*z['base'])*n and z['visits']==2*m and z['joins']==5*m
              and 0<z['markets']<=dense['menus']and z['states_checked']==2*z['states']
              and 0<z['role_visits']<=z['placements_checked']==dense['role_visits'],'witness accounting')
    def clocks(folder):
        times=list(rows(folder/'witness-time.tsv'))
        check(len(times)==32,'missing times')
        for i,r in enumerate(times):
            check(all(r[k]==bills[i//4][k]for k in ('scope','quota','base'))and
                  int(r['repeat'])==i%4 and all(int(v)>0 for k,v in r.items()if k.endswith('_ns')),'clock')
    clocks(tmp)
    if verify:
        clocks(out)
        check((out/'witness-bill.tsv').read_bytes()==(tmp/'witness-bill.tsv').read_bytes(),'lost bill')
    else:
        for name in ('witness-bill','witness-time'):
            shutil.copyfile(tmp/(name+'.tsv'),out/(name+'.tsv'))


def access(log,out,tmp,verify):
    raw=record(log.parent/'trim.tsv')
    lines=[]
    n=None
    for i,(r,q) in enumerate(zip(rows(tmp/'access.tsv'),rows(log/'flow.tsv'),strict=True)):
        z={k:int(v)for k,v in r.items()}
        if not i:
            check(q['stage']=='start'and all(raw[k]==z[k]for k in
                  ('free','live','reached','dead','below','above')),'bad initial trim')
            n=z['dead']
        check(z['paid']==int(q['rights'])==z['usable']+z['dormant']and
              z['active']==int(q['active'])==z['reached']+z['dead']and
              z['added']==int(q['added'])and z['free']==raw['free'] and
              z['visits']==z['free']+raw['placements']and z['dormant']<=z['dead'] and
              max(z['below'],z['above'])<=z['dead']<=z['below']+z['above'] and
              z['dead']<=z['unreached_somewhere']and z['reactivated']<=n and
              z['dormant_added']<=min(z['dormant'],z['added'])and
              z['added']-z['dormant_added']<=z['added_hits']<=int(q['edges']),
              'invalid access')
        lines.append((q['stage'],*z.values()))
    emit(out/'access.tsv',['stage',*z],lines,verify)


def run(binary,source,log,out,tmp,verify):
    prepared=queries(source,log,out,tmp)
    native(binary,'witness',source,tmp)
    witness(out,tmp,verify,prepared)
    validate(out,tmp,verify)
    access(log,out,tmp,verify)


if __name__=='__main__':
    run(*map(Path,sys.argv[1:6]),'--check'in sys.argv)
