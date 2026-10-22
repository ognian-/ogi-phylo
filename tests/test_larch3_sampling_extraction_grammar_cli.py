#!/usr/bin/env python3
"""Original numeric ranges and unchanged sampling/extraction through real CLI."""
import argparse
from collections import Counter
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

import test_larch3_merge_prepared_cli as wire
from test_larch3_sample_min_many_cli import OLD_SUMMARY, JOB


def tree_signature():
    states = dict(enumerate(wire.STATES))
    edges = tuple((p,c,k,-0. if i == 0 else 1.) for i,(p,c,k) in enumerate(wire.AB))
    keys = wire.roles(states, wire.NAMES, edges, 0)
    arcs = Counter()
    for p,c,k,weight in edges:
        changes = () if states[p] == states[c] else ((1,states[p][0],states[c],b""),)
        arcs[keys[p],keys[c],k,struct.pack("<f",weight),changes] += 1
    return Counter(keys.values()), arcs


class SamplingExtractionGrammarCli(unittest.TestCase):
    processes = 0

    @classmethod
    def tearDownClass(cls):
        print(f"sampling_extraction_grammar_cli actual_subprocesses={cls.processes}")

    def invoke(self, source="", flags=()):
        type(self).processes += 1
        return subprocess.run([str(OPTIONS.larch3), *wire.LIMITS, *flags], input=source,
                              text=True, capture_output=True, timeout=30)

    rows = staticmethod(wire.MergePreparedCli.rows)

    def okay(self, actual):
        self.assertEqual((actual.returncode, actual.stderr), (0,""), actual.stderr)

    def rejected(self, actual, committed=0):
        self.assertEqual(actual.returncode, 1, actual.stderr)
        self.assertEqual(actual.stdout, "")
        self.assertIn(f"committed_commands={committed};", actual.stderr)

    def checked(self, root, source, flags=()):
        script = root / "check.l3"
        script.write_text(source, encoding="ascii")
        return self.invoke(flags=("--script",str(script),"--script-mode","submission","--check",*flags))

    def test_real_expression_pipeline_and_independently_owned_survivors(self):
        with tempfile.TemporaryDirectory(prefix="ogi-numeric-pipeline-") as temporary:
            exported = []
            for storage, workers in (("chain",1),("cdra",4)):
                root = Path(temporary) / storage
                root.mkdir()
                fixture = root / "source.pb"
                fixture.write_bytes(wire.fixture())
                parent = root / "parent.pb"
                batches = [root/f"batch-{i}.pb" for i in range(4)]
                source = (f'load(source,"{fixture}");\n'
                          'const seed=2000-21; const start=3+3*3; const inner=4-1*2; const leaf=2*2;\n'
                          'sample(parent,source,(seed),start);\n'
                          'sample_batch(batch,source,(seed+\n0),start,1+3);\n'
                          'drop(source);\n' + f'save(parent,"{parent}");\n')
                source += ''.join(f'save(batch_{i},"{path}");\n' for i,path in enumerate(batches))
                source += ('validate(batch_0,batch_1,batch_2,batch_3);\n'
                           'extract(single,parent,(inner\n));\n'
                           'extract_many(parts,parent,1,(inner),leaf,1+1);\n'
                           'drop(parent); validate(single,parts_0,parts_1,parts_2); validate(parts_3);\n')
                source += ''.join(f'drop(batch_{i});' for i in range(4))
                source += 'drop(single);' + ''.join(f'drop(parts_{i});' for i in range(4)) + 'objects; quit;\n'
                # Constants are submission-local, not persistent REPL bindings.
                script = root / "pipeline.l3"
                script.write_text(source,encoding="ascii")
                actual = self.invoke(flags=("--storage",storage,"--workers",str(workers),
                                            "--script",str(script),"--script-mode","submission"))
                self.okay(actual)
                sampled = self.rows(actual,"sampled")
                self.assertEqual(len(sampled),1)
                wire.numbers(self,sampled[0],seed=1979,id=12,loads=1)
                summary = self.rows(actual,"sample_batch")
                self.assertEqual(len(summary),1)
                self.assertEqual(set(summary[0]),set(OLD_SUMMARY))
                wire.numbers(self,summary[0],seed=1979,start=12,count=4,published=4,source_prepared=1,
                             workers_requested=workers,workers_used=workers,submitted=4,succeeded=4,
                             failed=0,cancelled=0,cancelled_jobs=0,controller_current_bytes=0)
                jobs = self.rows(actual,"sample_job")
                self.assertEqual(len(jobs),4)
                for i,job in enumerate(jobs):
                    self.assertEqual(set(job),set(JOB))
                    wire.numbers(self,job,id=12+i,status=2,problem=0,selected_nodes=6,selected_edges=5,
                                 selected_mutations=5,selected_alleles=5,choice_groups=0,rng_draws=0,
                                 source_edges_examined=5)
                for path in (parent,*batches):
                    graph,nodes,arcs = wire.actual_projection(path)
                    self.assertEqual((nodes,arcs),tree_signature())
                    self.assertEqual({name:graph["states"][n] for n,name in graph["nodes"].items() if name is not None},
                                     {b"a":(0,),b"b":(1,),b"c":(2,)})
                    self.assertEqual(path.read_bytes(),parent.read_bytes())
                single = self.rows(actual,"extracted")
                self.assertEqual(len(single),1)
                wire.numbers(self,single[0],source_node=2,source_parent=1,source_edge=1,
                             extraction_nodes=4,extraction_edges=3,extraction_leaves=2,boundary_entries=1,
                             output_mutations=3,output_alleles=3,published=1,verified=1)
                many = self.rows(actual,"extract_many")
                self.assertEqual(len(many),1)
                wire.numbers(self,many[0],count=4,published=4,atlas_nodes=6,atlas_edges=5,atlas_leaves=3,
                             cancelled=0,controller_current_bytes=0)
                fragments = self.rows(actual,"extract_job")
                self.assertEqual(len(fragments),4)
                expected = ((1,6,5,3,0,5),(2,4,3,2,1,3),(4,2,1,1,1,1),(2,4,3,2,1,3))
                identities = set()
                for i,(fragment,values) in enumerate(zip(fragments,expected)):
                    node,nodes,edges,leaves,boundary,mutations = values
                    wire.numbers(self,fragment,input=i,source_node=node,extraction_nodes=nodes,
                                 extraction_edges=edges,extraction_leaves=leaves,boundary_entries=boundary,
                                 output_mutations=mutations,output_alleles=mutations,published=1,verified=1,problem=0)
                    identities.add((fragment["handle_slot"],fragment["handle_generation"]))
                self.assertEqual(len(identities),4)  # repeated INNER still owns a distinct result
                self.assertEqual([r["count"] for r in self.rows(actual,"validated")],["4","4","1"])
                wire.numbers(self,self.rows(actual,"objects")[-1],graphs=0,main_owned_bytes=192,private_owned_bytes=0)
                exported.append(parent.read_bytes())
            self.assertEqual(exported[0],exported[1])

    def test_pure_all_signatures_original_ranges_and_positive_limits(self):
        with tempfile.TemporaryDirectory(prefix="ogi-numeric-positive-") as temporary:
            root = Path(temporary)
            declarations = 'const c0=1;' + ''.join(f'const c{i}=c{i-1};' for i in range(1,22))
            expression31 = '+'.join(['1']*16)  # valid binary expressions have ODD token counts
            depth8 = '('*8+'1'+')'*8
            source = declarations + f'\nsample({"n"*63},absent,{expression31},{depth8});\n'
            source += f'sample_batch({"p"*61},absent,2000-21,c21,1+3); extract({"n"*63},absent,0);\n'
            for count in range(1,5):
                source += 'extract_many('+"p"*61+',absent,'+','.join(('1','(1+\n1)','3*3','c21')[:count])+');\n'
            source += 'sample_batch(last,absent,0,18446744073709551615,1);\n'
            actual = self.checked(root,source,("--aggregate-bytes","1","--controller-bytes","1","--output-bytes","1"))
            self.okay(actual)
            self.assertEqual(actual.stdout,"")

    def test_checked_numeric_semantics_and_existing_bounds(self):
        with tempfile.TemporaryDirectory(prefix="ogi-numeric-boundaries-") as temporary:
            root = Path(temporary)
            cases = (
                ('sample(t,absent,'+'+'.join(['1']*17)+',0);','exceeds 32 tokens'),
                ('extract(f,absent,'+'('*9+'1'+')'*9+');','parenthesis depth 8'),
                ('sample(t,absent,18446744073709551615+1,0);','uint64 addition overflow'),
                ('extract(f,absent,0-1);','uint64 subtraction underflow'),
                ('sample(t,absent,18446744073709551615*2,0);','uint64 multiplication overflow'),
                ('extract_many(f,absent,missing+1);','unknown constant name'),
                ('const path="x"; sample(t,absent,path,0);','requires a uint64 constant'),
                ('sample_batch(b,absent,1,0,0);','COUNT must be 1..4'),
                ('sample_batch(b,absent,1,0,1+4);','COUNT must be 1..4'),
                ('sample_batch(b,absent,1,18446744073709551615,1+1);','START + COUNT - 1 exceeds uint64 range'),
                ('sample_batch('+"p"*62+',absent,1,0,1);','PREFIX exceeds 61 bytes'),
                ('extract_many('+"p"*62+',absent,1);','PREFIX exceeds 61 bytes'),
                ('sample('+"n"*64+',absent,1,0);','object name exceeds 63 bytes'),
                ('extract('+"n"*64+',absent,1);','object name exceeds 63 bytes'),
                (''.join(f'const c{i}=1;' for i in range(23))+'sample(t,absent,1,0);','exceeds 22 constant declarations'))
            for source,message in cases:
                actual = self.checked(root,source)
                self.rejected(actual)
                self.assertIn(message,actual.stderr)

    def test_arity_before_roles_and_syntax_before_constant_folding(self):
        with tempfile.TemporaryDirectory(prefix="ogi-numeric-priority-") as temporary:
            root = Path(temporary)
            wrong_arity = ('sample("bad",absent,unknown+1);',
                           'sample_batch("bad",absent,unknown+1,0);',
                           'extract("bad",absent,unknown+1,7);',
                           'extract_many("bad",absent,unknown+1,2,3,4,5);')
            for source in wrong_arity:
                actual = self.checked(root,source)
                self.rejected(actual)
                self.assertIn('expected '+source.split('(')[0]+'(',actual.stderr)
                self.assertNotIn('unknown constant',actual.stderr)
            malformed = ('sample(t,absent,18446744073709551615+1+,12);',
                         'sample_batch(b,absent,unknown+,12,1);',
                         'extract(f,absent,0-1+);',
                         'extract_many(b,absent,18446744073709551616+,1);')
            for source in malformed:
                actual = self.checked(root,source)
                self.rejected(actual)
                self.assertIn('expected unsigned integer or parenthesized expression',actual.stderr)
                for semantic in ('overflow','underflow','unknown constant','within uint64'):
                    self.assertNotIn(semantic,actual.stderr)
            actual = self.checked(root,'sample(t,absent,(1,2),0);')
            self.rejected(actual)
            self.assertIn("expected ')' in numeric expression",actual.stderr)
            actual = self.checked(root,'sample(t,absent,1,0)(1);')
            self.rejected(actual)
            self.assertIn('expected sample(',actual.stderr)

    def test_need_input_output_failures_consume_successful_batch_once(self):
        with tempfile.TemporaryDirectory(prefix="ogi-numeric-epipe-") as temporary:
            root = Path(temporary)
            path = root / "source.pb"
            path.write_bytes(wire.fixture())
            for extract in (False,True):
                never = root / ("extract-never.pb" if extract else "sample-never.pb")
                type(self).processes += 1
                process = subprocess.Popen([str(OPTIONS.larch3),*wire.LIMITS],stdin=subprocess.PIPE,
                                           stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True,restore_signals=False)
                try:
                    process.stdin.write(f'load(source,"{path}");\n')
                    process.stdin.flush()
                    self.assertTrue(process.stdout.readline().startswith('loaded source '))
                    if extract:
                        process.stdin.write('sample(parent,source,1979,12);\n')
                        process.stdin.flush()
                        self.assertTrue(process.stdout.readline().startswith('sampled parent '))
                    process.stdin.write('extract_many(parts,parent,(1+\n' if extract else 'sample_batch(batch,source,(1979+\n')
                    process.stdin.flush()
                    process.stdout.close()
                    process.stdout = None
                    completion = '1),4);' if extract else '0),12,1+1);'
                    _,error = process.communicate(completion+f' save(source,"{never}");\n',timeout=30)
                    self.assertEqual(process.returncode,1,error)
                    self.assertIn(f'committed_commands={3 if extract else 2};',error)
                    self.assertIn('command output failed',error)
                    self.assertFalse(never.exists())
                finally:
                    if process.poll() is None:
                        process.kill()
                        process.communicate()


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--larch3",type=Path,required=True)
    OPTIONS,remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0],*remaining])
