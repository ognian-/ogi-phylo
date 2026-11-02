"""App308 prefix oracle from complete literal wholes, never a producer DAG.

Inert on import. ROOT alone runs this ordinary HOST test after source-first.
The held App307 oracle owns literal geometry, actual-port-root admission and
ordinary full-tree Sankoff/Fitch/UA. No producer message or bound supplies data.
"""
from itertools import product

import rs_chart_oracle as whole

MAX64 = (1 << 64) - 1


def multiplicity(radices):
    value = 1
    for radix in radices:
        value *= radix
    return value


def decode_rank(radices, count, ordinal):
    """Backward division needs no bounded prefix-product multiplication."""
    if not 0 <= count <= len(radices) or not 0 <= ordinal <= MAX64:
        raise ValueError("invalid prefix count or unsigned ordinal")
    digits = [0] * count
    for index in range(count-1,-1,-1):
        ordinal,digits[index] = divmod(ordinal,radices[index])
    if ordinal:
        raise ValueError("rank outside exact prefix language")
    return tuple(digits)


def encode_rank(radices, digits):
    value = 0
    for radix,digit in zip(radices,digits):
        assert 0 <= digit < radix
        value = value*radix+digit
    return value, value <= MAX64


def inputs(kind="tiny", swapped=False):
    carrier,donor,masks,band,anchor = whole.fixture(kind)
    if swapped:
        carrier,donor = donor,carrier
    return carrier,donor,masks,band,anchor


class FiniteLanguage:
    def __init__(self, kind="tiny", swapped=False, band=None, reverse_parts=False):
        self.carrier,self.donor,self.masks,default_band,self.anchor = inputs(kind,swapped)
        self.band = default_band if band is None else band
        self.selection = whole.selection(self.carrier,(self.carrier,self.donor),*self.band)
        self.parts = list(self.selection["parts"])
        if reverse_parts:
            self.parts.reverse()
        domain = whole.language(self.carrier,(self.donor,),self.parts)
        self.alternatives = domain["alternatives"]
        self.radices = tuple(len(row) for row in self.alternatives)
        self.rows = domain["rows"]
        self.scores = {}
        for row in self.rows:
            tree = row["tree"]
            if tree not in self.scores:
                self.scores[tree] = whole.score(tree,self.masks)
        self.classes = whole.classes(self.masks)
        self.identity = whole.score(self.carrier,self.masks)
        self.initial_lower = self._bound(self.rows)["bound"]

    def _bound(self, rows):
        vectors,totals = [],[]
        for pattern in self.classes:
            site = pattern["site"]
            vector = tuple(min(self.scores[row["tree"]]["root_rows"][site][state] for row in rows)
                           for state in range(4))
            total = min(self.scores[row["tree"]]["site_totals"][site] for row in rows)
            ref = b"ACGT".index(pattern["key"][0])
            assert min(vector[state]+(state != ref) for state in range(4)) == total
            vectors.append(vector)
            totals.append(total)
        return dict(vectors=tuple(vectors),class_totals=tuple(totals),
                    bound=sum(value*pattern["weight"] for value,pattern in zip(totals,self.classes)))

    def expected(self, count, ordinal):
        digits = decode_rank(self.radices,count,ordinal)
        coordinates = tuple(self.alternatives[index][digit]["coordinates"] for index,digit in enumerate(digits))
        rows = [row for row in self.rows if row["tuple"][:count] == coordinates]
        assert rows
        suffix = multiplicity(self.radices[count:])
        assert len(rows) == suffix
        result = self._bound(rows)
        coherent = min(self.scores[row["tree"]]["total"] for row in rows)
        assert result["bound"] <= coherent
        if count == len(self.parts):
            assert len(rows) == 1 and result["bound"] == coherent
        if count == 0:
            assert result["bound"] == self.initial_lower
        result.update(count=count,ordinal=ordinal,digits=digits,coordinates=coordinates,
                      suffix=suffix,suffix_available=suffix <= MAX64,
                      complete_assignment=count == len(self.parts),
                      returned_prefix_witness=all(row == (0,0,0) for row in coordinates),
                      physical_identity_completion=any(row["tree"] == self.carrier for row in rows),
                      global_total=self.identity["total"],global_ua=self.identity["ua"],
                      refuted=result["bound"] >= self.identity["total"],
                      coherent_minimum=coherent,reused=count == 0)
        return result


class OverflowLanguage:
    """65 raw binary choices project to two complete all-A physical wholes."""
    def __init__(self):
        self.carrier,self.donor,self.masks,self.band,self.anchor = inputs("overflow")
        self.selection = whole.selection(self.carrier,(self.carrier,self.donor),*self.band)
        self.parts = self.selection["parts"]
        self.alternatives = [whole.local_language((self.carrier,self.donor),part) for part in self.parts]
        self.radices = tuple(len(row) for row in self.alternatives)
        assert self.radices == (2,)*65
        self.classes = whole.classes(self.masks)
        assert len(self.classes) == 1 and self.classes[0]["weight"] == 3
        self.identity = whole.score(self.carrier,self.masks)
        for tree in (self.carrier,self.donor):
            value = whole.score(tree,self.masks)
            assert value["root_rows"] == ((0,2,2,2),)*3
            assert (value["total"],value["ua"]) == (0,0)
        self.initial_lower = 0

    def expected(self, count, ordinal):
        digits = decode_rank(self.radices,count,ordinal)
        coordinates = tuple(self.alternatives[index][digit]["coordinates"] for index,digit in enumerate(digits))
        suffix = multiplicity(self.radices[count:])
        # Each ancestor context is one selected-child hole and one fixed A
        # leaf; its raw source choice vanishes after child substitution. Only
        # the bottom choice changes the physical whole. Every complete whole
        # is all-A, so every prefix has this same exact class vector/bound.
        return dict(count=count,ordinal=ordinal,digits=digits,coordinates=coordinates,
                    vectors=((0,2,2,2),),class_totals=(0,),bound=0,suffix=suffix,
                    suffix_available=suffix <= MAX64,complete_assignment=count == 65,
                    returned_prefix_witness=all(row == (0,0,0) for row in coordinates),
                    physical_identity_completion=count < 65 or digits[-1] == 0,
                    global_total=0,global_ua=0,refuted=True,coherent_minimum=0,reused=count == 0)


def verify_literals():
    # Full weighted per-class minima, not only bound <= coherent whole minimum.
    tiny_prefixes = 0
    for swapped,reverse in product((False,True),repeat=2):
        domain = FiniteLanguage(swapped=swapped,reverse_parts=reverse)
        assert domain.radices == (2,2) and len(domain.rows) == 4
        for count in range(3):
            for ordinal in range(multiplicity(domain.radices[:count])):
                expected = domain.expected(count,ordinal)
                assert encode_rank(domain.radices,expected["digits"]) == (ordinal,True)
                tiny_prefixes += 1
        if not reverse:
            wanted = (4,6,3,5) if swapped else (5,3,6,4)
            assert tuple(domain.expected(2,rank)["bound"] for rank in range(4)) == wanted
            assert tuple(domain.expected(1,rank)["bound"] for rank in range(2)) == ((4,3) if swapped else (3,4))
        elif swapped:
            branch = domain.expected(1,1)
            assert (branch["bound"],branch["global_total"],branch["refuted"],branch["returned_prefix_witness"]) == (5,4,True,False)
    tiny = FiniteLanguage(swapped=True)
    branch = tiny.expected(1,1)
    assert (branch["bound"],branch["coherent_minimum"],branch["global_total"]) == (3,3,4)
    assert not branch["refuted"] and not branch["returned_prefix_witness"]
    assert branch["class_totals"] == (1,1) and [row["weight"] for row in tiny.classes] == [2,1]

    six = FiniteLanguage("six")
    assert six.radices == (4,2,2,4,2,2) and len(six.rows) == 256
    six_prefixes = 0
    for count in range(7):
        suffix_total = 0
        for ordinal in range(multiplicity(six.radices[:count])):
            value = six.expected(count,ordinal)
            suffix_total += value["suffix"]
            if count:
                parent = six.expected(count-1,ordinal//six.radices[count-1])
                assert value["bound"] >= parent["bound"]
                assert all(child >= old for child_row,old_row in zip(value["vectors"],parent["vectors"])
                           for child,old in zip(child_row,old_row))
            six_prefixes += 1
        assert suffix_total == 256  # Raw coverage only; aliases remain distinct.
    assert six_prefixes == 477
    refuted = six.expected(2,1)
    assert (refuted["class_totals"],refuted["bound"],refuted["global_total"],refuted["suffix"]) == ((5,4),14,13,32)
    assert refuted["refuted"] and not refuted["returned_prefix_witness"]
    alias = six.expected(1,1)
    assert alias["physical_identity_completion"] and not alias["returned_prefix_witness"]
    assert (alias["bound"],alias["global_total"]) == (12,13)
    exact = six.expected(6,255)
    assert (exact["bound"],exact["global_total"],exact["global_ua"],exact["suffix"]) == (14,13,1,1)

    depth = FiniteLanguage("depth")
    assert len(depth.parts) == 4 and max(depth.selection["depths"]) == 3
    for count in range(5):
        for ordinal in range(1 << count):
            assert depth.expected(count,ordinal)["bound"] == 0
    zero = FiniteLanguage(band=(100,100))
    assert zero.expected(0,0)["complete_assignment"] and zero.expected(0,0)["bound"] == 5
    one = FiniteLanguage(band=(3,3))
    assert one.expected(1,1)["bound"] == 3 and not one.expected(1,1)["returned_prefix_witness"]

    overflow = OverflowLanguage()
    assert not overflow.expected(0,0)["suffix_available"]
    assert not overflow.expected(1,1)["suffix_available"]
    assert overflow.expected(2,1)["suffix"] == 1 << 63
    assert overflow.expected(65,MAX64)["digits"] == (0,)+(1,)*64
    assert overflow.expected(65,MAX64)["suffix"] == 1
    assert encode_rank(overflow.radices,(1,)*65) == ((1 << 65)-1,False)
    for radices,count,rank in (((2,2),0,1),((2,2),1,2),((2,2),3,0)):
        try:
            decode_rank(radices,count,rank)
        except ValueError:
            pass
        else:
            raise AssertionError("invalid rank/count was admitted")
    return dict(tiny_prefixes=tiny_prefixes,six_raw_prefixes=six_prefixes,
                six_raw_derivations=256,six_unique_wholes=len(six.scores),
                proper_refuted_bound=14,global_identity_total=13,overflow_ports=65)


if __name__ == "__main__":
    import json
    print(json.dumps(dict(case="chart-prefix-independent-whole-oracle",**verify_literals()),sort_keys=True))
