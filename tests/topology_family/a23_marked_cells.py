"""Reconstruct the mandatory part of each A22 contracted skeleton."""
from argparse import ArgumentParser
from pathlib import Path
from subprocess import run
from a15_marked import Fitch, contract, inputs, profiles
from a21_marked import ROOT, pinned, check, read, table


def acquire(data, out):
    base = pinned(data)
    n, cols, boxes, _, cut = inputs(data/'larch3-r21.e5SIe8JE',data/'larch3-A13-B13.Qmik1IPg/run/all')
    fitch = Fitch(cols)
    regions = profiles(base,fitch)
    prior = data/'larch3-A22-B22.UlN4aieW/d6'
    cache = {}
    records = []
    for meta in read(prior/'packing','columns.tsv'):
        b,c = int(meta['box']),int(meta['class'])
        if b not in cache:
            ports,parts,bans = contract(boxes[b],n,cut,regions[b],fitch)
            check(len(ports)+1==int(meta['labels']),'unexpected ports')
            root = (1<<len(ports))-1
            masks = [(sum(v for v in children if v not in parts) | ((root+1) if s==root else 0))
                     for s,children in sorted(parts.items())]
            check(sum(masks)==2*root+1,'unexpected partition')
            cache[b] = ','.join(map(str,masks))
        records.append((b,c,meta['labels'],cache[b],meta['sites']))
    check(len(records)==552,'missing classes')
    out.mkdir(parents=True,exist_ok=True)
    table(out/'cells.tsv','box class labels cells sites',records)


def propose(out,exe):
    old = {}
    records = read(out,'cells.tsv')
    todo = ['box class labels cells sites']
    for i,r in enumerate(records):
        b,c,*k = r.values()
        if old.setdefault(tuple(k),i)==i:
            todo.append(' '.join(r.values()))
    lines = run([str(exe)],input='\n'.join(todo)+'\n',text=True,check=True,
                capture_output=True).stdout.splitlines()
    plans = {}
    for line in lines[1:]:
        b,c,*v = line.split('\t')
        plans.setdefault((b,c),[]).append(v)
    work = []
    for r in records:
        b,c,*k = r.values()
        leader = records[old[tuple(k)]]
        for v in plans[leader['box'],leader['class']]:
            work.append((b,c,*v))
    table(out/'proposals.tsv','box class global reserve variant groups',work)


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('out',type=Path)
    parser.add_argument('--data',type=Path,default=ROOT.parent/'ogi-phylo-results')
    parser.add_argument('--engine',type=Path)
    a = parser.parse_args()
    acquire(a.data,a.out)
    if a.engine:
        propose(a.out,a.engine)
