"""Reconstruct every charged d6 column and its compulsory junctions."""
from argparse import ArgumentParser
from hashlib import file_digest
import json
from pathlib import Path
import a20_marked
from a21_marked import ROOT, pinned, check, read, table
from a23_marked_prices import key


def sources(archive):
    base = pinned(archive)
    prior = archive/'larch3-A23-B23.7YViPMG3/d6'
    for line in (ROOT/'publication/A23-B23/d6-marked.sha256').read_text().splitlines():
        digest,name = line.split()
        with (prior/name).open('rb') as f:
            check(file_digest(f,'sha256').hexdigest()==digest,'changed A23 receipt')
    return base,prior


def collect(archive,out):
    base,prior = sources(archive)
    rows = read(prior/'tables','d6-rows.tsv')
    a20_marked.TARGET = set(key(r)[0] for r in rows)
    out.mkdir(parents=True,exist_ok=True)
    names = []
    seen = {}
    for previous,(b,c,parts,columns,bans) in zip(rows,a20_marked.projected(archive,base),strict=True):
        check((b,c)==key(previous),'different domain')
        content = json.dumps([parts,columns,sorted(bans)],sort_keys=True,separators=(',',':'))
        ref = seen.setdefault(content,(b,c))
        if ref==(b,c):
            (out/f'panel-{b}-{c}.json').write_text(content+'\n')
        names.append((b,c,*ref))
        if not len(names)%40:print('input',b,len(names),len(seen),flush=True)
    table(out/'panel.tsv','box class source_box source_class',names)
    print('complete',len(names),len(seen))


def load(root,b,c):
    parts,columns,bans = json.loads((root/f'panel-{b}-{c}.json').read_text())
    return ({int(k):tuple(v) for k,v in parts.items()},{int(k):tuple(v) for k,v in columns.items()},set(bans))


if __name__ == '__main__':
    p = ArgumentParser(description=__doc__)
    p.add_argument('out',type=Path)
    p.add_argument('--data',type=Path,default=ROOT.parent/'ogi-phylo-results')
    a = p.parse_args()
    collect(a.data,a.out)
