#!/usr/bin/env python3
"""Real minimum-sampling CLI with literal trees and independent stream replay."""
import argparse
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

from test_larch3_extract_cli import LIMITS, MIB
from test_sampling_campaign import integer, message, varint, parse_native

OLD_SUMMARY = tuple(("source seed start count published reserved_bytes source_prepared cancelled "
    "workers_requested workers_used submitted succeeded failed cancelled_jobs native_aggregate_reserved_bytes "
    "native_owned_live_bytes native_owned_peak_upper_bound_bytes native_scratch_peak_upper_bound_bytes "
    "native_allocations native_tracked_copy_bytes native_planned_bytes native_reserved_bytes native_metadata_bytes "
    "native_index_bytes native_virtual_bytes source_prepare_ns batch_prepare_ns batch_ns total_ns "
    "controller_limit_bytes controller_current_bytes controller_peak_bytes controller_scratch_peak_bytes "
    "controller_allocations controller_tracked_copy_bytes").split())
JOB = tuple(("id handle status problem problem_offset selected_nodes selected_edges selected_mutations selected_alleles "
    "clades choice_groups rng_draws source_edges_examined selection_signature workspace_bytes payload_copied_bytes "
    "plan_ns emit_ns genome_ns finalize_ns sampling_ns validation_nodes validation_edges validation_clades validation_leaves "
    "semantics_ns embedding_ns validation_ns output_limit_bytes output_current_bytes output_peak_bytes "
    "output_scratch_peak_bytes output_allocations output_tracked_copy_bytes").split())
MINIMUM = tuple(("minimum_attempted minimum_prepared minimum_cancelled minimum_source_nodes minimum_source_edges "
    "minimum_mutations minimum_dp_nodes minimum_dp_edges minimum_dp_clades minimum_payload_bytes "
    "minimum_validation_ns minimum_dp_ns minimum_total_ns minimum_budget_current_bytes minimum_budget_peak_bytes "
    "minimum_problem minimum_problem_offset native_source_current_bytes native_controller_current_bytes").split())

STATES = ((0,0,0),(0,0,0),(0,0,0),(0,1,0),(0,1,0),(0,1,0),(1,1,0),(0,0,0))
NAMES = {5:b"a",6:b"b",7:b"c"}
ARCS = ((0,1,0,99.),(1,2,0,-9.),(1,3,0,99.),(1,4,0,100.),(1,7,1,-0.),
        (2,5,0,1.),(2,6,1,2.),(3,5,0,3.),(3,6,1,4.),(4,5,0,5.),(4,6,1,6.))
MASK = (1 << 64)-1
GOLDEN = 0x9e3779b97f4a7c15


def mutation_records(index,rich=False):
    parent,child,_,_ = ARCS[index]
    records = [(position,before,(after,),b"") for position,(before,after)
               in enumerate(zip(STATES[parent],STATES[child]),1) if before!=after]
    if rich and index==0:
        records = [(3,0,(),b""),(3,0,(0,1,2),b"")]
    if rich and index==2:
        records = [(2,0,(1,0,2),b"")]
    return records


def fixture_bytes(rich=False):
    """Exactly three trees cost3/2/2; the cheapest incoming edge is a trap.

    Rich records add two no-op UA RECORDS, shifting costs to5/4/4 with
    unchanged genomes. Y has7 selected alleles versus Z5 but BOTH cost4.
    """
    out = message(3,b"literal-minimum")+message(4,b"AAA")
    for index,(parent,child,clade,weight) in enumerate(ARCS):
        edge = integer(1,1000+index)+integer(2,parent)+integer(3,clade)+integer(4,child)
        for position,before,alleles,_ in mutation_records(index,rich):
            edge += message(5,integer(1,position)+integer(2,before)+message(3,b"".join(varint(a) for a in alleles)))
        out += message(1,edge+varint(6<<3|5)+struct.pack("<f",weight))
    for node in range(8):
        out += message(2,integer(1,node)+(message(2,NAMES[node]) if node in NAMES else b""))
    return out


def avalanche(value):
    value = ((value^(value>>30))*0xbf58476d1ce4e5b9)&MASK
    value = ((value^(value>>27))*0x94d049bb133111eb)&MASK
    return value^(value>>31)


def selected(seed,logical_id,minimum=True):
    # Literal exhaustive choices: X=3 records; Y=2; Z=2. No production DP.
    eligible = (1,2) if minimum else (0,1,2)
    state = seed^avalanche((logical_id+GOLDEN)&MASK)
    bound = len(eligible)
    threshold = ((1<<64)-bound)%bound
    while True:
        state = (state+GOLDEN)&MASK
        draw = avalanche(state)
        if draw>=threshold:
            return eligible[draw%bound]


class MinimumSamplingCli(unittest.TestCase):
    processes = 0

    @classmethod
    def tearDownClass(cls):
        print(f"sample_min_many_cli actual_subprocesses={cls.processes}")

    def invoke(self,source="",flags=()):
        type(self).processes += 1
        return subprocess.run([str(OPTIONS.larch3),*LIMITS,*flags],input=source,
                              text=True,capture_output=True,timeout=30)

    @staticmethod
    def rows(actual,tag):
        return [dict(part.split("=",1) for part in line.split() if "=" in part)
                for line in actual.stdout.splitlines() if line.split() and line.split()[0]==tag]

    def projection(self,path,choice,rich):
        graph = parse_native(path)
        source_nodes = (0,1,2+choice,7,5,6)
        source_edges = (0,1+choice,4,5+2*choice,6+2*choice)
        self.assertEqual(graph["reference"],b"AAA")
        self.assertEqual(graph["reference_id"],b"literal-minimum")
        self.assertEqual(graph["root"],0)
        self.assertEqual(graph["nodes"],{i:NAMES.get(n) for i,n in enumerate(source_nodes)})
        self.assertEqual(graph["states"],{i:STATES[n] for i,n in enumerate(source_nodes)})
        self.assertEqual(len(graph["edges"]),5)
        remap = {n:i for i,n in enumerate(source_nodes)}
        for actual,source_index in zip(graph["edges"],source_edges):
            parent,child,clade,weight = ARCS[source_index]
            self.assertEqual((actual[2],actual[4],actual.get(3,0),actual[6],actual["mutations"]),
                (remap[parent],remap[child],clade,struct.pack("<f",weight),mutation_records(source_index,rich)))
        records = sum(len(mutation_records(e,rich)) for e in source_edges)
        alleles = sum(len(a) for e in source_edges for _,_,a,_ in mutation_records(e,rich))
        return records,alleles

    def test_literal_global_optimum_local_ties_record_authority_old_uniform_and_source_free_P1_P4(self):
        self.assertEqual([selected(1979,i) for i in range(12,16)],[2,2,1,2])
        with tempfile.TemporaryDirectory(prefix="ogi-minimum-cli-science-") as temporary:
            root = Path(temporary)
            for storage,workers,rich in (("chain",1,False),("cdra",4,False),("chain",1,True)):
                with self.subTest(storage=storage,workers=workers,rich=rich):
                    path = root/f"source-{storage}-{rich}.pb"
                    path.write_bytes(fixture_bytes(rich))
                    outputs = [root/f"{storage}-{rich}-{name}.pb" for name in ("m0","m1","m2","m3","u0","u1")]
                    source = (f'load(source,"{path}");\n'
                        'sample_min_many(/* literal policy */m,source,1979,12,4);\n'
                        'sample_batch(u,source,1970+9,6*2,1+1); objects; drop(source);\n'
                        'validate(m_0,m_1,m_2,m_3); validate(u_0,u_1);\n')
                    for name,saved in zip(("m_0","m_1","m_2","m_3","u_0","u_1"),outputs):
                        source += f'save({name},"{saved}"); drop({name});\n'
                    actual = self.invoke(source+'objects; quit;\n',("--storage",storage,"--workers",str(workers)))
                    self.assertEqual((actual.returncode,actual.stderr),(0,""),actual.stderr)
                    minimum = self.rows(actual,"sample_min_many")
                    self.assertEqual(len(minimum),1)
                    row = minimum[0]
                    self.assertEqual(set(row),set(OLD_SUMMARY+MINIMUM))
                    for key,value in dict(seed="1979",start="12",count="4",published="4",source_prepared="1",cancelled="0",
                            succeeded="4",failed="0",cancelled_jobs="0",workers_requested=str(workers),workers_used=str(workers),
                            minimum_attempted="1",minimum_prepared="1",minimum_cancelled="0",minimum_source_nodes="8",
                            minimum_source_edges="11",minimum_mutations="4" if rich else "2",minimum_dp_nodes="8",minimum_dp_edges="11",
                            minimum_dp_clades="9",minimum_payload_bytes="64",minimum_problem="0",minimum_problem_offset="0",controller_current_bytes="0").items():
                        self.assertEqual(row[key],value,key)
                    self.assertLessEqual(int(row["minimum_validation_ns"])+int(row["minimum_dp_ns"]),int(row["minimum_total_ns"]))
                    self.assertLessEqual(int(row["minimum_total_ns"]),int(row["source_prepare_ns"]))
                    self.assertLessEqual(int(row["minimum_payload_bytes"]),int(row["minimum_budget_current_bytes"]))
                    self.assertLessEqual(int(row["minimum_budget_current_bytes"]),int(row["minimum_budget_peak_bytes"]))
                    self.assertGreater(int(row["native_source_current_bytes"]),0)
                    self.assertGreaterEqual(int(row["native_controller_current_bytes"]),int(row["minimum_payload_bytes"]))
                    old = self.rows(actual,"sample_batch")
                    self.assertEqual(len(old),1)
                    self.assertEqual(set(old[0]),set(OLD_SUMMARY))
                    jobs = self.rows(actual,"sample_min_job")
                    uniforms = self.rows(actual,"sample_job")
                    self.assertEqual((len(jobs),len(uniforms)),(4,2))
                    for index,job in enumerate(jobs+uniforms):
                        self.assertEqual(set(job),set(JOB))
                        minimum_policy = index<4
                        logical_id = 12+index if minimum_policy else 12+index-4
                        choice = selected(1979,logical_id,minimum_policy)
                        records,alleles = self.projection(outputs[index],choice,rich)
                        for key,value in dict(id=str(logical_id),status="2",problem="0",problem_offset="0",selected_nodes="6",selected_edges="5",
                                selected_mutations=str(records),selected_alleles=str(alleles),clades="5",choice_groups="1",rng_draws="1",
                                source_edges_examined="7",validation_nodes="6",validation_edges="5",validation_clades="5",validation_leaves="3").items():
                            self.assertEqual(job[key],value,key)
                        if minimum_policy:
                            self.assertEqual(records,4 if rich else 2)
                    self.assertEqual(uniforms[1]["selected_mutations"],"5" if rich else "3")
                    if rich:
                        self.assertEqual([job["selected_alleles"] for job in jobs],["5","5","7","5"])
                    self.assertEqual([r["graphs"] for r in self.rows(actual,"objects")],["7","0"])
                    self.assertEqual(self.rows(actual,"objects")[-1]["main_owned_bytes"],"192")

    def test_check_only_literal_new_command_preserves_old_expression_syntax_and_unsigned_boundaries(self):
        with tempfile.TemporaryDirectory(prefix="ogi-minimum-cli-grammar-") as temporary:
            script = Path(temporary)/"source.larch"
            valid = ('load(source,"must-not-open.pb"); const seed=1979;\n'
                'sample_batch(old,source,seed+0,6*2,1+1);\n'
                'sample_min_many(new,source,1979,12,4);\n'
                f'sample_min_many({"p"*61},source,{MASK},{MASK},1); quit;\n')
            script.write_text(valid)
            actual = self.invoke(flags=("--script",str(script),"--script-mode","submission","--check"))
            self.assertEqual((actual.returncode,actual.stdout,actual.stderr),(0,"",""))
            bad = ("sample_min_many(m,source,1+1,0,1);","sample_min_many(m,source,seed,0,1);",
                "sample_min_many(m,source,-1,0,1);",f"sample_min_many(m,source,{MASK+1},0,1);",
                "sample_min_many(m,source,1,0,0);","sample_min_many(m,source,1,0,5);",
                f"sample_min_many(m,source,1,{MASK},2);",f'sample_min_many({"p"*62},source,1,0,1);',
                "sample_min_many(m,source,1,0);")
            for command in bad:
                with self.subTest(command=command):
                    script.write_text('load(source,"must-not-open.pb"); const seed=1;\n'+command+'\n')
                    actual = self.invoke(flags=("--script",str(script),"--script-mode","submission","--check"))
                    self.assertEqual(actual.returncode,1)
                    self.assertEqual(actual.stdout,"")
                    self.assertIn("larch3:",actual.stderr)
                    self.assertNotIn("cannot open",actual.stderr)

    def test_runtime_failure_is_sticky_and_never_executes_suffix_or_replays_published_batch(self):
        with tempfile.TemporaryDirectory(prefix="ogi-minimum-cli-prefix-") as temporary:
            root = Path(temporary)
            fixture = root/"source.pb"
            fixture.write_bytes(fixture_bytes())
            never = root/"never.pb"
            for prefix,command,committed in (("",'sample_min_many(m,missing,1979,12,1);',1),
                    ('sample_min_many(m,source,1979,12,2);\n','sample_min_many(m,source,1979,12,2);',2)):
                actual = self.invoke(f'load(source,"{fixture}");\n'+prefix+command+f' save(source,"{never}");\n')
                self.assertEqual(actual.returncode,1)
                self.assertIn(f"committed_commands={committed};",actual.stderr)
                self.assertEqual(len(self.rows(actual,"sample_min_many")),int(bool(prefix)))
                self.assertEqual(len(self.rows(actual,"sample_min_job")),2*int(bool(prefix)))
                self.assertFalse(never.exists())
                self.assertNotIn("ownership imbalance",actual.stderr)

    def test_newline_NeedInput_then_EPIPE_commits_entire_batch_once_without_suffix(self):
        with tempfile.TemporaryDirectory(prefix="ogi-minimum-cli-output-") as temporary:
            root = Path(temporary)
            fixture = root/"source.pb"
            fixture.write_bytes(fixture_bytes())
            never = root/"never.pb"
            type(self).processes += 1
            process = subprocess.Popen([str(OPTIONS.larch3),*LIMITS],stdin=subprocess.PIPE,
                stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True,restore_signals=False)
            try:
                process.stdin.write(f'load(source,"{fixture}");\n')
                process.stdin.flush()
                self.assertTrue(process.stdout.readline().startswith("loaded source "))
                process.stdin.write("sample_min_many(m,source,\n")
                process.stdin.flush()
                process.stdout.close()
                process.stdout = None
                process.stdin.write(f'1979,12,2); save(source,"{never}");\n')
                process.stdin.close()
                process.stdin = None
                _,errors = process.communicate(timeout=30)
                self.assertEqual(process.returncode,1,errors)
                self.assertIn("committed_commands=2;",errors)
                self.assertIn("command output failed",errors)
                self.assertNotIn("ownership imbalance",errors)
                self.assertFalse(never.exists())
            finally:
                if process.poll() is None:
                    process.kill()
                    process.communicate()


if __name__=="__main__":
    parser=argparse.ArgumentParser()
    parser.add_argument("--larch3",type=Path,required=True)
    OPTIONS,remaining=parser.parse_known_args()
    unittest.main(argv=[sys.argv[0],*remaining])
