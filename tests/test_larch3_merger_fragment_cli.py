#!/usr/bin/env python3
"""Actual anchored-fragment retained commands with literal wire science."""
import argparse
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

import test_larch3_merger_cli as old
import test_larch3_merger_prepared_cli as prepared
import test_larch3_merger_add_cli as whole

STAGE = old.STATUS + tuple((
    "source cancelled total_ns source_nodes source_edges stage_attempted "
    "stage_local_staged stage_retained stage_intent_index stage_intent_count "
    "stage_problem stage_problem_offset stage_total_ns").split()) + tuple("stage_"+key for key in old.WORK)


def template_bytes(empty=False):
    """A complete five-taxon TREE, never a loaded PB pretending to be anchored.

    Source W is node4. Actual sampling emits BFS [UA,P,X,e,Y,d,W,b,a,c],
    so extract uses runtime6, not source4. Y is the explicit CAA boundary;
    changing ONLY Y to AAA yields the legitimate empty-boundary variant.
    Both yield the SAME W=AAT/a,c=AAA canonical local subtree.
    """
    states = ((0,0,0), (1,1,0), (0,0,0), (0,0,0) if empty else (1,0,0),
              (0,0,3), (0,0,0), (0,0,0), (0,0,0), (0,0,0), (0,0,0))
    names = {5:b"a", 6:b"c", 7:b"b", 8:b"d", 9:b"e"}
    edges = ((0,1,0,11.), (1,2,0,13.), (1,9,1,14.),
             (2,3,0,17.), (2,8,1,18.), (3,4,0,19.), (3,7,1,20.),
             (4,5,0,21.), (4,6,1,22.))
    return old.native_bytes(states,names,edges)


class FragmentStageCli(unittest.TestCase):
    processes = 0

    @classmethod
    def tearDownClass(cls):
        print(f"merger_fragment_cli actual_subprocesses={cls.processes}")

    def invoke(self, source="", flags=()):
        type(self).processes += 1
        return subprocess.run([str(OPTIONS.larch3),*old.LIMITS,*flags],input=source,
                              text=True,capture_output=True,timeout=30)

    @staticmethod
    def setup(base,template):
        return (f'load(base,"{base}"); load(template,"{template}");\n'
                'sample(parent,template,1979,12); extract(fragment,parent,6);\n')

    def test_literal_boundary_waiting_mixed_contexts_whole_backfill_and_source_free_outputs(self):
        with tempfile.TemporaryDirectory(prefix="ogi-fragment-stage-science-") as temporary:
            root = Path(temporary)
            base,_,b,c = old.MergerCli.fixtures(root)
            for storage,workers,empty in (("chain",1,False),("cdra",4,False),("chain",1,True)):
                with self.subTest(storage=storage,workers=workers,empty=empty):
                    tag = f"{storage}-{empty}"
                    template = root/f"template-{tag}.pb"
                    template.write_bytes(template_bytes(empty))
                    first,frozen,joined,legacy = [root/f"{name}-{tag}.pb" for name in ("ab","frozen","whole","legacy")]
                    source = (self.setup(base,template)+f'load(b,"{b}"); load(c,"{c}");\n'
                        'drop(template); drop(parent); merger_begin(grow,base);\n'
                        'const prior=1; merger_stage_fragment(/* actual whole production */grow,\nfragment);\n'
                        'drop(fragment); merger_publish_prepared(waited,grow); objects;\n'
                        'merger_stage(grow,b,6); drop(b); merger_publish_prepared(first,grow);\n'
                        f'save(first,"{first}"); objects; merger_add(grow,c); drop(c); drop(base);\n'
                        f'merger_publish_prepared(joined,grow); save(joined,"{joined}");\n'
                        f'merger_publish(legacy,grow); save(legacy,"{legacy}"); save(first,"{frozen}"); objects;\n'
                        'merger_retire(grow); validate(first,joined,legacy);\n'
                        'drop(first); drop(joined); drop(legacy); objects; quit;\n')
                    actual = self.invoke(source,("--storage",storage,"--workers",str(workers)))
                    self.assertEqual((actual.returncode,actual.stderr),(0,""),actual.stderr)
                    schemas = {**old.SCHEMAS,"merger_publish_prepared":prepared.PREPARED,
                               "merger_stage_fragment":STAGE,"merger_add":whole.ADD}
                    for kind,fields in schemas.items():
                        for row in old.MergerCli.rows(actual,kind):
                            self.assertEqual(set(row),set(fields),kind)
                    extraction = old.MergerCli.rows(actual,"extracted")
                    self.assertEqual(len(extraction),1)
                    for key,value in dict(source_node="6",extraction_nodes="4",extraction_leaves="2",
                            boundary_entries="0" if empty else "1",output_mutations="3" if empty else "4").items():
                        self.assertEqual(extraction[0][key],value,key)
                    stages = old.MergerCli.rows(actual,"merger_stage_fragment")
                    self.assertEqual(len(stages),1)
                    for key,value in dict(source_nodes="4",source_edges="3",stage_attempted="1",stage_local_staged="1",
                            stage_retained="1",stage_intent_index="0",stage_intent_count="1",stage_problem="0",
                            stage_problem_offset="0",stage_local_nodes="3",stage_internal_edges="2",
                            stage_context_attachments="0",stage_projection_edges="3",
                            stage_projection_mutations="3" if empty else "4",nodes="12",edges="14",cancelled="0").items():
                        self.assertEqual(stages[0][key],value,key)
                    self.assertLessEqual(sum(int(stages[0]["stage_"+key]) for key in
                        ("setup_ns","validation_ns","local_ns","context_ns","statistics_ns")),int(stages[0]["stage_total_ns"]))
                    self.assertLessEqual(int(stages[0]["stage_total_ns"]),int(stages[0]["total_ns"]))
                    publications = old.MergerCli.rows(actual,"merger_publish_prepared")
                    self.assertEqual([row["published"] for row in publications],["0","1","1"])
                    waiting = publications[0]
                    for key,value in dict(result="none",waiting="1",ready="0",processed_intents="0",
                            reconcile_context_attachments="0",snapshot_attempted="0",plan_attempted="0",output_current_bytes="0").items():
                        self.assertEqual(waiting[key],value,key)
                    self.assertEqual([row["output_nodes"] for row in publications],["0","15","17"])
                    self.assertEqual([row["output_edges"] for row in publications],["0","23","32"])
                    self.assertEqual([row["output_mutations"] for row in publications],["0","23","38"])
                    self.assertEqual([row["reconcile_context_attachments"] for row in publications],["0","2","2"])
                    self.assertEqual([row["plan_built"] for row in publications],["0","1","1"])
                    self.assertEqual([row["plan_invalidated"] for row in publications],["0","0","1"])
                    self.assertEqual(first.read_bytes(),frozen.read_bytes())
                    self.assertEqual(joined.read_bytes(),legacy.read_bytes())
                    for path,expected,size in ((first,old.prerequisite_projection(),(15,23,23)),
                            (joined,whole.whole_projection(),(17,32,38)),(legacy,whole.whole_projection(),(17,32,38))):
                        graph,nodes,arcs = old.actual_projection(path)
                        self.assertEqual((nodes,arcs),expected)
                        self.assertEqual((len(graph["nodes"]),len(graph["edges"]),
                            sum(len(edge["mutations"]) for edge in graph["edges"])),size)
                    self.assertNotEqual(whole.whole_projection(),old.historical_projection())
                    self.assertEqual([row["graphs"] for row in old.MergerCli.rows(actual,"objects")],["3","3","3","0"])
                    self.assertEqual(old.MergerCli.rows(actual,"merger_retire")[0]["released_current_bytes"],"0")
                    self.assertEqual(old.MergerCli.rows(actual,"objects")[-1]["main_owned_bytes"],"192")

    def test_check_only_whole_syntax_and_seven_malformed_forms(self):
        with tempfile.TemporaryDirectory(prefix="ogi-fragment-stage-grammar-") as temporary:
            path = Path(temporary)/"source.larch"
            path.write_text('load(base,"must-not-open.pb"); merger_begin(grow,base);\n'
                'merger_stage_fragment(/* builder */grow,\n base); merger_retire(grow); quit;\n')
            actual = self.invoke(flags=("--script",str(path),"--script-mode","submission","--check"))
            self.assertEqual((actual.returncode,actual.stdout,actual.stderr),(0,"",""))
            for source in ("merger_stage_fragment(grow);","merger_stage_fragment(grow,base,other);",
                    "merger_stage_fragment(1,base);",'merger_stage_fragment(grow,"base");',
                    "merger_stage_fragment(grow,base","merger_stage_fragment(grow base);",
                    "merger_stage_fragment(grow,base+1);"):
                with self.subTest(source=source):
                    path.write_text(source+"\n")
                    actual = self.invoke(flags=("--script",str(path),"--script-mode","submission","--check"))
                    self.assertEqual(actual.returncode,1)
                    self.assertEqual(actual.stdout,"")
                    self.assertIn("larch3:",actual.stderr)

    def test_explicit_anchored_kind_not_loaded_or_sampled_even_with_empty_boundary(self):
        with tempfile.TemporaryDirectory(prefix="ogi-fragment-stage-kind-") as temporary:
            root = Path(temporary)
            base = old.MergerCli.fixtures(root)[0]
            template = root/"empty-boundary-template.pb"
            template.write_bytes(template_bytes(True))
            never = root/"never.pb"
            for command in ("merger_stage_fragment(grow,base);","merger_stage_fragment(grow,parent);",
                            "merger_add(grow,fragment);"):
                with self.subTest(command=command):
                    source = self.setup(base,template)+'merger_begin(grow,base);\n'+command+f' save(base,"{never}");\n'
                    actual = self.invoke(source)
                    self.assertEqual(actual.returncode,1)
                    self.assertIn("committed_commands=5;",actual.stderr)
                    self.assertEqual(old.MergerCli.rows(actual,"merger_stage_fragment"),[])
                    self.assertEqual(old.MergerCli.rows(actual,"merger_add"),[])
                    self.assertFalse(never.exists())
                    self.assertNotIn("ownership imbalance",actual.stderr)

    def test_partial_new_command_output_failure_commits_stage_once_without_suffix(self):
        with tempfile.TemporaryDirectory(prefix="ogi-fragment-stage-output-") as temporary:
            root = Path(temporary)
            base = old.MergerCli.fixtures(root)[0]
            template = root/"template.pb"
            template.write_bytes(template_bytes())
            never = root/"never.pb"
            type(self).processes += 1
            process = subprocess.Popen([str(OPTIONS.larch3),*old.LIMITS],stdin=subprocess.PIPE,
                stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True,restore_signals=False)
            try:
                process.stdin.write(self.setup(base,template)+'merger_begin(grow,base);\n')
                process.stdin.flush()
                for prefix in ("loaded base ","loaded template ","sampled parent ","extracted fragment ","merger_begin grow "):
                    self.assertTrue(process.stdout.readline().startswith(prefix))
                process.stdin.write("merger_stage_fragment(grow,")
                process.stdin.flush()
                process.stdout.close()
                process.stdout = None
                process.stdin.write(f'fragment); save(base,"{never}");\n')
                process.stdin.close()
                process.stdin = None
                _,errors = process.communicate(timeout=30)
                self.assertEqual(process.returncode,1,errors)
                self.assertIn("committed_commands=6;",errors)
                self.assertIn("command output failed",errors)
                self.assertFalse(never.exists())
                self.assertNotIn("ownership imbalance",errors)
            finally:
                if process.poll() is None:
                    process.kill()
                    process.communicate()


if __name__=="__main__":
    parser=argparse.ArgumentParser()
    parser.add_argument("--larch3",type=Path,required=True)
    OPTIONS,remaining=parser.parse_known_args()
    unittest.main(argv=[sys.argv[0],*remaining])
