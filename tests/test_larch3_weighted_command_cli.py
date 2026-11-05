#!/usr/bin/env python3
"""Fixed-point weighted command: independent ordered trees, CDF and ownership."""
import argparse
from copy import deepcopy
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

from test_larch3_extract_cli import LIMITS, MIB
from test_larch3_merge_prepared_cli import actual_projection, numbers
from test_larch3_budgeted_command_cli import (
    fixture, literal_endpoint, NAMES, STATES, LINKS, keyed,
    SUMMARY as OLD_SUMMARY, JOB as OLD_JOB, LAST as OLD_LAST, ASSIGNMENT)
from test_larch3_checkpoint_command_cli import union as tree_union, tiny_fixture, tiny_tree, TINY_NAMES


TAG = 'merger_walk_weighted'
GOLDEN, MASK = 0x9e3779b97f4a7c15, (1 << 64)-1
OUTER = 'expected merger_walk_weighted(M,SEED,MOVE,START,COUNT,RADIUS,CAP,anneal(STEPS,THRESHOLD,BUDGET,TEMP,COOL))'
INNER = 'expected anneal(STEPS,THRESHOLD,BUDGET,TEMP_MILLI,COOL_PPM)'
SUMMARY = tuple('builder_generation sample_seed move_seed start count radius pair_cap max_steps accept_threshold worsening_budget attempted completed cancelled problem problem_offset total_ns reserved_bytes baseline_added endpoint_eligible endpoint_added before_phase before_nodes before_edges after_phase after_nodes after_edges after_dirty after_intent_count after_problem after_problem_offset cumulative_graphs_added cumulative_source_nodes cumulative_source_edges cumulative_duplicate_nodes cumulative_duplicate_edges cumulative_add_calls cumulative_add_failures source_current_bytes controller_current_bytes workers_requested workers_used initial_source_nodes initial_source_edges initial_source_mutations minimum_mutations cumulative_merge_current_bytes cumulative_merge_peak_bytes selection_mode caller_report_bytes factory_total_ns initial_temperature cooling_rate'.split())
JOB = tuple('index id initialized status search_status publication_status problem problem_offset native_attempted score_known native_cancelled no_eligible step_limit_reached worsening_budget_exhausted initial_score initial_ua_score score ua_score attempted_steps completed_steps accepted_steps profitable_commits neutral_commits worsening_commits worsening_spent blocked_worsening pairs invalid_pairs scored_pairs query_count initial_rng_state final_rng_state rng_draws working_current_bytes assigned_current_bytes native_total_ns trajectory_spent_before trajectory_spent_after cooling_step_before cooling_step_after reassignment_score reassignment_ua_score validation_score validation_ua_score working_limit_bytes working_peak_bytes working_allocations working_copy_bytes assigned_limit_bytes assigned_peak_bytes assigned_allocations assigned_copy_bytes working_attempted working_trial_started working_trial_committed working_trial_rolled_back working_node_slots working_edge_slots temperature_before temperature_after'.split())
LAST = tuple('index id attempted completed selected committed cancelled problem problem_offset budget_blocked worsening_delta worsening_spent_before worsening_spent_after eligible chosen_ordinal chosen_index src dst lca chosen_score chosen_ua_score initial_rng_state final_rng_state rng_draws scan_complete scan_incomplete baseline_score baseline_ua_score scan_best_score scan_best_ua_score scan_best_index cooling_step temperature'.split())
ASSIGNMENT_ORDER = tuple('index id role attempted verified add_attempted added status problem problem_offset nodes edges mutations alleles compact_mutations score ua_score assignment_ns add_ns'.split())


def mix(value):
    value = ((value ^ (value >> 30))*0xbf58476d1ce4e5b9) & MASK
    value = ((value ^ (value >> 27))*0x94d049bb133111eb) & MASK
    return value ^ (value >> 31)


class Model:
    """Test-only original-ID ordered topology plus four-DNA-state Sankoff."""
    def __init__(self, tiny=False, positive=False):
        self.tiny, self.positive = tiny, positive
        self.names = TINY_NAMES if tiny else NAMES
        states, edges = tiny_tree(0, positive) if tiny else (STATES, LINKS)
        self.states = states
        self.children = {n:[] for n in states}
        for p,c,_,_ in edges: self.children[p].append(c)
        self.next, self.edge_slots = len(states), len(edges)

    def parents(self):
        return {c:p for p,children in self.children.items() for c in children}

    def apply(self, src, dst):
        parent = self.parents(); p, dp = parent[src], parent[dst]
        binary = len(self.children[p]) == 2
        if binary:
            sibling = next(c for c in self.children[p] if c != src)
            grand = parent[p]
            self.children[grand].remove(p); self.children[grand].append(sibling)
        self.children[p].remove(src); self.children[dp].remove(dst)
        if binary: del self.children[p]
        graft = self.next; self.next += 1
        self.children[graft] = [dst,src]; self.children[dp].append(graft)
        self.edge_slots += 4 if binary else 3

    def valid(self, src, dst):
        parent = self.parents(); p = parent[src]
        if src == dst or src == self.children[0][0]: return False
        if len(self.children[p]) == 2 and (dst == p or parent[dst] == p): return False
        while dst:
            if dst == src: return False
            dst = parent[dst]
        return True

    def score(self):
        order = [0]
        for n in order: order.extend(self.children[n])
        parent = self.parents(); total = ua = 0
        for site in range(3):
            cost, assigned = {}, {0:0}
            for n in reversed(order):
                cost[n] = [int(b != self.states[n][site])*1000000 if n in self.names else
                    sum(min(cost[c][d]+int(b != d) for d in range(4)) for c in self.children[n]) for b in range(4)]
            total += cost[0][0]
            for n in order[1:]:
                preferred = assigned[parent[n]]
                choices = [b for b in range(4) if cost[n][b] == min(cost[n])]
                assigned[n] = preferred if preferred in choices else choices[0]
            ua += sum(assigned[c] != 0 for c in self.children[0])
        return total,ua

    def enumerate(self, radius):
        result = []; parent = self.parents()
        def descend(src, dst, lca, remaining):
            item = dict(src=src,dst=dst,lca=lca,valid=self.valid(src,dst))
            if item['valid']:
                trial = deepcopy(self); trial.apply(src,dst)
                item['score'],item['ua'] = trial.score()
            result.append(item)
            if remaining:
                for c in self.children[dst]: descend(src,c,lca,remaining-1)
        for src in sorted(self.children):
            if src in (0,self.children[0][0]): continue
            previous, current = src,parent[src]
            for distance in range(1,radius+1):
                for sibling in self.children[current]:
                    if sibling != previous: descend(src,sibling,current,radius-distance)
                if current == self.children[0][0]: break
                previous,current = current,parent[current]
        return result


def predict(logical, steps, budget, temp_milli, cool_ppm, tiny=False, positive=False):
    model = Model(tiny,positive); rng = keyed(2718,logical); temperature = temp_milli/1000.
    spent = draws = 0; transcript = []; moves = []
    for index in range(steps):
        baseline,ua = model.score(); pairs = model.enumerate(2 if tiny else 3)
        eligible = [i for i,p in enumerate(pairs) if p['valid'] and p['score'] <= baseline+(not tiny)]
        valid = sum(p['valid'] for p in pairs)
        for p in pairs:
            if p['valid']:
                model.next += 1
                model.edge_slots += 4 if len(model.children[model.parents()[p['src']]]) == 2 else 3
        initial_rng = rng; used = temperature; chosen = None; consumed = 0
        if eligible:
            costs = [max(0,pairs[i]['score']-baseline) for i in eligible]
            if temperature < 1e-10:
                chosen = min(eligible,key=lambda i:(pairs[i]['score'],pairs[i]['src'],pairs[i]['dst']))
            elif len(eligible) == 1: chosen = eligible[0]
            elif len(set(costs)) == 1:
                # Old rejection chooser, not a floating substitute.
                rejection = ((-len(eligible)) & MASK) % len(eligible)
                while True:
                    rng = (rng+GOLDEN) & MASK; consumed += 1; raw = mix(rng)
                    if raw >= rejection: break
                chosen = eligible[raw % len(eligible)]
            else:
                # At 1.443, exp(-1/T) is enclosed by [.4999,.5003].
                # Use rational centre1/2, and REQUIRE its entire uncertainty
                # interval keeps U >1e-5 from both bucket boundaries.
                assert temp_milli == 1443 and (cool_ppm == 1000000 or index == 0)
                assert set(costs) <= {0,1} and temperature == 1.443
                weights = [1 if c == 0 else .5 for c in costs]
                low = [1 if c == 0 else .4999 for c in costs]
                high = [1 if c == 0 else .5003 for c in costs]
                rng = (rng+GOLDEN) & MASK; consumed = 1
                u = (mix(rng) >> 11)*2.**-53; prefix = lo = hi = 0
                for ordinal,i in enumerate(eligible):
                    before = hi/sum(low)
                    prefix += weights[ordinal]; lo += low[ordinal]; hi += high[ordinal]
                    if u*sum(weights) < prefix:
                        assert before+1e-5 < u < lo/sum(high)-1e-5
                        chosen = i; break
                assert chosen is not None
        delta = max(0,pairs[chosen]['score']-baseline) if chosen is not None else 0
        blocked = chosen is not None and delta > budget-spent
        accepted = chosen is not None and not blocked
        if accepted:
            p = pairs[chosen]; moves.append((p['src'],p['dst'])); model.apply(*moves[-1])
            spent += delta; temperature *= cool_ppm/1000000.
        draws += consumed
        transcript.append(dict(pairs=pairs,valid=valid,baseline=baseline,ua=ua,chosen=chosen,
            eligible=len(eligible),ordinal=eligible.index(chosen) if chosen is not None else MASK,
            initial_rng=initial_rng,rng=rng,draws=consumed,temperature=used,index=len(moves)-int(accepted),
            spent=spent,delta=delta,blocked=blocked,accepted=accepted))
        if blocked or chosen is None: break
    return dict(model=model,steps=transcript,moves=tuple(moves),spent=spent,rng=rng,draws=draws,
                temperature=temperature,cooling_index=len(moves),score=model.score())


class WeightedCommandCli(unittest.TestCase):
    processes = 0

    @classmethod
    def tearDownClass(cls): print(f'weighted_command_cli actual_subprocesses={cls.processes}')

    def invoke(self, source='', flags=()):
        type(self).processes += 1
        return subprocess.run([str(OPTIONS.larch3),*LIMITS,*flags],input=source,text=True,capture_output=True,timeout=30)

    @staticmethod
    def rows(actual, tag):
        return [dict(item.split('=',1) for item in line.split() if '=' in item)
                for line in actual.stdout.splitlines() if line.split() and line.split()[0] == tag]

    def okay(self, actual): self.assertEqual((actual.returncode,actual.stderr),(0,''),actual.stderr)

    def reject(self, actual, diagnostic, committed=0):
        self.assertEqual(actual.returncode,1,actual.stderr)
        self.assertIn(f'committed_commands={committed};',actual.stderr)
        self.assertIn(diagnostic,actual.stderr)
        self.assertNotIn('ownership imbalance',actual.stderr)

    def protocol(self, actual, start, count, steps, budget, temp, cool, workers,
                 predictions, geometry, totals, tiny=False, positive=False):
        summary = self.rows(actual,TAG); jobs = self.rows(actual,TAG+'_job')
        lasts = self.rows(actual,TAG+'_last'); assignments = self.rows(actual,TAG+'_assignment')
        self.assertEqual((len(summary),len(jobs),len(lasts),len(assignments)),(1,count,count,2*count))
        self.assertEqual(tuple(summary[0]),SUMMARY)
        for row in jobs: self.assertEqual(tuple(row),JOB)
        for row in lasts: self.assertEqual(tuple(row),LAST)
        for row in assignments: self.assertEqual(tuple(row),ASSIGNMENT_ORDER)
        tags = [line.split()[0] for line in actual.stdout.splitlines() if line.split() and
                (line.split()[0] == TAG or line.split()[0].startswith(TAG+'_'))]
        self.assertEqual(tags,[TAG]+[t for _ in range(count) for t in
            (TAG+'_job',TAG+'_last',TAG+'_assignment',TAG+'_assignment')])
        endpoints = sum(bool(p['moves']) for p in predictions); inputs = 1+count+endpoints
        initial = (6,5,int(positive)) if tiny else (10,9,2)
        r = summary[0]
        numbers(self,r,sample_seed=1979,move_seed=2718,start=start,count=count,radius=2 if tiny else 3,
            pair_cap=8 if tiny else 64,max_steps=steps,accept_threshold=0 if tiny else 1,worsening_budget=budget,
            attempted=1,completed=1,cancelled=0,problem=0,baseline_added=count,endpoint_eligible=endpoints,
            endpoint_added=endpoints,before_phase=0,before_nodes=initial[0],before_edges=initial[1],after_phase=0,
            after_nodes=geometry[0],after_edges=geometry[1],after_dirty=0,after_intent_count=0,after_problem=0,
            cumulative_graphs_added=inputs,cumulative_source_nodes=totals[0],cumulative_source_edges=totals[1],
            cumulative_duplicate_nodes=totals[0]-inputs-(geometry[0]-1),cumulative_duplicate_edges=totals[1]-geometry[1],
            cumulative_add_calls=inputs,cumulative_add_failures=0,source_current_bytes=0,controller_current_bytes=0,
            workers_requested=workers,workers_used=min(count,workers),initial_source_nodes=initial[0],
            initial_source_edges=initial[1],initial_source_mutations=initial[2],minimum_mutations=initial[2],
            selection_mode=1,reserved_bytes=(160+40*count)*MIB)
        self.assertEqual(float.fromhex(r['initial_temperature']),temp/1000.)
        self.assertEqual(float.fromhex(r['cooling_rate']),cool/1000000.)
        self.assertGreater(int(r['caller_report_bytes']),0)
        self.assertLessEqual(int(r['factory_total_ns']),int(r['total_ns']))
        self.assertFalse({'temp_milli','cool_ppm','numeric_count'} & set(r))
        for index,(p,j,last) in enumerate(zip(predictions,jobs,lasts)):
            logical = start+index; taken = len(p['moves']); final = p['score']; end = p['steps'][-1]
            selected = end['pairs'][end['chosen']]; valid = sum(s['valid'] for s in p['steps'])
            profitable = sum(s['accepted'] and s['pairs'][s['chosen']]['score'] < s['baseline'] for s in p['steps'])
            worsening = sum(s['accepted'] and s['delta'] > 0 for s in p['steps'])
            numbers(self,j,index=index,id=logical,initialized=1,status=2,search_status=2,
                publication_status=2 if taken else 0,problem=0,native_attempted=1,score_known=1,native_cancelled=0,
                no_eligible=0,step_limit_reached=int(not end['blocked']),worsening_budget_exhausted=int(end['blocked']),
                initial_score=initial[2],initial_ua_score=int(positive) if tiny else 1,score=final[0],ua_score=final[1],
                attempted_steps=len(p['steps']),completed_steps=len(p['steps']),accepted_steps=taken,
                profitable_commits=profitable,neutral_commits=taken-profitable-worsening,worsening_commits=worsening,
                worsening_spent=p['spent'],blocked_worsening=end['delta'] if end['blocked'] else 0,
                pairs=sum(len(s['pairs']) for s in p['steps']),invalid_pairs=sum(len(s['pairs'])-s['valid'] for s in p['steps']),
                scored_pairs=valid,query_count=valid+len(p['steps']),initial_rng_state=keyed(2718,logical),
                final_rng_state=p['rng'],rng_draws=p['draws'],trajectory_spent_before=0,trajectory_spent_after=p['spent'],
                cooling_step_before=0,cooling_step_after=taken,working_current_bytes=0,assigned_current_bytes=0,
                working_limit_bytes=8*MIB,assigned_limit_bytes=32*MIB,
                working_attempted=sum(len(s['pairs']) for s in p['steps'])+taken,
                working_trial_started=valid+taken,working_trial_committed=taken,working_trial_rolled_back=valid,
                working_node_slots=p['model'].next,working_edge_slots=p['model'].edge_slots)
            self.assertEqual(float.fromhex(j['temperature_before']),temp/1000.)
            self.assertEqual(float.fromhex(j['temperature_after']),p['temperature'])
            best = [(x['score'],x['src'],x['dst'],i,x) for i,x in enumerate(end['pairs']) if x['valid'] and x['score'] < end['baseline']]
            best = min(best) if best else None
            numbers(self,last,index=index,id=logical,attempted=1,completed=1,selected=1,committed=int(end['accepted']),
                cancelled=0,problem=0,budget_blocked=int(end['blocked']),worsening_delta=end['delta'],
                worsening_spent_before=end['spent']-(end['delta'] if end['accepted'] else 0),worsening_spent_after=end['spent'],
                eligible=end['eligible'],chosen_ordinal=end['ordinal'],chosen_index=end['chosen'],src=selected['src'],
                dst=selected['dst'],lca=selected['lca'],chosen_score=selected['score'],chosen_ua_score=selected['ua'],
                initial_rng_state=end['initial_rng'],final_rng_state=end['rng'],rng_draws=end['draws'],scan_complete=1,
                scan_incomplete=0,baseline_score=end['baseline'],baseline_ua_score=end['ua'],
                scan_best_score=best[0] if best else end['baseline'],scan_best_ua_score=best[4]['ua'] if best else end['ua'],
                scan_best_index=best[3] if best else MASK,cooling_step=end['index'])
            self.assertEqual(float.fromhex(last['temperature']),end['temperature'])
            for role,a in enumerate(assignments[2*index:2*index+2]):
                active = role == 0 or bool(taken)
                numbers(self,a,index=index,id=logical,role=role,attempted=int(active),verified=int(active),
                    add_attempted=int(active),added=int(active),status=2 if active else 0,problem=0)
                if active:
                    tree = tiny_tree(steps if role else 0,positive) if tiny else literal_endpoint(p['moves'] if role else ())
                    score,ua = final if role else (initial[2],int(positive) if tiny else 1)
                    numbers(self,a,nodes=len(tree[0]),edges=len(tree[1]),mutations=score,alleles=score,score=score,ua_score=ua)
                else:
                    for key in ('nodes','edges','mutations','alleles','compact_mutations','score','ua_score','assignment_ns','add_ns'):
                        self.assertEqual(a[key],'0',key)
        return [[{k:v for k,v in row.items() if not k.endswith('_ns') and
                    not k.endswith(('allocations','copy_bytes','peak_bytes'))} for row in rows] for rows in (jobs,lasts,assignments)]

    def test_weighted_final_only_science_cooling_sourcefree_and_old_uniform(self):
        # Fixed witnesses corroborate the model BEFORE invoking any program.
        cases = ((12,1,3,1,1443,1000000,False,False,(13,16,4)),
                 (9,1,3,1,1443,0,False,False,(13,16,4)),
                 (4,1,1,0,1443,1000000,False,False,(10,9,2)),
                 (12,1,1,1,0,1000000,False,False,(12,15,4)),
                 (12,2,1,1,1443,1000000,False,False,(14,19,4)),
                 (12,1,3,0,1000,500000,True,True,(6,5,1)))
        self.assertEqual(predict(12,3,1,1443,1000000)['moves'],((5,3),(5,4),(6,3)))
        self.assertEqual(predict(9,3,1,1443,0)['moves'],((4,9),(4,2),(2,3)))
        with tempfile.TemporaryDirectory(prefix='ogi-weighted-cli-science-') as temporary:
            modes = []
            for storage,workers in (('chain',1),('cdra',4)):
                exports = []
                for case,(start,count,steps,budget,temp,cool,tiny,positive,literal) in enumerate(cases):
                    root = Path(temporary)/f'{storage}-{case}'; root.mkdir()
                    path,saved = root/'source.pb',root/'result.pb'
                    path.write_bytes(tiny_fixture(positive) if tiny else fixture())
                    predictions = [predict(i,steps,budget,temp,cool,tiny,positive) for i in range(start,start+count)]
                    base = tiny_tree(0,positive) if tiny else literal_endpoint(())
                    trees = [base]*(1+count)+[(tiny_tree(steps,positive) if tiny else literal_endpoint(p['moves'])) for p in predictions if p['moves']]
                    nodes,arcs,total_n,total_e = tree_union(trees,TINY_NAMES if tiny else NAMES)
                    geometry = len(nodes),len(arcs),sum(len(a[-1])*v for a,v in arcs.items())
                    if literal is not None: self.assertEqual(geometry,literal)
                    source = f'load(source,"{path}");\n'
                    if temp == 0:
                        source += ('merger_begin(old,source); merger_walk_budgeted(old,1979,2718,12,1,3,64,budget(1,1,1));\n'
                            f'merger_publish_prepared(oldout,old); merger_retire(old); save(oldout,"{root/"old.pb"}"); drop(oldout);\n')
                    source += 'merger_begin(grow,source); drop(source);\n'
                    if case == 0: source += ''.join(f'load(held{i},"{path}");\n' for i in range(16))
                    source += ('const sample=2000-21; const move=2700+18; const temperature='+str(temp)+';\n'
                        f'{TAG}(grow,sample,move,{start},{count},{2 if tiny else 3},{8 if tiny else 64},'
                        f'anneal(({steps}+\n0),{0 if tiny else 1},{budget},temperature,{cool})); objects;\n')
                    if case == 0: source += 'drop(held0);\n'
                    source += 'merger_publish_prepared(out,grow); merger_retire(grow);\n'
                    if case == 0: source += ''.join(f'drop(held{i});\n' for i in range(1,16))
                    source += f'validate(out); save(out,"{saved}"); drop(out); objects; help; quit;\n'
                    script = root/'commands.l3'; script.write_text(source,encoding='ascii')
                    actual = self.invoke(flags=('--storage',storage,'--workers',str(workers),'--script',str(script),'--script-mode','submission'))
                    self.okay(actual)
                    observed = self.protocol(actual,start,count,steps,budget,temp,cool,workers,predictions,geometry,(total_n,total_e),tiny,positive)
                    _,actual_nodes,actual_arcs = actual_projection(saved)
                    self.assertEqual((actual_nodes,actual_arcs),(nodes,arcs))
                    self.assertIn('anneal(STEPS,THRESHOLD,BUDGET,TEMP_MILLI,COOL_PPM)',actual.stdout)
                    self.assertIn('T=0 is greedy, not uniform',actual.stdout)
                    if temp == 0:
                        self.assertEqual(set(self.rows(actual,'merger_walk_budgeted')[0]),OLD_SUMMARY)
                        self.assertEqual(set(self.rows(actual,'merger_walk_budgeted_job')[0]),OLD_JOB)
                        self.assertEqual(set(self.rows(actual,'merger_walk_budgeted_last')[0]),OLD_LAST)
                        self.assertEqual(set(self.rows(actual,'merger_walk_budgeted_assignment')[0]),ASSIGNMENT)
                        numbers(self,self.rows(actual,'merger_walk_budgeted_last')[0],chosen_index=17,src=5,dst=7,chosen_score=3,rng_draws=1)
                        self.assertNotEqual((root/'old.pb').read_bytes(),saved.read_bytes())
                    numbers(self,self.rows(actual,'objects')[-1],graphs=0,main_owned_bytes=232,private_owned_bytes=0)
                    exports.append((saved.read_bytes(),observed))
                modes.append(exports)
            self.assertEqual(modes[0],modes[1])

    def checked(self, root, source):
        path = root/'check.l3'; path.write_text(source,encoding='ascii')
        return self.invoke(flags=('--script',str(path),'--script-mode','submission','--check',
                                  '--aggregate-bytes','1','--output-bytes','1'))

    def test_eleven_roles_word5_not_count_constants_and_fixedpoint_extremes(self):
        with tempfile.TemporaryDirectory(prefix='ogi-weighted-cli-check-') as temporary:
            root = Path(temporary)
            declarations = 'const c0=0;'+''.join(f'const c{i}=c{i-1};' for i in range(1,22))
            expression = '+'.join(['1']*16); depth = '('*8+'1'+')'*8
            for temperature in ('0','18446744073709551615'):
                source = declarations+f'{TAG}({"m"*63},{expression},c21,18446744073709551615,1,{depth},64,'
                source += f'anneal((2-1),18446744073709551615,18446744073709551615,{temperature},500000+500000));\n'
                actual = self.checked(root,source); self.okay(actual)
                self.assertEqual(actual.stdout,'')

    def test_hierarchical_whole_submission_syntax_and_numeric_first_faults(self):
        with tempfile.TemporaryDirectory(prefix='ogi-weighted-cli-errors-') as temporary:
            root = Path(temporary)
            cases = (
                (f'{TAG}("bad",missing,0,1,3,64,anneal(1,1,1,1443,0));',OUTER),
                (f'{TAG}(m,1+,2,0,1,3,64,wrong(1));','expected unsigned integer or parenthesized expression'),
                (f'{TAG}(m,missing,2,0,1,3,64,wrong(1,1,1,1443,0));',INNER),
                (f'{TAG}(m,1,2,0,1,3,64,(anneal(1,1,1,1443,0)));',INNER),
                (f'{TAG}(m,1,2,0,1,3,64,anneal(1,1,1,1443));',INNER),
                (f'{TAG}(m,1,2,0,1,3,64,anneal(1,1,1,1443,0)(1));',INNER),
                (f'{TAG}(m,0-1,2,0,1,3,64,anneal(1,1,1,missing+,1000001));','expected unsigned integer or parenthesized expression'),
                (f'{TAG}(m,1,2,0,0,missing,64,anneal(1,1,1,1443,0));','COUNT must be 1..4'),
                (f'{TAG}(m,1,2,18446744073709551615,2,missing,64,anneal(1,1,1,1443,0));','START + COUNT - 1 exceeds uint64 range'),
                (f'{TAG}(m,1,2,0,1,0,missing,anneal(1,1,1,1443,0));','RADIUS must be positive'),
                (f'{TAG}(m,1,2,0,1,3,64,anneal(0,missing,1,1443,0));','MAX_STEPS must be 1..64'),
                (f'{TAG}(m,1,2,0,1,3,64,anneal(1,1,1,1443,1000001));','COOL_PPM must be 0..1000000'),
                (f'{TAG}(m,1,2,0,1,3,64,anneal(1,1,1,18446744073709551615+1,1000001));','uint64 addition overflow'),
                (f'{TAG}({"m"*64},0-1,2,0,1,3,64,anneal(1,1,1,1443,0));','object name exceeds 63 bytes'),
                (''.join(f'const c{i}=1;' for i in range(23))+f'{TAG}(m,1,2,0,1,3,64,anneal(1,1,1,1443,0));','exceeds 22 constant declarations'))
            for source,diagnostic in cases:
                with self.subTest(source=source):
                    actual = self.checked(root,source); self.reject(actual,diagnostic)
                    self.assertEqual(actual.stdout,'')
                    if diagnostic in (INNER,OUTER,'expected unsigned integer or parenthesized expression'):
                        for later in ('unknown constant','underflow','addition overflow','COOL_PPM must'):
                            self.assertNotIn(later,actual.stderr)

    def test_prework_zero_vs_later_public_prefix_stops_suffix_once(self):
        with tempfile.TemporaryDirectory(prefix='ogi-weighted-cli-prefix-') as temporary:
            root = Path(temporary); path = root/'source.pb'; path.write_bytes(fixture())
            cases = (
                ('count',f'{TAG}(grow,1979,2718,9,0,3,64,anneal(3,1,1,1443,0));',(),3,'COUNT must be 1..4'),
                ('quota',f'{TAG}(grow,1979,2718,9,1,3,64,anneal(3,1,1,1443,0));',
                 ('--aggregate-bytes',str(200*MIB-1)),3,'aggregate'),
                ('later',f'{TAG}(grow,1979,2718,9,1,3,44,anneal(3,1,1,1443,0));',(),4,'radius SPR pair cap'))
            for label,command,flags,committed,diagnostic in cases:
                never = root/(label+'-never.pb')
                source = (f'load(source,"{path}");\nmerger_begin(grow,source);\ndrop(source);\n'+command+
                    f'\n{TAG}(grow,1979,2718,9,1,3,64,anneal(1,1,1,1443,0));\n'
                    f'merger_publish_prepared(out,grow); save(out,"{never}");\n')
                actual = self.invoke(source,flags); self.reject(actual,diagnostic,committed)
                self.assertEqual(self.rows(actual,TAG),[])
                self.assertEqual(len(self.rows(actual,'merger_begin')),1)
                self.assertFalse(never.exists())

    def test_need_input_and_epipe_consumes_completed_effect_once(self):
        with tempfile.TemporaryDirectory(prefix='ogi-weighted-cli-epipe-') as temporary:
            root = Path(temporary); path = root/'source.pb'; path.write_bytes(fixture())
            for logical,budget in ((4,0),(9,1)):
                never = root/f'never-{logical}.pb'
                type(self).processes += 1
                process = subprocess.Popen([str(OPTIONS.larch3),*LIMITS],stdin=subprocess.PIPE,
                    stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True,restore_signals=False)
                try:
                    for line,tag in ((f'load(source,"{path}");\n','loaded source '),
                                     ('merger_begin(grow,source);\n','merger_begin grow '),
                                     ('drop(source);\n','dropped source ')):
                        process.stdin.write(line); process.stdin.flush()
                        self.assertTrue(process.stdout.readline().startswith(tag))
                    process.stdin.write(f'{TAG}(grow,1979,2718,{logical},1,3,64,anneal(1,1,{budget},(1443+\n')
                    process.stdin.flush(); process.stdout.close(); process.stdout = None
                    _,error = process.communicate(f'0),0)); merger_publish_prepared(out,grow); save(out,"{never}");\n',timeout=30)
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
