#!/usr/bin/env python3
"""Scripted SAME walked-endpoint fanout, with fixed independent tree witnesses."""
import argparse
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

from test_larch3_extract_cli import LIMITS, MIB
from test_larch3_merge_prepared_cli import actual_projection, numbers
from test_larch3_budgeted_command_cli import fixture, literal_endpoint, NAMES, SUMMARY as OLD_WALK, keyed
from test_larch3_checkpoint_command_cli import union as tree_union
from test_larch3_merger_collect_cli import SUMMARY_FIELDS as OLD_COLLECT


TAG = 'merger_walk_fanout'
SUMMARY = set('builder_generation sample_seed move_seed start count walk_radius walk_pair_cap max_steps accept_threshold worsening_budget fanout_radius fanout_pair_cap max_moves selection_mode attempted completed cancelled problem problem_offset total_ns reserved_bytes caller_report_bytes baseline_added endpoint_eligible endpoint_added fanout_attempted fanout_completed fanout_cancelled fanout_ranked_moves alternatives_added fanout_total_ns before_phase before_nodes before_edges after_phase after_nodes after_edges after_dirty after_intent_count cumulative_graphs_added cumulative_source_nodes cumulative_source_edges cumulative_duplicate_nodes cumulative_duplicate_edges cumulative_add_calls cumulative_add_failures source_current_bytes controller_current_bytes cumulative_merge_current_bytes cumulative_merge_peak_bytes initial_source_nodes initial_source_edges initial_source_mutations minimum_mutations'.split())
WALK = set('index id initialized status search_status publication_status problem problem_offset score_known no_eligible step_limit_reached worsening_budget_exhausted initial_score initial_ua_score score ua_score accepted_steps profitable_commits neutral_commits worsening_commits worsening_spent trajectory_spent_before trajectory_spent_after blocked_worsening initial_rng_state final_rng_state rng_draws last_selected last_committed last_budget_blocked chosen_index src dst chosen_score chosen_ua_score scan_best_index scan_best_score baseline_attempted baseline_verified baseline_add_attempted baseline_added baseline_score baseline_ua_score endpoint_attempted endpoint_verified endpoint_add_attempted endpoint_added endpoint_score endpoint_ua_score endpoint_compact_mutations whole_working_attempted whole_working_trial_started whole_working_trial_committed whole_working_trial_rolled_back whole_working_node_slots whole_working_edge_slots working_current_bytes assigned_current_bytes whole_working_allocations whole_working_copy_bytes whole_assigned_allocations whole_assigned_copy_bytes native_total_ns'.split())
SCAN = set('index id status problem problem_offset attempted baseline_scored complete incomplete cancelled baseline_score baseline_ua_score pairs invalid_pairs scored_pairs profitable_pairs ties worse query_count ranked_moves initial_nodes initial_edges initial_node_slots initial_edge_slots live_nodes live_edges node_slots edge_slots total_ns'.split())
RANK = set('rank eligible added batch_started workers_requested workers_used submitted succeeded failed cancelled reserved_bytes total_ns source_current_bytes controller_current_bytes'.split())
MOVE = set('rank index id eligible begun rolled_back problem problem_offset candidate_index src dst lca selected_score selected_ua_score assignment_attempted assignment_verified assignment_status assignment_problem assignment_problem_offset assignment_score assignment_ua_score compact_mutations assigned_nodes assigned_edges assigned_mutations assigned_alleles add_attempted added begin_ns rollback_ns assignment_ns add_ns'.split())
OUTER = 'expected merger_walk_fanout(M,SAMPLE_SEED,MOVE_SEED,START,COUNT,RADIUS,CAP,search(STEPS,THRESHOLD,BUDGET,K))'
INNER = 'expected search(STEPS,THRESHOLD,BUDGET,MOVES)'
# These are independently derived directed witnesses, not native transcripts.
# Every alternative starts from the SAME paid endpoint, never the previous rank.
PAID = {12:((5,7),),13:((7,2),)}
RANKS = {12:((5,2),),13:((3,7),(7,3),(7,8),(7,9))}
INDEX = {12:(17,),13:(9,26,27,28)}


def expected(start,count,moves,paid=True):
    trees = [literal_endpoint(())] * (1+count)
    if paid:
        trees += [literal_endpoint(PAID[i]) for i in range(start,start+count)]
        for rank in range(moves):
            for logical in range(start,start+count):
                if rank < len(RANKS[logical]):
                    trees.append(literal_endpoint(PAID[logical]+(RANKS[logical][rank],)))
    return tree_union(trees,NAMES)


class FanoutCommandCli(unittest.TestCase):
    processes = 0

    @classmethod
    def tearDownClass(cls): print(f'fanout_command_cli actual_subprocesses={cls.processes}')

    def invoke(self,source='',flags=()):
        type(self).processes += 1
        return subprocess.run([str(OPTIONS.larch3),*LIMITS,*flags],input=source,text=True,capture_output=True,timeout=30)

    @staticmethod
    def rows(actual,tag):
        return [dict(p.split('=',1) for p in line.split() if '=' in p) for line in actual.stdout.splitlines()
                if line.split() and line.split()[0] == tag]

    def okay(self,actual): self.assertEqual((actual.returncode,actual.stderr),(0,''),actual.stderr)

    def reject(self,actual,diagnostic,committed=0):
        self.assertEqual(actual.returncode,1,actual.stderr); self.assertIn(f'committed_commands={committed};',actual.stderr)
        self.assertIn(diagnostic,actual.stderr); self.assertNotIn('ownership imbalance',actual.stderr)

    def protocol(self,actual,start,count,moves,workers,geometry,totals):
        summary,walks,scans,ranks,alternatives = [self.rows(actual,TAG+suffix) for suffix in ('','_walk','_scan','_rank','_move')]
        self.assertEqual(tuple(map(len,(summary,walks,scans,ranks,alternatives))),(1,count,count,moves,count*moves))
        tags = [line.split()[0] for line in actual.stdout.splitlines() if line.split() and line.split()[0] in
                (TAG,TAG+'_walk',TAG+'_scan',TAG+'_rank',TAG+'_move')]
        self.assertEqual(tags,[TAG]+[TAG+'_walk']*count+[TAG+'_scan']*count+
                         [t for _ in range(moves) for t in [TAG+'_rank']+[TAG+'_move']*count])
        added = sum(min(moves,len(RANKS[i])) for i in range(start,start+count)); inputs = 1+2*count+added
        r = summary[0]; self.assertEqual(set(r),SUMMARY)
        numbers(self,r,sample_seed=1979,move_seed=2718,start=start,count=count,walk_radius=3,walk_pair_cap=64,
            fanout_radius=3,fanout_pair_cap=64,max_steps=1,accept_threshold=1,worsening_budget=1,max_moves=moves,
            selection_mode=0,attempted=1,completed=1,cancelled=0,problem=0,baseline_added=count,
            endpoint_eligible=count,endpoint_added=count,fanout_attempted=1,fanout_completed=1,fanout_cancelled=0,
            fanout_ranked_moves=added,alternatives_added=added,before_phase=0,before_nodes=10,before_edges=9,
            after_phase=0,after_nodes=geometry[0],after_edges=geometry[1],after_dirty=0,after_intent_count=0,
            cumulative_graphs_added=inputs,cumulative_source_nodes=totals[0],cumulative_source_edges=totals[1],
            cumulative_duplicate_nodes=totals[0]-inputs-(geometry[0]-1),cumulative_duplicate_edges=totals[1]-geometry[1],
            cumulative_add_calls=inputs,cumulative_add_failures=0,source_current_bytes=0,controller_current_bytes=0,
            initial_source_nodes=10,initial_source_edges=9,initial_source_mutations=2,minimum_mutations=2,
            reserved_bytes=(160+40*count)*MIB)
        self.assertGreater(int(r['caller_report_bytes']),0)  # Caller storage, not a private/RSS charge.
        self.assertLessEqual(int(r['fanout_total_ns']),int(r['total_ns']))
        for i,(walk,scan) in enumerate(zip(walks,scans)):
            logical = start+i; kept = min(moves,len(RANKS[logical])); ua = 1 if logical == 12 else 2
            self.assertEqual(set(walk),WALK); self.assertEqual(set(scan),SCAN)
            numbers(self,walk,index=i,id=logical,initialized=1,status=2,search_status=2,publication_status=2,
                problem=0,score_known=1,no_eligible=0,step_limit_reached=1,worsening_budget_exhausted=0,
                initial_score=2,initial_ua_score=1,score=3,ua_score=ua,accepted_steps=1,profitable_commits=0,
                neutral_commits=0,worsening_commits=1,worsening_spent=1,trajectory_spent_before=0,trajectory_spent_after=1,
                blocked_worsening=0,initial_rng_state=keyed(2718,logical),
                final_rng_state=(keyed(2718,logical)+0x9e3779b97f4a7c15)&((1 << 64)-1),rng_draws=1,
                last_selected=1,last_committed=1,last_budget_blocked=0,chosen_index=17 if logical == 12 else 28,
                src=PAID[logical][0][0],dst=PAID[logical][0][1],chosen_score=3,chosen_ua_score=ua,
                baseline_attempted=1,baseline_verified=1,baseline_add_attempted=1,baseline_added=1,baseline_score=2,
                baseline_ua_score=1,endpoint_attempted=1,endpoint_verified=1,endpoint_add_attempted=1,endpoint_added=1,
                endpoint_score=3,endpoint_ua_score=ua,whole_working_trial_committed=1,working_current_bytes=0,assigned_current_bytes=0)
            scored = 40 if logical == 12 else 34
            numbers(self,scan,index=i,id=logical,status=2,problem=0,attempted=1,baseline_scored=1,complete=1,
                incomplete=0,cancelled=0,baseline_score=3,baseline_ua_score=ua,pairs=46 if logical == 12 else 40,
                invalid_pairs=6,scored_pairs=scored,profitable_pairs=len(RANKS[logical]),ties=22 if logical == 12 else 30,
                worse=17 if logical == 12 else 0,query_count=1+scored,ranked_moves=kept,live_nodes=11,live_edges=10)
            numbers(self,walk,whole_working_trial_rolled_back=42+scored+kept,whole_working_trial_started=43+scored+kept)
            if logical == 12:
                numbers(self,scan,initial_node_slots=53,initial_edge_slots=144,node_slots=93,edge_slots=285)
                numbers(self,walk,whole_working_node_slots=94,whole_working_edge_slots=289)
        for k,rank in enumerate(ranks):
            self.assertEqual(set(rank),RANK); rows = sum(k < len(RANKS[i]) for i in range(start,start+count))
            numbers(self,rank,rank=k,eligible=rows,added=rows,batch_started=int(bool(rows)),submitted=rows,
                    succeeded=rows,failed=0,cancelled=0)
            if rows:
                numbers(self,rank,workers_requested=workers,workers_used=min(workers,rows))
                self.assertEqual(int(rank['reserved_bytes']),int(rank['source_current_bytes'])+
                    int(rank['controller_current_bytes'])+rows*(8+32)*MIB)
            else:
                for key in RANK-{'rank'}: self.assertEqual(rank[key],'0',key)
            for i in range(count):
                move = alternatives[k*count+i]; logical = start+i; active = k < len(RANKS[logical])
                self.assertEqual(set(move),MOVE)
                numbers(self,move,rank=k,index=i,id=logical,eligible=int(active),begun=int(active),rolled_back=int(active),
                    problem=0,assignment_attempted=int(active),assignment_verified=int(active),assignment_status=2 if active else 0,
                    assignment_problem=0,add_attempted=int(active),added=int(active))
                if active:
                    numbers(self,move,candidate_index=INDEX[logical][k],src=RANKS[logical][k][0],dst=RANKS[logical][k][1],
                        lca=1,selected_score=2,selected_ua_score=1,assignment_score=2,assignment_ua_score=1,
                        assigned_nodes=11,assigned_edges=10,assigned_mutations=2,assigned_alleles=2)
                else:
                    for key in ('candidate_index','src','dst','lca'): self.assertEqual(move[key],str((1 << 64)-1),key)
                    for key in ('selected_score','selected_ua_score','assignment_score','assignment_ua_score','compact_mutations',
                                'assigned_nodes','assigned_edges','assigned_mutations','assigned_alleles','begin_ns','rollback_ns','assignment_ns','add_ns'):
                        self.assertEqual(move[key],'0',key)
        # Compare only actual logical observations across workers. Budget copies
        # and allocations span all phases once, not independent phase highwaters.
        return [[{k:v for k,v in row.items() if not k.endswith('_ns') and
                  not k.startswith(('whole_working_allocations','whole_working_copy_bytes','whole_assigned_'))}
                 for row in group] for group in (walks,scans,alternatives)]

    def test_same_endpoint_science_duplicates_and_heterogeneous_P1_P4(self):
        with tempfile.TemporaryDirectory(prefix='ogi-fanout-science-') as temporary:
            observations = []
            for storage,workers in (('chain',1),('cdra',4)):
                mode = []
                for start,count,moves,geometry in ((12,1,4,(15,22,5)),(13,1,2,(14,19,6)),
                                                   (13,1,4,(18,29,8)),(12,2,4,(23,42,11))):
                    root = Path(temporary)/f'{storage}-{start}-{count}-{moves}'; root.mkdir()
                    path,saved = root/'source.pb',root/'out.pb'; path.write_bytes(fixture())
                    source = f'load(source,"{path}");\n'
                    if start == 12 and count == 1:
                        source += ('merger_begin(old,source); merger_walk_budgeted(old,1979,2718,12,1,3,64,budget(1,1,1));\n'
                            'merger_collect(old,1979,0,1,3,64,4); merger_publish_prepared(control,old); merger_retire(old);\n'
                            f'save(control,"{root / "control.pb"}"); drop(control);\n')
                    source += ('merger_begin(grow,source); drop(source);\n'
                        'const sample=2000-21; const move=2700+18; const width=2;\n'
                        f'merger_walk_fanout(grow,sample,move,{start},{count},width+1,8*8,search((2-1),1,1,{moves}));\n'
                        'objects; merger_publish_prepared(out,grow); merger_retire(grow); validate(out);\n'
                        f'save(out,"{saved}"); drop(out); objects; quit;\n')
                    script = root/'script.l3'; script.write_text(source,encoding='ascii')
                    actual = self.invoke(flags=('--storage',storage,'--workers',str(workers),'--script',str(script),'--script-mode','submission'))
                    self.okay(actual); nodes,arcs,n,e = expected(start,count,moves)
                    self.assertEqual((len(nodes),len(arcs),sum(len(a[-1])*v for a,v in arcs.items())),geometry)
                    obs = self.protocol(actual,start,count,moves,workers,geometry,(n,e))
                    _,actual_nodes,actual_arcs = actual_projection(saved); self.assertEqual((actual_nodes,actual_arcs),(nodes,arcs))
                    if start == 12 and count == 1:
                        self.assertEqual(set(self.rows(actual,'merger_walk_budgeted')[0]),OLD_WALK)
                        old = self.rows(actual,'merger_collect')[0]; self.assertEqual(set(old),OLD_COLLECT)
                        numbers(self,old,alternatives_added=0)
                        numbers(self,self.rows(actual,'merger_collect_after')[0],nodes=14,edges=19)
                        collected = self.rows(actual,'merger_collect_job')[0]
                        numbers(self,collected,scan_baseline_score=2,scan_baseline_ua_score=1,profitable_pairs=0,ranked_moves=0)
                        _,control_nodes,control_arcs = actual_projection(root/'control.pb')
                        self.assertEqual((len(control_nodes),len(control_arcs)),(14,19))
                    if start == 13 and moves == 2:
                        # Two directed records import twice even though their
                        # assigned canonical topology is identical.
                        self.assertEqual(self.rows(actual,TAG)[0]['cumulative_graphs_added'],'5')
                    numbers(self,self.rows(actual,'objects')[-1],graphs=0,main_owned_bytes=192)
                    mode.append((saved.read_bytes(),obs))
                observations.append(mode)
            self.assertEqual(observations[0],observations[1])

    def test_full_submission_expressions_search_parent_and_error_priority(self):
        with tempfile.TemporaryDirectory(prefix='ogi-fanout-syntax-') as temporary:
            path = Path(temporary)/'check.l3'
            declarations = 'const c0=1;'+''.join(f'const c{i}=c{i-1};' for i in range(1,22))
            good = declarations+'merger_walk_fanout('+'m'*63+','+'+'.join(['1']*16)+',c21,0,1,'+'('*8+'1'+')'*8+',64,search((1+0),0,0,1+3));\n'
            cases = ((good,None),
                ('merger_walk_fanout("bad",1,2,0,1,3,64);',OUTER),
                ('merger_walk_fanout(m,1+,2,0,1,3,64,wrong(1));','expected unsigned integer or parenthesized expression'),
                ('merger_walk_fanout(m,missing,2,0,1,3,64,search(1,1,1));',INNER),
                ('merger_walk_fanout(m,0-1,2,0,1,3,64,search(1,1,1,missing+));','expected unsigned integer or parenthesized expression'),
                ('merger_walk_fanout(m,1,2,0,1,3,64,(search(1,1,1,1)));',INNER),
                ('merger_walk_fanout(m,1,2,0,1,3,64,search(1,1,1,1)(2));',INNER),
                ('merger_walk_fanout('+'m'*64+',0-1,2,0,1,3,64,search(1,1,1,1));','object name exceeds 63 bytes'),
                ('merger_walk_fanout(m,1,2,0,0,missing,64,search(1,1,1,1));','COUNT must be 1..4'),
                ('merger_walk_fanout(m,1,2,0,1,3,64,search(0,missing,1,1));','MAX_STEPS must be 1..64'),
                ('merger_walk_fanout(m,1,2,0,1,3,64,search(1,1,missing,0));','unknown constant name'),
                ('merger_walk_fanout(m,1,2,0,1,3,64,search(1,1,1,0));','MAX_MOVES must be 1..50'),
                ('merger_walk_fanout(m,1,2,0,1,3,64,search(1,1,1,18446744073709551615+1));','uint64 addition overflow'),
                (''.join(f'const c{i}=1;' for i in range(23))+'merger_walk_fanout(m,1,2,0,1,3,64,search(1,1,1,1));','exceeds 22 constant declarations'))
            for source,diagnostic in cases:
                path.write_text(source,encoding='ascii')
                actual = self.invoke(flags=('--script',str(path),'--script-mode','submission','--check','--aggregate-bytes','1','--output-bytes','1'))
                if diagnostic is None: self.okay(actual)
                else: self.reject(actual,diagnostic)
                self.assertEqual(actual.stdout,'')

    def test_reachable_guard_walk_and_fanout_failures_keep_once_prefix(self):
        with tempfile.TemporaryDirectory(prefix='ogi-fanout-prefix-') as temporary:
            root = Path(temporary); path = root/'source.pb'; path.write_bytes(fixture())
            for label,count,cap,flags,committed,diagnostic in (
                ('guard',0,64,(),3,'COUNT must be 1..4'),
                ('quota',1,64,('--aggregate-bytes',str(200*MIB-1)),3,'held/private LIMITs'),
                ('walk',1,1,(),4,'radius SPR pair cap'),
                ('fanout',1,45,(),4,'radius SPR pair cap')):
                never = root/f'{label}-never.pb'
                source = (f'load(source,"{path}");\nmerger_begin(grow,source);\ndrop(source);\n'
                    f'merger_walk_fanout(grow,1979,2718,12,{count},3,{cap},search(1,1,1,4));\n'
                    f'merger_publish_prepared(out,grow); save(out,"{never}");\n')
                actual = self.invoke(source,flags); self.reject(actual,diagnostic,committed)
                self.assertEqual(self.rows(actual,TAG),[]); self.assertEqual(len(self.rows(actual,'merger_begin')),1)
                self.assertFalse(never.exists())

    def test_stream_need_input_and_epipe_do_not_replay(self):
        with tempfile.TemporaryDirectory(prefix='ogi-fanout-epipe-') as temporary:
            root = Path(temporary); path = root/'source.pb'; path.write_bytes(fixture())
            for budget in (0,1):
                never = root/f'never-{budget}.pb'; type(self).processes += 1
                process = subprocess.Popen([str(OPTIONS.larch3),*LIMITS],stdin=subprocess.PIPE,stdout=subprocess.PIPE,
                    stderr=subprocess.PIPE,text=True,restore_signals=False)
                try:
                    for line,tag in ((f'load(source,"{path}");\n','loaded source '),('merger_begin(grow,source);\n','merger_begin grow '),
                                     ('drop(source);\n','dropped source ')):
                        process.stdin.write(line); process.stdin.flush(); self.assertTrue(process.stdout.readline().startswith(tag))
                    process.stdin.write('merger_walk_fanout(grow,1979,2718,12,1,3,64,search((1+\n')
                    process.stdin.flush(); process.stdout.close(); process.stdout = None
                    _,error = process.communicate(f'0),1,{budget},4)); merger_publish_prepared(out,grow); save(out,"{never}");\n',timeout=30)
                    self.assertEqual(process.returncode,1,error); self.assertIn('committed_commands=4;',error)
                    self.assertIn('command output failed',error); self.assertNotIn('ownership imbalance',error)
                    self.assertFalse(never.exists())
                finally:
                    if process.poll() is None: process.kill(); process.communicate()


if __name__ == '__main__':
    parser = argparse.ArgumentParser(); parser.add_argument('--larch3',type=Path,required=True)
    OPTIONS,remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0],*remaining])
