"""Bounded lexicographic search specified by complete ordinary literal words.

Inert on import. ROOT alone executes this independent HOST reference. Prefix
costs come from full whole-tree class/state vectors, never a producer chart,
restoration implementation, reported bound, winner or private numeric helper.
"""
import rs_chart_prefix_oracle as held

whole = held.whole
MAX64 = held.MAX64


class Words:
    def __init__(self,carrier,donor,masks,band,anchor,reference=b"AAA"):
        self.carrier,self.donor,self.masks,self.band,self.anchor = carrier,donor,masks,band,anchor
        self.reference = reference
        self.selection = whole.selection(carrier,(carrier,donor),*band)
        self.parts = self.selection["parts"]
        language = whole.language(carrier,(donor,),self.parts)
        self.alternatives = language["alternatives"]
        self.radices = tuple(len(row) for row in self.alternatives)
        self.rows = language["rows"]
        self.classes = whole.classes(masks,reference)
        self.scores = {}
        for row in self.rows:
            if row["tree"] not in self.scores:
                self.scores[row["tree"]] = whole.score(row["tree"],masks,reference)
        self.identity = whole.score(carrier,masks,reference)
        self.initial_lower = self.bound(())["lower_bound"]

    def bound(self,digits):
        coordinates = tuple(self.alternatives[index][digit]["coordinates"] for index,digit in enumerate(digits))
        rows = [row for row in self.rows if row["tuple"][:len(digits)] == coordinates]
        assert rows
        totals,vectors = [],[]
        for pattern in self.classes:
            site = pattern["site"]
            vector = tuple(min(self.scores[row["tree"]]["root_rows"][site][state] for row in rows) for state in range(4))
            total = min(self.scores[row["tree"]]["site_totals"][site] for row in rows)
            reference = b"ACGT".index(pattern["key"][0])
            assert min(vector[state]+(state != reference) for state in range(4)) == total
            vectors.append(vector)
            totals.append(total)
        lower = sum(value*pattern["weight"] for value,pattern in zip(totals,self.classes))
        coherent = min(self.scores[row["tree"]]["total"] for row in rows)
        assert lower <= coherent
        if len(digits) == len(self.parts):
            assert len(rows) == 1 and lower == coherent
        return dict(lower_bound=lower,vectors=tuple(vectors),class_totals=tuple(totals),coordinates=coordinates)

    def tree(self,digits):
        assert len(digits) == len(self.parts)
        choices = [self.alternatives[index][digit] for index,digit in enumerate(digits)]
        return whole.compose(self.carrier,self.parts,choices)


def words(kind="six",swapped=True,band=None):
    carrier,donor,masks,default_band,anchor = whole.fixture(kind)
    if swapped:
        carrier,donor = donor,carrier
    return Words(carrier,donor,masks,default_band if band is None else band,anchor)


def deep_words(swapped=True):
    carrier,donor,masks,_,anchor = whole.fixture("six")
    f,g = "chart-optimize-outside-f","chart-optimize-outside-g"
    carrier,donor = ((carrier,f),g),((donor,f),g)
    masks = dict(masks)
    masks[f] = masks[g] = (1,1,1)
    if swapped:
        carrier,donor = donor,carrier
    return Words(carrier,donor,masks,(3,12),anchor)


def tie_words():
    roots = [((whole.six_name(3*p),whole.six_name(3*p+1)),whole.six_name(3*p+2)) for p in range(4)]
    carrier = roots[0],(roots[1],(roots[2],roots[3]))
    a,b,c = (whole.six_name(k) for k in range(3))
    donor = (a,(b,c)),(roots[1],(roots[2],roots[3]))
    masks = whole.constant_masks(carrier)
    masks[a] = masks[b] = (2,2,2)
    return Words(carrier,donor,masks,(3,3),a,b"CCC")


class LargeGap:
    """65 disjoint literal triplets; closed-form FULL-completion prefix proof.

    Every triplet costs one per class. A forced class-mismatched triplet adds
    one reference-closed step; all remaining ports can choose the matching
    shape. For root-conditional A each actual root child containing a forced
    mismatch adds one; C costs65 and G/T67. This is an induction over ordinary
    binary whole trees, not a copied compiled-chart recurrence or enumeration.
    """
    def __init__(self):
        fixture = whole.wire
        self.carrier = fixture.display((1 << 65)-1,ports=65)
        self.donor = fixture.display(0,ports=65)
        self.masks = fixture.observations(ports=65)
        self.band,self.anchor,self.reference = (3,3),fixture.name(0),b"AAA"
        self.selection = whole.selection(self.carrier,(self.carrier,self.donor),*self.band)
        self.parts = self.selection["parts"]
        self.alternatives = [whole.local_language((self.carrier,self.donor),part) for part in self.parts]
        self.radices = tuple(len(row) for row in self.alternatives)
        assert self.radices == (2,)*65
        self.classes = whole.classes(self.masks)
        self.identity = whole.score(self.carrier,self.masks)
        self.groups = [whole.members(branch) for branch in self.carrier]
        self.initial_lower = 195
        assert (self.identity["total"],self.identity["ua"]) == (197,2)
        donor_score = whole.score(self.donor,self.masks)
        assert (donor_score["total"],donor_score["ua"]) == (196,1)

    def bound(self,digits):
        totals,vectors = [],[]
        for mismatch in (0,1):
            forced = [self.parts[index] for index,digit in enumerate(digits) if digit == mismatch]
            h = sum(any(part <= group for part in forced) for group in self.groups)
            vectors.append((65+h,65,67,67))
            totals.append(65+int(bool(forced)))
        return dict(lower_bound=2*totals[0]+totals[1],vectors=tuple(vectors),class_totals=tuple(totals),
                    coordinates=tuple(self.alternatives[index][digit]["coordinates"] for index,digit in enumerate(digits)))

    def tree(self,digits):
        assert len(digits) == 65
        return whole.wire.display(sum((digit == 0) << index for index,digit in enumerate(digits)),ports=65)


def run(domain,max_prefixes,max_extra):
    """Simple recursive specification; no production frames/offsets/costs."""
    assert 0 <= max_prefixes <= MAX64 and 0 <= max_extra <= MAX64
    selected = (0,)*len(domain.parts)
    incumbent = dict(domain.identity)
    selected_tree = domain.carrier
    rows = []
    identity_skipped = provisional = witnesses = gains = 0
    stop = None
    if domain.initial_lower == incumbent["total"]:
        stop = "root_bound"
    elif max_prefixes == 0:
        stop = "prefix_limit"

    def visit(digits,parent_row=MAX64):
        nonlocal selected,incumbent,selected_tree,identity_skipped,provisional,witnesses,gains,stop
        for digit in range(domain.radices[len(digits)]):
            current = digits+(digit,)
            if len(current) == len(domain.parts) and not any(current):
                identity_skipped += 1
                continue
            if len(rows) == max_prefixes:
                stop = "prefix_limit"
                return
            before = incumbent["total"]
            bound = domain.bound(current)
            rank,available = held.encode_rank(domain.radices,current)
            index = len(rows)
            row = dict(digits=current,depth=len(current),parent_row=parent_row,ordinal=digit,
                       coordinates=domain.alternatives[len(digits)][digit]["coordinates"],
                       prefix_ordinal=rank,prefix_ordinal_available=available,lower_bound=bound["lower_bound"],upper_bound=before,
                       vectors=bound["vectors"],class_totals=bound["class_totals"],exact=len(current) == len(domain.parts),
                       pruned=bound["lower_bound"] >= before)
            rows.append(row)
            if row["pruned"]:
                continue
            if row["exact"]:
                provisional += 1
                if witnesses == max_extra:
                    stop = "witness_limit"
                    return
                witnesses += 1
                candidate_tree = domain.tree(current)
                candidate = whole.score(candidate_tree,domain.masks,getattr(domain,"reference",b"AAA"))
                assert candidate["total"] == bound["lower_bound"] < incumbent["total"]
                selected,incumbent,selected_tree = current,candidate,candidate_tree
                gains += 1
                if domain.initial_lower == incumbent["total"]:
                    stop = "root_bound"
                    return
            else:
                visit(current,index)
                if stop is not None:
                    return
    if stop is None:
        visit(())
        if stop is None:
            stop = "exhausted"
    complete = stop in ("root_bound","exhausted")
    selected_rank,selected_available = held.encode_rank(domain.radices,selected)
    return dict(stop=stop,completed=complete,lower_bound=incumbent["total"] if complete else domain.initial_lower,
                initial_lower=domain.initial_lower,verification=incumbent,tree=selected_tree,selected=selected,
                selected_rank=selected_rank,selected_available=selected_available,returned_identity=not any(selected),
                rows=rows,identity_skipped=identity_skipped,provisional_gains=provisional,witness_attempts=witnesses,improvements=gains)


def verify_literals():
    main = run(words(band=(3,3)),100,1)
    assert (main["stop"],main["verification"]["total"],main["verification"]["ua"],len(main["rows"]),main["selected_rank"]) == ("exhausted",13,1,8,15)
    assert sum(row["pruned"] for row in main["rows"]) == 4 and main["identity_skipped"] == 0
    denied = run(words(band=(3,3)),8,0)
    assert (denied["stop"],denied["verification"]["total"],denied["lower_bound"],len(denied["rows"]),denied["provisional_gains"]) == ("witness_limit",14,12,8,1)
    assert denied["witness_attempts"] == 0 and denied["rows"][-1]["lower_bound"] == 13
    reverse = run(words(swapped=False,band=(3,3)),100,1)
    assert (reverse["verification"]["total"],len(reverse["rows"]),reverse["witness_attempts"]) == (13,2,0)
    assert run(words(band=(3,3)),7,1)["stop"] == "prefix_limit"
    assert run(words(band=(3,3)),0,0)["rows"] == []
    nested = run(words(),1000,1)
    assert (nested["verification"]["total"],len(nested["rows"]),nested["selected_rank"]) == (13,22,51)
    assert nested["selected"] == (0,1,1,0,1,1)
    assert any(row["upper_bound"] == 13 for row in nested["rows"])
    coarse = run(words(band=(6,6)),100,1)
    assert (coarse["verification"]["total"],len(coarse["rows"]),coarse["selected_rank"]) == (13,8,15)
    assert coarse["selected"] == (3,3)
    tiny = run(words("tiny",swapped=False),100,1)
    assert (tiny["stop"],tiny["verification"]["total"],len(tiny["rows"]),tiny["identity_skipped"],tiny["selected_rank"]) == ("root_bound",3,2,1,1)
    deep = run(deep_words(),1000,1)
    assert (deep["verification"]["total"],deep["verification"]["ua"],deep["selected_rank"]) == (13,0,51)
    assert max(row["depth"] for row in deep["rows"]) == 7
    tie = tie_words()
    assert sorted((value["total"],value["ua"]) for value in tie.scores.values()) == [(6,0),(6,3)]
    tied = run(tie,100,1)
    assert (tied["stop"],tied["verification"]["total"],tied["verification"]["ua"],tied["rows"]) == ("root_bound",6,3,[])
    large = LargeGap()
    stopped = run(large,1,0)
    assert (stopped["stop"],stopped["verification"]["total"],stopped["lower_bound"],len(stopped["rows"])) == ("prefix_limit",197,195,1)
    assert stopped["rows"][0]["lower_bound"] == 197 and stopped["rows"][0]["pruned"]
    assert held.multiplicity(large.radices) == 1 << 65
    return dict(disjoint_prefixes=8,nested_prefixes=22,initial_relaxation=12,verified_optimum=13,
                selected_nested_rank=51,pending_gain_denied=True,first_TOTAL_tie_UA=3,large_ports=65)


if __name__ == "__main__":
    import json
    print(json.dumps(dict(case="chart-optimize-independent-whole-oracle",**verify_literals()),sort_keys=True))
