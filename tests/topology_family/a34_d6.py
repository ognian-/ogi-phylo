"""Refine the A33 named optimum upper on d6 at certified score 853."""
from collections import Counter
from hashlib import file_digest
from subprocess import Popen,PIPE,run
from functools import lru_cache

from a26_marked import ROOT,check,divided,read,table
from a26_marked_prices import hierarchy
from a28_d6 import MENUS
import a31_d6 as earlier
import a32_d6 as lifted
import a33_d6 as prior
import a33_d6_tail as tail

SMALL=((1,1),(1,3),(1,9))
TARGETS=(24,83,87)
COLUMNS=earlier.PHYSICAL+tail.SITES


def premises(data):
    p,infos=prior.premises(data)
    p.a33=data/'larch3-A33-B33.E0k2xWC6/d6'
    for row in (ROOT/'publication/A33-B33/d6-marked.sha256').read_text().splitlines():
        digest,name=row.split()
        with (p.a33/name).open('rb') as stream:
            check(file_digest(stream,'sha256').hexdigest()==digest,'different A33 receipt')
    return p,{r:infos[r]for r in MENUS},{r:divided(p,r)for r in SMALL}


def design(p,infos):
    top=tail.nlargest(tail.SAMPLE,tail.candidates(p))
    spec=tail.design(p,infos,top)
    groups={r:[(0,*w)for w in words]for r,words in prior.old_rows(p).items()}
    all_=earlier.layout(infos,groups,0,tail.SITES)
    mass,_=earlier.collect(p,groups)
    ds=earlier.designs(infos,groups,mass)
    return top,spec,groups,all_,ds


def keys(design_):
    top,spec,groups,(full,bank),ds=design_
    ids,_,_,right,old=spec
    check(right==ds[1][0],'changed right identifiers')
    active={}
    for word,i in ids.items():
        check(active.setdefault(full[word],i)==i,'inconsistent six-site response')
    check(len(set(active.values()))==len(active)==311,'mixed profile')
    return active


def geometry(info,j,words,columns,replay):
    from a26_marked_check import rebuild
    from a26_marked_prices import curve
    from a27_marked_budget import local_floor
    *_,ids,offers,q,forces,factors=info
    ii=[ids.index(s)for s in columns]
    result={}
    for w in words:
        h,v=hierarchy(factors[j],w)
        if not replay:
            assigned=rebuild(factors[j],w,q)[1]
            dist=[tail.reading(curve(h,col),fee)for col,fee in zip(q,assigned,strict=True)]
            fee=[d[3]for d in dist]
            obs=[4*d[1]+d[2]for d in dist]
        else:
            _,fee,_,_,(a,b),soft=local_floor(factors[j],w,q,forces,range(len(q)))
            obs=[4*t+(1 if a>>i&1 else 2 if b>>i&1 else 3)for i,t in enumerate(soft)]
        red=sum(1<<i for i,t in enumerate(obs) if t&3==1 and t//4==fee[i])
        blue=sum(1<<i for i,t in enumerate(obs) if t&3==2 and t//4==fee[i])
        result[w]=(v,sum(fee),red,blue,tuple(fee[k]for k in ii),tuple(obs[k]for k in ii))
    return result


@lru_cache(maxsize=32)
def positions(ids,columns):
    return tuple(ids.index(s)for s in columns)


def charges(info,columns,A,B,e):
    n,k,ids,h,q,forces,factors=info
    miss=(A[2]&B[3])|(B[2]&A[3])
    room=2*len(q)-k-e-A[1]-B[1]-miss.bit_count()
    fees=tuple(x+y+int(bool(miss>>s&1))
               for s,x,y in zip(positions(tuple(ids),columns),A[4],B[4],strict=True))
    check(room>=0,'negative allowance')
    return room,fees


def history(p):
    from csv import DictReader
    old={r:[]for r in MENUS}
    with (p.a32/'d6-rows.tsv').open()as stream:
        for t in DictReader(stream,delimiter='\t'):
            r=126,int(t['class'])
            check(int(t['rank'])==len(old[r])+1 and int(t['box'])==126,'changed A32 order')
            old[r].append(tuple(int(t[k])for k in ('left','right','extra','key','joint')))
    selected={}
    for t in read(p.a33,'d6-tail.tsv'):
        r,i=(126,int(t['class'])),int(t['rank'])
        a=old[r][i-1]
        check(a[:3]==tuple(int(t[k])for k in ('left','right','extra')) and
              a[-1]==int(t['previous']) and (r,i)not in selected,'retained witness mismatch')
        selected[r,i]=int(t['joint'])
    check(len(selected)==16384,'incomplete sample')
    return old,selected


def encode(p,infos,design_,build,replay,prepared=None):
    top,spec,groups,(ids,bank),ds=design_
    active=keys(design_)
    rows,selected=history(p)
    cohort=Counter()
    with (build/'old').open('w')as stream:
        for r,info in infos.items():
            sides=prepared[r] if prepared else [
                geometry(info,j,sorted({w[1+j]for w in groups[r]}),COLUMNS,replay)
                for j in (0,1)]
            for i,(x,y,e,key,v)in enumerate(rows[r],1):
                check(groups[r][i-1][1:4]==(x,y,e) and key==ds[0][0][r,x],
                      'changed prefix identity')
                a,b=sides[0][x],sides[1][y]
                old=selected.get((r,i),v)
                room,fees=charges(info,COLUMNS,a,b,e)
                new=ids[r,x]
                label=active.get(new,-1)
                group=0 if (r,i)in selected else 1 if label>=0 else 2
                cohort[group]+=1
                print(*r,i,x,y,e,key,ds[1][0][r,y],new,label,group,v,old,a[0],b[0],
                      room,*fees,*a[5],*b[5],file=stream)
            print('d6 priced geometry',r,flush=True)
    check(cohort=={0:16384,1:211127,2:252489},'changed cohort sizes')


def align(p,infos,design_,build,replay):
    top,spec,groups,(ids,bank),ds=design_
    # Identifiers here already follow A31. Recover the exact associations
    # and keep the original two panel projections for the residual.
    earlier.index_files(build,p,infos,groups,ds)
    query=lifted.queries(p,ds)
    if replay:
        from a32_d6_check import lifted as alternative
        lifted.aligned(p.a32,build,query,expand=alternative)
    else:lifted.aligned(p.a32,build,query)
    check((build/'d6-aligned.tsv').read_bytes()==(p.a32/'d6-aligned.tsv').read_bytes(),
          'wrong lifted inventory')


def compute(p,build,out,method,file,log,replay):
    target=build if replay else out
    args=[build/method,p.a28,p.a31,p.a32,build,str(int(replay))]
    if file=='widen':args.append(out/'d6-wider.txt')
    if file=='widen':method=file
    with (build/file).open('rb') as query,(target/f'{method}.log').open('wb') as stats:
        if not replay:
            with (out/log).open('wb') as result:
                run(args,stdin=query,stdout=result,stderr=stats,check=True)
        else:
            with Popen(args,stdin=query,stdout=PIPE,stderr=stats)as proc:
                run(['cmp','-',out/log],stdin=proc.stdout,check=True)
                check(proc.wait()==0,'incomplete replay')
    print('d6 priced',method,'replay',replay,flush=True)


def acquire(p,infos,design_,small,prior,layout,build,out,replay):
    import a34_d6_panels as panels
    import a34_d6_anchor as anchor
    import a34_d6_one as one

    target=build if replay else out
    work=[]
    def measure(label,caps,menus):
        work.extend(panels.measure(build/'left',target,label,caps,menus,replay))
        if replay:
            file=f'd6-{label}.txt'
            run(['cmp',build/file,out/file],check=True)
            (build/file).unlink()
        print('d6 acquired',label,len(menus),flush=True)

    measure('extension',tail.CAPS,panels.remaining(design_))
    for j,label in enumerate(one.LABELS):
        _,menus=one.ordered(layout,prior,j)
        measure(label,one.CAPS[j],menus)
    for program in anchor.PROGRAMS:
        _,bank,_=anchor.inventory(infos,design_,program)
        work.append(anchor.measure(program,bank,build,target,replay))
        if replay:
            file=f'd6-{program[0]}.txt'
            run(['cmp',build/file,out/file],check=True)
            (build/file).unlink()
        print('d6 anchored',program,flush=True)
    return work


def issue(p,infos,design_,small,old,layout,build,out,replay,work):
    import a34_d6_panels as panels
    import a34_d6_anchor as anchor
    import a34_d6_one as one
    import a34_d6_right as wider

    target=build if replay else out
    panels.combine(design_,p,out,build)
    align(p,infos,design_,build,replay)
    encode(p,infos,design_,build,replay)
    compute(p,build,out,'price','old','d6-rows.tsv',replay)
    anchor.charts(infos,design_,anchor.PROGRAMS,build,out,replay)
    compute(p,build,out,'condition','conditional','d6-condition.tsv',replay)
    inv=wider.inventory(p,infos,design_,out)
    work.append(wider.acquire(p,inv,target,replay))
    panels.summary(out,work,target)
    if replay:
        for name in ('d6-profiles.tsv','d6-batches.tsv','d6-wider.txt','d6-right-keys.tsv'):
            run(['cmp',build/name,out/name],check=True)
    wider.encode(infos,inv,build,out,replay)
    compute(p,build,out,'price','widen','d6-widen.tsv',replay)
    (build/'widen').unlink()
    (build/'old').unlink()
    screens=one.pressure(small,one.nlargest(8192,old))
    table(target/'d6-pressure.tsv','test rank site hits pressure sample weight',list(screens))
    if replay:run(['cmp',target/'d6-pressure.tsv',out/'d6-pressure.tsv'],check=True)
    local=one.sides(small,old,replay)
    one.issue(old,small,layout,local,out,target,replay)
    if replay:run(['cmp',target/'d6-one.tsv',out/'d6-one.tsv'],check=True)


def campaign(data,out,build,mode):
    import a34_d6_one as one
    import a34_d6_check as audit
    from a34_d6_report import report
    p,infos,small=premises(data)
    print('d6 premises checked through A33',flush=True)
    audit.literal(build,out,mode=='full')
    if mode!='check':
        design_=design(p,infos)
        old=list(one.initial(p,small))
        layout=one.layout(small,old)
        if mode=='full':
            work=acquire(p,infos,design_,small,old,layout,build,out,False)
            issue(p,infos,design_,small,old,layout,build,out,False,work)
            report(p,out)
        work=acquire(p,infos,design_,small,old,layout,build,out,True)
        issue(p,infos,design_,small,old,layout,build,out,True,work)
    audit.verify(p,out,small,old if mode!='check' else None)
