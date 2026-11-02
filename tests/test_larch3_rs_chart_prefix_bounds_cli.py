#!/usr/bin/env python3
"""Prefix proof scope versus a separate freshly verified global identity."""
import argparse
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

import rs_chart_prefix_oracle as literal

MIB = 1 << 20
LIMITS = ("--memory-bytes",str(64*MIB),"--aggregate-bytes",str(512*MIB),
          "--controller-bytes",str(32*MIB),"--score-bytes",str(16*MIB),
          "--output-bytes",str(16*MIB),"--merge-bytes",str(32*MIB),
          "--seed-bytes",str(16*MIB),"--working-bytes",str(16*MIB),
          "--max-node-site-work","1000000000","--tile-sites","3")
CALL_MATRIX = {"tiny_source_orders_and_fresh_reload":4,"six_port_scopes_and_alias":1,
               "depth_and_zero_one_reductions":1,"overflow_rank_and_suffix":1,
               "malformed_arity_expressions_bands":5,"invalid_K_and_rank":3,
               "namespace_and_foreign_observations":3,"output_and_work_caps":2}
EXPECTED_CLI_CALLS = sum(CALL_MATRIX.values())
CLI_CALLS = 0
CENSORS = []


def invoke(program, flags=()):
    global CLI_CALLS
    CLI_CALLS += 1
    print(f"chart_prefix_cli_attempt={CLI_CALLS}",flush=True)
    return subprocess.run([str(OPTIONS.larch3),*LIMITS,*flags],input=program,text=True,
                          capture_output=True,timeout=90)


def load(path,name):
    return f'load(raw,"{path}");rs_fold_input({name},raw);drop(raw);'


def files(root,kind):
    carrier,donor,masks,_,anchor = literal.inputs(kind)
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


class PrefixCli(unittest.TestCase):
    @staticmethod
    def rows(actual,tag,name=None):
        prefix = tag+" "+(name+" " if name is not None else "")
        result = []
        for line in actual.stdout.splitlines():
            if line.startswith(prefix):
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

    def proof(self,actual,name,domain,count,ordinal):
        truth = domain.expected(count,ordinal)
        row = self.one(actual,"rs_chart_prefix_bounds",name)
        classes = len(domain.classes)
        selection = domain.selection
        expected = dict(status="complete",outcome="complete",scope="laminar_common_closed_chart",
                        bound_scope="assigned_port_prefix_full_classes",returned_scope="global_identity",
                        prefix_input="ranked_u64",bound_origin="initial_root" if count == 0 else "prefix_dp",
                        selection="all_current_common_proper_left_to_right",derivation_count="raw_source_option_product",
                        min_leaves=str(domain.band[0]),max_leaves=str(domain.band[1]),prefix_count=str(count),
                        prefix_ordinal=str(ordinal),prefix_ordinal_available="1",ranked="1",prefix_validated="1",
                        complete_assignment=str(int(truth["complete_assignment"])),
                        suffix_count_available=str(int(truth["suffix_available"])),
                        prefix_lower_bound=str(truth["bound"]),prefix_lower_bound_available="1",
                        prefix_refuted=str(int(truth["refuted"])),returned_prefix_witness=str(int(truth["returned_prefix_witness"])),
                        reused_initial_bound=str(int(truth["reused"])),prefix_completed="1",
                        global_upper_bound=str(truth["global_total"]),global_ua=str(truth["global_ua"]),
                        global_witness_verified="1",total=str(truth["global_total"]),ua=str(truth["global_ua"]),returned_verified="1",
                        initial_lower_bound=str(domain.initial_lower),initial_lower_bound_available="1",
                        initial_upper_bound=str(truth["global_total"]),initial_fixed_total=str(truth["global_total"]),initial_completed="1",
                        initial_requested_identity="1",initial_requested_complete="1",initial_returned_identity="1",initial_witness_verified="1",
                        seed_total=str(truth["global_total"]),seed_ua=str(truth["global_ua"]),seed_verified="1",
                        selected_fresh_total="0",selected_fresh_ua="0",selected_fresh_verified="0",initial_selected_work="0",
                        parts=str(len(domain.parts)),common_ports=str(len(domain.parts)),selected_by_band="1",selection_completed="1",
                        candidates=str(selection["candidates"]),excluded_ports=str(selection["excluded"]),
                        maximal_ports=str(selection["parents"].count(literal.whole.MISSING)),
                        nested_ports=str(len(domain.parts)-selection["parents"].count(literal.whole.MISSING)),
                        max_depth=str(max(selection["depths"],default=0)),covered_leaves=str(selection["covered"]),
                        outside_leaves=str(selection["outside"]),classes=str(classes),sites="3",logical_leaves=str(len(domain.masks)),
                        unique_whole_count_available="0",domain_complete="1",published="1",retained="1",bank_donors="1",
                        initial_envelope_classes_completed=str(classes),initial_fixed_classes_completed=str(classes),
                        prefix_classes_completed="0" if count == 0 else str(classes),initial_trace_completed="1",trace_completed="1")
        for key,value in expected.items():
            self.assertEqual(row[key],value,(key,row))
        self.assertEqual(row["before_version"],row["after_version"])
        self.assertEqual(row["initial_equal_bounds"],str(int(domain.initial_lower == truth["global_total"])))
        if truth["suffix_available"]:
            self.assertEqual(row["suffix_derivations"],str(truth["suffix"]))
        raw_count = literal.multiplicity(domain.radices)
        self.assertEqual(row["count_available"],str(int(raw_count <= literal.MAX64)))
        if raw_count <= literal.MAX64:
            self.assertEqual(row["derivations"],str(raw_count))
        for inappropriate in ("gap","interval_available","upper_bound","prefix_upper_bound","prefix_ua"):
            self.assertNotIn(inappropriate,row)
        if count == 0:
            for key in ("prefix_work","prefix_tiles","prefix_node_class_cells"):
                self.assertEqual(row[key],"0",(key,row))
        else:
            for key in ("prefix_work","prefix_tiles","prefix_node_class_cells"):
                self.assertGreater(int(row[key]),0,(key,row))
        self.assertEqual(int(row["work"]),int(row["kernel_work"])+int(row["control_work"]))
        self.assertEqual(int(row["kernel_work"]),sum(int(row[key]) for key in
                         ("initial_work","prefix_setup_work","prefix_work","prefix_control_work")))
        self.assertEqual(int(row["initial_work"]),int(row["initial_selection_work"])+int(row["initial_bounds_work"]))
        self.assertEqual(int(row["initial_bounds_work"]),sum(int(row[key]) for key in
                         ("initial_binding_work","initial_compile_work","initial_seed_work","initial_envelope_work",
                          "initial_fixed_work","initial_selected_work","initial_control_work")))
        self.assertLessEqual(int(row["verification_work_subset"]),int(row["initial_seed_work"])+int(row["initial_selected_work"]))
        self.assertLessEqual(int(row["initial_selection_compatibility_work_subset"]),int(row["initial_selection_work"]))
        for key in ("initial_hierarchy_work_subset","initial_source_map_work_subset"):
            self.assertLessEqual(int(row[key]),int(row["initial_compile_work"]))
        self.assertEqual(int(row["source_copy_bytes"]),int(row["initial_source_copy_bytes_subset"])+int(row["extra_copy_bytes_subset"]))
        self.assertEqual(int(row["trace_copy_bytes"]),int(row["initial_trace_copy_bytes_subset"])+int(row["assigned_trace_copy_bytes_subset"]))
        parts = self.rows(actual,"rs_chart_prefix_part",name)
        hierarchy = self.rows(actual,"rs_chart_prefix_hierarchy",name)
        assigned = self.rows(actual,"rs_chart_prefix_assignment",name)
        self.assertEqual([int(part["part_leaves"]) for part in parts],[len(part) for part in domain.parts])
        self.assertEqual([int(part["parent"]) for part in hierarchy],selection["parents"])
        self.assertEqual([int(part["depth"]) for part in hierarchy],selection["depths"])
        for part in parts:
            for key in ("requested_partition","requested_left","requested_right","returned_partition","returned_left","returned_right"):
                self.assertEqual(part[key],"0",(key,part))
        self.assertEqual(len(assigned),count)
        for index,(assignment,coordinates) in enumerate(zip(assigned,truth["coordinates"])):
            self.assertEqual(assignment["index"],str(index))
            self.assertEqual(assignment["carrier_cut"],parts[index]["carrier_cut"])
            self.assertEqual(tuple(int(assignment[key]) for key in ("partition","left","right")),coordinates)
        return row

    def test_tiny_scopes_owned_and_fresh_reload(self):
        for backend,swapped in (("chain",False),("cdra",True)):
            with self.subTest(backend=backend,swapped=swapped), tempfile.TemporaryDirectory(prefix="ogi-prefix-owned-") as directory:
                root = Path(directory)
                paths,anchor = files(root,"tiny")
                domain = literal.FiniteLanguage(swapped=swapped)
                rank = 2 if swapped else 1
                saved = root/"owned.pb"
                program = setup(paths,anchor,swapped)+'const lo=1+2;const hi=lo+2;'
                program += 'rs_chart_prefix_bounds(rootproof,bank,lo,hi,0+0,0+0);rs_drop(rootproof);'
                program += 'rs_chart_prefix_bounds(branch,bank,lo,hi,0+1,0+1);rs_drop(branch);'
                program += f'rs_chart_prefix_bounds(owned,bank,lo,hi,1+1,{rank}+0);'
                program += f'rs_part_bank_retire(bank);rs_score(owned);rs_checkpoint(owned,"{saved}");rs_drop(owned);objects;'
                actual = invoke(program,("--storage",backend))
                self.empty(actual)
                self.proof(actual,"rootproof",domain,0,0)
                self.proof(actual,"branch",domain,1,1)
                self.proof(actual,"owned",domain,2,rank)
                self.assertEqual([row["changed"] for row in self.rows(actual,"rs_part_bank_add")],["1","0"])
                value = domain.identity
                self.scores(actual,[(value["total"],value["ua"])])
                tree,masks = literal.whole.wire.decode(saved.read_bytes())
                self.assertEqual((tree,masks),(domain.carrier,domain.masks))
                self.assertEqual(literal.whole.score(tree,masks),value)
                fresh = invoke(load(saved,"fresh")+'rs_score(fresh);rs_drop(fresh);objects;',("--storage",backend))
                self.empty(fresh)
                self.scores(fresh,[(value["total"],value["ua"])])

    def test_six_port_refutation_and_raw_alias(self):
        with tempfile.TemporaryDirectory(prefix="ogi-prefix-six-") as directory:
            paths,anchor = files(Path(directory),"six")
            domain = literal.FiniteLanguage("six")
            program = setup(paths,anchor)
            for name,count,rank in (("alias",1,1),("refuted",2,1),("equal",2,0),("owned",6,255)):
                program += f'rs_chart_prefix_bounds({name},bank,3,6,{count},{rank});'
                if name != "owned":
                    program += f'rs_drop({name});'
            program += 'rs_part_bank_retire(bank);rs_score(owned);rs_drop(owned);objects;'
            actual = invoke(program,("--tile-sites","1"))
            self.empty(actual)
            for name,count,rank in (("alias",1,1),("refuted",2,1),("equal",2,0),("owned",6,255)):
                self.proof(actual,name,domain,count,rank)
            self.scores(actual,[(13,1)])

    def test_depth_and_zero_one_reductions(self):
        with tempfile.TemporaryDirectory(prefix="ogi-prefix-reduce-") as directory:
            root = Path(directory)
            paths,anchor = files(root,"depth")
            program = setup(paths,anchor)+'rs_chart_prefix_bounds(deep,bank,3,5,2,1);rs_drop(deep);rs_part_bank_retire(bank);'
            paths,anchor = files(root,"tiny")
            program += setup(paths,anchor)+'rs_chart_prefix_bounds(zero,bank,100,100,0,0);rs_drop(zero);'
            program += 'rs_chart_prefix_bounds(one,bank,3,3,1,1);rs_drop(one);rs_part_bank_retire(bank);objects;'
            actual = invoke(program)
            self.empty(actual)
            self.proof(actual,"deep",literal.FiniteLanguage("depth"),2,1)
            self.proof(actual,"zero",literal.FiniteLanguage(band=(100,100)),0,0)
            self.proof(actual,"one",literal.FiniteLanguage(band=(3,3)),1,1)

    def test_overflow_rank_and_suffix(self):
        with tempfile.TemporaryDirectory(prefix="ogi-prefix-overflow-") as directory:
            paths,anchor = files(Path(directory),"overflow")
            domain = literal.OverflowLanguage()
            program = setup(paths,anchor)
            queries = (("rootproof",0,0),("one",1,1),("two",2,1),("exact",65,literal.MAX64))
            for name,count,rank in queries:
                program += f'rs_chart_prefix_bounds({name},bank,3,67,{count},{rank});rs_drop({name});'
            actual = invoke(program+'rs_part_bank_retire(bank);objects;',( "--storage","cdra"))
            self.empty(actual)
            for name,count,rank in queries:
                self.proof(actual,name,domain,count,rank)

    def test_invalid_and_censored_prefixes(self):
        with tempfile.TemporaryDirectory(prefix="ogi-prefix-denied-") as directory:
            root = Path(directory)
            paths,anchor = files(root,"tiny")
            forbidden = root/"forbidden.pb"
            malformed = ("rs_chart_prefix_bounds(out,bank,3,5,1);", "rs_chart_prefix_bounds(out,bank,3,5,1,0,0);",
                         "rs_chart_prefix_bounds(out,bank,3,5,1+,0);", "rs_chart_prefix_bounds(out,bank,0,5,1,0);",
                         "rs_chart_prefix_bounds(out,bank,5,3,1,0);")
            cases = [(f"malformed-{index}",setup(paths,anchor),command,()) for index,command in enumerate(malformed)]
            for label,count,rank in (("K-too-large",3,0),("rank-too-large",1,2),("zero-rank-nonzero",0,1)):
                cases.append((label,setup(paths,anchor),f'rs_chart_prefix_bounds(out,bank,3,5,{count},{rank});',()))
            cases += [("occupied",setup(paths,anchor,keep_sources=True),'rs_chart_prefix_bounds(carrier,bank,3,5,1,0);',()),
                      ("unknown-bank",setup(paths,anchor),'rs_chart_prefix_bounds(out,absent,3,5,1,0);',())]
            carrier,donor,masks,_,_ = literal.inputs()
            changed = dict(masks)
            changed[literal.whole.tiny_name("a")] = (1,1,1)
            foreign = root/"foreign.pb"
            foreign.write_bytes(literal.whole.wire.encode(donor,changed))
            cases += [("foreign-observations",load(paths[0],"carrier")+load(foreign,"foreign")
                       +f'rs_part_bank_begin(bank,carrier,clade("{anchor}",3),partitioned);',
                       'rs_part_bank_add(bank,foreign);rs_chart_prefix_bounds(out,bank,3,5,1,0);',()),
                      ("output-cap",setup(paths,anchor),'rs_chart_prefix_bounds(out,bank,3,5,1,0);',("--output-bytes","1")),
                      ("work-cap",setup(paths,anchor),'rs_chart_prefix_bounds(out,bank,3,5,1,0);',("--max-node-site-work","1"))]
            for label,prefix,command,flags in cases:
                with self.subTest(case=label):
                    actual = invoke(prefix+command+f'rs_checkpoint(out,"{forbidden}");',flags)
                    self.assertEqual(actual.returncode,1,actual.stdout+actual.stderr)
                    self.assertTrue(actual.stderr)
                    for problem in ("ownership imbalance","AddressSanitizer","runtime error:"):
                        self.assertNotIn(problem,actual.stderr)
                    self.assertFalse(forbidden.exists())
                    self.assertEqual(list(root.glob("forbidden.pb.tmp.*")),[])
                    self.assertEqual(self.rows(actual,"rs_chart_prefix_bounds"),[])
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
        print(json.dumps(dict(case="chart-prefix-frontend-cli",actual_cli_calls=CLI_CALLS,
                              expected_cli_calls=EXPECTED_CLI_CALLS,call_matrix=CALL_MATRIX,
                              censor_prefixes=CENSORS),sort_keys=True),flush=True)
    sys.exit(status)
