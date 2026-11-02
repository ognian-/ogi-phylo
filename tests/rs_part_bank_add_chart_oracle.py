"""Whole-source accumulation: exact literal languages, not score authority.

Inert on import. ROOT alone executes these HOST originals. Held ordinary whole
Sankoff/Fitch/UA and actual source-root slot admission supply the finite oracle.
The format2 dependency is used ONLY for decode, never its growth-filtering
contributors()/verify_saved(), which would discard this new nonprimary source.
"""
import rs_chart_optimize_oracle as search
import rs_part_bank_v2_oracle as bank_wire

whole = search.whole
MAX64 = search.MAX64
CARRIER_BITS,OLD_BITS,INCOMING_BITS = 15,14,1


def sources(comb=False):
    carrier,old,incoming = (whole.six_tree(bits) for bits in (CARRIER_BITS,OLD_BITS,INCOMING_BITS))
    if comb:
        first,second,third,fourth = incoming[0][0],incoming[0][1],incoming[1][0],incoming[1][1]
        incoming = first,(second,(third,fourth))
    return carrier,old,incoming


def preservation(before,incoming,band):
    chosen = whole.selection(before[0],tuple(before),*band)
    missing = tuple(part for part in chosen["parts"] if whole.subtree(incoming,part) is None)
    duplicate = next((index for index,tree in enumerate(before) if tree == incoming),None)
    return dict(selection=chosen,missing=missing,admissible=not missing,duplicate_source=duplicate)


class Family(search.Words):
    """The held complete-word/prefix mathematics over ALL actual contributors."""
    def __init__(self,contributors,band=(3,6)):
        self.sources = tuple(contributors)
        self.carrier,self.donor = self.sources[0],self.sources[-1]
        self.masks,self.reference,self.band,self.anchor = whole.six_masks(),b"AAA",band,whole.six_name(0)
        self.selection = whole.selection(self.carrier,self.sources,*band)
        self.parts = self.selection["parts"]
        language = whole.language(self.carrier,self.sources[1:],self.parts)
        self.alternatives,self.rows = language["alternatives"],language["rows"]
        self.radices = tuple(len(row) for row in self.alternatives)
        self.classes = whole.classes(self.masks)
        self.scores = {}
        for row in self.rows:
            if row["tree"] not in self.scores:
                self.scores[row["tree"]] = whole.score(row["tree"],self.masks)
        self.identity = whole.score(self.carrier,self.masks)
        self.initial_lower = self.bound(())["lower_bound"]


def primary(contributors):
    return whole.local_language(tuple(contributors),frozenset(whole.six_name(index) for index in range(3)))


def verify_bank(data,expected_sources):
    """Exact original format2 frames, including primary-nongrowing sources."""
    expected_sources = tuple(expected_sources)
    decoded = bank_wire.decode(data)
    header = decoded["header"]
    assert header[:4] == (2,1,len(expected_sources),len(expected_sources)-1)
    assert header[10:] == (12,3,2,1,1,14,2)
    choices = primary(expected_sources)
    assert decoded["mode"] == 1 and decoded["total"] == len(choices) == 2
    assert decoded["rows"] == ((1,2,1,1,0,1),(2,1,1,1,1,1))
    anchor = frozenset(whole.six_name(index) for index in range(3))
    root = whole.subtree(expected_sources[0],anchor)
    members = (anchor,whole.members(root[0]),whole.members(root[1]))
    assert decoded["members"] == tuple(tuple(name.encode() for name in sorted(group)) for group in members)
    frames = decoded["frames"]
    assert len(frames) == len(expected_sources)
    for ordinal,(frame,expected) in enumerate(zip(frames,expected_sources)):
        assert frame[:3] == (ordinal,1,1)  # Actual rs_fold_input source provenance and held objective.
        tree,masks = whole.wire.decode(frame[3])
        assert (tree,masks) == (expected,whole.six_masks())
    return decoded


def verify_literals():
    carrier,old,incoming = sources()
    masks = whole.six_masks()
    assert [(whole.score(tree,masks)["total"],whole.score(tree,masks)["ua"]) for tree in (carrier,old,incoming)] == [(14,2),(15,3),(15,3)]
    # Same TOTAL and UA do not establish WHOLE duplication.
    assert preservation((carrier,old),incoming,(3,6))["duplicate_source"] is None
    assert preservation((carrier,old,incoming),incoming,(3,6))["duplicate_source"] == 2
    assert preservation((carrier,old),carrier,(3,6))["duplicate_source"] == 0
    assert len(primary((carrier,old))) == len(primary((carrier,old,incoming))) == 2
    before,after = Family((carrier,old)),Family((carrier,old,incoming))
    assert before.radices == (2,2,1,1,1,1) and after.radices == (4,2,2,4,2,2)
    assert (len(before.rows),len(before.scores),before.initial_lower) == (4,2,14)
    assert (len(after.rows),len(after.scores),after.initial_lower) == (256,16,12)
    assert before.parts == after.parts and preservation((carrier,old),incoming,(3,6))["admissible"]
    after_by_coordinates = {row["tuple"]:(ordinal,row["tree"]) for ordinal,row in enumerate(after.rows)}
    embedded = []
    for row in before.rows:
        ordinal,tree = after_by_coordinates[row["tuple"]]
        assert tree == row["tree"]
        embedded.append(ordinal)
    assert embedded == [0,32,128,160]  # Relative options persist; flattened ranks renumber.
    assert {tree for tree in before.scores} <= {tree for tree in after.scores}
    assert all(tree != whole.six_tree(0) for tree in (carrier,old,incoming))
    assert whole.six_tree(0) in after.scores
    for bits in range(16):
        value = whole.score(whole.six_tree(bits),masks)
        assert value == after.scores[whole.six_tree(bits)]
        assert (value["total"],value["ua"]) == ((13,1) if bits == 0 else (14,2) if bits == 15 else (15,3))
    result = search.run(after,1000,1)
    assert (result["stop"],result["verification"]["total"],result["verification"]["ua"],result["selected_rank"]) == ("exhausted",13,1,51)
    assert len(result["rows"]) == 22 and result["improvements"] == result["witness_attempts"] == 1
    old_result = search.run(before,1000,1)
    assert (old_result["stop"],old_result["verification"]["total"],old_result["rows"]) == ("root_bound",14,[])
    _,_,comb = sources(comb=True)
    narrow = preservation((carrier,old),comb,(3,3))
    broad = preservation((carrier,old),comb,(3,6))
    assert narrow["admissible"] and len(narrow["selection"]["parts"]) == 4
    assert not broad["admissible"] and len(broad["selection"]["parts"]) == 6
    assert broad["missing"] == (whole.members(carrier[0]),)
    family = Family((carrier,old,comb),(3,3))
    assert len(family.rows) == len(family.scores) == 16
    assert family.parts == narrow["selection"]["parts"]
    result = search.run(family,1000,1)
    assert (result["verification"]["total"],result["tree"]) == (13,whole.six_tree(0))
    # Another band gets fresh selection; admission made no all-band promise.
    changed_band = Family((carrier,old,comb),(3,6))
    assert len(changed_band.parts) == 5 and len(changed_band.rows) == 64
    empty = Family((carrier,old,comb),(100,100))
    assert len(empty.parts) == 0 and len(empty.rows) == 1
    assert search.run(empty,0,0)["verification"]["total"] == 14
    return dict(source_totals=[14,15,15],primary_before=2,primary_after=2,
                raw_before=4,raw_after=256,physical_before=2,physical_after=16,
                independently_verified_optimum=13,selected_original_rank=51)


if __name__ == "__main__":
    import json
    print(json.dumps(dict(case="part-bank-add-chart-independent-wholes",**verify_literals()),sort_keys=True))
