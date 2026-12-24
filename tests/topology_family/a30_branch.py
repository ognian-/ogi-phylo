"""Bisect high-price displays on the remaining positive d10 pieces."""
from argparse import ArgumentParser
from dataclasses import dataclass
from heapq import heappop, heappush
from pathlib import Path

from a19_repack import check, crosses, masks, parse, records
from a19_repack_rows import parse_terms
from a24_volume import Factors
from a28_reprice import Results
from a30_data import Panel
from a30_leaves import LEAF
from a30_measure import Queries, READING
from a30_price import Fits
from a30_read import Reader, aligned, leaves

LIMIT = 128
DEPTH = 8
CAP = (75000,400000,40000)
NODE = LEAF+' route'
BRANCH = NODE+' clade required forbidden'


@dataclass
class Cell:
    need: frozenset
    ban: frozenset
    fee: dict
    upper: int


def roots(root,parts):
    cells = {}
    prices = iter(records(root/'leaf-readings.tsv'))
    for adr,r in zip(parts,records(root/'pieces.tsv'),strict=True):
        p = next(prices)
        aligned(r,LEAF,adr)
        aligned(p,LEAF,adr)
        cells[adr,''] = Cell(parse(r['required']),parse(r['forbidden']),
                             parse_terms(p['fee']),parts[adr][-1])
    check(next(prices,None) is None,'unaccounted piece reading')
    return cells


def choose(cell):
    if not cell.fee:
        return None
    x = min(cell.fee,key=lambda y:(-cell.fee[y],y))
    check(x not in cell.need|cell.ban and not any(crosses(x,y) for y in cell.need),
          'inactive display chosen')
    return x


def walk(root,parts,visit):
    cells = roots(root,parts)
    todo,walked = [],[]

    def push(adr,path,ceiling):
        c = cells[adr,path]
        score = min(ceiling,c.upper)
        if score>0 and len(path)<DEPTH and c.fee:
            heappush(todo,(-score,adr,path))

    for (a,path),c in cells.items():
        push(a,path,c.upper)
    while todo and len(walked)<LIMIT:
        neg,adr,path = heappop(todo)
        c = cells[adr,path]
        x = choose(c)
        walked.append((adr,path))
        for bit in ('0','1'):
            sub = path+bit
            u = c.need|{x} if bit=='1' else c.need
            v = c.ban|{x} if bit=='0' else c.ban
            price,tail = visit((*adr,sub),x,u,v)
            bound = Factors(297,u,frozenset()).total if tail is None else tail
            cells[adr,sub] = Cell(u,v,price,bound)
            push(adr,sub,-neg)
    for adr,path in reversed(walked):
        c = cells[adr,path]
        c.upper = min(c.upper,sum(cells[adr,path+b].upper for b in ('0','1')))
    return {adr:cells[adr,''].upper for adr in parts}


def run(root,data,refit,replay):
    panel = Panel(data)
    parts = leaves(root,panel)
    fits = Fits(panel,data,root,'branch-',NODE,not refit)
    queries = Queries(root,'branch-',NODE,replay)
    sheet = Results(root/'branches.tsv',BRANCH,replay)

    def visit(adr,x,u,v):
        sheet.add((*adr,x,masks(u),masks(v)))
        cert, = fits.issue(adr,u,v,light=True)
        price = queries.round(adr,'branch',u,cert,8)
        tail,_ = queries.issue(adr,'branch','common',[(1,None,u,frozenset())],
                             None,(price,),CAP)
        return price[1],tail

    result = walk(root,parts,visit)
    print(sum(z>0 for z in result.values()),'positive roots after splitting')
    fits.finish()
    queries.finish()
    sheet.finish()


def summary(root,parts):
    reader = Reader(root,'branch-',NODE)
    lines = iter(records(root/'branches.tsv',BRANCH.split()))
    prices = iter(records(root/'branch-readings.tsv',(NODE+' '+READING).split()))
    attempts = {}

    def visit(adr,x,u,v):
        row,p = next(lines),next(prices)
        aligned(row,BRANCH,(*adr,x,masks(u),masks(v)))
        aligned(p,NODE,adr)
        fit = reader.fit(adr)
        outer = Factors(297,u,frozenset()).total
        r = reader.read(adr,'branch','common',[(1,None,u,frozenset())],outer,CAP)
        attempts[adr] = fit,r
        return parse_terms(p['fee']),r.value

    bounds = walk(root,parts,visit)
    check(next(lines,None) is None and next(prices,None) is None,'unmatched branch')
    reader.finish()
    return attempts,bounds


if __name__=='__main__':
    cli = ArgumentParser(description=__doc__)
    cli.add_argument('out',type=Path)
    cli.add_argument('data',type=Path)
    flags = cli.add_mutually_exclusive_group()
    flags.add_argument('--check',action='store_true')
    flags.add_argument('--fit',action='store_true')
    a = cli.parse_args()
    run(a.out,a.data,a.fit,a.check)
