"""Small assignment oracles, explicit named trees and a second count of d6."""
from collections import Counter
from itertools import permutations,product
from random import Random
from subprocess import check_output,run,DEVNULL

from a15_marked_oracle import trees
from a26_marked import check,key,read,table
from a27_marked_check import sankoff
from a31_d6_literal import readings,L,R
from a34_d6 import SMALL,MENUS
from a34_d6_one import common
from a34_d6_anchor import emit
from a34_d6_report import EARLY,FIELDS


def assignments(build,stats):
    rng=Random(1707735)
    trials=[]
    for _ in range(48):
        demands=[(rng.randrange(3),rng.randrange(5))for i in range(5)]
        slots=[(rng.randrange(-1,3),rng.randrange(5))for i in range(5)]
        for room in range(9):
            def cost(order,ignore):
                return sum(d+s<=room and (ignore or g==h or h<0)
                           for (g,d),(h,s) in zip(order,slots,strict=True))
            answer,free=[max(cost(order,ignore)for order in permutations(demands))
                         for ignore in (False,True)]
            A,B=([sum(d==i for g,d in items)for i in range(9)]for items in (demands,slots))
            check(free==common(A,B,room,False)==common(A,B,room,True),
                  'wrong scalar matching on disjoint readings')
            trials.append(((room,5,*(v for a,b in zip(demands,slots,strict=True)for v in a+b)),answer))
            stats['assignments']+=1
            stats['separated']+=answer<free
    lines=''.join(' '.join(map(str,row))+'\n'for row,n in trials)
    outputs=check_output([build/'condition','--literal'],input=lines.encode())
    check(list(map(int,outputs.split()))==[n for row,n in trials],'incorrect labelled matching')
    check(stats['separated'],'missing label control')


def named(build,stats):
    rng=Random(1815960)
    root=build/'literal'
    A,D=root/'first',root/'later'
    A.mkdir(parents=True,exist_ok=True)
    D.mkdir(exist_ok=True)
    new=tuple(range(16,22))
    def write(path,cells,tag=()):
        with path.open('w')as stream:
            print(*tag,len(cells),*(w for row in cells for w in row),file=stream)
    def soft(menu):
        for cells in zip(*menu,strict=True):
            i,j=map(min,zip(*cells,strict=True))
            yield min(i,j)*4+(i<=j)+2*(j<=i)
    for constant,axis in product((False,True),(0,1,2,3,14,15)):
        cols=[]
        for i in range(22):
            x=[rng.choice((1,1,2,2,3))for _ in range(5)]
            y=[rng.choice((1,1,2,2,3))for _ in range(4)]
            if i not in L and (constant or i not in new):x=[1]*5
            if i not in R:y=[1]*4
            if i in (9,10):y=cols[8][5:]
            if i==11:y=cols[6][5:]
            cols.append(tuple(x)+tuple(y))
        X,Y=([[sankoff(t,col)for col in cols]for t in menu]
             for menu in (trees(31),trees(15<<5)))
        scores=Counter()
        for x,y in product(X,Y):
            scores[sum(min(l[i]+r[j]+(i!=j)for i in (0,1)for j in (0,1))
                       for l,r in zip(x,y,strict=True))]+=1
        stats['named_pairs']+=sum(scores.values())
        u,v=tuple(soft(X)),tuple(soft(Y))
        fee=tuple(x//4+y//4+int(not x&y&3)for x,y in zip(u,v,strict=True))
        write(A/'d6-left.txt',readings(X,L[:4]),(0,))
        write(A/'d6-pair.txt',readings(X,(0,2)),(0,))
        write(D/'d6-right.txt',readings(Y,R))
        write(D/'d6-duo.txt',readings(X,L[4:]))
        write(D/'d6-left.txt',readings(X,L))
        write(D/'d6-bridge.txt',readings(X,(0,2,14,15)))
        write(root/'tail',readings(X,new))
        (root/'map0').write_text('0 0 1\n')
        (root/'aligned').write_text('')
        tips=[sum(cols[i][t]<<(2*j)for j,i in enumerate(new+(axis,)))for t in range(5)]
        bank=[[(5,tips,())]]
        raw=check_output([build/'anchor'],input=emit(bank,1,False),stderr=DEVNULL)
        true=sorted(row for row in readings(X,new+(axis,))if row[1]>>24<=1)
        write(root/'expected',true)
        check(raw==(root/'expected').read_bytes(),'wrong anchored Fitch histogram')
        (root/'anchors').write_bytes(f'{axis} 1 0 '.encode()+raw)
        rows=[]
        for n in range(13):
            rows.append((126,1,n+1,0,0,0,0,0,0,24,1,9999,9999,len(X),len(Y),n,*fee,*u,*v))
        def evaluate(tool,header):
            lines=''.join(' '.join(map(str,header+row))+'\n'for row in rows)
            ans=[check_output([build/tool,A,D,D,root,replay],input=lines.encode(),stderr=DEVNULL)
                 for replay in ('0','1')]
            check(ans[0]==ans[1],'different literal prices')
            return [int(line.split()[-1])for line in ans[0].splitlines()[1:]]
        before=evaluate('price',())
        after=evaluate('condition',(0,axis,9999))
        for n,(a,b)in enumerate(zip(before,after,strict=True)):
            count=sum(v for k,v in scores.items()if k<=sum(fee)+n)
            check(count<=b<=a<=len(X)*len(Y),'invalid literal upper')
            check(not constant or b==count,'different full price')
            stats['prices']+=1
            stats['exact']+=constant
            stats['relaxed']+=b>count
            stats['tighter']+=b<a
    check(stats['relaxed']and stats['tighter'],'missing strict literal controls')


def literal(build,out,fresh):
    stats=Counter()
    assignments(build,stats)
    named(build,stats)
    file='d6-literal.tsv'
    columns='assignments separated named_pairs prices exact relaxed tighter'
    table((out if fresh else build)/file,columns,[tuple(stats[k]for k in columns.split())])
    if not fresh:run(['cmp',build/file,out/file],check=True)
    print('d6 controls',dict(stats),flush=True)


def verify(p,out,small,old=None):
    """Debit each original witness once and push the changes through aliases."""
    from a34_d6_one import initial
    anchor={}
    for t in read(p.a33,'d6-tail.tsv'):
        r=key(t)
        i=int(t['rank'])
        anchor[r,i]=tuple(int(t[k])for k in ('left','right','extra','key','joint'))
    fees={}
    for z in read(out,'d6-condition.tsv'):
        k=(key(z),int(z['rank']),int(z['site']))
        check(k not in fees,'duplicate conditional quote')
        fees[k]=int(z['previous']),int(z['joint'])
    inventory={int(z['key']):int(z['rows'])for z in read(out,'d6-right-keys.tsv')}
    initial_bills={(key(z),int(z['extra'])):int(z['joint'])
                   for z in read(p.a33,'d6-receipts.tsv')if key(z)in MENUS}
    initial_bills.update({(key(z),int(z['extra'])):int(z['factors'])
                          for z in read(p.a26,'d6-receipts.tsv')if key(z)in SMALL})
    rebate={k:[0]*len(FIELDS)for k in initial_bills}
    start=Counter()
    def spend(r,e,v):
        start[r,e]+=v[0]
        q=rebate[r,e]
        prior=v[0]
        for j,n in enumerate(v):
            check(0<=n<=prior,'nonmonotone quote')
            q[j]+=v[0]-n
            prior=n
    segments=Counter()
    priority={((key(z)),int(z['rank'])):tuple(map(int,z.values()))
              for z in read(out,'d6-focus.tsv')}
    money={(key(z),int(z['extra'])):int(z['weight'])for z in read(p.a33,'d6-sweep.tsv')}
    right=(171,179,4,398,408,405)
    check(len(priority)==54,'wrong focus size')
    with (out/'d6-rows.tsv').open()as new,(p.a32/'d6-rows.tsv').open()as prior:
        with (out/'d6-widen.tsv').open()as extra:
            for stream in (new,prior,extra):next(stream)
            wide=tuple(map(int,next(extra).split()))
            for a,b in zip(prior,new,strict=True):
                box,c,i,x,y,e,l,h,f,m,t,al,s,v,u,q,w=map(int,b.split())
                r=box,c
                check(tuple(map(int,a.split(None,7)[:7]))==(box,c,i,x,y,e,l),
                      'different A32 witness')
                baseline=int(a.rsplit(None,1)[-1])
                expected=0 if (r,i)in anchor else 1 if m>=0 else 2
                segments[expected]+=1
                if not expected:
                    check(anchor.pop((r,i))==(x,y,e,m,v)and u==v<=baseline,
                          'changed A33 price')
                else:check(v==baseline,'missing A32 input')
                check(t==expected and r in MENUS,'misplaced transfer')
                values=[v,v if t==2 else u,u,q,w]
                for site in (735,813):
                    if m in (24,83,87):
                        cost,best=fees.pop((r,i,site))
                        check(cost==w and 0<=best<=w,'incorrect anchor clipping')
                        values.append(min(values[-1],best))
                    else:values.append(values[-1])
                if wide[:3]==(box,c,i):
                    check(wide[3:7]==(x,y,e,h) and wide[8]==w and 0<=wide[9]<=w,'bad right extension')
                    inventory[wide[7]]-=1
                    values.append(min(values[-1],wide[-1]))
                    wide=tuple(map(int,next(extra,'').split()))
                else:values.append(values[-1])
                spend(r,e,values+[values[-1]]*4)
                if t==0 and m in (24,83) and h in right:
                    check(priority.pop((r,i))==(*r,i,x,y,e,m,f,l,h,right.index(h)+1,
                          s,values[-1],money[r,e]*values[-1]),'different focus terms')
            check(not wide and not any(inventory.values()),'missing or unused wider claim')
    check(not fees and not anchor and not priority and segments=={0:16384,1:211127,2:252489},
          'incomplete old terms')
    n=0
    with (out/'d6-one.tsv').open()as stream:
        next(stream)
        for t,line in zip(initial(p,small)if old is None else old,stream,strict=True):
            b,c,i,x,y,e,l,h,k,s,v,a,g,f,d,u=map(int,line.split())
            check(t[1:]==((b,c),i,x,y,e,v)and u<=f<=v and max(a,g)<=v,'changed A26 term')
            spend((b,c),e,[v]*len(EARLY)+[a,min(a,g),d,u])
            n+=1
    check(n==449244,'wrong number of positive box 1 terms')
    prior={key(z):int(z['joint'])for z in read(p.a33,'d6-ledgers.tsv')}
    expected={a:[v]*len(FIELDS)for a,v in prior.items()}
    for z in read(out,'d6-receipts.tsv'):
        r,e=key(z),int(z['extra'])
        orig=initial_bills.pop((r,e))
        k=min(p.meta[a]for a in p.aliases[r])
        check(int(z['k'])==k and int(z['frozen'])==orig-start[r,e]>=0,
              'wrong regional reserve')
        for j,f in enumerate(FIELDS):
            saved=rebate[r,e][j]
            check(int(z[f])==orig-saved,'different regional result')
            for a in p.aliases[r]:
                index=e+k-p.meta[a]
                if 0<=index<len(p.copies[a]):
                    expected[a][j]-=saved*p.copies[a][index]*p.ways[a]
    check(not initial_bills,'missing region')
    ledger={key(z):[int(z[f])for f in FIELDS]for z in read(out,'d6-ledgers.tsv')}
    check(len(ledger)==552 and ledger==expected,'wrong exterior receipts')
    sums=tuple(map(sum,zip(*expected.values(),strict=True)))
    z,=read(out,'d6-final.tsv')
    check(tuple(int(z[f])for f in FIELDS)==sums,'wrong global bill')
    check(int(z['classes'])==len(ledger) and int(z['improved'])==
          sum(a[-1]<a[0]for a in expected.values())and int(z['zero'])==
          sum(a[-1]==0 for a in expected.values()),'wrong class totals')
    index=1
    for z in read(out,'d6-actions.tsv'):
        check(z['action']==FIELDS[index]and int(z['before'])==sums[index-1]and
              int(z['after'])==sums[index]and int(z['saved'])==sums[index-1]-sums[index],
              'wrong action total')
        index+=1
    check(index==len(FIELDS),'missing action')
    print('d6 verified',sums[-1],flush=True)
