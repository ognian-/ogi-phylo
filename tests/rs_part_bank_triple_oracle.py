"""Raw literal three-clade product; ROOT tests alone execute full-site scoring."""
import rs_part_bank_pair_oracle as pair
import rs_part_bank_secondary_donors_oracle as resident

old=pair.old
ANCHORS=(frozenset("abcd"),frozenset("efgh"),frozenset("ijkl"))
SELECTORS=tuple(f'clade("{old.named(sorted(part)[0]).decode()}",{len(part)})' for part in ANCHORS)

def triplet(names,choice):
    a,b,c=names
    return ((a,b),c) if choice==0 else (a,(b,c)) if choice==1 else ((b,c),a)

def display(a=0,b=0,c=0,*,donor=False,partitioned=False):
    children=[]
    for side,choice in enumerate((a,b,c)):
        names="abcdefghijkl"[4*side:4*side+4]
        branch=triplet(names[:3],choice)
        root=(names[3],branch) if side==2 else (branch,names[3])
        if partitioned and (bool(a) if side==0 else b==2 if side==1 else bool(c)):
            root=tuple(reversed(root))
        children.append(root)
    A,B,C=children
    return ((A,"m"),(B,(C,"n"))) if donor else ((A,B),(C,("m","n")))

def observations(tie=False):
    reference,rows=pair.observations(tie)
    masks=tuple(rows[:8])+tuple((15,)*len(reference) for _ in range(4))+tuple(rows[8:])
    if tie:return reference,masks
    signal=(15,)*8+(1,2,2,4)+(15,15)
    return reference+"A",tuple(tuple(row)+(signal[leaf],) for leaf,row in enumerate(masks))

def splice(carrier,replacements):
    counts=[0]*3
    def visit(tree):
        members=pair.members(tree)
        for side,anchor in enumerate(ANCHORS):
            if members==anchor:
                counts[side]+=1;return replacements[side]
        return tree if isinstance(tree,str) else tuple(visit(child) for child in tree)
    result=visit(carrier)
    if counts!=[1,1,1] or pair.members(result)!=pair.members(carrier):
        raise AssertionError("three full clades and frozen outside required")
    return result

def domain(pool,mode):
    axes=tuple(pair.family(pool,anchor,mode) for anchor in ANCHORS)
    trees=tuple(splice(pool[0],(a,b,c)) for a in axes[0]["displays"]
                for b in axes[1]["displays"] for c in axes[2]["displays"])
    return dict(axes=axes,trees=trees,derivations=len(trees),sources=tuple(pool))

def prediction(declared,observations):
    values=tuple(pair.score(tree,*observations) for tree in declared["trees"])
    selected=min(range(len(values)),key=lambda i:values[i][0])
    dc=declared["axes"][2]["derivations"];db=declared["axes"][1]["derivations"]
    a,tail=divmod(selected,db*dc);b,c=divmod(tail,dc)
    upper,gains=values[0][0],0
    for total,ua in values[1:]:
        if total<upper:upper=total;gains+=1
    return dict(values=values,selected=selected,choices=(a,b,c),tree=declared["trees"][selected],value=values[selected],gains=gains)

def stage(pool,donor,secondary,mode):
    # Admission inspects A and the requested call-local secondary, not a
    # persisted selector registry and not unselected donor clades.
    axes=(ANCHORS[0],)+(tuple((ANCHORS[secondary],)) if secondary else ())
    changed=any(pair.family((*pool,donor),anchor,mode)["derivations"]>
                pair.family(pool,anchor,mode)["derivations"] for anchor in axes)
    return (*pool,donor) if changed else pool

def fields(test,row,declared,observations,mode):
    expected=prediction(declared,observations);axes=declared["axes"];D=declared["derivations"]
    classes=len(set(zip(observations[0],*observations[1])))
    wanted=dict(status="complete",scope="disjoint_three_anchor_product",domain="retained_contributor_cartesian_product",
        search="exhaustive",topology_mode=mode,total=str(expected["value"][0]),ua=str(expected["value"][1]),
        verified_total=str(expected["value"][0]),verified_ua=str(expected["value"][1]),
        identity_total=str(expected["values"][0][0]),identity_ua=str(expected["values"][0][1]),
        baseline_total=str(expected["values"][0][0]),derivations=str(D),selected_derivation=str(expected["selected"]),
        candidates_scored=str(D),identity_verifications="1",incumbents_verified=str(expected["gains"]),
        temporary_restorations=str(D-1),materialized_nodes=str(27*D),materialized_clade_members=str(71*D),logical_leaves="14",sites=str(len(observations[0])),classes=str(classes),
        identity_nodes="27",identity_classes=str(classes),verification_nodes="27",verification_classes=str(classes),
        selected_identity=str(int(not expected["selected"])),improved=str(int(expected["value"][0]<expected["values"][0][0])),
        prepared="1",completed="1",optimal="1",verified="1",published="1",verification_completed="1",query_current_bytes="0")
    for label,family,choice in zip("abc",axes,expected["choices"]):
        part,left,right=family["coordinates"][choice];geometry=family["rows"][part]
        wanted.update({f"{label}_derivations":str(family["derivations"]),f"{label}_partition_count":str(len(family["rows"])),
            f"{label}_selected_derivation":str(choice),f"{label}_selected_partition":str(part),
            f"{label}_left_choice":str(left),f"{label}_right_choice":str(right)})
        wanted.update({f"{label}_selected_{key}":str(geometry[key]) for key in ("left_leaves","right_leaves","left_options","right_options")})
    test.assertEqual({key:row[key] for key in wanted},wanted)
    test.assertEqual(int(row["work"]),sum(int(row[key]) for key in ("selector_work","preparation_work","optimization_work")))
    test.assertLessEqual(int(row["work"]),int(row["max_work"]))
    test.assertGreater(int(row["identity_work"]),0);test.assertGreater(int(row["verification_work"]),0)
    test.assertEqual((row["b_preparation_seed_verified"],row["c_preparation_seed_verified"]),("1","1"))
    test.assertGreater(int(row["b_preparation_seed_work"]),0);test.assertGreater(int(row["c_preparation_seed_work"]),0)
    test.assertTrue(all(not key.startswith(("conditioned_","left_cache_","right_cache_")) for key in row))
    return expected
