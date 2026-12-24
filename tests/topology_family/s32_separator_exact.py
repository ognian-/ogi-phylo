"""Cross-check every named tree against independent native and literal controls."""
from collections import Counter
from functools import cache
from hashlib import sha256
from pathlib import Path

from optimal import check
from s32_separators import Chart
from u29_region import nodes


def dump(g,path):
    """Archive a reachable grammar, not individual trees. Keep the rank order."""
    mapping = [None]*len(g.mask)
    with path.open("w") as f:
        print("op\tmask\tcount\tchildren",file=f)
        for i,k in enumerate(g.used):
            mapping[k] = i
            kids = ",".join(str(mapping[a]) for a in g.arcs[k])
            f.write(f"{'LJU'[g.kinds[k]]}\t{g.mask[k]:x}\t{g.ways[k]}\t{kids or '-'}\n")
    check(g.used[-1]==g.root,"wrong archive root")


def read(path):
    """Independent loader. Recompute sizes and verify partitions on every node."""
    g = Chart(0)
    with Path(path).open() as f:
        check(next(f)=="op\tmask\tcount\tchildren\n","grammar header")
        for i,line in enumerate(f):
            op,text,num,children = line.rstrip().split("\t")
            mask,ways = int(text,16),int(num)
            arcs = () if children=="-" else tuple(map(int,children.split(",")))
            check(mask>0 and all(0<=j<i for j in arcs),"bad edge")
            if op=="L":
                check(not arcs and mask.bit_count()==1 and ways==1,"bad leaf")
            elif op=="J":
                a,b = arcs
                x,y = g.mask[a],g.mask[b]
                check(x<y and not x&y and x|y==mask and g.ways[a]*g.ways[b]==ways,"bad join")
            else:
                check(op=="U" and len(set(arcs))==len(arcs)>1 and
                      all(g.mask[j]==mask for j in arcs) and ways==sum(g.ways[j] for j in arcs),
                      "bad union")
            g.kinds.append("LJU".index(op))
            g.mask.append(mask)
            g.arcs.append(arcs)
            g.ways.append(ways)
    g.seal(len(g.mask)-1)
    check(len(g.mask)==len(g.used) and g.mask[-1]+1==1<<g.mask[-1].bit_length(),"bad root")
    return g


def key(t,n):
    """Pack internal masks in canonical preorder, n bits per mask."""
    x = 0
    j = 0
    for v in nodes(t):
        if len(v)>1:
            x |= v[0] << j
            j += n
    check(j==n*(n-1),"unresolved reference")
    return x


def name_digest(names,n):
    h = sha256()
    previous = -1
    for k in names:
        check(previous<k,"non-unique tree")
        previous = k
        h.update(k.to_bytes((n*(n-1)+7)//8,"little"))
    return h.hexdigest()


def packed(g):
    """Whole compiled language in rank order, with no topology sampling."""
    n = g.mask[g.root].bit_count()
    incoming = Counter(i for v in g.used for i in g.arcs[v])
    bank = {}
    for z in g.used:
        if g.kinds[z]==0:
            row = [0]
        elif g.kinds[z]==1:
            a,b = g.arcs[z]
            shift = g.mask[a].bit_count()*n
            start = g.mask[z]
            row = [start | (x<<n) | (y<<shift) for x in bank[a] for y in bank[b]]
        else:
            row = [v for k in g.arcs[z] for v in bank[k]]
        check(len(row)==g.ways[z],"compiled multiplicity")
        for child in g.arcs[z]:
            incoming[child] -= 1
            if not incoming[child]:
                del bank[child]
        bank[z] = row
    return bank[g.root]


def native(path,n):
    """Expand native L3G1 into exact packed keys and independent feature sums.

    Use inside counts of features on subfamilies. The compiler instead
    propagates outside counts from the root over its own binary graph.
    """
    def join(u,v):
        if u[0]>v[0]:
            return join(v,u)
        a,left,X = u
        b,right,Y = v
        m = a|b
        check(not a&b,"overlap")
        shift = a.bit_count()*n
        encoded = [m | (x << n) | (y << shift) for x in left for y in right]
        features = {(m,a,b):len(encoded)}
        for rule,count in X.items():
            features[rule] = count*len(right)
        for rule,count in Y.items():
            features[rule] = count*len(left)
        return m,encoded,features
    def union(cases):
        values = []
        score = Counter()
        mask = None
        for m,trees,features in cases:
            check(mask in (None,m),"mixed span")
            mask = m
            values.extend(trees)
            score.update(features)
        return mask,values,score

    header,*body = path.read_text().splitlines()
    check(header.split("\t")[:2]==["L3G1",str(n)],"different native panel")
    bank = []
    for line in body:
        index,tag,hexmask,code = line.split("\t")
        arcs = tuple(map(int,code.split(","))) if code!="-" else ()
        check(len(bank)==int(index) and all(0<=j<len(bank) for j in arcs),"bad native order")
        if tag=="leaf":
            check(int(index)<n and not arcs,"bad tip")
            row = 1<<int(index),[0],{}
        elif tag=="choice":
            row = union(bank[j] for j in arcs)
        elif tag=="join":
            a,b = arcs
            row = join(bank[a],bank[b])
        else:
            check(tag=="refine" and len(arcs)>=3,"bad native operator")
            @cache
            def all_resolutions(options):
                if len(options)==1:
                    return bank[options[0]]
                return union(join(all_resolutions(tuple(a for j,a in enumerate(options) if k>>j&1)),
                                  all_resolutions(tuple(a for j,a in enumerate(options) if not k>>j&1)))
                             for k in range(1,(1<<len(options))-1,2))
            row = all_resolutions(arcs)
            all_resolutions.cache_clear()
        check(int(hexmask,16)==row[0],"bad source clade")
        bank.append(row)
    mask,names,rules = bank[-1]
    check(mask==(1<<n)-1,"native did not span names")
    clades = Counter({1<<i:len(names) for i in range(n)})
    for (m,a,b),weight in rules.items():
        clades[m] += weight
    return sorted(names),clades,rules
