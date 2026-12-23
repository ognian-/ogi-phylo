"""Count which stronger quartets are already subsumed by a failed clique."""
from pathlib import Path
import sys
from a19_repack import check, pin, records, table
from a24_modes import BASE


def kinds(root):
    entries=[]
    for r in records(root/'exact.tsv'):
        n=int(r['case'])
        path=root/'charges'/f'{n}.tsv'
        pin(path,r['digest'])
        # At debit two, a subset with three pairwise conflicts must
        # itself be violated since the fourth event slack is nonnegative.
        # Conversely every such recorded subset suffices for that quartet.
        triangles=set()
        redundant=uncovered=0
        with path.open() as stream:
            for line in stream:
                v=line.rstrip().split('\t')
                if len(v)==4 and v[0]=='2':
                    triangles.add(tuple(v[1:]))
        with path.open() as stream:
            for line in stream:
                v=line.rstrip().split('\t')
                if len(v)==5 and v[0]=='2':
                    _,a,b,c,d=v
                    if ((a,b,c) in triangles or (a,b,d) in triangles or
                        (a,c,d) in triangles or (b,c,d) in triangles):
                        redundant+=1
                    else:
                        uncovered+=1
        check(len(triangles)==int(r['three2']) and redundant+uncovered==int(r['four2']),
              'misindexed stronger bank')
        entries.append((*(r[j] for j in BASE.split()),redundant,uncovered))
    table(root/'d10-modes-kinds.tsv',BASE+' triangle_subset no_triangle_subset',entries)
    print(sum(r[-2] for r in entries),sum(r[-1] for r in entries),sum(r[-1]>0 for r in entries))


if __name__=='__main__':
    kinds(Path(sys.argv[1]))
