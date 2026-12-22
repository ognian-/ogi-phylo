"""Reconstruct the contracted d6 menus and acquire full one-site controls."""
from argparse import ArgumentParser
import json
from pathlib import Path
import a20_marked
from a21_marked import ROOT, check, exact, masks, pinned, read, restrictions, table, colors
from a22_marked import samples

TARGET = (34,35,133,159,160,209)
EXTRA = (125,126,134,157,158,204,205,206,214,216)
TRANSFER = (13,14,22,25,75,76,81,82,85,86,173)
PAIR = {34:(1035,1665),35:(1035,1665),133:(807,2205),159:(807,2205),160:(807,2205),209:(807,2205),
        **{b:(807,2205) for b in EXTRA}}


def serialize(data,out,panel=TARGET):
    base = pinned(data)
    details = {(int(r['box']),int(r['class'])):r for r in read(base,'exact-marks.tsv')}
    out.mkdir(parents=True,exist_ok=True)
    names = []
    seen = {}
    a20_marked.TARGET = panel
    for b,c,parts,columns,bans in a20_marked.projected(data,base):
        edges = {s[0]:w for s,w,_ in restrictions(columns,parts,bans) if w}
        events = sorted((tuple(map(int,t.split('/'))) for t in details[b,c]['mixed_events'].split(',')
                         if t.count('/')==4),key=lambda t:(t[4],t[0],t[1]))
        available = list(dict.fromkeys(t[0] for t in events if len(colors(columns[t[0]]))==1))
        menus = list(dict.fromkeys((*PAIR.get(b,()),*available)))[:9]
        queries = {site:masks(columns,site) for site in sorted(menus)}
        record = json.dumps([parts,edges,sorted(bans),queries],sort_keys=True,separators=(',',':'))
        ref = seen.setdefault(record,(b,c))
        if (b,c)==ref:
            (out/f'menu-{b}-{c}.json').write_text(record+'\n')
        names.append((b,c,*ref))
    check({r[0] for r in names}==set(panel),'unexpected target classes')
    table(out/'menus.tsv','box class source_box source_class',names)


def menus(source):
    for row in read(source,'menus.tsv'):
        b,c,*ref = map(int,row.values())
        if ref!=[b,c]:
            continue
        parts,edges,bans,queries = json.loads((source/f'menu-{b}-{c}.json').read_text())
        yield (b,c,{int(k):tuple(v) for k,v in parts.items()},{int(k):v for k,v in edges.items()},
               set(bans),{int(k):tuple(v) for k,v in queries.items()})


def controls(source,out,data,engine):
    base = pinned(data)
    details = {(int(r['box']),int(r['class'])):r for r in read(base,'exact-marks.tsv')}
    out.mkdir(parents=True,exist_ok=True)
    for b,c,parts,edges,bans,queries in menus(source):
        n = max(parts).bit_length()
        width = int(details[b,c]['degree'])+1
        sites = {0:(1,)*(n+1),**queries}
        for legal in (1,0):
            active = bans if legal else ()
            found = {}
            if len(parts)==1:
                for names,count in samples(parts,edges,active,sites,n,4,engine):
                    for i in names:
                        found[i] = count
            else:
                memo = {}
                for i,q in sites.items():
                    if q not in memo:
                        memo[q] = exact(parts,edges,q,active)
                    found[i] = memo[q]
            check(all(w<width or not k for count in found.values() for (_,w),k in count.items()),
                  'inconsistent mark degree')
            result = [(i,t,','.join(str(found[i][t,w]) for w in range(width))) for i in sites for t in range(5)]
            table(out/f'rows-{b}-{c}-{legal}.tsv','site score histogram',result)
            print('recorded',b,c,legal,flush=True)


if __name__ == '__main__':
    p = ArgumentParser(description=__doc__)
    p.add_argument('source',type=Path)
    p.add_argument('out',type=Path)
    p.add_argument('--data',type=Path,default=ROOT.parent/'ogi-phylo-results')
    p.add_argument('--engine',type=Path)
    p.add_argument('--acquire',action='store_true')
    p.add_argument('--expand',action='store_true')
    p.add_argument('--transfer',action='store_true')
    a = p.parse_args()
    if a.acquire:
        serialize(a.data,a.source,TRANSFER if a.transfer else EXTRA if a.expand else TARGET)
    controls(a.source,a.out,a.data,a.engine)
