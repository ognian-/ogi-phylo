"""Small batches of pure, named Fitch responses."""
from subprocess import Popen,PIPE
from a26_marked import check,table
import a34_d6 as mod

LIMIT=15_000_000


def query(nodes,reverse):
    lines=[str(len(nodes))]
    for n,t,c in nodes:
        if reverse:t,c=t[::-1],c[::-1]
        lines.append(' '.join(map(str,(len(t),len(c),*t,*c))))
    return '\n'.join(lines)+'\n'


def measure(engine,out,name,caps,menus,reverse=False):
    """Bound cache retention between complete groups of ten profiles."""
    work=[]
    count=len(menus)
    pos=0
    with (out/f'd6-{name}.txt').open('w')as stream:
        while pos<count:
            start=pos
            with Popen([engine],stdin=PIPE,stdout=stream,stderr=PIPE,text=True)as proc:
                print(len(caps),*caps,file=proc.stdin)
                while pos<count:
                    stop=min(count,pos+10)
                    for i in range(pos,stop):proc.stdin.write(query(menus[i],reverse))
                    proc.stdin.flush()
                    pos=stop
                    if (pos-start)%10:break
                    note=proc.stderr.readline().split()
                    check(len(note)==4 and int(note[1])==pos-start,'missing batch telemetry')
                    print(name,pos,*note[2:],flush=True)
                    if int(note[2])>=LIMIT:break
                proc.stdin.close()
                summary=proc.stderr.read().split()
                check(proc.wait()==0 and len(summary)==3,'incomplete acquisition')
                work.append((name,start,pos,*map(int,summary)))
    return work


def summary(out,work,target):
    data=[]
    for label in dict.fromkeys(t[0]for t in work):
        with (out/f'd6-{label}.txt').open('rb') as stream:
            sizes=[int(line.split(None,1)[0])for line in stream]
        rows=[t for t in work if t[0]==label]
        check(rows[0][1]==0 and rows[-1][2]==len(sizes) and
              all(a[2]==b[1] for a,b in zip(rows,rows[1:])),'incomplete profile inventory')
        data.append((label,len(sizes),sum(sizes),*(sum(t[i]for t in rows)for i in (3,4,5))))
    table(target/'d6-profiles.tsv','profile keys cells stars star_cells products',data)
    table(target/'d6-batches.tsv','profile start end stars star_cells products',work)


def remaining(design_):
    active=mod.keys(design_)
    bank=design_[3][1]
    return [nodes for i,nodes in bank.items()if i not in active]


def combine(design_,p,out,build):
    active=mod.keys(design_)
    bank=design_[3][1]
    known=design_[1]
    with (p.a33/'d6-tail.txt').open('rb')as stream:
        old=dict(zip(known[2],stream,strict=True))
    with (out/'d6-extension.txt').open('rb')as stream,(build/'tail').open('wb')as raw:
        for i in bank:raw.write(old[active[i]] if i in active else next(stream))
        check(next(stream,None)is None,'extra tail profiles')
