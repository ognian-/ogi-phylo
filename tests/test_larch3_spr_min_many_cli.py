#!/usr/bin/env python3
"""Actual fused minimum-view SPR, independent literal DAG and trial oracle."""
import argparse
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

from test_larch3_extract_cli import LIMITS, MIB
from test_sampling_campaign import integer, message, varint, parse_native

PARENTS = (0,1,2,2,3,3,4,4,1,1,10,10)
CHILDREN = (1,2,3,4,5,6,7,8,9,10,3,4)
CLADES = (0,0,0,1,0,1,0,1,1,0,0,1)
WEIGHTS = (-0.,3.,4.,5.,6.,7.,8.,9.,10.,99.,4.,5.)
STATES = ((0,0,0),(0,1,0),(1,1,0),(2,1,0),(2,1,0),
          (0,1,0),(1,1,0),(0,1,0),(1,1,0),(0,1,0),(3,1,0))
ATTEMPTS = ((4,3,1,1),(4,2,2,1),(9,4,2,5),(1,1,1,4))
SOURCES = ((6,6,9,3),(5,5,6,4),(6,9,9,6),(4,6,7,9))
DESTINATIONS = ((3,2,2,5),(1,3,3,1),(8,7,4,9),(8,3,2,4))
SCORES = (3,3,2,3)
OLD_SUMMARY = set(("seed start trials count published reserved_bytes cancelled runtime_workers_requested "
    "runtime_workers_prepared runtime_queue_bytes runtime_stack_bytes runtime_frame_bytes runtime_scope_bytes "
    "runtime_control_bytes runtime_aggregate_reserved_bytes runtime_owned_live_bytes runtime_owned_peak_upper_bound_bytes "
    "runtime_allocations runtime_tracked_copy_bytes runtime_planned_bytes runtime_reserved_bytes runtime_metadata_bytes "
    "runtime_index_bytes runtime_virtual_bytes runtime_prepare_ns search_started search_workers_requested "
    "search_workers_used search_submitted search_succeeded search_failed search_cancelled search_reserved_bytes search_ns "
    "publication_started publication_workers_requested publication_workers_used publication_submitted publication_succeeded "
    "publication_failed publication_cancelled publication_reserved_bytes publication_ns prepare_ns total_ns controller_limit_bytes "
    "controller_current_bytes controller_peak_bytes controller_scratch_peak_bytes controller_allocations controller_tracked_copy_bytes").split())
MINIMUM = set(("source_slot source_generation sample_seed minimum_attempted minimum_prepared minimum_cancelled "
    "minimum_source_nodes minimum_source_edges minimum_mutations minimum_dp_nodes minimum_dp_edges minimum_dp_clades "
    "minimum_payload_bytes minimum_validation_ns minimum_dp_ns minimum_total_ns minimum_budget_current_bytes "
    "minimum_budget_peak_bytes minimum_problem minimum_problem_offset source_prepare_ns sampling_ns native_source_current_bytes "
    "native_controller_current_bytes search_source_current_bytes search_controller_current_bytes publication_source_current_bytes "
    "publication_controller_current_bytes sampling_workers_requested sampling_workers_used sampling_submitted sampling_succeeded "
    "sampling_failed sampling_cancelled sampling_reserved_bytes sampling_owned_live_bytes sampling_owned_peak_upper_bound_bytes "
    "sampling_scratch_peak_upper_bound_bytes sampling_allocations sampling_tracked_copy_bytes sampling_planned_bytes "
    "sampling_runtime_reserved_bytes sampling_metadata_bytes sampling_index_bytes sampling_virtual_bytes sampling_prepare_ns sampling_batch_ns").split())
VIEW = set(("id source status problem problem_offset selected_nodes selected_edges selected_mutations selected_alleles "
    "clades choice_groups rng_draws source_edges_examined selection_signature workspace_bytes payload_copied_bytes plan_ns emit_ns "
    "genome_ns finalize_ns sampling_ns validation_nodes validation_edges validation_clades validation_leaves semantics_ns embedding_ns "
    "validation_ns retained_bytes").split())


def fixture_bytes():
    """Two literal 10N/9E/8-record minima; initial Fitch3/UA1, one prescribed improvement to2."""
    result = message(3,b"ref\0clip")+message(4,b"AAA")
    for edge,(parent,child,clade,weight) in enumerate(zip(PARENTS,CHILDREN,CLADES,WEIGHTS)):
        record = integer(1,1000+17*edge)+integer(2,parent)+integer(3,clade)+integer(4,child)
        for position,(before,after) in enumerate(zip(STATES[parent],STATES[child]),1):
            if before!=after:
                record += message(5,integer(1,position)+integer(2,before)+message(3,varint(after)))
        result += message(1,record+varint(6<<3|5)+struct.pack("<f",weight))
    for node in range(11):
        result += message(2,integer(1,node)+(message(2,bytes([ord('a')+node-5])) if 5<=node<10 else b""))
    return result


class MinimumSprCli(unittest.TestCase):
    processes = 0

    @classmethod
    def tearDownClass(cls):
        print(f"spr_min_many_cli actual_subprocesses={cls.processes}")

    def invoke(self,source="",flags=()):
        type(self).processes += 1
        return subprocess.run([str(OPTIONS.larch3),*LIMITS,*flags],input=source,text=True,capture_output=True,timeout=45)

    @staticmethod
    def rows(actual,tag):
        return [dict(part.split("=",1) for part in line.split() if "=" in part)
                for line in actual.stdout.splitlines() if line.split() and line.split()[0]==tag]

    def test_exact_minimum_views_accepted_rollback_trajectory_owned_control_and_source_free_P1_P4(self):
        self.assertEqual((len(OLD_SUMMARY),len(MINIMUM),len(VIEW)),(51,47,29))
        with tempfile.TemporaryDirectory(prefix="ogi-spr-min-cli-science-") as temporary:
            root = Path(temporary)
            path = root/"source.pb"
            path.write_bytes(fixture_bytes())
            original = parse_native(path)
            self.assertEqual((len(original["nodes"]),len(original["edges"])),(11,12))
            self.assertEqual(sum(len(e["mutations"]) for e in original["edges"]),11)
            for storage,workers in (("chain",1),("cdra",4)):
                with self.subTest(storage=storage,workers=workers):
                    outputs = {f"{prefix}_{i}":root/f"{storage}-{prefix}-{i}.pb" for prefix in ("baseline","fused") for i in range(4)}
                    source = (f'load(source,"{path}");\nsample_min_many(owned,source,1979,12,4);\n'
                        'spr(baseline,2718,12,4,owned_0,owned_1,owned_2,owned_3);\n'
                        'spr_min_many(/* whole command spans submissions */fused,source,\n1979,2718,12,4,4);\n'
                        'objects; drop(owned_0); drop(owned_1); drop(owned_2); drop(owned_3); drop(source);\n'
                        'validate(fused_0,fused_1,fused_2,fused_3); validate(baseline_0,baseline_1,baseline_2,baseline_3); objects;\n')
                    for name,saved in outputs.items():
                        source += f'save({name},"{saved}"); drop({name});\n'
                    actual = self.invoke(source+'objects; quit;\n',("--storage",storage,"--workers",str(workers),"--aggregate-bytes",str(768*MIB),"--max-search-nodes","10","--max-search-leaves","5"))
                    self.assertEqual((actual.returncode,actual.stderr),(0,""),actual.stderr)
                    new,old = self.rows(actual,"spr_min_many"),self.rows(actual,"spr")
                    self.assertEqual((len(new),len(old)),(1,1))
                    self.assertEqual(set(old[0]),OLD_SUMMARY)
                    self.assertEqual(set(new[0]),OLD_SUMMARY|MINIMUM)
                    for key,value in dict(sample_seed="1979",seed="2718",start="12",trials="4",count="4",published="4",minimum_attempted="1",minimum_prepared="1",minimum_cancelled="0",minimum_source_nodes="11",minimum_source_edges="12",minimum_mutations="8",minimum_dp_nodes="11",minimum_dp_edges="12",minimum_dp_clades="11",minimum_payload_bytes="88",minimum_problem="0",controller_current_bytes="0",sampling_submitted="4",sampling_succeeded="4",sampling_failed="0",sampling_cancelled="0",sampling_workers_requested=str(workers),sampling_workers_used=str(workers),search_succeeded="4",publication_succeeded="4").items():
                        self.assertEqual(new[0][key],value,key)
                    views,jobs,trials = (self.rows(actual,tag) for tag in ("spr_min_view","spr_min_job","spr_min_trial"))
                    oldjobs,oldtrials = self.rows(actual,"spr_job"),self.rows(actual,"spr_trial")
                    self.assertEqual((len(views),len(jobs),len(trials),len(oldjobs),len(oldtrials)),(4,4,16,4,16))
                    retained = 0
                    for i,(view,job,control) in enumerate(zip(views,jobs,oldjobs)):
                        self.assertEqual(set(view),VIEW)
                        self.assertEqual(len(job),142)
                        self.assertEqual(set(job),set(control))
                        for key,value in dict(id=str(12+i),status="2",problem="0",selected_nodes="10",selected_edges="9",selected_mutations="8",selected_alleles="8",clades="9",choice_groups="1",rng_draws="1",source_edges_examined="10",payload_copied_bytes="0",validation_nodes="10",validation_edges="9",validation_leaves="5").items():
                            self.assertEqual(view[key],value,key)
                        retained += int(view["retained_bytes"])
                        self.assertGreater(int(view["retained_bytes"]),0)
                        for key,value in dict(initial_score="3",initial_ua_score="1",final_score=str(SCORES[i]),final_ua_score="1",completed_trials="4",accepted=str(int(i==2)),ties="1" if i==2 else "4",worse="2" if i==2 else "0",query_count="5",assigned_mutations=str(SCORES[i]),assigned_alleles=str(SCORES[i]),validation_score=str(SCORES[i]),validation_ua_score="1",working_current_bytes="0").items():
                            self.assertEqual(job[key],value,key)
                            self.assertEqual(control[key],value,key)
                        for t in range(4):
                            trial,prior = trials[4*i+t],oldtrials[4*i+t]
                            self.assertEqual(len(trial),68)
                            self.assertEqual(set(trial),set(prior))
                            accepted = i==2 and t==1
                            for key,value in dict(id=str(12+i),trial=str(t),attempts=str(ATTEMPTS[i][t]),src=str(SOURCES[i][t]),dst=str(DESTINATIONS[i][t]),candidate_score="2" if accepted else "3",candidate_ua_score="1",accepted=str(int(accepted))).items():
                                self.assertEqual(trial[key],value,key)
                                self.assertEqual(prior[key],value,key)
                            for key in ("state_before","state_after","old_parent","old_destination_parent","new_parent","bridge_child","removed_count","new_count","suppressed","node_slots","edge_slots","retained_nodes","retained_edges"):
                                self.assertEqual(trial[key],prior[key],key)
                        self.assertEqual(outputs[f"baseline_{i}"].read_bytes(),outputs[f"fused_{i}"].read_bytes())
                        saved = parse_native(outputs[f"fused_{i}"])
                        self.assertEqual((len(saved["nodes"]),len(saved["edges"])),(10,9))
                        self.assertEqual(sum(len(e["mutations"]) for e in saved["edges"]),SCORES[i])
                        self.assertEqual({name:saved["states"][node] for node,name in saved["nodes"].items() if name is not None},{b"a":(0,1,0),b"b":(1,1,0),b"c":(0,1,0),b"d":(1,1,0),b"e":(0,1,0)})
                    self.assertEqual(int(new[0]["sampling_owned_live_bytes"]),int(new[0]["native_source_current_bytes"])+int(new[0]["native_controller_current_bytes"])+retained)
                    self.assertEqual([row["graphs"] for row in self.rows(actual,"objects")],["13","8","0"])

    def test_check_only_exact_literals_arity_and_no_file_effects(self):
        with tempfile.TemporaryDirectory(prefix="ogi-spr-min-cli-check-") as temporary:
            root = Path(temporary)
            script = root/"program.l3"
            script.write_text('load(source,"must-not-open.pb"); spr_min_many(out,source,1979,2718,12,4,4);\n')
            actual = self.invoke(flags=("--script",str(script),"--script-mode","submission","--check"))
            self.assertEqual((actual.returncode,actual.stderr),(0,""),actual.stderr)
            for command in ("spr_min_many(out,source,1979,2718,12,4);", "spr_min_many(out,source,1979,2718,12,4,4,1);",
                    "spr_min_many(out,source,-1,2718,12,4,4);", "spr_min_many(out,source,1970+9,2718,12,4,4);",
                    "spr_min_many(out,source,seed,2718,12,4,4);", "spr_min_many(out,source,1979,2718,18446744073709551616,1,4);",
                    "spr_min_many(out,source,1979,2718,18446744073709551615,2,4);", "spr_min_many(out,source,1979,2718,12,0,4);",
                    "spr_min_many(out,source,1979,2718,12,4,9);"):
                script.write_text('load(source,"must-not-open.pb"); const seed=1979;\n'+command+'\n')
                actual = self.invoke(flags=("--script",str(script),"--script-mode","submission","--check"))
                self.assertEqual(actual.returncode,1,command)
                self.assertEqual(actual.stdout,"")
                self.assertNotIn("cannot open",actual.stderr)

    def test_failed_suffix_and_quota_never_publish_and_repeated_prefix_is_sticky(self):
        with tempfile.TemporaryDirectory(prefix="ogi-spr-min-cli-fail-") as temporary:
            root = Path(temporary)
            path,never = root/"source.pb",root/"never.pb"
            path.write_bytes(fixture_bytes())
            for prefix,command,flags,committed in (("","spr_min_many(out,missing,1979,2718,12,1,4);",(),1),
                    ("","spr_min_many(out,source,1979,2718,12,1,4);",("--aggregate-bytes",str(136*MIB-1)),1),
                    ('spr_min_many(out,source,1979,2718,12,1,4);\n',"spr_min_many(out,source,1979,2718,12,1,4);",(),2)):
                actual = self.invoke(f'load(source,"{path}");\n'+prefix+command+f' save(source,"{never}");\n',flags)
                self.assertEqual(actual.returncode,1,actual.stderr)
                self.assertIn(f"committed_commands={committed};",actual.stderr)
                self.assertEqual(len(self.rows(actual,"spr_min_many")),int(bool(prefix)))
                self.assertFalse(never.exists())
                self.assertNotIn("ownership imbalance",actual.stderr)

    def test_NeedInput_then_closed_output_commits_whole_batch_once_without_suffix(self):
        with tempfile.TemporaryDirectory(prefix="ogi-spr-min-cli-output-") as temporary:
            root = Path(temporary)
            path,never = root/"source.pb",root/"never.pb"
            path.write_bytes(fixture_bytes())
            type(self).processes += 1
            process = subprocess.Popen([str(OPTIONS.larch3),*LIMITS],stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True,restore_signals=False)
            try:
                process.stdin.write(f'load(source,"{path}");\n')
                process.stdin.flush()
                self.assertTrue(process.stdout.readline().startswith("loaded source "))
                process.stdin.write("spr_min_many(out,source,1979,\n")
                process.stdin.flush()
                process.stdout.close()
                process.stdout = None
                process.stdin.write(f'2718,12,2,4); save(source,"{never}");\n')
                process.stdin.close()
                process.stdin = None
                _,errors = process.communicate(timeout=45)
                self.assertEqual(process.returncode,1,errors)
                self.assertIn("committed_commands=2;",errors)
                self.assertIn("command output failed",errors)
                self.assertFalse(never.exists())
                self.assertNotIn("ownership imbalance",errors)
            finally:
                if process.poll() is None:
                    process.kill()
                    process.communicate()


if __name__=="__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--larch3",type=Path,required=True)
    OPTIONS,remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0],*remaining])
