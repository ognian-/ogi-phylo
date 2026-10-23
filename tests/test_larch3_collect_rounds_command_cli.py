#!/usr/bin/env python3
"""Actual ALL rounds: independent literal DAG and PRE-round patience truth."""
import argparse
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

from test_larch3_extract_cli import LIMITS, MIB
from test_sampling_campaign import integer, message, varint, parse_native
from test_larch3_weighted_command_cli import Model
# Mature independent literal roles/edges and UNCHANGED94 wire contracts only;
# no production scorer, native transcript or widened top-K expected result.
from test_larch3_collect_all_command_cli import (
    expected, fixture_bytes, actual_signature, world_costs, numbers,
    STATES, NAMES, BASE, BASELINE, ALTERNATIVES, SCHEMAS as LAST_SCHEMAS)

TAG = 'merger_collect_all_rounds'
ROUND = 'merger_collect_all_round'
LAST_TAG = 'merger_collect_all'
OUTER = 'expected merger_collect_all_rounds(M,S,I,N,R,C,ROUNDS,PATIENCE)'
SUMMARY = tuple('builder_generation sample_seed start count radius pair_cap max_rounds patience attempted completed cancelled problem problem_offset attempted_rounds completed_rounds objective_observed observed_pre_round_objective best_observed_objective idle_rounds patience_triggered round_limit_reached public_add_attempts baseline_added alternatives_added replay_batches_attempted replay_batches_verified replay_batches_completed reserved_bytes caller_report_bytes total_ns rounds_ns temporary_allocations temporary_copy_bytes last_report_present before_phase before_nodes before_edges after_phase after_nodes after_edges after_dirty after_intent_count after_problem after_problem_offset cumulative_graphs_added cumulative_source_nodes cumulative_source_edges cumulative_duplicate_nodes cumulative_duplicate_edges cumulative_add_calls cumulative_add_failures cumulative_merge_current_bytes cumulative_merge_peak_bytes'.split())
TRACE = tuple('round start attempted completed cancelled problem problem_offset objective_observed observed_pre_round_objective best_observed_objective idle_rounds public_add_attempts baseline_added alternatives_added pairs scored_pairs query_count ranked_moves reserved_bytes total_ns temporary_allocations temporary_copy_bytes'.split())
SCHEMAS = {TAG:SUMMARY, ROUND:TRACE, **{LAST_TAG+suffix:fields for suffix,fields in LAST_SCHEMAS.items()}}


def optimal_bytes():
    """Hand-encoded ALL25/46/28, not an export from the new driver."""
    edges = {}
    for contribution in (BASE,BASELINE,*ALTERNATIVES):
        for p,c,w in contribution:
            if (p,c) not in edges or w < edges[p,c]: edges[p,c] = w
    children = {n:[] for edge in edges for n in edge}
    for p,c in edges: children[p].append(c)
    sets = {}
    def leaves(n):
        if n not in sets:
            sets[n] = (tuple((NAMES[n],)) if n in NAMES else
                       tuple(sorted(set(x for c in children[n] for x in leaves(c)))))
        return sets[n]
    partitions = {n:sorted(set(leaves(c) for c in children[n])) for n in children}
    data = message(3,b'independent-optimal-all-rounds')+message(4,b'AA')
    for i,((p,c),weight) in enumerate(edges.items()):
        edge = (integer(1,31000+i*19)+integer(2,71000+p*13)+
                integer(3,partitions[p].index(leaves(c)))+integer(4,71000+c*13))
        for site,(a,b) in enumerate(zip(STATES[p],STATES[c]),1):
            if a != b: edge += message(5,integer(1,site)+integer(2,a)+message(3,varint(b)))
        data += message(1,edge+varint(6 << 3 | 5)+struct.pack('<f',weight))
    for n in sorted(children):
        data += message(2,integer(1,71000+n*13)+(message(2,NAMES[n]) if n in NAMES else b''))
    return data


def optimal_neighbours():
    # Literal unique cost2 world: a|(c|(d|(e,b))). Original oracle role IDs,
    # NOT claimed native candidate IDs. The mature test-only Model enumerates
    # directed radius neighbours and solves four-DNA-state Sankoff from leaves.
    model = Model()
    model.children = {0:[1],1:[2,14],14:[7,15],15:[8,16],16:[9,5],2:[],7:[],8:[],9:[],5:[]}
    model.states = {n:(*STATES[n],0) for n in model.children}
    model.names = NAMES; model.next = 17; model.edge_slots = 9
    return model.score(),model.enumerate(3)


class CollectRoundsCommandCli(unittest.TestCase):
    processes = 0

    @classmethod
    def tearDownClass(cls): print(f'collect_rounds_command_cli actual_subprocesses={cls.processes}')

    def invoke(self, source='', flags=()):
        type(self).processes += 1
        return subprocess.run([str(OPTIONS.larch3),*LIMITS,*flags],input=source,text=True,
                              capture_output=True,timeout=45)

    @staticmethod
    def rows(actual, tag, builder='grow'):
        return [dict(w.split('=',1) for w in words[2:]) for line in actual.stdout.splitlines()
                if (words := line.split()) and len(words)>1 and words[0] == tag and words[1] == builder]

    def okay(self, actual): self.assertEqual((actual.returncode,actual.stderr),(0,''),actual.stderr)

    def reject(self, actual, diagnostic, committed=0):
        self.assertEqual(actual.returncode,1,actual.stderr)
        self.assertIn(f'committed_commands={committed};',actual.stderr)
        self.assertIn(diagnostic,actual.stderr); self.assertNotIn('ownership imbalance',actual.stderr)

    def protocol(self, actual, count, workers, limit, patience, optimal=False):
        # A round samples CURRENT before work. The final imports are NOT an
        # extra observed objective; a patience/limit tie is patience success.
        stop_at = patience+(1 if optimal else 2)
        rounds = min(limit,stop_at); stopped = limit >= stop_at
        first_last = not optimal and rounds == 1
        alternatives = 0 if optimal else 6*count
        baselines = rounds*count; inputs = 1+baselines+alternatives
        source_n = (25 if optimal else 11)+10*(inputs-1)
        source_e = (46 if optimal else 12)+9*(inputs-1)
        reservation = (160+40*count)*MIB
        tagged = [words for line in actual.stdout.splitlines() if (words := line.split()) and len(words)>1 and
                  words[1] == 'grow' and '(' not in words[0] and
                  (words[0] == LAST_TAG or words[0].startswith(LAST_TAG+'_'))]
        wanted = [TAG]+[ROUND]*rounds+[LAST_TAG,LAST_TAG+'_phase']+[LAST_TAG+'_job']*count+[LAST_TAG+'_baseline']*count
        if first_last: wanted += [LAST_TAG+'_last']+[LAST_TAG+'_last_move']*count
        self.assertEqual([w[0] for w in tagged],wanted)
        self.assertLessEqual(len(tagged),20)
        self.assertEqual((len(SUMMARY),len(TRACE)),(53,22))
        for words in tagged:
            self.assertEqual(tuple(w.split('=',1)[0] for w in words[2:]),SCHEMAS[words[0]])
            self.assertTrue(all(int(w.split('=',1)[1]) >= 0 for w in words[2:]))
        s = self.rows(actual,TAG)[0]; traces = self.rows(actual,ROUND)
        objective = 5 if first_last else 2
        idle = rounds-1 if optimal else max(0,rounds-2)
        numbers(self,s,sample_seed=1979,start=12,count=count,radius=3,pair_cap=28,max_rounds=limit,patience=patience,
                attempted=1,completed=1,cancelled=0,problem=0,attempted_rounds=rounds,completed_rounds=rounds,
                objective_observed=1,observed_pre_round_objective=objective,best_observed_objective=objective,
                idle_rounds=idle,patience_triggered=int(stopped),round_limit_reached=int(not stopped),
                public_add_attempts=baselines+alternatives,baseline_added=baselines,alternatives_added=alternatives,
                replay_batches_attempted=0 if optimal else 6,replay_batches_verified=0 if optimal else 6,
                replay_batches_completed=0 if optimal else 6,reserved_bytes=reservation,last_report_present=1,
                before_phase=0,before_nodes=25 if optimal else 11,before_edges=46 if optimal else 12,
                after_phase=0,after_nodes=25,after_edges=46,after_dirty=0,after_intent_count=0,after_problem=0,
                cumulative_graphs_added=inputs,cumulative_source_nodes=source_n,cumulative_source_edges=source_e,
                cumulative_duplicate_nodes=source_n-inputs-24,cumulative_duplicate_edges=source_e-46,
                cumulative_add_calls=inputs,cumulative_add_failures=0)
        for k,t in enumerate(traces):
            first = not optimal and k == 0; observed = 5 if first else 2
            numbers(self,t,round=k,start=12+k*count,attempted=1,completed=1,cancelled=0,problem=0,
                    objective_observed=1,observed_pre_round_objective=observed,best_observed_objective=observed,
                    idle_rounds=k if optimal else max(0,k-1),public_add_attempts=count*(7 if first else 1),
                    baseline_added=count,alternatives_added=6*count if first else 0,pairs=28*count,
                    scored_pairs=20*count,query_count=21*count,ranked_moves=6*count if first else 0,
                    reserved_bytes=reservation)
        for field in ('temporary_allocations','temporary_copy_bytes'):
            self.assertEqual(int(s[field]),sum(int(t[field]) for t in traces))
        self.assertEqual(int(s['rounds_ns']),sum(int(t['total_ns']) for t in traces))
        self.assertGreaterEqual(int(s['total_ns']),int(s['rounds_ns']))
        self.assertEqual(int(s['reserved_bytes']),max(int(t['reserved_bytes']) for t in traces))
        last = self.rows(actual,LAST_TAG)[0]; phase = self.rows(actual,LAST_TAG+'_phase')[0]
        last_start = 12+(rounds-1)*count; used = min(count,workers)
        numbers(self,last,sample_seed=1979,start=last_start,count=count,radius=3,pair_cap=28,attempted=1,completed=1,
                cancelled=0,problem=0,baseline_added=count,alternatives_added=6*count if first_last else 0,
                replay_batches_attempted=6 if first_last else 0,replay_batches_verified=6 if first_last else 0,
                replay_batches_completed=6 if first_last else 0,source_current_bytes=0,controller_current_bytes=0,
                reserved_bytes=reservation,initial_source_nodes=11 if first_last else 25,
                initial_source_edges=12 if first_last else 46,initial_source_mutations=11 if first_last else 28,
                minimum_mutations=5 if first_last else 2,cumulative_graphs_added=inputs,
                cumulative_source_nodes=source_n,cumulative_source_edges=source_e)
        self.assertGreater(int(s['caller_report_bytes']),int(last['caller_report_bytes']))
        self.assertEqual(last['total_ns'],traces[-1]['total_ns'])
        source,controller = int(phase['search_source_current_bytes']),int(phase['search_controller_current_bytes'])
        numbers(self,phase,max_moves=0,runtime_workers_requested=workers,runtime_workers_used=workers,
                search_workers_used=used,search_succeeded=count,search_failed=0,search_cancelled=0,
                search_reserved_bytes=source+controller+40*count*MIB,baseline_succeeded=count,
                baseline_workers_used=used,last_publication_started=int(first_last))
        jobs = self.rows(actual,LAST_TAG+'_job'); baseline = self.rows(actual,LAST_TAG+'_baseline')
        for i,(j,b) in enumerate(zip(jobs,baseline)):
            numbers(self,j,index=i,id=last_start+i,initialized=1,complete=1,incomplete=0,native_cancelled=0,
                    baseline_score=4 if first_last else 2,baseline_ua_score=0,pairs=28,invalid_pairs=8,
                    scored_pairs=20,profitable_pairs=6 if first_last else 0,ties=14 if first_last else 4,
                    worse=0 if first_last else 16,query_count=21,selected_moves=6 if first_last else 0,
                    alternatives_added=6 if first_last else 0,working_attempted=34 if first_last else 28,
                    working_trial_started=26 if first_last else 20,working_trial_committed=0,
                    working_trial_rolled_back=26 if first_last else 20,working_node_slots=36 if first_last else 30,
                    working_edge_slots=113 if first_last else 89,working_current_bytes=0,assigned_current_bytes=0,
                    working_limit_bytes=8*MIB,assigned_limit_bytes=32*MIB)
            numbers(self,b,index=i,id=last_start+i,attempted=1,verified=1,add_attempted=1,added=1,
                    nodes=10,edges=9,mutations=4 if first_last else 2,alleles=4 if first_last else 2,
                    score=4 if first_last else 2,ua_score=0,compact_mutations=5 if first_last else 2)
        allocations = int(last['source_allocations'])+int(last['controller_allocations'])
        copies = int(last['source_copy_bytes'])+int(last['controller_copy_bytes'])
        allocations += sum(int(j['working_allocations'])+int(j['assigned_allocations']) for j in jobs)
        copies += sum(int(j['working_copy_bytes'])+int(j['assigned_copy_bytes']) for j in jobs)
        numbers(self,traces[-1],temporary_allocations=allocations,temporary_copy_bytes=copies)
        if first_last:
            numbers(self,self.rows(actual,LAST_TAG+'_last')[0],ordinal=5,eligible=count,added=count)
            for m in self.rows(actual,LAST_TAG+'_last_move'):
                numbers(self,m,ordinal=5,candidate_index=27,src=9,dst=4,lca=3,selected_score=3,
                        selected_ua_score=0,verified=1,rolled_back=1,added=1,mutations=3,compact_mutations=5)
        else:
            self.assertFalse(self.rows(actual,LAST_TAG+'_last'))
            self.assertGreater(int(s['public_add_attempts']),int(last['baseline_added']))

    def test_literal_science_pre_round_patience_limit_and_already_optimal(self):
        nodes,arcs = expected(); self.assertEqual((len(nodes),len(arcs),sum(len(a[-1]) for a in arcs)),(25,46,28))
        baseline,neighbours = optimal_neighbours()
        self.assertEqual(baseline,(2,0)); self.assertEqual(len(neighbours),28)
        self.assertEqual(sum(not p['valid'] for p in neighbours),8)
        self.assertEqual([sum(p['valid'] and p['score'] == cost for p in neighbours) for cost in (2,3,4)],[4,12,4])
        self.assertEqual([(p['src'],p['dst']) for p in neighbours if p['valid'] and p['score'] == 2],[(2,7),(2,15),(7,2),(15,2)])
        cases = ((1,4,1,False),(3,3,1,False),(1,1,1,False),(1,4,1,True))
        with tempfile.TemporaryDirectory(prefix='ogi-rounds-cli-science-') as temporary:
            exports = []
            for storage,workers in (('chain',1),('cdra',4)):
                mode = []
                for n,(count,limit,patience,optimal) in enumerate(cases):
                    root = Path(temporary)/f'{storage}-{n}'; root.mkdir()
                    path,saved = root/'source.pb',root/'result.pb'
                    path.write_bytes(optimal_bytes() if optimal else fixture_bytes(True)); original = path.read_bytes()
                    script = f'load(source,"{path}");\n'
                    if limit == 1:
                        script += ('merger_begin(old,source); merger_collect_all(old,1979,12,1,3,28); '
                                   f'merger_publish_prepared(oldout,old); merger_retire(old); save(oldout,"{root/"old.pb"}"); drop(oldout);\n')
                    script += 'merger_begin(grow,source); drop(source);\n'
                    if count == 3:
                        script += ''.join(f'load(held{i},"{path}");\n' for i in range(16))+'objects;\n'
                    # Keep declarations in the SAME pending submission, not a
                    # previous completed default-line submission's environment.
                    script += ('const seed=2000-21; const first=10+2; const width='+str(count)+'; '
                               f'{TAG}(grow,seed,first,width,(1+\n2),7*4,({limit}+0),({patience}+0)); objects;\n')
                    if count == 3: script += 'drop(held0);\n'
                    script += 'merger_publish_prepared(out,grow); merger_retire(grow);\n'
                    if count == 3: script += ''.join(f'drop(held{i});\n' for i in range(1,16))
                    script += f'validate(out); save(out,"{saved}"); drop(out); objects; help; quit;\n'
                    actual = self.invoke(script,('--storage',storage,'--workers',str(workers)))
                    self.okay(actual); self.protocol(actual,count,workers,limit,patience,optimal)
                    graph = parse_native(saved); self.assertEqual(actual_signature(graph),expected())
                    self.assertEqual(world_costs(graph),[2,3,3,3,3,4,5,8]); self.assertEqual(path.read_bytes(),original)
                    if limit == 1:
                        self.assertEqual((root/'old.pb').read_bytes(),saved.read_bytes())
                        self.assertEqual(tuple(self.rows(actual,LAST_TAG,'old')[0]),LAST_SCHEMAS[''])
                    if count == 3:
                        objects = [dict(w.split('=',1) for w in line.split()[1:]) for line in actual.stdout.splitlines() if line.startswith('objects ')]
                        self.assertEqual([o['graphs'] for o in objects],['16','16','0'])
                    self.assertIn(TAG+'(M,SEED,START,COUNT,RADIUS,PAIR_CAP,ROUNDS,PATIENCE)',actual.stdout)
                    last_object = [line for line in actual.stdout.splitlines() if line.startswith('objects ')][-1]
                    self.assertIn('graphs=0 ',last_object); self.assertIn('main_owned_bytes=192 ',last_object)
                    mode.append(saved.read_bytes())
                exports.append(mode)
            self.assertEqual(exports[0],exports[1])

    def checked(self, root, source):
        path = root/'check.l3'; path.write_text(source,encoding='ascii')
        return self.invoke(flags=('--script',str(path),'--script-mode','submission','--check',
                                  '--aggregate-bytes','1','--output-bytes','1'))

    def test_seven_expressions_constants_hierarchy_and_complete_advertised_ids(self):
        with tempfile.TemporaryDirectory(prefix='ogi-rounds-cli-check-') as temporary:
            root = Path(temporary)
            constants = 'const c0=1;'+''.join(f'const c{i}=c{i-1};' for i in range(1,22))
            for start,count,limit,patience in (('18446744073709551608','2','4','c21'),
                                               ('18446744073709551615','1','c21','(2-1)')):
                actual = self.checked(root,constants+f'{TAG}({"m"*63},c21,{start},{count},(1+2),7*4,{limit},{patience});')
                self.okay(actual); self.assertEqual(actual.stdout,'')
            cases = (
                (f'{TAG}(m,1,0,1,3,28,4);',OUTER),
                (f'{TAG}(m,1,0,1,3,28,4,1,1);',OUTER),
                (f'{TAG}("bad",0-1,0,1,3,28,4,1);',OUTER),
                (f'{TAG}(m,missing,0,1,3,28,4,missing+);','expected unsigned integer or parenthesized expression'),
                (f'{TAG}(m,0-1,0,1,3,28,4,1);','uint64 subtraction underflow'),
                (f'{TAG}(m,1,0,0,missing,28,4,1);','COUNT must be 1..4'),
                (f'{TAG}(m,1,18446744073709551615,2,missing,28,4,1);','START + COUNT - 1 exceeds uint64 range'),
                (f'{TAG}(m,1,0,1,0,missing,4,1);','RADIUS must be positive'),
                (f'{TAG}(m,1,0,1,3,18446744073709551615,missing,1);','ALL collection history/journal plan exceeds supported range'),
                (f'{TAG}(m,1,0,1,3,28,0,missing);','ROUNDS must be 1..4'),
                (f'{TAG}(m,1,0,1,3,28,5,1);','ROUNDS must be 1..4'),
                (f'{TAG}(m,1,18446744073709551609,2,3,28,4,missing);','START + ROUNDS * COUNT - 1 exceeds uint64 range'),
                (f'{TAG}(m,1,0,1,3,28,4,0);','PATIENCE must be 1..4'),
                (f'{TAG}(m,1,0,1,3,28,4,5);','PATIENCE must be 1..4'),
                (f'{TAG}({"m"*64},0-1,0,1,3,28,4,1);','object name exceeds 63 bytes'),
                (''.join(f'const c{i}=1;' for i in range(23))+f'{TAG}(m,1,0,1,3,28,4,1);','exceeds 22 constant declarations'))
            for source,diagnostic in cases:
                actual = self.checked(root,source); self.reject(actual,diagnostic)
                self.assertEqual(actual.stdout,'')
                if diagnostic == OUTER or diagnostic.startswith('expected unsigned'):
                    for later in ('unknown constant','underflow','ROUNDS must','PATIENCE must'):
                        self.assertNotIn(later,actual.stderr)

    def test_real_public_prefix_vs_guard_zero_environment_reset_and_sticky_suffix(self):
        with tempfile.TemporaryDirectory(prefix='ogi-rounds-cli-prefix-') as temporary:
            root = Path(temporary); path = root/'source.pb'; path.write_bytes(fixture_bytes(True))
            cases = (
                ('missing',f'{TAG}(missing,1979,12,1,3,28,4,1);',(),3,'merger'),
                ('count',f'{TAG}(grow,1979,12,0,3,28,4,1);',(),3,'COUNT must be 1..4'),
                ('ids',f'{TAG}(grow,1979,18446744073709551609,2,3,28,4,1);',(),3,'START + ROUNDS'),
                ('quota',f'{TAG}(grow,1979,12,1,3,28,4,1);',('--aggregate-bytes',str(200*MIB-1)),3,'aggregate'),
                ('controller',f'{TAG}(grow,1979,12,1,3,28,4,1);',('--controller-bytes','1'),3,'owned-memory budget exceeded'),
                ('cap',f'{TAG}(grow,1979,12,2,3,27,4,1);',(),4,'radius SPR pair cap'),
                ('env',f'const cap=28; {TAG}(grow,1979,12,1,3,cap,4,1);\n{TAG}(grow,1979,12,1,3,cap,4,1);',(),4,'unknown constant name'))
            for name,command,flags,committed,diagnostic in cases:
                never = root/(name+'-never.pb')
                source = (f'load(source,"{path}");\nmerger_begin(grow,source);\ndrop(source);\n'+command+
                          f'\n{TAG}(grow,1979,12,1,3,28,4,1); merger_publish_prepared(out,grow); save(out,"{never}");\n')
                actual = self.invoke(source,flags); self.reject(actual,diagnostic,committed)
                self.assertEqual(len(self.rows(actual,TAG)),int(name == 'env'))
                self.assertFalse(never.exists())

    def test_need_input_and_epipe_counts_three_rounds_as_one_command(self):
        with tempfile.TemporaryDirectory(prefix='ogi-rounds-cli-epipe-') as temporary:
            root = Path(temporary); path = root/'source.pb'; path.write_bytes(fixture_bytes(True))
            for count in (1,3):
                never = root/f'never-{count}.pb'; type(self).processes += 1
                process = subprocess.Popen([str(OPTIONS.larch3),*LIMITS],stdin=subprocess.PIPE,stdout=subprocess.PIPE,
                                           stderr=subprocess.PIPE,text=True,restore_signals=False)
                try:
                    for line,tag in ((f'load(source,"{path}");\n','loaded source '),
                                     ('merger_begin(grow,source);\n','merger_begin grow '),
                                     ('drop(source);\n','dropped source ')):
                        process.stdin.write(line); process.stdin.flush(); self.assertTrue(process.stdout.readline().startswith(tag))
                    process.stdin.write(f'{TAG}(grow,1979,12,{count},3,28,(2+\n')
                    process.stdin.flush(); process.stdout.close(); process.stdout = None
                    _,error = process.communicate(f'2),1); merger_publish_prepared(out,grow); save(out,"{never}");\n',timeout=45)
                    self.assertEqual(process.returncode,1,error); self.assertIn('committed_commands=4;',error)
                    self.assertIn('command output failed',error); self.assertNotIn('ownership imbalance',error)
                    self.assertFalse(never.exists())
                finally:
                    if process.poll() is None: process.kill(); process.communicate()


if __name__ == '__main__':
    parser = argparse.ArgumentParser(); parser.add_argument('--larch3',type=Path,required=True)
    OPTIONS,remaining = parser.parse_known_args(); unittest.main(argv=[sys.argv[0],*remaining])
