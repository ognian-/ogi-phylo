"""Site floors requiring two or more displays, repriced at each recipient."""
from dataclasses import dataclass

from a19_repack import check, parse, masks, records
from a19_repack_rows import terms
from a31_grid import compatible
from a27_lift_follow import soft
from independent import hierarchy
from a33_terminal import shrink
from a34_data import A33

TESTS = 'rank recipe donor site requested free status lower floor'
WITNESS = 'rank wave source recipe site lower floor marks body rhs'


def row(i,lo,h,marks):
    # A negative column ID represents a unit paid when the mark is absent.
    check(0<=lo<h and len(marks)>=2,'degenerate lifted floor')
    return tuple(sorted([(-x,h-lo) for x in marks]+[(i,1)])),h


def translate(p,index,need,cut):
    body,h = cut
    coeff = []
    for i,c in body:
        if i>0:
            coeff.append((index[i],c))
        elif -i not in need:
            # Absent makes the complement one. If the mark is neither
            # represented nor compulsory, use the same upper relaxation.
            h -= c
            if -i in p.bits:
                coeff.append((p.bits[-i],-c))
    return tuple(coeff),h


def actual(cut,x,present):
    return sum(c*(x.get(i,0) if i>0 else int(-i not in present)) for i,c in cut[0])


def checked(p,index,need,cut,layers,bank):
    body,h = cut
    i, = (k for k,v in body if k>0)
    marks = frozenset(-k for k,v in body if k<0)
    lo = layers.evaluate(need)[index[i]]-bank.proof.floor[i]
    check(marks<=p.bits.keys() and compatible(need|marks,need|marks) and
          h==layers.evaluate(need|marks)[index[i]]-bank.proof.floor[i] and
          cut==row(i,lo,h,marks),'invalid display floor')
    for extra,expected in [(frozenset(),lo),(marks,h)]:
        tree = hierarchy(297,sorted(need|extra|{(1<<297)-1}))
        check(soft(tree,bank.proof.cols[i-1])-bank.proof.floor[i]==expected,
              'different per-site floor')
    return translate(p,index,need,cut)


@dataclass
class Floors:
    n:int
    p:object
    s:object
    layers:object
    index:dict

    def transfer(self,data,tests):
        need = self.s.c.need
        base = self.layers.evaluate(need)
        for k,r in enumerate(records(data/A33/'d10-display.tsv'),1):
            i = int(r['site'])
            j = self.index[i]
            donor = int(r['rank'])
            z = parse(r['condition'])
            marks = z-need
            lo = base[j]-self.s.b.proof.floor[i]
            h = '-'
            if not compatible(need,z):
                status = 'crossing'
            elif not marks<=self.p.bits.keys():
                status = 'unavailable'
            elif len(marks)<2:
                status = 'unary'
            else:
                h = self.layers.evaluate(need|z)[j]-self.s.b.proof.floor[i]
                status = 'installed' if h>lo else 'unchanged'
            tests.add((self.n,k,donor,i,len(z),len(marks),status,lo,h))
            if donor==self.n:
                check(status=='installed' and (lo,h)==(int(r['lower']),int(r['floor'])),
                      'lost own display condition')
            if status=='installed':
                yield k,i,lo,h,marks

    def current(self,v,x):
        pos = frozenset(m for m,j in self.p.bits.items() if v.get(j))
        need = self.s.c.need
        check(compatible(pos,need|pos),'illegal marked point')
        base = self.layers.evaluate(need)
        scores = self.layers.evaluate(need|pos)
        for i,j in self.index.items():
            if scores[j]>self.s.b.proof.floor[i]+x[i]:
                z,h = shrink(self.layers.sites,j,x[i],need,pos,self.layers,self.s.b)
                yield 0,i,base[j]-self.s.b.proof.floor[i],h,z

    def add(self,wave,offers,install,log):
        count = 0
        source = 'display' if wave else 'injected'
        for k,i,lo,h,marks in offers:
            value = row(i,lo,h,marks)
            if install(value,source):
                log.add((self.n,wave,source,k,i,lo,h,masks(marks),terms(dict(value[0])),h))
                count += 1
        return count
