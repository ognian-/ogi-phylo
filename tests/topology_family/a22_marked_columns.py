"""Preserve unambiguous binary charged columns of each d6 skeleton."""
from argparse import ArgumentParser
from pathlib import Path
from a15_marked import Fitch, contract, inputs, profiles, explanations
from a21_marked import ROOT, pinned, check, read, table


def acquire(data, out):
    base = pinned(data)
    n, cols, boxes, _, cut = inputs(data/'larch3-r21.e5SIe8JE',data/'larch3-A13-B13.Qmik1IPg/run/all')
    fitch = Fitch(cols)
    regions = profiles(base,fitch)
    prices = {int(r['class']): tuple(int(z,16) or c[0] for z,c in zip(r['joint_masks'],cols,strict=True))
              for r in read(base,'pool.tsv') if int(r['class'])}
    previous = None
    records = []
    for meta in read(base,'distinguish.tsv'):
        b,c = int(meta['box']),int(meta['class'])
        if previous!=b:
            previous = b
            ports,parts,bans = contract(boxes[b],n,cut,regions[b],fitch)
            check(len(ports)==int(meta['ports']) and len(ports)<63,'unexpected ports')
            states = [format(v[1],f'0{len(cols)}x').encode().translate(bytes.maketrans(b'0123456789abcdef',bytes(range(16)))) for v in ports]
            offered = {}
            for i,column in enumerate(zip(*states,strict=True)):
                palette = set(column)
                if len(palette)!=2 or not palette<={1,2,4,8}:
                    continue
                side = sum(1<<j for j,x in enumerate(column) if x==column[0])
                offered[i] = (column,side,palette)
        full = (1<<len(ports))-1
        sites = {}
        for i,(column,side,palette) in offered.items():
            stem = prices[c][i]
            if stem not in palette:
                continue
            edge = (full^side) if stem==column[0] else side
            # A fully observed binary site has a single possible orientation.
            # Exclude any mandatory and pendant split, as in explanations().
            if edge.bit_count()<2 or edge in parts:
                continue
            check(explanations((*column,stem),parts,bans)[0] is not None, 'uncharged column')
            sites[i+1] = edge
        check(len(sites)<=int(meta['questions']),'too many sites')
        records.append((b,c,len(ports)+1,','.join(f'{i}/{edge}' for i,edge in sites.items())))
    check(len(records)==552,'missing classes')
    out.mkdir(parents=True,exist_ok=True)
    table(out/'columns.tsv','box class labels sites',records)


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('out',type=Path)
    parser.add_argument('--data',type=Path,default=ROOT.parent/'ogi-phylo-results')
    a = parser.parse_args()
    acquire(a.data,a.out)
