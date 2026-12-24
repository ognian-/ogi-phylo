"""Exact optional-separator compiler for laminar binary markers and a signal.

Input is the bare alignment (UA first). No clades are presumed compulsory.
See publication/S32-separators.md for the connected-component proof.
"""
from bisect import bisect_right
from collections import Counter, defaultdict
from functools import cache
from itertools import product
from math import prod

from optimal import check
from u29_region import nodes, pair


class Unsupported(ValueError):
    """The input or a required interface falls outside the compiled class."""


def require(ok, message):
    if not ok:
        raise Unsupported(message)


def parse(rows, signal):
    require(len(rows) >= 3 and 0 <= signal < len(rows[0]), "invalid dimensions or signal")
    n = len(rows)-1
    full = (1 << n)-1
    require(all(len(s)==len(rows[0]) and set(s)<=set("ACGT") for s in rows),
            "require complete DNA")
    marks = Counter()
    constant = 0
    for j,col in enumerate(zip(*rows,strict=True)):
        symbols = Counter(col)
        if j != signal and sum(x>=2 for x in symbols.values())<=1:
            constant += len(symbols)-1
            continue
        require(len(symbols)==2,"nonbinary active column")
        bits = sum(1 << i for i,c in enumerate(col[1:]) if c!=col[0])
        if j==signal:
            signal_mask = bits
        else:
            marks[bits] += 1
    domains = [full,*sorted(marks,reverse=True)]
    tree = [[] for _ in domains]
    parents = [-1]
    units = []
    for i,mask in enumerate(domains):
        if i:
            supersets = [j for j in range(i) if mask & domains[j]==mask]
            p = supersets[-1]
            require(all(not (mask & x) or mask & x==mask for x in domains[:i]),"crossing markers")
            parents.append(p)
            tree[p].append(i)
    for i,mask in enumerate(domains):
        local = mask ^ sum(domains[j] for j in tree[i])
        tips = [1<<j for j in range(n) if (1<<j) & local]
        banks = tuple(tuple(t for t in tips if bool(t & signal_mask)==bool(c)) for c in (0,1))
        require(all(banks),"need both signal colors in each bag")
        units.append(banks)
    return (domains, tree, parents, units, [marks[v] for v in domains],
            constant+sum(marks.values())+len(domains))


def signals(rows):
    """All valid signal columns in physical order. The position is not a trusted premise."""
    if len(rows)<3:
        return ()
    result = []
    for j in range(len(rows[0])):
        try:
            parse(rows,j)
        except Unsupported:
            continue
        result.append(j)
    return tuple(result)


class Chart:
    """Interned binary products and disjoint choices on identical spans."""
    def __init__(self, budget):
        self.arcs,self.mask,self.ways,self.kinds = [],[],[],[]
        self.lookup = {}
        self.budget = budget
        self.alt_ends = {}
        self.rank_index = {}

    def add(self, kind, mask, arcs, count):
        key = (kind,arcs if kind else mask)
        z = self.lookup.get(key)
        if z is None:
            z = len(self.mask)
            require(z < self.budget,"chart node limit")
            self.lookup[key] = z
            self.arcs.append(arcs)
            self.mask.append(mask)
            self.ways.append(count)
            self.kinds.append(kind)
        return z

    def leaf(self, bit):
        return self.add(0,bit,(),1)

    def join(self, a, b):
        left,right = self.mask[a],self.mask[b]
        check(not left & right, "overlap")
        arcs = (a,b) if left<right else (b,a)
        return self.add(1,left|right,arcs,self.ways[a]*self.ways[b])

    def choice(self, args):
        opts = tuple(args)
        first = opts[0]
        if len(opts)==1:
            return first
        mask = self.mask[first]
        check(all(self.mask[v]==mask for v in opts) and len(set(opts))==len(opts),
              "invalid union")
        return self.add(2,mask,opts,sum(self.ways[v] for v in opts))

    def seal(self, root):
        self.root = root
        self.count = self.ways[root]
        self.lookup.clear()
        open_ = [root]
        reachable = set()
        while open_:
            i = open_.pop()
            if i not in reachable:
                reachable.add(i)
                open_.extend(self.arcs[i])
        self.used = sorted(reachable)

    def supports(self):
        """Counts of trees containing each clade and each complete daughter rule."""
        clades, rules = Counter(), Counter()
        out = [0]*len(self.mask)
        out[self.root] = 1
        for z in reversed(self.used):
            if self.kinds[z]==2:
                for a in self.arcs[z]:
                    out[a] += out[z]
                continue
            total = out[z]*self.ways[z]
            clades[self.mask[z]] += total
            if self.kinds[z]:
                a,b = self.arcs[z]
                rules[self.mask[z],self.mask[a],self.mask[b]] += total
                out[a] += out[z]*self.ways[b]
                out[b] += out[z]*self.ways[a]
        n = self.mask[self.root].bit_count()
        check(sum(clades.values())==(2*n-1)*self.count and sum(rules.values())==(n-1)*self.count
              and max(clades.values())==self.count,"lost support")
        return clades,rules

    def conditional(self, present=(), absent=()):
        """Count trees displaying every required mask and avoiding every forbidden one."""
        required,forbidden = frozenset(present),frozenset(absent)
        if not required<=set(self.mask) or required & forbidden:
            return 0
        # A rooted binary tree displays a valid clade iff none of its
        # clades crosses that set.  Maximal laminarity handles presence.
        totals = [0]*len(self.mask)
        for z in self.used:
            m = self.mask[z]
            if m in forbidden or any(m & x and m & x not in (m,x) for x in required):
                continue
            if self.kinds[z]==2:
                totals[z] = sum(totals[i] for i in self.arcs[z])
            else:
                totals[z] = prod(totals[i] for i in self.arcs[z])
        return totals[self.root]

    def unrank(self, rank):
        if not 0<=rank<self.count:
            raise IndexError("outside optimal family")
        def select(z,k):
            if self.kinds[z]==0:
                return (self.mask[z],)
            if self.kinds[z]==1:
                a,b = self.arcs[z]
                i,j = divmod(k,self.ways[b])
                return pair(select(a,i),select(b,j))
            if z not in self.alt_ends:
                ends = [0]
                for a in self.arcs[z]:
                    ends.append(ends[-1]+self.ways[a])
                self.alt_ends[z] = ends
            ends = self.alt_ends[z]
            i = bisect_right(ends,k)-1
            return select(self.arcs[z][i],k-ends[i])
        return select(self.root,rank)

    def rank(self, tree):
        """A missing derivation, including a suboptimal topology, is an error."""
        if tree[0]!=self.mask[self.root]:
            raise ValueError("wrong leaves")
        rules = {}
        for v in nodes(tree):
            if len(v)==1:
                if v[0].bit_count()!=1:
                    raise ValueError("unresolved")
            elif len(v)!=3 or pair(v[1],v[2])!=v:
                raise ValueError("noncanonical tree")
            else:
                rules[v[0]] = v[1][0]

        @cache
        def position(z):
            if not self.kinds[z]:
                return 0
            k = rules.get(self.mask[z])
            if k is None:
                return None
            if self.kinds[z]==1:
                a,b = self.arcs[z]
                if self.mask[a]!=k:
                    return None
                i = position(a)
                if i is not None:
                    j = position(b)
                    if j is not None:
                        return i*self.ways[b]+j
                return None
            if z not in self.rank_index:
                bank = defaultdict(list)
                offset = 0
                for a in self.arcs[z]:
                    # Nested choices are also disjoint. They may have
                    # several possible first splits, so leave unfiltered.
                    test = self.mask[self.arcs[a][0]] if self.kinds[a]==1 else None
                    bank[test].append((offset,a))
                    offset += self.ways[a]
                self.rank_index[z] = dict(bank)
            bank = self.rank_index[z]
            for split in (k,None):
                for offset,a in bank.get(split,()):
                    i = position(a)
                    if i is not None:
                        return offset+i
            return None
        index = position(self.root)
        position.cache_clear()
        if index is None:
            raise ValueError("outside optimal family")
        return index


def pivot_table(a,b,h,exclude):
    """Port-color relations on the small central star only.

    The first a and next b atoms are fixed colors 0 and 1. Last h atoms
    are ports. When exclude is true, the first atom of each fixed group
    is the branch toward a higher pivot, which wins any pivot tie.
    """
    @cache
    def shapes(units):
        if len(units)==1:
            return units
        forest = []
        for mask in range(1,1<<len(units),2):
            if mask+1==1<<len(units):
                continue
            left = tuple(x for j,x in enumerate(units) if mask>>j & 1)
            right = tuple(x for j,x in enumerate(units) if not (mask>>j & 1))
            forest.extend(product(shapes(left),shapes(right)))
        return tuple(forest)

    full = (1 << (a+b+h))-1
    def split_code(x, keys):
        if isinstance(x,int):
            return 1 << x
        u,v = x
        mask = split_code(u,keys) | split_code(v,keys)
        if (full ^ mask).bit_count()>1:
            keys.append(mask ^ full if mask & 1 else mask)
        return mask

    seen = {}
    for q in range(1<<h):
        l = (*range(a),*(a+b+i for i in range(h) if not (q>>i & 1)))
        r = (*range(a,a+b),*(a+b+i for i in range(h) if q>>i & 1))
        for x,y in product(shapes(l),shapes(r)):
            if exclude and 0 in x and a in y:
                continue
            # Suppress the degree-two vertex in the alternating edge.
            # The two complementary root masks specify the same split.
            keys = []
            split_code(x,keys)
            split_code(y,keys)
            key = tuple(sorted(set(keys)))
            if key not in seen:
                seen[key] = (x,y,[])
            seen[key][2].append(q)
    shapes.cache_clear()
    return tuple((x,y,tuple(labels)) for x,y,labels in seen.values())


class Compiler:
    """Recover a marked tree directly from observed sites and compile all optima.

    A restricted maximum segment size is an ablation. Such a restriction
    can lose winners. Other resource caps fail without returning a family.
    """
    @classmethod
    def discover(cls, rows, **options):
        """Infer the first legal signal directly from the alignment."""
        rows = tuple(rows)
        candidates = signals(rows)
        require(candidates,"no valid signal")
        return cls(rows,candidates[0],**options)

    def __init__(self, rows, signal=0, *, max_segment=None, max_ports=7,
                 max_pivot=9, budget=2000000, max_trials=2000000):
        self.rows = tuple(rows)
        self.signal = signal
        args = parse(self.rows,signal)
        self.domains,self.children,self.parent,self.bags,self.weight,self.score = args
        require(max_segment is None or max_segment>=1,"invalid component cap")
        self.max_segment = max_segment or len(self.bags)
        self.max_ports,self.max_pivot = max_ports,max_pivot
        self.max_trials = max_trials
        self.stats = Counter()
        self.tables = {}
        self.subforest = {}
        self.states,self.allow = {},{}
        self.graph = Chart(budget)
        self.local = [tuple(tuple(self.graph.leaf(y) for y in side) for side in units)
                      for units in self.bags]
        for j in reversed(range(len(self.bags))):
            self.compile(j)
        self.graph.seal(self.graph.choice(self.allowing(0,0)))
        self.subforest.clear()
        self.tables.clear()

    def allowing(self,v,c):
        return [x for state,x in self.states[v].items() if state>>c & 1]

    def compatible(self,v,c):
        if (v,c) not in self.allow:
            self.allow[v,c] = self.graph.choice(self.allowing(v,c))
        return self.allow[v,c]

    def free(self,atoms):
        """Any rooted binary refinement of these disjoint subfamilies."""
        if len(atoms)==1:
            return atoms[0]
        if len(atoms)==2:
            return self.graph.join(*atoms)
        key = tuple(sorted(atoms))
        if key in self.subforest:
            return self.subforest[key]
        require(len(key)<=self.max_pivot,"large refinement")
        opts = []
        for mask in range(1,(1<<len(key))-1,2):
            a = self.free(tuple(k for j,k in enumerate(key) if mask>>j & 1))
            b = self.free(tuple(k for j,k in enumerate(key) if not mask>>j & 1))
            opts.append(self.graph.join(a,b))
        z = self.subforest[key] = self.graph.choice(opts)
        return z

    def frame(self,units):
        # The incoming port is the unique hole. Defer refinements on
        # the path from this node to the hole until the exterior arrives.
        siblings = tuple(x for x in units if isinstance(x,int))
        if len(siblings)==len(units):
            return self.free(siblings)
        (path,) = (x for x in units if not isinstance(x,int))
        return (siblings,*path) if siblings else path

    def finish(self,a,b):
        if isinstance(a,int):
            a,b = b,a
        for siblings in a:
            b = self.free((b,*siblings))
        return b

    def chunks(self,top):
        """Every connected set containing top with only unit missing cuts."""
        def step(component, pending, outside):
            if not pending:
                yield component,outside
                return
            j = pending[0]
            yield from step(component,pending[1:],outside+(j,))
            if self.weight[j]==1 and len(component)<self.max_segment:
                yield from step(component+(j,),tuple(self.children[j])+pending[1:],outside)
        yield from step((top,),tuple(self.children[top]),())

    def compile(self,top):
        answers = defaultdict(list)
        for component,border in self.chunks(top):
            self.stats["segments"] += 1
            self.stats["max_ports"] = max(self.stats["max_ports"],len(border)+1)
            require(1+len(border)<=self.max_ports,"large segment boundary")
            graph = {v:[] for v in component}
            external = {v:[] for v in component}
            external[top].append(None)
            for w in component[1:]:
                v = self.parent[w]
                graph[v].append(w)
                graph[w].insert(0,v)
            for w in border:
                external[self.parent[w]].append(w)
            for pivot in component:
                self.pivot(pivot,top,graph,external,answers)
        self.states[top] = {mask:self.graph.choice(terms) for mask,terms in sorted(answers.items())}
        check(self.allowing(top,0) and (not top or self.allowing(top,1)), "no accepting entry")

    def pivot(self,p,top,adj,ports,answers):
        # With one signal change all tips of each color form one side.
        # Off the pivot, each port's color is determined by the topology.
        free_ports = ports[p]
        off = tuple(w for v in adj if v!=p for w in ports[v])
        branches = adj[p]
        a,b = (len(x)+len(branches) for x in self.local[p])
        h = len(free_ports)
        size = a+b+h
        self.stats["max_pivot"] = max(self.stats["max_pivot"],size)
        require(size<=self.max_pivot,"large pivot")
        key = a,b,h,p!=top
        if key not in self.tables:
            table = self.tables[key] = pivot_table(*key)
            self.stats["templates"] += len(table)
            self.stats["multicolor"] += sum(len(q)>1 for x,y,q in table)
        table = self.tables[key]
        options = [list(self.states[v].items()) if v is not None else [(3,())] for v in free_ports]
        self.stats["trials"] += len(table)*prod(map(len,options))*(1<<len(off))
        require(self.stats["trials"]<=self.max_trials,"pivot trial limit")

        for values in product((0,1), repeat=len(off)):
            assignment = dict(zip(off,values,strict=True))
            if top==0 and assignment.get(None)==1:
                continue  # the external UA has fixed color zero
            def sides(v,u):
                cells = [list(s) for s in self.local[v]]
                for w in adj[v]:
                    if w!=u:
                        for c,branch in enumerate(sides(w,v)):
                            cells[c].append(branch)
                for w in ports[v]:
                    c = assignment[w]
                    cells[c].append(() if w is None else self.compatible(w,c))
                return tuple(self.frame(s) for s in cells)
            buds = [sides(w,p) for w in branches]
            fixed = tuple(x for c in (0,1) for x in (*[z[c] for z in buds],*self.local[p][c]))
            for chosen in product(*options):
                actual = (*fixed,*(node for state,node in chosen))
                def expand(x):
                    if isinstance(x,int):
                        return actual[x]
                    l,r = x
                    return self.frame([expand(l),expand(r)])
                for left,right,labels in table:
                    states = 0
                    for code in labels:
                        if all((s>>((code>>i)&1)) & 1 for i,(s,_) in enumerate(chosen)):
                            states |= 1 << ((code & 1) if p==top else assignment[None])
                    if states and (top!=0 or states & 1):
                        term = self.finish(expand(left),expand(right))
                        answers[states].append(term)
                        self.stats["accepted"] += 1
