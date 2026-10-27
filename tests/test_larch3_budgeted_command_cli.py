#!/usr/bin/env python3
"""Nested budget command: literal small science, copied wire and public effects."""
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
from test_larch3_merger_walk_neutral_cli import SUMMARY_FIELDS as NEUTRAL_SUMMARY
from test_sampling_campaign import integer, message, varint


SUMMARY = set("builder_generation sample_seed move_seed start count radius pair_cap max_steps accept_threshold worsening_budget attempted completed cancelled problem problem_offset total_ns reserved_bytes baseline_added endpoint_eligible endpoint_added before_phase before_nodes before_edges after_phase after_nodes after_edges after_dirty after_intent_count after_problem after_problem_offset cumulative_graphs_added cumulative_source_nodes cumulative_source_edges cumulative_duplicate_nodes cumulative_duplicate_edges cumulative_add_calls cumulative_add_failures source_current_bytes controller_current_bytes workers_requested workers_used initial_source_nodes initial_source_edges initial_source_mutations minimum_mutations cumulative_merge_current_bytes cumulative_merge_peak_bytes".split())
JOB = set("index id initialized status search_status publication_status problem problem_offset native_attempted score_known native_cancelled no_eligible step_limit_reached worsening_budget_exhausted initial_score initial_ua_score score ua_score attempted_steps completed_steps accepted_steps profitable_commits neutral_commits worsening_commits worsening_spent blocked_worsening pairs invalid_pairs scored_pairs query_count initial_rng_state final_rng_state rng_draws working_current_bytes assigned_current_bytes native_total_ns".split())
LAST = set("index id attempted completed selected committed cancelled problem problem_offset budget_blocked worsening_delta worsening_spent_before worsening_spent_after eligible chosen_ordinal chosen_index src dst lca chosen_score chosen_ua_score initial_rng_state final_rng_state rng_draws scan_complete scan_incomplete baseline_score baseline_ua_score scan_best_score scan_best_ua_score scan_best_index".split())
ASSIGNMENT = set("index id role attempted verified add_attempted added status problem problem_offset nodes edges mutations alleles compact_mutations score ua_score assignment_ns add_ns".split())
OUTER = 'expected merger_walk_budgeted(M,SAMPLE_SEED,MOVE_SEED,START,COUNT,RADIUS,CAP,budget(STEPS,THRESHOLD,BUDGET))'
INNER = 'expected budget(STEPS,THRESHOLD,BUDGET)'
GOLDEN, MASK = 0x9e3779b97f4a7c15, (1 << 64)-1
NAMES = {4:b'a',5:b'b',6:b'e',7:b'c',8:b'd',9:b'f'}
LINKS = ((0,1,0,-0.),(1,2,0,3.),(1,3,1,4.),(2,4,0,5.),(2,5,1,6.),
         (2,6,2,7.),(3,7,0,8.),(3,8,1,9.),(3,9,2,10.))
STATES = {n:(int(n in (3,7,8,9)),int(n != 0),0) for n in range(10)}
# Independently derived ordered topology witnesses, NOT native selector output.
MOVES = {4:((6,3),(9,6),(6,2)),5:((5,3),(9,5),(3,4)),
         6:((6,4),(8,2),(9,8)),7:((2,9),(6,5)),12:((5,7),)}


def fixture():
    out = message(3,b'budgeted-command-cli') + message(4,b'AAA')
    for i,(p,c,k,w) in enumerate(LINKS):
        edge = integer(1,7100+13*i)+integer(2,p)+integer(3,k)+integer(4,c)
        for pos,(before,after) in enumerate(zip(STATES[p],STATES[c]),1):
            if before != after: edge += message(5,integer(1,pos)+integer(2,before)+message(3,varint(after)))
        out += message(1,edge+varint(6 << 3 | 5)+struct.pack('<f',w))
    for n in range(10): out += message(2,integer(1,n)+(message(2,NAMES[n]) if n in NAMES else b''))
    return out


def keyed(seed, logical):
    x = (seed+GOLDEN*(logical+1)) & MASK
    x = ((x ^ (x >> 30))*0xbf58476d1ce4e5b9) & MASK
    x = ((x ^ (x >> 27))*0x94d049bb133111eb) & MASK
    return x ^ (x >> 31)


def literal_endpoint(moves):
    """Only apply fixed witnesses; independent four-state DP assigns the result.

    There is no radius enumerator, stochastic selector, native scorer or graph
    merger here. Historical graft IDs are irrelevant to the exported role proof.
    """
    children = {n:[] for n in STATES}
    weights = {(p,c):w for p,c,_,w in LINKS}
    for p,c,_,_ in LINKS: children[p].append(c)
    for src,dst in moves:
        parent = {c:p for p,cs in children.items() for c in cs}
        p,dp = parent[src],parent[dst]
        suppress = len(children[p]) == 2
        if suppress:
            sibling = next(c for c in children[p] if c != src)
            grand = parent[p]
            children[grand].remove(p); children[grand].append(sibling)
            for arc in ((grand,p),(p,sibling)): del weights[arc]
            weights[grand,sibling] = 1.
        children[p].remove(src); children[dp].remove(dst)
        del weights[p,src]; del weights[dp,dst]
        # Same-parent ternary moves temporarily leave ONE child before grafting;
        # only an ORIGINALLY binary source parent is suppressed.
        if suppress: del children[p]
        graft = max(children)+1
        children[graft] = [dst,src]; children[dp].append(graft)
        weights[dp,graft] = weights[graft,dst] = weights[graft,src] = 1.
    order = [0]
    for n in order: order.extend(children[n])
    assigned = {n:[] for n in order}
    for site in range(3):
        cost = {}
        for n in reversed(order):
            cost[n] = [int(b != STATES[n][site])*1000000 if n in NAMES else
                       sum(min(cost[c][d]+int(b != d) for d in range(4)) for c in children[n]) for b in range(4)]
        parent = {c:p for p in order for c in children[p]}
        for n in order:
            preferred = STATES[0][site] if n == 0 else assigned[parent[n]][site]
            choices = [b for b in range(4) if cost[n][b] == min(cost[n])]
            assigned[n].append(preferred if n == 0 or preferred in choices else choices[0])
    leaves = {}
    for n in reversed(order): leaves[n] = (NAMES[n],) if n in NAMES else tuple(sorted(x for c in children[n] for x in leaves[c]))
    edges = []
    for p in order:
        for k,c in enumerate(sorted(children[p],key=lambda n:leaves[n])): edges.append((p,c,k,weights[p,c]))
    return {n:tuple(assigned[n]) for n in order},edges


def expected_union(sequences):
    node_roles, arcs, source_nodes, source_edges = set(),{},0,0
    for moves in ((),*sequences):
        states,edges = literal_endpoint(moves)
        keys = roles(states,{n:v for n,v in NAMES.items() if n in states},edges,0)
        node_roles.update(keys.values()); source_nodes += len(states); source_edges += len(edges)
        for p,c,k,w in edges:
            changes = tuple((i,a,(b,),b'') for i,(a,b) in enumerate(zip(states[p],states[c]),1) if a != b)
            key = keys[p],keys[c],k,changes
            if key not in arcs or w < arcs[key]: arcs[key] = w
    projected = Counter((p,c,k,struct.pack('<f',w),changes) for (p,c,k,changes),w in arcs.items())
    return Counter({key:1 for key in node_roles}),projected,source_nodes,source_edges


class BudgetedCommandCli(unittest.TestCase):
    processes = 0

    @classmethod
    def tearDownClass(cls): print(f'budgeted_command_cli actual_subprocesses={cls.processes}')

    def invoke(self,source='',flags=()):
        type(self).processes += 1
        return subprocess.run([str(OPTIONS.larch3),*LIMITS,*flags],input=source,text=True,capture_output=True,timeout=30)

    @staticmethod
    def rows(actual,tag):
        return [dict(p.split('=',1) for p in line.split() if '=' in p)
                for line in actual.stdout.splitlines() if line.split() and line.split()[0] == tag]

    def okay(self,actual): self.assertEqual((actual.returncode,actual.stderr),(0,''),actual.stderr)

    def checked(self,root,source):
        path = root/'check.l3'; path.write_text(source,encoding='ascii')
        return self.invoke(flags=('--script',str(path),'--script-mode','submission','--check',
                                  '--aggregate-bytes','1','--output-bytes','1'))

    def reject(self,actual,message,committed=0):
        self.assertEqual(actual.returncode,1,actual.stderr)
        self.assertIn(f'committed_commands={committed};',actual.stderr)
        self.assertIn(message,actual.stderr)
        self.assertNotIn('ownership imbalance',actual.stderr)

    def test_literal_paid_block_return_batch_and_source_free_graphs(self):
        # ID6's first fixed witness cuts two siblings from a ternary parent.
        states,edges = literal_endpoint(((6,4),))
        self.assertEqual((len(states),len(edges)),(11,10))
        self.assertEqual({c for p,c,_,_ in edges if p == 2},{5,10})
        with tempfile.TemporaryDirectory(prefix='ogi-budgeted-science-') as temporary:
            exports = []
            for storage,workers in (('chain',1),('cdra',4)):
                mode_exports = []
                for label,start,count,steps,budget in (('blocked',12,1,1,0),('paid',12,1,1,1),
                                                       ('returned',4,1,3,1),('batch',4,4,3,1)):
                    root = Path(temporary)/f'{storage}-{label}'; root.mkdir()
                    path,saved = root/'input.pb',root/'out.pb'; path.write_bytes(fixture())
                    source = (f'load(source,"{path}"); merger_begin(grow,source); drop(source);\n'
                        f'const sampling=2000-21; const moving=2700+18; const start={start}; const count={count};\n'
                        f'merger_walk_budgeted(grow,sampling,moving,(start),count,1+2,8*8,budget(({steps}+\n0),1,{budget}));\n'
                        'objects; merger_publish_prepared(out,grow); merger_retire(grow); validate(out);\n'
                        f'save(out,"{saved}"); drop(out); objects; quit;\n')
                    script = root/'input.l3'; script.write_text(source,encoding='ascii')
                    actual = self.invoke(flags=('--storage',storage,'--workers',str(workers),
                                                '--script',str(script),'--script-mode','submission'))
                    self.okay(actual)
                    summaries = self.rows(actual,'merger_walk_budgeted'); self.assertEqual(len(summaries),1)
                    row = summaries[0]; self.assertEqual(set(row),SUMMARY)
                    sequences = [()] * count + ([MOVES[i][:steps] for i in range(start,start+count)] if budget else [])
                    nodes,arcs,total_nodes,total_edges = expected_union(sequences)
                    geometry = {'blocked':(10,9,2),'paid':(14,19,5),'returned':(14,19,3),'batch':(27,49,12)}[label]
                    self.assertEqual((len(nodes),len(arcs),sum(len(a[-1])*n for a,n in arcs.items())),geometry)
                    eligible = count if budget else 0; inputs = 1+count+eligible
                    numbers(self,row,sample_seed=1979,move_seed=2718,start=start,count=count,radius=3,pair_cap=64,
                        max_steps=steps,accept_threshold=1,worsening_budget=budget,attempted=1,completed=1,cancelled=0,
                        problem=0,baseline_added=count,endpoint_eligible=eligible,endpoint_added=eligible,
                        before_phase=0,after_phase=0,before_nodes=10,before_edges=9,after_nodes=geometry[0],after_edges=geometry[1],
                        after_dirty=0,after_intent_count=0,after_problem=0,cumulative_graphs_added=inputs,
                        cumulative_source_nodes=total_nodes,cumulative_source_edges=total_edges,
                        cumulative_duplicate_nodes=total_nodes-inputs-(geometry[0]-1),cumulative_duplicate_edges=total_edges-geometry[1],
                        cumulative_add_calls=inputs,cumulative_add_failures=0,source_current_bytes=0,controller_current_bytes=0,
                        workers_requested=workers,workers_used=min(count,workers),initial_source_nodes=10,initial_source_edges=9,
                        initial_source_mutations=2,minimum_mutations=2)
                    # MAIN64+held MERGE32+temporary source32+controller32;
                    # each trajectory adds WORKING8+assigned OUTPUT32, once.
                    numbers(self,row,reserved_bytes=(160+40*count)*MIB)
                    self.assertGreater(int(row['cumulative_merge_current_bytes']),0)
                    observations = self.check_jobs(actual,start,count,steps,budget)
                    graph,actual_nodes,actual_arcs = actual_projection(saved)
                    self.assertEqual((actual_nodes,actual_arcs),(nodes,arcs))
                    self.assertEqual({name:graph['states'][n] for n,name in graph['nodes'].items() if name is not None},
                                     {name:STATES[n] for n,name in NAMES.items()})
                    numbers(self,self.rows(actual,'validated')[0],count=1,succeeded=1)
                    numbers(self,self.rows(actual,'objects')[-1],graphs=0,main_owned_bytes=192,private_owned_bytes=0)
                    mode_exports.append((saved.read_bytes(),observations))
                exports.append(mode_exports)
            self.assertEqual(exports[0],exports[1])

    def check_jobs(self,actual,start,count,steps,budget):
        jobs = self.rows(actual,'merger_walk_budgeted_job'); lasts = self.rows(actual,'merger_walk_budgeted_last')
        assignments = self.rows(actual,'merger_walk_budgeted_assignment')
        self.assertEqual((len(jobs),len(lasts),len(assignments)),(count,count,2*count))
        for i,(job,last) in enumerate(zip(jobs,lasts)):
            logical = start+i
            self.assertEqual(set(job),JOB); self.assertEqual(set(last),LAST)
            accepted = len(MOVES[logical][:steps]) if budget else 0
            blocked = not budget or logical == 7
            score,ua = (2,1) if not accepted else ((3,2) if logical in (6,7) else (3,1) if logical in (5,12) else (2,1))
            numbers(self,job,index=i,id=logical,initialized=1,status=2,search_status=2,
                publication_status=2 if accepted else 0,problem=0,native_attempted=1,score_known=1,native_cancelled=0,
                no_eligible=0,step_limit_reached=int(not blocked),worsening_budget_exhausted=int(blocked),
                initial_score=2,initial_ua_score=1,score=score,ua_score=ua,attempted_steps=steps,completed_steps=steps,
                accepted_steps=accepted,worsening_spent=int(bool(accepted)),working_current_bytes=0,assigned_current_bytes=0,
                initial_rng_state=keyed(2718,logical))
            numbers(self,last,index=i,id=logical,attempted=1,completed=1,selected=1,committed=int(not blocked),
                budget_blocked=int(blocked),problem=0,scan_complete=1,scan_incomplete=0)
            if logical == 12:
                numbers(self,job,pairs=44,invalid_pairs=2,scored_pairs=42,query_count=43,
                        profitable_commits=0,neutral_commits=0,worsening_commits=accepted,
                        rng_draws=1,final_rng_state=5102300842184318010)
                numbers(self,last,eligible=42,chosen_index=17,chosen_ordinal=15,src=5,dst=7,lca=1,
                        chosen_score=3,chosen_ua_score=1,worsening_delta=1,worsening_spent_before=0,
                        worsening_spent_after=accepted)
            if logical == 4:
                numbers(self,job,pairs=134,invalid_pairs=18,scored_pairs=116,query_count=119,
                        profitable_commits=1,neutral_commits=1,worsening_commits=1,worsening_spent=1,
                        rng_draws=3,final_rng_state=4725082934196725272)
                numbers(self,last,chosen_index=25,chosen_ordinal=20,src=6,dst=2,lca=1,chosen_score=2,chosen_ua_score=1,
                        worsening_delta=0,worsening_spent_before=1,worsening_spent_after=1)
            self.assertEqual(last['final_rng_state'],job['final_rng_state'])
            for role in range(2):
                assignment = assignments[2*i+role]; self.assertEqual(set(assignment),ASSIGNMENT)
                active = role == 0 or bool(accepted)
                numbers(self,assignment,index=i,id=logical,role=role,attempted=int(active),verified=int(active),
                        add_attempted=int(active),added=int(active),status=2 if active else 0,problem=0)
                if active:
                    states,edges = literal_endpoint(MOVES[logical][:steps] if role else ())
                    numbers(self,assignment,nodes=len(states),edges=len(edges),mutations=score if role else 2,
                            alleles=score if role else 2,score=score if role else 2,ua_score=ua if role else 1)
                else:
                    for key in ('nodes','edges','mutations','alleles','compact_mutations','score','ua_score','assignment_ns','add_ns'):
                        self.assertEqual(assignment[key],'0',key)
        # Unknown full trajectory fields for IDs5..7 are compared across worker
        # configurations, not presented as an independent ordered-journal proof.
        return [{k:v for k,v in j.items() if k != 'native_total_ns'} for j in jobs]

    def test_old_neutral_wire_and_zero_budget_policy_identity(self):
        with tempfile.TemporaryDirectory(prefix='ogi-budgeted-neutral-') as temporary:
            root = Path(temporary)
            path,left,right = root/'source.pb',root/'old.pb',root/'new.pb'
            path.write_bytes(fixture())
            source = (f'load(source,"{path}"); merger_begin(old,source);\n'
                'merger_walk_neutral(old,1979,2718,4,1,3,64,3); merger_publish_prepared(left,old); merger_retire(old);\n'
                'merger_begin(new,source); merger_walk_budgeted(new,1979,2718,4,1,3,64,budget(3,0,0));\n'
                'merger_publish_prepared(right,new); merger_retire(new); drop(source); validate(left,right);\n'
                f'save(left,"{left}"); save(right,"{right}"); drop(left); drop(right); objects; quit;\n')
            actual = self.invoke(source)
            self.okay(actual)
            old = self.rows(actual,'merger_walk_neutral'); new = self.rows(actual,'merger_walk_budgeted')
            self.assertEqual((len(old),len(new)),(1,1))
            self.assertEqual(set(old[0]),NEUTRAL_SUMMARY)
            self.assertEqual(set(new[0]),SUMMARY)
            self.assertNotIn('accept_threshold',old[0]); self.assertNotIn('worsening_budget',old[0])
            numbers(self,new[0],accept_threshold=0,worsening_budget=0)
            self.assertEqual(left.read_bytes(),right.read_bytes())
            numbers(self,self.rows(actual,'objects')[-1],graphs=0,main_owned_bytes=192)

    def test_nested_checked_expressions_and_full_constant_read_bound(self):
        with tempfile.TemporaryDirectory(prefix='ogi-budgeted-positive-') as temporary:
            root = Path(temporary)
            declarations = 'const c0=0;'+''.join(f'const c{i}=c{i-1};' for i in range(1,22))
            expression31 = '+'.join(['1']*16)
            depth8 = '('*8+'1'+')'*8
            source = declarations + f'merger_walk_budgeted({"m"*63},{expression31},c21,18446744073709551615,1,{depth8},64,'
            source += 'budget((2-1),18446744073709551615,18446744073709551615));\n'
            actual = self.checked(root,source)
            self.okay(actual)
            self.assertEqual(actual.stdout,'')

    def test_hierarchical_syntax_no_fold_and_immediate_semantic_cuts(self):
        with tempfile.TemporaryDirectory(prefix='ogi-budgeted-errors-') as temporary:
            root = Path(temporary)
            cases = (
                ('merger_walk_budgeted("bad",missing,0,1,3,64,budget(1,1,1));',OUTER),
                ('merger_walk_budgeted(m,1+,2,0,1,3,64,wrong(1));','expected unsigned integer or parenthesized expression'),
                ('merger_walk_budgeted(m,1,2,0,1,3,64,budget(missing+,1));',INNER),
                ('merger_walk_budgeted(m,1,2,0,1,3,64,wrong(1,1,1));',INNER),
                ('merger_walk_budgeted(m,1,2,0,1,3,64,budget(1,1,1)(2));',INNER),
                ('merger_walk_budgeted(m,1,2,0,1,3,64,(budget(1,1,1)));',INNER),
                ('merger_walk_budgeted(m,1,2,0,1,3,64,budget(1,1,1),extra);',OUTER),
                ('merger_walk_budgeted(m,1,2,0,1,3,64,budget(1,,1));',INNER),
                ('merger_walk_budgeted(m,missing,2,0,1,3,64,wrong(1,1,1));',INNER),
                ('merger_walk_budgeted(m,0-1,2,0,1,3,64,budget(1,missing+,1));','expected unsigned integer or parenthesized expression'),
                ('merger_walk_budgeted(m,1,2,0,1,3,64,budget(1,18446744073709551615+1+,1));','expected unsigned integer or parenthesized expression'),
                ('merger_walk_budgeted(m,'+'+'.join(['1']*17)+',2,0,1,3,64,budget(1,1,1));','exceeds 32 tokens'),
                ('merger_walk_budgeted(m,1,2,0,1,3,64,budget(1,'+'('*9+'1'+')'*9+',1));','parenthesis depth 8'),
                ('merger_walk_budgeted(m,1,2,0,0,missing,64,budget(1,1,1));','COUNT must be 1..4'),
                ('merger_walk_budgeted(m,1,2,18446744073709551615,2,missing,64,budget(1,1,1));','START + COUNT - 1 exceeds uint64 range'),
                ('merger_walk_budgeted(m,1,2,0,1,0,missing,budget(1,1,1));','RADIUS must be positive'),
                ('merger_walk_budgeted(m,1,2,0,1,3,0,budget(missing,1,1));','PAIR_CAP must be positive'),
                ('merger_walk_budgeted(m,1,2,0,1,3,64,budget(0,missing,1));','MAX_STEPS must be 1..64'),
                ('merger_walk_budgeted('+'m'*64+',0-1,2,0,1,3,64,budget(1,1,1));','object name exceeds 63 bytes'),
                ('const path="x"; merger_walk_budgeted(m,1,2,0,1,3,64,budget(1,1,path));','requires a uint64 constant'),
                ('merger_walk_budgeted(m,1,2,0,1,3,64,budget(1,missing,1));','unknown constant name'),
                ('merger_walk_budgeted(m,1,2,0,1,3,64,budget(1,18446744073709551615+1,1));','uint64 addition overflow'),
                ('merger_walk_budgeted(m,1,2,0,1,3,18446744073709551615,budget(1,1,1));','PAIR_CAP + 1 or candidate span exceeds supported range'),
                (''.join(f'const c{i}=1;' for i in range(23))+'merger_walk_budgeted(m,1,2,0,1,3,64,budget(1,1,1));','exceeds 22 constant declarations'))
            for source,diagnostic in cases:
                with self.subTest(source=source):
                    actual = self.checked(root,source)
                    self.reject(actual,diagnostic)
                    self.assertEqual(actual.stdout,'')
                    if diagnostic in (INNER,OUTER,'expected unsigned integer or parenthesized expression'):
                        for meaning in ('underflow','unknown constant','within uint64','addition overflow'):
                            self.assertNotIn(meaning,actual.stderr)

    def test_guard_failure_vs_accepted_public_prefix_count(self):
        with tempfile.TemporaryDirectory(prefix='ogi-budgeted-prefix-') as temporary:
            root = Path(temporary)
            path = root/'source.pb'; path.write_bytes(fixture())
            for label,command,extra,committed,diagnostic in (
                ('guard','merger_walk_budgeted(grow,1979,2718,12,0,3,64,budget(1,1,1));',(),3,'COUNT must be 1..4'),
                ('prefix','merger_walk_budgeted(grow,1979,2718,12,1,3,1,budget(1,1,1));',(),4,'radius SPR pair cap')):
                never = root/f'{label}-never.pb'
                source = (f'load(source,"{path}");\nmerger_begin(grow,source);\ndrop(source);\n'
                          +command+f'\nmerger_publish_prepared(out,grow); save(out,"{never}");\n')
                actual = self.invoke(source,extra)
                self.reject(actual,diagnostic,committed)
                self.assertEqual(len(self.rows(actual,'merger_begin')),1)
                self.assertEqual(self.rows(actual,'merger_walk_budgeted'),[])
                self.assertFalse(never.exists())

    def test_stream_need_input_and_epipe_consumes_success_once(self):
        with tempfile.TemporaryDirectory(prefix='ogi-budgeted-epipe-') as temporary:
            root = Path(temporary)
            path = root/'source.pb'; path.write_bytes(fixture())
            for budget in (0,1):
                never = root/f'never-{budget}.pb'
                type(self).processes += 1
                process = subprocess.Popen([str(OPTIONS.larch3),*LIMITS],stdin=subprocess.PIPE,
                    stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True,restore_signals=False)
                try:
                    for line,tag in ((f'load(source,"{path}");\n','loaded source '),
                                     ('merger_begin(grow,source);\n','merger_begin grow '),
                                     ('drop(source);\n','dropped source ')):
                        process.stdin.write(line); process.stdin.flush()
                        self.assertTrue(process.stdout.readline().startswith(tag))
                    process.stdin.write('merger_walk_budgeted(grow,1979,2718,12,1,3,64,budget((1+\n')
                    process.stdin.flush()
                    process.stdout.close(); process.stdout = None
                    _,error = process.communicate(f'0),1,{budget})); merger_publish_prepared(out,grow); save(out,"{never}");\n',timeout=30)
                    self.assertEqual(process.returncode,1,error)
                    self.assertIn('committed_commands=4;',error)
                    self.assertIn('command output failed',error)
                    self.assertNotIn('ownership imbalance',error)
                    self.assertFalse(never.exists())
                finally:
                    if process.poll() is None: process.kill(); process.communicate()


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--larch3',type=Path,required=True)
    OPTIONS,remaining = parser.parse_known_args()
    unittest.main(argv=[sys.argv[0],*remaining])
