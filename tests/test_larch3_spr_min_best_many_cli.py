#!/usr/bin/env python3
"""Actual complete radius-best command with a literal alternative DAG oracle."""
import argparse
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

from test_larch3_extract_cli import LIMITS, MIB
from test_sampling_campaign import integer, message, varint, parse_native
from test_larch3_spr_min_many_cli import OLD_SUMMARY, MINIMUM, VIEW

SUMMARY = (OLD_SUMMARY-{"seed","trials"})|{"radius","pair_cap"}|MINIMUM


def fixture_bytes():
    """XA costs2 and XB3; the UNIQUE minimum embedding has the prescribed eight pairs."""
    parents = (0,1,1,2,2,1,6,6)
    children = (1,2,3,4,5,6,4,5)
    clades = (0,0,1,0,1,0,0,1)
    states = (0,0,0,1,0,1,1)
    weights = (-0.,13.,3.,17.,19.,31.,37.,41.)
    result = message(3,b"literal-radius-best")+message(4,b"A")
    for index,(parent,child,clade,weight) in enumerate(zip(parents,children,clades,weights)):
        edge = integer(1,70000+index)+integer(2,9000+parent)+integer(3,clade)+integer(4,9000+child)
        if states[parent]!=states[child]:
            edge += message(5,integer(1,1)+integer(2,states[parent])+message(3,varint(states[child])))
        result += message(1,edge+varint(6<<3|5)+struct.pack("<f",weight))
    for node in range(7):
        result += message(2,integer(1,9000+node)+(message(2,{3:b"c",4:b"a",5:b"b"}[node]) if node in (3,4,5) else b""))
    return result


def proper_clades(graph):
    children = {node:[] for node in graph["nodes"]}
    for edge in graph["edges"]:
        children[edge[2]].append(edge[4])
    def leaves(node):
        if not children[node]:
            return frozenset((graph["nodes"][node],))
        result = frozenset().union(*(leaves(child) for child in children[node]))
        if 1<len(result)<3:
            found.add(result)
        return result
    found = set()
    leaves(graph["root"])
    return found


class RadiusBestCli(unittest.TestCase):
    processes = 0

    @classmethod
    def tearDownClass(cls):
        print(f"spr_min_best_many_cli actual_subprocesses={cls.processes}")

    def invoke(self,source="",flags=()):
        type(self).processes += 1
        return subprocess.run([str(OPTIONS.larch3),*LIMITS,*flags],input=source,text=True,capture_output=True,timeout=45)

    @staticmethod
    def rows(actual,tag):
        return [dict(part.split("=",1) for part in line.split() if "=" in part)
                for line in actual.stdout.splitlines() if line.split() and line.split()[0]==tag]

    def test_complete_noop_and_best_winner_fixed_counts_source_free_partition_and_assignment_P1_P4(self):
        self.assertEqual((len(SUMMARY),len(VIEW)),(98,29))
        with tempfile.TemporaryDirectory(prefix="ogi-radius-best-cli-science-") as temporary:
            root = Path(temporary)
            source_path = root/"source.pb"
            source_path.write_bytes(fixture_bytes())
            original = parse_native(source_path)
            self.assertEqual((len(original["nodes"]),len(original["edges"])),(7,8))
            self.assertEqual(sum(len(e["mutations"]) for e in original["edges"]),4)
            for storage,workers in (("chain",1),("cdra",4)):
                with self.subTest(storage=storage,workers=workers):
                    outputs = {f"{prefix}_{i}":root/f"{storage}-{prefix}-{i}.pb" for prefix,count in (("local",2),("best",4)) for i in range(count)}
                    source = (f'load(source,"{source_path}");\n'
                        'spr_min_best_many(local,source,1979,12,2,1,4);\n'
                        'spr_min_best_many(/* split submission */best,source,\n1979,12,4,2,8);\n'
                        'objects; drop(source); validate(local_0,local_1); validate(best_0,best_1,best_2,best_3); objects;\n')
                    for name,path in outputs.items():
                        source += f'save({name},"{path}"); drop({name});\n'
                    actual = self.invoke(source+'objects; quit;\n',("--storage",storage,"--workers",str(workers),"--max-search-nodes","6","--max-search-leaves","3"))
                    self.assertEqual((actual.returncode,actual.stderr),(0,""),actual.stderr)
                    batches,views,jobs = (self.rows(actual,tag) for tag in ("spr_min_best_many","spr_min_best_view","spr_min_best_job"))
                    self.assertEqual((len(batches),len(views),len(jobs)),(2,6,6))
                    self.assertEqual(self.rows(actual,"spr_min_best_candidate"),[])
                    self.assertEqual(self.rows(actual,"spr_min_best_trial"),[])
                    self.assertEqual([r["graphs"] for r in self.rows(actual,"objects")],["7","6","0"])
                    for index,batch in enumerate(batches):
                        self.assertEqual(set(batch),SUMMARY)
                        count = 2 if index==0 else 4
                        for key,value in dict(sample_seed="1979",start="12",count=str(count),published=str(count),radius=str(index+1),pair_cap="4" if index==0 else "8",minimum_attempted="1",minimum_prepared="1",minimum_source_nodes="7",minimum_source_edges="8",minimum_mutations="2",minimum_dp_nodes="7",minimum_dp_edges="8",minimum_dp_clades="7",minimum_payload_bytes="56",minimum_problem="0",minimum_cancelled="0",sampling_succeeded=str(count),sampling_failed="0",search_succeeded=str(count),search_failed="0",publication_succeeded=str(count),publication_failed="0",controller_current_bytes="0").items():
                            self.assertEqual(batch[key],value,key)
                        # Sampling copies acquired pool geometry, not an active-
                        # job count; search/publication expose min(count,workers).
                        self.assertEqual(batch["sampling_workers_requested"],str(workers))
                        self.assertEqual(batch["sampling_workers_used"],str(workers))
                        for phase in ("search","publication"):
                            self.assertEqual(batch[f"{phase}_workers_requested"],str(workers))
                            self.assertEqual(batch[f"{phase}_workers_used"],str(min(count,workers)))
                        selected = views[:2] if index==0 else views[2:]
                        self.assertEqual(int(batch["sampling_owned_live_bytes"]),int(batch["native_source_current_bytes"])+int(batch["native_controller_current_bytes"])+sum(int(v["retained_bytes"]) for v in selected))
                    for i,(view,job) in enumerate(zip(views,jobs)):
                        best = i>=2
                        ordinal = i-2 if best else i
                        self.assertEqual(set(view),VIEW)
                        self.assertEqual(len(job),139)
                        for forbidden in ("initial_rng_state","final_rng_state","trials","completed_trials","accepted"):
                            self.assertNotIn(forbidden,job)
                        for key,value in dict(id=str(12+ordinal),status="2",problem="0",selected_nodes="6",selected_edges="5",selected_mutations="2",selected_alleles="2",clades="5",choice_groups="0",rng_draws="0",source_edges_examined="6",payload_copied_bytes="0",validation_nodes="6",validation_edges="5",validation_leaves="3").items():
                            self.assertEqual(view[key],value,key)
                        for key,value in dict(id=str(12+ordinal),scan_attempted="1",complete="1",incomplete="0",selected=str(int(best)),committed=str(int(best)),baseline_score="2",baseline_ua_score="1",final_score="1" if best else "2",final_ua_score="0" if best else "1",pairs="8" if best else "4",invalid_pairs="4",scored_pairs="4" if best else "0",query_count="5" if best else "1",improving="2" if best else "0",ties="2" if best else "0",worse="0",live_nodes="6",live_edges="5",node_slots="11" if best else "6",edge_slots="25" if best else "5",working_current_bytes="0",compact_mutations="2",assigned_score="1" if best else "2",assigned_mutations="1" if best else "2",assigned_alleles="1" if best else "2",validation_score="1" if best else "2",validation_ua_score="0" if best else "1").items():
                            self.assertEqual(job[key],value,key)
                        if best:
                            for key,value in dict(best_score="1",best_index="3",winner_src="3",winner_dst="5",winner_lca="1").items():
                                self.assertEqual(job[key],value,key)
                        name = f"{'best' if best else 'local'}_{ordinal}"
                        output = parse_native(outputs[name])
                        self.assertEqual((len(output["nodes"]),len(output["edges"])),(6,5))
                        self.assertEqual(sum(len(e["mutations"]) for e in output["edges"]),1 if best else 2)
                        self.assertEqual({name:output["states"][node] for node,name in output["nodes"].items() if name is not None},{b"a":(0,),b"b":(1,),b"c":(1,)})
                        self.assertEqual(output["states"][output["root"]],(0,))
                        self.assertEqual(proper_clades(output),{frozenset((b"b",b"c") if best else (b"a",b"b"))})

    def test_check_only_literals_caps_and_no_file_effects(self):
        with tempfile.TemporaryDirectory(prefix="ogi-radius-best-cli-check-") as temporary:
            script = Path(temporary)/"program.l3"
            script.write_text('load(source,"must-not-open.pb"); spr_min_best_many(out,source,1979,12,4,2,8);\n')
            actual = self.invoke(flags=("--script",str(script),"--script-mode","submission","--check"))
            self.assertEqual((actual.returncode,actual.stderr),(0,""),actual.stderr)
            for command in ("spr_min_best_many(out,source,1979,12,4,2);", "spr_min_best_many(out,source,1979,12,4,2,8,1);",
                    "spr_min_best_many(out,source,-1,12,4,2,8);", "spr_min_best_many(out,source,1970+9,12,4,2,8);",
                    "spr_min_best_many(out,source,seed,12,4,2,8);", "spr_min_best_many(out,source,1979,12,0,2,8);",
                    "spr_min_best_many(out,source,1979,12,4,0,8);", "spr_min_best_many(out,source,1979,12,4,2,0);",
                    "spr_min_best_many(out,source,1979,18446744073709551615,2,2,8);", "spr_min_best_many(out,source,1979,12,1,2,18446744073709551615);"):
                script.write_text('load(source,"must-not-open.pb"); const seed=1979;\n'+command+'\n')
                actual = self.invoke(flags=("--script",str(script),"--script-mode","submission","--check"))
                self.assertEqual(actual.returncode,1,command)
                self.assertEqual(actual.stdout,"")
                self.assertNotIn("cannot open",actual.stderr)

    def test_improving_prefix_cap_is_failure_not_best_and_no_suffix_or_replay(self):
        with tempfile.TemporaryDirectory(prefix="ogi-radius-best-cli-failure-") as temporary:
            root = Path(temporary)
            path,never = root/"source.pb",root/"never.pb"
            path.write_bytes(fixture_bytes())
            for prefix,command,flags,committed in (("","spr_min_best_many(out,source,1979,12,2,2,4);",(),1),
                    ("","spr_min_best_many(out,source,1979,12,1,2,8);",("--aggregate-bytes",str(136*MIB-1)),1),
                    ("","spr_min_best_many(out,missing,1979,12,1,2,8);",(),1),
                    ('spr_min_best_many(out,source,1979,12,1,1,4);\n',"spr_min_best_many(out,source,1979,12,1,2,8);",(),2)):
                actual = self.invoke(f'load(source,"{path}");\n'+prefix+command+f' save(source,"{never}");\n',flags)
                self.assertEqual(actual.returncode,1,actual.stderr)
                self.assertIn(f"committed_commands={committed};",actual.stderr)
                self.assertEqual(len(self.rows(actual,"spr_min_best_many")),int(bool(prefix)))
                self.assertEqual(len(self.rows(actual,"spr_min_best_job")),int(bool(prefix)))
                self.assertFalse(never.exists())
                self.assertNotIn("ownership imbalance",actual.stderr)

    def test_NeedInput_then_EPIPE_commits_entire_assigned_batch_once_without_suffix(self):
        with tempfile.TemporaryDirectory(prefix="ogi-radius-best-cli-output-") as temporary:
            root = Path(temporary)
            path,never = root/"source.pb",root/"never.pb"
            path.write_bytes(fixture_bytes())
            type(self).processes += 1
            process = subprocess.Popen([str(OPTIONS.larch3),*LIMITS],stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True,restore_signals=False)
            try:
                process.stdin.write(f'load(source,"{path}");\n')
                process.stdin.flush()
                self.assertTrue(process.stdout.readline().startswith("loaded source "))
                process.stdin.write("spr_min_best_many(out,source,1979,\n")
                process.stdin.flush()
                process.stdout.close()
                process.stdout = None
                process.stdin.write(f'12,2,2,8); save(source,"{never}");\n')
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
