#!/usr/bin/env python3
"""Twelve --stay processes: four typed policies and fresh submissions."""
import argparse
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from test_larch3_extract_cli import LIMITS
from test_larch3_merge_subdag_cli import native_bytes, actual_projection

STATES=((0,0,0),)+((1,0,0),)*5
NAMES={3:b'c',4:b'a',5:b'b'}
EDGES=((0,1,0,-0.),(1,2,0,2.),(1,3,1,3.),(2,4,0,4.),(2,5,1,5.))
POLICY_KEYS=set("enabled every_step selection sample_seed move_seed radius pair_cap max_steps accept_threshold worsening_budget max_attempts objective_source_bytes fanout_radius_policy fanout_radius fanout_pair_cap fanout_max_moves fanout_acceptance fanout_mode initial_temperature cooling_rate".split())
SUMMARY_KEYS=set("attempted_drifts completed_drifts escapes resumed_iterations pending_resume resumed_previous normal_public_add_attempts drift_public_add_attempts public_add_attempts normal_baseline_added normal_alternatives_added drift_baseline_added drift_endpoint_added drift_checkpoint_added drift_alternatives_added reserved_bytes temporary_allocations temporary_tracked_copy_bytes total_ns".split())
ATTEMPT_KEYS=set("iteration attempt start count attempted walk_completed completed entry_observed post_observed entry_objective post_objective best_objective idle_before idle_after escaped resumed cancelled problem problem_offset public_add_attempts baseline_added endpoint_added checkpoint_added alternatives_added source_nodes source_edges source_mutations post_nodes post_edges post_mutations reserved_bytes total_ns trigger_attempted trigger_completed trigger_limit_reached sampling_policy minimum_trees count_payload_bytes count_nodes count_edges".split())
ROUTING_DEFAULTS=dict(switch_after=2**64-1,min_leaves=2,max_leaves=2**64-1,refresh_enabled=1,refresh_source_limit_bytes=8388608)
LAST_EMPTY_SCORING=dict(last_shortlist_applied=1,last_shortlist_limit=1,last_row0_eligible_candidates=0,
  last_row0_shortlisted_candidates=0,last_native_cost_attempted=0,last_native_cost_completed=0)
def begin(select='uniform',emit='final',mode='minimum',source='bytes'):
    return (f'merger_optimize_drift_begin(builder,1979,12,0,sampling({mode},{source},{source}),'
      f'rounds(4,1,1,64,0),drift({select},{emit},1,0,0,1250,500000,1));')

class DriftGrammarCli(unittest.TestCase):
    processes=0
    @classmethod
    def tearDownClass(cls):
        assert cls.processes==12,cls.processes
        print(f'optimize_drift_grammar_cli actual_subprocesses={cls.processes}')
    def launch(self,root,workers,stdin,select='uniform',emit='final'):
        path=root/'source.pb';path.write_bytes(native_bytes(STATES,NAMES,EDGES))
        script=root/'setup.l3'
        script.write_text(f'load(source,"{path}");merger_begin(builder,source);drop(source);const bytes=8388608;'
          +begin(select,emit,'minimum_uniform' if select=='weighted' else 'minimum')
          +'merger_optimize_status(builder);',encoding='ascii')
        type(self).processes+=1
        return subprocess.run([str(OPTIONS.larch3),*LIMITS,'--workers',str(workers),
          '--storage','chain' if workers==1 else 'cdra','--stay','--script-mode','submission','--script',str(script)],
          input=stdin,text=True,capture_output=True,timeout=90)
    def rows(self,stdout,tag):
        result=[]
        for line in stdout.splitlines():
            if not line.startswith(tag+' '):continue
            parts=line.split();self.assertEqual(parts[1],'builder')
            row=dict(x.split('=',1) for x in parts[2:]);self.assertEqual(len(row),len(parts)-2)
            for key,value in tuple(row.items()):
                if tag=='optimizer_drift_policy' and key in ('initial_temperature','cooling_rate'):
                    row[key]=float(value)
                else:
                    self.assertTrue(value.isdecimal(),(tag,key,value));self.assertLessEqual(int(value),2**64-1)
                    row[key]=int(value)
            result.append(row)
        return result
    def test_four_policies_persist_across_fresh_submissions(self):
        with tempfile.TemporaryDirectory(prefix='ogi-drift-stay-') as temporary:
            root=Path(temporary)
            for select in ('uniform','weighted'):
                for emit in ('final','checkpoints'):
                    for workers in (1,4):
                        with self.subTest(select=select,emit=emit,workers=workers):
                            saved=root/f'owned-{select}-{emit}-{workers}.pb'
                            stdin=('merger_optimize_status(builder);\n'
                              'const chunk=1;merger_optimize_step(builder,chunk);merger_optimize_status(builder);\n'
                              f'merger_publish(owned,builder);merger_retire(builder);save(owned,"{saved}");validate(owned);quit;\n')
                            actual=self.launch(root,workers,stdin,select,emit)
                            self.assertEqual(actual.returncode,0,actual.stderr);self.assertEqual(actual.stderr,'')
                            progress=self.rows(actual.stdout,'optimizer_progress')
                            self.assertEqual([r['next_iteration'] for r in progress],[1,1,1,2,2])
                            for r in progress:
                                self.assertEqual(len(r),21);self.assertEqual(r['initialized'],1)
                                self.assertEqual({key:r[key] for key in ROUTING_DEFAULTS},ROUTING_DEFAULTS)
                                self.assertEqual(r['total_iterations'],4);self.assertEqual(r['best_objective'],1)
                                self.assertEqual((r['attempted_iterations'],r['completed_iterations']),(r['next_iteration'],)*2)
                                self.assertEqual((r['failed'],r['pending_resume'],r['iteration_limit_reached']),(0,0,0))
                                self.assertEqual(r['terminal'],int(r['next_iteration']==2))
                                self.assertEqual(r['patience_triggered'],r['terminal']);self.assertEqual(r['scan_lanes'],workers)
                            expected_policy=dict(enabled=1,every_step=int(emit=='checkpoints'),selection=int(select=='weighted'),
                              sample_seed=1979,move_seed=1979,radius=2,pair_cap=64,max_steps=1,accept_threshold=0,
                              worsening_budget=0,max_attempts=1,objective_source_bytes=8388608,fanout_radius_policy=1,
                              fanout_radius=2,fanout_pair_cap=64,fanout_max_moves=1,fanout_acceptance=0,fanout_mode=0,
                              initial_temperature=1.25,cooling_rate=0.5)
                            policies=self.rows(actual.stdout,'optimizer_drift_policy');self.assertEqual(len(policies),5)
                            for r in policies:self.assertEqual(set(r),POLICY_KEYS);self.assertEqual(r,expected_policy)
                            chunks=self.rows(actual.stdout,'merger_optimize_drift_begin')+self.rows(actual.stdout,'merger_optimize_step')
                            self.assertEqual(len(chunks),2)
                            for r in chunks:
                                self.assertEqual(len(r),32);self.assertEqual(r['admitted'],1)
                                self.assertEqual({key:r[key] for key in ROUTING_DEFAULTS},ROUTING_DEFAULTS)
                                self.assertEqual({key:r[key] for key in LAST_EMPTY_SCORING},LAST_EMPTY_SCORING)
                                self.assertEqual((r['normal_last_whole'],r['normal_last_proper'],r['normal_last_no_eligible']),(1,0,0))
                                self.assertNotIn('last_whole',r)
                            iterations=self.rows(actual.stdout,'optimizer_iteration')
                            self.assertEqual([(r['iteration'],r['start']) for r in iterations],[(0,12),(1,13)])
                            for r in iterations:self.assertEqual(len(r),13);self.assertEqual(r['completed'],1)
                            summaries=self.rows(actual.stdout,'optimizer_drift_summary');self.assertEqual(len(summaries),2)
                            self.assertEqual([r['attempted_drifts'] for r in summaries],[0,1])
                            for r in summaries:
                                self.assertEqual(set(r),SUMMARY_KEYS);self.assertEqual(r['completed_drifts'],r['attempted_drifts'])
                                self.assertEqual((r['escapes'],r['pending_resume'],r['resumed_iterations']),(0,0,0))
                                self.assertEqual(r['public_add_attempts'],r['normal_public_add_attempts']+r['drift_public_add_attempts'])
                            attempts=self.rows(actual.stdout,'optimizer_drift_attempt');self.assertEqual(len(attempts),1)
                            r=attempts[0];self.assertEqual(set(r),ATTEMPT_KEYS)
                            self.assertEqual((r['iteration'],r['attempt'],r['start'],r['count']),(1,0,17,1))
                            self.assertEqual((r['attempted'],r['walk_completed'],r['completed'],r['entry_observed'],r['post_observed']),(1,1,1,1,1))
                            self.assertEqual((r['entry_objective'],r['post_objective'],r['best_objective']),(1,1,1))
                            self.assertEqual((r['escaped'],r['resumed'],r['cancelled'],r['problem']),(0,0,0,0))
                            statuses=self.rows(actual.stdout,'merger_optimize_status');self.assertEqual(len(statuses),3)
                            for r in statuses:
                                self.assertEqual(len(r),12);self.assertEqual((r['initialized'],r['stale'],r['ready'],r['usable'],r['start'],r['count']),(1,0,1,1,12,1))
                                self.assertEqual({key:r[key] for key in ROUTING_DEFAULTS},ROUTING_DEFAULTS)
                            graph,_,_=actual_projection(saved);self.assertEqual(graph['reference'],b'AAA')
                            self.assertEqual({name for name in graph['nodes'].values() if name is not None},{b'a',b'b',b'c'})
                            for node,name in graph['nodes'].items():
                                if name is not None:self.assertEqual(graph['states'][node],(1,0,0))
    def test_constants_reset_without_restarting_cursor(self):
        with tempfile.TemporaryDirectory(prefix='ogi-drift-reset-') as temporary:
            for workers in (1,4):
                actual=self.launch(Path(temporary),workers,'merger_optimize_step(builder,bytes);\n')
                self.assertEqual(actual.returncode,1);self.assertIn('unknown constant name',actual.stderr)
                self.assertIn('committed_commands=4;',actual.stderr)
                self.assertEqual([r['next_iteration'] for r in self.rows(actual.stdout,'optimizer_progress')],[1,1])
                self.assertFalse(self.rows(actual.stdout,'merger_optimize_step'))
    def test_nonminimum_policy_fails_before_new_begin(self):
        with tempfile.TemporaryDirectory(prefix='ogi-drift-invalid-') as temporary:
            for workers in (1,4):
                actual=self.launch(Path(temporary),workers,begin(mode='all_uniform',source='8388608')+'\n')
                self.assertEqual(actual.returncode,1);self.assertIn('requires minimum',actual.stderr)
                self.assertIn('committed_commands=4;',actual.stderr)
                self.assertEqual([r['next_iteration'] for r in self.rows(actual.stdout,'optimizer_progress')],[1,1])
                self.assertEqual(len(self.rows(actual.stdout,'merger_optimize_drift_begin')),1)

if __name__=='__main__':
    parser=argparse.ArgumentParser();parser.add_argument('--larch3',type=Path,required=True)
    OPTIONS,remaining=parser.parse_known_args();unittest.main(argv=[sys.argv[0],*remaining])
