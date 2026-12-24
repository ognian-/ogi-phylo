"""Reconcile signed child partitions with the earlier group and parent caps."""
from functools import lru_cache

from a19_repack import check, parse, records
from a31_report import owner
from a33_groups import Panel as Previous
from a34_data import A33, PANEL, SOURCE, OLDER, incoming, signed_groups


@lru_cache(maxsize=1)
def panel(data):
    caps,children = incoming(data)
    # The A33 reader reconstructs the original A27 signed children. Its
    # input is A32, so verify all members and original volumes against A33.
    p = Previous(data,PANEL)
    def selected(rows):
        cols = ('rank','box','piece','parent','path','arithmetic')
        return [tuple(r[k] for k in cols) for r in rows if int(r['rank']) in PANEL]
    check(selected(children)==selected(p.domains),'changed signed address')
    p.domains = children
    p.limits = {int(r['rank']):int(r['effective']) for r in caps}
    older = dict(signed_groups(data))
    prior = {owner(r):r for r in records(data/A33/'d10-groups.tsv') if int(r['rank']) in SOURCE}
    for g in p.groups:
        a = g.address
        n = a[0]
        if n in OLDER:
            entry,value = older.pop((n,*a[-2:]))
            check((g.mass,g.members,g.visits,g.pieces,g.need,g.ban)==(
                int(entry['mass']),tuple(map(int,entry['members'].split(','))),
                int(entry['decisions']),int(entry['leaves']),
                parse(entry['required']),parse(entry['forbidden'])),'changed A29 group')
        elif n in SOURCE:
            entry = prior.pop(a)
            check((g.mass,len(g.members),g.pieces)==tuple(int(entry[k]) for k in
                  ('mass','terms','regions')),'replaced A33 group')
            value = int(entry['final'])
        else:
            value = g.mass
        check(0<=value<=p.initial[a]<=g.mass,'lost earlier cap')
        p.initial[a] = value
    check(not older and not prior,'unused signed group')
    for n in PANEL:
        remaining = {a:v for a,v in p.initial.items() if a[0]==n and v}
        check(p.limits[n]<=sum(remaining.values()),'signed sum below parent cap')
        if n in OLDER:
            check(len(remaining)==1 and next(iter(remaining))[-1]=={586:1,1546:3,2106:2}[n]
                  and p.limits[n]==sum(remaining.values()),'changed A29 survivor')
    return p
