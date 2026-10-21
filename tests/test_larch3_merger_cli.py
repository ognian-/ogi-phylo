#!/usr/bin/env python3
"""Actual retained-merger CLI, with independent literal historical-backfill science."""
import argparse
from collections import Counter
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

from test_larch3_extract_cli import LIMITS, MIB
from test_larch3_merge_subdag_cli import BASE_STATES, BASE_NAMES, BASE_EDGES, native_bytes, actual_projection, roles
from test_larch3_merge_subdags_final_cli import A_STATES, A_NAMES, B_STATES, B_NAMES, B_EDGES, prerequisite_projection

C_STATES=list(B_STATES)
C_STATES[4]=(2,1,0)

STATUS=tuple("generation phase intent_count matched_intents reconciled_prefix_nodes dirty nodes edges merger_limit_bytes merger_current_bytes merger_peak_bytes merger_scratch_peak_bytes merger_allocations merger_tracked_copy_bytes workspace_owned_bytes workspace_reserved_bytes workspace_owned_peak_upper_bound_bytes problem problem_offset".split())
WORK=tuple("setup_ns validation_ns local_ns context_ns statistics_ns local_nodes internal_edges context_attachments context_node_scans context_partition_probes statistics_leaf_sets projection_edges projection_mutations projection_alleles projection_shared_updates projection_copied_materializations projection_copied_builds".split())
SELECTION=tuple("subdag_"+key for key in "source_edge source_parent source_root source_nodes source_edges selected_nodes selected_edges selected_leaves boundary_entries source_validated selection_complete selection_ns selection_scratch_bytes source_node_scans selection_node_visits selection_edge_visits selection_incoming_scans alternative_ns alternative_scanned_edges alternative_checks alternative_projection_edges alternative_projection_mutations alternative_projection_alleles alternative_projection_shared_updates alternative_projection_copied_materializations alternative_projection_copied_builds".split())
BUDGET=tuple("limit_bytes current_bytes peak_bytes scratch_peak_bytes allocations tracked_copy_bytes".split())
RECONCILE=tuple("reconcile_attempted waiting ready reconcile_intent_count waiting_intents first_waiting reconcile_prefix_nodes preflight_root_visits preflight_node_scans preflight_partition_probes preflight_matches processed_intents preflight_ns reconcile_total_ns reconcile_problem reconcile_problem_offset".split())
SCHEMAS={"merger":STATUS,
    "merger_begin":STATUS+tuple("source initialized base_attempted base_added cancelled initialize_ns add_ns total_ns".split()),
    "merger_stage":STATUS+tuple("source cancelled total_ns stage_attempted local_staged retained intent_index stage_intent_count stage_problem stage_problem_offset stage_total_ns".split())+tuple("stage_"+key for key in WORK)+SELECTION,
    "merger_publish":STATUS+tuple("builder result snapshot_attempted snapshot_complete validated published cancelled output_nodes output_edges output_mutations output_alleles snapshot_ns validation_ns total_ns validated_nodes validated_edges".split())+tuple("output_"+key for key in BUDGET)+RECONCILE+tuple("reconcile_"+key for key in WORK),
    "merger_retire":STATUS+tuple("released_"+key for key in BUDGET)+("total_ns",)}


def historical_projection():
    """Literal AB plus C and TWO historical-root backfills, not merger output."""
    states=dict(enumerate(BASE_STATES+((0,0,3),(0,1,0),(1,0,0),(2,0,0),(3,1,0),(2,1,0))))
    edges=BASE_EDGES+((11,6,0,21.),(11,8,1,22.),
        (12,13,0,20.),(12,14,0,22.),(12,7,1,21.),
        (13,6,0,24.),(13,8,1,25.),(14,6,0,26.),(14,8,1,27.),
        (3,12,0,17.),(12,11,0,19.),
        (15,16,0,17.),(15,9,1,19.),(16,13,0,20.),(16,14,0,22.),(16,7,1,21.),
        (1,15,0,-0.),(2,15,0,-0.),(15,12,0,17.),(16,11,0,19.))
    node_roles=roles(states,BASE_NAMES,edges,0);arcs=Counter()
    for parent,child,clade,weight in edges:
        mutations=tuple((position,before,(after,),b"") for position,(before,after) in enumerate(zip(states[parent],states[child]),1) if before!=after)
        arcs[node_roles[parent],node_roles[child],clade,struct.pack("<f",weight),mutations]+=1
    return Counter(node_roles.values()),arcs


class MergerCli(unittest.TestCase):
    processes=0

    @classmethod
    def tearDownClass(cls):print(f"merger_cli actual_subprocesses={cls.processes}")

    def invoke(self,source="",flags=()):
        type(self).processes+=1
        return subprocess.run([str(OPTIONS.larch3),*LIMITS,*flags],input=source,text=True,capture_output=True,timeout=30)

    @staticmethod
    def rows(actual,tag,name=None):
        result=[]
        for line in actual.stdout.splitlines():
            fields=line.split()
            if not fields or fields[0]!=tag or (name is not None and (len(fields)<2 or fields[1]!=name)):continue
            result.append(dict(item.split("=",1) for item in fields if "=" in item))
        return result

    @staticmethod
    def fixtures(root):
        values=((BASE_STATES,BASE_NAMES,BASE_EDGES),(A_STATES,A_NAMES,BASE_EDGES),
            (B_STATES,B_NAMES,B_EDGES),(C_STATES,B_NAMES,B_EDGES))
        paths=[root/name for name in ("base.pb","a.pb","b.pb","c.pb")]
        for path,(states,names,edges) in zip(paths,values):path.write_bytes(native_bytes(states,names,edges))
        return paths

    @staticmethod
    def setup(paths):return "\n".join(f'load({name},"{path}");' for name,path in zip(("base","a","b","c"),paths))+"\n"

    def test_waiting_once_only_resume_historical_backfill_source_free_and_old_outputs(self):
        with tempfile.TemporaryDirectory(prefix="ogi-merger-cli-science-") as temporary:
            root=Path(temporary);paths=self.fixtures(root)
            for storage,workers in (("chain",1),("cdra",4)):
                with self.subTest(storage=storage,workers=workers):
                    early,early_after,joined,again=[root/f"{name}-{storage}.pb" for name in ("ab","ab-after","abc","abc-again")]
                    script=(self.setup(paths)+
                        'const prior=1; merger_begin(/* whole production */grow,\nbase);\n'
                        'merger_stage(grow,a,8); drop(a); merger_publish(waited,grow); objects;\n'
                        'merger_stage(grow,b,6); drop(b); merger_publish(waited,grow);\n'
                        f'save(waited,"{early}"); objects;\n'
                        'merger_stage(grow,c,1); drop(c); drop(base); objects;\n'
                        f'merger_publish(joined,grow); save(joined,"{joined}");\n'
                        f'save(waited,"{early_after}"); merger_publish(again,grow); save(again,"{again}");\n'
                        'merger_retire(grow); validate(waited,joined,again); objects;\n'
                        'drop(waited); drop(joined); drop(again); objects; quit;\n')
                    actual=self.invoke(script,("--storage",storage,"--workers",str(workers)))
                    self.assertEqual((actual.returncode,actual.stderr),(0,""),actual.stderr)
                    for tag,fields in SCHEMAS.items():
                        for row in self.rows(actual,tag):self.assertEqual(set(row),set(fields),tag)
                    self.assertEqual(len(self.rows(actual,"merger_begin")),1)
                    self.assertEqual(len(self.rows(actual,"merger_stage")),3)
                    published=self.rows(actual,"merger_publish")
                    self.assertEqual([row["published"] for row in published],["0","1","1","1"])
                    self.assertEqual(published[0]["result"],"none")
                    self.assertEqual(published[0]["phase"],"waiting")
                    for key,value in dict(waiting="1",ready="0",snapshot_attempted="0",snapshot_complete="0",validated="0",output_current_bytes="0",output_peak_bytes="0").items():
                        self.assertEqual(published[0][key],value,key)
                    self.assertTrue(all(row["waiting"]=="0" and row["ready"]=="1" for row in published[1:]))
                    self.assertEqual([row["output_nodes"] for row in published],["0","15","17","17"])
                    self.assertEqual([row["output_edges"] for row in published],["0","23","32","32"])
                    self.assertEqual([row["output_mutations"] for row in published],["0","23","38","38"])
                    self.assertEqual(len(self.rows(actual,"merger_retire")),1)
                    # WAITING does not reserve DEST; a fresh later command uses
                    # the SAME name. No old command silently retries after B.
                    self.assertEqual(len(self.rows(actual,"merger_publish","waited")),2)
                    inventories=self.rows(actual,"objects")
                    self.assertEqual([row["graphs"] for row in inventories],["3","3","1","3","0"])
                    self.assertTrue(all(len(row)==13 for row in inventories))
                    self.assertEqual(len(self.rows(actual,"merger","grow")),3)
                    self.assertEqual(early.read_bytes(),early_after.read_bytes())
                    for path,expected,size in ((early,prerequisite_projection(),(15,23,23)),
                            (early_after,prerequisite_projection(),(15,23,23)),(joined,historical_projection(),(17,32,38)),
                            (again,historical_projection(),(17,32,38))):
                        graph,nodes,arcs=actual_projection(path)
                        self.assertEqual((nodes,arcs),expected)
                        self.assertEqual((len(graph["nodes"]),len(graph["edges"]),sum(len(edge["mutations"]) for edge in graph["edges"])),size)
                    self.assertEqual(joined.read_bytes(),again.read_bytes())
                    self.assertNotIn("ownership imbalance",actual.stderr)

    def test_actual_grammar_check_only_multiline_and_literal_edge_contract(self):
        with tempfile.TemporaryDirectory(prefix="ogi-merger-cli-grammar-") as temporary:
            root=Path(temporary);script=root/"commands.larch"
            good=('load(base,"must-not-open.pb"); const environment=1;\n'
                'merger_begin( /* all names */ grow,\nbase); merger_stage(grow,base,0001);\n'
                'merger_publish(out,grow); merger_retire(grow); quit;\n')
            script.write_text(good)
            checked=self.invoke(flags=("--script",str(script),"--script-mode","submission","--check"))
            self.assertEqual((checked.returncode,checked.stdout,checked.stderr),(0,"",""))
            malformed=("merger_begin(grow);","merger_begin(grow,base,other);","merger_stage(grow,base);",
                "merger_stage(grow,base,1+0);","const edge=1; merger_stage(grow,base,edge);",
                'merger_stage(grow,base,"1");',"merger_stage(grow,base,-1);","merger_stage(grow,base,18446744073709551616);",
                "merger_publish(out,grow,extra);","merger_retire(grow,extra);","merger_stage(grow,base,1")
            for index,source in enumerate(malformed):
                with self.subTest(source=source):
                    script.write_text(source+"\n")
                    actual=self.invoke(flags=("--script",str(script),"--script-mode","submission","--check"))
                    self.assertEqual(actual.returncode,1);self.assertEqual(actual.stdout,"")
                    self.assertIn("larch3:",actual.stderr)

    def test_shared_namespace_cheap_guards_no_implicit_builder_replacement(self):
        with tempfile.TemporaryDirectory(prefix="ogi-merger-cli-namespace-") as temporary:
            root=Path(temporary);paths=self.fixtures(root);setup=self.setup(paths[:2])
            cases=(("merger_begin(base,base);",0),("merger_begin(grow,base); merger_begin(other,base);",1),
                (f'merger_begin(grow,base); load(grow,"{paths[0]}");',1),
                ("merger_begin(grow,base); merger_publish(grow,grow);",1),
                ("merger_begin(grow,base); merger_publish(base,grow);",1),
                ("merger_begin(grow,base); merger_stage(grow,a,999999);",1),
                ("merger_stage(missing,a,8);",0),("merger_publish(out,missing);",0),
                ("merger_retire(missing);",0),("merger_begin(grow,base); drop(grow);",1))
            for source,begins in cases:
                with self.subTest(source=source):
                    actual=self.invoke(setup+source+"\n")
                    self.assertEqual(actual.returncode,1)
                    self.assertEqual(len(self.rows(actual,"merger_begin")),begins)
                    self.assertEqual(self.rows(actual,"merger_publish"),[])
                    self.assertIn("committed_commands=",actual.stderr)
                    self.assertNotIn("ownership imbalance",actual.stderr)

    def test_exact_owner_and_future_output_quota_no_controller_or_duplicate_main(self):
        with tempfile.TemporaryDirectory(prefix="ogi-merger-cli-budget-") as temporary:
            root=Path(temporary);base=self.fixtures(root)[0]
            prefix=f'load(base,"{base}"); merger_begin(grow,base); '
            flags=("--controller-bytes","1","--score-bytes","1")
            owner=self.invoke(prefix+'objects; merger_retire(grow); objects; drop(base); objects; quit;\n',
                flags+("--aggregate-bytes",str(96*MIB)))
            self.assertEqual((owner.returncode,owner.stderr),(0,""),owner.stderr)
            states=self.rows(owner,"objects")
            self.assertEqual([row["reserved_bytes"] for row in states],[str(96*MIB),str(64*MIB),str(64*MIB)])
            self.assertEqual([row["private_reserved_bytes"] for row in states],["0"]*3)
            self.assertTrue(all(row["run_reserved_bytes"]=="0" and len(row)==13 for row in states))
            self.assertEqual(len(self.rows(owner,"merger")),1)
            short=self.invoke(prefix,flags+("--aggregate-bytes",str(96*MIB-1)))
            self.assertEqual(short.returncode,1);self.assertEqual(self.rows(short,"merger_begin"),[])
            published=self.invoke(prefix+'merger_publish(out,grow); merger_retire(grow); drop(base); drop(out); objects; quit;\n',
                flags+("--aggregate-bytes",str(128*MIB)))
            self.assertEqual((published.returncode,published.stderr),(0,""),published.stderr)
            self.assertEqual([row["published"] for row in self.rows(published,"merger_publish")],["1"])
            short=self.invoke(prefix+'merger_publish(out,grow);\n',flags+("--aggregate-bytes",str(128*MIB-1)))
            self.assertEqual(short.returncode,1);self.assertEqual(self.rows(short,"merger_publish"),[])
            self.assertNotIn("ownership imbalance",short.stderr)

    def test_waiting_response_output_failure_is_once_committed_without_suffix(self):
        with tempfile.TemporaryDirectory(prefix="ogi-merger-cli-output-") as temporary:
            root=Path(temporary);base,a,*_=self.fixtures(root);never=root/"never.pb"
            type(self).processes+=1
            process=subprocess.Popen([str(OPTIONS.larch3),*LIMITS],stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True,restore_signals=False)
            try:
                prefix=f'load(base,"{base}");\nload(a,"{a}");\nmerger_begin(grow,base);\nmerger_stage(grow,a,8);\n'
                process.stdin.write(prefix);process.stdin.flush()
                for tag in ("loaded base ","loaded a ","merger_begin grow ","merger_stage grow "):
                    self.assertTrue(process.stdout.readline().startswith(tag))
                process.stdout.close();process.stdout=None
                process.stdin.write(f'merger_publish(waited,grow); save(base,"{never}");\n')
                process.stdin.close();process.stdin=None
                _,errors=process.communicate(timeout=30)
                self.assertEqual(process.returncode,1,errors)
                self.assertIn("committed_commands=5;",errors)
                self.assertIn("command output failed",errors)
                self.assertFalse(never.exists());self.assertNotIn("ownership imbalance",errors)
            finally:
                if process.poll() is None:process.kill();process.communicate()


if __name__=="__main__":
    parser=argparse.ArgumentParser();parser.add_argument("--larch3",type=Path,required=True)
    OPTIONS,remaining=parser.parse_known_args();unittest.main(argv=[sys.argv[0],*remaining])
