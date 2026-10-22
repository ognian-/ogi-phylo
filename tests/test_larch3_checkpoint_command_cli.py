#!/usr/bin/env python3
"""Actual checkpoint command: fixed topology witnesses, independent union science."""
import argparse
from collections import Counter
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

from test_larch3_extract_cli import LIMITS, MIB
from test_larch3_merge_prepared_cli import actual_projection, numbers, roles
from test_larch3_budgeted_command_cli import (fixture as six_fixture, literal_endpoint, MOVES,
    SUMMARY as BUDGETED_SUMMARY, keyed)
from test_larch3_merger_walk_neutral_cli import SUMMARY_FIELDS as NEUTRAL_SUMMARY
from test_sampling_campaign import integer, message, varint


TAG = 'merger_walk_checkpoints'
SUMMARY = set('builder_generation sample_seed move_seed start count radius pair_cap max_steps accept_threshold worsening_budget attempted completed cancelled problem problem_offset total_ns reserved_bytes copied_report_bytes attempted_levels completed_levels baseline_added checkpoint_eligible checkpoint_added before_phase before_nodes before_edges after_phase after_nodes after_edges after_dirty after_intent_count after_problem after_problem_offset cumulative_graphs_added cumulative_source_nodes cumulative_source_edges cumulative_duplicate_nodes cumulative_duplicate_edges cumulative_add_calls cumulative_add_failures source_current_bytes controller_current_bytes initial_source_nodes initial_source_edges initial_source_mutations minimum_mutations cumulative_merge_current_bytes cumulative_merge_peak_bytes'.split())
BASELINE = set('index id attempted verified add_attempted added status problem problem_offset nodes edges mutations alleles compact_mutations score ua_score assignment_ns add_ns'.split())
LEVEL = set('level active_rows eligible added attempted joined successful verified completed total_ns search_started search_workers_requested search_workers_used search_submitted search_succeeded search_failed search_cancelled search_reserved_bytes search_total_ns assignment_started assignment_workers_requested assignment_workers_used assignment_submitted assignment_succeeded assignment_failed assignment_cancelled assignment_reserved_bytes assignment_total_ns search_source_current_bytes search_controller_current_bytes assignment_source_current_bytes assignment_controller_current_bytes'.split())
JOB = set('level index id active eligible ended status problem problem_offset native_attempted score_known native_cancelled no_eligible segment_step_limit_reached worsening_budget_exhausted initial_score initial_ua_score score ua_score attempted_steps completed_steps accepted_steps profitable_commits neutral_commits worsening_commits segment_worsening_spent trajectory_spent_before trajectory_spent_after blocked_worsening pairs invalid_pairs scored_pairs query_count initial_rng_state final_rng_state rng_draws native_total_ns'.split())
LAST = set('level index id attempted completed selected committed cancelled problem problem_offset budget_blocked worsening_delta trajectory_spent_before trajectory_spent_after eligible chosen_ordinal chosen_index src dst lca chosen_score chosen_ua_score initial_rng_state final_rng_state rng_draws scan_complete scan_incomplete baseline_score baseline_ua_score scan_best_score scan_best_ua_score scan_best_index'.split())
ASSIGNMENT = BASELINE | {'level'}
FINAL = set('index id initialized stopped score_known search_status problem problem_offset rng_state worsening_spent score ua_score accepted_steps checkpoint_added working_current_bytes assigned_current_bytes'.split())
OUTER = 'expected merger_walk_checkpoints(M,SAMPLE_SEED,MOVE_SEED,START,COUNT,RADIUS,CAP,budget(STEPS,THRESHOLD,BUDGET))'
INNER = 'expected budget(STEPS,THRESHOLD,BUDGET)'
TINY_NAMES = {3:b'c',4:b'a',5:b'b'}
# Four literal ordered trees, not a call to any production move/score routine.
# The last topology returns to the first; its newly created weights differ.
TINY_LINKS = (
    ((0,1,-0.),(1,2,2.),(1,3,3.),(2,4,4.),(2,5,5.)),
    ((0,2,1.),(2,4,4.),(2,6,1.),(6,5,1.),(6,3,1.)),
    ((0,2,1.),(2,5,1.),(2,7,1.),(7,4,1.),(7,3,1.)),
    ((0,7,1.),(7,3,1.),(7,8,1.),(8,4,1.),(8,5,1.)))


def tiny_tree(level, positive=False):
    edges = TINY_LINKS[level]
    states = {n:(int(positive and n != 0),0,0) for p,c,_ in edges for n in (p,c)}
    children = {n:[] for n in states}
    for p,c,_ in edges: children[p].append(c)
    def leaves(n):
        return (TINY_NAMES[n],) if n in TINY_NAMES else tuple(sorted(x for c in children[n] for x in leaves(c)))
    ranked = {n:sorted(cs,key=leaves) for n,cs in children.items()}
    return states,[(p,c,ranked[p].index(c),w) for p,c,w in edges]


def tiny_fixture(positive=False):
    states,edges = tiny_tree(0,positive)
    out = message(3,b'checkpoint-cli')+message(4,b'AAA')
    for i,(p,c,k,w) in enumerate(edges):
        edge = integer(1,7000+11*i)+integer(2,p)+integer(3,k)+integer(4,c)
        for pos,(a,b) in enumerate(zip(states[p],states[c]),1):
            if a != b: edge += message(5,integer(1,pos)+integer(2,a)+message(3,varint(b)))
        out += message(1,edge+varint(6 << 3 | 5)+struct.pack('<f',w))
    for n in range(6): out += message(2,integer(1,n)+(message(2,TINY_NAMES[n]) if n in TINY_NAMES else b''))
    return out


def union(trees, names):
    nodes,arcs,total_n,total_e = set(),{},0,0
    for states,edges in trees:
        keys = roles(states,{n:v for n,v in names.items() if n in states},edges,0)
        nodes.update(keys.values()); total_n += len(states); total_e += len(edges)
        for p,c,k,w in edges:
            changes = tuple((i,a,(b,),b'') for i,(a,b) in enumerate(zip(states[p],states[c]),1) if a != b)
            key = keys[p],keys[c],k,changes
            if key not in arcs or w < arcs[key]: arcs[key] = w
    return (Counter({n:1 for n in nodes}),
            Counter((p,c,k,struct.pack('<f',w),changes) for (p,c,k,changes),w in arcs.items()),total_n,total_e)


def score(tree):
    states,edges = tree
    return (sum(a != b for p,c,_,_ in edges for a,b in zip(states[p],states[c])),
            sum(a != b for p,c,_,_ in edges if p == 0 for a,b in zip(states[p],states[c])))


class CheckpointCommandCli(unittest.TestCase):
    processes = 0

    @classmethod
    def tearDownClass(cls): print(f'checkpoint_command_cli actual_subprocesses={cls.processes}')

    def invoke(self,source='',flags=()):
        type(self).processes += 1
        return subprocess.run([str(OPTIONS.larch3),*LIMITS,*flags],input=source,text=True,capture_output=True,timeout=30)

    @staticmethod
    def rows(actual,tag):
        return [dict(p.split('=',1) for p in line.split() if '=' in p) for line in actual.stdout.splitlines()
                if line.split() and line.split()[0] == tag]

    def okay(self,actual): self.assertEqual((actual.returncode,actual.stderr),(0,''),actual.stderr)

    def reject(self,actual,diagnostic,committed=0):
        self.assertEqual(actual.returncode,1,actual.stderr)
        self.assertIn(f'committed_commands={committed};',actual.stderr)
        self.assertIn(diagnostic,actual.stderr); self.assertNotIn('ownership imbalance',actual.stderr)

    def check_wire(self,actual,start,count,active,eligible,workers,geometry,totals,initial):
        summary = self.rows(actual,TAG); self.assertEqual(len(summary),1); r = summary[0]; self.assertEqual(set(r),SUMMARY)
        added = sum(eligible); inputs = 1+count+added
        numbers(self,r,sample_seed=1979,move_seed=2718,start=start,count=count,attempted=1,completed=1,
            cancelled=0,problem=0,attempted_levels=len(active),completed_levels=len(active),baseline_added=count,
            checkpoint_eligible=added,checkpoint_added=added,before_phase=0,before_nodes=initial[0],before_edges=initial[1],
            after_phase=0,after_nodes=geometry[0],after_edges=geometry[1],after_dirty=0,after_intent_count=0,
            after_problem=0,cumulative_graphs_added=inputs,cumulative_source_nodes=totals[0],cumulative_source_edges=totals[1],
            cumulative_duplicate_nodes=totals[0]-inputs-(geometry[0]-1),cumulative_duplicate_edges=totals[1]-geometry[1],
            cumulative_add_calls=inputs,cumulative_add_failures=0,source_current_bytes=0,controller_current_bytes=0,
            initial_source_nodes=initial[0],initial_source_edges=initial[1],initial_source_mutations=initial[2],
            minimum_mutations=initial[2],reserved_bytes=(160+40*count)*MIB)
        self.assertGreater(int(r['copied_report_bytes']),0); self.assertGreater(int(r['cumulative_merge_current_bytes']),0)
        baselines,levels,jobs,lasts,assigned,finals = [self.rows(actual,TAG+suffix) for suffix in
            ('_baseline','_level','_job','_last','_assignment','_final')]
        self.assertEqual(tuple(map(len,(baselines,levels,jobs,lasts,assigned,finals))),
                         (count,len(active),sum(map(len,active)),sum(map(len,active)),sum(map(len,active)),count))
        for i,b in enumerate(baselines):
            self.assertEqual(set(b),BASELINE)
            numbers(self,b,index=i,id=start+i,attempted=1,verified=1,add_attempted=1,added=1,status=2,problem=0,
                    nodes=initial[0],edges=initial[1],mutations=initial[2],score=initial[2])
        for k,l in enumerate(levels):
            self.assertEqual(set(l),LEVEL)
            numbers(self,l,level=k,active_rows=len(active[k]),eligible=eligible[k],added=eligible[k],attempted=1,
                joined=1,successful=1,verified=int(bool(eligible[k])),completed=1,search_started=1,
                search_workers_requested=workers,search_workers_used=min(workers,len(active[k])),
                search_submitted=len(active[k]),search_succeeded=len(active[k]),search_failed=0,search_cancelled=0,
                assignment_started=int(bool(eligible[k])),assignment_submitted=eligible[k],assignment_succeeded=eligible[k],
                assignment_failed=0,assignment_cancelled=0)
            self.assertEqual(int(l['search_reserved_bytes']),int(l['search_source_current_bytes'])+
                int(l['search_controller_current_bytes'])+len(active[k])*(8+32)*MIB)
            if eligible[k]:
                numbers(self,l,assignment_workers_requested=workers,assignment_workers_used=min(workers,eligible[k]))
                self.assertEqual(int(l['assignment_reserved_bytes']),int(l['assignment_source_current_bytes'])+
                    int(l['assignment_controller_current_bytes'])+eligible[k]*(8+32)*MIB)
            else:
                for key in ('assignment_workers_requested','assignment_workers_used','assignment_reserved_bytes',
                            'assignment_source_current_bytes','assignment_controller_current_bytes','assignment_total_ns'):
                    self.assertEqual(l[key],'0',key)
        positions = [(k,i) for k,row in enumerate(active) for i in row]
        self.assertEqual([(int(j['level']),int(j['index'])) for j in jobs],positions)
        for j,last,a,(k,i) in zip(jobs,lasts,assigned,positions):
            self.assertEqual(set(j),JOB); self.assertEqual(set(last),LAST); self.assertEqual(set(a),ASSIGNMENT)
            numbers(self,j,level=k,index=i,id=start+i,active=1,status=2,problem=0,native_attempted=1,score_known=1,
                    native_cancelled=0,attempted_steps=1,completed_steps=1)
            numbers(self,last,level=k,index=i,id=start+i,attempted=1,completed=1,cancelled=0,problem=0,scan_complete=1,scan_incomplete=0)
            commit = int(j['accepted_steps']); self.assertIn(commit,(0,1))
            numbers(self,j,eligible=commit,segment_step_limit_reached=commit)
            numbers(self,last,committed=commit)
            numbers(self,a,level=k,index=i,id=start+i,attempted=commit,verified=commit,add_attempted=commit,added=commit,
                    status=2 if commit else 0,problem=0)
            self.assertEqual(j['final_rng_state'],last['final_rng_state'])
            if commit:
                self.assertEqual((a['score'],a['ua_score'],a['mutations'],a['alleles']),
                                 (j['score'],j['ua_score'],j['score'],j['score']))
            else:
                for key in ('nodes','edges','mutations','alleles','compact_mutations','score','ua_score','assignment_ns','add_ns'):
                    self.assertEqual(a[key],'0',key)
        for i,f in enumerate(finals):
            self.assertEqual(set(f),FINAL)
            numbers(self,f,index=i,id=start+i,initialized=1,score_known=1,search_status=2,problem=0,
                    working_current_bytes=0,assigned_current_bytes=0)
            own = [j for j in jobs if int(j['index']) == i]; terminal = own[-1]
            numbers(self,f,accepted_steps=sum(int(j['accepted_steps']) for j in own),
                    checkpoint_added=sum(int(j['accepted_steps']) for j in own))
            for left,right in (('rng_state','final_rng_state'),('score','score'),('ua_score','ua_score'),
                               ('worsening_spent','trajectory_spent_after'),('stopped','ended')):
                self.assertEqual(f[left],terminal[right],left)
        # Only logical copied rows cross worker/storage modes; durations and
        # private allocator peaks are not deterministic scientific observations.
        return [[{k:v for k,v in r.items() if not k.endswith('_ns')} for r in rows]
                for rows in (jobs,lasts,assigned,finals)]

    def test_three_tiny_topologies_positive_ua_and_old_final_only_wires(self):
        with tempfile.TemporaryDirectory(prefix='ogi-checkpoint-tiny-') as temporary:
            observations = []
            for storage,workers in (('chain',1),('cdra',4)):
                mode = []
                for positive in (False,True):
                    root = Path(temporary)/f'{storage}-{positive}'; root.mkdir()
                    path,saved = root/'source.pb',root/'checkpoints.pb'; path.write_bytes(tiny_fixture(positive))
                    source = f'load(source,"{path}");\n'
                    if not positive:
                        source += ('merger_begin(old,source); merger_walk_neutral(old,1979,2718,12,1,2,8,3);\n'
                            f'merger_publish_prepared(left,old); merger_retire(old); save(left,"{root / "old.pb"}");\n'
                            'merger_begin(paid,source); merger_walk_budgeted(paid,1979,2718,12,1,2,8,budget(3,0,0));\n'
                            f'merger_publish_prepared(right,paid); merger_retire(paid); save(right,"{root / "paid.pb"}");\n'
                            'drop(left); drop(right);\n')
                    source += ('merger_begin(grow,source); drop(source);\nconst sample=2000-21; const move=2700+18;\n'
                        'merger_walk_checkpoints(grow,sample,move,12,1,1+1,2*4,budget((1+\n2),0,0));\n'
                        'objects; merger_publish_prepared(out,grow); merger_retire(grow); validate(out);\n'
                        f'save(out,"{saved}"); drop(out); objects; quit;\n')
                    script = root/'script.l3'; script.write_text(source,encoding='ascii')
                    actual = self.invoke(flags=('--storage',storage,'--workers',str(workers),'--script',str(script),'--script-mode','submission'))
                    self.okay(actual)
                    trees = [tiny_tree(0,positive),tiny_tree(0,positive)]+[tiny_tree(k,positive) for k in (1,2,3)]
                    nodes,arcs,n,e = union(trees,TINY_NAMES)
                    self.assertEqual((len(nodes),len(arcs),sum(len(a[-1])*v for a,v in arcs.items())),(10,15,3 if positive else 0))
                    obs = self.check_wire(actual,12,1,((0,),(0,),(0,)),(1,1,1),workers,(10,15),(n,e),(6,5,int(positive)))
                    _,actual_nodes,actual_arcs = actual_projection(saved); self.assertEqual((actual_nodes,actual_arcs),(nodes,arcs))
                    jobs,lasts = self.rows(actual,TAG+'_job'),self.rows(actual,TAG+'_last')
                    for k,(j,last) in enumerate(zip(jobs,lasts)):
                        numbers(self,j,pairs=8,scored_pairs=4,invalid_pairs=4,query_count=5,score=int(positive),ua_score=int(positive),
                                ended=0,no_eligible=0,neutral_commits=1,segment_worsening_spent=0,trajectory_spent_before=0,trajectory_spent_after=0)
                        numbers(self,last,chosen_index=(3,1,5)[k],src=(3,3,5)[k],dst=(5,4,4)[k],budget_blocked=0)
                    numbers(self,self.rows(actual,TAG+'_final')[0],rng_state=9456986407121163364,stopped=0,accepted_steps=3)
                    if not positive:
                        self.assertEqual(set(self.rows(actual,'merger_walk_neutral')[0]),NEUTRAL_SUMMARY)
                        self.assertEqual(set(self.rows(actual,'merger_walk_budgeted')[0]),BUDGETED_SUMMARY)
                        self.assertEqual((root/'old.pb').read_bytes(),(root/'paid.pb').read_bytes())
                        _,old_nodes,old_arcs = actual_projection(root/'old.pb'); self.assertEqual((len(old_nodes),len(old_arcs)),(6,5))
                    numbers(self,self.rows(actual,'objects')[-1],graphs=0,main_owned_bytes=192)
                    mode.append((saved.read_bytes(),obs))
                observations.append(mode)
            self.assertEqual(observations[0],observations[1])

    def test_six_taxon_intermediate_union_and_heterogeneous_active_packing(self):
        from test_larch3_budgeted_command_cli import NAMES
        with tempfile.TemporaryDirectory(prefix='ogi-checkpoint-six-') as temporary:
            observations = []
            for storage,workers in (('chain',1),('cdra',4)):
                mode = []
                for packing in (False,True):
                    start,budget = (3,0) if packing else (4,1)
                    root = Path(temporary)/f'{storage}-{packing}'; root.mkdir()
                    path,saved = root/'source.pb',root/'out.pb'; path.write_bytes(six_fixture())
                    source = (f'load(source,"{path}"); merger_begin(grow,source); drop(source);\n'
                        f'merger_walk_checkpoints(grow,1979,2718,{start},4,3,64,budget(3,1,{budget}));\n'
                        'merger_publish_prepared(out,grow); merger_retire(grow); validate(out);\n'
                        f'save(out,"{saved}"); drop(out); objects; quit;\n')
                    actual = self.invoke(source,('--storage',storage,'--workers',str(workers))); self.okay(actual)
                    prefixes = [()] * 5
                    for k in range(1,2 if packing else 4):
                        for logical in range(start,start+4):
                            if logical in MOVES and len(MOVES[logical]) >= k: prefixes.append(MOVES[logical][:k])
                    trees = [literal_endpoint(p) for p in prefixes]; nodes,arcs,n,e = union(trees,NAMES)
                    geometry = (17,26,6) if packing else (38,78,24)
                    self.assertEqual((len(nodes),len(arcs),sum(len(a[-1])*v for a,v in arcs.items())),geometry)
                    active = ((0,1,2,3),(1,2,3)) if packing else ((0,1,2,3),)*3
                    eligible = (3,0) if packing else (4,4,3)
                    obs = self.check_wire(actual,start,4,active,eligible,workers,geometry[:2],(n,e),(10,9,2))
                    _,actual_nodes,actual_arcs = actual_projection(saved); self.assertEqual((actual_nodes,actual_arcs),(nodes,arcs))
                    for j in self.rows(actual,TAG+'_job'):
                        level,i = int(j['level']),int(j['index']); logical = start+i
                        commit = (not packing or level == 0) and logical in MOVES and len(MOVES[logical]) > level
                        expected = literal_endpoint(MOVES[logical][:level+1] if commit else MOVES[logical][:level] if logical in MOVES else ())
                        wanted,ua = score(expected)
                        numbers(self,j,score=wanted,ua_score=ua,accepted_steps=int(commit),ended=int(not commit),
                                worsening_budget_exhausted=int(not commit),no_eligible=0)
                        if logical == 4:
                            numbers(self,j,pairs=(44,40,50)[level],scored_pairs=(42,34,40)[level],query_count=(43,35,41)[level])
                    if packing:
                        for f,rng in zip(self.rows(actual,TAG+'_final'),(12224184915364444987,11771112188583078403,
                                                                     15158969853591599956,14799636331492907461)):
                            numbers(self,f,stopped=1,rng_state=rng,worsening_spent=0)
                    else:
                        numbers(self,self.rows(actual,TAG+'_final')[0],score=2,ua_score=1,worsening_spent=1,accepted_steps=3,
                                stopped=0,rng_state=4725082934196725272)
                    numbers(self,self.rows(actual,'objects')[-1],graphs=0,main_owned_bytes=192)
                    mode.append((saved.read_bytes(),obs))
                observations.append(mode)
            self.assertEqual(observations[0],observations[1])

    def test_nested_syntax_constant_lifetime_and_priority(self):
        with tempfile.TemporaryDirectory(prefix='ogi-checkpoint-syntax-') as temporary:
            path = Path(temporary)/'check.l3'
            good = ('const a=1979; const b=2718; merger_walk_checkpoints('+'m'*63+
                    ',a,b,18446744073709551615,1,1+1,8,budget((1+2),0,0));\n')
            cases = ((good,None),
                ('merger_walk_checkpoints("bad",1,2,0,1,2,8);',OUTER),
                ('merger_walk_checkpoints(m,1+,2,0,1,2,8,wrong(1));','expected unsigned integer or parenthesized expression'),
                ('merger_walk_checkpoints(m,0-1,2,0,1,2,8,budget(1,missing+,1));','expected unsigned integer or parenthesized expression'),
                ('merger_walk_checkpoints(m,missing,2,0,1,2,8,budget(1,1));',INNER),
                ('merger_walk_checkpoints(m,1,2,0,1,2,8,(budget(1,1,1)));',INNER),
                ('merger_walk_checkpoints(m,1,2,0,1,2,8,budget(1,1,1)(2));',INNER),
                ('merger_walk_checkpoints('+'m'*64+',0-1,2,0,1,2,8,budget(1,1,1));','object name exceeds 63 bytes'),
                ('merger_walk_checkpoints(m,1,2,0,0,missing,8,budget(1,1,1));','COUNT must be 1..4'),
                ('merger_walk_checkpoints(m,1,2,18446744073709551615,2,missing,8,budget(1,1,1));','START + COUNT - 1 exceeds uint64 range'),
                ('merger_walk_checkpoints(m,1,2,0,1,2,8,budget(0,missing,1));','MAX_STEPS must be 1..4'),
                ('const path="x"; merger_walk_checkpoints(m,1,2,0,1,2,8,budget(1,1,path));','requires a uint64 constant'),
                ('merger_walk_checkpoints(m,1,2,0,1,2,8,budget(1,18446744073709551615+1,0));','uint64 addition overflow'),
                ('merger_walk_checkpoints(m,1,2,0,1,2,18446744073709551615,budget(1,1,1));','PAIR_CAP + 1 or candidate span exceeds supported range'))
            for source,diagnostic in cases:
                path.write_text(source,encoding='ascii')
                actual = self.invoke(flags=('--script',str(path),'--script-mode','submission','--check',
                                            '--aggregate-bytes','1','--output-bytes','1'))
                if diagnostic is None: self.okay(actual)
                else: self.reject(actual,diagnostic)
                self.assertEqual(actual.stdout,'')

    def test_guard_zero_vs_actual_attempt_failed_prefix_and_sticky_suffix(self):
        with tempfile.TemporaryDirectory(prefix='ogi-checkpoint-prefix-') as temporary:
            root = Path(temporary)
            for label,count,cap,steps,extra,committed,diagnostic in (
                ('guard',0,64,3,(),3,'COUNT must be 1..4'),
                ('quota',1,64,3,('--aggregate-bytes',str(200*MIB-1)),3,'held/private LIMITs'),
                ('zero-added',1,64,3,('--max-nodes','10'),4,'merge node limit exceeded'),
                ('late-level',2,44,3,(),4,'radius SPR pair cap')):
                path,never = root/f'{label}.pb',root/f'{label}-never.pb'
                if label == 'zero-added':
                    # Mutating only the literal root makes baseline Fitch create
                    # a NEW canonical role; maxN10 rejects its first native add.
                    from test_larch3_budgeted_command_cli import STATES, LINKS, NAMES
                    states = dict(STATES); states[1] = (1,1,0)
                    data = message(3,b'biased-checkpoint')+message(4,b'AAA')
                    for i,(p,c,k,w) in enumerate(LINKS):
                        edge = integer(1,i)+integer(2,p)+integer(3,k)+integer(4,c)
                        for pos,(a,b) in enumerate(zip(states[p],states[c]),1):
                            if a != b: edge += message(5,integer(1,pos)+integer(2,a)+message(3,varint(b)))
                        data += message(1,edge+varint(6 << 3 | 5)+struct.pack('<f',w))
                    for n in states: data += message(2,integer(1,n)+(message(2,NAMES[n]) if n in NAMES else b''))
                else: data = six_fixture()
                path.write_bytes(data)
                source = (f'load(source,"{path}");\nmerger_begin(grow,source);\ndrop(source);\n'
                    f'merger_walk_checkpoints(grow,1979,2718,4,{count},3,{cap},budget({steps},1,1));\n'
                    f'merger_publish_prepared(out,grow); save(out,"{never}");\n')
                actual = self.invoke(source,extra); self.reject(actual,diagnostic,committed)
                self.assertEqual(self.rows(actual,TAG),[]); self.assertEqual(len(self.rows(actual,'merger_begin')),1)
                self.assertFalse(never.exists())

    def test_stream_need_input_and_epipe_commit_once(self):
        with tempfile.TemporaryDirectory(prefix='ogi-checkpoint-epipe-') as temporary:
            root = Path(temporary); path = root/'source.pb'; path.write_bytes(tiny_fixture())
            for radius,cap in ((1,4),(2,8)):
                never = root/f'never-{radius}.pb'; type(self).processes += 1
                process = subprocess.Popen([str(OPTIONS.larch3),*LIMITS],stdin=subprocess.PIPE,stdout=subprocess.PIPE,
                    stderr=subprocess.PIPE,text=True,restore_signals=False)
                try:
                    for line,tag in ((f'load(source,"{path}");\n','loaded source '),('merger_begin(grow,source);\n','merger_begin grow '),
                                     ('drop(source);\n','dropped source ')):
                        process.stdin.write(line); process.stdin.flush(); self.assertTrue(process.stdout.readline().startswith(tag))
                    process.stdin.write(f'merger_walk_checkpoints(grow,1979,2718,12,1,{radius},{cap},budget((1+\n')
                    process.stdin.flush(); process.stdout.close(); process.stdout = None
                    _,error = process.communicate(f'2),0,0)); merger_publish_prepared(out,grow); save(out,"{never}");\n',timeout=30)
                    self.assertEqual(process.returncode,1,error); self.assertIn('committed_commands=4;',error)
                    self.assertIn('command output failed',error); self.assertNotIn('ownership imbalance',error)
                    self.assertFalse(never.exists())
                finally:
                    if process.poll() is None: process.kill(); process.communicate()


if __name__ == '__main__':
    parser = argparse.ArgumentParser(); parser.add_argument('--larch3',type=Path,required=True)
    OPTIONS,remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0],*remaining])
