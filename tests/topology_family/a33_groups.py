"""Reconcile A27 signed children, including pieces with identically zero indicators."""
from collections import defaultdict
from functools import lru_cache

from a19_repack import check, records
from a23_priority import load
from a25_assemble import disjoint, subset
from a27_modes_base import population
from a28_reprice import key
from a29_data import A27, filters, ledger
from a29_signed import partition
from a30_data import Group
from a31_report import owner
from a32_audit import all_visits
from a32_join import A31
from a33_data import MAIN, EXTRA, SOURCE, A32, incoming, transferred


@lru_cache(maxsize=1)
def saved(data):
    first,carry = all_visits(data/A32,data)
    return {**first,**carry}


def initial_bank(data,n):
    bank = list(saved(data)[n].bank) if n in SOURCE else []
    for label,row in transferred(data)[n]:
        if row not in bank:
            bank.append(row)
    return bank


class Panel:
    def __init__(self,data,ranks):
        caps,self.domains = incoming(data)
        ledger(data)
        self.ranks = ranks
        self.limits = {int(r['rank']):int(r['effective']) for r in caps}
        self.keys = {int(r['rank']):key(r) for r in caps}
        prior = population(data)
        src = data/A27/'proof'
        actual = load(src,20)
        addresses = {key(r) for r in self.domains if int(r['rank']) in ranks}
        selected = filters(src,addresses)
        self.parents = {}
        self.groups,self.initial = [],{}
        live = {owner(r):int(r['final']) for r in records(data/A32/'d10-live.tsv')
                if int(r['rank']) in SOURCE.keys() & set(ranks)}
        inherited = {owner(r):r for r in records(data/A31/'d10-groups.tsv')
                     if int(r['rank']) in SOURCE.keys() & set(ranks)}
        check(live.keys()=={a for a,r in inherited.items() if int(r['final'])},
              'missing live group')
        for n in ranks:
            k = self.keys[n]
            self.parents[n] = prior[k][0][:2]
            children = []
            serial = 0
            for r in self.domains:
                if int(r['rank'])!=n:
                    continue
                addr = key(r)
                cell,home,_,label,m = actual[addr]
                children.append(cell[:2])
                check(home==k and k==(*addr[:2],r['parent']) and m==int(r['arithmetic'])
                      and subset(cell,self.parents[n]),'wrong A27 hierarchy')
                poly = selected[addr] if label else [(1,cell[2],*cell[:2])]
                check(label in (None,addr) and all(z and mass and subset((a,b),cell)
                      for z,mass,a,b in poly) and sum(z*mass for z,mass,a,b in poly)==m,
                      'unbalanced signed child')
                by_need = defaultdict(list)
                for j,(_,_,u,v) in enumerate(poly,1):
                    by_need[u].append(j)
                for u,ids in by_need.items():
                    serial += 1
                    terms = tuple(poly[j-1] for j in ids)
                    visits,pieces = partition(terms)
                    v = frozenset.intersection(*(b for z,w,a,b in terms))
                    amount = sum(z*w for z,w,a,b in terms)
                    check(all(z==1 for z,a,b in pieces) and bool(pieces)==bool(amount) and
                          cell[0]<=u and cell[1]<=v and 0<=amount<=m,'unbalanced pieces')
                    a = n,*k,addr[-1],serial
                    self.groups.append(Group(a,tuple(ids),visits,len(pieces),amount,u,v,terms))
                    limit = amount
                    if n in SOURCE:
                        before = inherited.pop(a)
                        check((len(terms),len(pieces),amount)==tuple(int(before[j]) for j in
                              ('terms','pieces','mass')),'changed signed group')
                        limit = live.pop(a) if int(before['final']) else 0
                        check(limit<=int(before['final']),'lost A31 survivor cap')
                    check(0<=limit<=amount,'invalid inherited group')
                    self.initial[a] = limit
            disjoint(children)
            check(self.limits[n]<=sum(v for a,v in self.initial.items() if a[0]==n),
                  'lost child group')
        check(not live and not inherited,'lost incoming group')


@lru_cache(maxsize=1)
def panel(data):
    return Panel(data,MAIN+EXTRA)
