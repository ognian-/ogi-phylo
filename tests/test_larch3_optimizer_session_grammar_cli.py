#!/usr/bin/env python3
"""Real optimizer begin/step/status submissions and persistent --stay state."""
import argparse
from collections import Counter
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest
from test_larch3_extract_cli import LIMITS
from test_larch3_merge_subdag_cli import native_bytes, actual_projection, roles

STATES=((0,0,0),)+((1,0,0),)*5
NAMES={3:b'c',4:b'a',5:b'b'}
EDGES=((0,1,0,-0.),(1,2,0,2.),(1,3,1,3.),(2,4,0,4.),(2,5,1,5.))
MODES=('minimum','minimum_uniform','all_local','all_uniform')
LAST_EMPTY_SCORING=dict(last_shortlist_applied=1,last_shortlist_limit=1,last_row0_eligible_candidates=0,
  last_row0_shortlisted_candidates=0,last_native_cost_attempted=0,last_native_cost_completed=0)
def routing_defaults(proper):
    return dict(switch_after=0 if proper else 2**64-1,min_leaves=2,max_leaves=2 if proper else 2**64-1,
      refresh_enabled=1,refresh_source_limit_bytes=8388608)
def expected():
    ids=roles(dict(enumerate(STATES)),NAMES,EDGES,0)
    arcs=Counter((ids[p],ids[c],k,struct.pack('<f',weight),
        tuple((i,a,(b,),b'') for i,(a,b) in enumerate(zip(STATES[p],STATES[c]),1) if a!=b))
        for p,c,k,weight in EDGES)
    return Counter(ids.values()),arcs

class SessionGrammarCli(unittest.TestCase):
    processes=0
    @classmethod
    def tearDownClass(cls):
        assert cls.processes==12,cls.processes
        print(f'optimizer_session_cli actual_subprocesses={cls.processes}')
    def launch(self,root,mode,workers,stdin):
        path=root/'source.pb';path.write_bytes(native_bytes(STATES,NAMES,EDGES))
        script=root/'setup.l3'
        script.write_text(f'load(source,"{path}");merger_begin(builder,source);drop(source);const bytes=8388608;'
          f'merger_optimize_begin(builder,1979,12,0,sampling({mode},bytes,bytes),rounds(6,6,1,64,0));'
          'merger_optimize_status(builder);',encoding='ascii')
        type(self).processes+=1
        return subprocess.run([str(OPTIONS.larch3),*LIMITS,'--workers',str(workers),
          '--storage','chain' if workers==1 else 'cdra','--stay','--script-mode','submission','--script',str(script)],
          input=stdin,text=True,capture_output=True,timeout=90)
    def rows(self,stdout,tag):
        result=[]
        for line in stdout.splitlines():
            if not line.startswith(tag+' '):continue
            parts=line.split();self.assertEqual(parts[1],'builder')
            row=dict(x.split('=',1) for x in parts[2:])
            self.assertEqual(len(row),len(parts)-2)
            for v in row.values():
                self.assertTrue(v.isdecimal());self.assertLessEqual(int(v),2**64-1)
            result.append({k:int(v) for k,v in row.items()})
        return result

    def test_persistent_whole_then_proper_four_modes(self):
        with tempfile.TemporaryDirectory(prefix='ogi-session-stay-') as temporary:
            root=Path(temporary)
            for mode in MODES:
                for workers in (1,4):
                    with self.subTest(mode=mode,workers=workers):
                        saved=root/f'owned-{mode}-{workers}.pb'
                        stdin=('merger_optimize_status(builder);\n'
                          'const chunk=2;merger_optimize_step(builder,chunk);merger_optimize_status(builder);\n'
                          'merger_optimize_step(builder,3);merger_optimize_status(builder);\n'
                          f'merger_optimize_begin(builder,1979,20,2,sampling({mode},8388608,8388608),rounds(2,2,1,64,2));merger_optimize_status(builder);\n'
                          'merger_optimize_step(builder,1);merger_optimize_status(builder);\n'
                          f'merger_publish(owned,builder);merger_retire(builder);save(owned,"{saved}");validate(owned);quit;\n')
                        actual=self.launch(root,mode,workers,stdin)
                        self.assertEqual(actual.returncode,0,actual.stderr);self.assertEqual(actual.stderr,'')
                        progress=self.rows(actual.stdout,'optimizer_progress')
                        self.assertEqual([p['next_iteration'] for p in progress],[1,1,1,3,3,6,6,1,1,2,2])
                        totals=[6]*7+[2]*4
                        self.assertEqual([p['total_iterations'] for p in progress],totals)
                        for p,total in zip(progress,totals):
                            self.assertEqual(len(p),21);self.assertEqual(p['initialized'],1)
                            routing=routing_defaults(total==2)
                            self.assertEqual({key:p[key] for key in routing},routing)
                            self.assertEqual(p['completed_iterations'],p['next_iteration'])
                            self.assertEqual(p['attempted_iterations'],p['next_iteration'])
                            self.assertEqual(p['failed'],0);self.assertEqual(p['pending_resume'],0)
                            self.assertEqual(p['terminal'],int(p['next_iteration']==total))
                            self.assertEqual(p['iteration_limit_reached'],p['terminal'])
                            self.assertEqual(p['scan_lanes'],workers);self.assertEqual(p['best_objective'],1)
                        chunks=[line.split()[0] for line in actual.stdout.splitlines() if line.startswith(('merger_optimize_begin ','merger_optimize_step '))]
                        self.assertEqual(chunks,['merger_optimize_begin','merger_optimize_step','merger_optimize_step','merger_optimize_begin','merger_optimize_step'])
                        starts=self.rows(actual.stdout,'optimizer_iteration')
                        self.assertEqual([p['iteration'] for p in starts],[0,1,2,3,4,5,0,1])
                        self.assertEqual([p['start'] for p in starts],[12,13,14,15,16,17,20,21])
                        for p in starts:self.assertEqual(len(p),13);self.assertEqual(p['completed'],1)
                        begins=self.rows(actual.stdout,'merger_optimize_begin')
                        self.assertEqual([p['last_whole'] for p in begins],[1,0])
                        self.assertEqual([p['last_proper'] for p in begins],[0,1])
                        self.assertEqual(begins[1]['last_selected_leaves'],2)
                        for p in begins:
                            self.assertEqual(len(p),32);self.assertEqual(p['admitted'],1)
                            routing=routing_defaults(bool(p['last_proper']))
                            self.assertEqual({key:p[key] for key in routing},routing)
                            self.assertEqual({key:p[key] for key in LAST_EMPTY_SCORING},LAST_EMPTY_SCORING)
                        statuses=self.rows(actual.stdout,'merger_optimize_status')
                        self.assertEqual([p['start'] for p in statuses],[12,12,12,12,20,20])
                        for p in statuses:
                            self.assertEqual(len(p),12)
                            routing=routing_defaults(p['start']==20)
                            self.assertEqual({key:p[key] for key in routing},routing)
                            self.assertEqual((p['initialized'],p['stale'],p['ready'],p['usable'],p['count']),(1,0,1,1,1))
                        graph,nodes,arcs=actual_projection(saved)
                        self.assertEqual((nodes,arcs),expected());self.assertEqual(graph['reference'],b'AAA')
    def test_constants_retire_while_cursor_survives_setup(self):
        with tempfile.TemporaryDirectory(prefix='ogi-session-reset-') as temporary:
            root=Path(temporary)
            for workers in (1,4):
                actual=self.launch(root,'minimum',workers,'merger_optimize_step(builder,bytes);\n')
                self.assertEqual(actual.returncode,1,actual.stderr)
                self.assertIn('unknown constant name',actual.stderr);self.assertIn('committed_commands=4;',actual.stderr)
                self.assertEqual([p['next_iteration'] for p in self.rows(actual.stdout,'optimizer_progress')],[1,1])
                self.assertFalse(self.rows(actual.stdout,'merger_optimize_step'))
    def test_invalid_new_begin_does_not_restart_current_cursor(self):
        with tempfile.TemporaryDirectory(prefix='ogi-session-invalid-') as temporary:
            root=Path(temporary)
            for workers in (1,4):
                actual=self.launch(root,'minimum',workers,
                  'merger_optimize_begin(builder,1979,0,2,sampling(minimum,8388608,8388608),rounds(2,2,1,64,0));\n')
                self.assertEqual(actual.returncode,1,actual.stderr)
                self.assertIn('MIN/MAX',actual.stderr);self.assertIn('committed_commands=4;',actual.stderr)
                self.assertEqual([p['next_iteration'] for p in self.rows(actual.stdout,'optimizer_progress')],[1,1])
                self.assertEqual(len(self.rows(actual.stdout,'merger_optimize_begin')),1)

if __name__=='__main__':
    parser=argparse.ArgumentParser();parser.add_argument('--larch3',type=Path,required=True)
    OPTIONS,remaining=parser.parse_known_args();unittest.main(argv=[sys.argv[0],*remaining])
