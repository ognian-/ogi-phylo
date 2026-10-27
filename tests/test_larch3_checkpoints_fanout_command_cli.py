#!/usr/bin/env python3
"""Actual combined checkpoint/fanout command; independent fixed tree witnesses."""
import argparse
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

from test_larch3_extract_cli import LIMITS, MIB
from test_larch3_merge_prepared_cli import actual_projection, numbers
from test_larch3_budgeted_command_cli import fixture, literal_endpoint, NAMES, keyed
from test_larch3_checkpoint_command_cli import (
    union as tree_union, tiny_fixture, tiny_tree, TINY_NAMES,
    SUMMARY as OLD_CHECKPOINT, BASELINE, LEVEL, JOB, LAST, ASSIGNMENT, FINAL)
from test_larch3_fanout_command_cli import SUMMARY as OLD_FANOUT, SCAN, RANK, MOVE


TAG = 'merger_walk_checkpoints_fanout'
SUMMARY = (OLD_CHECKPOINT-{'radius','pair_cap'}) | set('walk_radius walk_pair_cap caller_report_bytes fanout_radius fanout_pair_cap max_moves selection_mode fanout_attempted fanout_completed fanout_cancelled fanout_ranked_moves alternatives_added fanout_total_ns factory_total_ns'.split())
FINAL_COMBINED = FINAL | set('whole_working_attempted whole_working_trial_started whole_working_trial_committed whole_working_trial_rolled_back whole_working_node_slots whole_working_edge_slots whole_working_allocations whole_working_copy_bytes whole_assigned_allocations whole_assigned_copy_bytes whole_working_peak_bytes whole_assigned_peak_bytes'.split())
OUTER = 'expected merger_walk_checkpoints_fanout(M,SEED,MOVE,START,COUNT,RADIUS,CAP,search(STEPS,THRESHOLD,BUDGET,K))'
INNER = 'expected search(STEPS,THRESHOLD,BUDGET,MOVES)'
GOLDEN, MASK = 0x9e3779b97f4a7c15, (1 << 64)-1
# Fixed directed records, not a production walk/rank transcript. Each rank
# starts from its row's final walked tree, never the preceding rank.
STEPS = {12:((5,7),(5,9)), 13:((7,2),(3,7))}
RANKS = {12:((5,2),), 13:((3,7),(7,3),(7,8),(7,9))}
RANK_INDEX = {12:(17,), 13:(9,26,27,28)}
CHOSEN = {12:(17,16), 13:(28,9)}
PAIRS = {12:(44,46), 13:(44,40)}
SCORED = {12:(42,40), 13:(42,34)}
SCORES = {12:((3,1),(3,1)), 13:((3,2),(2,1))}


def expected(start, count, steps, moves, tiny=False, positive=False, final_only=False):
    if tiny:
        trees = [tiny_tree(0,positive)]*(1+count)
        trees += [tiny_tree(k,positive) for k in range(1,steps+1)]
        return tree_union(trees,TINY_NAMES)
    trees = [literal_endpoint(())]*(1+count)
    for level in ([steps] if final_only else range(1,steps+1)):
        trees += [literal_endpoint(STEPS[i][:level]) for i in range(start,start+count)]
    for rank in range(moves):
        for logical in range(start,start+count):
            alternatives = RANKS[logical] if steps == 1 else (((5,2),) if logical == 12 else ())
            if rank < len(alternatives):
                trees.append(literal_endpoint(STEPS[logical][:steps]+(alternatives[rank],)))
    return tree_union(trees,NAMES)


class CheckpointsFanoutCli(unittest.TestCase):
    processes = 0

    @classmethod
    def tearDownClass(cls): print(f'checkpoints_fanout_command_cli actual_subprocesses={cls.processes}')

    def invoke(self, source='', flags=()):
        type(self).processes += 1
        return subprocess.run([str(OPTIONS.larch3),*LIMITS,*flags],input=source,text=True,
                              capture_output=True,timeout=30)

    @staticmethod
    def rows(actual, tag):
        return [dict(p.split('=',1) for p in line.split() if '=' in p)
                for line in actual.stdout.splitlines() if line.split() and line.split()[0] == tag]

    def okay(self, actual): self.assertEqual((actual.returncode,actual.stderr),(0,''),actual.stderr)

    def reject(self, actual, diagnostic, committed=0):
        self.assertEqual(actual.returncode,1,actual.stderr)
        self.assertIn(f'committed_commands={committed};',actual.stderr)
        self.assertIn(diagnostic,actual.stderr)
        self.assertNotIn('ownership imbalance',actual.stderr)

    def protocol(self, actual, start, count, steps, moves, workers, geometry, totals, tiny=False, positive=False):
        schemas = {'_baseline':BASELINE,'_level':LEVEL,'_job':JOB,'_last':LAST,
                   '_assignment':ASSIGNMENT,'_final':FINAL_COMBINED,'_scan':SCAN,'_rank':RANK,'_move':MOVE}
        groups = {suffix:self.rows(actual,TAG+suffix) for suffix in schemas}
        summary = self.rows(actual,TAG); self.assertEqual(len(summary),1)
        r = summary[0]; self.assertEqual(set(r),SUMMARY)
        for suffix,rows in groups.items():
            for row in rows: self.assertEqual(set(row),schemas[suffix],suffix)
        lengths = (count,steps,count*steps,count*steps,count*steps,count,count,moves,count*moves)
        self.assertEqual(tuple(len(groups[s]) for s in schemas),lengths)
        body = [TAG]+[TAG+'_baseline']*count
        for _ in range(steps): body += [TAG+'_level']+[t for _ in range(count) for t in
            (TAG+'_job',TAG+'_last',TAG+'_assignment')]
        body += [TAG+'_final']*count+[TAG+'_scan']*count
        for _ in range(moves): body += [TAG+'_rank']+[TAG+'_move']*count
        tags = [line.split()[0] for line in actual.stdout.splitlines()
                if line.split() and (line.split()[0] == TAG or line.split()[0].startswith(TAG+'_'))]
        self.assertEqual(tags,body)
        alternatives = 0 if tiny else sum(min(moves,4 if logical == 13 and steps == 1 else
                           1 if logical == 12 else 0) for logical in range(start,start+count))
        inputs = 1+count+steps*count+alternatives
        initial = (6,5,int(positive)) if tiny else (10,9,2)
        numbers(self,r,sample_seed=1979,move_seed=2718,start=start,count=count,max_steps=steps,
            walk_radius=2 if tiny else 3,walk_pair_cap=8 if tiny else 64,
            fanout_radius=2 if tiny else 3,fanout_pair_cap=8 if tiny else 64,selection_mode=0,
            accept_threshold=0 if tiny else 1,worsening_budget=0 if tiny else 1,max_moves=moves,
            attempted=1,completed=1,cancelled=0,problem=0,attempted_levels=steps,completed_levels=steps,
            baseline_added=count,checkpoint_eligible=steps*count,checkpoint_added=steps*count,
            fanout_attempted=1,fanout_completed=1,fanout_cancelled=0,fanout_ranked_moves=alternatives,
            alternatives_added=alternatives,before_nodes=initial[0],before_edges=initial[1],
            after_nodes=geometry[0],after_edges=geometry[1],cumulative_graphs_added=inputs,
            cumulative_source_nodes=totals[0],cumulative_source_edges=totals[1],
            cumulative_duplicate_nodes=totals[0]-inputs-(geometry[0]-1),
            cumulative_duplicate_edges=totals[1]-geometry[1],cumulative_add_calls=inputs,
            cumulative_add_failures=0,source_current_bytes=0,controller_current_bytes=0,
            initial_source_nodes=initial[0],initial_source_edges=initial[1],initial_source_mutations=initial[2],
            minimum_mutations=initial[2],before_phase=0,after_phase=0,after_dirty=0,after_intent_count=0,
            reserved_bytes=(160+40*count)*MIB)
        self.assertGreater(int(r['copied_report_bytes']),0)
        self.assertGreater(int(r['caller_report_bytes']),int(r['copied_report_bytes']))
        self.assertLessEqual(int(r['fanout_total_ns']),int(r['factory_total_ns']))
        self.assertLessEqual(int(r['factory_total_ns']),int(r['total_ns']))
        for index,b in enumerate(groups['_baseline']):
            numbers(self,b,index=index,id=start+index,attempted=1,verified=1,add_attempted=1,added=1,
                status=2,problem=0,nodes=initial[0],edges=initial[1],mutations=initial[2],score=initial[2])
        for level,l in enumerate(groups['_level']):
            numbers(self,l,level=level,active_rows=count,eligible=count,added=count,attempted=1,joined=1,
                successful=1,verified=1,completed=1,search_workers_requested=workers,
                search_workers_used=min(workers,count),search_submitted=count,search_succeeded=count,
                search_failed=0,search_cancelled=0,assignment_workers_requested=workers,
                assignment_workers_used=min(workers,count),assignment_submitted=count,assignment_succeeded=count)
            for phase in ('search','assignment'):
                self.assertEqual(int(l[phase+'_reserved_bytes']),int(l[phase+'_source_current_bytes'])+
                    int(l[phase+'_controller_current_bytes'])+count*40*MIB)
        for job,last,a in zip(groups['_job'],groups['_last'],groups['_assignment']):
            level,index = int(job['level']),int(job['index']); logical = start+index
            wanted = (int(positive),int(positive)) if tiny else SCORES[logical][level]
            numbers(self,job,id=logical,active=1,eligible=1,ended=0,status=2,problem=0,score_known=1,
                score=wanted[0],ua_score=wanted[1],accepted_steps=1,segment_step_limit_reached=1,
                trajectory_spent_after=0 if tiny else 1,segment_worsening_spent=int(not tiny and level == 0),
                initial_rng_state=(keyed(2718,logical)+level*GOLDEN)&MASK,
                final_rng_state=(keyed(2718,logical)+(level+1)*GOLDEN)&MASK,rng_draws=1,
                pairs=8 if tiny else PAIRS[logical][level],scored_pairs=4 if tiny else SCORED[logical][level])
            src,dst = ((3,5),(3,4),(5,4))[level] if tiny else STEPS[logical][level]
            numbers(self,last,chosen_index=(3,1,5)[level] if tiny else CHOSEN[logical][level],
                src=src,dst=dst,chosen_score=wanted[0],chosen_ua_score=wanted[1],committed=1,budget_blocked=0)
            numbers(self,a,level=level,index=index,id=logical,attempted=1,verified=1,add_attempted=1,
                added=1,status=2,problem=0,score=wanted[0],ua_score=wanted[1],mutations=wanted[0])
        for index,final in enumerate(groups['_final']):
            logical=start+index; wanted=(int(positive),int(positive)) if tiny else SCORES[logical][steps-1]
            numbers(self,final,index=index,id=logical,initialized=1,stopped=0,score_known=1,
                score=wanted[0],ua_score=wanted[1],accepted_steps=steps,checkpoint_added=steps,
                worsening_spent=0 if tiny else 1,rng_state=(keyed(2718,logical)+steps*GOLDEN)&MASK,
                working_current_bytes=0,assigned_current_bytes=0)
            scan=groups['_scan'][index]
            pairs,valid,profits,ties,worse = ((8,4,0,4,0) if tiny else
                (46,40,1,22,17) if logical == 12 else (40,34,4,30,0) if steps == 1 else (42,36,0,16,20))
            kept=min(moves,profits)
            numbers(self,scan,index=index,id=logical,status=2,problem=0,attempted=1,baseline_scored=1,
                complete=1,incomplete=0,cancelled=0,baseline_score=wanted[0],baseline_ua_score=wanted[1],
                pairs=pairs,invalid_pairs=pairs-valid,scored_pairs=valid,query_count=1+valid,
                profitable_pairs=profits,ties=ties,worse=worse,ranked_moves=kept)
            rolled=steps*4+valid if tiny else sum(SCORED[logical][:steps])+valid+kept
            # Every directed proposal reaches begin_trial, including invalid
            # pairs. Started/rolled-back trials count only successful begins.
            attempted=(steps*8 if tiny else sum(PAIRS[logical][:steps]))+pairs+steps+kept
            numbers(self,final,whole_working_attempted=attempted,whole_working_trial_committed=steps,
                whole_working_trial_rolled_back=rolled,whole_working_trial_started=rolled+steps)
            if not tiny and logical == 12 and steps == 2:
                numbers(self,final,whole_working_node_slots=135,whole_working_edge_slots=434)
        for k,rank in enumerate(groups['_rank']):
            active = [i for i in range(count) if not tiny and
                      k < (4 if start+i == 13 and steps == 1 else 1 if start+i == 12 else 0)]
            numbers(self,rank,rank=k,eligible=len(active),added=len(active),submitted=len(active),succeeded=len(active),
                batch_started=int(bool(active)),failed=0,cancelled=0)
            if active:
                numbers(self,rank,workers_requested=workers,workers_used=min(workers,len(active)))
                self.assertEqual(int(rank['reserved_bytes']),int(rank['source_current_bytes'])+
                    int(rank['controller_current_bytes'])+len(active)*40*MIB)
            else:
                for key in RANK-{'rank'}: self.assertEqual(rank[key],'0',key)
            for i in range(count):
                m=groups['_move'][k*count+i]; yes=i in active; logical=start+i
                numbers(self,m,rank=k,index=i,id=logical,eligible=int(yes),begun=int(yes),rolled_back=int(yes),
                    assignment_attempted=int(yes),assignment_verified=int(yes),add_attempted=int(yes),added=int(yes),problem=0)
                if yes:
                    pair = RANKS[logical][k]
                    numbers(self,m,candidate_index=RANK_INDEX[logical][k],src=pair[0],dst=pair[1],lca=1,
                        selected_score=2,selected_ua_score=1,assignment_score=2,assignment_ua_score=1)
                else:
                    for key in ('candidate_index','src','dst','lca'): self.assertEqual(m[key],str(MASK),key)
        # Compare scientific copied observations, not times/allocator histories.
        return [[{k:v for k,v in row.items() if not k.endswith('_ns') and
                  not k.endswith(('allocations','copy_bytes','peak_bytes'))} for row in groups[s]]
                for s in ('_job','_last','_assignment','_final','_scan','_move')]

    def test_intermediate_checkpoint_and_same_final_fanout_science(self):
        cases = ((12,1,2,4,False,False,(17,28,7)),(12,2,2,4,False,False,(21,38,11)),
                 (13,1,1,4,False,False,(18,29,8)),(12,1,3,4,True,False,(10,15,0)),
                 (12,1,3,4,True,True,(10,15,3)))
        with tempfile.TemporaryDirectory(prefix='ogi-checkpoint-fanout-cli-') as temporary:
            observations=[]
            for storage,workers in (('chain',1),('cdra',4)):
                mode=[]
                for case,(start,count,steps,moves,tiny,positive,geometry) in enumerate(cases):
                    root=Path(temporary)/f'{storage}-{case}'; root.mkdir()
                    path,saved=root/'source.pb',root/'result.pb'; path.write_bytes(tiny_fixture(positive) if tiny else fixture())
                    source=f'load(source,"{path}");\n'
                    if case == 0:
                        for verb,nested,label in (('merger_walk_checkpoints','budget','old50'),('merger_walk_fanout','search','old51')):
                            tail='2,1,1' if nested == 'budget' else '2,1,1,4'
                            source += (f'merger_begin({label},source); {verb}({label},1979,2718,12,1,3,64,{nested}({tail}));\n'
                                f'merger_publish_prepared({label}_out,{label}); merger_retire({label}); '
                                f'save({label}_out,"{root / (label+".pb")}"); drop({label}_out);\n')
                    radius,cap=(2,8) if tiny else (3,64)
                    source += 'merger_begin(grow,source); drop(source);\n'
                    if case == 0:
                        source += ''.join(f'load(held{i},"{path}");\n' for i in range(16))
                    source += ('const sample=2000-21; const move=2700+18;\n'
                        f'{TAG}(grow,sample,move,{start},{count},{radius},{cap},search(({steps}+\n0),{0 if tiny else 1},{0 if tiny else 1},{moves}));\n'
                        'objects;\n')
                    if case == 0: source += 'drop(held0);\n'
                    source += 'merger_publish_prepared(out,grow); merger_retire(grow);\n'
                    if case == 0: source += ''.join(f'drop(held{i});\n' for i in range(1,16))
                    source += ('validate(out);\n'
                        f'save(out,"{saved}"); drop(out); objects; help; quit;\n')
                    script=root/'commands.l3'; script.write_text(source,encoding='ascii')
                    actual=self.invoke(flags=('--storage',storage,'--workers',str(workers),'--script',str(script),'--script-mode','submission'))
                    self.okay(actual); nodes,arcs,n,e=expected(start,count,steps,moves,tiny,positive)
                    self.assertEqual((len(nodes),len(arcs),sum(len(a[-1])*v for a,v in arcs.items())),geometry)
                    observation=self.protocol(actual,start,count,steps,moves,workers,geometry,(n,e),tiny,positive)
                    _,actual_nodes,actual_arcs=actual_projection(saved)
                    self.assertEqual((actual_nodes,actual_arcs),(nodes,arcs))
                    if case == 0:
                        self.assertEqual(set(self.rows(actual,'merger_walk_checkpoints')[0]),OLD_CHECKPOINT)
                        self.assertEqual(set(self.rows(actual,'merger_walk_fanout')[0]),OLD_FANOUT)
                        _,old_nodes,old_arcs=actual_projection(root/'old50.pb'); self.assertEqual((len(old_nodes),len(old_arcs)),(16,25))
                        self.assertEqual((old_nodes,old_arcs),expected(12,1,2,0)[:2])
                        control=expected(12,1,2,4,final_only=True)
                        _,old_nodes,old_arcs=actual_projection(root/'old51.pb'); self.assertEqual((old_nodes,old_arcs),control[:2])
                        self.assertEqual((len(old_nodes),len(old_arcs)),(15,22))
                        numbers(self,self.rows(actual,'objects')[-2],graphs=16)
                    self.assertIn(TAG+'(M,SAMPLE_SEED,MOVE_SEED,START,COUNT,RADIUS,CAP,search(',actual.stdout)
                    numbers(self,self.rows(actual,'objects')[-1],graphs=0,main_owned_bytes=192)
                    mode.append((saved.read_bytes(),observation))
                observations.append(mode)
            self.assertEqual(observations[0],observations[1])

    def test_full_submission_error_hierarchy_and_long_diagnostic(self):
        declarations='const c0=1;'+''.join(f'const c{i}=c{i-1};' for i in range(1,22))
        good=declarations+TAG+'('+'m'*63+',1,c21,0,1,3,64,search((1+1),0,0,1+3));\n'
        cases=((good,None),(TAG+'("bad",1,2,0,1,3,64);',OUTER),
            (TAG+'(m,1+,2,0,1,3,64,wrong(1));','expected unsigned integer or parenthesized expression'),
            (TAG+'(m,missing,2,0,1,3,64,search(1,1,1));',INNER),
            (TAG+'(m,0-1,2,0,1,3,64,search(1,1,1,missing+));','expected unsigned integer or parenthesized expression'),
            (TAG+'(m,1,2,0,1,3,64,(search(1,1,1,1)));',INNER),
            (TAG+'(m,1,2,0,1,3,64,search(1,1,1,1)(2));',INNER),
            (TAG+'('+'m'*64+',0-1,2,0,1,3,64,search(1,1,1,1));','object name exceeds 63 bytes'),
            (TAG+'(m,1,2,0,0,missing,64,search(1,1,1,1));','COUNT must be 1..4'),
            (TAG+'(m,1,2,0,1,3,64,search(0,missing,1,1));','MAX_STEPS must be 1..4'),
            (TAG+'(m,1,2,0,1,3,64,search(1,1,1,0));','MAX_MOVES must be 1..50'),
            (''.join(f'const c{i}=1;' for i in range(23))+TAG+'(m,1,2,0,1,3,64,search(1,1,1,1));','exceeds 22 constant declarations'))
        self.assertEqual(len(OUTER),108)
        with tempfile.TemporaryDirectory(prefix='ogi-checkpoint-fanout-syntax-') as temporary:
            path=Path(temporary)/'commands.l3'
            for source,diagnostic in cases:
                path.write_text(source,encoding='ascii')
                actual=self.invoke(flags=('--script',str(path),'--script-mode','submission','--check','--aggregate-bytes','1','--output-bytes','1'))
                if diagnostic is None:self.okay(actual)
                else:self.reject(actual,diagnostic)
                self.assertEqual(actual.stdout,'')

    def test_real_guards_later_level_and_final_scan_prefixes(self):
        with tempfile.TemporaryDirectory(prefix='ogi-checkpoint-fanout-prefix-') as temporary:
            root=Path(temporary);path=root/'source.pb';path.write_bytes(fixture())
            cases=(('guard',12,0,2,64,(),3,'COUNT must be 1..4'),
                   ('quota',12,1,2,64,('--aggregate-bytes',str(200*MIB-1)),3,'held/private LIMITs'),
                   ('level',4,2,3,44,(),4,'radius SPR pair cap'),
                   ('scan',12,1,1,45,(),4,'radius SPR pair cap'))
            for label,start,count,steps,cap,flags,committed,diagnostic in cases:
                never=root/f'{label}.pb'
                source=(f'load(source,"{path}");\nmerger_begin(grow,source);\ndrop(source);\n'
                    f'{TAG}(grow,1979,2718,{start},{count},3,{cap},search({steps},1,1,4));\n'
                    f'merger_publish_prepared(out,grow); save(out,"{never}");\n')
                actual=self.invoke(source,flags);self.reject(actual,diagnostic,committed)
                self.assertEqual(self.rows(actual,TAG),[]);self.assertFalse(never.exists())

    def test_need_input_and_epipe_are_once_only(self):
        with tempfile.TemporaryDirectory(prefix='ogi-checkpoint-fanout-epipe-') as temporary:
            root=Path(temporary);path=root/'source.pb';path.write_bytes(fixture())
            for budget in (0,1):
                never=root/f'never-{budget}.pb';type(self).processes+=1
                process=subprocess.Popen([str(OPTIONS.larch3),*LIMITS],stdin=subprocess.PIPE,stdout=subprocess.PIPE,
                    stderr=subprocess.PIPE,text=True,restore_signals=False)
                try:
                    for line,tag in ((f'load(source,"{path}");\n','loaded source '),('merger_begin(grow,source);\n','merger_begin grow '),('drop(source);\n','dropped source ')):
                        process.stdin.write(line);process.stdin.flush();self.assertTrue(process.stdout.readline().startswith(tag))
                    process.stdin.write(TAG+'(grow,1979,2718,12,1,3,64,search((1+\n');process.stdin.flush()
                    process.stdout.close();process.stdout=None
                    _,error=process.communicate(f'1),1,{budget},4)); merger_publish_prepared(out,grow); save(out,"{never}");\n',timeout=30)
                    self.assertEqual(process.returncode,1,error);self.assertIn('committed_commands=4;',error)
                    self.assertIn('command output failed',error);self.assertNotIn('ownership imbalance',error)
                    self.assertFalse(never.exists())
                finally:
                    if process.poll() is None:process.kill();process.communicate()


if __name__ == '__main__':
    parser=argparse.ArgumentParser();parser.add_argument('--larch3',type=Path,required=True)
    OPTIONS,remaining=parser.parse_known_args();unittest.main(argv=[sys.argv[0],*remaining])
