"""Simultaneous soft-polytomy site floors under a required hierarchy.

A bit position identifies an entire replicated pattern. A local child mask
records all cheapest incoming states, with the stem charged once.
"""
from functools import lru_cache
from a19_repack import check
from independent import hierarchy


class Layers:
    def __init__(self,n,cols):
        self.n = n
        self.sites = list(cols)
        self.ones = (1<<len(cols))-1
        self.leaves = {}
        # Relabel each site independently, including the reference.
        offsets = {i:{v:j for j,v in enumerate(sorted(set(c)))} for i,c in cols.items()}
        for p in range(n+1):
            bits = [0]*4
            for j,i in enumerate(self.sites):
                bits[offsets[i][cols[i][p]]] |= 1<<j
            self.leaves[1<<(p-1) if p else 0] = tuple(bits)
        self.join = lru_cache(maxsize=2048)(self._join)
        self.evaluate = lru_cache(maxsize=8192)(self._evaluate)

    def _join(self,kids):
        # If some child is missed, adjoining one of its states costs at
        # most the missing unit. It suffices to visit the hitting sets.
        out = [0]*4
        layers = []
        active = self.ones
        for size in range(1,5):
            if not active:
                break
            if size>1:
                layers.append(active)
            available = 0
            for states in range(1,16):
                if states.bit_count()!=size:
                    continue
                ids = [i for i in range(4) if states>>i&1]
                fits = active
                for bitset in kids:
                    good = 0
                    for i in ids:
                        good |= bitset[i]
                    fits &= good
                    if not fits:
                        break
                available |= fits
                for i in ids:
                    out[i] |= fits
            active &= ~available
        check(not active,'unhit child')
        return tuple(out),tuple(layers)

    def _evaluate(self,need):
        all_tips = (1<<self.n)-1
        parts = hierarchy(self.n,sorted(need|{all_tips}))
        msg = self.leaves.copy()
        charges = []
        for v,kids in parts.items():
            group = tuple(msg[c] for c in kids)
            if v==all_tips:
                group += (msg[0],)
            msg[v],payments = self.join(group)
            charges.extend(payments)
        # Sum sitewise in base two. Carries cannot move to another site.
        bits = []
        for x in charges:
            for j,y in enumerate(bits):
                if not x:
                    break
                bits[j],x = x^y,x&y
            if x:
                bits.append(x)
        return tuple(sum((x>>j&1)<<i for i,x in enumerate(bits)) for j in range(len(self.sites)))


def strengthen(p,model,bank,need):
    base = model.evaluate(need)
    lower = []
    unary = pair = 0
    for j,i in enumerate(model.sites):
        v = base[j]-bank.proof.floor[i]
        v = max(v,p.bounds[j][0])
        check(v<=p.bounds[j][1],'unreachable site range')
        unary += int(v>p.bounds[j][0])
        lower.append(v)
        p.bounds[j] = v,p.bounds[j][1]
    for x,col in p.bits.items():
        scores = model.evaluate(need|{x})
        for j,i in enumerate(model.sites):
            hi = scores[j]-bank.proof.floor[i]
            if hi>lower[j]:
                # e_j >= lower + (hi-lower) display_x
                p.rows.append((((j,1),(col,lower[j]-hi)),lower[j]))
                pair += 1
    return unary,pair


def literal():
    from random import Random
    from a27_literal import excess
    from b21_distance_literal import trees,clades
    rng = Random(2711)
    n = 6
    cols = {j:tuple(rng.randrange(1+j%4) for _ in range(n+1)) for j in range(70)}
    masks = [(clades(t)[1]-{63},tuple(excess(t,c)+len(set(c))-1 for c in cols.values()))
             for t in trees(range(n))]
    model = Layers(n,cols)
    for t in range(160):
        fixed = frozenset(rng.sample(sorted(rng.choice(masks)[0]),t%5))
        scores = [p for c,p in masks if fixed<=c]
        check(model.evaluate(fixed)==tuple(map(min,zip(*scores,strict=True))),'wrong soft refinement')
    print('11200 soft scores checked over the 945-tree universe')


if __name__=='__main__':
    literal()
