#!/usr/bin/env python3
"""Real prepared-DAG submissions, independent literal wire science and D/U/N."""
import argparse
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

from test_larch3_extract_cli import LIMITS, MIB
from test_larch3_merge_subdag_cli import (BASE_STATES, BASE_NAMES, BASE_EDGES,
    DONOR_STATES, DONOR_NAMES, DONOR_EDGES, native_bytes, actual_projection, expected_projection)
from test_larch3_merge_subdags_final_cli import A_STATES, A_NAMES, B_STATES, B_NAMES, B_EDGES, prerequisite_projection

BASE = 'merge_subdags_final_prepared'
TAGS = (BASE, BASE+'_input', BASE+'_donor', BASE+'_preparation', BASE+'_stage', BASE+'_transfer')
SIZES = (64, 10, 36, 50, 32, 20)

class PreparedSubdagsCommandCli(unittest.TestCase):
    processes = 0

    @classmethod
    def tearDownClass(cls):
        print(f'subdags_prepared_command_cli actual_subprocesses={cls.processes}')

    def invoke(self, script='', flags=()):
        type(self).processes += 1
        return subprocess.run([str(OPTIONS.larch3), *LIMITS, *flags], input=script,
                              text=True, capture_output=True, timeout=45)

    def report(self, stdout, destination, n, shared, workers, *, distinct=False, late=False, held=96):
        rows = [line.split() for line in stdout.splitlines() if line.startswith(BASE) and line.split()[1] == destination]
        u = 1 if n == 1 else 2; d = (2 if distinct else 1) if shared else 0
        counts = (1, n+1, d, u, n, 1)
        self.assertEqual([r[0] for r in rows], [tag for tag,count in zip(TAGS,counts) for _ in range(count)])
        groups = []; at = 0
        for size,count in zip(SIZES,counts):
            group = []
            for row in rows[at:at+count]:
                values = dict(item.split('=',1) for item in row[2:]); self.assertEqual(len(values),size)
                self.assertTrue(all(v.isdecimal() and int(v) <= 2**64-1 for v in values.values()))
                group.append({k:int(v) for k,v in values.items()})
            groups.append(group); at += count
        summary,inputs,donors,preparations,stages,transfer = groups; s = summary[0]; t = transfer[0]
        expected = dict(count=n,input_count=n+1,added=n+1,published=1,unique_preparations=u,unique_donors=d,
            shared_donors=int(shared),workers_requested=workers,integration_workers=1,preparation_workers_used=min(u,workers),
            preparation_submitted=u,preparation_succeeded=u,donor_submitted=d,donor_succeeded=d,
            output_nodes=15 if late else 14,output_edges=23 if late else 21,output_mutations=23 if late else 22,
            output_alleles=23 if late else 22,staged=n,attached=n,unique_transfer_sources=d,
            merge_graphs_added=1,merge_source_nodes=11,merge_source_edges=12,
            merge_duplicate_nodes=8 if late else 8*n-3,merge_duplicate_edges=3 if late else 11*n-9,
            merger_current_bytes=0,controller_current_bytes=0,reserved_bytes=(held+32+32+32+u*128+d*16)*MIB)
        for key,value in expected.items(): self.assertEqual(s[key],value,(destination,key,s))
        self.assertEqual(s['preparation_aggregate_reserved_bytes'],s['preparation_source_current_bytes']+
            s['preparation_donor_current_bytes']+s['preparation_controller_current_bytes']+u*128*MIB)
        self.assertEqual([r['index'] for r in inputs],list(range(n+1)))
        for i,r in enumerate(inputs):
            self.assertEqual((r['has_preparation'],r['preparation_index'],r['attempted'],r['added']),
                             (int(i!=0),int(i==2),1,1))
        if n == 3:
            self.assertEqual((inputs[1]['source_slot'],inputs[1]['source_generation']),
                             (inputs[3]['source_slot'],inputs[3]['source_generation']))
            if distinct: self.assertNotEqual(inputs[1]['source_slot'],inputs[2]['source_slot'])
        for i,r in enumerate(donors):
            self.assertEqual((r['index'],r['input_index'],r['prepared'],r['validation_nodes'],r['owner_current_bytes']),
                             (i,i+1,1,11 if late and i==0 else 12,0))
        for i,r in enumerate(preparations):
            self.assertEqual((r['index'],r['input_index'],r['borrowed_donor'],r['donor_index'],r['owner_current_bytes']),
                             (i,i+1,int(shared),i if shared and distinct else 0,0))
            if shared: self.assertEqual((r['validation_nodes'],r['projection_edges'],r['alternative_checks']),(0,0,0))
        for i,r in enumerate(stages):
            second = i == 1
            self.assertEqual((r['index'],r['preparation_index'],r['source_edge'],r['source_parent'],r['source_root']),
                (i,int(second),6 if late and second else 8 if late else 4 if second else 1,
                 3 if late and second else 4 if late else 2 if second else 1,4 if late and second else 5 if late else 3))
            self.assertEqual((r['staged'],r['attached'],r['reused_transfer']),
                             (1,1,int(shared and n>1 and (not distinct or not second))))
        retained = shared and n>1
        for key,value in dict(attempted=int(retained),released=int(retained),calls=int(retained),
            uses=(2 if distinct else n) if retained else 0,roots=(6 if late else 16 if distinct else 8*n) if retained else 0,
            branches=int(retained and not late),memo_hits=(1 if distinct else n-1) if retained and not late else 0).items():
            self.assertEqual(t[key],value,(destination,key,t))
        for stage_key,total_key in (('transfer_branches','branches'),('transfer_memo_hits','memo_hits'),
                                    ('transfer_zeroed_bytes','zeroed_bytes'),('transfer_memo_copy_bytes','memo_copy_bytes')):
            self.assertEqual(sum(r[stage_key] for r in stages),t[total_key])

    def test_real_submissions_all_arities_owners_and_source_free_reload(self):
        with tempfile.TemporaryDirectory(prefix='ogi-prepared-command-') as tmp:
            root = Path(tmp); paths = {k:root/(k+'.pb') for k in ('base','d','a','b')}
            for key,states,names,edges in (('base',BASE_STATES,BASE_NAMES,BASE_EDGES),('d',DONOR_STATES,DONOR_NAMES,DONOR_EDGES),
                                         ('a',A_STATES,A_NAMES,BASE_EDGES),('b',B_STATES,B_NAMES,B_EDGES)):
                paths[key].write_bytes(native_bytes(states,names,edges))
            for storage,workers in (('chain',1),('cdra',4)):
                for shared in (False,True):
                    with self.subTest(storage=storage,shared=shared):
                        out = {k:root/f'{storage}-{int(shared)}-{k}.pb' for k in ('one','two','joined','copies','late','raw-before','raw-after','reload')}
                        script = ''.join(f'load({k},"{v}");\n' for k,v in paths.items())+f'load(copy,"{paths["d"]}");\n'
                        script += f'merge_subdags_final(raw,base,d,1,d,4,d,1);save(raw,"{out["raw-before"]}");\n'
                        script += 'const edge=1;merge_subdags_final_prepared(one,\nbase,d,((edge+0)*1));\n'
                        script += f'save(one,"{out["one"]}");drop(one);\n'
                        script += 'merge_subdags_final_prepared(two,base,d,(3-2),d,2*2);\n'
                        script += f'save(two,"{out["two"]}");drop(two);\n'
                        script += 'const one=1;merge_subdags_final_prepared(joined,base,d,one,\nd,(one+3),d,one);\n'
                        script += 'merge_subdags_final_prepared(copies,base,d,1,copy,4,d,1);\nmerge_subdags_final_prepared(late,base,a,8,b,6,a,8);\n'
                        script += 'drop(base);drop(d);drop(copy);drop(a);drop(b);validate(joined,copies,late,raw);\n'
                        script += ''.join(f'save({k},"{out[k]}");' for k in ('joined','copies','late'))+f'save(raw,"{out["raw-after"]}");\n'
                        script += f'load(reload,"{out["late"]}");drop(late);validate(reload);save(reload,"{out["reload"]}");objects;quit;\n'
                        actual = self.invoke(script,('--aggregate-bytes',str(1024*MIB),'--storage',storage,'--workers',str(workers),'--donor-bytes',str(16*MIB if shared else 0)))
                        self.assertEqual((actual.returncode,actual.stderr),(0,''),actual.stderr)
                        for name,n,distinct,late,held in (('one',1,False,False,96),('two',2,False,False,96),('joined',3,False,False,96),
                                                          ('copies',3,True,False,128),('late',3,True,True,160)):
                            self.report(actual.stdout,name,n,shared,workers,distinct=distinct,late=late,held=held)
                        old = [line for line in actual.stdout.splitlines() if line.startswith('merge_subdags_final ')]
                        self.assertEqual(len(old),1);self.assertEqual(len(dict(w.split('=',1) for w in old[0].split() if '=' in w)),82)
                        for name,path in out.items():
                            graph,nodes,arcs = actual_projection(path);self.assertEqual(graph['reference'],b'AAA')
                            self.assertEqual((nodes,arcs),prerequisite_projection() if name in ('late','reload') else expected_projection(-0. if name=='one' else -3.5),name)
                        self.assertEqual(out['raw-before'].read_bytes(),out['raw-after'].read_bytes())
                        self.assertEqual(out['late'].read_bytes(),out['reload'].read_bytes())

    def test_invalid_donor_limit_before_script_open(self):
        for invalid in ('','-1','18446744073709551616','1x'):
            with self.subTest(invalid=invalid):
                actual = self.invoke(flags=('--donor-bytes',invalid,'--script','/no/such/ogi-prepared-command-input'))
                self.assertEqual(actual.returncode,2);self.assertIn('usage:',actual.stderr)
                self.assertNotIn('open',actual.stderr.lower())

if __name__ == '__main__':
    parser=argparse.ArgumentParser();parser.add_argument('--larch3',type=Path,required=True)
    OPTIONS,remaining=parser.parse_known_args();unittest.main(argv=[sys.argv[0],*remaining])
