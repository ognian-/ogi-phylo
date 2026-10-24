#!/usr/bin/env python3
"""Actual stdin submissions: canonical tied-genotype trim, then owned save/load."""
import argparse
from collections import Counter
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

from test_larch3_extract_cli import LIMITS, MIB
from test_larch3_merge_subdag_cli import native_bytes, actual_projection, roles

STATES = ((0,0,0),(0,0,0),(1,0,0),(2,0,0),(3,1,1),(0,0,0),(0,0,0),(0,0,0))
NAMES = {5:b'a',6:b'b',7:b'c'}
EDGES = ((0,1,0,-0.),(1,2,0,7.),(1,3,0,-3.5),(1,4,0,-9.),(1,7,1,0.),
         (2,5,0,11.),(2,6,1,13.),(3,5,0,17.),(3,6,1,19.),(4,5,0,23.),(4,6,1,29.))
TAGS = ('merger_publish_trimmed','merger_publish_trimmed_source','merger_publish_trimmed_plan',
        'merger_publish_trimmed_trim','merger_publish_trimmed_verify','merger_publish_trimmed_budget')

def expected(trimmed):
    # Literal exclusion, never a production cost/trim result. Both AB genotypes
    # cost3; TCC costs9 despite the lowest floating weight. Fresh leaf Fitch0.
    states = {i:s for i,s in enumerate(STATES) if not trimmed or i!=4}
    edges = tuple(e for i,e in enumerate(EDGES) if not trimmed or i not in (3,9,10))
    identity = roles(states,NAMES,edges,0)
    arcs = Counter((identity[p],identity[c],clade,struct.pack('<f',weight),
                    tuple((i,a,(b,),b'') for i,(a,b) in enumerate(zip(states[p],states[c]),1) if a!=b))
                   for p,c,clade,weight in edges)
    return Counter(identity.values()),arcs

class TrimCommandCli(unittest.TestCase):
    processes = 0

    @classmethod
    def tearDownClass(cls):
        print(f'trim_command_cli actual_subprocesses={cls.processes}')

    def test_real_submissions_and_source_free_saved_payload(self):
        with tempfile.TemporaryDirectory(prefix='ogi-trim-cli-') as temporary:
            root = Path(temporary); source = root/'input.pb'; source.write_bytes(native_bytes(STATES,NAMES,EDGES))
            for storage,workers in (('chain','1'),('cdra','4')):
                with self.subTest(storage=storage,workers=workers):
                    paths = {key:root/f'{key}-{storage}.pb' for key in ('before','after','current','best','reloaded')}
                    script = (f'load(source,"{source}");\nmerger_begin(builder,source);\nmerger_add(builder,source);\ndrop(source);\n'
                              f'merger_publish(full,builder);save(full,"{paths["before"]}");\n'
                              'const unit=1048576;const factor=2;merger_publish_trimmed(best,\n'
                              'builder,((factor+2)*8)*unit);\n'
                              'merger_publish(current,builder);merger_retire(builder);\n'
                              f'save(best,"{paths["best"]}");save(full,"{paths["after"]}");save(current,"{paths["current"]}");\n'
                              f'load(reloaded,"{paths["best"]}");validate(full,best,current,reloaded);save(reloaded,"{paths["reloaded"]}");quit;\n')
                    type(self).processes += 1
                    actual = subprocess.run([str(OPTIONS.larch3),*LIMITS,'--storage',storage,'--workers',workers],
                                            input=script,text=True,capture_output=True,timeout=45)
                    self.assertEqual(actual.returncode,0,actual.stderr); self.assertEqual(actual.stderr,'')
                    rows = [line.split() for line in actual.stdout.splitlines() if line.startswith(TAGS)]
                    self.assertEqual([row[0] for row in rows],list(TAGS)); self.assertTrue(all(row[1]=='best' for row in rows))
                    fields = [dict(item.split('=',1) for item in row[2:]) for row in rows]
                    self.assertEqual([len(row) for row in fields],[26,12,14,14,11,24])
                    for i,row in enumerate(fields):
                        for key,value in row.items():
                            if i==0 and key in ('builder','result'): continue
                            self.assertTrue(value.isdecimal(),(key,value)); self.assertLessEqual(int(value),2**64-1)
                    self.assertEqual(fields[0]['builder'],'builder'); self.assertNotEqual(fields[0]['result'],'none')
                    for key,value in {'published':1,'output_nodes':7,'output_edges':8,'output_mutations':6,'cumulative_snapshot_calls':2,
                                      'cumulative_graphs_added':2,'cumulative_source_nodes':16,'cumulative_source_edges':22,'reserved_bytes':232*MIB}.items():
                        self.assertEqual(int(fields[0][key]),value,key)
                    self.assertEqual([int(fields[1][k]) for k in ('nodes','edges','mutations')],[8,11,15])
                    self.assertEqual(int(fields[2]['minimum_mutations']),3); self.assertEqual(int(fields[2]['policy']),0)
                    self.assertEqual([int(fields[3][k]) for k in ('nodes','edges','mutations','minimum_mutations')],[7,8,6,3])
                    self.assertEqual(int(fields[4]['complete']),1)
                    self.assertEqual([int(fields[5][k+'_current_bytes']) for k in ('source','controller','score')],[0,0,0])
                    for key in ('before','after','current','best','reloaded'):
                        graph,nodes,arcs = actual_projection(paths[key]); self.assertEqual((nodes,arcs),expected(key in ('best','reloaded')),key)
                        self.assertEqual(graph['reference'],b'AAA')
                    self.assertEqual(paths['before'].read_bytes(),paths['after'].read_bytes())
                    self.assertEqual(paths['before'].read_bytes(),paths['current'].read_bytes())
                    self.assertEqual(paths['best'].read_bytes(),paths['reloaded'].read_bytes())

if __name__ == '__main__':
    parser=argparse.ArgumentParser();parser.add_argument('--larch3',type=Path,required=True)
    OPTIONS,remaining=parser.parse_known_args();unittest.main(argv=[sys.argv[0],*remaining])
