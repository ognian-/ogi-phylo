"""Whole original-site oracle for proper tile-prefix joins; authors never run it."""
import rs_part_bank_pair_oracle as literal
import rs_part_bank_pair_select_oracle as selection

BOUND_KEYS = tuple("conditioned_bound_"+name for name in (
    "class_cells", "tiles", "checks", "early_cuts", "skipped_classes", "skipped_tiles", "tail_lower_bound"))

def prediction(declared, observations, width=4):
    full=literal.prediction(declared, observations)
    reference,masks=observations
    classes=[]
    for site,key in enumerate(zip(reference,*masks)):
        for item in classes:
            if item[0]==key:
                item[2]+=1; break
        else:
            classes.append([key,site,1])
    values=tuple(tuple(literal.score(tree,reference[site:site+1],tuple(row[site:site+1] for row in masks))[0]
                       for _,site,_ in classes) for tree in declared["trees"])
    da,db=declared["a"]["derivations"],declared["b"]["derivations"]
    totals=dict(scored=0,covered=0,bounds=0,pruned=0,left=0,right=0,gains=0)
    joins=dict(class_cells=0,tiles=0,checks=0,early_cuts=0,skipped_classes=0,skipped_tiles=0,tail_lower_bound=0)
    local=[]
    for a in range(da):
        upper,selected=full["values"][a*db][0],0
        counts=dict(scored=1,covered=0,bounds=0,pruned=0,left=0,right=0,gains=0)
        for p,row in enumerate(declared["b"]["rows"]):
            if p==0 and row["left_options"]==row["right_options"]==1: continue
            for left in range(row["left_options"]):
                choices=tuple(row["derivation_offset"]+left*row["right_options"]+right for right in range(row["right_options"]))
                bound=0
                for first in range(0,len(classes),width):
                    stop=min(first+width,len(classes)); joins["tiles"]+=1
                    for c in range(first,stop):
                        bound+=min(values[a*db+b][c] for b in choices)*classes[c][2]
                        joins["class_cells"]+=1
                    if stop<len(classes):
                        joins["checks"]+=1
                        if bound>=upper:
                            joins["early_cuts"]+=1; joins["skipped_classes"]+=len(classes)-stop
                            joins["skipped_tiles"]+=(len(classes)-stop+width-1)//width
                            break
                counts["bounds"]+=1;counts["left"]+=1
                if bound>=upper:
                    counts["pruned"]+=1;counts["covered"]+=sum(b!=0 for b in choices);continue
                for b in choices:
                    if b==0:continue
                    counts["scored"]+=1;counts["right"]+=1
                    if full["values"][a*db+b][0]<upper:
                        upper=full["values"][a*db+b][0];selected=b;counts["gains"]+=1
        assert counts["scored"]+counts["covered"]==db
        for key,value in counts.items():totals[key]+=value
        local.append(dict(total=upper,selected_b=selected))
    best,gains=full["values"][0][0],0
    for item in local:
        if item["total"]<best:best=item["total"];gains+=1
    assert joins["class_cells"]+joins["skipped_classes"]==len(classes)*totals["bounds"]
    return dict(full,counts=totals,joins=joins,global_gains=gains,locals=local)

def scientific(self, row, declared, observations, mode, width=4):
    expected = prediction(declared, observations, width)
    da, db = declared["a"]["derivations"], declared["b"]["derivations"]
    a, b = expected["selected_a"], expected["selected_b"]
    ap, al, ar = declared["a"]["coordinates"][a]
    bp, bl, br = declared["b"]["coordinates"][b]
    classes = len(set(zip(observations[0], *observations[1])))
    counts = expected["counts"]
    wanted = dict(status="complete", scope="disjoint_two_anchor_product",
                  domain="retained_contributor_cartesian_product", search="conditioned_bnb_cached_early", topology_mode=mode,
                  total=str(expected["value"][0]), ua=str(expected["value"][1]),
                  verified_total=str(expected["value"][0]), verified_ua=str(expected["value"][1]),
                  identity_total=str(expected["values"][0][0]), identity_ua=str(expected["values"][0][1]),
                  baseline_total=str(expected["values"][0][0]),
                  a_derivations=str(da), b_derivations=str(db), derivations=str(da * db),
                  a_partition_count=str(len(declared["a"]["rows"])), b_partition_count=str(len(declared["b"]["rows"])),
                  selected_derivation=str(expected["selected"]), a_selected_derivation=str(a), b_selected_derivation=str(b),
                  a_selected_partition=str(ap), b_selected_partition=str(bp),
                  a_left_choice=str(al), a_right_choice=str(ar), b_left_choice=str(bl), b_right_choice=str(br),
                  candidates_scored=str(counts["scored"]), identity_verifications="1",
                  incumbents_verified=str(expected["global_gains"]), temporary_restorations=str(counts["gains"]),
                  materialized_nodes=str(19 * (da + counts["gains"])),
                  materialized_clade_members=str(48 * (da + counts["gains"])),
                  classes=str(classes), sites=str(len(observations[0])), logical_leaves="10",
                  verification_nodes="19", verification_classes=str(classes), identity_nodes="19", identity_classes=str(classes),
                  seed_verified="1", verification_completed="1", prepared="1", completed="1", optimal="1", verified="1", published="1",
                  selected_identity=str(int(expected["selected"] == 0)),
                  improved=str(int(expected["value"][0] < expected["values"][0][0])),
                  conditioned_prefixes_started=str(da), conditioned_prefixes_completed=str(da),
                  conditioned_a_materializations=str(da - 1), conditioned_b_rebuilds=str(da - 1),
                  conditioned_working_restorations=str(da - 1),
                  conditioned_b_preparation_seed_verifications="0",
                  conditioned_b_search_identity_verifications=str(da), conditioned_b_final_verifications="0",
                  conditioned_b_selections_completed=str(da), conditioned_b_selections_verified=str(da),
                  conditioned_b_incumbents_verified=str(counts["gains"]),
                  conditioned_bounds=str(counts["bounds"]), conditioned_pruned_prefixes=str(counts["pruned"]),
                  conditioned_covered_derivations=str(counts["covered"]),
                  conditioned_left_branches=str(counts["left"]), conditioned_right_branches=str(counts["right"]),
                  query_current_bytes="0", working_current_bytes="0")
    for prefix, part in (("a_selected_", declared["a"]["rows"][ap]),
                         ("b_selected_", declared["b"]["rows"][bp]), ("b_", declared["b"]["rows"][0])):
        wanted.update({prefix + k: str(part[k]) for k in ("left_leaves", "right_leaves", "left_options", "right_options")})
    for p, part in enumerate(declared["a"]["rows"]):
        wanted.update({f"partition{p}_{k}": str(v) for k, v in part.items()})
    self.assertEqual({k: row[k] for k in wanted}, wanted)
    self.assertEqual(int(row["candidates_scored"]) + int(row["conditioned_covered_derivations"]), da * db)
    self.assertEqual(int(row["work"]), sum(int(row[k]) for k in ("selector_work", "preparation_work", "optimization_work")))
    if da == 1:
        self.assertEqual(row["working_peak_bytes"], "0")
    else:
        self.assertGreater(int(row["working_peak_bytes"]), 0)
    self.assertLessEqual(int(row["working_peak_bytes"]), int(row["working_limit_bytes"]))
    self.assertGreater(int(row["conditioned_b_selector_work"]), 0)
    self.assertGreater(int(row["conditioned_correspondence_work"]), 0)
    for key in ("conditioned_b_preparation_work",):
        if da == 1:
            self.assertEqual(row[key], "0")
        else:
            self.assertGreater(int(row[key]), 0)
    self.assertEqual(row["conditioned_b_preparation_seed_work"], "0")
    self.assertGreater(int(row["conditioned_b_search_identity_work"]), 0)
    self.assertEqual(1 + int(row["conditioned_a_materializations"]), da)
    self.assertGreater(int(row["conditioned_a_verification_work"]), 0)
    self.assertLessEqual(int(row["conditioned_a_verification_work"]), int(row["conditioned_a_work"]))
    self.assertLessEqual(int(row["work"]), int(row["max_work"]))
    return row, expected



def fields(self,row,declared,observations,mode,width=4):
    row,expected=scientific(self,row,declared,observations,mode,width)
    self.assertEqual(row["conditioned_bound_early_cut_requested"],"1")
    self.assertEqual({key:row[key] for key in BOUND_KEYS},
                     {"conditioned_bound_"+k:str(v) for k,v in expected["joins"].items()})
    classes=len(set(zip(observations[0],*observations[1])))
    da=declared["a"]["derivations"]
    self.assertEqual(tuple(row[key] for key in ("identity_work","verification_work","conditioned_b_search_identity_work")),
                     tuple(map(str,(83*classes,83*classes,83*classes*da))))
    right=selection.cache_prediction(declared,observations,expected,width)
    right["right_cache_lookups"]=4*expected["joins"]["class_cells"]
    self.assertEqual({"conditioned_"+key:row["conditioned_"+key] for key in right},
                     {"conditioned_"+key:str(value) for key,value in right.items()})
    roots=[declared["b"]["displays"][part["derivation_offset"]+left*part["right_options"]][0]
           for p,part in enumerate(declared["b"]["rows"])
           if p or part["left_options"]!=1 or part["right_options"]!=1
           for left in range(part["left_options"])]
    unique=set()
    def visit(tree):
        unique.add(tree)
        return 1 if isinstance(tree,str) else 1+sum(visit(child) for child in tree)
    source=sum(visit(tree) for tree in roots)
    count=len(roots)
    left=dict(entries=sum(part["left_options"] for part in declared["b"]["rows"]) if roots else 0,
              rows=count*classes,payload_bytes=32*count*classes,tiles=(classes+width-1)//width if roots else 0,
              node_class_cells=len(unique)*classes,topologies_prepared=count,entries_prepared=count,
              hits=da*count-1 if roots else 0,lookups=4*expected["joins"]["class_cells"],
              dag_source_nodes=source,dag_unique_nodes=len(unique),
              dag_unique_edges=sum(len(node) for node in unique if not isinstance(node,str)),dag_batches_prepared=int(bool(roots)))
    self.assertEqual({"conditioned_left_cache_"+key:row["conditioned_left_cache_"+key] for key in left},
                     {"conditioned_left_cache_"+key:str(value) for key,value in left.items()})
    if roots:
        self.assertGreater(int(row["conditioned_left_cache_charge_bytes"]),left["payload_bytes"])
        self.assertGreater(int(row["conditioned_left_cache_binding_work"]),0)
        self.assertGreater(int(row["conditioned_left_cache_dag_compile_work"]),0)
        self.assertLessEqual(int(row["conditioned_left_cache_work"]),int(row["conditioned_b_search_work"]))
    self.assertEqual(row["conditioned_b_preparation_seed_work"],"0")
    self.assertEqual(row["conditioned_b_final_verifications"],"0")
    return expected

def admitted(self,actual,path,pool,observations,mode="partitioned"):
    self.success(actual)
    declared=literal.domain(pool,literal.ANCHOR_A,literal.ANCHOR_B,mode)
    row=self.row(actual,"rs_part_bank_bnb_cached_early winner ")
    expected=fields(self,row,declared,observations,mode)
    cp=self.row(actual,"rs_checkpoint winner ")
    self.assertEqual(tuple(cp[key] for key in ("completed","verified","published")),("1",)*3)
    reference,identity,masks,topology=literal.old.wire_checkpoint(path)
    self.assertEqual((reference,identity),(observations[0].encode(),b"synthetic-rs-stage1"))
    self.assertEqual(masks,{literal.old.named(chr(97+i)):values for i,values in enumerate(observations[1])})
    self.assertEqual(topology,literal.old.named(expected["tree"]))
    self.assertEqual(int(cp["encoded_bytes"]),path.stat().st_size)
    self.assertEqual(list(path.parent.glob("*.tmp.*")),[])
    path.unlink()
