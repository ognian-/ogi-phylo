"""Typed finite tree grammars and the bounded Native bridge wire format.

A string is a fixed named leaf or a $port; tuples are rooted hard multifurcations.
The fixed reference UA is a separate vertex attached to each parsed tree root.
"""
from dataclasses import dataclass
from functools import lru_cache
from itertools import product

REGION = ("a0", "a1", "a2")
LEAVES = REGION + ("x", "y", "z")
REGIONAL = ((("a0", "a1"), "a2"), (("a0", "a2"), "a1"),
            (("a1", "a2"), "a0"), ("a0", "a1", "a2"))
CONTEXTS = ((("$R", "x"), ("y", "z")), (("$R", "y"), ("x", "z")),
            (("$R", "z"), ("x", "y")), ("$R", "x", "y", "z"))
BYPASS = (("a0", "x"), ("a1", "y"), ("a2", "z"))

# Fixed before official execution. Raw column order: ref,a0,a1,a2,x,y,z.
# Repeated columns are serialized literally, rather than trusted weight inputs.
PANELS = (
    ("invariant_reference", ("AAAAAAA", "CCCCCCC", "GGGGGGG", "TTTTTTT")),
    ("paired_crossings", ("AAAAACC", "AAACACC", "AACACAC", "ACAAACC")),
    ("coherent_cross_sites", ("AAAACCC", "AACCAAC", "ACAACAC", "ACACCAA")),
    ("outside_classes", ("AAACAAA", "AAACCCC", "CAACCCC", "GAACCGT", "TAACGTC")),
    ("weighted_repeats", ("AAAACCC", "AAAACCC", "AAAACCC", "CAACCCC", "CAACCCC", "AAAAAAA")),
    ("four_state", ("ACGTACG", "CGTACGT", "GTACGTA", "TACGTAC", "AGCTGAC")),
    ("hard_star_mixed", ("AAACCGG", "CAAACCG", "GAACCGT", "TAACCGT", "CCCCCCC", "AAACCGG")),
    ("reference_edge", ("AAAAACC", "CAAAACC", "GAAAACC", "TAAAACC", "ACCCCAA", "TCCCCAA")),
)

def leaves(tree):
    if isinstance(tree, str):
        return (tree,)
    if not isinstance(tree, tuple) or len(tree) < 2:
        raise ValueError("a rooted internal production needs at least two children")
    return tuple(x for child in tree for x in leaves(child))

def replace(tree, port, replacement):
    if tree == port:
        return replacement
    return tree if isinstance(tree, str) else tuple(replace(c, port, replacement) for c in tree)

@dataclass(frozen=True)
class Grammar:
    """Acyclic grammar with exact named-leaf types and coherent tree parses."""
    types: tuple
    rules: tuple
    start: str = "$S"

    def validate(self):
        types, rules = dict(self.types), dict(self.rules)
        if len(types) != len(self.types) or len(rules) != len(self.rules) or set(types) != set(rules):
            raise ValueError("unique typed nonterminals and rules required")
        if self.start not in rules:
            raise ValueError("missing start")
        visiting, visited = set(), set()
        def visit(nt):
            if nt in visiting:
                raise ValueError("cyclic grammar")
            if nt in visited:
                return
            visiting.add(nt)
            if not nt.startswith("$") or not rules[nt] or len(set(types[nt])) != len(types[nt]):
                raise ValueError("invalid type or empty production set")
            for body in rules[nt]:
                footprint = []
                for token in leaves(body):
                    if token.startswith("$"):
                        if token not in types:
                            raise ValueError("untyped port")
                        visit(token)
                        footprint.extend(types[token])
                    else:
                        if not token.isascii() or not token.replace("_", "").isalnum() or len(token) > 31:
                            raise ValueError("invalid named leaf")
                        footprint.append(token)
                if len(footprint) != len(set(footprint)) or set(footprint) != set(types[nt]):
                    raise ValueError("production footprint is not the exact disjoint named leaf type")
            visiting.remove(nt)
            visited.add(nt)
        visit(self.start)
        if visited != set(rules):
            raise ValueError("unreachable nonterminal")
        return self

    def parses(self):
        self.validate()
        rules = dict(self.rules)
        @lru_cache(None)
        def expand(body):
            if isinstance(body, str):
                return tuple(t for p in rules[body] for t in expand(p)) if body in rules else (body,)
            return tuple(tuple(children) for children in product(*(expand(c) for c in body)))
        return frozenset(expand(self.start))

def grammar(region_mask, context_mask, bypass):
    return Grammar((("$R", REGION), ("$S", LEAVES)),
                   (("$R", tuple(p for i, p in enumerate(REGIONAL) if region_mask & (1 << i))),
                    ("$S", tuple(c for i, c in enumerate(CONTEXTS) if context_mask & (1 << i))
                     + ((BYPASS,) if bypass else ())))).validate()

def single_hole(context, region_type=REGION, full_type=LEAVES, port="$R"):
    tokens = leaves(context)
    if tokens.count(port) != 1:
        raise ValueError("single unit-cut interface requires exactly one physical hole")
    if isinstance(context, str):
        raise ValueError("hole needs a parent and one cut edge")
    known = [x for x in tokens if x != port]
    if any(x.startswith("$") for x in known) or set(known) & set(region_type):
        raise ValueError("unresolved port or overlapping footprint")
    if len(known) != len(set(known)) or set(known) | set(region_type) != set(full_type):
        raise ValueError("wrong outside footprint")
    return context

@dataclass(frozen=True)
class Panel:
    name: str
    names: tuple
    columns: tuple
    def __post_init__(self):
        if len(self.names) != len(set(self.names)) or not 1 <= len(self.columns) <= 16:
            raise ValueError("invalid named observation panel")
        if any(len(c) != len(self.names) + 1 or set(c) - set("ACGT") for c in self.columns):
            raise ValueError("invalid concrete DNA column")
    def observed(self, column):
        return dict(zip(self.names, column[1:]))
    @property
    def patterns(self):
        return tuple((c, self.columns.count(c)) for c in dict.fromkeys(self.columns))

def native_graph(g):
    """Serialize expression sharing and port alternatives, without scoring."""
    g.validate()
    rules = dict(g.rules)
    nodes, edges, ids = [("U", "-")], [], {}
    def node(body):
        if body in ids:
            return ids[body]
        if isinstance(body, str) and body.startswith("$"):
            raise ValueError("nonterminal needs a parent choice group")
        index = len(nodes)
        ids[body] = index
        nodes.append(("L", body) if isinstance(body, str) else ("I", "-"))
        if isinstance(body, tuple):
            for group, child in enumerate(body):
                choices = rules[child] if isinstance(child, str) and child in rules else (child,)
                for choice in choices:
                    edges.append((index, node(choice), group))
        return index
    for body in rules[g.start]:
        edges.append((0, node(body), 0))
    if not 2 <= len(nodes) <= 32 or not 1 <= len(edges) <= 64:
        raise ValueError("graph exceeds preregistered Native bridge bounds")
    return tuple(nodes), tuple(edges)

def native_case(case_id, g, panel):
    nodes, edges = native_graph(g)
    if set(dict(g.types)[g.start]) != set(panel.names):
        raise ValueError("panel/grammar observation mismatch")
    sequences = {n: "".join(c[i + 1] for c in panel.columns) for i, n in enumerate(panel.names)}
    rows = [f"CASE {case_id} {len(nodes)} {len(edges)} {len(panel.columns)}",
            "REF " + "".join(c[0] for c in panel.columns)]
    rows.extend(f"NODE {i} {kind} {name} {sequences[name] if kind == 'L' else '-'}"
                for i, (kind, name) in enumerate(nodes))
    rows.extend(f"EDGE {p} {c} {group}" for p, c, group in edges)
    return "\n".join(rows + ["END"]) + "\n"
