"""One ambiguous terminal suffices to recover the full pair of low scores."""
from a22_marked import ArgumentParser, Path, ROOT, pinned, plans, samples, table, check


def acquire(data,output,terminal,engine):
    base = pinned(data)
    output.mkdir(parents=True,exist_ok=True)
    records = []
    for b,c,name,parts,edges,bans,queries,row in plans(data,base):
        if (b,c)!=name:
            continue
        n = int(row['degree'])+1
        left,right = queries[1665],queries[1035]
        union = tuple(x|y for x,y in zip(left,right,strict=True))
        check(sum(x!=y for x,y in zip(left,right,strict=True))==1 and
              set(left)==set(right)=={1,2},'not one changed terminal')
        for sites,scores in samples(parts,edges,bans,{1:union},terminal,4,engine):
            check(all(w<n or not v for (_,w),v in scores.items()),'wrong degree')
            records.extend((b,c,t,','.join(str(scores[t,w]) for w in range(n))) for t in range(5))
        print('acquired',b,c,flush=True)
    check(len(records)==15,'incomplete bridges')
    table(output/'union.tsv','box class score histogram',records)


if __name__ == '__main__':
    p = ArgumentParser(description=__doc__)
    p.add_argument('output', type=Path)
    p.add_argument('--terminal', type=int, default=36)
    p.add_argument('--engine',type=Path)
    p.add_argument('--data', type=Path, default=ROOT.parent/'ogi-phylo-results')
    a = p.parse_args()
    acquire(a.data,a.output,a.terminal,a.engine)
