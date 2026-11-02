#!/usr/bin/env python3
"""Unscored fixed-carrier stream, atomic publication and explicit continuation."""
import argparse
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

import rs_part_bank_accumulate_oracle as literal

MIB = 1 << 20
LIMITS = ("--memory-bytes",str(64*MIB),"--aggregate-bytes",str(512*MIB),
          "--controller-bytes",str(32*MIB),"--score-bytes",str(16*MIB),
          "--output-bytes",str(16*MIB),"--merge-bytes",str(32*MIB),
          "--seed-bytes",str(16*MIB),"--working-bytes",str(16*MIB),
          "--max-node-site-work","1000000000","--tile-sites","3")
CALL_MATRIX = {"singleton_strict_partitioned_snapshots_continuation_reload":6,
               "two_actual_loci":1,"zero_noeligible_raw_rejection_and_duplicates":1,
               "completed_rejection_then_admission":1,"fatal_after_private_addition":1,
               "malformed_arity_expression_draws_bands":7,"unknown_bank":1,"early_caps":2}
EXPECTED_CLI_CALLS = sum(CALL_MATRIX.values())
CLI_CALLS = 0
CLI_RETURNED = 0
CLI_VERIFIED = set()
CENSORS = []
ORACLE_REPORT = None


def invoke(program,flags=()):
    global CLI_CALLS,CLI_RETURNED
    CLI_CALLS += 1
    print(f"bank_accumulate_cli_attempt={CLI_CALLS}",flush=True)
    result = subprocess.run([str(OPTIONS.larch3),*LIMITS,*flags],input=program,text=True,
                            capture_output=True,timeout=90)
    result.cli_attempt = CLI_CALLS
    CLI_RETURNED += 1
    print(f"bank_accumulate_cli_returned={CLI_CALLS} exit={result.returncode}",flush=True)
    return result


def verified(actual):
    assert actual.cli_attempt not in CLI_VERIFIED
    CLI_VERIFIED.add(actual.cli_attempt)
    print(f"bank_accumulate_cli_verified={actual.cli_attempt}",flush=True)


def load(path,name):
    return f'load(raw,"{path}");rs_fold_input({name},raw);drop(raw);'


def input_file(root,data):
    path = root/(data["kind"]+".pb")
    path.write_bytes(literal.whole.wire.encode(data["tree"],data["masks"]))
    return path


def begin(path,data,mode="partitioned"):
    policy = ",partitioned" if mode == "partitioned" else ""
    return load(path,"carrier")+f'rs_part_bank_begin(bank,carrier,clade("{data["anchor"]}",{data["primary_size"]}){policy});rs_drop(carrier);'


def accumulate(seed,loci,draws,band):
    return f'rs_part_bank_accumulate(bank,{seed},{loci},{draws},{band[0]},{band[1]});'


class AccumulateCli(unittest.TestCase):
    @staticmethod
    def rows(actual,tag,name="bank"):
        start = tag+" "+(name+" " if name is not None else "")
        result = []
        for line in actual.stdout.splitlines():
            if line.startswith(start):
                pairs = [word.split("=",1) for word in line.split() if "=" in word]
                if len(pairs) != len({key for key,_ in pairs}):
                    raise AssertionError("duplicate output key: "+line)
                result.append(dict(pairs))
        return result

    def one(self,actual,tag,name="bank"):
        rows = self.rows(actual,tag,name)
        self.assertEqual(len(rows),1,actual.stdout+actual.stderr)
        return rows[0]

    def empty(self,actual):
        self.assertEqual((actual.returncode,actual.stderr),(0,""),actual.stdout)
        row = self.rows(actual,"objects",None)[-1]
        for key in ("graphs","folds","has_part_bank","private_owned_bytes","private_reserved_bytes"):
            self.assertEqual(row[key],"0",(key,row))

    def scores(self,actual,wanted):
        self.assertEqual([(row["total"],row["ua"]) for row in self.rows(actual,"rs_score",None)],
                         [(str(total),str(ua)) for total,ua in wanted])

    def batches(self,actual,data,models):
        summaries = self.rows(actual,"rs_part_bank_accumulate")
        loci = self.rows(actual,"rs_part_bank_accumulate_locus")
        proposals = self.rows(actual,"rs_part_bank_accumulate_proposal")
        self.assertEqual(len(summaries),len(models),actual.stdout+actual.stderr)
        locus_at = proposal_at = 0
        for row,truth in zip(summaries,models):
            observed_loci = loci[locus_at:locus_at+len(truth["loci"])]
            observed_proposals = proposals[proposal_at:proposal_at+len(truth["proposals"])]
            locus_at += len(truth["loci"])
            proposal_at += len(truth["proposals"])
            product = truth["max_loci"]*truth["draws"]
            expected = dict(scope="fixed_carrier_same_band_sampled_accumulation",bound_authority="none",
                            min_leaves=str(truth["band"][0]),max_leaves=str(truth["band"][1]),
                            max_loci=str(truth["max_loci"]),draws_per_locus=str(truth["draws"]),requested_proposals_available=str(int(product <= literal.MAX64)),
                            before_version=str(len(truth["before"])),after_version=str(len(truth["after"])),
                            before_donors=str(len(truth["before"])-1),after_donors=str(len(truth["after"])-1),
                            before_primary_derivations=str(truth["initial_primary"]),after_primary_derivations=str(truth["final_primary"]),
                            loci_attempted=str(len(truth["loci"])),loci_completed=str(truth["loci_completed"]),
                            draws_attempted=str(len(truth["proposals"])),proposals_completed=str(truth["proposals_completed"]),
                            materialized=str(truth["materialized"]),admissible=str(truth["admissible"]),rejected=str(truth["rejected"]),
                            duplicates=str(truth["duplicates"]),sources_staged=str(truth["sources_staged"]),sources_published=str(truth["sources_published"]),
                            primary_changes=str(truth["primary_changes"]),source_added=str(int(truth["sources_published"] > 0)),
                            primary_changed=str(int(truth["final_primary"] != truth["initial_primary"])),
                            initial_rng_state=str(truth["seed"]),attempted_rng_state=str(truth["attempted_rng_state"]),
                            next_rng_state=str(truth["next_rng_state"]),next_rng_available=str(int(truth["completed"])),rng_draws=str(truth["rng_draws"]),
                            attempted="1",completed=str(int(truth["completed"])),published=str(int(truth["published"])),
                            no_eligible_loci=str(int(truth["stop"] == "no_eligible")),cancelled="0",locus_rows=str(len(truth["loci"])),
                            proposal_rows=str(len(truth["proposals"])),trace_completed=str(int(truth["completed"])))
            if product <= literal.MAX64:
                expected["requested_proposals"] = str(product)
            if truth["completed"]:
                expected.update(status="complete",stop=truth["stop"])
            else:
                self.assertNotEqual(row["status"],"complete")
                self.assertNotIn(row["stop"],("none","locus_limit","no_eligible"))
            for key,value in expected.items():
                self.assertEqual(row[key],value,(key,row))
            for first,second in (("before_anchor","after_anchor"),("before_cursor_available","after_cursor_available"),
                                 ("before_cursor_next_rng","after_cursor_next_rng"),("before_lineage_rounds","after_lineage_rounds")):
                self.assertEqual(row[first],row[second],(first,row))
            self.assertEqual(len(observed_loci),len(truth["loci"]))
            for item,wanted in zip(observed_loci,truth["loci"]):
                for key,value in wanted.items():
                    if key in ("ordinal","eligible_loci","selected_ordinal","cut","part_leaves","child0_leaves","child1_leaves",
                               "initial_rng_state","final_rng_state","rng_draws","first_proposal","proposals_attempted","proposals_completed",
                               "attempted","completed","selected","no_eligible","cancelled"):
                        self.assertEqual(item[key],str(int(value)),(key,item))
                self.assertGreater(int(item["selection_work"]),0)
            self.assertEqual(len(observed_proposals),len(truth["proposals"]))
            for item,wanted in zip(observed_proposals,truth["proposals"]):
                for key,value in wanted.items():
                    if key != "tree":
                        self.assertEqual(item[key],str(int(value)),(key,item))
                self.assertGreater(int(item["generation_work"]),0)
                if wanted["materialized"]:
                    self.assertGreater(int(item["inspection_work"]),0)
                for forbidden in ("total","ua","score","verified","upper_bound","winner"):
                    self.assertNotIn(forbidden,item)
            self.assertEqual(int(row["rng_draws"]),sum(int(item["rng_draws"]) for item in observed_loci))
            self.assertEqual(int(row["selection_work"]),sum(int(item["selection_work"]) for item in observed_loci))
            for total,part in (("proposal_work","generation_work"),("inspection_work","inspection_work"),("stage_work","stage_work")):
                self.assertEqual(int(row[total]),sum(int(item[part]) for item in observed_proposals),(total,row))
            self.assertEqual(int(row["work"]),sum(int(row[key]) for key in
                             ("control_work","selection_work","proposal_work","inspection_work","stage_work")))
            for latest,total in (("last_selection_work","selection_work"),("last_proposal_work","proposal_work"),
                                 ("last_inspection_work","inspection_work"),("last_preparation_work","stage_work")):
                self.assertLessEqual(int(row[latest]),int(row[total]))
            for forbidden in ("total","ua","score","upper_bound","lower_bound","winner","optimal"):
                self.assertNotIn(forbidden,row)
        self.assertEqual(locus_at,len(loci))
        self.assertEqual(proposal_at,len(proposals))

    def optimizer(self,actual,data,contributors):
        family = literal.Family(data,contributors)
        truth = literal.search.run(family,10000,64)
        row = self.one(actual,"rs_chart_optimize","owned")
        value = truth["verification"]
        expected = dict(status="complete",outcome="complete",stop=truth["stop"],completed="1",optimal="1",verified="1",witness_verified="1",
                        total=str(value["total"]),ua=str(value["ua"]),upper_bound=str(value["total"]),lower_bound=str(value["total"]),
                        parts=str(len(family.parts)),derivations=str(len(family.rows)),initial_relaxed_lower_bound=str(family.initial_lower),
                        initial_upper_bound=str(family.identity["total"]),seed_total=str(family.identity["total"]),seed_ua=str(family.identity["ua"]),
                        seed_score_attempts="1",seed_scores_completed="1",whole_score_attempts=str(truth["witness_attempts"]),
                        whole_scores_completed=str(truth["witness_attempts"]),bank_donors=str(len(contributors)-1))
        for key,value in expected.items():
            self.assertEqual(row[key],value,(key,row))
        return truth

    def point(self,path,data,truth):
        tree,masks = literal.whole.wire.decode(path.read_bytes())
        self.assertEqual((tree,masks),(truth["tree"],data["masks"]))
        self.assertEqual(literal.whole.score(tree,masks),truth["verification"])

    def test_singleton_persistence_and_explicit_continuation(self):
        seed = ORACLE_REPORT["structural_seeds"]["single"]
        data = literal.fixture()
        for mode,backend in (("strict","chain"),("partitioned","cdra")):
            with self.subTest(mode=mode,backend=backend), tempfile.TemporaryDirectory(prefix="ogi-accumulate-stream-") as directory:
                root = Path(directory)
                path = input_file(root,data)
                joint = literal.model(data,seed,2,1,mode)
                repeat = literal.model(data,seed,2,1,mode,contributors=joint["after"])
                prefix = literal.model(data,seed,1,1,mode)
                tail = literal.model(data,prefix["next_rng_state"],1,1,mode,contributors=prefix["after"])
                saved,partial,again = root/"joint.bank",root/"prefix.bank",root/"continued.bank"
                first,second = root/"first.pb",root/"second.pb"
                program = begin(path,data,mode)+f'const seed={seed};const count=1+1;const draws=0+1;const lo=3+3;const hi=lo+0;'
                program += 'rs_part_bank_accumulate(bank,seed+0,count+0,draws+0,lo+0,hi+0);'
                program += accumulate(seed,2,1,data["band"])
                program += f'rs_part_bank_checkpoint(bank,"{saved}");rs_chart_optimize(owned,bank,6,6,10000,64);rs_part_bank_retire(bank);'
                program += f'rs_score(owned);rs_checkpoint(owned,"{first}");rs_drop(owned);'
                program += begin(path,data,mode)+accumulate(seed,1,1,data["band"])
                program += f'rs_part_bank_checkpoint(bank,"{partial}");rs_part_bank_retire(bank);objects;'
                produced = invoke(program,("--storage",backend))
                self.empty(produced)
                self.batches(produced,data,(joint,repeat,prefix))
                truth = self.optimizer(produced,data,joint["after"])
                self.scores(produced,[(truth["verification"]["total"],truth["verification"]["ua"])])
                self.point(first,data,truth)
                literal.verify_bank(saved.read_bytes(),data,joint["after"],mode)
                literal.verify_bank(partial.read_bytes(),data,prefix["after"],mode)
                verified(produced)
                restored_program = f'rs_part_bank_restore(bank,"{partial}");'+accumulate(prefix["next_rng_state"],1,1,data["band"])
                restored_program += f'rs_part_bank_checkpoint(bank,"{again}");rs_chart_optimize(owned,bank,6,6,10000,64);rs_part_bank_retire(bank);'
                restored_program += f'rs_score(owned);rs_checkpoint(owned,"{second}");rs_drop(owned);objects;'
                restored = invoke(restored_program,("--storage",backend))
                self.empty(restored)
                self.batches(restored,data,(tail,))
                truth = self.optimizer(restored,data,tail["after"])
                self.scores(restored,[(truth["verification"]["total"],truth["verification"]["ua"])])
                self.point(second,data,truth)
                self.assertEqual(again.read_bytes(),saved.read_bytes())
                literal.verify_bank(again.read_bytes(),data,tail["after"],mode)
                verified(restored)
                fresh = invoke(load(first,"one")+'rs_score(one);rs_drop(one);'+load(second,"two")+'rs_score(two);rs_drop(two);objects;',
                               ("--storage",backend))
                self.empty(fresh)
                self.scores(fresh,[(truth["verification"]["total"],truth["verification"]["ua"])]*2)
                verified(fresh)

    def test_two_actual_loci(self):
        data = literal.fixture("two")
        seed = ORACLE_REPORT["structural_seeds"]["two"]
        truth = literal.model(data,seed,2,1)
        with tempfile.TemporaryDirectory(prefix="ogi-accumulate-two-") as directory:
            root = Path(directory)
            saved,owned = root/"two.bank",root/"two-owned.pb"
            program = begin(input_file(root,data),data)+accumulate(seed,2,1,data["band"])
            program += f'rs_part_bank_checkpoint(bank,"{saved}");rs_chart_bounds(control,bank,6,6);rs_drop(control);'
            program += f'rs_chart_optimize(owned,bank,6,6,10000,64);rs_part_bank_retire(bank);rs_score(owned);rs_checkpoint(owned,"{owned}");rs_drop(owned);objects;'
            actual = invoke(program,("--storage","cdra"))
            self.empty(actual)
            self.batches(actual,data,(truth,))
            literal.verify_bank(saved.read_bytes(),data,truth["after"],"partitioned")
            result = self.optimizer(actual,data,truth["after"])
            self.point(owned,data,result)
            self.scores(actual,[(result["verification"]["total"],result["verification"]["ua"])])
            verified(actual)

    def test_zero_noeligible_rejection_rng_and_replay(self):
        data = literal.fixture()
        seed = literal.sampled.REJECTION_SEED
        zero = literal.model(data,123,0,1)
        empty = literal.model(data,123,3,1,band=(100,100))
        generated = literal.model(data,seed,1,1)
        repeated = literal.model(data,seed,1,1,contributors=generated["after"])
        with tempfile.TemporaryDirectory(prefix="ogi-accumulate-controls-") as directory:
            program = begin(input_file(Path(directory),data),data)
            program += accumulate(123,0,1,(6,6))+accumulate(123,3,1,(100,100))
            program += accumulate(seed,1,1,(6,6))+accumulate(seed,1,1,(6,6))+'rs_part_bank_retire(bank);objects;'
            actual = invoke(program)
            self.empty(actual)
            self.batches(actual,data,(zero,empty,generated,repeated))
            verified(actual)

    def test_completed_structural_rejection_then_admit(self):
        data = literal.fixture("reject")
        seed = ORACLE_REPORT["structural_seeds"]["reject"]
        truth = literal.model(data,seed,1,2)
        with tempfile.TemporaryDirectory(prefix="ogi-accumulate-filter-") as directory:
            root = Path(directory)
            saved,owned = root/"filter.bank",root/"filter.pb"
            program = begin(input_file(root,data),data)+accumulate(seed,1,2,data["band"])
            program += f'rs_part_bank_checkpoint(bank,"{saved}");rs_chart_optimize(owned,bank,6,14,10000,64);rs_part_bank_retire(bank);'
            program += f'rs_score(owned);rs_checkpoint(owned,"{owned}");rs_drop(owned);objects;'
            actual = invoke(program)
            self.empty(actual)
            self.batches(actual,data,(truth,))
            literal.verify_bank(saved.read_bytes(),data,truth["after"],"partitioned")
            result = self.optimizer(actual,data,truth["after"])
            self.point(owned,data,result)
            self.scores(actual,[(result["verification"]["total"],result["verification"]["ua"])])
            verified(actual)

    def test_atomic_failure_after_private_addition(self):
        data = literal.fixture("two")
        seed = ORACLE_REPORT["structural_seeds"]["two"]
        truth = literal.model(data,seed,2,1,mode="strict")
        with tempfile.TemporaryDirectory(prefix="ogi-accumulate-rollback-") as directory:
            root = Path(directory)
            saved,forbidden = root/"before.bank",root/"must-not-publish.bank"
            program = begin(input_file(root,data),data,"strict")+f'rs_part_bank_checkpoint(bank,"{saved}");'
            program += accumulate(seed,2,1,data["band"])+f'rs_part_bank_checkpoint(bank,"{forbidden}");'
            actual = invoke(program)
            self.assertEqual(actual.returncode,1,actual.stdout+actual.stderr)
            self.assertTrue(actual.stderr)
            self.batches(actual,data,(truth,))
            self.assertFalse(forbidden.exists())
            literal.verify_bank(saved.read_bytes(),data,(data["tree"],),"strict")
            for problem in ("ownership imbalance","AddressSanitizer","runtime error:"):
                self.assertNotIn(problem,actual.stderr)
            verified(actual)

    def test_invalid_and_early_censors(self):
        data = literal.fixture()
        with tempfile.TemporaryDirectory(prefix="ogi-accumulate-denied-") as directory:
            root = Path(directory)
            prefix = begin(input_file(root,data),data)
            cases = [("short",'rs_part_bank_accumulate(bank,1,2,1,6);',()),
                     ("long",'rs_part_bank_accumulate(bank,1,2,1,6,6,6);',()),
                     ("expression",'rs_part_bank_accumulate(bank,1+,2,1,6,6);',()),
                     ("zero-draws",'rs_part_bank_accumulate(bank,1,2,0,6,6);',()),
                     ("large-draws",'rs_part_bank_accumulate(bank,1,2,65,6,6);',()),
                     ("zero-band",'rs_part_bank_accumulate(bank,1,2,1,0,6);',()),
                     ("inverted-band",'rs_part_bank_accumulate(bank,1,2,1,6,5);',()),
                     ("unknown",'rs_part_bank_accumulate(absent,1,2,1,6,6);',()),
                     ("work-cap",'rs_part_bank_accumulate(bank,1,2,1,6,6);',("--max-node-site-work","1")),
                     ("output-cap",'rs_part_bank_accumulate(bank,1,2,1,6,6);',("--output-bytes","1"))]
            for label,item,flags in cases:
                with self.subTest(case=label):
                    forbidden = root/(label+".bank")
                    actual = invoke(prefix+item+f'rs_part_bank_checkpoint(bank,"{forbidden}");',flags)
                    self.assertEqual(actual.returncode,1,actual.stdout+actual.stderr)
                    self.assertTrue(actual.stderr)
                    for problem in ("ownership imbalance","AddressSanitizer","runtime error:"):
                        self.assertNotIn(problem,actual.stderr)
                    self.assertFalse(forbidden.exists())
                    self.assertEqual(list(root.glob(forbidden.name+".tmp.*")),[])
                    summaries = self.rows(actual,"rs_part_bank_accumulate")
                    for row in summaries:
                        self.assertEqual((row["completed"],row["published"],row["next_rng_available"]),("0","0","0"))
                    CENSORS.append(dict(case=label,bank_begun=bool(self.rows(actual,"rs_part_bank_begin")),
                                        batch_reports=len(summaries),locus_rows=len(self.rows(actual,"rs_part_bank_accumulate_locus")),
                                        proposal_rows=len(self.rows(actual,"rs_part_bank_accumulate_proposal"))))
                    verified(actual)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--larch3",type=Path,required=True)
    OPTIONS = parser.parse_args()
    status = 1
    try:
        ORACLE_REPORT = literal.verify_literals()
        print(json.dumps(dict(case="accumulate-structural-oracle-choices",**ORACLE_REPORT),sort_keys=True),flush=True)
        result = unittest.main(argv=[sys.argv[0]],exit=False).result
        status = 0 if result.wasSuccessful() and CLI_CALLS == CLI_RETURNED == len(CLI_VERIFIED) == EXPECTED_CLI_CALLS else 1
    finally:
        print(json.dumps(dict(case="part-bank-accumulate-cli",actual_cli_calls=CLI_CALLS,
                              actual_cli_returned=CLI_RETURNED,actual_cli_verified=len(CLI_VERIFIED),
                              expected_cli_calls=EXPECTED_CLI_CALLS,call_matrix=CALL_MATRIX,
                              structural_oracle=ORACLE_REPORT,censor_prefixes=CENSORS),sort_keys=True),flush=True)
    sys.exit(status)
