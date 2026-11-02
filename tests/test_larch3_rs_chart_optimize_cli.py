#!/usr/bin/env python3
"""Nested chart DFS: fresh strict gains, original-domain trace and limits."""
import argparse
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

import rs_chart_optimize_oracle as literal

MIB = 1 << 20
LIMITS = ("--memory-bytes",str(64*MIB),"--aggregate-bytes",str(512*MIB),
          "--controller-bytes",str(32*MIB),"--score-bytes",str(16*MIB),
          "--output-bytes",str(16*MIB),"--merge-bytes",str(32*MIB),
          "--seed-bytes",str(16*MIB),"--working-bytes",str(16*MIB),
          "--max-node-site-work","1000000000","--tile-sites","3")
CALL_MATRIX = {"disjoint_orders_and_owned_reload":4,"tiny_nested_coarse_deep":1,
               "configured_prefix_and_witness_limits":1,"root_and_overflow_controls":1,
               "malformed_arity_expression_bands":5,"numeric_argument_roles":3,
               "namespace_and_foreign_observations":3,"output_and_work_caps":2}
EXPECTED_CLI_CALLS = sum(CALL_MATRIX.values())
CLI_CALLS = 0
CENSORS = []


def invoke(program,flags=()):
    global CLI_CALLS
    CLI_CALLS += 1
    print(f"chart_optimize_cli_attempt={CLI_CALLS}",flush=True)
    return subprocess.run([str(OPTIONS.larch3),*LIMITS,*flags],input=program,text=True,
                          capture_output=True,timeout=90)


def load(path,name):
    return f'load(raw,"{path}");rs_fold_input({name},raw);drop(raw);'


def files(root,label,domain):
    paths = root/f"{label}-carrier.pb",root/f"{label}-donor.pb"
    for path,tree in zip(paths,(domain.carrier,domain.donor)):
        path.write_bytes(literal.whole.wire.encode(tree,domain.masks))
    return paths


def setup(paths,anchor,keep_sources=False):
    program = load(paths[0],"carrier")+load(paths[1],"donor")
    program += f'rs_part_bank_begin(bank,carrier,clade("{anchor}",3),partitioned);'
    program += 'rs_part_bank_add(bank,donor);rs_part_bank_add(bank,donor);'
    if not keep_sources:
        program += 'rs_drop(carrier);rs_drop(donor);'
    return program


def command(name,domain,prefixes,witnesses):
    return f'rs_chart_optimize({name},bank,{domain.band[0]},{domain.band[1]},{prefixes},{witnesses});'


class OptimizeCli(unittest.TestCase):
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

    def optimized(self,actual,name,domain,prefixes,witnesses):
        truth = literal.run(domain,prefixes,witnesses)
        value = truth["verification"]
        expected_rows = truth["rows"]
        row = self.one(actual,"rs_chart_optimize",name)
        classes = len(domain.classes)
        expected = dict(status="complete" if truth["completed"] else "incomplete",
                        outcome="complete" if truth["completed"] else "retained_incomplete",stop=truth["stop"],
                        scope="laminar_common_closed_chart",bound_scope="coherent_finite_grammar",initial_bound_scope="class_relaxation",
                        traversal="lexicographic_raw_prefix_dfs",pruning="complete_prefix_lb",selection="all_current_common_proper_left_to_right",
                        derivation_count="raw_source_option_product",min_leaves=str(domain.band[0]),max_leaves=str(domain.band[1]),
                        max_prefixes=str(prefixes),max_extra_witnesses=str(witnesses),lower_bound=str(truth["lower_bound"]),lower_bound_available="1",
                        upper_bound=str(value["total"]),total=str(value["total"]),ua=str(value["ua"]),verified="1",witness_verified="1",
                        returned_identity=str(int(truth["returned_identity"])),completed=str(int(truth["completed"])),optimal=str(int(truth["completed"])),
                        improved=str(int(truth["improvements"] > 0)),improvements=str(truth["improvements"]),
                        initial_relaxed_lower_bound=str(domain.initial_lower),initial_lower_bound_available="1",initial_upper_bound=str(domain.identity["total"]),
                        initial_fixed_total=str(domain.identity["total"]),initial_completed="1",initial_returned_identity="1",initial_requested_identity="1",
                        initial_requested_complete="1",initial_witness_verified="1",seed_total=str(domain.identity["total"]),seed_ua=str(domain.identity["ua"]),seed_verified="1",
                        seed_emission_attempts="1",seed_emissions_completed="1",seed_score_attempts="1",seed_scores_completed="1",
                        prefix_transactions=str(len(expected_rows)),dp_attempts=str(len(expected_rows)),bounds_completed=str(len(expected_rows)),
                        pruned_prefixes=str(sum(item["pruned"] for item in expected_rows)),exact_leaves_completed=str(sum(item["exact"] for item in expected_rows)),
                        identity_skipped=str(truth["identity_skipped"]),max_prefix_depth=str(max((item["depth"] for item in expected_rows),default=0)),
                        provisional_gains=str(truth["provisional_gains"]),witness_attempts=str(truth["witness_attempts"]),
                        emission_attempts=str(truth["witness_attempts"]),emissions_completed=str(truth["witness_attempts"]),
                        whole_score_attempts=str(truth["witness_attempts"]),whole_scores_completed=str(truth["witness_attempts"]),
                        selected_by_band="1",selection_completed="1",parts=str(len(domain.parts)),common_ports=str(len(domain.parts)),
                        candidates=str(domain.selection["candidates"]),excluded_ports=str(domain.selection["excluded"]),
                        maximal_ports=str(domain.selection["parents"].count(literal.MAX64)),
                        nested_ports=str(len(domain.parts)-domain.selection["parents"].count(literal.MAX64)),
                        max_depth=str(max(domain.selection["depths"],default=0)),covered_leaves=str(domain.selection["covered"]),outside_leaves=str(domain.selection["outside"]),
                        classes=str(classes),sites="3",logical_leaves=str(len(domain.masks)),unique_whole_count_available="0",domain_complete="1",
                        retained="1",published="1",bank_donors="1",initial_envelope_classes_completed=str(classes),initial_fixed_classes_completed=str(classes),
                        initial_selected_work="0",prefix_trace_rows=str(len(expected_rows)),initial_trace_completed="1",trace_completed=str(int(truth["completed"])))
        for key,wanted in expected.items():
            self.assertEqual(row[key],wanted,(key,row))
        self.assertEqual(row["before_version"],row["after_version"])
        count = literal.held.multiplicity(domain.radices)
        self.assertEqual(row["count_available"],str(int(count <= literal.MAX64)))
        if count <= literal.MAX64:
            self.assertEqual(row["derivations"],str(count))
        observed = self.rows(actual,"rs_chart_optimize_prefix",name)
        self.assertEqual(len(observed),len(expected_rows))
        for index,(item,wanted) in enumerate(zip(observed,expected_rows)):
            self.assertEqual(item["scope"],"nonroot_raw_prefix")
            fields = dict(depth=wanted["depth"],parent_row=wanted["parent_row"],ordinal=wanted["ordinal"],
                          lower_bound=wanted["lower_bound"],upper_bound=wanted["upper_bound"],
                          prefix_ordinal_available=int(wanted["prefix_ordinal_available"]),lower_bound_available=1,dp_started=1,completed=1,
                          pruned=int(wanted["pruned"]),exact=int(wanted["exact"]),cancelled=0,classes_completed=classes)
            for key,value in fields.items():
                self.assertEqual(item[key],str(value),(index,key,item))
            if wanted["prefix_ordinal_available"]:
                self.assertEqual(item["prefix_ordinal"],str(wanted["prefix_ordinal"]))
            self.assertEqual(tuple(int(item[key]) for key in ("partition","left","right")),wanted["coordinates"])
            self.assertEqual(int(item["work"]),int(item["restore_work"])+int(item["bound_work"]))
            for key in ("bound_work","tiles","node_class_cells"):
                self.assertGreater(int(item[key]),0,(index,key,item))
        selected = self.rows(actual,"rs_chart_optimize_selected",name)
        if observed:
            self.assertEqual(len(selected),len(domain.parts))
            self.assertEqual(row["selected_derivation_available"],str(int(truth["selected_available"])))
        else:
            # A root or zero-prefix closure can avoid traversal setup. Initial
            # fresh identity provenance is sufficient when selected is empty.
            self.assertIn(len(selected),(0,len(domain.parts)))
        if row["selected_derivation_available"] == "1":
            self.assertEqual(row["selected_derivation"],str(truth["selected_rank"]))
        parts = self.rows(actual,"rs_chart_optimize_part",name)
        hierarchy = self.rows(actual,"rs_chart_optimize_hierarchy",name)
        self.assertEqual([int(part["part_leaves"]) for part in parts],[len(part) for part in domain.parts])
        self.assertEqual([int(item["parent"]) for item in hierarchy],domain.selection["parents"])
        self.assertEqual([int(item["depth"]) for item in hierarchy],domain.selection["depths"])
        for index,(item,digit) in enumerate(zip(selected,truth["selected"])):
            self.assertEqual((item["index"],item["carrier_cut"]),(str(index),parts[index]["carrier_cut"]))
            self.assertEqual(tuple(int(item[key]) for key in ("partition","left","right")),domain.alternatives[index][digit]["coordinates"])
        for part in parts:
            for key in ("requested_partition","requested_left","requested_right","returned_partition","returned_left","returned_right"):
                self.assertEqual(part[key],"0")
        for total,part in (("restore_work","restore_work"),("bound_work","bound_work"),("bound_tiles","tiles"),
                           ("bound_classes_completed","classes_completed"),("bound_node_class_cells","node_class_cells")):
            self.assertEqual(int(row[total]),sum(int(item[part]) for item in observed),(total,row))
        self.assertEqual(int(row["work"]),int(row["kernel_work"])+int(row["control_work"]))
        self.assertEqual(int(row["kernel_work"]),sum(int(row[key]) for key in
                         ("initial_work","search_setup_work","search_control_work","restore_work","bound_work","witness_work")))
        self.assertEqual(int(row["initial_work"]),int(row["initial_selection_work"])+int(row["initial_bounds_work"]))
        self.assertEqual(int(row["initial_bounds_work"]),sum(int(row[key]) for key in
                         ("initial_binding_work","initial_compile_work","initial_seed_work","initial_envelope_work","initial_fixed_work","initial_selected_work","initial_control_work")))
        self.assertLessEqual(int(row["verification_work_subset"]),int(row["initial_seed_work"])+int(row["witness_work"]))
        self.assertLessEqual(int(row["initial_verification_work_subset"]),int(row["initial_seed_work"])+int(row["initial_selected_work"]))
        self.assertEqual(int(row["source_copy_bytes"]),int(row["initial_source_copy_bytes_subset"])+int(row["extra_copy_bytes_subset"]))
        self.assertEqual(int(row["trace_copy_bytes"]),sum(int(row[key]) for key in
                         ("initial_trace_copy_bytes_subset","prefix_trace_copy_bytes_subset","selected_trace_copy_bytes_subset")))
        return truth

    def test_disjoint_orders_and_owned_reload(self):
        for backend,swapped in (("chain",True),("cdra",False)):
            with self.subTest(backend=backend,swapped=swapped), tempfile.TemporaryDirectory(prefix="ogi-chart-opt-owned-") as directory:
                root = Path(directory)
                domain = literal.words(swapped=swapped,band=(3,3))
                paths = files(root,"main",domain)
                saved = root/"owned.pb"
                program = setup(paths,domain.anchor)+'const lo=1+2;const hi=lo+0;const budget=50+50;const extra=0+1;'
                program += 'rs_chart_optimize(owned,bank,lo+0,hi+0,budget+0,extra+0);rs_part_bank_retire(bank);'
                program += f'rs_score(owned);rs_checkpoint(owned,"{saved}");rs_drop(owned);objects;'
                actual = invoke(program,("--storage",backend))
                self.empty(actual)
                truth = self.optimized(actual,"owned",domain,100,1)
                value = truth["verification"]
                self.scores(actual,[(value["total"],value["ua"])])
                tree,masks = literal.whole.wire.decode(saved.read_bytes())
                self.assertEqual((tree,masks),(truth["tree"],domain.masks))
                self.assertEqual(literal.whole.score(tree,masks),value)
                fresh = invoke(load(saved,"fresh")+'rs_score(fresh);rs_drop(fresh);objects;',("--storage",backend))
                self.empty(fresh)
                self.scores(fresh,[(value["total"],value["ua"])])

    def test_tiny_nested_coarse_and_deep(self):
        with tempfile.TemporaryDirectory(prefix="ogi-chart-opt-domains-") as directory:
            root = Path(directory)
            tiny = literal.words("tiny",swapped=False)
            program = setup(files(root,"tiny",tiny),tiny.anchor)+command("tiny",tiny,100,1)
            program += 'rs_part_bank_retire(bank);rs_score(tiny);rs_drop(tiny);'
            nested = literal.words()
            coarse = literal.words(band=(6,6))
            program += setup(files(root,"nested",nested),nested.anchor)+command("nested",nested,1000,1)+command("coarse",coarse,100,1)
            program += 'rs_part_bank_retire(bank);rs_score(nested);rs_score(coarse);rs_drop(nested);rs_drop(coarse);'
            deep = literal.deep_words()
            program += setup(files(root,"deep",deep),deep.anchor)+command("deep",deep,1000,1)
            deep_saved = root/"deep-owned.pb"
            program += f'rs_part_bank_retire(bank);rs_score(deep);rs_checkpoint(deep,"{deep_saved}");rs_drop(deep);objects;'
            actual = invoke(program,("--storage","cdra","--tile-sites","1"))
            self.empty(actual)
            expected = []
            for name,domain,limit in (("tiny",tiny,100),("nested",nested,1000),("coarse",coarse,100),("deep",deep,1000)):
                value = self.optimized(actual,name,domain,limit,1)["verification"]
                expected.append((value["total"],value["ua"]))
            self.scores(actual,expected)
            tree,masks = literal.whole.wire.decode(deep_saved.read_bytes())
            self.assertEqual((tree,masks),(literal.run(deep,1000,1)["tree"],deep.masks))

    def test_configured_limits(self):
        with tempfile.TemporaryDirectory(prefix="ogi-chart-opt-limits-") as directory:
            root = Path(directory)
            domain = literal.words(band=(3,3))
            program = setup(files(root,"limits",domain),domain.anchor)
            program += 'rs_chart_bounds(control,bank,3,3);rs_drop(control);'
            queries = (("zero",0,0),("short",7,1),("pending",8,0))
            for name,prefixes,witnesses in queries:
                program += command(name,domain,prefixes,witnesses)
                if name != "pending":
                    program += f'rs_drop({name});'
            program += 'rs_part_bank_retire(bank);rs_score(pending);rs_drop(pending);objects;'
            actual = invoke(program)
            self.empty(actual)
            for name,prefixes,witnesses in queries:
                self.optimized(actual,name,domain,prefixes,witnesses)
            control = self.one(actual,"rs_chart_bounds","control")
            self.assertEqual((control["lower_bound"],control["total"],control["ua"]),("12","14","2"))
            self.scores(actual,[(14,2)])

    def test_roots_and_overflow(self):
        with tempfile.TemporaryDirectory(prefix="ogi-chart-opt-roots-") as directory:
            root = Path(directory)
            domains = (("zero",literal.words("tiny",swapped=False,band=(100,100)),0,0),
                       ("depth",literal.words("depth",swapped=False),0,0),
                       ("overflow",literal.held.OverflowLanguage(),0,0),("large",literal.LargeGap(),1,0))
            program = ""
            for name,domain,prefixes,witnesses in domains:
                program += setup(files(root,name,domain),domain.anchor)+command(name,domain,prefixes,witnesses)
                program += 'rs_part_bank_retire(bank);'
                if name == "large":
                    program += 'rs_score(large);'
                program += f'rs_drop({name});'
            actual = invoke(program+'objects;')
            self.empty(actual)
            for name,domain,prefixes,witnesses in domains:
                self.optimized(actual,name,domain,prefixes,witnesses)
            self.scores(actual,[(197,2)])

    def test_invalid_and_early_censors(self):
        with tempfile.TemporaryDirectory(prefix="ogi-chart-opt-denied-") as directory:
            root = Path(directory)
            domain = literal.words("tiny",swapped=False)
            paths = files(root,"bad",domain)
            forbidden = root/"forbidden.pb"
            malformed = ('rs_chart_optimize(out,bank,3,5,100);','rs_chart_optimize(out,bank,3,5,100,1,1);',
                         'rs_chart_optimize(out,bank,3,5,100,1+);','rs_chart_optimize(out,bank,0,5,100,1);',
                         'rs_chart_optimize(out,bank,5,3,100,1);')
            cases = [(f"malformed-{index}",setup(paths,domain.anchor),item,()) for index,item in enumerate(malformed)]
            roles = ('rs_chart_optimize(out,bank,3,5,,1);','rs_chart_optimize(out,bank,3,5,missing,1);',
                     'rs_chart_optimize(out,bank,3,5,"ten",1);')
            cases += [(f"numeric-role-{index}",setup(paths,domain.anchor),item,()) for index,item in enumerate(roles)]
            cases += [("occupied",setup(paths,domain.anchor,keep_sources=True),'rs_chart_optimize(carrier,bank,3,5,100,1);',()),
                      ("unknown-bank",setup(paths,domain.anchor),'rs_chart_optimize(out,absent,3,5,100,1);',())]
            changed = dict(domain.masks)
            changed[literal.whole.tiny_name("a")] = (1,1,1)
            foreign = root/"foreign.pb"
            foreign.write_bytes(literal.whole.wire.encode(domain.donor,changed))
            cases += [("foreign-observations",load(paths[0],"carrier")+load(foreign,"foreign")
                       +f'rs_part_bank_begin(bank,carrier,clade("{domain.anchor}",3),partitioned);',
                       'rs_part_bank_add(bank,foreign);rs_chart_optimize(out,bank,3,5,100,1);',()),
                      ("output-cap",setup(paths,domain.anchor),'rs_chart_optimize(out,bank,3,5,100,1);',("--output-bytes","1")),
                      ("work-cap",setup(paths,domain.anchor),'rs_chart_optimize(out,bank,3,5,100,1);',("--max-node-site-work","1"))]
            for label,prologue,item,flags in cases:
                with self.subTest(case=label):
                    actual = invoke(prologue+item+f'rs_checkpoint(out,"{forbidden}");',flags)
                    self.assertEqual(actual.returncode,1,actual.stdout+actual.stderr)
                    self.assertTrue(actual.stderr)
                    for problem in ("ownership imbalance","AddressSanitizer","runtime error:"):
                        self.assertNotIn(problem,actual.stderr)
                    self.assertFalse(forbidden.exists())
                    self.assertEqual(list(root.glob("forbidden.pb.tmp.*")),[])
                    self.assertEqual(self.rows(actual,"rs_chart_optimize"),[])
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
        print(json.dumps(dict(case="chart-optimize-frontend-cli",actual_cli_calls=CLI_CALLS,
                              expected_cli_calls=EXPECTED_CLI_CALLS,call_matrix=CALL_MATRIX,censor_prefixes=CENSORS),sort_keys=True),flush=True)
    sys.exit(status)
