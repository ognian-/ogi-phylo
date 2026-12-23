"""Reduce mandatory disjunctions with just the A19 arithmetic pressure screen."""
from argparse import ArgumentParser
from pathlib import Path
from a19_repack import ARCHIVES, check, crosses, masks, table, Proof, Screen
from a24_search import prior, rank, PANEL
from a24_volume import Factors


def core(screen, v, seq):
    need,ban = v[:2]
    attempts = 0
    def strict(batch):
        nonlocal attempts
        attempts += 1
        return screen.close(need,ban|batch,True)[1] in ('cross','debit')
    active = set(seq)
    if not strict(active):
        return None,attempts

    def trim(i,j):
        nonlocal active
        proposed = active.difference(seq[i:j])
        if strict(proposed):
            active = proposed
        elif j-i > 1:
            mid = (i+j)//2
            trim(mid,j)
            trim(i,mid)
    if seq:
        trim(0,len(seq))
    check(strict(active),'lost arithmetic premise')
    return active,attempts


def run(root,data):
    pool,_ = prior(data)
    proof = Proof(data)
    screen = Screen(proof,47)
    targets = sorted({x for opts in proof.single.values() for g in opts for x in g})
    rows = []
    for i,k in enumerate(rank(pool)[PANEL:],1):
        v = pool[k][0]
        # Relax the bans for ranking alone. The negative proof uses all of them.
        a,b = v[:2]
        seq = [x for x in targets if x not in a and x not in b and not any(crosses(t,x) for t in a)]
        f = Factors(proof.n,a,frozenset())
        seq.sort(key=lambda x:(f.display(x),x))
        active,n = core(screen,v,seq)
        rows.append((*k,len(seq),n,int(active is not None),len(active or ()),masks(active or ())))
        if i%200==0:
            print(i, sum(r[4] for r in rows), sum(r[5] for r in rows), flush=True)
    table(root/'pressure.tsv','box piece path offered screens proved size required_any',rows)


if __name__ == '__main__':
    p = ArgumentParser(description=__doc__)
    p.add_argument('root',type=Path)
    p.add_argument('--data',type=Path,default=ARCHIVES)
    args=p.parse_args()
    run(args.root,args.data)
