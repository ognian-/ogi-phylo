"""Direct rank access for one A/C split with one freely inserted G tip.

a counts the A group including the fixed ancestor. Physical tip bits in
order are a-1 copies of A, c copies of C, then G. Use the same sorted
internal clade masks (including the full set) as optimal.brute().
"""
from hashlib import sha256
from pathlib import Path
from random import Random
import sys

from campaign import table
from optimal import brute, check
from s31_repair import double


class Insert:
    def __init__(self,a,c):
        if min(a,c)<2:
            raise ValueError("two nontrivial groups required")
        self.n = n = a+c
        self.start = 1<<(a-1)
        self.count = (2*n-3)*double(a)*double(c)
        # One C tip initially stands for its entire class. Grow the A
        # exterior first. For each move store tip, allowed region, radix.
        self.steps = [(1<<i,0,2*i+1) for i in range(a-1)]
        for j in range(1,c):
            self.steps.append((self.start<<j,(1<<j)-1 << (a-1),2*j-1))
        self.steps.append((1<<(n-1),0,2*n-3))

    @staticmethod
    def edges(clades,region):
        return sorted(x for x in clades if not region or x&region==x)

    def unrank(self,rank):
        if not 0<=rank<self.count:
            raise ValueError("out of range")
        picks = []
        for _,_,radix in reversed(self.steps):
            rank,choice = divmod(rank,radix)
            picks.append(choice)
        tree = {self.start}
        for tip,region,radix in self.steps:
            choices = self.edges(tree,region)
            check(len(choices)==radix, "wrong insertion domain")
            edge = choices[picks.pop()]
            tree = {x|tip if edge!=x and x&edge==edge else x for x in tree}
            tree.update((tip,tip|edge))
        return tuple(sorted(x for x in tree if x&(x-1)))

    def rank(self,masks):
        key = tuple(sorted(masks))
        tree = set(key) | {1<<i for i in range(self.n)}
        total,stride = 0,1
        for tip,region,radix in reversed(self.steps):
            parent = min((x for x in tree if x!=tip and x&tip), default=0)
            if not parent:
                raise ValueError("missing parent")
            tree = {x&~tip for x in tree if x!=tip}
            choices = self.edges(tree,region)
            total += stride*choices.index(parent^tip)
            stride *= radix
        if key!=self.unrank(total):
            raise ValueError("not a member")
        return total


def audit(dest):
    rows = []
    rng = Random("S31/singleton")
    for n in (4,5,6,7,17,31,63,127):
        for a in range(2,n-1) if n<=17 else [2,n//2,n-2]:
            c = n-a
            index = Insert(a,c)
            count = index.count
            ranks = range(count) if n<=7 else sorted({0,count-1,*(
                rng.randrange(count) for _ in range(62))})
            names = set()
            digest = sha256()
            cmask = ((1<<c)-1)<<(a-1)
            for i in ranks:
                key = index.unrank(i)
                check(len(key)==n-1 and key[-1]==(1<<n)-1 and index.rank(key)==i and
                      (cmask in key or (cmask|(1<<(n-1))) in key),"rank or score mismatch")
                names.add(key)
                digest.update(f"{i} {key}\n".encode())
            check(len(names)==len(ranks),"duplicate")
            if n<=7:
                check((2,names)==brute("A","A"*(a-1)+"C"*c+"G"),"incomplete language")
            rows.append((n,a,c,count,len(ranks),2**min(a,c)-2,digest.hexdigest()))
    table(dest/"s31-insert.tsv","n A_with_UA C trees checked required_masks samples_sha256",rows)


if __name__=="__main__":
    audit(Path(sys.argv[1]))
