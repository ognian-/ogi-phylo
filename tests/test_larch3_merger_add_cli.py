#!/usr/bin/env python3
"""Real whole-input retained commands with an independent literal DAG oracle."""
import argparse
from collections import Counter
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

import test_larch3_merger_cli as old
import test_larch3_merger_prepared_cli as prepared

ADD = old.STATUS + tuple("source attempted added add_problem add_problem_offset add_ns source_nodes source_edges cancelled total_ns".split())


def whole_projection(weight=-3.5):
    """Whole C includes OUTSIDE/UA minima and its actual P1 boundary weight."""
    states = dict(enumerate(old.BASE_STATES + ((0,0,3), (0,1,0), (1,0,0),
                                             (2,0,0), (3,1,0), (2,1,0))))
    base = tuple((p,c,k,11. if (p,c)==(0,2) else 14. if (p,c)==(2,10) else w)
                 for p,c,k,w in old.BASE_EDGES)
    edges = base + ((11,6,0,21.), (11,8,1,22.),
        (12,13,0,20.), (12,14,0,22.), (12,7,1,21.),
        (13,6,0,24.), (13,8,1,25.), (14,6,0,26.), (14,8,1,27.),
        (3,12,0,17.), (12,11,0,19.),
        (15,16,0,17.), (15,9,1,19.), (16,13,0,20.), (16,14,0,22.), (16,7,1,21.),
        (1,15,0,weight), (2,15,0,-0.), (15,12,0,17.), (16,11,0,19.))
    roles = old.roles(states, old.BASE_NAMES, edges, 0)
    arcs = Counter()
    for parent,child,clade,value in edges:
        mutations = tuple((p,before,(after,),b"") for p,(before,after)
                          in enumerate(zip(states[parent],states[child]),1) if before!=after)
        arcs[roles[parent],roles[child],clade,struct.pack("<f",value),mutations] += 1
    return Counter(roles.values()), arcs


class WholeAddCli(unittest.TestCase):
    processes = 0

    @classmethod
    def tearDownClass(cls):
        print(f"merger_add_cli actual_subprocesses={cls.processes}")

    def invoke(self, source="", flags=()):
        type(self).processes += 1
        return subprocess.run([str(OPTIONS.larch3), *old.LIMITS, *flags], input=source,
                              text=True, capture_output=True, timeout=30)

    def test_whole_input_science_backfill_live_weight_hit_and_independent_outputs(self):
        with tempfile.TemporaryDirectory(prefix="ogi-whole-add-science-") as temporary:
            root = Path(temporary)
            paths = old.MergerCli.fixtures(root)
            lower = root / "lower.pb"
            edges = tuple((p,c,k,-9. if index==4 else w) for index,(p,c,k,w) in enumerate(old.B_EDGES))
            lower.write_bytes(old.native_bytes(old.C_STATES, old.B_NAMES, edges))
            for storage,workers in (("chain",1), ("cdra",4)):
                with self.subTest(storage=storage,workers=workers):
                    first, frozen, whole, legacy, lowered = [root / f"{name}-{storage}.pb"
                        for name in ("ab", "ab-frozen", "whole", "legacy", "lowered")]
                    source = (old.MergerCli.setup(paths) +
                        "merger_begin(grow,base); merger_stage(grow,a,8); drop(a);\n"
                        "merger_stage(grow,b,6); drop(b); merger_publish_prepared(first,grow);\n"
                        f'save(first,"{first}"); merger_add(grow,c); objects; drop(c); drop(base);\n'
                        f'merger_publish_prepared(whole,grow); save(whole,"{whole}");\n'
                        f'merger_publish(legacy,grow); save(legacy,"{legacy}");\n'
                        f'load(repeat,"{lower}"); merger_add(grow,repeat); drop(repeat);\n'
                        f'merger_publish_prepared(lowered,grow); save(lowered,"{lowered}"); save(first,"{frozen}"); objects;\n'
                        "merger_retire(grow); validate(first,whole,legacy,lowered);\n"
                        "drop(first); drop(whole); drop(legacy); drop(lowered); objects; quit;\n")
                    actual = self.invoke(source, ("--storage",storage,"--workers",str(workers)))
                    self.assertEqual((actual.returncode,actual.stderr), (0,""), actual.stderr)
                    schemas = {**old.SCHEMAS, "merger_publish_prepared":prepared.PREPARED, "merger_add":ADD}
                    for tag,fields in schemas.items():
                        for row in old.MergerCli.rows(actual,tag):
                            self.assertEqual(set(row),set(fields),tag)
                    added = old.MergerCli.rows(actual,"merger_add")
                    self.assertEqual(len(added),2)
                    for row in added:
                        for key,value in dict(attempted="1",added="1",add_problem="0",add_problem_offset="0",
                                source_nodes="12",source_edges="15",cancelled="0",intent_count="2",matched_intents="2").items():
                            self.assertEqual(row[key],value,key)
                        self.assertLessEqual(int(row["add_ns"]),int(row["total_ns"]))
                    self.assertEqual([row["nodes"] for row in added],["17","17"])
                    self.assertEqual([row["edges"] for row in added],["30","32"])
                    self.assertEqual([row["dirty"] for row in added],["1","0"])
                    self.assertEqual([row["phase"] for row in added],["staged","ready"])
                    published = old.MergerCli.rows(actual,"merger_publish_prepared")
                    self.assertEqual([row["plan_built"] for row in published],["1","1","0"])
                    self.assertEqual([row["plan_hit"] for row in published],["0","0","1"])
                    self.assertEqual([row["plan_invalidated"] for row in published],["0","1","0"])
                    self.assertEqual([row["reconcile_context_attachments"] for row in published],["2","2","0"])
                    for row in published:
                        self.assertEqual(row["validated"],"1")
                        self.assertEqual(row["plan_transfer_calls"],"1")
                        self.assertEqual(row["plan_transfer_roots"],row["output_nodes"])
                    self.assertEqual(first.read_bytes(),frozen.read_bytes())
                    self.assertEqual(whole.read_bytes(),legacy.read_bytes())
                    for path,expected,size in ((first,old.prerequisite_projection(),(15,23,23)),
                            (whole,whole_projection(),(17,32,38)),(legacy,whole_projection(),(17,32,38)),
                            (lowered,whole_projection(-9.),(17,32,38))):
                        graph,nodes,arcs = old.actual_projection(path)
                        self.assertEqual((nodes,arcs),expected)
                        self.assertEqual((len(graph["nodes"]),len(graph["edges"]),
                            sum(len(edge["mutations"]) for edge in graph["edges"])),size)
                    self.assertNotEqual(whole_projection(),old.historical_projection())
                    self.assertEqual([row["graphs"] for row in old.MergerCli.rows(actual,"objects")],["3","4","0"])
                    self.assertEqual(old.MergerCli.rows(actual,"merger_retire")[0]["released_current_bytes"],"0")

    def test_described_whole_command_check_only_and_malformed_forms(self):
        with tempfile.TemporaryDirectory(prefix="ogi-whole-add-grammar-") as temporary:
            script = Path(temporary) / "source.larch"
            script.write_text('load(base,"must-not-open.pb"); const environment=1; merger_begin(grow,base);\n'
                'merger_add(/* builder */ grow,\n base); merger_publish_prepared(out,grow); merger_retire(grow); quit;\n')
            actual = self.invoke(flags=("--script",str(script),"--script-mode","submission","--check"))
            self.assertEqual((actual.returncode,actual.stdout,actual.stderr),(0,"",""))
            for source in ("merger_add(grow);", "merger_add(grow,base,other);", "merger_add(1,base);",
                           'merger_add(grow,"base");', "merger_add(grow,base", "merger_add(grow base);",
                           "merger_add(grow,base+1);"):
                with self.subTest(source=source):
                    script.write_text(source+"\n")
                    actual = self.invoke(flags=("--script",str(script),"--script-mode","submission","--check"))
                    self.assertEqual(actual.returncode,1)
                    self.assertEqual(actual.stdout,"")
                    self.assertIn("larch3:",actual.stderr)

    def test_no_output_or_extra_limit_even_with_all_graph_slots_occupied(self):
        with tempfile.TemporaryDirectory(prefix="ogi-whole-add-quota-") as temporary:
            base = old.MergerCli.fixtures(Path(temporary))[0]
            setup = f'load(base,"{base}"); merger_begin(grow,base); '
            for command in ("merger_add(missing,base);", "merger_add(grow,missing);", "merger_add(base,base);"):
                actual = self.invoke(setup+command+"\n")
                self.assertEqual(actual.returncode,1)
                self.assertEqual(old.MergerCli.rows(actual,"merger_add"),[])
                self.assertNotIn("ownership imbalance",actual.stderr)
            source = "\n".join(f'load(base{i},"{base}");' for i in range(16)) + "\n"
            source += "merger_begin(grow,base0); merger_add(grow,base15); objects; merger_retire(grow);\n"
            source += " ".join(f"drop(base{i});" for i in range(16)) + " objects; quit;\n"
            actual = self.invoke(source,("--controller-bytes","1","--score-bytes","1",
                "--aggregate-bytes",str(96*old.MIB)))
            self.assertEqual((actual.returncode,actual.stderr),(0,""),actual.stderr)
            self.assertEqual(set(old.MergerCli.rows(actual,"merger_add")[0]),set(ADD))
            self.assertEqual(old.MergerCli.rows(actual,"merger_add")[0]["added"],"1")
            rows = old.MergerCli.rows(actual,"objects")
            self.assertEqual([row["graphs"] for row in rows],["16","0"])
            self.assertEqual([row["reserved_bytes"] for row in rows],[str(96*old.MIB),str(64*old.MIB)])
            self.assertTrue(all(row["private_reserved_bytes"]=="0" and row["has_run"]=="0" and len(row)==13 for row in rows))

    def test_partial_command_output_failure_commits_add_once_without_suffix(self):
        with tempfile.TemporaryDirectory(prefix="ogi-whole-add-output-") as temporary:
            root = Path(temporary)
            base = old.MergerCli.fixtures(root)[0]
            never = root / "never.pb"
            type(self).processes += 1
            process = subprocess.Popen([str(OPTIONS.larch3),*old.LIMITS],stdin=subprocess.PIPE,
                stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True,restore_signals=False)
            try:
                process.stdin.write(f'load(base,"{base}");\nmerger_begin(grow,base);\n')
                process.stdin.flush()
                for prefix in ("loaded base ","merger_begin grow "):
                    self.assertTrue(process.stdout.readline().startswith(prefix))
                process.stdin.write("merger_add(grow,")
                process.stdin.flush()
                process.stdout.close()
                process.stdout = None
                process.stdin.write(f'base); save(base,"{never}");\n')
                process.stdin.close()
                process.stdin = None
                _,errors = process.communicate(timeout=30)
                self.assertEqual(process.returncode,1,errors)
                self.assertIn("committed_commands=3;",errors)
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
