"""Optimize one checked Source with grammar SPR, additive merge and enrichment."""

import argparse
from collections import Counter
from concurrent.futures import FIRST_COMPLETED, ThreadPoolExecutor, wait
from dataclasses import dataclass
import json
import math
import os
from pathlib import Path
import resource
import signal
import subprocess
import sys
from time import monotonic

from . import controller as shared, worker
from .machine import MachineSession
from .owner import ResidentOwner


WIDE_LEASES = (
    ((24, 64), (8, 32), (32, 128)),
    ((64, 128), (24, 96), (12, 64)),
    ((12, 48), (48, 128), (24, 96)),
)


@dataclass(frozen=True)
class Policy(shared.Policy):
    @property
    def worker_slots(self):
        cores = tuple(cpu for cpu in self.cpus if cpu != self.owner_cpu)
        if not cores:
            return ((self.owner_cpu,),)
        slots = tuple((cpu,) for cpu in cores[self.worker_width:])
        return (cores[:self.worker_width], *slots)[:self.max_lanes]


class Optimizer(shared.SharedController):
    def __init__(self, owner, binary, output, policy, *, worker_bytes, target, context_binary, started,
                 final_target=None, incumbent=None, start_phase='spr', regional_reserve=0,
                 plateau_spr_seconds=None):
        super().__init__(owner, worker, output, policy, started=started)
        self.binary = binary
        self.worker_bytes = worker_bytes
        self.owner_bytes = owner.session.memory_bytes
        self.target = target
        self.final_target = final_target
        self.incumbent = incumbent
        self.incumbent_receipt = None
        self.seed_incumbent = None
        self.start_phase = start_phase
        self.regional_reserve = regional_reserve
        self.plateau_spr_seconds = plateau_spr_seconds
        self.plateau_rounds = []
        self.context_binary = context_binary
        self.producer_count = 0
        self.draw_count = 0
        self.enrichment = []
        self.producer_seconds = {}
        self.producer_rate = {}
        self.handoff = None
        self.observations = None
        self.last_chart_s = 0.0
        self.initial_chart_s = 0.0
        self.materialize_s = 0.0
        self.deep = False
        self.reentry = None
        self.diverse_candidate = None
        self.known_trees = {}
        self.seeds_used = Counter()
        self.spr_radius = None
        self.spr_wave = 0
        self.flat_passes = []
        self.completed_drift = []

    def record_met(self):
        return self.final_target is not None and self.owner_status is not None and self.chart_state == 'exact' \
            and self.owner_status['exact_total'] is not None and self.owner_status['exact_total'] <= self.final_target

    def protect_strict_offers(self):
        return True

    def offer(self, lane, tree, joined_event, *, previous=None):
        key = tree.witness['sha256']
        state = self.owner_status or {}
        score = state.get('exact_total')
        # A checked improving witness is always eligible to go through the
        # native admission checks. Give tied alternatives room for distinct
        # topology instead of filling the retention allowance with aliases.
        if score is not None and tree.total >= score and key not in self.transferred:
            identity = self.profile(tree)['identity']
            if identity in self.known_trees and self.known_trees[identity].total <= tree.total:
                self.emit('offer-screened', lane=lane, joined_event=joined_event, reason='retained_topology_alias',
                          **tree.fields())
                return
        super().offer(lane, tree, joined_event, previous=previous)
        if key in self.transferred:
            self.retain_seed(tree)

    def retain_seed(self, tree):
        identity = self.profile(tree)['identity']
        if identity not in self.known_trees or tree.total < self.known_trees[identity].total:
            self.known_trees[identity] = tree

    def diverse_seed(self, anchor, used):
        old = self.profile(anchor)
        candidates = []
        for key, tree in self.known_trees.items():
            if key not in used and tree.total <= anchor.total + self.policy.activation_regret:
                distance = len(self.profile(tree)['partitions'] ^ old['partitions'])
                if distance >= self.policy.min_distance:
                    candidates.append((self.seeds_used[key], tree.total, -distance, key, tree))
        if candidates:
            _, _, _, key, tree = min(candidates)
            self.seeds_used[key] += 1
            return tree
        return None

    def settle(self, deadline):
        beginning = monotonic()
        touched = False
        while self.chart_state in ('pending', 'paused'):
            if not self.repair(deadline=deadline):
                break
            touched = True
        if touched:
            if self.generation == 0:
                self.initial_chart_s += monotonic() - beginning
            else:
                self.last_chart_s = monotonic() - beginning
        return self.chart_state == 'exact'

    def exact_tree(self, deadline):
        if self.chart_state != 'exact' or not self.owner_status:
            return None
        value = self.owner_status['exact_total']
        if self.seed_incumbent is not None and self.seed_incumbent.total == value:
            return self.seed_incumbent
        bound = self.owner_status['checked_upper_bound']
        if bound is not None and bound['score']['TOTAL'] == value:
            return shared.Tree.checked(bound)
        began = monotonic()
        receipt = self.owner_call('checkpoint', deadline=deadline)
        self.emit('chart-checkpoint', result=receipt)
        if receipt and receipt['status'] == 'checked':
            self.materialize_s = max(self.materialize_s, monotonic() - began)
            tree = shared.Tree.checked(receipt)
            self.feasible(tree, self.source, chart=True)
            self.remember('chart_checkpoint', tree, source=self.source)
            return tree
        return None

    def private_draw(self, ordinal, deadline, cpu, *, domain):
        seconds = deadline - monotonic()
        if seconds < 3 or not self.owner_available:
            return None, None
        self.draw_count += 1
        directory = self.output / 'draws' / str(self.draw_count)
        result = worker.draw_checked(self.binary, worker.validate_pin(self.source), directory,
                                     cpus=(cpu,), seconds=seconds,
                                     seed=self.seed_for('draw', self.generation, ordinal),
                                     domain=domain, memory_bytes=self.worker_bytes)
        process = result['process']
        self.worker_cpu_s += process['user_s'] + process['system_s']
        self.worker_core_seconds += process['wall_s']
        event = self.emit('adaptive-draw', ordinal=ordinal, domain=domain, result=result)
        return shared.Tree.checked(result) if result['status'] == 'complete' else None, event

    def draw(self, anchor, ordinal, deadline, cpu):
        shape = self.owner_status['source_shape']
        if shape['edges'] == shape['nodes'] - 1:
            return None
        domain = 'minimum' if ordinal % 2 == 0 else 'all'
        candidate, event = self.private_draw(ordinal, deadline, cpu, domain=domain)
        if candidate is None or candidate.total > anchor.total + self.policy.activation_regret:
            return None
        profile = self.profile(candidate)
        old = self.profile(anchor)
        if (profile['names'], profile['reference']) != (old['names'], old['reference']):
            raise ValueError('Source draw changed the observations or reference')
        distance = len(profile['partitions'] ^ old['partitions'])
        if profile['identity'] == old['identity'] or distance < 2:
            return None
        self.transferred.add(candidate.witness['sha256'])
        self.remember('diverse_draw', candidate, source=self.source, distance=distance, event=event)
        self.retain_seed(candidate)
        return candidate

    def lease(self, pool, lane, radius, maximum, seconds, *, confirmation=False, wide=False):
        tail = min(self.policy.worker_tail, max(2.0, seconds / 4))
        interval = seconds - tail
        if interval < 1:
            return False
        serial = self.search_issues[lane.index]
        directory = self.output / 'workers' / f'lane-{lane.index:03d}-{serial:04d}'
        job = shared.Job(lane, lane.current, self.generation, self.source,
                         self.seed_for('worker', lane.index, serial), serial, lane.age, directory)
        passes = max(24, int(interval * (2 if self.deep else 6)))
        commits = max(512, int(interval * (32 if self.deep else 96)))
        available = self.worker_bytes - 64 * worker.MIB
        workers = len(lane.cpus)
        pair_limit = max(1_000_000_000, int(interval * (1_000_000_000 if self.deep else 40_000_000)))
        limits = {'spr-optimizer-passes': passes, 'spr-optimizer-commits': commits,
                  'spr-neutral-pulses': 0 if confirmation else max(4, int(interval / 2)),
                  'spr-neutral-steps': 96 if self.deep else 24,
                  'spr-pairs': min(1_000_000_000_000, pair_limit),
                  'spr-neutral-pairs': min(10_000_000_000, pair_limit // 2),
                  'spr-source-visits': 20_000_000, 'aggregate-bytes': available,
                  'memory-bytes': min(512 * worker.MIB, available // 12),
                  'controller-bytes': min(512 * worker.MIB, available // 10),
                  'working-bytes': min(256 * worker.MIB, available // (4 * (workers + 1))),
                  'score-bytes': min(worker.GIB, available // (3 * workers)),
                  'output-bytes': min(512 * worker.MIB, available // 7)}
        if wide:
            limits.update({'spr-optimizer-passes': 256, 'spr-optimizer-commits': 2048,
                           'spr-neutral-pulses': 0 if confirmation else 16, 'spr-neutral-steps': 64,
                           'spr-pairs': 1_000_000_000_000, 'spr-neutral-pairs': 10_000_000_000})
        options = dict(cpus=lane.cpus, seed=job.seed, seconds=interval, tail=tail,
                       radius=radius, max_radius=maximum, source_batch=32768 if self.deep else (2048 if wide else 512),
                       limits=limits, memory_bytes=self.worker_bytes)
        self.emit('worker-issue', owner=lane.evidence(), input_generation=self.generation,
                  input_source=self.source, seed=job.seed, radius=radius, max_radius=maximum,
                  lease_s=seconds, confirmation=confirmation, output=str(directory))
        future = pool.submit(worker.search, self.binary, worker.validate_pin(job.start.witness), directory, **options)
        self.pending[future] = job
        self.search_issues[lane.index] += 1
        lane.attempts += 1
        self.counts['workers_issued'] += 1
        return True

    def sweep(self, anchor, deadline, *, reentry=False, finish_record=False):
        target = self.final_target if finish_record else self.target
        diameter = self.profile(anchor)['diameter']
        wide = not self.deep and (self.target is not None or self.final_target is not None)
        ceiling = 128 if self.deep or wide else min(256, max(64, 1 << (diameter - 1).bit_length()))
        radius = self.spr_radius if not reentry and self.spr_radius is not None else (4 if self.deep else 8)
        flat = [] if reentry else self.flat_passes
        drift = [] if reentry else self.completed_drift
        previous = anchor.total
        ceiling_reason = 'spr_allowance'
        checked_before = self.counts['workers_checked']
        flat_waves = 0
        refined = set()
        with ThreadPoolExecutor(max_workers=len(self.policy.worker_slots)) as pool:
            for wave in range(1, 2 if reentry else (65 if wide else 9)):
                if deadline - monotonic() < 6 or not self.owner_available:
                    break
                if self.record_met():
                    ceiling_reason = 'final_score_reached'
                    break
                if not reentry:
                    self.spr_wave += 1
                wave_checked = self.counts['workers_checked']
                current = anchor if reentry else self.exact_tree(deadline) or anchor
                if self.chart_state == 'exact' and current.total < previous:
                    flat.clear()
                    drift.clear()
                    previous = current.total
                confirm = (not wide and not reentry and
                           any(row['generation'] == self.generation for row in (*drift, *flat)))
                width = ceiling if confirm else radius
                slots = {lane.cpus: lane for lane in self.lanes.values()}
                lead = slots.get(self.policy.worker_slots[0])
                if lead is None:
                    lead = self.spr_lane(self.policy.worker_slots[0], current)
                elif lead.current.total > current.total:
                    lead.current = current
                available = deadline - monotonic()
                # Large inputs amortize index construction with a long lead. A flat
                # small-input lease instead leaves time for a wider confirmation.
                lead_s = min(available, 40 if wide else max(8.0, available * (0.82 if self.deep and not confirm else 0.56)))
                geometry = WIDE_LEASES[0][lead.attempts % 3] if wide else (width, ceiling)
                if not self.lease(pool, lead, *geometry, lead_s, confirmation=confirm, wide=wide):
                    break
                wave_trees = []
                used = {self.profile(lead.current)['identity']}
                for slot, cores in enumerate(self.policy.worker_slots[1:], 1):
                    lane = slots.get(cores)
                    if lane and (lane.current.total > current.total + self.policy.activation_regret
                                 or self.profile(lane.current)['identity'] in used):
                        self.lanes.pop(lane.index, None)
                        lane = None
                    if lane is None:
                        scout = self.diverse_seed(current, used)
                        if scout is None:
                            scout = self.draw(current, self.spr_wave * 3 + slot, min(deadline, monotonic() +
                                              (30 if self.deep else 6)), cores[0])
                        if scout is not None and self.profile(scout)['identity'] not in used:
                            lane = self.spr_lane(cores, scout)
                    if lane is None or deadline - monotonic() < 6:
                        continue
                    used.add(self.profile(lane.current)['identity'])
                    geometry = WIDE_LEASES[slot][lane.attempts % 3] if wide else (min(ceiling, max(16, 2 * width)), ceiling)
                    self.lease(pool, lane, *geometry, min(lead_s, deadline - monotonic()),
                               confirmation=confirm, wide=wide)
                while self.pending:
                    ready = [future for future in self.pending if future.done()]
                    if not ready:
                        self.retry_offer()
                        if self.chart_state in ('pending', 'paused'):
                            self.repair(deadline=deadline)
                        ready, _ = wait(self.pending, timeout=0.25, return_when=FIRST_COMPLETED)
                    for future in sorted(ready, key=lambda f: self.pending[f].lane.index):
                        job, result = self.pending[future], future.result()
                        tree = shared.Tree.checked(result)
                        info = result.get('optimizer', {})
                        # A checked, capped result may still offer an improvement.
                        # Only native complete full passes are plateau evidence.
                        if (tree and result['status'] == 'complete' and tree.total == job.start.total
                                and info.get('full_passes', 0) > 0):
                            mark = {'generation': job.generation, 'TOTAL': tree.total, 'input': job.start.witness,
                                    'effective_radius': info.get('effective_radius', 0), 'seed': job.seed,
                                    'seed_topology': self.profile(job.start)['identity'],
                                    'full_passes': info['full_passes'], 'native_stop': info.get('optimizer_stop'),
                                    'neutral_pulses_completed': info.get('neutral_pulses_completed', 0)}
                            if info.get('converged') == 1 and info.get('optimizer_completed') == 1:
                                flat.append(mark)
                            if mark['neutral_pulses_completed']:
                                drift.append(mark)
                        self.join(future)
                        if finish_record and tree is not None and result['status'] == 'complete':
                            wave_trees.append(tree)
                self.settle(deadline)
                while self.retry_offer():
                    if not self.settle(deadline):
                        break
                if finish_record and not self.deep:
                    self.refine_wave(wave_trees, refined, deadline)
                value = self.owner_status.get('exact_total')
                flat_waves = flat_waves + 1 if value == current.total and self.counts['workers_checked'] > wave_checked else 0
                target_met = target is None or value is not None and value <= target
                reached_handoff = (not reentry and not finish_record and self.final_target is not None
                                   and target is not None and self.chart_state == 'exact' and target_met)
                if self.record_met() or reached_handoff:
                    ceiling_reason = 'final_score_reached' if self.record_met() else 'handoff_score_reached'
                    break
                eligible = [row for row in flat if row['TOTAL'] == value and row['generation'] == self.generation]
                wider = [row for row in eligible if row['effective_radius'] >= ceiling]
                completed_drift = [row for row in drift if row['TOTAL'] == value and row['generation'] == self.generation]
                diverse = len({row['seed_topology'] for row in eligible}) >= 2
                narrower = any(row['effective_radius'] < ceiling for row in eligible)
                if wider and (diverse or narrower or completed_drift) and target_met:
                    ceiling_reason = 'confirmed_spr_plateau'
                    break
                if self.deep and flat_waves >= 2 and target_met and self.counts['workers_checked'] > checked_before:
                    ceiling_reason = 'bounded_flat_spr'
                    break
                anchor = current
                radius = min(ceiling, width * 2)
                if not reentry:
                    self.spr_radius = radius
        if self.counts['workers_checked'] == checked_before and ceiling_reason == 'spr_allowance':
            ceiling_reason = 'spr_without_checked_endpoint'
        return {'reason': ceiling_reason, 'completed_flat_passes': flat, 'completed_drift': drift,
                'requested_radius_ceiling': ceiling, 'checked_seed_diameter': diameter,
                'latest_exact_total': self.owner_status.get('exact_total')}

    def refine_wave(self, trees, seen, deadline):
        # Drift can change which polytomies admit a profitable pure refinement
        # while leaving TOTAL unchanged. Check new endpoints without rerunning
        # the full enrichment menu or borrowing from publication time.
        for tree in trees:
            if self.chart_state != 'exact' or self.record_met():
                break
            if tree.total != self.owner_status['exact_total']:
                continue
            digest = tree.witness['sha256']
            if digest in seen:
                continue
            remaining = deadline - monotonic() - 3
            if remaining < 3:
                break
            seen.add(digest)
            self.producer('pure', tree, 0, {}, 2_000_000, monotonic() + min(4, remaining))

    def spr_lane(self, cores, tree):
        lane = shared.Lane(self.next_lane, cores, tree,
                           {'generation': self.generation, 'source': self.source, **tree.fields()})
        self.next_lane += 1
        self.lanes[lane.index] = lane
        return lane

    def producer(self, kind, current, depth, scope, limit, deadline):
        self.producer_count += 1
        directory = self.output / 'enrichment' / f'{self.producer_count:03d}-{kind}'
        directory.mkdir(parents=True)
        result = directory / 'RECEIPT.json'
        request = directory / 'REQUEST.json'
        args = {'kind': kind, 'binary': str(self.binary), 'source': self.source, **current.fields(),
                'observations': self.observations, 'directory': str(directory / 'work'),
                'cpu': self.policy.worker_slots[0][0], 'deadline': deadline, 'depth': depth,
                'memory_bytes': self.worker_bytes * len(self.policy.worker_slots),
                'work_limit': limit, 'scope': scope,
                'seed': self.policy.seed + self.producer_count, 'context_binary': self.context_binary,
                'result': str(result)}
        worker.write(request, args)
        start = monotonic()
        argv = ['taskset', '-c', str(args['cpu']), sys.executable, '-B',
                '-m', __spec__.name, '--producer-request', str(request)]
        with (directory / 'stdout').open('xb') as stdout, (directory / 'stderr').open('xb') as stderr:
            job = subprocess.Popen(argv, stdout=stdout, stderr=stderr, start_new_session=True)
            try:
                job.wait(timeout=max(0.01, deadline - monotonic() + 1))
                stop = 'completed' if job.returncode == 0 else 'producer_failed'
            except subprocess.TimeoutExpired:
                os.killpg(job.pid, signal.SIGKILL)
                job.wait()
                stop = 'producer_wall_limit'
        receipt = json.loads(result.read_text()) if stop == 'completed' and result.is_file() else {'status': stop}
        elapsed = monotonic() - start
        self.producer_seconds[(kind, depth)] = elapsed
        if kind != 'regional' and type(receipt.get('work')) is int and receipt['work'] > 0:
            self.producer_rate[kind] = receipt['work'] / max(0.1, elapsed)
        event = {'kind': kind, 'depth': depth, 'request': worker.pin(request), 'elapsed_s': elapsed,
                 'result': receipt, 'generation': self.generation, 'input_score': current.score}
        self.enrichment.append(event)
        idx = self.emit('enrichment-job', **event)
        for item in receipt.get('offers', ()):
            if item.get('verified') is not True:
                raise ValueError('enrichment producer reported an unchecked offer')
            candidate = shared.Tree.checked(item)
            worker.validate_pin(candidate.witness)
            prior = self.owner_status['exact_total']
            generation = self.generation
            if candidate.total <= prior + self.policy.retention_regret:
                self.feasible(candidate)
                self.offer(-self.producer_count, candidate, idx)
                if not self.settle(self.search_end):
                    break
                if self.generation != generation and candidate.total == self.owner_status['exact_total']:
                    a, b = self.profile(current), self.profile(candidate)
                    if len(a['partitions'] ^ b['partitions']) >= max(6, len(a['partitions']) // 25):
                        self.diverse_candidate = candidate
        return (receipt.get('status') in ('complete', 'flat', 'verified_strict_offer', 'checked') or
                receipt.get('stop') == 'completed_declared_menu')

    def enrich(self, stage):
        spent = set()
        end = self.search_end
        initial = stage.total
        for _ in range(8):
            if self.record_met():
                return 'final_score_reached'
            generation = self.generation
            start = self.exact_tree(end)
            if start is None:
                return 'chart_not_ready_for_enrichment'
            chart = self.owner_status.get('chart') or {}
            # Measured repair earns headroom in the schedule. Always leave time
            # for a subsequent repair before admitting speculative work.
            debt = min(self.policy.terminal_reserve, max(2.0, self.last_chart_s))
            slack = end - monotonic() - debt
            if slack < 3:
                return 'enrichment_time_limit'
            pressure = (chart.get('controller_current_bytes', 0) + chart.get('scratch_peak_bytes', 0))
            narrow = slack < 30 or pressure * 3 > self.owner_bytes
            jobs = [('pure', 0), ('paid', 0), ('regional', 0), ('paid', 1), ('regional', 1), ('exterior', 1)]
            if not narrow:
                jobs.insert(4, ('paid', 2))
                jobs.insert(5, ('paid', 3))
            else:
                self.emit('enrichment-depth-limited', remaining_s=slack, chart_pressure_bytes=pressure,
                          owner_limit_bytes=self.owner_bytes, deferred_paid_depths=[2, 3])
            if self.regional_reserve and self.final_target is not None:
                jobs.remove(('regional', 0))
                jobs.insert(0, ('regional', 0))
            progress = False
            unresolved = False
            for kind, depth in jobs:
                key = (kind, depth, start.witness['sha256'], generation if kind in ('regional', 'exterior') else None)
                if key in spent:
                    continue
                slack = end - monotonic() - debt
                if slack < 3:
                    return 'enrichment_time_limit'
                pilot = self.producer_seconds.get((kind, max(0, depth - 1)))
                if depth and pilot is not None and pilot * 1.5 > slack:
                    self.emit('enrichment-deferred', kind=kind, depth=depth, estimated_s=pilot * 1.5, remaining_s=slack)
                    unresolved = True
                    continue
                spent.add(key)
                producer = 'paid' if kind == 'exterior' else kind
                rate = self.producer_rate.get(producer, 100_000)
                limit = min(40_000_000, max(75_000, int(slack * rate * 0.6)))
                radius = 150 if depth == 0 else (250 if narrow else 512)
                use_source = not self.deep or slack > 2 * self.last_chart_s + 40 and not narrow
                scope = {'min_leaves': 8, 'max_leaves': radius, 'target_count': 20 if depth == 0 else 64,
                         'basis': 'source' if use_source else 'witness'}
                allowance = min(slack, (65 if self.deep else 40) if depth == 0 else (95 if narrow else 65))
                if kind == 'regional' and depth == 0:
                    if self.regional_reserve and self.final_target is not None:
                        allowance = min(slack, self.regional_reserve)
                        scope.update(scan_seconds=6, small_starts=8, large_starts=5,
                                     full_sweeps=20, inc_phases=12, sample_destinations=40)
                    else:
                        allowance = min(allowance, max(8, slack * 0.6))
                if kind == 'regional' and use_source:
                    scope['pin_witness'] = self.start_phase == 'enrichment'
                deadline = monotonic() + allowance
                seed = start
                if kind == 'exterior':
                    seed = self.draw(start, self.producer_count + 31, deadline, self.policy.worker_slots[0][0])
                    if self.chart_state != 'exact' or self.owner_status.get('exact_total') is None:
                        return 'enrichment_chart_unavailable'
                    if seed is None:
                        self.emit('enrichment-deferred', kind=kind, depth=depth, reason='no_competitive_distinct_draw')
                        continue
                complete = self.producer(producer, seed, depth, scope, limit, deadline)
                unresolved |= not complete
                if self.chart_state != 'exact' or self.owner_status.get('exact_total') is None:
                    return 'enrichment_repair_incomplete'
                if self.record_met():
                    return 'final_score_reached'
                if self.owner_status['exact_total'] < start.total:
                    progress = True
                    break
            recombined = (self.literal_upper is not None and self.owner_status['exact_total'] < self.literal_upper.total)
            if (self.reentry is None and (not progress or recombined)
                    and (self.owner_status['exact_total'] < initial or self.diverse_candidate is not None)
                    and self.search_end - monotonic() > max(18, self.last_chart_s * 2)):
                previous = self.owner_status['exact_total']
                winner = (self.exact_tree(end) if previous < initial else self.diverse_candidate)
                if winner:
                    until = monotonic() + min(35, (end - monotonic()) / 4)
                    lanes, self.lanes = self.lanes, {}
                    try:
                        self.reentry = self.sweep(winner, until, reentry=True)
                    finally:
                        self.lanes = lanes
                    self.emit('spr-reentry', result=self.reentry)
                    if self.chart_state != 'exact':
                        return 'reentry_repair_incomplete'
                    value = self.owner_status.get('exact_total')
                    progress |= value is not None and value < previous
            if not progress:
                return 'enrichment_scope_incomplete' if unresolved else 'declared_enrichment_menu_finished'
        return 'enrichment_generation_limit'

    def meets_handoff_score(self):
        value = self.owner_status.get('exact_total') if self.owner_status else None
        return value is not None and (self.target is None or value <= self.target)

    def search(self, tree):
        if self.plateau_spr_seconds is not None:
            return self.search_plateau()
        shape = self.owner_status['source_shape']
        rich = self.deep and shape['edges'] * 2 > shape['nodes'] * 3
        allowance = self.search_end - monotonic()
        keep = min(allowance / 2, max(22, self.last_chart_s + 14, allowance * (0.36 if rich else 0.25)))
        if self.regional_reserve and self.final_target is not None:
            keep = min(allowance, max(keep, self.regional_reserve + 8))
        if self.record_met() or (self.start_phase == 'enrichment' and self.meets_handoff_score()):
            handoff = {'reason': 'final_score_reached' if self.record_met() else 'checked_enrichment_start',
                       'completed_flat_passes': [], 'completed_drift': []}
        else:
            first = self.search_end - keep
            handoff = self.sweep(tree, first)
            if not self.meets_handoff_score() and self.target is not None and self.owner_available:
                self.settle(self.search_end)
                current = self.exact_tree(self.search_end)
                if current is not None and monotonic() + 6 < self.search_end:
                    self.emit('spr-extension', reason='handoff_score_unmet', phase='spr', target=self.target,
                              from_total=current.total, previous_cutoff=first, new_cutoff=self.search_end,
                              seconds_remaining=self.search_end - monotonic(), completed_waves=self.spr_wave)
                    handoff = self.sweep(current, self.search_end)
                    handoff['used_enrichment_reserve'] = True

        handoff.update(generation=self.generation, source=self.source, target=self.target,
                       source_exact=self.chart_state == 'exact', target_met=self.meets_handoff_score(),
                       latest_exact_total=self.owner_status.get('exact_total'))
        self.handoff = handoff
        self.emit('spr-handoff', **handoff)
        if self.record_met():
            return 'final_score_reached'
        if self.chart_state != 'exact':
            return 'handoff_chart_incomplete'
        if not self.meets_handoff_score():
            return 'handoff_target_unmet'
        stage = self.exact_tree(self.search_end)
        if stage is None:
            return 'handoff_witness_unavailable'
        stop = self.enrich(stage)
        if (self.final_target is None or self.record_met() or not self.owner_available
                or monotonic() + 6 >= self.search_end):
            return stop
        current = self.exact_tree(self.search_end)
        if current is None:
            return stop
        self.emit('spr-extension', reason='final_score_unmet_after_enrichment', phase='spr',
                  target=self.final_target, from_total=current.total, source=self.source,
                  seconds_remaining=self.search_end - monotonic(), completed_waves=self.spr_wave)
        continuation = self.sweep(current, self.search_end, finish_record=True)
        self.emit('spr-continuation', **continuation)
        return continuation['reason'] if self.record_met() else 'spr_after_enrichment_' + continuation['reason']

    def search_plateau(self):
        from .plateau_enrich import run_enrichment
        from .plateau_spr import run_spr

        shape = self.owner_status['source_shape']
        if shape['edges'] != shape['nodes'] - 1:
            return 'plateau_requires_single_tree'
        spr_end = min(self.search_end, self.started + self.plateau_spr_seconds)
        if monotonic() + 6 >= spr_end:
            return 'plateau_spr_window_exhausted_during_startup'
        self.admission_deadline = spr_end
        try:
            handoff = run_spr(self, spr_end)
        finally:
            self.admission_deadline = self.search_end
        if not self.settle(self.search_end):
            return 'handoff_chart_incomplete'
        while self.retry_offer():
            if not self.settle(self.search_end):
                return 'handoff_chart_incomplete'
        handoff.update(generation=self.generation, source=self.source, target=None,
                       source_exact=True, target_met=True,
                       latest_exact_total=self.owner_status['exact_total'])
        self.handoff = handoff
        self.emit('spr-handoff', **handoff)
        if self.counts['workers_checked'] == 0:
            return 'plateau_spr_without_checked_endpoint'
        stop, self.plateau_rounds = run_enrichment(self)
        return stop

    def retain_incumbent(self):
        from .record_basis import verify_incumbent

        row = verify_incumbent(self.incumbent, self.observations, self.output / 'incumbent',
                               deadline=self.search_end, memory_bytes=self.worker_bytes)
        self.incumbent_receipt = row
        event = self.emit('incumbent-verified', result=row)
        if row.get('status') != 'checked' or row.get('verified') is not True:
            return
        candidate = shared.Tree.checked(row)
        self.feasible(candidate)
        self.remember('caller_incumbent', candidate, input_verified=True)
        if self.chart_state == 'exact':
            self.offer(-1, candidate, event)
            self.settle(self.search_end)
            if candidate.witness['sha256'] in self.transferred:
                self.seed_incumbent = candidate

    def run(self, source):
        with (self.output / 'LEDGER.jsonl').open('x') as ledger:
            self.ledger = ledger
            opening = self.owner_call('open', source, deadline=self.deadline)
            self.emit('initial', result=opening, worker_slots=self.policy.worker_slots)
            stop = 'source_unavailable'
            if opening and opening['status'] == 'opened':
                self.deep = opening['source_shape']['nodes'] > 12_000
                ready = self.settle(self.search_end)
                tree = self.exact_tree(self.search_end) if ready else None
                if tree is None:
                    # Preserve a checked feasible TREE even when the initial
                    # chart spends its search window or stops on a hard limit.
                    tree, _ = self.private_draw(0, self.deadline, self.policy.worker_slots[0][0], domain='minimum')
                if tree is not None:
                    self.observations = tree.witness
                    self.feasible(tree, self.source)
                    self.transferred.add(tree.witness['sha256'])
                    self.retain_seed(tree)
                    self.remember('initial', tree, source=self.source)
                    if self.incumbent is not None:
                        self.retain_incumbent()
                        ready = self.chart_state == 'exact'
                    if ready:
                        reserve = max(6, self.materialize_s * 1.8 + 4,
                                      self.initial_chart_s * 0.6 + 8 if self.deep else 0)
                        self.search_end = self.deadline - min(self.policy.terminal_reserve, reserve)
                        self.emit('publication-reserve', reserved_s=self.deadline - self.search_end,
                                  initial_chart_s=self.initial_chart_s, checkpoint_s=self.materialize_s)
                        bound = self.exact_tree(self.search_end)
                        if bound:
                            stop = self.search(bound)
                        else:
                            stop = 'handoff_witness_unavailable'
                    else:
                        stop = 'initial_chart_incomplete'
                else:
                    stop = 'initial_witness_unavailable'
            self.settle(self.deadline)
            if self.chart_state == 'exact':
                self.terminal = self.owner_call('finish', deadline=self.deadline)
                if self.terminal and self.terminal['status'] == 'checked':
                    tree = shared.Tree.checked(self.terminal)
                    self.feasible(tree, self.source, chart=True)
                    self.remember('chart', tree, source=self.source)
            met = self.final_target is None or self.best_checked is not None and self.best_checked.total <= self.final_target
            qualified = self.terminal is not None and self.terminal.get('status') == 'checked' and self.record_met()
            if self.final_target is None:
                qualification = 'unrequested'
            elif qualified:
                qualification = 'exact_record_met'
            elif met:
                qualification = 'checked_record_witness'
            else:
                qualification = 'final_target_unmet'
            plateau = None
            if self.plateau_spr_seconds is not None:
                complete = (stop == 'declared_enrichment_plateau' and self.terminal
                            and self.terminal['status'] == 'checked')
                plateau = {'status': 'qualified' if complete else 'unresolved',
                           'stop': stop, 'rounds': self.plateau_rounds}
            checkpoint = self.output / 'CHECKPOINT.json'
            worker.write(checkpoint, {'input': source, 'source': self.source,
                         'chart_state': self.chart_state, 'best_checked': self.best_checked.fields() if self.best_checked else None,
                         'best_checked_membership_source': self.best_checked_source, 'handoff_target': self.target,
                         'final_target': self.final_target, 'qualification': qualification, 'reason': stop,
                         'spr_waves': self.spr_wave, 'spr_radius': self.spr_radius,
                         'lineages': [lane.evidence() for lane in self.lanes.values()],
                         'last_exact_source': (self.owner_status or {}).get('historical_exact')})
            return self.write_result(handoff=self.handoff, enrichment=self.enrichment, reentry=self.reentry,
                                     optimizer_stop=stop, initial_observations=self.observations,
                                     search_horizon_s=self.search_end - self.started, final_target=self.final_target,
                                     final_target_met=met, qualification=qualification,
                                     incumbent=self.incumbent_receipt, checkpoint=worker.pin(checkpoint),
                                     plateau=plateau)


def run_producer(path):
    args = json.loads(Path(path).read_text())
    native = args['memory_bytes'] * (4 if args['kind'] == 'regional' else 2) // 5
    cap = args['memory_bytes'] - native
    hard = resource.getrlimit(resource.RLIMIT_AS)[1]
    resource.setrlimit(resource.RLIMIT_AS, (cap, hard))
    directory = Path(args['directory'])
    cpu = args['cpu']
    common = {'cpus': (cpu,), 'seconds': max(0.01, args['deadline'] - monotonic() - 0.8),
              'memory_bytes': cap, 'work_limit': args['work_limit']}
    if args['kind'] == 'pure':
        from .adaptive_pure import produce_pure
        result = produce_pure(args['binary'], args['witness'], directory, verify_memory_bytes=native, **common)
    elif args['kind'] == 'paid':
        from .adaptive_pairs import produce_pairs
        result = produce_pairs(args['binary'], args['witness'], args['observations'], directory,
                               deep=args['depth'] > 0, scope=args['depth'], verify_memory_bytes=native, **common)
    else:
        from .adaptive_regions import run_regions
        stage = {key: args[key] for key in ('source', 'witness', 'score')}
        result = run_regions(args['binary'], stage, args['scope'], directory, cpu=cpu,
                             deadline=args['deadline'] - 0.8, memory_bytes=native, seed=args['seed'],
                             context_binary=args['context_binary'])
    worker.write(args['result'], result)
    return 0


def available_cpus():
    chosen = {}
    for cpu in sorted(os.sched_getaffinity(0)):
        try:
            group = Path(f'/sys/devices/system/cpu/cpu{cpu}/topology/thread_siblings_list').read_text().strip()
        except OSError:
            group = str(cpu)
        chosen.setdefault(group, cpu)
    return tuple(chosen.values())[:6]


def available_memory_mib():
    ceilings = [8192]
    try:
        available = next(line for line in Path('/proc/meminfo').read_text().splitlines()
                         if line.startswith('MemAvailable:'))
        ceilings.append(int(available.split()[1]) * 3 // (4 * 1024))
    except (OSError, StopIteration, ValueError):
        pass
    cgroup = Path('/sys/fs/cgroup')
    try:
        maximum = (cgroup / 'memory.max').read_text().strip()
        if maximum != 'max':
            current = int((cgroup / 'memory.current').read_text())
            ceilings.append((int(maximum) - current) * 3 // (4 * worker.MIB))
    except (OSError, ValueError):
        pass
    return min(ceilings)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--binary', type=Path)
    parser.add_argument('--source', type=Path)
    parser.add_argument('--out', type=Path)
    parser.add_argument('--cpus', type=lambda text: tuple(map(int, text.split(','))), default=available_cpus())
    parser.add_argument('--seconds', type=float, default=600)
    parser.add_argument('--memory-mib', type=int, default=available_memory_mib())
    parser.add_argument('--seed', type=int, default=799403361)
    parser.add_argument('--handoff-score', '--target-score', dest='target_score', type=int,
                        help='maximum exact TOTAL at the SPR handoff')
    parser.add_argument('--final-score', type=int, help='maximum verified TOTAL for run qualification')
    parser.add_argument('--incumbent', type=Path, help='verified warm TREE of the same observations and reference')
    parser.add_argument('--start-phase', choices=('spr', 'enrichment'), default='spr')
    parser.add_argument('--regional-reserve', type=float, default=0,
                        help='seconds reserved for the first regional pass toward a final score')
    parser.add_argument('--plateau-spr-seconds', type=float,
                        help='end-to-end SPR cutoff for the single-tree drift and enrichment plateau policy')
    parser.add_argument('--context-binary', type=Path)
    parser.add_argument('--producer-request', type=Path, help=argparse.SUPPRESS)
    args = parser.parse_args(argv)
    if args.producer_request:
        return run_producer(args.producer_request)
    if not all((args.binary, args.source, args.out)):
        parser.error('--binary, --source and --out are required')
    if (not args.cpus or args.memory_mib < 1024 or not math.isfinite(args.seconds) or args.seconds < 20
            or not math.isfinite(args.regional_reserve) or not 0 <= args.regional_reserve < args.seconds
            or any(t is not None and t < 0 for t in (args.target_score, args.final_score))):
        parser.error('need available CPU(s), at least 1024 MiB and 20 seconds, and valid score and regional limits')
    plateau = args.plateau_spr_seconds is not None
    if plateau and (not math.isfinite(args.plateau_spr_seconds)
                    or not 10 <= args.plateau_spr_seconds < args.seconds - 15
                    or len(args.cpus) != 4 or args.target_score is not None or args.final_score is not None
                    or args.incumbent is not None or args.start_phase != 'spr' or args.regional_reserve):
        parser.error('plateau policy needs four CPUs and separate SPR/enrichment windows from one unseeded TREE')
    began = monotonic()
    binary, source = worker.pin(args.binary), worker.pin(args.source)
    output = args.out.resolve()
    output.mkdir(parents=True)
    budget = args.memory_mib * worker.MIB
    host = min(budget // 4, 512 * worker.MIB)
    owner_bytes = (budget - host) * 55 // 100
    remaining = budget - host - owner_bytes
    lanes = min(3, max(1, remaining // (768 * worker.MIB)))
    max_width = 4 if len(args.cpus) >= 5 and source['bytes'] > worker.MIB else 1
    long_reserve = min(args.seconds / 3, 92 if source['bytes'] > worker.MIB else 10)
    policy = Policy(args.cpus, args.cpus[0], seconds=args.seconds, terminal_reserve=long_reserve,
                    max_lanes=lanes, worker_width=max_width, worker_tail=17 if max_width == 4 else 8,
                    seed=args.seed, offers=128, neutral_retained=16 if plateau or args.final_score is not None else 8,
                    retention_regret=4 if plateau or args.final_score is not None else 1,
                    activation_regret=6 if plateau or args.final_score is not None else 1, min_distance=2,
                    repair_events=131072,
                    repair_slices=512, rpc_seconds=min(120, args.seconds))
    memory = remaining // len(policy.worker_slots)
    options = worker.COMMON | worker.CHART | {
        'aggregate-bytes': owner_bytes - 64 * worker.MIB,
        'memory-bytes': min(512 * worker.MIB, owner_bytes // 12),
        'controller-bytes': min(2 * worker.GIB, owner_bytes // 5),
        'merge-bytes': min(2 * worker.GIB, owner_bytes // 5),
        'score-bytes': min(worker.GIB, owner_bytes // 9),
        'working-bytes': min(256 * worker.MIB, owner_bytes // 10),
        'output-bytes': min(512 * worker.MIB, owner_bytes // 10),
        'chart-work': 300_000_000_000,
    }
    context = str(args.context_binary.resolve(strict=True)) if args.context_binary else None
    incumbent = worker.pin(args.incumbent) if args.incumbent else None
    worker.write(output / 'CONFIG.json', {'binary': binary, 'input': source, 'settings': vars(policy),
                 'total_memory_bytes': budget, 'host_memory_bytes': host, 'owner_memory_bytes': owner_bytes,
                 'worker_memory_bytes': memory, 'target_score': args.target_score, 'final_score': args.final_score,
                 'context_binary': context, 'incumbent': incumbent, 'start_phase': args.start_phase,
                 'regional_reserve_s': args.regional_reserve, 'plateau_spr_seconds': args.plateau_spr_seconds})
    original_limit = resource.getrlimit(resource.RLIMIT_AS)
    if original_limit[1] != resource.RLIM_INFINITY and budget > original_limit[1]:
        parser.error('requested memory exceeds the enclosing process address-space limit')
    resource.setrlimit(resource.RLIMIT_AS, (host, original_limit[1]))
    try:
        with MachineSession(worker.validate_pin(binary), output / 'transport', cpus=(policy.owner_cpu,),
                            options=options, timeout=policy.rpc_seconds, memory_bytes=owner_bytes) as session:
            owner = ResidentOwner(session, output / 'owner', timeout=policy.rpc_seconds,
                                  max_snapshot_bytes=max(source['bytes'], min(128 * worker.MIB, owner_bytes // 8)))
            try:
                result = Optimizer(owner, worker.validate_pin(binary), output, policy, worker_bytes=memory,
                                   target=args.target_score, context_binary=context, started=began,
                                   final_target=args.final_score, incumbent=incumbent, start_phase=args.start_phase,
                                   regional_reserve=args.regional_reserve,
                                   plateau_spr_seconds=args.plateau_spr_seconds).run(source)
            finally:
                owner.close()
    finally:
        resource.setrlimit(resource.RLIMIT_AS, original_limit)
    print(result['status'], result['optimizer_stop'], result['best_checked'], flush=True)
    if result['best_checked'] is None:
        return 2
    if plateau:
        return 0 if result['plateau']['status'] == 'qualified' else 3
    return 0 if result['final_target_met'] else 3


if __name__ == '__main__':
    raise SystemExit(main())
