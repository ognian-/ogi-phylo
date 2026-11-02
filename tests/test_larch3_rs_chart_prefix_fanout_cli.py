#!/usr/bin/env python3
"""All-sibling split proofs, partial rows and one owned GLOBAL point."""
import argparse
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

import rs_chart_prefix_fanout_oracle as literal

MIB = 1 << 20
LIMITS = ("--memory-bytes",str(64*MIB),"--aggregate-bytes",str(512*MIB),
          "--controller-bytes",str(32*MIB),"--score-bytes",str(16*MIB),
          "--output-bytes",str(16*MIB),"--merge-bytes",str(32*MIB),
          "--seed-bytes",str(16*MIB),"--working-bytes",str(16*MIB),
          "--max-node-site-work","1000000000","--tile-sites","3")
CALL_MATRIX = {"coupling_orders_and_fresh_reload":4,"nested_aliases_and_partial_rows":1,
               "tiny_depth_terminal_reductions":1,"overflow_child_ranks":1,
               "malformed_arity_expressions_bands":5,"invalid_parent_K_and_rank":3,
               "namespace_and_foreign_observations":3,"output_and_work_caps":2}
EXPECTED_CLI_CALLS = sum(CALL_MATRIX.values())
CLI_CALLS = 0
CENSORS = []


def invoke(program,flags=()):
    global CLI_CALLS
    CLI_CALLS += 1
    print(f"chart_fanout_cli_attempt={CLI_CALLS}",flush=True)
    return subprocess.run([str(OPTIONS.larch3),*LIMITS,*flags],input=program,text=True,
                          capture_output=True,timeout=90)


def load(path,name):
    return f'load(raw,"{path}");rs_fold_input({name},raw);drop(raw);'


def files(root,kind):
    carrier,donor,masks,_,anchor = literal.prefix.inputs(kind)
    paths = root/f"{kind}-carrier.pb",root/f"{kind}-donor.pb"
    for path,tree in zip(paths,(carrier,donor)):
        path.write_bytes(literal.whole.wire.encode(tree,masks))
    return paths,anchor


def setup(paths,anchor,swapped=False,keep_sources=False):
    carrier,donor = paths[::-1] if swapped else paths
    program = load(carrier,"carrier")+load(donor,"donor")
    program += f'rs_part_bank_begin(bank,carrier,clade("{anchor}",3),partitioned);'
    program += 'rs_part_bank_add(bank,donor);rs_part_bank_add(bank,donor);'
    if not keep_sources:
        program += 'rs_drop(carrier);rs_drop(donor);'
    return program


class FanoutCli(unittest.TestCase):
    @staticmethod
    def rows(actual,tag,name=None):
        start = tag+" "+(name+" " if name is not None else "")
        result = []
        for line in actual.stdout.splitlines():
            if line.startswith(start):
                pairs = [word.split("=",1) for word in line.split() if "=" in word]
                if len(pairs) != len({key for key,_ in pairs}):
                    raise AssertionError("duplicate output key: "+line)
                result.append(dict(pairs))
        return result

    def one(self,actual,tag,name=None):
        rows = self.rows(actual,tag,name)
        self.assertEqual(len(rows),1,actual.stdout+actual.stderr)
        return rows[0]

    def empty(self,actual):
        self.assertEqual((actual.returncode,actual.stderr),(0,""),actual.stdout)
        row = self.rows(actual,"objects")[-1]
        for key in ("graphs","folds","has_part_bank","private_owned_bytes","private_reserved_bytes"):
            self.assertEqual(row[key],"0",(key,row))

    def scores(self,actual,wanted):
        self.assertEqual([(row["total"],row["ua"]) for row in self.rows(actual,"rs_score")],
                         [(str(total),str(ua)) for total,ua in wanted])

    def fanout(self,actual,name,domain,count,rank,maximum):
        truth = literal.fanout(domain,count,rank,maximum)
        parent = truth["parent"]
        rows = self.rows(actual,"rs_chart_fanout_child",name)
        row = self.one(actual,"rs_chart_prefix_fanout",name)
        classes = len(domain.classes)
        expected = dict(status="complete" if truth["completed"] else "incomplete",
                        outcome="complete" if truth["completed"] else "retained_incomplete",stop=truth["stop"],
                        scope="laminar_common_closed_chart",parent_scope="assigned_prefix",split_scope="all_immediate_raw_children",
                        returned_scope="global_identity",children_order="partition_left_right",
                        selection="all_current_common_proper_left_to_right",derivation_count="raw_source_option_product",
                        min_leaves=str(domain.band[0]),max_leaves=str(domain.band[1]),parent_count=str(count),parent_ordinal=str(rank),
                        parent_ordinal_available="1",ranked="1",parent_validated="1",parent_complete_assignment=str(int(truth["terminal"])),
                        parent_lower_bound=str(parent["lower_bound"]),parent_lower_bound_available="1",parent_refuted=str(int(parent["refuted"])),
                        returned_parent_witness=str(int(parent["returned_prefix_witness"])),parent_reused_initial_bound=str(int(count == 0)),
                        parent_completed="1",parent_suffix_count_available=str(int(parent["suffix_available"])),
                        max_children=str(maximum),children=str(truth["children"]),terminal=str(int(truth["terminal"])),
                        child_transactions=str(len(rows)),dp_attempts=str(len(rows)),children_completed=str(len(rows)),
                        children_refuted=str(sum(child["refuted"] for child in truth["rows"])),
                        split_lower_bound_available=str(int(truth["split_available"])),split_refuted=str(int(truth["split_refuted"])),
                        completed=str(int(truth["completed"])),global_upper_bound=str(domain.identity["total"]),global_ua=str(domain.identity["ua"]),
                        global_witness_verified="1",total=str(domain.identity["total"]),ua=str(domain.identity["ua"]),returned_verified="1",
                        initial_lower_bound=str(domain.initial_lower),initial_lower_bound_available="1",initial_upper_bound=str(domain.identity["total"]),
                        initial_fixed_total=str(domain.identity["total"]),initial_completed="1",initial_requested_identity="1",initial_requested_complete="1",
                        initial_returned_identity="1",initial_witness_verified="1",seed_total=str(domain.identity["total"]),seed_ua=str(domain.identity["ua"]),
                        seed_verified="1",selected_fresh_total="0",selected_fresh_ua="0",selected_fresh_verified="0",initial_selected_work="0",
                        parts=str(len(domain.parts)),common_ports=str(len(domain.parts)),classes=str(classes),sites="3",logical_leaves=str(len(domain.masks)),
                        selected_by_band="1",selection_completed="1",covered_leaves=str(domain.selection["covered"]),outside_leaves=str(domain.selection["outside"]),
                        max_depth=str(max(domain.selection["depths"],default=0)),unique_whole_count_available="0",domain_complete="1",
                        retained="1",published="1",bank_donors="1",initial_envelope_classes_completed=str(classes),initial_fixed_classes_completed=str(classes),
                        parent_classes_completed="0" if count == 0 else str(classes),child_trace_rows=str(len(rows)),
                        initial_trace_completed="1",parent_trace_completed="1",trace_completed=str(int(truth["completed"])))
        for key,value in expected.items():
            self.assertEqual(row[key],value,(key,row))
        self.assertEqual(len(rows),len(truth["rows"]))
        self.assertEqual(row["before_version"],row["after_version"])
        self.assertEqual(row["initial_equal_bounds"],str(int(domain.initial_lower == domain.identity["total"])))
        if parent["suffix_available"]:
            self.assertEqual(row["parent_suffix_derivations"],str(parent["suffix"]))
        if not truth["terminal"]:
            self.assertEqual(row["next_port"],str(count))
            self.assertEqual(row["children_count_available"],"1")
        if truth["split_available"]:
            self.assertEqual(row["split_lower_bound"],str(truth["split_lower_bound"]))
        raw = literal.prefix.multiplicity(domain.radices)
        self.assertEqual(row["count_available"],str(int(raw <= literal.MAX64)))
        if raw <= literal.MAX64:
            self.assertEqual(row["derivations"],str(raw))
        for inappropriate in ("gap","interval_available","upper_bound","branch_upper_bound","branch_ua","winner","adopted"):
            self.assertNotIn(inappropriate,row)
        parts = self.rows(actual,"rs_chart_fanout_part",name)
        hierarchy = self.rows(actual,"rs_chart_fanout_hierarchy",name)
        assignments = self.rows(actual,"rs_chart_fanout_assignment",name)
        self.assertEqual([int(part["part_leaves"]) for part in parts],[len(part) for part in domain.parts])
        self.assertEqual([int(part["parent"]) for part in hierarchy],domain.selection["parents"])
        self.assertEqual([int(part["depth"]) for part in hierarchy],domain.selection["depths"])
        self.assertEqual(len(assignments),count)
        for index,(assignment,coordinates) in enumerate(zip(assignments,parent["coordinates"])):
            self.assertEqual((assignment["index"],assignment["carrier_cut"]),(str(index),parts[index]["carrier_cut"]))
            self.assertEqual(tuple(int(assignment[key]) for key in ("partition","left","right")),coordinates)
        for part in parts:
            for key in ("requested_partition","requested_left","requested_right","returned_partition","returned_left","returned_right"):
                self.assertEqual(part[key],"0")
        for observed,wanted in zip(rows,truth["rows"]):
            self.assertEqual(observed["scope"],"immediate_raw_child")
            self.assertEqual(observed["ordinal"],str(wanted["ordinal"]))
            self.assertEqual(tuple(int(observed[key]) for key in ("partition","left","right")),wanted["coordinates"])
            self.assertEqual(observed["prefix_ordinal_available"],str(int(wanted["rank_available"])))
            if wanted["rank_available"]:
                self.assertEqual(observed["prefix_ordinal"],str(wanted["rank"]))
            for key,value in dict(lower_bound=str(wanted["lower_bound"]),lower_bound_available="1",refuted=str(int(wanted["refuted"])),
                                  returned_prefix_witness=str(int(wanted["returned_prefix_witness"])),dp_started="1",completed="1",cancelled="0",
                                  classes_completed=str(classes)).items():
                self.assertEqual(observed[key],value,(key,observed))
            self.assertEqual(int(observed["work"]),int(observed["restore_work"])+int(observed["bound_work"]))
            for key in ("bound_work","tiles","node_class_cells"):
                self.assertGreater(int(observed[key]),0,(key,observed))
        for total,child in (("child_work","work"),("child_restore_work","restore_work"),("child_bound_work","bound_work"),
                            ("child_tiles","tiles"),("child_classes_completed","classes_completed"),("child_node_class_cells","node_class_cells")):
            self.assertEqual(int(row[total]),sum(int(item[child]) for item in rows),(total,row))
        self.assertEqual(int(row["child_work"]),int(row["child_restore_work"])+int(row["child_bound_work"]))
        self.assertEqual(int(row["work"]),int(row["kernel_work"])+int(row["control_work"]))
        self.assertEqual(int(row["kernel_work"]),sum(int(row[key]) for key in ("parent_work","fanout_setup_work","fanout_control_work","child_work")))
        self.assertEqual(int(row["parent_work"]),sum(int(row[key]) for key in ("initial_work","parent_setup_work","parent_prefix_work","parent_control_work")))
        self.assertEqual(int(row["initial_work"]),int(row["initial_selection_work"])+int(row["initial_bounds_work"]))
        self.assertEqual(int(row["initial_bounds_work"]),sum(int(row[key]) for key in
                         ("initial_binding_work","initial_compile_work","initial_seed_work","initial_envelope_work","initial_fixed_work","initial_selected_work","initial_control_work")))
        self.assertLessEqual(int(row["verification_work_subset"]),int(row["initial_seed_work"])+int(row["initial_selected_work"]))
        self.assertEqual(int(row["source_copy_bytes"]),int(row["parent_source_copy_bytes_subset"])+int(row["fanout_extra_copy_bytes_subset"]))
        self.assertEqual(int(row["parent_source_copy_bytes_subset"]),int(row["initial_source_copy_bytes_subset"])+int(row["parent_extra_copy_bytes_subset"]))
        self.assertEqual(int(row["trace_copy_bytes"]),int(row["parent_trace_copy_bytes_subset"])+int(row["child_trace_copy_bytes_subset"]))
        if count == 0:
            for key in ("parent_prefix_work","parent_tiles","parent_classes_completed","parent_node_class_cells"):
                self.assertEqual(row[key],"0")
        else:
            self.assertGreater(int(row["parent_prefix_work"]),0)
        return row

    def test_coupling_orders_and_owned_reload(self):
        for backend,swapped in (("chain",False),("cdra",True)):
            with self.subTest(backend=backend,swapped=swapped), tempfile.TemporaryDirectory(prefix="ogi-fanout-owned-") as directory:
                root = Path(directory)
                paths,anchor = files(root,"six")
                domain = literal.prefix.FiniteLanguage("six",swapped=swapped,band=(3,3))
                saved = root/"owned.pb"
                program = setup(paths,anchor,swapped)+'const lo=1+2;const hi=lo+0;const k=0+0;const rank=0+0;const cap=1+1;'
                program += 'rs_chart_prefix_fanout(all,bank,lo+0,hi+0,k+0,rank+0,cap+0);rs_drop(all);'
                program += 'rs_chart_prefix_fanout(partial,bank,3,3,0,0,1);rs_drop(partial);'
                program += 'rs_chart_prefix_fanout(none,bank,3,3,0,0,0);rs_drop(none);'
                for rank in range(2):
                    program += f'rs_chart_prefix_bounds(control{rank},bank,3,3,1,{rank});rs_drop(control{rank});'
                program += 'rs_chart_prefix_fanout(owned,bank,3,3,0,0,9);'
                program += f'rs_part_bank_retire(bank);rs_score(owned);rs_checkpoint(owned,"{saved}");rs_drop(owned);objects;'
                actual = invoke(program,("--storage",backend))
                self.empty(actual)
                for name,maximum in (("all",2),("partial",1),("none",0),("owned",9)):
                    self.fanout(actual,name,domain,0,0,maximum)
                children = self.rows(actual,"rs_chart_fanout_child","all")
                for rank,child in enumerate(children):
                    control = self.one(actual,"rs_chart_prefix_bounds",f"control{rank}")
                    self.assertEqual(control["prefix_lower_bound"],child["lower_bound"])
                    self.assertEqual((control["global_upper_bound"],control["global_ua"]),(str(domain.identity["total"]),str(domain.identity["ua"])))
                self.scores(actual,[(domain.identity["total"],domain.identity["ua"])])
                tree,masks = literal.whole.wire.decode(saved.read_bytes())
                self.assertEqual((tree,masks),(domain.carrier,domain.masks))
                self.assertEqual(literal.whole.score(tree,masks),domain.identity)
                fresh = invoke(load(saved,"fresh")+'rs_score(fresh);rs_drop(fresh);objects;',("--storage",backend))
                self.empty(fresh)
                self.scores(fresh,[(domain.identity["total"],domain.identity["ua"])])

    def test_nested_aliases_and_partial_rows(self):
        with tempfile.TemporaryDirectory(prefix="ogi-fanout-nested-") as directory:
            paths,anchor = files(Path(directory),"six")
            domain = literal.prefix.FiniteLanguage("six")
            program = setup(paths,anchor)+'rs_chart_prefix_fanout(rootproof,bank,3,6,0,0,4);rs_drop(rootproof);'
            program += 'rs_chart_prefix_fanout(alias,bank,3,6,1,1,2);rs_drop(alias);'
            program += 'rs_chart_prefix_fanout(partial,bank,3,6,1,0,1);rs_part_bank_retire(bank);rs_score(partial);rs_drop(partial);objects;'
            actual = invoke(program,("--tile-sites","1"))
            self.empty(actual)
            for name,count,rank,maximum in (("rootproof",0,0,4),("alias",1,1,2),("partial",1,0,1)):
                self.fanout(actual,name,domain,count,rank,maximum)
            self.scores(actual,[(13,1)])

    def test_tiny_depth_and_terminal_reductions(self):
        with tempfile.TemporaryDirectory(prefix="ogi-fanout-reductions-") as directory:
            root = Path(directory)
            paths,anchor = files(root,"tiny")
            program = setup(paths,anchor,True)
            for name,band,count,rank,maximum in (("tiny",(3,5),0,0,2),("outside",(3,5),1,1,2),
                                                   ("terminal",(3,5),2,1,2),("zero",(100,100),0,0,2),("one",(3,3),0,0,2)):
                program += f'rs_chart_prefix_fanout({name},bank,{band[0]},{band[1]},{count},{rank},{maximum});rs_drop({name});'
            program += 'rs_part_bank_retire(bank);'
            paths,anchor = files(root,"depth")
            program += setup(paths,anchor)+'rs_chart_prefix_fanout(none,bank,3,5,0,0,0);rs_drop(none);'
            program += 'rs_chart_prefix_fanout(deep,bank,3,5,0,0,2);rs_drop(deep);rs_part_bank_retire(bank);objects;'
            actual = invoke(program)
            self.empty(actual)
            for name,band,count,rank,maximum in (("tiny",(3,5),0,0,2),("outside",(3,5),1,1,2),
                                                   ("terminal",(3,5),2,1,2),("zero",(100,100),0,0,2),("one",(3,3),0,0,2)):
                self.fanout(actual,name,literal.prefix.FiniteLanguage(swapped=True,band=band),count,rank,maximum)
            domain = literal.prefix.FiniteLanguage("depth")
            self.fanout(actual,"none",domain,0,0,0)
            self.fanout(actual,"deep",domain,0,0,2)

    def test_overflow_child_ranks(self):
        with tempfile.TemporaryDirectory(prefix="ogi-fanout-overflow-") as directory:
            paths,anchor = files(Path(directory),"overflow")
            domain = literal.prefix.OverflowLanguage()
            program = setup(paths,anchor)
            queries = (("partial",0,0,1),("overflow",64,literal.MAX64,2),("terminal",65,literal.MAX64,2))
            for name,count,rank,maximum in queries:
                program += f'rs_chart_prefix_fanout({name},bank,3,67,{count},{rank},{maximum});rs_drop({name});'
            actual = invoke(program+'rs_part_bank_retire(bank);objects;',( "--storage","cdra"))
            self.empty(actual)
            for name,count,rank,maximum in queries:
                self.fanout(actual,name,domain,count,rank,maximum)

    def test_invalid_and_censored_prefixes(self):
        with tempfile.TemporaryDirectory(prefix="ogi-fanout-denied-") as directory:
            root = Path(directory)
            paths,anchor = files(root,"tiny")
            forbidden = root/"forbidden.pb"
            malformed = ('rs_chart_prefix_fanout(out,bank,3,5,1,0);','rs_chart_prefix_fanout(out,bank,3,5,1,0,2,2);',
                         'rs_chart_prefix_fanout(out,bank,3,5,1,0,1+);','rs_chart_prefix_fanout(out,bank,0,5,1,0,2);',
                         'rs_chart_prefix_fanout(out,bank,5,3,1,0,2);')
            cases = [(f"malformed-{index}",setup(paths,anchor),command,()) for index,command in enumerate(malformed)]
            for label,count,rank in (("K-too-large",3,0),("parent-rank-too-large",1,2),("root-rank-nonzero",0,1)):
                cases.append((label,setup(paths,anchor),f'rs_chart_prefix_fanout(out,bank,3,5,{count},{rank},2);',()))
            cases += [("occupied",setup(paths,anchor,keep_sources=True),'rs_chart_prefix_fanout(carrier,bank,3,5,1,0,2);',()),
                      ("unknown-bank",setup(paths,anchor),'rs_chart_prefix_fanout(out,absent,3,5,1,0,2);',())]
            carrier,donor,masks,_,_ = literal.prefix.inputs()
            changed = dict(masks)
            changed[literal.whole.tiny_name("a")] = (1,1,1)
            foreign = root/"foreign.pb"
            foreign.write_bytes(literal.whole.wire.encode(donor,changed))
            cases += [("foreign-observations",load(paths[0],"carrier")+load(foreign,"foreign")
                       +f'rs_part_bank_begin(bank,carrier,clade("{anchor}",3),partitioned);',
                       'rs_part_bank_add(bank,foreign);rs_chart_prefix_fanout(out,bank,3,5,1,0,2);',()),
                      ("output-cap",setup(paths,anchor),'rs_chart_prefix_fanout(out,bank,3,5,1,0,2);',("--output-bytes","1")),
                      ("work-cap",setup(paths,anchor),'rs_chart_prefix_fanout(out,bank,3,5,1,0,2);',("--max-node-site-work","1"))]
            for label,prologue,command,flags in cases:
                with self.subTest(case=label):
                    actual = invoke(prologue+command+f'rs_checkpoint(out,"{forbidden}");',flags)
                    self.assertEqual(actual.returncode,1,actual.stdout+actual.stderr)
                    self.assertTrue(actual.stderr)
                    for problem in ("ownership imbalance","AddressSanitizer","runtime error:"):
                        self.assertNotIn(problem,actual.stderr)
                    self.assertFalse(forbidden.exists())
                    self.assertEqual(list(root.glob("forbidden.pb.tmp.*")),[])
                    self.assertEqual(self.rows(actual,"rs_chart_prefix_fanout"),[])
                    CENSORS.append(dict(case=label,bank_begun=bool(self.rows(actual,"rs_part_bank_begin")),
                                        bank_adds_completed=len(self.rows(actual,"rs_part_bank_add")),result_published=False))


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--larch3",type=Path,required=True)
    OPTIONS = parser.parse_args()
    status = 1
    try:
        literal.verify_literals()
        result = unittest.main(argv=[sys.argv[0]],exit=False).result
        status = 0 if result.wasSuccessful() and CLI_CALLS == EXPECTED_CLI_CALLS else 1
    finally:
        print(json.dumps(dict(case="chart-prefix-fanout-frontend-cli",actual_cli_calls=CLI_CALLS,
                              expected_cli_calls=EXPECTED_CLI_CALLS,call_matrix=CALL_MATRIX,censor_prefixes=CENSORS),sort_keys=True),flush=True)
    sys.exit(status)
