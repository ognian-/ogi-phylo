#!/usr/bin/env python3
"""Checked ALL collection: six literal directed imports, not widened top-K."""
import argparse
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

from test_larch3_extract_cli import LIMITS, MIB
from test_sampling_campaign import parse_native
from test_larch3_spr_min_collect_cli import fixture_bytes, actual_signature, world_costs


TAG = 'merger_collect_all'
OUTER = 'expected merger_collect_all(M,SEED,START,COUNT,RADIUS,PAIR_CAP)'
SUMMARY = tuple('builder_generation sample_seed start count radius pair_cap attempted completed cancelled problem problem_offset total_ns reserved_bytes caller_report_bytes baseline_added alternatives_added replay_batches_attempted replay_batches_verified replay_batches_completed before_phase before_nodes before_edges after_phase after_nodes after_edges after_dirty after_intent_count after_problem after_problem_offset cumulative_graphs_added cumulative_source_nodes cumulative_source_edges cumulative_duplicate_nodes cumulative_duplicate_edges cumulative_add_calls cumulative_add_failures source_current_bytes source_limit_bytes source_peak_bytes source_allocations source_copy_bytes controller_current_bytes controller_limit_bytes controller_peak_bytes controller_allocations controller_copy_bytes cumulative_merge_current_bytes cumulative_merge_peak_bytes initial_source_nodes initial_source_edges initial_source_mutations minimum_mutations'.split())
PHASE = tuple('max_moves runtime_workers_requested runtime_workers_used prepare_ns source_prepare_ns sampling_ns total_ns search_started search_workers_requested search_workers_used search_submitted search_succeeded search_failed search_cancelled search_reserved_bytes search_total_ns search_source_current_bytes search_controller_current_bytes baseline_started baseline_workers_requested baseline_workers_used baseline_submitted baseline_succeeded baseline_failed baseline_cancelled baseline_reserved_bytes baseline_total_ns baseline_source_current_bytes baseline_controller_current_bytes last_publication_started last_publication_submitted last_publication_succeeded last_publication_failed last_publication_cancelled last_publication_total_ns publication_source_current_bytes publication_controller_current_bytes'.split())
JOB = tuple('index id initialized status search_status publication_status problem problem_offset native_attempted baseline_scored complete incomplete native_cancelled baseline_score baseline_ua_score pairs invalid_pairs scored_pairs profitable_pairs ties worse query_count selected_moves alternatives_added working_attempted working_trial_started working_trial_committed working_trial_rolled_back working_node_slots working_edge_slots working_current_bytes working_limit_bytes working_peak_bytes working_allocations working_copy_bytes assigned_current_bytes assigned_limit_bytes assigned_peak_bytes assigned_allocations assigned_copy_bytes last_reassignment_score last_reassignment_ua_score last_validation_score last_validation_ua_score prepare_ns search_ns last_publication_ns native_total_ns'.split())
BASELINE_FIELDS = tuple('index id attempted verified add_attempted added status problem problem_offset nodes edges mutations alleles compact_mutations score ua_score assignment_ns add_ns'.split())
LAST = tuple('ordinal eligible added assignment_started assignment_workers_requested assignment_workers_used assignment_submitted assignment_succeeded assignment_failed assignment_cancelled assignment_reserved_bytes assignment_total_ns source_current_bytes controller_current_bytes'.split())
LAST_MOVE = tuple('ordinal index id eligible begun rolled_back candidate_index src dst lca selected_score selected_ua_score problem problem_offset begin_ns rollback_ns assignment_attempted verified add_attempted added assignment_status assignment_problem assignment_problem_offset nodes edges mutations alleles compact_mutations score ua_score assignment_ns add_ns'.split())
SCHEMAS = dict(zip(('', '_phase', '_job', '_baseline', '_last', '_last_move'),
                   (SUMMARY,PHASE,JOB,BASELINE_FIELDS,LAST,LAST_MOVE)))
NAMES = {2:b'a', 5:b'b', 7:b'c', 8:b'd', 9:b'e'}
# Manual canonical role IDs. Two varying sites suffice: the native independent
# three-site fixture's final site is ALL A and contributes no choices or records.
STATES = ((0,0),(0,0),(0,0),(0,0),(0,0),(1,1),(0,0),(0,0),(0,1),(1,1),
          (2,2),(0,1),(0,1),(0,1),(0,0),(0,1),(1,1),(1,1),(1,1),(1,1),(1,1),
          (0,0),(0,0),(0,1),(0,1))
BASE = ((0,1,-0.0),(1,2,2),(1,3,3),(3,4,4),(3,5,5),(4,6,6),
        (4,7,7),(6,8,8),(6,9,9),(4,10,10),(10,8,11),(10,9,12))
BASELINE = ((0,1,-0.0),(1,2,2),(1,11,3),(11,5,5),(11,12,4),
            (12,7,7),(12,13,6),(13,8,8),(13,9,9))
# Native traversal order8,9,10,18,20,27. Each starts at the SAME assigned
# baseline, not the last alternative. Ordinal4 repeats ordinal0's topology,
# but changes BCDE->c from7 to1; it remains a physical imported occurrence.
ALTERNATIVES = (
    ((0,1,-0.0),(1,2,2),(1,14,1),(14,7,7),(14,18,1),(18,17,1),(18,5,1),(17,8,8),(17,9,9)),
    ((0,1,-0.0),(1,2,2),(1,14,1),(14,7,7),(14,19,6),(19,9,9),(19,20,1),(20,8,1),(20,5,1)),
    ((0,1,-0.0),(1,2,2),(1,14,1),(14,7,7),(14,15,6),(15,8,8),(15,16,1),(16,9,1),(16,5,1)),
    ((0,21,-0.0),(21,18,3),(21,22,1),(18,5,5),(18,17,1),(22,2,1),(22,7,1),(17,8,8),(17,9,9)),
    ((0,1,-0.0),(1,2,2),(1,14,3),(14,7,1),(14,18,1),(18,5,1),(18,17,1),(17,8,8),(17,9,9)),
    ((0,1,-0.0),(1,2,2),(1,24,3),(24,23,4),(24,16,1),(23,7,7),(23,8,1),(16,5,1),(16,9,1)))


def expected(ordinals=tuple(range(6))):
    # Canonical identity is genotype+child leaf partitions, NEVER just node ID,
    # subtree leaves, or cost. First minimum preserves the actual float sign.
    edges = {}
    for contribution in (BASE, BASELINE, *(ALTERNATIVES[i] for i in ordinals)):
        for parent,child,weight in contribution:
            if (parent,child) not in edges or weight < edges[parent,child]:
                edges[parent,child] = weight
    outgoing = {n:[] for edge in edges for n in edge}
    for parent,child in edges: outgoing[parent].append(child)
    leafsets = {}
    def leaves(node):
        if node not in leafsets:
            leafsets[node] = (frozenset((NAMES[node],)) if not outgoing[node] else
                             frozenset().union(*(leaves(c) for c in outgoing[node])))
        return leafsets[node]
    keys = {n:(n == 0,tuple(sorted(leaves(n))),STATES[n],
               tuple(sorted(set(tuple(sorted(leaves(c))) for c in outgoing[n])))) for n in outgoing}
    arcs = set()
    for (parent,child),weight in edges.items():
        mutations = tuple((s,a,b) for s,(a,b) in enumerate(zip(STATES[parent],STATES[child]),1) if a != b)
        arcs.add((keys[parent],keys[child],tuple(sorted(leaves(child))),struct.pack('<f',weight),mutations))
    return set(keys.values()),arcs


def numbers(test, row, **values):
    for key,value in values.items(): test.assertEqual(int(row[key]),value,key)


class CollectAllCommandCli(unittest.TestCase):
    processes = 0

    @classmethod
    def tearDownClass(cls): print(f'collect_all_command_cli actual_subprocesses={cls.processes}')

    def invoke(self, source='', flags=()):
        type(self).processes += 1
        return subprocess.run([str(OPTIONS.larch3),*LIMITS,*flags],input=source,text=True,
                              capture_output=True,timeout=45)

    @staticmethod
    def rows(actual, tag):
        return [dict(word.split('=',1) for word in line.split() if '=' in word)
                for line in actual.stdout.splitlines() if line.split() and line.split()[0] == tag]

    def okay(self, actual): self.assertEqual((actual.returncode,actual.stderr),(0,''),actual.stderr)

    def reject(self, actual, diagnostic, committed=0):
        self.assertEqual(actual.returncode,1,actual.stderr)
        self.assertIn(f'committed_commands={committed};',actual.stderr)
        self.assertIn(diagnostic,actual.stderr)
        self.assertNotIn('ownership imbalance',actual.stderr)

    def checked(self, root, source):
        path = root/'check.l3'; path.write_text(source,encoding='ascii')
        return self.invoke(flags=('--script',str(path),'--script-mode','submission','--check',
                                  '--aggregate-bytes','1','--output-bytes','1'))

    def protocol(self, actual, count, workers):
        self.assertEqual(tuple(map(len,SCHEMAS.values())),(52,37,48,18,14,32))
        self.assertTrue(all(len(set(fields)) == len(fields) for fields in SCHEMAS.values()))
        tagged = [line.split() for line in actual.stdout.splitlines() if line.split() and
                  (line.split()[0] == TAG or line.split()[0].startswith(TAG+'_')) and '(' not in line.split()[0]]
        wanted = [TAG,TAG+'_phase']+[TAG+'_job']*count+[TAG+'_baseline']*count+[TAG+'_last']+[TAG+'_last_move']*count
        self.assertEqual([words[0] for words in tagged],wanted)
        self.assertEqual(len(tagged),3+3*count)
        for words in tagged:
            self.assertEqual(words[1],'grow')
            fields = SCHEMAS[words[0][len(TAG):]]
            self.assertEqual(tuple(word.split('=',1)[0] for word in words[2:]),fields)
            for word in words[2:]: self.assertGreaterEqual(int(word.split('=',1)[1]),0)
        summary = self.rows(actual,TAG)[0]; phase = self.rows(actual,TAG+'_phase')[0]
        source,controller = int(phase['search_source_current_bytes']),int(phase['search_controller_current_bytes'])
        used = min(count,workers); inputs = 1+7*count
        numbers(self,summary,sample_seed=1979,start=12,count=count,radius=3,pair_cap=28,
                attempted=1,completed=1,cancelled=0,problem=0,baseline_added=count,
                alternatives_added=6*count,replay_batches_attempted=6,replay_batches_verified=6,
                replay_batches_completed=6,before_phase=0,before_nodes=11,before_edges=12,
                after_phase=0,after_nodes=25,after_edges=46,after_dirty=0,after_intent_count=0,after_problem=0,
                cumulative_graphs_added=inputs,cumulative_source_nodes=11+70*count,cumulative_source_edges=12+63*count,
                cumulative_duplicate_nodes=63*count-14,cumulative_duplicate_edges=63*count-34,
                cumulative_add_calls=inputs,cumulative_add_failures=0,source_current_bytes=0,
                controller_current_bytes=0,source_limit_bytes=32*MIB,controller_limit_bytes=32*MIB,
                reserved_bytes=(160+40*count)*MIB,
                initial_source_nodes=11,initial_source_edges=12,initial_source_mutations=11,minimum_mutations=5)
        self.assertGreater(int(summary['caller_report_bytes']),0)  # Physical caller storage, not private/RSS charge.
        self.assertGreater(int(summary['source_allocations']),0)
        self.assertGreater(int(summary['controller_allocations']),0)
        self.assertGreater(source,0); self.assertGreater(controller,0)
        numbers(self,phase,max_moves=0,runtime_workers_requested=workers,runtime_workers_used=workers,
                search_started=1,search_workers_requested=workers,search_workers_used=used,
                search_submitted=count,search_succeeded=count,search_failed=0,search_cancelled=0,
                search_reserved_bytes=source+controller+count*40*MIB,
                baseline_started=1,baseline_workers_requested=workers,baseline_workers_used=used,
                baseline_submitted=count,baseline_succeeded=count,baseline_failed=0,baseline_cancelled=0,
                baseline_source_current_bytes=source,last_publication_started=1,
                last_publication_submitted=count,last_publication_succeeded=count,
                last_publication_failed=0,last_publication_cancelled=0,publication_source_current_bytes=source)
        self.assertLessEqual(int(phase['total_ns']),int(summary['total_ns']))
        for i,(job,baseline,move) in enumerate(zip(self.rows(actual,TAG+'_job'),
                self.rows(actual,TAG+'_baseline'),self.rows(actual,TAG+'_last_move'))):
            numbers(self,job,index=i,id=12+i,initialized=1,status=2,search_status=2,publication_status=2,
                    problem=0,native_attempted=1,baseline_scored=1,complete=1,incomplete=0,native_cancelled=0,
                    baseline_score=4,baseline_ua_score=0,pairs=28,invalid_pairs=8,scored_pairs=20,
                    profitable_pairs=6,ties=14,worse=0,query_count=21,selected_moves=6,alternatives_added=6,
                    working_attempted=34,working_trial_started=26,working_trial_committed=0,
                    working_trial_rolled_back=26,working_node_slots=36,working_edge_slots=113,
                    working_current_bytes=0,assigned_current_bytes=0,working_limit_bytes=8*MIB,
                    assigned_limit_bytes=32*MIB,last_reassignment_score=3,last_reassignment_ua_score=0,
                    last_validation_score=3,last_validation_ua_score=0)
            numbers(self,baseline,index=i,id=12+i,attempted=1,verified=1,add_attempted=1,added=1,
                    status=2,problem=0,nodes=10,edges=9,mutations=4,alleles=4,compact_mutations=5,score=4,ua_score=0)
            numbers(self,move,ordinal=5,index=i,id=12+i,eligible=1,begun=1,rolled_back=1,candidate_index=27,
                    src=9,dst=4,lca=3,selected_score=3,selected_ua_score=0,problem=0,assignment_attempted=1,
                    verified=1,add_attempted=1,added=1,assignment_status=2,assignment_problem=0,
                    nodes=10,edges=9,mutations=3,alleles=3,compact_mutations=5,score=3,ua_score=0)
        numbers(self,self.rows(actual,TAG+'_last')[0],ordinal=5,eligible=count,added=count,
                assignment_started=1,assignment_workers_requested=workers,assignment_workers_used=used,
                assignment_submitted=count,assignment_succeeded=count,assignment_failed=0,assignment_cancelled=0,
                source_current_bytes=source)
        last = self.rows(actual,TAG+'_last')[0]
        numbers(self,last,assignment_reserved_bytes=source+int(last['controller_current_bytes'])+count*40*MIB)

    def test_six_native_order_occurrences_sourcefree_fullslots_and_old_sorted_control(self):
        # Establish the literal independent prefixes BEFORE any program call.
        prefixes = ((14,19,15),(17,26,18),(19,31,21),(21,36,23),(23,41,25),(23,41,25),(25,46,28))
        for k,geometry in enumerate(prefixes):
            nodes,arcs = expected(tuple(range(k)))
            self.assertEqual((len(nodes),len(arcs),sum(len(a[-1]) for a in arcs)),geometry)
        self.assertNotEqual(expected((0,)),expected((4,)))  # Same topology, real weight change.
        with tempfile.TemporaryDirectory(prefix='ogi-all-cli-science-') as temporary:
            exports = []
            for storage,workers in (('chain',1),('cdra',4)):
                mode = []
                for count in (1,3):
                    root = Path(temporary)/f'{storage}-{count}'; root.mkdir()
                    path,saved = root/'source.pb',root/'all.pb'
                    path.write_bytes(fixture_bytes(True)); original = path.read_bytes()
                    script = f'load(source,"{path}");\n'
                    if count == 1:
                        script += ('merger_begin(old,source); merger_collect(old,1979,12,1,3,28,4);\n'
                                   f'merger_publish_prepared(oldout,old); merger_retire(old); save(oldout,"{root/"old.pb"}"); drop(oldout);\n')
                    script += 'merger_begin(grow,source); drop(source);\n'
                    if count == 3:
                        script += ''.join(f'load(held{i},"{path}");\n' for i in range(16))+'objects;\n'
                    script += ('const seed=2000-21; const first=10+2; const amount='+str(count)+'; '
                               f'{TAG}(grow,seed,first,amount,(1+\n2),7*4); objects;\n')
                    if count == 3: script += 'drop(held0);\n'
                    script += 'merger_publish_prepared(out,grow); merger_retire(grow);\n'
                    if count == 3: script += ''.join(f'drop(held{i});\n' for i in range(1,16))
                    script += f'validate(out); save(out,"{saved}"); drop(out); objects; help; quit;\n'
                    actual = self.invoke(script,('--storage',storage,'--workers',str(workers)))
                    self.okay(actual)
                    self.protocol(actual,count,workers)
                    graph = parse_native(saved)
                    self.assertEqual(actual_signature(graph),expected())
                    self.assertEqual(world_costs(graph),[2,3,3,3,3,4,5,8])
                    self.assertEqual(path.read_bytes(),original)
                    if count == 1:
                        old = parse_native(root/'old.pb')
                        self.assertEqual(actual_signature(old),expected((2,0,1,3)))
                        self.assertEqual((len(old['nodes']),len(old['edges']),sum(len(e['mutations']) for e in old['edges'])),(23,41,25))
                    else: self.assertEqual([r['graphs'] for r in self.rows(actual,'objects')],['16','16','0'])
                    self.assertIn('merger_collect_all(M,SEED,START,COUNT,RADIUS,PAIR_CAP)',actual.stdout)
                    numbers(self,self.rows(actual,'objects')[-1],graphs=0,main_owned_bytes=192,private_owned_bytes=0)
                    mode.append(saved.read_bytes())
                exports.append(mode)
            self.assertEqual(exports[0],exports[1])

    def test_zero_eligible_has_no_fabricated_last(self):
        with tempfile.TemporaryDirectory(prefix='ogi-all-cli-empty-') as temporary:
            root = Path(temporary); path,saved = root/'source.pb',root/'baseline.pb'
            path.write_bytes(fixture_bytes(True))
            actual = self.invoke(f'load(source,"{path}"); merger_begin(grow,source); drop(source);\n'
                                 f'{TAG}(grow,1979,12,1,1,28); merger_publish_prepared(out,grow); merger_retire(grow);\n'
                                 f'validate(out); save(out,"{saved}"); drop(out); objects; quit;\n')
            self.okay(actual)
            self.assertEqual([line.split()[0] for line in actual.stdout.splitlines() if line.split() and
                (line.split()[0] == TAG or line.split()[0].startswith(TAG+'_')) and '(' not in line.split()[0]],
                [TAG,TAG+'_phase',TAG+'_job',TAG+'_baseline'])
            for suffix in ('','_phase','_job','_baseline'):
                self.assertEqual(tuple(self.rows(actual,TAG+suffix)[0]),SCHEMAS[suffix])
            numbers(self,self.rows(actual,TAG)[0],baseline_added=1,alternatives_added=0,
                    replay_batches_attempted=0,replay_batches_verified=0,replay_batches_completed=0)
            self.assertFalse(self.rows(actual,TAG+'_last'))
            self.assertFalse(self.rows(actual,TAG+'_last_move'))
            graph = parse_native(saved); self.assertEqual(actual_signature(graph),expected(()))
            self.assertEqual(world_costs(graph),[4,5,8])

    def test_five_checked_expression_roles_constants_and_submission_first_faults(self):
        with tempfile.TemporaryDirectory(prefix='ogi-all-cli-check-') as temporary:
            root = Path(temporary)
            constants = 'const c0=1;'+''.join(f'const c{i}=c{i-1};' for i in range(1,22))
            for seed,start,count,radius,cap in (('c21','18446744073709551615','1','(1+2)','7*4'),
                                               ('(2000-21)','2-2','2+2','c21','16+16')):
                actual = self.checked(root,constants+f'{TAG}({"m"*63},{seed},{start},{count},{radius},{cap});')
                self.okay(actual); self.assertEqual(actual.stdout,'')
            cases = (
                (f'{TAG}(m,1,0,1,3);',OUTER),
                (f'{TAG}(m,1,0,1,3,28,1);',OUTER),
                (f'{TAG}("bad",0-1,0,1,3,28);',OUTER),
                (f'{TAG}(m,missing,0,1,3,28+);','expected unsigned integer or parenthesized expression'),
                (f'{TAG}(m,0-1,0,1,3,28);','uint64 subtraction underflow'),
                (f'{TAG}(m,18446744073709551615+1,0,1,3,28);','uint64 addition overflow'),
                (f'{TAG}(m,1,0,0,missing,28);','COUNT must be 1..4'),
                (f'{TAG}(m,1,0,5,missing,28);','COUNT must be 1..4'),
                (f'{TAG}(m,1,18446744073709551615,2,missing,28);','START + COUNT - 1 exceeds uint64 range'),
                (f'{TAG}(m,1,0,1,0,missing);','RADIUS must be positive'),
                (f'{TAG}(m,1,0,1,3,0);','PAIR_CAP must be positive'),
                (f'{TAG}(m,1,0,1,3,18446744073709551615);','ALL collection history/journal plan exceeds supported range'),
                (f'{TAG}({"m"*64},0-1,0,1,3,28);','object name exceeds 63 bytes'),
                (''.join(f'const c{i}=1;' for i in range(23))+f'{TAG}(m,1,0,1,3,28);','exceeds 22 constant declarations'))
            for source,diagnostic in cases:
                actual = self.checked(root,source); self.reject(actual,diagnostic)
                self.assertEqual(actual.stdout,'')
                if diagnostic == OUTER or diagnostic.startswith('expected unsigned'):
                    for later in ('unknown constant','underflow','addition overflow'):
                        self.assertNotIn(later,actual.stderr)

    def test_prework_zero_vs_real_baseline_prefix_failure_stops_suffix_once(self):
        with tempfile.TemporaryDirectory(prefix='ogi-all-cli-fail-') as temporary:
            root = Path(temporary); path = root/'source.pb'; path.write_bytes(fixture_bytes(True))
            cases = (
                ('count',f'{TAG}(grow,1979,12,0,3,28);',(),3,'COUNT must be 1..4'),
                ('quota',f'{TAG}(grow,1979,12,1,3,28);',('--aggregate-bytes',str(200*MIB-1)),3,'aggregate'),
                ('controller',f'{TAG}(grow,1979,12,1,3,28);',('--controller-bytes','1'),3,'owned-memory budget exceeded'),
                ('cap',f'{TAG}(grow,1979,12,2,3,27);',(),4,'radius SPR pair cap'),
                ('missing',f'{TAG}(missing,1979,12,1,3,28);',(),3,'merger'))
            for label,command,flags,committed,diagnostic in cases:
                never = root/(label+'-never.pb')
                source = (f'load(source,"{path}");\nmerger_begin(grow,source);\ndrop(source);\n'+command+
                          f'\n{TAG}(grow,1979,12,1,3,28); merger_publish_prepared(out,grow); save(out,"{never}");\n')
                actual = self.invoke(source,flags); self.reject(actual,diagnostic,committed)
                self.assertEqual(self.rows(actual,TAG),[])
                self.assertFalse(never.exists())

    def test_need_input_and_epipe_consumes_all_collection_once(self):
        with tempfile.TemporaryDirectory(prefix='ogi-all-cli-epipe-') as temporary:
            root = Path(temporary); path = root/'source.pb'; path.write_bytes(fixture_bytes(True))
            for count in (1,3):
                never = root/f'never-{count}.pb'; type(self).processes += 1
                process = subprocess.Popen([str(OPTIONS.larch3),*LIMITS],stdin=subprocess.PIPE,stdout=subprocess.PIPE,
                                           stderr=subprocess.PIPE,text=True,restore_signals=False)
                try:
                    for line,tag in ((f'load(source,"{path}");\n','loaded source '),
                                     ('merger_begin(grow,source);\n','merger_begin grow '),
                                     ('drop(source);\n','dropped source ')):
                        process.stdin.write(line); process.stdin.flush()
                        self.assertTrue(process.stdout.readline().startswith(tag))
                    process.stdin.write(f'{TAG}(grow,1979,12,{count},(1+\n')
                    process.stdin.flush(); process.stdout.close(); process.stdout = None
                    _,error = process.communicate(f'2),28); merger_publish_prepared(out,grow); save(out,"{never}");\n',timeout=45)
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
