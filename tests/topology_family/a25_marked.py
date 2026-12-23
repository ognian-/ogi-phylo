"""Generate high-credit witness covers from the frozen A24 d6 menus."""
from argparse import ArgumentParser
from collections import defaultdict
from concurrent.futures import ThreadPoolExecutor
from hashlib import file_digest
from pathlib import Path
from subprocess import check_output
from a21_marked import ROOT,check,read,table
from a22_marked_prices import nums
from a23_marked_check import hamming
from a23_marked_prices import key,plans
from a24_marked_panel import load,sources
from a24_marked_prices import references
from a24_marked_union import make


def pack(x):
    check(0<=x<1<<128,'mask overflow')
    return f'{x>>64} {x%2**64}'


def encode(n,k,forces,edges,offers,limit):
    m = sum(not g for g in edges.values())
    lines = [f'{n} {m} {len(edges)-m} {k} {len(offers)} {limit}']
    lines.extend(f'{pack(x)} {pack(y)}' for x,y in forces)
    lines.extend(f'{s} {pack(g)}' for s,g in edges.items())
    lines.extend(f'{h} {pack(u)}' for h,u in offers)
    return ('\n'.join(lines)+'\n').encode()


def binary(column):
    # Every substitution along a binary quotient is a physical change.
    def cut(p):
        return tuple(1 if z&p==z else 2 if not z&p else 3 for z in column)
    return max(map(cut,range(1,8)),key=lambda x:(min(x.count(1),x.count(2)),-x.count(3),x))


def filename(r):
    return 'menu-%d-%d.txt'%r


class Panel:
    def __init__(self,data):
        base,old = sources(data)
        prior = data/'larch3-A24-B24.zSsgzIxi/d6'
        for line in (ROOT/'publication/A24-B24/d6-marked.sha256').read_text().splitlines():
            digest,name = line.split()
            with (prior/name).open('rb') as f:
                check(file_digest(f,'sha256').hexdigest()==digest,'changed A24 receipt')
        self.folder = prior/'panel'
        self.prior = {key(r):int(r['deeper']) for r in read(prior/'tables','d6-ledgers.tsv')}
        self.meta = {key(r):int(r['base'])+int(r['questions'])-853 for r in read(base,'distinguish.tsv')}
        self.copies = {key(r):nums(r,'excess') for r in read(base,'exact-marks.tsv')}
        self.ways = {key(r):int(r['ways']) for r in read(base,'exact-bounds.tsv')}
        self.cols = {key(r):r for r in read(old/'packing','cells.tsv')}
        folder = data/'larch3-A22-B22.UlN4aieW/d6/packing'
        with (folder/'proposals.tsv').open('rb') as f:
            check(file_digest(f,'sha256').hexdigest() ==
                  '82a01660e14c222990f984d35561a64072fae23eecb0c410ed315b5afa8f4fd4','changed A22 plan')
        self.first = {key(r):r for r in read(folder,'proposals.tsv')}
        self.offers = defaultdict(list)
        for r in read(old/'packing','proposals.tsv'): self.offers[key(r)].append(r)
        self.refs = references(self.folder,'panel.tsv')
        self.aliases = defaultdict(list)
        for r,ref in self.refs.items(): self.aliases[ref].append(r)
        check(len(self.prior)==552 and self.prior.keys()==self.refs.keys() and
              len(self.aliases)==250,'menu coverage')
        self.order = sorted(self.aliases,key=lambda ref:-sum(self.prior[j] for j in self.aliases[ref]))

    def menu(self,ref):
        k = min(self.meta[r] for r in self.aliases[ref])
        parts,columns,bans = load(self.folder,*ref)
        root = max(parts)
        n = root.bit_length()
        check(root==(1<<n)-1,'root mask')
        ids = sorted(columns)
        def mask(sites):
            return sum(1<<ids.index(i) for i in sites)
        proposals = set()
        for _,name,g,used,rows in plans(self.cols[ref],self.first[ref],self.offers[ref]):
            if (g,mask(used)) in proposals: continue
            test = {'plan':name,'sites':','.join(map(str,used)) or '-','gain':g}
            groups = [dict(zip('box class plan cell sites rank isolated minimum'.split(),q)) for q in rows]
            hamming(groups,test,self.cols[ref])
            proposals.add((g,mask(used)))
        offers = sorted(proposals,reverse=True)
        _,labels,_ = make(parts,columns,bans,False)
        edges = {s:0 for s in parts if s!=root}
        for v,rules in labels.items():
            for side,sites in rules.items():
                absolute = sum(x for j,x in enumerate(parts[v]) if side>>j&1)
                check(absolute not in edges and absolute not in bans,'invalid charged clade')
                edges[absolute] = mask(sites)
        edges = dict(sorted(edges.items()))
        query = [binary(columns[i]) for i in ids]
        forces = [tuple(sum(1<<a for a,x in enumerate(tips) if x==z) for z in (1,2))
                  for tips in zip(*query,strict=True)]
        check(len(forces)==n+1,'exterior')
        return n,k,forces,edges,offers,query,ids,bans


def acquire(panel,out,engine,workers,reverse):
    folder = out/'witness'
    folder.mkdir(parents=True,exist_ok=True)
    def run(ref):
        n,k,forces,edges,offers,*_ = panel.menu(ref)
        request = encode(n,k,forces,edges,offers,20000)
        args = [engine]+(['reverse'] if reverse else [])
        a = check_output(args,input=request)
        file = folder/filename(ref)
        if reverse:
            check(a.splitlines()[0].split()[1:]==file.read_bytes().splitlines()[0].split()[1:] and
                  a.splitlines()[1:]==file.read_bytes().splitlines()[1:],'reverse traversal')
        else:
            file.write_bytes(a)
        return ref,a.splitlines()[0]
    with ThreadPoolExecutor(workers) as pool:
        for ref,line in pool.map(run,panel.order):
            print(*ref,line.decode(),flush=True)


def parser():
    p = ArgumentParser(description=__doc__)
    p.add_argument('out',type=Path)
    p.add_argument('--data',type=Path,default=ROOT.parent/'ogi-phylo-results')
    return p


if __name__=='__main__':
    p = parser()
    p.add_argument('engine',type=Path)
    p.add_argument('--workers',type=int,default=1)
    p.add_argument('--reverse',action='store_true')
    a = p.parse_args()
    acquire(Panel(a.data),a.out,a.engine,a.workers,a.reverse)
