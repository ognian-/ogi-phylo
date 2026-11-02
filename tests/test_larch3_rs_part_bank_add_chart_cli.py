#!/usr/bin/env python3
"""Whole contributor retention beyond primary-family derivation growth."""
import argparse
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

import rs_part_bank_add_chart_oracle as literal

MIB = 1 << 20
LIMITS = ("--memory-bytes",str(64*MIB),"--aggregate-bytes",str(512*MIB),
          "--controller-bytes",str(32*MIB),"--score-bytes",str(16*MIB),
          "--output-bytes",str(16*MIB),"--merge-bytes",str(32*MIB),
          "--seed-bytes",str(16*MIB),"--working-bytes",str(16*MIB),
          "--max-node-site-work","1000000000","--tile-sites","3")
CALL_MATRIX = {"two_backends_produce_restore_and_owned_reload":6,
               "comb_preserves_declared_small_band":1,"empty_port_band":1,
               "malformed_arity_expression_bands":5,"namespace_and_wrong_kind":3,
               "missing_old_common_clade":1,"foreign_nonanchor_masks":1,"early_caps":2}
EXPECTED_CLI_CALLS = sum(CALL_MATRIX.values())
CLI_CALLS = 0
CENSORS = []


def invoke(program,flags=()):
    global CLI_CALLS
    CLI_CALLS += 1
    print(f"bank_add_chart_cli_attempt={CLI_CALLS}",flush=True)
    return subprocess.run([str(OPTIONS.larch3),*LIMITS,*flags],input=program,text=True,
                          capture_output=True,timeout=90)


def load(path,name):
    return f'load(raw,"{path}");rs_fold_input({name},raw);drop(raw);'


def files(root,comb=False):
    trees = literal.sources(comb)
    paths = tuple(root/f"source-{index}.pb" for index in range(3))
    for path,tree in zip(paths,trees):
        path.write_bytes(literal.whole.wire.encode(tree,literal.whole.six_masks()))
    return paths,trees


def begin(paths,keep_carrier=False):
    program = load(paths[0],"carrier")
    program += f'rs_part_bank_begin(bank,carrier,clade("{literal.whole.six_name(0)}",3),partitioned);'
    if not keep_carrier:
        program += 'rs_drop(carrier);'
    program += load(paths[1],"old")+'rs_part_bank_add(bank,old);rs_drop(old);'
    return program


class AddChartCli(unittest.TestCase):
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

    def admission(self,row,before,incoming,band):
        truth = literal.preservation(before,incoming,band)
        self.assertTrue(truth["admissible"])
        duplicate = truth["duplicate_source"] is not None
        old_donors = len(before)-1
        expected = dict(status="complete",scope="same_carrier_declared_common_clade_band",source_policy="ordered_whole_contributors",
                        bound_authority="none",min_leaves=str(band[0]),max_leaves=str(band[1]),
                        before_version=str(len(before)),after_version=str(len(before)+int(not duplicate)),
                        before_donors=str(old_donors),after_donors=str(old_donors+int(not duplicate)),
                        before_primary_derivations="2",after_primary_derivations="2",source_added=str(int(not duplicate)),
                        whole_duplicate=str(int(duplicate)),inspection_whole_duplicate=str(int(duplicate)),primary_changed="0",
                        attempted="1",completed="1",published=str(int(not duplicate)),cancelled="0",inspection_completed="1",
                        admissible="1",observations_compatible="1",source_count=str(old_donors),compatibility_checks=str(len(before)),
                        selection_completed="1",preservation_completed="1",candidates=str(truth["selection"]["candidates"]),
                        common_ports=str(len(truth["selection"]["parts"])),preserved_ports=str(len(truth["selection"]["parts"])),
                        duplicate_source=str(truth["duplicate_source"] if duplicate else literal.MAX64),
                        incompatible_source=str(literal.MAX64),missing_cut=str(literal.MAX64),classes="2",sites="3",logical_leaves="12")
        for key,value in expected.items():
            self.assertEqual(row[key],value,(key,row))
        for first,second in (("before_anchor","after_anchor"),("before_cursor_available","after_cursor_available"),
                             ("before_next_rng_state","after_next_rng_state"),("before_lineage_rounds","after_lineage_rounds")):
            self.assertEqual(row[first],row[second],(first,row))
        if duplicate:
            # Exact WHOLE comparison follows the full compatible selection and
            # preservation passes. Only resident staging/preparation is skipped.
            for key in ("stage_work","preparation_work_subset","preparation_source_copy_bytes","primary_prepared",
                        "primary_seed_verified","primary_seed_total","primary_seed_ua"):
                self.assertEqual(row[key],"0",(key,row))
        else:
            self.assertEqual(row["primary_prepared"],"1")
            self.assertGreater(int(row["stage_work"]),0)
        self.assertEqual(int(row["work"]),int(row["control_work"])+int(row["inspection_work"])+int(row["stage_work"]))
        self.assertEqual(int(row["inspection_work"]),sum(int(row[key]) for key in
                         ("inspection_control_work","compatibility_work","map_work","selection_work","preservation_work","duplicate_work")))
        self.assertLessEqual(int(row["preparation_work_subset"]),int(row["stage_work"]))
        self.assertLessEqual(int(row["work"]),int(row["max_work"]))
        for not_authority in ("upper_bound","lower_bound","winner","score_verified"):
            self.assertNotIn(not_authority,row)

    def chart(self,actual,name,family):
        row = self.one(actual,"rs_chart_bounds",name)
        expected = dict(status="complete",outcome="complete",scope="laminar_common_closed_chart",tuple_policy="identity",
                        parts=str(len(family.parts)),common_ports=str(len(family.parts)),
                        derivations=str(len(family.rows)),count_available="1",unique_whole_count_available="0",
                        lower_bound=str(family.initial_lower),upper_bound="14",total="14",ua="2",fixed_total="14",
                        lower_bound_available="1",fixed_complete="1",completed="1",returned_identity="1",requested_identity="1",
                        requested_complete="1",witness_verified="1",returned_verified="1",classes="2",sites="3",logical_leaves="12")
        for key,value in expected.items():
            self.assertEqual(row[key],value,(key,row))
        self.assertEqual([int(item["part_leaves"]) for item in self.rows(actual,"rs_chart_part",name)],
                         [len(part) for part in family.parts])
        return row

    def optimizer(self,actual,name,family,donors=2):
        truth = literal.search.run(family,1000,1)
        row = self.one(actual,"rs_chart_optimize",name)
        value = truth["verification"]
        expected = dict(status="complete",outcome="complete",stop=truth["stop"],parts=str(len(family.parts)),
                        derivations=str(len(family.rows)),initial_relaxed_lower_bound=str(family.initial_lower),initial_upper_bound="14",
                        seed_total="14",seed_ua="2",seed_verified="1",seed_score_attempts="1",seed_scores_completed="1",
                        lower_bound=str(value["total"]),upper_bound=str(value["total"]),total=str(value["total"]),ua=str(value["ua"]),
                        completed="1",optimal="1",verified="1",witness_verified="1",improvements=str(truth["improvements"]),
                        witness_attempts=str(truth["witness_attempts"]),whole_score_attempts=str(truth["witness_attempts"]),
                        whole_scores_completed=str(truth["witness_attempts"]),prefix_transactions=str(len(truth["rows"])),
                        returned_identity=str(int(truth["returned_identity"])),bank_donors=str(donors))
        for key,wanted in expected.items():
            self.assertEqual(row[key],wanted,(key,row))
        self.assertEqual(row["before_version"],row["after_version"])
        if truth["rows"]:
            self.assertEqual((row["selected_derivation_available"],row["selected_derivation"]),("1",str(truth["selected_rank"])))
        return truth

    def point(self,path,truth):
        tree,masks = literal.whole.wire.decode(path.read_bytes())
        self.assertEqual((tree,masks),(truth["tree"],literal.whole.six_masks()))
        self.assertEqual(literal.whole.score(tree,masks),truth["verification"])

    def test_source_retention_restore_and_owned_reload(self):
        for backend in ("chain","cdra"):
            with self.subTest(backend=backend), tempfile.TemporaryDirectory(prefix="ogi-add-chart-persist-") as directory:
                root = Path(directory)
                paths,trees = files(root)
                before,after = literal.Family(trees[:2]),literal.Family(trees)
                saved,again = root/"family.bank",root/"again.bank"
                first,second = root/"first.pb",root/"second.pb"
                program = begin(paths)+load(paths[2],"incoming")+'rs_part_bank_add(bank,incoming);'
                program += 'rs_chart_bounds(before,bank,3,6);rs_drop(before);const lo=1+2;const hi=lo+lo;'
                program += 'rs_part_bank_add_chart(bank,incoming,lo+0,hi+0);rs_part_bank_add_chart(bank,incoming,3,6);'
                program += load(paths[2],"copy")+'rs_part_bank_add_chart(bank,copy,3,6);rs_drop(copy);rs_drop(incoming);'
                program += f'rs_part_bank_stats(bank);rs_part_bank_checkpoint(bank,"{saved}");'
                program += 'rs_chart_optimize(owned,bank,3,6,1000,1);rs_part_bank_retire(bank);'
                program += f'rs_score(owned);rs_checkpoint(owned,"{first}");rs_drop(owned);objects;'
                produced = invoke(program,("--storage",backend))
                self.empty(produced)
                legacy = self.rows(produced,"rs_part_bank_add","bank")
                self.assertEqual([(row["changed"],row["bank_version"],row["donor_count"]) for row in legacy],[("1","2","1"),("0","2","1")])
                additions = self.rows(produced,"rs_part_bank_add_chart","bank")
                self.assertEqual(len(additions),3)
                self.admission(additions[0],trees[:2],trees[2],(3,6))
                for row in additions[1:]:
                    self.admission(row,trees,trees[2],(3,6))
                self.chart(produced,"before",before)
                first_truth = self.optimizer(produced,"owned",after)
                self.scores(produced,[(13,1)])
                self.point(first,first_truth)
                literal.verify_bank(saved.read_bytes(),trees)
                saved_bytes = saved.read_bytes()
                resumed = f'rs_part_bank_restore(bank,"{saved}");rs_part_bank_stats(bank);'
                resumed += load(paths[2],"copy")+'rs_part_bank_add_chart(bank,copy,3,6);rs_drop(copy);'
                resumed += f'rs_part_bank_checkpoint(bank,"{again}");rs_chart_bounds(after,bank,3,6);rs_drop(after);'
                resumed += 'rs_chart_optimize(owned,bank,3,6,1000,1);rs_part_bank_retire(bank);'
                resumed += f'rs_score(owned);rs_checkpoint(owned,"{second}");rs_drop(owned);objects;'
                restored = invoke(resumed,("--storage",backend))
                self.empty(restored)
                self.admission(self.one(restored,"rs_part_bank_add_chart","bank"),trees,trees[2],(3,6))
                self.chart(restored,"after",after)
                second_truth = self.optimizer(restored,"owned",after)
                self.scores(restored,[(13,1)])
                self.point(second,second_truth)
                self.assertEqual(saved.read_bytes(),saved_bytes)
                self.assertEqual(again.read_bytes(),saved_bytes)
                literal.verify_bank(again.read_bytes(),trees)
                for actual in (produced,restored):
                    stats = self.one(actual,"rs_part_bank_stats","bank")
                    self.assertEqual((stats["bank_version"],stats["donor_count"],stats["derivations"]),("3","2","2"))
                    persisted = self.rows(actual,"rs_part_bank_checkpoint","bank")
                    self.assertEqual(len(persisted),1)
                    self.assertEqual((persisted[0]["format"],persisted[0]["bank_version"],persisted[0]["donor_count"]),("larch3_part_bank_v2","3","2"))
                fresh_program = ""
                for name,path in (("one",first),("two",second)):
                    fresh_program += load(path,name)+f'rs_score({name});rs_drop({name});'
                fresh = invoke(fresh_program+'objects;',( "--storage",backend))
                self.empty(fresh)
                self.scores(fresh,[(13,1),(13,1)])

    def test_declared_band_scope(self):
        with tempfile.TemporaryDirectory(prefix="ogi-add-chart-band-") as directory:
            root = Path(directory)
            paths,trees = files(root,comb=True)
            before,after = literal.Family(trees[:2],(3,3)),literal.Family(trees,(3,3))
            saved = root/"balanced-owned.pb"
            program = begin(paths)+load(paths[2],"incoming")+'rs_chart_bounds(before,bank,3,3);rs_drop(before);'
            program += 'rs_part_bank_add_chart(bank,incoming,3,3);rs_drop(incoming);rs_chart_bounds(after,bank,3,3);rs_drop(after);'
            program += 'rs_chart_optimize(owned,bank,3,3,1000,1);rs_part_bank_retire(bank);'
            program += f'rs_score(owned);rs_checkpoint(owned,"{saved}");rs_drop(owned);objects;'
            actual = invoke(program)
            self.empty(actual)
            self.admission(self.one(actual,"rs_part_bank_add_chart","bank"),trees[:2],trees[2],(3,3))
            self.chart(actual,"before",before)
            self.chart(actual,"after",after)
            truth = self.optimizer(actual,"owned",after)
            self.scores(actual,[(13,1)])
            self.point(saved,truth)
            self.assertEqual(truth["tree"],literal.whole.six_tree(0))

    def test_empty_port_band(self):
        with tempfile.TemporaryDirectory(prefix="ogi-add-chart-empty-") as directory:
            paths,trees = files(Path(directory),comb=True)
            before,after = literal.Family(trees[:2],(100,100)),literal.Family(trees,(100,100))
            program = begin(paths)+load(paths[2],"incoming")+'rs_chart_bounds(before,bank,100,100);rs_drop(before);'
            program += 'rs_part_bank_add_chart(bank,incoming,100,100);rs_drop(incoming);rs_chart_bounds(after,bank,100,100);rs_drop(after);'
            program += 'rs_chart_optimize(owned,bank,100,100,1000,1);rs_part_bank_retire(bank);rs_score(owned);rs_drop(owned);objects;'
            actual = invoke(program,("--storage","cdra"))
            self.empty(actual)
            self.admission(self.one(actual,"rs_part_bank_add_chart","bank"),trees[:2],trees[2],(100,100))
            self.chart(actual,"before",before)
            self.chart(actual,"after",after)
            self.optimizer(actual,"owned",after)
            self.scores(actual,[(14,2)])

    def test_invalid_and_actual_reached_prefixes(self):
        with tempfile.TemporaryDirectory(prefix="ogi-add-chart-denied-") as directory:
            root = Path(directory)
            paths,trees = files(root)
            prologue = begin(paths)+load(paths[2],"incoming")+'rs_part_bank_stats(bank);'
            malformed = ('rs_part_bank_add_chart(bank,incoming,3);','rs_part_bank_add_chart(bank,incoming,3,6,6);',
                         'rs_part_bank_add_chart(bank,incoming,1+,6);','rs_part_bank_add_chart(bank,incoming,0,6);',
                         'rs_part_bank_add_chart(bank,incoming,6,3);')
            cases = [(f"malformed-{index}",prologue,item,()) for index,item in enumerate(malformed)]
            cases += [("unknown-bank",prologue,'rs_part_bank_add_chart(absent,incoming,3,6);',()),
                      ("unknown-source",prologue,'rs_part_bank_add_chart(bank,absent,3,6);',()),
                      ("graph-is-not-fold",begin(paths)+f'load(wrong,"{paths[2]}");rs_part_bank_stats(bank);',
                       'rs_part_bank_add_chart(bank,wrong,3,6);',())]
            _,_,comb = literal.sources(comb=True)
            comb_path = root/"comb.pb"
            comb_path.write_bytes(literal.whole.wire.encode(comb,literal.whole.six_masks()))
            cases += [("missing-old-six-leaf-clade",begin(paths)+load(comb_path,"incoming")+'rs_part_bank_stats(bank);',
                       'rs_part_bank_add_chart(bank,incoming,3,6);',())]
            changed = literal.whole.six_masks()
            last = literal.whole.six_name(11)
            changed[last] = (4,*changed[last][1:])  # Outside the primary anchor.
            foreign = root/"foreign.pb"
            foreign.write_bytes(literal.whole.wire.encode(trees[2],changed))
            cases += [("foreign-nonanchor-mask",begin(paths)+load(foreign,"incoming")+'rs_part_bank_stats(bank);',
                       'rs_part_bank_add_chart(bank,incoming,3,6);',()),
                      ("work-cap",prologue,'rs_part_bank_add_chart(bank,incoming,3,6);',("--max-node-site-work","1")),
                      ("controller-cap",prologue,'rs_part_bank_add_chart(bank,incoming,3,6);',("--controller-bytes","1"))]
            for label,prefix,item,flags in cases:
                with self.subTest(case=label):
                    forbidden = root/f"forbidden-{label}.bank"
                    actual = invoke(prefix+item+f'rs_part_bank_checkpoint(bank,"{forbidden}");',flags)
                    self.assertEqual(actual.returncode,1,actual.stdout+actual.stderr)
                    self.assertTrue(actual.stderr)
                    for problem in ("ownership imbalance","AddressSanitizer","runtime error:"):
                        self.assertNotIn(problem,actual.stderr)
                    self.assertFalse(forbidden.exists())
                    self.assertEqual(list(root.glob(forbidden.name+".tmp.*")),[])
                    self.assertEqual(self.rows(actual,"rs_part_bank_add_chart"),[])
                    CENSORS.append(dict(case=label,bank_begun=bool(self.rows(actual,"rs_part_bank_begin")),
                                        legacy_adds_completed=len(self.rows(actual,"rs_part_bank_add")),
                                        stats_completed=len(self.rows(actual,"rs_part_bank_stats")),admission_published=False))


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
        print(json.dumps(dict(case="part-bank-add-chart-cli",actual_cli_calls=CLI_CALLS,
                              expected_cli_calls=EXPECTED_CLI_CALLS,call_matrix=CALL_MATRIX,censor_prefixes=CENSORS),sort_keys=True),flush=True)
    sys.exit(status)
