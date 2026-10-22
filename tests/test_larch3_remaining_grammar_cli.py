#!/usr/bin/env python3
"""Six whole-command grammars, old scientific wires and real stream lifetime."""
import argparse
from collections import Counter
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

from test_larch3_extract_cli import LIMITS
from test_larch3_fragment_spr_cli import fragment_fixture
from test_larch3_merge_prepared_cli import actual_projection, numbers, roles


def literal_parent():
    # Independent input roles: (((L0,L1),(L2,L3)),L4), fixed AAA UA,
    # C at site2 throughout the real tree, noisy site1 inner C/G genomes.
    bases = (0,0,1,2,2,0,1,0,1,0)
    states = {n:(b,int(n != 0),0) for n,b in enumerate(bases)}
    names = {n:f"L{n-5}".encode("ascii") for n in range(5,10)}
    parents = (0,0,1,2,2,3,3,4,4,1)
    clades, edges = [0]*10, []
    for child in range(1,10):
        p = parents[child]
        edges.append((p,child,clades[p],0.0))
        clades[p] += 1
    keys = roles(states,names,edges,0)
    arcs = Counter()
    for p,c,k,w in edges:
        mutations = tuple((i,a,(b,),b"") for i,(a,b) in enumerate(zip(states[p],states[c]),1) if a != b)
        arcs[keys[p],keys[c],k,struct.pack("<f",w),mutations] += 1
    return Counter(keys.values()), arcs


class RemainingGrammarCli(unittest.TestCase):
    processes = 0

    @classmethod
    def tearDownClass(cls):
        print(f"remaining_grammar_cli actual_subprocesses={cls.processes}")

    def invoke(self, source="", flags=()):
        type(self).processes += 1
        return subprocess.run([str(OPTIONS.larch3),*LIMITS,*flags],input=source,
                              text=True,capture_output=True,timeout=30)

    @staticmethod
    def rows(actual, tag):
        return [dict(p.split("=",1) for p in line.split() if "=" in p)
                for line in actual.stdout.splitlines() if line.split() and line.split()[0] == tag]

    def okay(self, actual):
        self.assertEqual((actual.returncode,actual.stderr),(0,""),actual.stderr)

    def checked(self, root, source):
        script = root / "check.l3"
        script.write_text(source,encoding="ascii")
        return self.invoke(flags=("--script",str(script),"--script-mode","submission","--check",
                                  "--aggregate-bytes","1","--output-bytes","1"))

    def rejected(self, actual, message):
        self.assertEqual((actual.returncode,actual.stdout),(1,""),actual.stderr)
        self.assertIn("committed_commands=0;",actual.stderr)
        self.assertIn(message,actual.stderr)
        self.assertNotIn("ownership imbalance",actual.stderr)

    def test_all_real_arities_old_science_and_source_free_publication(self):
        with tempfile.TemporaryDirectory(prefix="ogi-remaining-science-") as temporary:
            exports = []
            for storage,workers in (("chain",1),("cdra",4)):
                root = Path(temporary) / storage
                root.mkdir()
                fixture = root / "source.pb"
                fixture.write_bytes(fragment_fixture())
                controls = [root/f"unchanged-{i}.pb" for i in range(6)]
                final = root / "changed.pb"
                commands = [f'load(source,"{fixture}");', 'sample(parent,source,1979,12);',
                    'const seed=2700+3*6; const start=3*4; const node=1+1; const trials=(1+1)*2;',
                    'clades(parent,0,1+1,5,2*16,64);',
                    'begin(run,parent,node,node,node,node,2-1,3-2,seed); inspect(run); retire(run);',
                    'extract_many(part,parent,node,4,5);']
                for count in range(1,5):
                    prefix = "improved" if count == 4 else f"s{count}"
                    commands.append(f'spr({prefix},seed,start,trials,'+','.join(['part_0']*count)+');')
                    commands.extend(f'drop({prefix}_{i});' for i in range(count) if count != 4 or i != 0)
                commands += ['merge_clade(control,parent,(node),part_0);',f'save(control,"{controls[0]}"); drop(control);']
                for count in range(1,4):
                    commands += ['merge_clades(control,parent,'+','.join(['node,part_0']*count)+');',
                                 f'save(control,"{controls[count]}"); drop(control);']
                for count in range(1,3):
                    commands += ['merge_clades_into(control,parent,parent,'+','.join(['node,part_0']*count)+');',
                                 f'save(control,"{controls[3+count]}"); drop(control);']
                commands += ['merge_clade(joined,parent,(node+\n0),improved_0);',
                    'drop(source); drop(parent); drop(part_0); drop(part_1); drop(part_2); drop(improved_0);',
                    'objects; validate(joined);',f'save(joined,"{final}"); drop(joined); objects; quit;']
                # Constants deliberately share ONE source, not independent REPL lines.
                script = root / "pipeline.l3"
                script.write_text('\n'.join(commands)+'\n',encoding="ascii")
                actual = self.invoke(flags=("--storage",storage,"--workers",str(workers),
                                            "--script",str(script),"--script-mode","submission"))
                self.okay(actual)
                begun = self.rows(actual,"begun")
                self.assertEqual(len(begun),1)
                self.assertEqual(set(begun[0]),set("source generation waves trials_per_anchor_wave seed reserved_bytes".split()))
                numbers(self,begun[0],waves=1,trials_per_anchor_wave=1,seed=2718)
                numbers(self,self.rows(actual,"inspect")[0],attempted_waves=0,completed_waves=0,queries=0)
                self.assertEqual(len(self.rows(actual,"retired")),1)
                page = self.rows(actual,"clades")
                self.assertEqual(len(page),1)
                # The compound slot:generation handle is ONE of 18 wire keys.
                self.assertEqual(set(page[0]),set("handle cursor min_leaves max_leaves scan limit source_nodes source_edges "
                    "prepared_nodes prepared_edges examined rows next_cursor done reused_atlas index_bytes prepare_ns scan_ns".split()))
                numbers(self,page[0],cursor=0,min_leaves=2,max_leaves=5,scan=32,limit=64,
                        source_nodes=10,source_edges=9,examined=10,rows=4,next_cursor=10,done=1,reused_atlas=0)
                self.assertEqual(sorted((int(r["subtree_nodes"]),int(r["subtree_leaves"])) for r in self.rows(actual,"clade")),
                                 [(3,2),(3,2),(7,4),(9,5)])
                batches = self.rows(actual,"spr")
                self.assertEqual([r["count"] for r in batches],["1","2","3","4"])
                jobs = self.rows(actual,"spr_job")
                self.assertEqual(len(jobs),10)
                for batch in batches:
                    self.assertEqual(len(batch),51)
                    numbers(self,batch,seed=2718,start=12,trials=4,published=int(batch["count"]),
                            runtime_workers_prepared=workers,controller_current_bytes=0)
                for job in jobs:
                    self.assertEqual(len(job),142)
                    numbers(self,job,initial_score=2,initial_ua_score=0,completed_trials=4,query_count=5,
                            assigned_dp_passes=2,working_current_bytes=0)
                    self.assertEqual(job["final_score"],job["assigned_score"])
                    self.assertEqual(job["final_ua_score"],job["assigned_ua_score"])
                    if job["id"] == "12": numbers(self,job,final_score=1,final_ua_score=0,accepted=1)
                self.assertEqual(len(self.rows(actual,"spr_trial")),40)
                single = self.rows(actual,"merge_clade")
                self.assertEqual(len(single),2)
                for tag,counts,size in (("merge_clades",[1,2,3],105),("merge_clades_into",[1,2],112)):
                    summaries = self.rows(actual,tag)
                    self.assertEqual([int(r["count"]) for r in summaries],counts)
                    for row,count in zip(summaries,counts):
                        self.assertEqual(len(row),size)
                        numbers(self,row,added=count,workers_requested=workers,workers_used=1,published=1,validated=1,
                                output_nodes=10,output_edges=9,output_mutations=8,snapshot_calls=1,
                                anchored_calls=count,controller_current_bytes=0,merger_current_bytes=0)
                    requests = self.rows(actual,tag+"_request")
                    self.assertEqual(len(requests),sum(counts))
                    for request in requests:
                        self.assertEqual(len(request),18)
                        numbers(self,request,source_node=2,subtree_nodes=7,subtree_leaves=4,boundary_entries=1,added=1,problem=0)
                for path in controls:
                    graph,nodes,arcs = actual_projection(path)
                    self.assertEqual((nodes,arcs),literal_parent())
                    self.assertEqual(path.read_bytes(),controls[0].read_bytes())
                self.assertGreater(int(single[-1]["output_nodes"]),10)
                self.assertGreater(int(single[-1]["output_edges"]),9)
                graph,_,_ = actual_projection(final)
                self.assertEqual({name:graph["states"][n] for n,name in graph["nodes"].items() if name is not None},
                                 {f"L{i}".encode("ascii"):(i%2 if i != 4 else 0,1,0) for i in range(5)})
                self.assertEqual([r["graphs"] for r in self.rows(actual,"objects")],["1","0"])
                numbers(self,self.rows(actual,"validated")[0],count=1,succeeded=1)
                numbers(self,self.rows(actual,"objects")[-1],main_owned_bytes=192,private_owned_bytes=0,private_reserved_bytes=0)
                exports.append(final.read_bytes())
            self.assertEqual(exports[0],exports[1])

    def test_all_pure_signatures_full_expression_and_name_boundaries(self):
        with tempfile.TemporaryDirectory(prefix="ogi-remaining-positive-") as temporary:
            root = Path(temporary)
            source = 'const c0=0;'+''.join(f'const c{i}=c{i-1};' for i in range(1,22))
            expression31 = '+'.join(['1']*16)
            for count in range(1,5):
                source += f'spr({"p"*61},{expression31},c21,1,'+','.join(['tree']*count)+');\n'
            source += f'begin({"n"*63},tree,0,(1+\n1),3*3,{"("*8}1{")"*8},1,8,c21);\n'
            source += 'clades(tree,c21,2,2+3,1,64); merge_clade(out,parent,0,fragment);\n'
            for count in range(1,4): source += 'merge_clades(out,parent,'+','.join(['c21,fragment']*count)+');\n'
            for count in range(1,3): source += 'merge_clades_into(out,base,parent,'+','.join(['c21,fragment']*count)+');\n'
            actual = self.checked(root,source)
            self.okay(actual)
            self.assertEqual(actual.stdout,"")

    def test_checked_policies_and_unchanged_caps(self):
        with tempfile.TemporaryDirectory(prefix="ogi-remaining-policy-") as temporary:
            root = Path(temporary)
            cases = (
                ('spr(p,'+'+'.join(['1']*17)+',0,1,t);','exceeds 32 tokens'),
                ('begin(r,t,'+'('*9+'1'+')'*9+',2,3,4,1,1,1);','parenthesis depth 8'),
                ('clades(t,18446744073709551615*2,2,5,1,1);','uint64 multiplication overflow'),
                ('merge_clades_into(o,b,p,missing+1,f);','unknown constant name'),
                ('const path="x"; merge_clade(o,p,path,f);','requires a uint64 constant'),
                ('begin(r,t,1,2,3,4,0,missing,1);','WAVES must be 1..4'),
                ('begin(r,t,1,2,3,4,1,9,1);','TRIALS must be 1..8'),
                ('spr(p,1,0,0,t);','TRIALS must be 1..8'),
                ('clades(t,0,1,0-1,1,1);','MIN_LEAVES must be at least 2'),
                ('clades(t,0,2,1,1,1);','MAX_LEAVES must be at least MIN_LEAVES'),
                ('clades(t,0,2,5,0,1);','SCAN must be positive'),
                ('clades(t,0,2,5,1,65);','LIMIT must be 1..64'),
                ('spr(p,1,18446744073709551615,missing,a,b);','START + source count - 1 exceeds uint64 range'),
                ('spr('+'p'*62+',1,0,1,t);','PREFIX exceeds 61 bytes'),
                ('merge_clades(o,p,1,'+'n'*64+');','object name exceeds 63 bytes'),
                (''.join(f'const c{i}=1;' for i in range(23))+'clades(t,0,2,5,1,1);','exceeds 22 constant declarations'))
            for source,message in cases:
                with self.subTest(source=source): self.rejected(self.checked(root,source),message)

    def test_arity_source_order_syntax_then_all_names_before_folding(self):
        with tempfile.TemporaryDirectory(prefix="ogi-remaining-priority-") as temporary:
            root = Path(temporary)
            arities = ('spr("bad",missing,0,1);','begin("bad",t,missing,1,1,1,1,1,1,0);',
                       'clades("bad",missing,1,1,1);','merge_clade("bad",p,missing);',
                       'merge_clades("bad",p,missing,f,1);','merge_clades_into("bad",b,p,missing);')
            for source in arities:
                actual = self.checked(root,source)
                self.rejected(actual,'expected '+source.split('(')[0]+'(')
                self.assertNotIn('unknown constant',actual.stderr)
            templates = ('spr(p,{expression},0,1,{name});', 'merge_clade(o,p,{expression},{name});',
                         'merge_clades(o,p,{expression},{name});', 'merge_clades_into(o,b,p,{expression},{name});')
            for template in templates:
                # Syntax walks ORIGINAL roles left-to-right without folding.
                source = template.format(expression='1+',name='(fragment)')
                actual = self.checked(root,source)
                self.rejected(actual,'expected unsigned integer or parenthesized expression')
                self.assertIn(f'(offset {source.index("1+")})',actual.stderr)
                # A later lexical NAME failure precedes earlier arithmetic meaning.
                source = template.format(expression='0-1',name='(fragment)')
                actual = self.checked(root,source)
                self.rejected(actual,'expected '+source.split('(')[0]+'(')
                self.assertIn(f'(offset {source.index("(fragment)")})',actual.stderr)
                self.assertNotIn('underflow',actual.stderr)
                # Valid role syntax: validate ALL NAME lengths before ANY fold.
                actual = self.checked(root,template.format(expression='0-1',name='n'*64))
                self.rejected(actual,'object name exceeds 63 bytes')
                self.assertNotIn('underflow',actual.stderr)

    def test_real_stream_need_input_and_output_failures_are_once_only(self):
        with tempfile.TemporaryDirectory(prefix="ogi-remaining-stream-") as temporary:
            root = Path(temporary)
            path = root / "source.pb"
            path.write_bytes(fragment_fixture())
            actual = self.invoke(f'load(source,"{path}");\nsample(parent,source,1979,12);\n'
                'clades(parent,(0+\n0),2,5,32,64);\nbegin(run,parent,2,2,2,2,(0+\n1),1,2718);\n'
                'retire(run); drop(parent); drop(source); objects; quit;\n')
            self.okay(actual)
            self.assertEqual(len(self.rows(actual,'loaded')),1)
            self.assertEqual(len(self.rows(actual,'clades')),1)
            self.assertEqual(len(self.rows(actual,'begun')),1)
            numbers(self,self.rows(actual,'objects')[-1],graphs=0,main_owned_bytes=192)
            cases = (('spr(out,2718,12,(2+\n','2),parent);',False,3),
                     ('begin(run,parent,2,2,2,2,(0+\n','1),1,2718);',False,3),
                     ('merge_clades_into(out,parent,parent,(1+\n','1),fragment);',True,4))
            for index,(prefix,completion,extract,committed) in enumerate(cases):
                never = root / f'never-{index}.pb'
                type(self).processes += 1
                process = subprocess.Popen([str(OPTIONS.larch3),*LIMITS],stdin=subprocess.PIPE,
                    stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True,restore_signals=False)
                try:
                    for line,tag in ((f'load(source,"{path}");\n','loaded source '),
                                     ('sample(parent,source,1979,12);\n','sampled parent ')):
                        process.stdin.write(line); process.stdin.flush()
                        self.assertTrue(process.stdout.readline().startswith(tag))
                    if extract:
                        process.stdin.write('extract(fragment,parent,2);\n'); process.stdin.flush()
                        self.assertTrue(process.stdout.readline().startswith('extracted fragment '))
                    process.stdin.write(prefix); process.stdin.flush()
                    process.stdout.close(); process.stdout = None
                    _,error = process.communicate(completion+f' save(source,"{never}");\n',timeout=30)
                    self.assertEqual(process.returncode,1,error)
                    self.assertIn(f'committed_commands={committed};',error)
                    self.assertIn('command output failed',error)
                    self.assertFalse(never.exists())
                finally:
                    if process.poll() is None: process.kill(); process.communicate()


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--larch3',type=Path,required=True)
    OPTIONS,remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0],*remaining])
