"""Immediate sibling proofs from complete ordinary literal whole trees.

Inert on import; ROOT alone executes this HOST original. Held helpers supply
literal trees, actual source-root partition admission, whole Sankoff/Fitch/UA
and ordinary prefix controls. No producer graph/pass/response is oracle data.
"""
import rs_chart_prefix_oracle as prefix

MAX64 = prefix.MAX64
whole = prefix.whole


def proof(domain,digits):
    """Exact class/state minima over EVERY coherent raw completion."""
    assert len(digits) <= len(domain.parts)
    coordinates = tuple(domain.alternatives[index][digit]["coordinates"] for index,digit in enumerate(digits))
    rank,rank_available = prefix.encode_rank(domain.radices,digits)
    if hasattr(domain,"rows"):
        rows = [row for row in domain.rows if row["tuple"][:len(digits)] == coordinates]
        assert rows
        vectors,totals = [],[]
        for pattern in domain.classes:
            site = pattern["site"]
            vector = tuple(min(domain.scores[row["tree"]]["root_rows"][site][state] for row in rows)
                           for state in range(4))
            total = min(domain.scores[row["tree"]]["site_totals"][site] for row in rows)
            reference = b"ACGT".index(pattern["key"][0])
            assert min(vector[state]+(state != reference) for state in range(4)) == total
            vectors.append(vector)
            totals.append(total)
        physical_identity = any(row["tree"] == domain.carrier for row in rows)
        coherent = min(domain.scores[row["tree"]]["total"] for row in rows)
    else:
        # Held N65 construction has one common child-hole plus one fixed A
        # leaf at every ancestor. Only the bottom raw choice changes either
        # physical whole. Both ordinary whole vectors were checked at domain
        # construction; no 2^65 enumeration or clipped suffix is used.
        assert domain.radices == (2,)*65
        vectors,totals = [(0,2,2,2)],[0]
        physical_identity = len(digits) < 65 or digits[-1] == 0
        coherent = 0
    lower = sum(total*pattern["weight"] for total,pattern in zip(totals,domain.classes))
    suffix = prefix.multiplicity(domain.radices[len(digits):])
    assert lower <= coherent
    result = dict(count=len(digits),digits=tuple(digits),coordinates=coordinates,
                  rank=rank,rank_available=rank_available,vectors=tuple(vectors),class_totals=tuple(totals),
                  lower_bound=lower,suffix=suffix,suffix_available=suffix <= MAX64,
                  returned_prefix_witness=all(row == (0,0,0) for row in coordinates),
                  physical_identity_completion=physical_identity,coherent_minimum=coherent,
                  refuted=lower >= domain.identity["total"])
    if len(digits) == len(domain.parts):
        assert lower == coherent and suffix == 1
    if rank_available:
        # A separate held single-prefix oracle control, never native output.
        old = domain.expected(len(digits),rank)
        assert (result["lower_bound"],result["vectors"],result["class_totals"],result["returned_prefix_witness"]) == (
                old["bound"],old["vectors"],old["class_totals"],old["returned_prefix_witness"])
    return result


def fanout_digits(domain,digits,max_children):
    assert 0 <= max_children <= MAX64
    parent = proof(domain,digits)
    terminal = len(digits) == len(domain.parts)
    count = 0 if terminal else domain.radices[len(digits)]
    children = []
    for ordinal in range(min(count,max_children)):
        value = proof(domain,tuple(digits)+(ordinal,))
        value.update(ordinal=ordinal,coordinates=domain.alternatives[len(digits)][ordinal]["coordinates"])
        children.append(value)
    completed = terminal or len(children) == count
    split_available = not terminal and completed
    split = min(row["lower_bound"] for row in children) if split_available else None
    if split_available:
        assert split >= parent["lower_bound"]
        assert split <= parent["coherent_minimum"]
        # min over complete WEIGHTED child bounds is different from taking
        # per-class minima across children before weighting.
        relaxed = sum(pattern["weight"]*min(row["class_totals"][index] for row in children)
                      for index,pattern in enumerate(domain.classes))
        assert relaxed == parent["lower_bound"]
    return dict(parent=parent,terminal=terminal,children=count,rows=children,
                max_children=max_children,completed=completed,
                stop="terminal_prefix" if terminal else "children_complete" if completed else "child_limit",
                split_lower_bound=split,split_available=split_available,
                split_refuted=split_available and split >= domain.identity["total"])


def fanout(domain,count,rank,max_children):
    digits = prefix.decode_rank(domain.radices,count,rank)
    return fanout_digits(domain,digits,max_children)


def verify_literals():
    tiny_nodes = 0
    for swapped in (False,True):
        for reverse in (False,True):
            domain = prefix.FiniteLanguage(swapped=swapped,reverse_parts=reverse)
            for count in range(3):
                for rank in range(prefix.multiplicity(domain.radices[:count])):
                    result = fanout(domain,count,rank,MAX64)
                    assert result["completed"]
                    tiny_nodes += 1
    for swapped in (False,True):
        domain = prefix.FiniteLanguage("six",swapped=swapped,band=(3,3))
        value = fanout(domain,0,0,2)
        assert value["parent"]["lower_bound"] == 12
        assert [row["class_totals"] for row in value["rows"]] == ([(5,4),(4,5)] if swapped else [(4,5),(5,4)])
        assert [row["lower_bound"] for row in value["rows"]] == ([14,13] if swapped else [13,14])
        assert value["split_lower_bound"] == 13 and domain.identity["total"] == (14 if swapped else 13)
        for limit in (0,1):
            partial = fanout(domain,0,0,limit)
            assert partial["parent"]["lower_bound"] == 12 and not partial["completed"]
            assert len(partial["rows"]) == limit and partial["split_lower_bound"] is None
            assert not partial["split_available"] and not partial["split_refuted"]
        assert fanout(domain,0,0,99)["split_lower_bound"] == 13

    nested = prefix.FiniteLanguage("six")
    nodes = edges = 0
    for count in range(7):
        for rank in range(prefix.multiplicity(nested.radices[:count])):
            result = fanout(nested,count,rank,MAX64)
            nodes += 1
            edges += len(result["rows"])
    assert (nodes,edges) == (477,476)
    aliases = fanout(nested,0,0,4)
    assert aliases["children"] == 4 and [row["lower_bound"] for row in aliases["rows"]] == [12]*4
    assert aliases["split_lower_bound"] == 12
    nonzero = fanout(nested,1,1,2)
    assert not nonzero["parent"]["returned_prefix_witness"]
    assert nonzero["parent"]["physical_identity_completion"]
    assert [row["lower_bound"] for row in nonzero["rows"]] == [13,14]
    assert not any(row["returned_prefix_witness"] for row in nonzero["rows"])
    assert nonzero["split_lower_bound"] == 13

    depth = prefix.FiniteLanguage("depth")
    for count in range(5):
        for rank in range(1 << count):
            result = fanout(depth,count,rank,MAX64)
            assert result["parent"]["lower_bound"] == 0
            assert result["split_lower_bound"] == (None if count == 4 else 0)
    stopped = fanout(depth,0,0,0)
    assert stopped["parent"]["refuted"] and not stopped["split_refuted"] and not stopped["completed"]
    zero = fanout(prefix.FiniteLanguage(band=(100,100)),0,0,MAX64)
    assert zero["terminal"] and zero["children"] == 0 and zero["split_lower_bound"] is None
    one = fanout(prefix.FiniteLanguage(band=(3,3)),0,0,MAX64)
    assert [row["lower_bound"] for row in one["rows"]] == [5,3]

    overflow = prefix.OverflowLanguage()
    value = fanout(overflow,64,MAX64,2)
    assert value["completed"] and value["children"] == 2 and value["split_lower_bound"] == 0
    assert not any(row["rank_available"] for row in value["rows"])
    assert [row["rank"] for row in value["rows"]] == [(1 << 65)-2,(1 << 65)-1]
    terminal = fanout_digits(overflow,(1,)*65,2)
    assert terminal["terminal"] and terminal["completed"] and not terminal["parent"]["rank_available"]
    assert terminal["children"] == 0 and not terminal["split_available"]
    return dict(tiny_parent_nodes=tiny_nodes,nested_parent_nodes=nodes,nested_child_bounds=edges,
                ordinary_relaxation=12,child_bounds=[13,14],split_lower_bound=13,
                overflow_ports=65,overflow_children=2)


if __name__ == "__main__":
    import json
    print(json.dumps(dict(case="chart-prefix-fanout-whole-oracle",**verify_literals()),sort_keys=True))
