#!/usr/bin/env python3
"""Real submissions: four sampling modes, positive refresh/patience, explicit trim/save."""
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

MODES=('minimum','minimum_uniform','all_local','all_uniform')
FAMILY_STATES=tuple((1,0,0) if n==8 else (0,0,0) for n in range(13))
FAMILY_NAMES={9:b'a',10:b'b',11:b'c',12:b'd'}
FAMILY_EDGES=((0,2,0,-0.),(0,8,0,999.),(1,9,0,-3.5),(1,10,1,2.),
 (2,9,0,3.),(2,10,1,4.),(2,11,2,5.),(2,12,3,6.),(3,9,0,7.),(3,7,1,8.),
 (4,9,0,9.),(4,11,1,10.),(5,1,0,11.),(5,11,1,12.),(6,4,0,17.),(6,10,1,18.),
 (7,10,0,19.),(7,11,1,20.),(8,3,0,13.),(8,5,0,14.),(8,6,0,15.),(8,12,1,16.))
CT_STATES=((0,0,0),(0,0,0),(0,0,0),(0,0,0),(0,0,0),(1,1,0),
 (0,0,0),(0,0,0),(0,1,0),(1,1,0),(2,2,0),(0,1,0),(0,1,0),(0,1,0),
 (0,0,0),(0,1,0),(1,1,0),(1,1,0),(1,1,0))
CT_NAMES={2:b'a',5:b'b',7:b'c',8:b'd',9:b'e'}
CT_BASE=((0,1,0,-0.),(1,2,0,2.),(1,3,1,3.),(3,4,1,4.),(3,5,0,5.),
 (4,6,1,6.),(4,7,0,7.),(6,8,0,8.),(6,9,1,9.),(4,10,1,10.),(10,8,0,11.),(10,9,1,12.))
CT_FULL=CT_BASE+((1,11,1,3.),(11,5,0,5.),(11,12,1,4.),(12,7,0,7.),(12,13,1,6.),(13,8,0,8.),(13,9,1,9.),
 (1,14,1,1.),(14,7,1,7.),(14,18,0,1.),(18,17,1,1.),(18,5,0,1.),(17,8,0,8.),(17,9,1,9.),
 (14,15,0,1.),(15,8,1,8.),(15,16,0,1.),(16,9,1,1.),(16,5,0,1.))

def expected(mode,positive,trimmed):
    if positive:
        states=dict(enumerate(CT_STATES)); names=CT_NAMES; edges=CT_FULL
        keep={0,1,2,5,7,8,9,14,15,16} if trimmed else set(states)
    else:
        states=dict(enumerate(FAMILY_STATES)); names=FAMILY_NAMES; edges=FAMILY_EDGES
        if mode>=2:
            states[13]=(0,0,0);edges+=((0,13,0,999.),(13,6,0,15.),(13,12,1,16.))
            if mode==3:edges+=((13,3,0,13.),)
        keep=set(states)
        if trimmed:
            keep={0,2,9,10,11,12}
            if mode>=2:keep|={4,6,13}
            if mode==3:keep|={3,7}
    states={n:s for n,s in states.items() if n in keep}; edges=tuple(e for e in edges if e[0] in keep and e[1] in keep)
    identity=roles(states,names,edges,0)
    arcs=Counter((identity[p],identity[c],clade,struct.pack('<f',weight),
      tuple((i,a,(b,),b'') for i,(a,b) in enumerate(zip(states[p],states[c]),1) if a!=b)) for p,c,clade,weight in edges)
    return Counter(identity.values()),arcs

class OptimizeCommandCli(unittest.TestCase):
    processes=0
    @classmethod
    def tearDownClass(cls):print(f'optimize_command_cli actual_subprocesses={cls.processes}')

    def response(self,stdout,mode,positive):
        rows=[line.split() for line in stdout.splitlines() if line.startswith('merger_optimize')]
        count=1 if positive else 4;iterations=3 if positive else 1
        tags=['merger_optimize']+['merger_optimize_iteration']*iterations+['merger_optimize_initial']*count+['merger_optimize_refresh','merger_optimize_stage']
        self.assertEqual([row[0] for row in rows],tags);self.assertTrue(all(row[1]=='builder' for row in rows))
        fields=[dict(item.split('=',1) for item in row[2:]) for row in rows]
        self.assertEqual([len(row) for row in fields],[63+2*count]+[39]*iterations+[18]*count+[22,21])
        for row in fields:
            for value in row.values():self.assertTrue(value.isdecimal());self.assertLessEqual(int(value),2**64-1)
        fields=[{k:int(v) for k,v in row.items()} for row in fields];summary=fields[0]
        domain=(0,0,1,2)[mode];policy=(0,1,0,0)[mode];scope=(0,1,0,2)[mode]
        source_nodes=91 if positive else (37,37,41,45)[mode];source_edges=84 if positive else (42,42,46,50)[mode]
        nodes=19 if positive else (13,13,14,14)[mode];edges=31 if positive else (22,22,25,26)[mode]
        reservation=(296 if positive else 608)*MIB
        wanted={'sample_seed':1979,'start':12 if positive else 3,'count':count,'max_iterations':4 if positive else 1,'patience':1,
          'max_stages':2 if positive else 1,'pair_cap':64,'max_moves':1 if positive else 3,'sampling_domain':domain,'sampling_policy':policy,
          'initial_source_limit_bytes':32*MIB,'refresh_source_limit_bytes':32*MIB,'initial_tree_limit_bytes':32*MIB,'refresh_enabled':1,'completed':1,
          'completed_iterations':iterations,'observed_pre_iteration_objective':2 if positive else 0,'patience_triggered':int(positive),'iteration_limit_reached':int(not positive),
          'public_add_attempts':8 if positive else 4,'baseline_added':6 if positive else 4,'alternatives_added':2 if positive else 0,'refresh_completed':int(positive),
          'completed_stages':6 if positive else 1,'reserved_bytes':reservation,'cumulative_graphs_added':9 if positive else 5,
          'cumulative_source_nodes':source_nodes,'cumulative_source_edges':source_edges,'cumulative_duplicate_nodes':source_nodes-(9 if positive else 5)-(nodes-1),
          'cumulative_duplicate_edges':source_edges-edges,'initial_source_current_bytes':0,'refresh_source_current_bytes':0,'last_initial_count_scope':scope,
          'last_initial_minimum_trees':int(mode==1),'last_initial_all_trees':4 if mode==3 else 0}
        for key,value in wanted.items():self.assertEqual(summary[key],value,key)
        for k,row in enumerate(fields[1:1+iterations]):
            self.assertEqual(row['start'],12+2*k if positive else 3);self.assertEqual(row['observed_pre_iteration_objective'],(2 if k else 5) if positive else 0)
            self.assertEqual(row['idle_iterations'],int(positive and k==2));self.assertEqual(row['refresh_completed'],int(positive and k==0))
            for i in range(count):
                sampled=(2 if k else 5) if positive else (3 if mode==3 or mode==2 and i in (0,3) else 0)
                self.assertEqual(row[f'sampled_mutations_{i}'],sampled);self.assertEqual(row[f'fitch_score_{i}'],(2 if k else 4) if positive else 0)
        for i,row in enumerate(fields[1+iterations:1+iterations+count]):
            self.assertEqual(row['id'],16 if positive else 3+i);self.assertEqual(row['fitch_score'],2 if positive else 0);self.assertEqual(row['tree_current_bytes'],0)
            self.assertEqual(row['sample_rng_draws'],0 if positive or mode<2 else 2 if mode==3 or i in (0,3) else 1)
        self.assertEqual(fields[-2]['attempted'],0);self.assertEqual(fields[-2]['complete'],0) # LAST iteration only.
        self.assertEqual(fields[-1]['radius'],4 if positive else 2)
        for key in ('evaluated','negative','selected','alternatives_added'):self.assertEqual(fields[-1][key],0,key)

    def test_modes_and_positive_current_to_owned_trim_pipeline(self):
        flags=list(LIMITS);flags[flags.index('--aggregate-bytes')+1]=str(1024*MIB)
        with tempfile.TemporaryDirectory(prefix='ogi-optimize-cli-') as temporary:
            root=Path(temporary);family=root/'family.pb';positive_source=root/'positive.pb'
            family.write_bytes(native_bytes(FAMILY_STATES,FAMILY_NAMES,FAMILY_EDGES))
            positive_source.write_bytes(native_bytes(CT_STATES[:11],CT_NAMES,CT_BASE))
            for scenario in range(5):
                positive=scenario==4;mode=0 if positive else scenario
                for storage,workers in (('chain','1'),('cdra','4')):
                    with self.subTest(mode=MODES[mode],positive=positive,storage=storage):
                        paths={k:root/f'{k}-{scenario}-{storage}.pb' for k in ('before','after','current','best','reloaded')}
                        source=positive_source if positive else family
                        beginning='3*4,2-1' if positive else '1+2,2*2'
                        rounds='2*2,3-2,4-2,8*(4+4),2-1' if positive else '2-1,3-2,4-3,8*(4+4),6-3'
                        script=(f'load(source,"{source}");\nmerger_begin(builder,source);\ndrop(source);\n'
                          f'const unit=1048576;const radix=2;merger_optimize(builder,(1900+79),{beginning},sampling({MODES[mode]},(radix+2)\n'
                          f'*8*unit,2*16*unit),rounds({rounds}));\n'
                          f'merger_publish(full,builder);save(full,"{paths["before"]}");\n'
                          'const unit=1048576;merger_publish_trimmed(best,builder,32*unit);\n'
                          'merger_publish(current,builder);merger_retire(builder);\n'
                          f'save(best,"{paths["best"]}");save(full,"{paths["after"]}");save(current,"{paths["current"]}");\n'
                          f'load(reloaded,"{paths["best"]}");validate(full,best,current,reloaded);save(reloaded,"{paths["reloaded"]}");quit;\n')
                        type(self).processes+=1
                        actual=subprocess.run([str(OPTIONS.larch3),*flags,'--storage',storage,'--workers',workers],input=script,text=True,capture_output=True,timeout=60)
                        self.assertEqual(actual.returncode,0,actual.stderr);self.assertEqual(actual.stderr,'')
                        self.response(actual.stdout,mode,positive)
                        for key in paths:
                            graph,nodes,arcs=actual_projection(paths[key]);self.assertEqual((nodes,arcs),expected(mode,positive,key in ('best','reloaded')),key)
                            self.assertEqual(graph['reference'],b'AAA')
                        self.assertEqual(paths['before'].read_bytes(),paths['after'].read_bytes())
                        self.assertEqual(paths['before'].read_bytes(),paths['current'].read_bytes())
                        self.assertEqual(paths['best'].read_bytes(),paths['reloaded'].read_bytes())

if __name__=='__main__':
    parser=argparse.ArgumentParser();parser.add_argument('--larch3',type=Path,required=True)
    OPTIONS,remaining=parser.parse_known_args();unittest.main(argv=[sys.argv[0],*remaining])
