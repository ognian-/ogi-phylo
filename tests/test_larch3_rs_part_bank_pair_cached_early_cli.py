#!/usr/bin/env python3
"""Full eager responses, proper-prefix joins, fresh whole authority and owned output."""
import argparse
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
import test_larch3_rs_part_bank_pair_inside_reuse_cli as previous
import rs_part_bank_pair_cached_early_oracle as early
import rs_part_bank_secondary_donors_oracle as model

literal,old=previous.literal,previous.old
CLI_CALLS=0
CALL_MATRIX={"tail_two_classes_both_modes_storage_tile1_4_full_four_owned_reloads":60,
             "complete_noncut_full_patterns_both_modes_four_reloads":10,
             "equal_TOTAL_distinct_UA_and_zero_upper_tile1_four_reloads":10,
             "nonzero_row_zerozero_and_singleton_sides_four_reloads":15,
             "malformed_selector_and_arity_held":4}
EXPECTED_CLI_CALLS=sum(CALL_MATRIX.values())

def zero_tail():
    reference,masks=literal.observations()
    return reference[:5]+"CG",tuple(tuple(row[:5])+(15,15) for row in masks)

def tied_zero_tail(zero=False):
    reference,masks=literal.observations(True)
    return ("ACG" if zero else reference+"GT"),tuple((15,15,15) if zero else tuple(row)+(15,15) for row in masks)

class CachedEarlyCli(previous.CheckedInsideReuseCli):
    # This suite has its own bounded call matrix; old suites remain separate.
    test_LEFT_variable_fresh_outside_D=None
    test_first_TOTAL_ties=None
    test_nonzero_partition_zerozero=None
    test_multi_partition_LEFT=None
    test_singleton_sides=None
    test_three_ordered_roots_share_exact_FG=None
    test_current_UA_changes_while_TOTAL_ties=None
    width=4

    def invoke(self,script="",flags=()):
        global CLI_CALLS
        CLI_CALLS+=1
        return subprocess.run([str(OPTIONS.larch3),*old.LIMITS,"--max-search-leaves","10",
            "--max-node-site-work",str(old.WORK),"--tile-sites",str(self.width),*flags],
            input=script,text=True,capture_output=True,timeout=45)

    def query_script(self,root,second=literal.ANCHOR_B):
        selector=f'clade("{old.named(sorted(second)[0]).decode()}",{len(second)})'
        outputs={name:root/(name+".pb") for name in ("off","uncached","winner","early")}
        script=f'rs_part_bank_joint(off,bank,{selector});rs_part_bank_bnb(uncached,bank,{selector});'
        script+=f'rs_part_bank_bnb_cached(winner,bank,{selector});rs_part_bank_bnb_cached_early(early,bank,{selector});'
        script+='rs_part_bank_stats(bank);objects;rs_part_bank_retire(bank);objects;'
        for name,path in outputs.items():script+=f'rs_score({name});rs_checkpoint({name},"{path}");rs_drop({name});'
        return script+"objects;",outputs

    def query_fields(self,actual,pool,observations,mode,second=literal.ANCHOR_B):
        # Complete controls keep their own declared domain/full-tree oracle.
        declared=model.domain(pool,mode,second)
        expected=early.prediction(declared,observations,self.width)
        complete=self.row(actual,"rs_part_bank_bnb_cached winner ")
        row=self.row(actual,"rs_part_bank_bnb_cached_early early ")
        early.fields(self,row,declared,observations,mode,self.width)
        wanted=tuple(map(str,(*expected["value"],expected["selected"])))
        for prefix in ("rs_part_bank_joint off ","rs_part_bank_bnb uncached ","rs_part_bank_bnb_cached winner "):
            control=self.row(actual,prefix)
            self.assertEqual(tuple(control[k] for k in ("total","ua","selected_derivation")),wanted)
            self.assertTrue(all(key not in control for key in (*early.BOUND_KEYS,"conditioned_bound_early_cut_requested")))
        for key in ("conditioned_left_cache_rows","conditioned_left_cache_entries_prepared",
                    "conditioned_left_cache_node_class_cells","conditioned_left_cache_tiles",
                    "conditioned_left_cache_dag_batches_prepared","conditioned_right_cache_response_updates",
                    "conditioned_b_search_identity_verifications","identity_work","verification_work"):
            self.assertEqual(row[key],complete[key])
        self.last_early=row
        return declared,expected,row

    def test_proper_prefix_tail(self):
        trees=(literal.display(),literal.display(0,1,donor=True),literal.display(1,0,donor=True))
        for mode in ("strict","partitioned"):
            for storage in ("chain","cdra"):
                for width in (1,4,6):
                    self.width=width
                    with tempfile.TemporaryDirectory(prefix="ogi-early-tail-") as tmp:
                        _,expected,row=self.scenario(Path(tmp),trees,(("pair",1),("legacy",2)),zero_tail(),mode,storage,
                            ((16,1),(16,1),(16,1),(13,1)))
                        self.assertEqual((expected["selected"],expected["value"]),(3,(13,1)))
                        self.assertEqual(int(row["conditioned_bound_early_cuts"]),0 if width==6 else 3)
                        self.assertEqual(int(row["conditioned_bound_skipped_classes"]),{1:9,4:6,6:0}[width])

    def test_no_prefix_cut_full_patterns(self):
        self.width=4
        for mode in ("strict","partitioned"):
            with tempfile.TemporaryDirectory(prefix="ogi-early-noncut-") as tmp:
                self.scenario(Path(tmp),(literal.display(),literal.display(1,1,donor=True)),(("pair",1),),
                    literal.observations(),mode,"cdra",((18,2),(18,2),(18,2),(15,2)))
                self.assertEqual(self.last_early["conditioned_bound_early_cuts"],"0")
                self.assertGreater(int(self.last_early["conditioned_bound_checks"]),0)

    def test_equality_and_zero_upper(self):
        self.width=1
        for zero in (False,True):
            with tempfile.TemporaryDirectory(prefix="ogi-early-equality-") as tmp:
                values=((0,0),)*4 if zero else ((2,1),(2,1),(2,0),(2,0))
                _,expected,row=self.scenario(Path(tmp),(literal.display(),literal.display(1,1,donor=True)),(("pair",1),),
                    tied_zero_tail(zero),"strict","chain",values)
                self.assertEqual(expected["selected"],0)
                self.assertEqual(tuple(row[k] for k in ("conditioned_bound_early_cuts","conditioned_bound_class_cells",
                    "conditioned_bound_skipped_classes")),("4","4","8"))

    def test_nonzero_row_and_singletons(self):
        self.width=4
        cases=((literal.display(),literal.display(1,1,donor=True,partitioned=True)),
               (literal.display(1,0),literal.display(1,1,donor=True)),(literal.display(),))
        for index,trees in enumerate(cases):
            values=(((18,2),(18,2),(18,2),(15,2)),((18,2),(15,2)),((18,2),))[index]
            with tempfile.TemporaryDirectory(prefix="ogi-early-row-") as tmp:
                declared,_,row=self.scenario(Path(tmp),trees,(("pair",1),) if len(trees)>1 else (),
                    literal.observations(),"partitioned","cdra",values)
                if index==0:self.assertEqual(len(declared["b"]["rows"]),2)
                if index==2:self.assertEqual(tuple(row[k] for k in early.BOUND_KEYS),("0",)*7)

    def test_malformed_policy_frontier(self):
        self.width=4
        with tempfile.TemporaryDirectory(prefix="ogi-early-invalid-") as tmp:
            root=Path(tmp);paths=self.inputs(root,literal.observations(),(literal.display(),))
            commands=('rs_part_bank_bnb_cached_early(x,bank,4)',
                f'rs_part_bank_bnb_cached_early(x,bank,{literal.SELECTOR_B},4)',
                f'rs_part_bank_bnb_cached_early(x,bank,{literal.SELECTOR_A})',
                'rs_part_bank_bnb_cached_early(x,bank,clade("absent",4))')
            for command in commands:
                actual=self.invoke(self.begin(paths[0],"strict")+command+';')
                self.assertEqual(actual.returncode,1)
                self.assertEqual(self.rows(actual,"rs_part_bank_bnb_cached_early x "),[])
                self.assertEqual(list(root.glob("*.tmp.*")),[])

def main():
    global OPTIONS
    parser=argparse.ArgumentParser();parser.add_argument("--larch3",type=Path,required=True)
    OPTIONS,arguments=parser.parse_known_args()
    if not OPTIONS.larch3.is_file():parser.error("--larch3 must identify an existing executable")
    try:
        result=unittest.main(argv=[sys.argv[0],*arguments],exit=False).result
        if CLI_CALLS!=EXPECTED_CLI_CALLS:raise AssertionError(f"actual CLI calls {CLI_CALLS} != reviewed plan {EXPECTED_CLI_CALLS}")
        return 0 if result.wasSuccessful() else 1
    finally:
        print(json.dumps(dict(case="part-bank-pair-cached-early-cli",cli_invocations=CLI_CALLS,
            expected_cli_invocations=EXPECTED_CLI_CALLS,call_matrix=CALL_MATRIX),sort_keys=True),flush=True)
if __name__=="__main__":sys.exit(main())
