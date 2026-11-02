"""Fixed-carrier sampled accumulation from independent literal structures.

Inert on import. ROOT alone executes bounded structural seed searches. Seeds
are selected only for locus/order/admissibility/duplication coverage, NEVER for
scores, winners or gains. No mutable producer/helper/response is oracle input.
"""
import struct

import rs_sampled_round_oracle as sampled
import rs_chart_optimize_oracle as search

fixed,whole = sampled.fixed,search.whole
MAX64 = (1 << 64)-1


def fixture(kind="single"):
    if kind == "single":
        a,b,c,d,e,f,g,h = ("acc-single-"+letter for letter in "abcdefgh")
        tree = (a,b),(((c,d),e),((f,g),h))
        masks = {leaf:(1,1,1) for leaf in fixed.members(tree)}
        for leaf in (c,e):
            masks[leaf] = (2,2,masks[leaf][2])
        for leaf in (f,g):
            masks[leaf] = (*masks[leaf][:2],2)
        return dict(kind=kind,tree=tree,masks=masks,primary=frozenset((a,b)),anchor=a,primary_size=2,band=(6,6))
    if kind == "two":
        tree = whole.six_tree(0)
        return dict(kind=kind,tree=tree,masks=whole.six_masks(),
                    primary=frozenset(whole.six_name(i) for i in range(3)),anchor=whole.six_name(0),primary_size=3,band=(6,6))
    assert kind == "reject"
    leaves = [f"acc-reject-{index:02d}" for index in range(16)]
    def triple(start):
        return (leaves[start],leaves[start+1]),leaves[start+2]
    six_a,six_b = (triple(2),triple(5)),(triple(10),triple(13))
    tree = (leaves[0],leaves[1]),((six_a,(leaves[8],leaves[9])),six_b)
    return dict(kind=kind,tree=tree,masks={leaf:(1,1,1) for leaf in leaves},
                primary=frozenset(leaves[:2]),anchor=leaves[0],primary_size=2,band=(6,14),
                large_locus=fixed.members(tree[1]),first_six=fixed.members(six_a))


def primary(contributors,anchor):
    return whole.local_language(tuple(contributors),anchor)


def materialize(carrier,anchor,state,preferred):
    records,root = fixed.records(carrier)
    chosen = next(index for index,row in enumerate(records)
                  if row[0] is None and fixed.record_members(records,index) == anchor)
    children = records[chosen][1:3]
    options = tuple(fixed.legal_pairs(records,child) for child in children)
    slot = preferred if options[preferred] else 1-preferred
    if not options[slot]:
        return dict(no_eligible=True,initial_rng_state=state,final_rng_state=state,rng_draws=0)
    after,ordinal,draws = fixed.sample(state,len(options[slot]))
    cut,target = options[slot][ordinal]
    tree = fixed.changed(records,root,(cut,target))
    assert fixed.members(tree) == fixed.members(carrier)
    marker = "<literal-unmodified-outside>"
    assert fixed.replace(tree,anchor,marker) == fixed.replace(carrier,anchor,marker)
    assert tuple(map(fixed.members,fixed.find(tree,anchor))) == tuple(map(fixed.members,fixed.find(carrier,anchor)))
    return dict(no_eligible=False,slot=slot,ordinal=ordinal,cut=cut,target=target,tree=tree,
                initial_rng_state=state,final_rng_state=after,rng_draws=draws)


def model(data,seed,loci,draws,mode="partitioned",contributors=None,source_cap=64,band=None):
    """Logical completed stages/rollback, not native work/allocator microsteps."""
    assert 0 <= seed <= MAX64 and 0 <= loci <= MAX64 and 1 <= draws <= 64
    band = data["band"] if band is None else band
    assert 0 < band[0] <= band[1]
    active = tuple(contributors) if contributors is not None else (data["tree"],)
    current = list(active)
    records,_ = fixed.records(data["tree"])
    ids = {fixed.record_members(records,index):index for index,row in enumerate(records) if row[0] is None}
    original_primary = fixed.find(data["tree"],data["primary"])
    primary_key = tuple(map(fixed.members,original_primary))
    initial_primary = len(primary(active,data["primary"]))
    state,raw = seed,0
    locus_rows,proposals = [],[]
    staged = changed = completed_proposals = completed_loci = 0
    stop,failure = "locus_limit",None
    for outer in range(loci):
        selection = sampled.select(data["tree"],state,*band)
        initial = state
        state = selection["final_rng_state"]
        raw += selection["rng_draws"]
        row = dict(ordinal=outer,eligible_loci=len(selection["eligible"]),selected_ordinal=selection["ordinal"],
                   initial_rng_state=initial,final_rng_state=state,rng_draws=selection["rng_draws"],
                   first_proposal=len(proposals),proposals_attempted=0,proposals_completed=0,
                   attempted=True,completed=False,selected=selection["selected"] is not None,
                   no_eligible=selection["selected"] is None,cancelled=False)
        locus_rows.append(row)
        if selection["selected"] is None:
            row.update(cut=MAX64,part_leaves=0,child0_leaves=0,child1_leaves=0,completed=True)
            completed_loci += 1
            stop = "no_eligible"
            break
        locus = selection["selected"]
        row.update(cut=locus["cut"],part_leaves=locus["part_leaves"],
                   child0_leaves=locus["child_leaves"][0],child1_leaves=locus["child_leaves"][1])
        for draw in range(draws):
            generated = materialize(data["tree"],locus["members"],state,draw%2)
            item = dict(locus=outer,draw=draw,attempted=True,materialized=False,inspection_completed=False,
                        observations_compatible=False,admissible=False,rejected=False,whole_duplicate=False,staged=False,
                        primary_changed=False,no_eligible=generated["no_eligible"],completed=False,cancelled=False,
                        common_ports=0,preserved_ports=0,missing_cut=MAX64,**{key:generated[key] for key in
                        ("initial_rng_state","final_rng_state","rng_draws")})
            proposals.append(item)
            row["proposals_attempted"] += 1
            state = generated["final_rng_state"]
            raw += generated["rng_draws"]
            row["rng_draws"] += generated["rng_draws"]
            row["final_rng_state"] = state
            if generated["no_eligible"]:
                item.update(slot=MAX64,ordinal=MAX64,cut=MAX64,target=MAX64,completed=True)
            else:
                item.update({key:generated[key] for key in ("slot","ordinal","cut","target","tree")})
                item.update(materialized=True,inspection_completed=True,observations_compatible=True)
                selected = whole.selection(data["tree"],tuple(current),*band)["parts"]
                item["common_ports"] = len(selected)
                for wanted in selected:
                    if fixed.find(item["tree"],wanted) is None:
                        item["missing_cut"] = ids[wanted]
                        item["rejected"] = True
                        break
                    item["preserved_ports"] += 1
                if item["rejected"]:
                    item["completed"] = True
                else:
                    item["admissible"] = True
                    if item["tree"] in current:
                        item.update(whole_duplicate=True,completed=True)
                    elif len(current)-1 >= source_cap:
                        failure,stop = "resource_limit","resource_limit"
                    else:
                        anchor = fixed.find(item["tree"],data["primary"])
                        if anchor is None or (mode == "strict" and tuple(map(fixed.members,anchor)) != primary_key):
                            failure,stop = "primary_unsupported","invalid"
                        else:
                            old_count = len(primary(current,data["primary"]))
                            current.append(item["tree"])
                            item.update(staged=True,completed=True,
                                        primary_changed=len(primary(current,data["primary"])) > old_count)
                            staged += 1
                            changed += int(item["primary_changed"])
            if not item["completed"]:
                break
            completed_proposals += 1
            row["proposals_completed"] += 1
        if failure is not None:
            break
        row["completed"] = True
        completed_loci += 1
    complete = failure is None
    result_sources = tuple(current) if complete else active
    return dict(seed=seed,max_loci=loci,draws=draws,band=band,mode=mode,before=active,after=result_sources,
                initial_primary=initial_primary,final_primary=len(primary(result_sources,data["primary"])),
                loci=locus_rows,proposals=proposals,loci_completed=completed_loci,proposals_completed=completed_proposals,
                materialized=sum(item["materialized"] for item in proposals),admissible=sum(item["admissible"] for item in proposals),
                rejected=sum(item["rejected"] for item in proposals),duplicates=sum(item["whole_duplicate"] for item in proposals),
                sources_staged=staged,primary_changes=changed,sources_published=len(result_sources)-len(active),
                completed=complete,stop=stop,failure=failure,attempted_rng_state=state,next_rng_state=state if complete else 0,
                rng_draws=raw,published=complete and tuple(current) != active)


def structural_cases():
    """Finite ROOT-time searches; not a score/win-driven fixture selector."""
    single,two,reject = fixture(),fixture("two"),fixture("reject")
    found = {}
    for seed in range(4096):
        if "single" not in found:
            result = model(single,seed,2,1)
            if result["sources_staged"] == 2:
                found["single"] = seed
        if "two" not in found:
            result = model(two,seed,2,1)
            if (len(result["loci"]) == 2 and result["loci"][0]["cut"] != result["loci"][1]["cut"]
                    and result["proposals"][0]["tree"] != result["proposals"][1]["tree"]
                    and not result["proposals"][0]["primary_changed"] and result["proposals"][1]["primary_changed"]
                    and result["sources_staged"] == 2):
                found["two"] = seed
        if "reject" not in found:
            result = model(reject,seed,1,2)
            if (len(result["proposals"]) == 2 and result["loci"][0]["part_leaves"] == 14
                    and result["proposals"][0]["rejected"] and result["proposals"][1]["staged"]):
                found["reject"] = seed
        if len(found) == 3:
            return found
    raise AssertionError("bounded structure-only seed search failed")


class Family(search.Words):
    def __init__(self,data,contributors):
        self.sources = tuple(contributors)
        self.carrier,self.donor = self.sources[0],self.sources[-1]
        self.masks,self.reference,self.band,self.anchor = data["masks"],b"AAA",data["band"],data["anchor"]
        self.selection = whole.selection(self.carrier,self.sources,*self.band)
        self.parts = self.selection["parts"]
        language = whole.language(self.carrier,self.sources[1:],self.parts)
        self.alternatives,self.rows = language["alternatives"],language["rows"]
        self.radices = tuple(len(row) for row in self.alternatives)
        self.classes,self.scores = whole.classes(self.masks),{}
        for row in self.rows:
            if row["tree"] not in self.scores:
                self.scores[row["tree"]] = whole.score(row["tree"],self.masks)
        self.identity = whole.score(self.carrier,self.masks)
        self.initial_lower = self.bound(())["lower_bound"]


def verify_bank(data_bytes,data,contributors,mode):
    """Held format1/2 schema with ALL actual ordered whole frames."""
    at = 0
    def raw(size):
        nonlocal at
        assert 0 <= size <= len(data_bytes)-at
        value = data_bytes[at:at+size]
        at += size
        return value
    def word():
        return struct.unpack("<Q",raw(8))[0]
    assert raw(8) == b"L3PBANK\0"
    header = tuple(word() for _ in range(17))
    assert header[:4] == ((2 if mode == "partitioned" else 1),1,len(contributors),len(contributors)-1)
    if mode == "partitioned":
        kind,count,total = word(),word(),word()
        rows = tuple(tuple(word() for _ in range(6)) for _ in range(count))
        choices = primary(contributors,data["primary"])
        expected,offset = [],0
        for partition in range(1+max(choice["coordinates"][0] for choice in choices)):
            local = [choice for choice in choices if choice["coordinates"][0] == partition]
            left = 1+max(choice["coordinates"][1] for choice in local)
            right = 1+max(choice["coordinates"][2] for choice in local)
            expected.append((len(fixed.members(local[0]["tree"][0])),len(fixed.members(local[0]["tree"][1])),left,right,offset,left*right))
            offset += left*right
        assert kind == 1 and total == len(choices) == offset and rows == tuple(expected)
    else:
        assert header[13]*header[14] == len(primary(contributors,data["primary"]))
    members = []
    for _ in range(3):
        members.append(tuple(raw(word()).decode() for _ in range(word())))
    anchor = fixed.find(data["tree"],data["primary"])
    assert tuple(members) == tuple(tuple(sorted(part)) for part in (data["primary"],*map(fixed.members,anchor)))
    for ordinal,tree in enumerate(contributors):
        observed,normalization,objective,size = word(),word(),word(),word()
        assert (observed,normalization,objective) == (ordinal,1 if ordinal == 0 else 2,1)
        assert whole.wire.decode(raw(size)) == (tree,data["masks"])
    assert raw(8) == b"L3PBEND\0" and at == len(data_bytes)
    seed = whole.score(data["tree"],data["masks"])
    assert header[10:13] == (len(data["masks"]),3,len(whole.classes(data["masks"])))
    assert header[15:] == (seed["total"],seed["ua"])
    return header


def verify_literals():
    cases = structural_cases()  # Freeze structural choices BEFORE any scores.
    single,two,reject = fixture(),fixture("two"),fixture("reject")
    joint = model(single,cases["single"],2,1)
    assert joint["sources_staged"] == 2 and joint["primary_changes"] == 0
    assert all(row["eligible_loci"] == 1 for row in joint["loci"])
    first = model(single,cases["single"],1,1)
    second = model(single,first["next_rng_state"],1,1,contributors=first["after"])
    assert second["after"] == joint["after"] and second["next_rng_state"] == joint["next_rng_state"]
    duplicate = model(single,cases["single"],2,1,contributors=joint["after"],source_cap=2)
    assert duplicate["completed"] and duplicate["duplicates"] == 2 and not duplicate["published"]
    multi = model(two,cases["two"],2,1)
    assert multi["sources_staged"] == 2 and multi["primary_changes"] == 1
    strict = model(two,cases["two"],2,1,mode="strict")
    assert not strict["completed"] and strict["sources_staged"] == 1 and strict["sources_published"] == 0
    assert strict["materialized"] == strict["admissible"] == 2 and strict["after"] == strict["before"]
    assert strict["proposals_completed"] == strict["loci_completed"] == 1
    cap = model(two,cases["two"],2,1,source_cap=1)
    assert cap["failure"] == "resource_limit" and cap["sources_staged"] == 1 and cap["after"] == cap["before"]
    structural = model(reject,cases["reject"],1,2)
    assert structural["rejected"] == structural["sources_staged"] == 1 and structural["completed"]
    for data,result in ((single,joint),(two,multi),(reject,structural)):
        before = Family(data,result["before"])
        after = Family(data,result["after"])
        assert before.parts == after.parts and set(before.scores) <= set(after.scores)
        old = {row["tuple"]:row["tree"] for row in before.rows}
        new = {row["tuple"]:row["tree"] for row in after.rows}
        assert all(new[key] == tree for key,tree in old.items())
        # Scoring occurs only after all seed predicates are frozen.
        assert search.run(after,10000,64)["completed"]
    rejection = model(single,sampled.REJECTION_SEED,1,1)
    assert rejection["rng_draws"] >= 2 and rejection["loci"][0]["eligible_loci"] == 1
    assert model(single,123,0,1)["next_rng_state"] == 123
    empty = model(single,123,3,1,band=(100,100))
    assert empty["stop"] == "no_eligible" and empty["loci_completed"] == 1 and empty["rng_draws"] == 0
    return dict(structural_seeds=cases,structural_seed_predicate="locus/order/admissibility/duplicate only; no score or gain",
                singleton_new_sources=2,two_distinct_loci=True,strict_poststage_rollback=True,normal_reject_then_admit=True)


if __name__ == "__main__":
    import json
    print(json.dumps(dict(case="part-bank-accumulate-independent-stream",**verify_literals()),sort_keys=True))
