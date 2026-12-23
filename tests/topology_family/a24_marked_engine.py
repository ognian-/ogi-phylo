"""Generate and run the physical branch conditions on each local resolution."""
from argparse import ArgumentParser
from pathlib import Path
from subprocess import run
from time import perf_counter
from a21_marked import ROOT,check,f,read,table
from a23_marked_prices import key
from a24_marked_panel import load
from a24_marked_union import make,rules


def bundle(values):
    return ','.join(map(str,values)) or '-'


def encode(terms):
    return bundle(f'{s}/{q}' for s,q in terms)


def decode(s):
    return tuple(tuple(map(int,t.split('/'))) for t in s.split(',')) if s!='-' else ()


def raw(engine,program,queries=((0,0,3),),cap=0):
    n,terms = program
    check(n>=2 and len(terms)<=128 and all(q.bit_length()<=64 for s,q in terms),'unsupported size')
    lines = [f'{n} {cap} {len(terms)}']+[f'{s} {q}' for s,q in terms]+[f'{x} {y} {m}' for x,y,m in queries]
    data = run([str(engine)],input='\n'.join(lines)+'\n',text=True,check=True,capture_output=True)
    records = iter(data.stdout.splitlines())
    width,stages,branches = map(int,next(records).split())
    check(width==f(n).bit_length(),'wrong radix')
    answers = []
    for _,_,m in queries:
        work,peak = map(int,next(records).split())
        rows = {}
        for state in ((0,) if m else (1,2,3)):
            for cost in range(cap+1):
                z = int(next(records))
                check(z>=0,'negative response')
                w = 0
                while z:
                    mass = z&((1<<width)-1)
                    if mass:rows[state,cost,w] = mass
                    w += 1
                    z >>= width
        check(sum(rows.values())<=f(n),'excessive mass')
        answers.append((rows,(stages,branches,work,peak)))
    check(next(records,None) is None,'unread output')
    return answers


def scalar(engine,program):
    (rows,work), = raw(engine,program)
    hist = tuple(rows.get((0,0,w),0) for w in range(1+max((k[2] for k in rows),default=-1)))
    return hist,work


def plan(root,out):
    ledger,grants = [],[]
    cases = {}
    old = {key(r):int(r['transfer']) for r in read(ROOT/'publication/A23-B23','d6-rows.tsv')}
    for r in sorted(read(root,'panel.tsv'),key=lambda r:-old[key(r)]):
        b,c,bb,cc = map(int,r.values())
        if (b,c)!=(bb,cc): continue
        parts,columns,bans = load(root,b,c)
        blocked,labels,proofs = make(parts,columns,bans)
        for i,(gain,cut,active,tests) in sorted(proofs.items()):
            grants.append((b,c,i,gain,cut,bundle(active),bundle(tests)))
        for v in sorted(parts):
            package = rules(len(parts[v]),blocked[v],labels[v])
            number = cases.setdefault(package,len(cases))
            ledger.append((b,c,v,number))
    out.mkdir(parents=True,exist_ok=True)
    table(out/'junctions.tsv','box class mask id',ledger)
    table(out/'grants.tsv','box class site gain cut variable tests',grants)
    table(out/'programs.tsv','id n clades',[(j,n,encode(ts)) for (n,ts),j in cases.items()])


def execute(engine,out,start,step):
    phase=perf_counter()
    for r in read(out,'programs.tsv')[start::step]:
        j = int(r['id'])
        package = int(r['n']),decode(r['clades'])
        name = out/f'hist-{j}.tsv'
        if name.exists():continue
        hist,work = scalar(engine,package)
        table(name,'id histogram stages branches work peak',[(j,bundle(hist),*work)])
        print(j,round(perf_counter()-phase,2),package[0],len(hist),*work,flush=True)


if __name__ == '__main__':
    p = ArgumentParser(description=__doc__)
    p.add_argument('out',type=Path)
    p.add_argument('--root',type=Path)
    p.add_argument('--engine',type=Path)
    p.add_argument('--start',type=int,default=0)
    p.add_argument('--step',type=int,default=1)
    a = p.parse_args()
    if a.root:plan(a.root,a.out)
    if a.engine:execute(a.engine,a.out,a.start,a.step)
