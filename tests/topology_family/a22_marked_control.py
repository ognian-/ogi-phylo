"""Extend the threshold-two experiment to the six A19 classes."""
from a21_marked import (ROOT, ArgumentParser, Path, check, exact, masks, pinned,
                        projected, read, restrictions, table)


def plans(data,base):
    seen = {}
    details = {(int(r['box']),int(r['class'])):r for r in read(base,'exact-marks.tsv')}
    for b,c,parts,columns,bans in projected(data,base):
        if b not in (3,4,6,7):
            continue
        row = details[b,c]
        sites = tuple(int(v.split('/')[0]) for v in row['fourth_events'].split(','))
        check(len(set(sites))==len(sites)==9 and len(parts)==1,'wrong extension')
        edges = {s[0]:w for s,w,_ in restrictions(columns,parts,bans) if w}
        queries = {site:masks(columns,site) for site in sites}
        key = (max(parts),tuple(sorted(edges.items())),tuple(sorted(bans)),tuple(queries.items()))
        name = seen.setdefault(key,(b,c))
        yield b,c,name,parts,edges,bans,queries,row


def produce(data,output):
    base = pinned(data)
    output.mkdir(parents=True,exist_ok=True)
    names = []
    for b,c,name,parts,edges,bans,queries,row in plans(data,base):
        names.append((b,c,*name))
        if (b,c)!=name:
            continue
        n = int(row['degree'])+1
        records = []
        for site,q in queries.items():
            scores = exact(parts,edges,q,cap=2)
            check(all(w<n or not v for (_,w),v in scores.items()), 'degree overflow')
            records.append((site,','.join(str(sum(scores[t,w] for t in range(3))) for w in range(n))))
            print('acquired',b,c,site,flush=True)
        table(output/f'rows-{b}-{c}.tsv','site histogram',records)
    check(len(names)==6, 'missing inputs')
    table(output/'menus.tsv','box class source_box source_class',names)


if __name__ == '__main__':
    p = ArgumentParser(description=__doc__)
    p.add_argument('output', type=Path)
    p.add_argument('--data', type=Path, default=ROOT.parent/'ogi-phylo-results')
    a = p.parse_args()
    produce(a.data,a.output)
