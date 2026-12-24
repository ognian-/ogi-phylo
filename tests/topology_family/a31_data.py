"""Reconcile the U30 addresses with A27 signed supports and A29 group caps."""
from a19_repack import check, pin, records
from a23_priority import load
from a25_assemble import disjoint, subset
from a27_modes_base import population
from a28_reprice import key
from a29_data import A27, filters, ledger
from a29_groups import groups
from a29_price import inputs
from a30_data import Group
from a31_frontier import imports, MAIN, NEXT

OLD = 'larch3-A29-B29.mhdFDpuN/proof'


class Panel:
    def __init__(self, data, ranks=MAIN):
        caps, self.domains = imports(data)
        ledger(data)
        self.ranks = ranks
        self.limits = {int(r['rank']): int(r['effective']) for r in caps}
        self.keys = {int(r['rank']): key(r) for r in caps}
        ids = sorted(self.limits, key=lambda n: (-self.limits[n], self.keys[n]))
        check(len(ids) == 2092 and tuple(ids[:20]) == MAIN+NEXT, 'changed incoming priorities')
        prior = population(data)
        folder = data/A27/'proof'
        actual = load(folder, 20)
        addresses = {key(r) for r in self.domains if int(r['rank']) in ranks}
        selected = filters(folder, addresses)
        source = inputs(data, ranks)
        self.certs, self.children, self.parents = {}, {}, {}
        self.groups, self.initial = [], {}
        old = data/OLD/'d10-groups.tsv'
        pin(old, 'fe745b4ae380120a77d01325045a4a6825bc5626bf9c05d6aa182710dce6e29c')
        inherited = {(int(r['rank']), r['path'], int(r['group'])): r
                     for r in records(old) if int(r['rank']) in ranks}
        for n in ranks:
            k = self.keys[n]
            self.parents[n] = prior[k][0][:2]
            banks = source[n]
            check(all(j == k for j, v in banks.values()), 'foreign parent price')
            self.certs[n] = tuple(banks[bank][1] for bank in ('block', 'soft'))
            self.children[n] = {}
            for r in self.domains:
                if int(r['rank']) != n:
                    continue
                x = key(r)
                cell, owner, _, label, m = actual[x]
                check(owner == k and k == (*x[:2], r['parent']) and m == int(r['arithmetic'])
                      and subset(cell, self.parents[n]), 'foreign child')
                poly = selected[x] if label else [(1, cell[2], *cell[:2])]
                check(label in (None, x) and all(z and mass and subset((a, b), cell)
                      for z, mass, a, b in poly) and sum(z*mass for z, mass, a, b in poly) == m,
                      'unbalanced signed child')
                self.children[n][x] = m, cell[:2], poly
            check(self.children[n], 'absent child')
            disjoint([s for m, s, t in self.children[n].values()])
            for addr, members, visits, leaves, mass, need, ban, poly in groups(self, n):
                _, path, index = addr
                a = (n, *k, path, index)
                self.groups.append(Group(a, tuple(members), visits, leaves, mass, need, ban, tuple(poly)))
                if n == 1632:
                    before = inherited.pop(addr)
                    check(mass == int(before['mass']), 'different A29 group')
                    self.initial[a] = int(before['final'])
                else:
                    self.initial[a] = mass
                check(0 <= self.initial[a] <= mass, 'bad group cap')
        check(not inherited, 'missing A29 price')
        if set(MAIN) <= set(ranks):
            main = [g for g in self.groups if g.address[0] in MAIN]
            check(len(main) == 20 and sum(g.pieces for g in main) == 2833, 'changed main groups')
