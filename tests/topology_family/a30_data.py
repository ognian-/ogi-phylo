"""Frozen A29 d10 caps and A27 signed terms, including all rank-100 siblings."""
from dataclasses import dataclass

from a19_repack import check, pin, records
from a23_priority import load
from a25_assemble import disjoint, subset
from a27_modes_base import population
from a28_reprice import key
from a29_data import A27, filters, ledger
from a29_groups import groups
from a29_price import inputs

RANKS = (1451,1211,100,1273)
BASE = 'larch3-A29-B29.mhdFDpuN/proof'
FILES = {
    'extension/limits.tsv':'71bde8ef6f1518136143cf78b7e9eb9687cd3e255bbf48704d7ad253a051fdb7',
    'extension/domains.tsv':'fba1166405aafac9f9e64439d1977a197be0b8947ba0ef8f64148a20de459cea',
    'd10-children.tsv':'4a9fb6abe6590bdc6e12f0ec708bd352015d892d9ebdc83629f758559bbadbc5',
}
ADDR = 'rank box piece parent path group'


@dataclass(frozen=True)
class Group:
    address: tuple
    members: tuple
    visits: int
    pieces: int
    mass: int
    need: frozenset
    ban: frozenset
    poly: tuple


def incoming(data):
    src = data/BASE
    for name,digest in FILES.items():
        pin(src/name,digest)
    caps = list(records(src/'extension/limits.tsv'))
    domains = list(records(src/'extension/domains.tsv'))
    old = [r for r in records(src/'d10-children.tsv') if r['rank']=='100']
    check(len(caps)==2092 and len(domains)==1811 and len(old)==4,'changed A29 ledger')
    return caps,domains,old


class Panel:
    def __init__(self,data):
        caps,self.domains,old = incoming(data)
        ledger(data)  # pin wave 20 and the original signed domain ledger
        self.limits = {int(r['rank']):int(r['effective']) for r in caps}
        self.keys = {int(r['rank']):key(r) for r in caps}
        ids = sorted(self.limits,key=lambda n:(-self.limits[n],self.keys[n]))
        check(len(ids)==2092 and tuple(ids[:4])==RANKS,'priority order changed')
        prior = population(data)
        folder = data/A27/'proof'
        actual = load(folder,20)
        addresses = {key(r) for r in self.domains if int(r['rank']) in RANKS}
        selected = filters(folder,addresses)
        source = inputs(data,RANKS)
        self.certs,self.children,self.parents,self.initial = {},{},{},{}
        self.groups = []
        previous = {key(r):r for r in old}
        for n in RANKS:
            k = self.keys[n]
            self.parents[n] = prior[k][0][:2]
            banks = source[n]
            check(all(j==k for j,v in banks.values()),'foreign parent price')
            self.certs[n] = tuple(banks[bank][1] for bank in ('block','soft'))
            self.children[n] = {}
            for r in self.domains:
                if int(r['rank'])!=n:
                    continue
                x = key(r)
                cell,owner,_,label,m = actual[x]
                check(owner==k and k==(*x[:2],r['parent']) and m==int(r['arithmetic'])
                      and subset(cell,self.parents[n]),'foreign child')
                poly = selected[x] if label else [(1,cell[2],*cell[:2])]
                check(label in (None,x) and all(z and mass and subset((a,b),cell)
                      for z,mass,a,b in poly) and sum(z*mass for z,mass,a,b in poly)==m,
                      'unbalanced signed child')
                self.children[n][x] = m,cell[:2],poly
                self.initial[x] = m
                if n==100:
                    before = previous.pop(x)
                    check(int(before['arithmetic'])==m and before['parent']==r['parent'],
                          'stale sibling')
                    self.initial[x] = int(before['final'])
                    check((self.initial[x]>0)==x[-1].endswith('+111'),'wrong positive child')
            check(len(self.children[n])==(4 if n==100 else 1),'missing signed descendants')
            disjoint([s for m,s,t in self.children[n].values()])
            if n==100:
                check(not previous and sum(self.initial[x] for x in self.children[n])==self.limits[n],
                      'changed incoming sibling sum')
            for (rank,path,g),ids,visits,pieces,mass,a,b,poly in groups(self,n):
                if self.initial[(*k[:2],path)]:
                    self.groups.append(Group((rank,*k,path,g),tuple(ids),visits,pieces,
                                             mass,a,b,tuple(poly)))
        check(len(self.groups)==9,'unexpected group count')
