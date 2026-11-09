#!/usr/bin/env python3
"""Root-only new-builder-epoch recovery and genuine eight-locus continuation.

Author never imports or executes this. No old80-start/BANK-checkpoint replay.
"""
import argparse
import collections
import importlib.util
import json
import os
from pathlib import Path
import resource
import sys
import time

sys.dont_write_bytecode = True
BANK_SHA = '494212129d5c453dd358da8c1608f8312e88179fcea5e577f4a407fc22e2ebd8'
PLAN_SHA = '74e4ce5622b3e8661fda204130a551d50a480099129e36e688f60e307243be49'
COMPLETED_RNG = 6053433728574258341

def load_module(name, file):
    spec = importlib.util.spec_from_file_location(name, file)
    module = importlib.util.module_from_spec(spec); spec.loader.exec_module(module)
    return module

def main():
    p = argparse.ArgumentParser(description=__doc__)
    for name in ('adapter', 'recovery-adapter', 'source-gate', 'bank', 'plan', 'failed-measurement',
                 'compile-record', 'link-record', 'recovery-compile-record', 'recovery-link-record', 'output'):
        p.add_argument('--'+name, type=Path, required=True)
    p.add_argument('--originals-commit', required=True)
    p.add_argument('--timeout', type=float, default=5400)
    a = p.parse_args()
    if sys.flags.optimize:
        raise RuntimeError('assertions are scientific admission gates; optimized Python is refused')
    assert a.timeout > 0
    started = time.monotonic()
    here = Path(__file__).resolve().parent
    own = load_module('independent_science367_source', here/'run_science367.py')
    originals = own.committed_originals(a.originals_commit,
        [Path(__file__), here/'recover367.cpp', here/'acquire367.cpp', here/'run_science367.py', here/'manifest.json'])
    # These guards precede every native/scorer subprocess. The actual original
    # Git HEAD and committed source blobs, not a manually copied SHA, are checked.
    assert len(a.originals_commit) == 40 and all(c in '0123456789abcdef' for c in a.originals_commit)
    helper = own.OLD/'originals-Science/run_science366.py'
    assert own.sha(helper) == own.HELPER_SHA
    held = load_module('closed_independent_science366_recovery', helper)
    a.adapter = a.adapter.resolve(); a.recovery_adapter = a.recovery_adapter.resolve()
    a.bank = a.bank.resolve(); a.plan = a.plan.resolve()
    root = a.output.resolve(); root.mkdir(parents=True, exist_ok=False)
    pinned = {}
    def capture(file, expected=None):
        row = held.pin(file)
        if expected is not None: assert row['sha256'] == expected, ('pin differs', str(file))
        assert pinned.setdefault(row['path'], row) == row
        return row
    def unchanged():
        assert all(held.pin(r['path']) == r for r in pinned.values()), 'immutable source/input/evidence changed'
    def measurement(file):
        capture(file); m = own.read(file)
        for name in ('stdout', 'stderr'): assert capture(m[name]['path']) == m[name]
        return own.rows(m['stdout']['path']), m
    gate = own.read(a.source_gate)
    assert gate['original_acquisition_authorized_after_this_utc'] is True
    assert gate['heads']['ogi-phylo'] == own.SOURCE_COMMIT
    for file in (Path(__file__), here/'recover367.cpp', here/'acquire367.cpp', here/'run_science367.py', here/'manifest.json',
                 a.source_gate, a.adapter, a.recovery_adapter, a.compile_record, a.link_record,
                 a.recovery_compile_record, a.recovery_link_record): capture(file)
    capture(helper, own.HELPER_SHA); capture(held.OLD_OBS, own.OBS_SHA)
    checker = own.OLD/'sankoff366'; capture(checker, own.CHECKER_SHA)
    capture(held.MAT, held.MAT_SHA); capture(held.REF, held.REF_SHA)
    assert capture(a.bank, BANK_SHA)['bytes'] == 332911486
    assert capture(a.plan, PLAN_SHA)['bytes'] == 205731
    failed_rows, failed = measurement(a.failed_measurement)
    assert failed['exit_code'] == 1 and not failed['hard_timeout'] and failed['process_group_drained']
    retired = held.one(failed_rows, 'destroyed'); assert retired['result'] == 1 and retired['current_bytes'] == 0
    prior = held.one(failed_rows, 'trajectory'); checkpoint = held.one(failed_rows, 'bank_checkpoint')
    assert prior['published'] and prior['domains_committed'] and prior['seed_verified'] and prior['final_verified']
    assert (prior['loci_published'], prior['moves_scored'], prior['before_sources'], prior['after_sources']) == (8, 322120, 34, 50)
    assert (prior['score'], prior['ua_score'], prior['adoptions_published'], prior['next_rng_state']) == (59886, 2, 0, COMPLETED_RNG)
    assert prior['owned_local_requested'] and not prior['cancelled']
    starts = [r for r in failed_rows if r.get('phase') == 'private_start']
    locals_ = [r for r in failed_rows if r.get('phase') == 'private_local']
    assert len(starts) == 80 and not any(r['start_duplicate'] for r in starts)
    assert sum(r['local_endpoints'] for r in locals_) == 61
    assert sum(r['selected_endpoints'] for r in locals_) == 16
    assert (checkpoint['wire_bytes'], checkpoint['work'], checkpoint['source_scores_reused'],
            checkpoint['source_scores_fresh'], checkpoint['reload_scores_fresh']) == (332911486, 370736427258, 17, 33, 50)
    assert not any(r.get('phase') == 'builder_checkpoint' for r in failed_rows)
    assert not any(r.get('phase') == 'owned_checkpoint_after_domain_retirement' for r in failed_rows)
    assert 'conditional chart archive section cap reached' in Path(failed['stderr']['path']).read_text()
    prior_sets = {tuple(r['members']) for r in failed_rows if r.get('phase') == 'private_members'}
    assert len(prior_sets) == 8
    science2_sets = set(prior_sets)
    # The already executed C334 gates may qualify only byte-identical aliases.
    old_result_file = own.OLD/'science-recovery1/science-recovery-result.json'
    capture(old_result_file, own.OLD_RESULT_SHA); old_result = own.read(old_result_file)
    assert old_result['status'] == 'PASS_AFFECTED_CONTINUATION_AND_WINNING_BOUNDARY_REPLAY'
    assert old_result['exact_PB_BANK_builder_PLAN_and_RNG_replay']
    selftest_file = own.OLD/'science-pilot1/checker-selftest/result.json'
    capture(selftest_file, 'b843629e9fb9bbf9cc81ff643498f44ab0e634080c03a61acd7b2c3006202f91')
    selftest = own.read(selftest_file); assert selftest['status'] == 'PASS' and selftest['actually_executed']
    controls_file = own.OLD/'science-pilot1/controls.json'
    capture(controls_file, '8d69d582f8410e51a10bddc20d5c6521ac33a56f60c69e7339fcc174ad707975')
    controls = own.read(controls_file)
    raw = controls['controls']['input']['measure']['stdout']; assert capture(raw['path']) == raw
    domain = dict(weights={}, site_class={})
    for r in own.rows(raw['path']):
        if r.get('phase') == 'class': domain['weights'][r['id']] = r
        elif r.get('phase') == 'site_class': domain['site_class'][r['site']] = r['class']
    assert len(domain['weights']) == 14966 and set(domain['site_class']) == set(range(1, 29904))
    counts = collections.Counter(domain['site_class'].values())
    assert all(counts[k] == r['weight'] and domain['site_class'][r['site']] == k for k, r in domain['weights'].items())
    verified = []
    def score_ok(score, expected=None):
        assert score['status'] == 'PASS' and score['method'] == 'independent_four_state_sankoff_raw_allele_masks'
        assert (score['leaves'], score['sites'], score['allowed_masks']) == (33039, 29903, 987965217)
        assert sum(score['mask_histogram']) == 987965217 and score['mask_histogram'][0] == 0
        if expected is not None: assert (score['total'], score['ua']) == expected
    for old in old_result['retained_and_fresh_payloads']:
        assert capture(old['path']) == {k:old[k] for k in ('path', 'bytes', 'sha256')}
        if 'prior_label' in old: label = Path(old['prior_label'])
        else:
            label = Path(old['measure']['stdout']['path'])
            assert label.name.endswith('-independent-fourstate.stdout')
            label = label.with_name(label.name.removesuffix('-independent-fourstate.stdout'))
        observed, om = measurement(Path(str(label)+'-original-observations.measurement.json'))
        scored, sm = measurement(Path(str(label)+'-independent-fourstate.measurement.json'))
        reloaded, rm = measurement(Path(str(label)+'-fresh-reload.measurement.json'))
        assert all(m['exit_code'] == 0 and not m['hard_timeout'] and m['process_group_drained'] for m in (om, sm, rm))
        assert om['argv'][1:] == ['-I', '-B', str(held.OLD_OBS), str(held.MAT), str(held.REF), old['path']]
        assert sm['argv'] == [str(checker), old['path'], str(label)+'.sites.tsv']
        assert rm['argv'][1:] == ['reload', old['path']]
        assert len(observed) == len(scored) == 1 and observed[0]['status'] == 'PASS'
        observed = observed[0]['outputs']; assert len(observed) == 1 and observed[0]['path'] == old['path']
        assert observed[0]['exact_sparse_rows_equal']
        assert (observed[0]['leaves'], observed[0]['reference_sites'], observed[0]['implied_leaf_site_masks']) == (33039, 29903, 987965217)
        score_ok(scored[0]); assert scored[0] == old['score']
        held.destroyed(reloaded); actual = held.one(reloaded, 'fresh_reload')
        assert actual['completed'] and (actual['total'], actual['ua']) == (scored[0]['total'], scored[0]['ua'])
        capture(str(label)+'.sites.tsv'); capture(str(label)+'.weighted.tsv')
        verified.append(dict(**held.pin(old['path']), score=scored[0], aliases=list(old['aliases']),
            qualification='retained exact pinned C334 original-mask/fourstate/old-source-reload evidence', old_record=old))
    source_frames = root/'retained50-frames'; source_frames.mkdir()
    roster = held.frames(a.bank, source_frames)
    assert len(roster['payloads']) == 50 and roster['header'][4] == 64 and roster['header'][7] == own.SAVED_WORK
    c334_sets = set()
    for file, expected in ((own.OLD/'science-pilot1/group-00/qualified-boundary.json', '9ebdc7f013a4b0b2b137d51dc0a2ef69a29d1e83a293946b65a78a006ef0a9d8'),
                           (own.OLD/'science-recovery1/group-01-retry/qualified-boundary.json', '67ac0b541a5f9a100dbf1f81c86c8389bfa5b97496f37994b45be2c36adcd6ca')):
        capture(file, expected); c334_sets.update(tuple(m) for m in own.read(file)['exact_member_sets'])
    assert len(c334_sets) == 16
    prior_sets.update(c334_sets)
    original_audit = held.audit_observation_helper_domain(held.MAT, usher=True)
    def reload_current(payload, directory, label, expected):
        events, m = held.run(directory, label, [a.adapter, 'reload', payload], 1200)
        held.destroyed(events); r = held.one(events, 'fresh_reload')
        assert held.one(events, 'adapter_contract')['app'] == 367
        assert r['completed'] and (r['leaves'], r['sites'], r['classes']) == (33039, 29903, 14966)
        assert (r['total'], r['ua']) == expected
        return m
    def qualify(payload, directory, label, expected=None):
        payload = Path(payload); unchanged(); before = capture(payload)
        alias = next((r for r in verified if held.same_bytes(payload, r['path'])), None)
        if alias is not None:
            score_ok(alias['score'], expected); alias['aliases'].append(str(payload)); return alias
        audit = held.audit_observation_helper_domain(payload)
        obs, om = held.run(directory, label+'-original-observations',
            [sys.executable, '-I', '-B', held.OLD_OBS, held.MAT, held.REF, payload], 1200)
        assert len(obs) == 1 and obs[0]['status'] == 'PASS'; out = obs[0]['outputs']
        assert len(out) == 1 and out[0]['path'] == str(payload) and out[0]['exact_sparse_rows_equal']
        assert (out[0]['leaves'], out[0]['reference_sites'], out[0]['implied_leaf_site_masks']) == (33039, 29903, 987965217)
        vector = directory/(label+'.sites.tsv')
        scored, sm = held.run(directory, label+'-independent-fourstate', [checker, payload, vector], 1800)
        assert len(scored) == 1; score = scored[0]; score_ok(score, expected)
        mapped = held.vectors(vector, domain, directory/(label+'.weighted.tsv'))
        assert (mapped['total'], mapped['ua']) == (score['total'], score['ua'])
        rm = reload_current(payload, directory, label+'-fresh-reload', (score['total'], score['ua']))
        assert held.pin(payload) == before
        row = dict(**before, score=score, aliases=[str(payload)], mapped=mapped, vector=capture(vector),
            weighted=capture(directory/(label+'.weighted.tsv')), observations=om, fourstate=sm, current_reload=rm,
            qualification='fresh original-MAT equality, actually executed four-state Sankoff and current-source owned reload/retirement',
            observation_helper_preconditions=dict(original=original_audit, candidate=audit))
        verified.append(row); unchanged(); return row
    held.write(root/'input-pins.json', dict(originals=originals, source_gate=gate, inputs=list(pinned.values()),
        failed_attempt=failed, completed_transaction=prior, completed_BANK_checkpoint=checkpoint,
        actual_starts=80, actual_moves=322120, local_endpoints=61, selected_witnesses=16,
        completed_start_records=starts, completed_local_records=locals_,
        completed_exact_member_sets=[list(m) for m in sorted(science2_sets)],
        completed_fresh_vs_C334_16=sum(m not in c334_sets for m in science2_sets),
        completed_repeated_vs_C334_16=sum(m in c334_sets for m in science2_sets),
        actual_prior_exact_member_union=len(prior_sets),
        old_search_and_BANK_checkpoint_not_repeated=True, new_builder_epoch=True))
    rebuilt = root/'reconstructed50'; rebuilt.mkdir()
    for name, source in (('final.bank', a.bank), ('final.plan', a.plan)): os.link(source, rebuilt/name)
    cold_command = [a.recovery_adapter, 'cold', a.bank, a.plan, rebuilt, COMPLETED_RNG]
    unchanged(); cold, cold_m = held.run(rebuilt, 'cold-rebuild', cold_command, a.timeout); held.destroyed(cold)
    cold_domain = held.one(cold, 'reconstructed_domain'); cold_boundary = held.one(cold, 'recovery_boundary')
    assert cold_domain['sources'] == 50 and cold_domain['builder_donors'] == 49 and not cold_domain['bank_cursor_available']
    assert cold_boundary['external_completed_rng'] == COMPLETED_RNG and cold_boundary['new_builder_construction_epoch']
    assert not cold_boundary['old_builder_lineage_restored'] and not cold_boundary['search_executed'] and not cold_boundary['BANK_checkpoint_executed']
    saved = held.one(cold, 'recovery_builder_checkpoint')
    assert saved['completed'] and saved['published'] and saved['max_record_bytes'] == saved['max_bytes'] == 1 << 30
    assert held.same_bytes(rebuilt/'final.pb', roster['payloads'][0])
    for file in ('final.bank', 'final.plan', 'final.builder', 'final.pb'): capture(rebuilt/file)
    matched = root/'reconstruction-byte-replay'; matched.mkdir()
    for name in ('final.bank', 'final.plan'): os.link(rebuilt/name, matched/name)
    match_command = [a.recovery_adapter, 'match', rebuilt/'final.bank', rebuilt/'final.builder', rebuilt/'final.plan', matched, COMPLETED_RNG]
    unchanged(); match, match_m = held.run(matched, 'matched-restore', match_command, a.timeout); held.destroyed(match)
    restored = held.one(match, 'builder_restore')
    assert restored['integrity_checked'] and restored['snapshot_matched'] and restored['restored']
    match_domain = held.one(match, 'reconstructed_domain')
    for key in cold_domain:
        if key not in ('domain_current_bytes', 'domain_peak_bytes'): assert cold_domain[key] == match_domain[key], key
    assert [r for r in cold if r.get('phase') == 'reconstructed_port'] == [r for r in match if r.get('phase') == 'reconstructed_port']
    for name in ('final.bank', 'final.plan', 'final.builder', 'final.pb'): assert held.same_bytes(rebuilt/name, matched/name), ('new-boundary byte mismatch', name)
    qualify(rebuilt/'final.pb', rebuilt, 'final', (59886, 2))
    carrier_reload = reload_current(rebuilt/'final.pb', rebuilt, 'carrier-current-reload', (59886, 2))
    for i, payload in enumerate(roster['payloads']): qualify(payload, source_frames, f'source-{i}')
    recovery = dict(new_construction_epoch=True, old_builder_lineage_restored=False, external_completed_rng=COMPLETED_RNG,
        domain=cold_domain, cold_measurement=cold_m, matched_restore_measurement=match_m, carrier_current_reload=carrier_reload,
        exact_new_boundary_PB_BANK_builder_PLAN_replay=True, roster=roster,
        actual_previous80_starts_and322120_moves_retained=True, previous_BANK_checkpoint_not_repeated=True)
    held.write(rebuilt/'qualified-boundary.json', recovery)
    continued = root/'continuation8'; continued.mkdir()
    command = [a.adapter, 'resume', rebuilt/'final.bank', rebuilt/'final.builder', rebuilt/'final.plan',
        continued, COMPLETED_RNG, 8, own.SAVED_WORK, own.TRIALS]
    held.write(continued/'input-boundary.json', dict(command=list(map(str, command)),
        files=[capture(rebuilt/name) for name in ('final.bank', 'final.builder', 'final.plan')], new_builder_epoch=True))
    unchanged(); events, measured = held.run(continued, 'acquire', command, a.timeout); held.destroyed(events)
    r = held.one(events, 'trajectory'); boundary = held.one(events, 'published_boundary')
    assert r['published'] and r['domains_committed'] and r['seed_verified'] and r['final_verified'] and not r['cancelled']
    assert r['owned_local_requested'] and r['initial_rng_state'] == COMPLETED_RNG and r['before_sources'] == 50 and r['after_sources'] <= 64
    configured = held.one(events, 'actual_workspace_options')
    assert configured['working_bytes'] == 4 << 30 and configured['aggregate_bytes'] == 48 << 30
    assert configured['output_bytes'] == configured['seed_bytes'] == configured['merge_bytes'] == 512 << 20
    assert configured['controller_bytes'] == configured['score_bytes'] == 1 << 30
    assert (r['min'], r['max'], r['starts'], r['sweeps'], r['perturbations']) == (13, 100, 10, 3, 1)
    assert (r['temporary_capacity'], r['retain_per_locus'], r['max_keys'], r['max_moves'], r['max_trials']) == (16, 2, 128, 39601, own.TRIALS)
    assert r['max_work'] <= own.SAVED_WORK and r['work'] <= r['max_work'] and r['score'] <= 59886
    assert r['work'] == sum(r[k] for k in ('seed_work', 'index_work', 'selector_work', 'locus_work', 'final_work', 'publication_work'))
    assert boundary['next_rng'] == r['next_rng_state'] and not boundary['observer_failed']
    assert r['loci_published'] <= r['loci_committed'] <= r['loci_attempted'] <= 8
    member_events = {x['locus']:x for x in events if x.get('phase') == 'private_members'}
    local_events = {x['locus']:x for x in events if x.get('phase') == 'private_local'}
    exact = []
    for locus in [x for x in events if x.get('phase') == 'locus' and x['committed'] and x['ordinal'] < r['loci_published']]:
        i = locus['ordinal']; members = tuple(member_events[i]['members']); local = local_events[i]
        assert members == tuple(sorted(set(members))) and len(members) == locus['leaves'] == member_events[i]['count']
        assert 13 <= len(members) <= 100 and locus['whole_locus'] and locus['slot'] == held.NONE
        assert local['owned_local_endpoints'] and local['active_classes']+local['invariant_classes'] == 14966
        actual = [x for x in events if x.get('phase') == 'private_start' and x['locus'] == i]
        assert len(actual) == locus['starts_attempted'] and sum(bool(x['start_duplicate']) for x in actual) == locus['start_duplicates']
        assert all(x['ordinal'] == 0 or x['perturbations'] >= 1 or x['no_eligible'] for x in actual if x['completed'] and not x['start_duplicate'])
        assert all((x['objective_status_name'] == 'whole_verified') == bool(x['verified']) for x in actual)
        exact.append(members)
    assert len(exact) == r['loci_published'] == len(set(exact))
    final_roster = held.frames(continued/'final.bank', continued)
    assert len(final_roster['payloads']) == r['after_sources'] and final_roster['header'][4] == 64 and final_roster['header'][7] <= own.SAVED_WORK
    assert all(any(held.same_bytes(old, new) for new in final_roster['payloads']) for old in roster['payloads']), 'retained50 source payload was discarded'
    assert held.same_bytes(continued/'final.pb', final_roster['payloads'][0])
    cp = held.one(events, 'bank_checkpoint'); archive = held.one(events, 'builder_checkpoint')
    assert cp['source_scores_reused']+cp['source_scores_fresh'] == cp['reload_scores_fresh'] == r['after_sources']
    assert archive['max_record_bytes'] == archive['max_bytes'] == 1 << 30
    qualify(continued/'final.pb', continued, 'final', (r['score'], r['ua_score']))
    for i, payload in enumerate(final_roster['payloads']): qualify(payload, continued, f'source-{i}')
    for name in ('final.bank', 'final.builder', 'final.plan', 'final.pb'): capture(continued/name)
    continuation = dict(trajectory=r, measurement=measured, command=list(map(str, command)), roster=final_roster,
        exact_member_sets=[list(m) for m in exact], fresh_vs_prior_exact_sets=sum(m not in prior_sets for m in exact),
        repeated_prior_exact_sets=sum(m in prior_sets for m in exact), prior_exact_set_count=len(prior_sets),
        all50_source_payloads_retained=True,
        actual_start_records=[x for x in events if x.get('phase') == 'private_start'],
        actual_local_records=list(local_events.values()), bank_checkpoint=cp, builder_checkpoint=archive,
        resource_records=[x for x in events if x.get('phase') in ('budget', 'owned_budget', 'actual_workspace_options')],
        stops='source/WORK/trial/byte prefixes remain incomplete; no global plateau claim')
    held.write(continued/'qualified-boundary.json', continuation)
    replay = root/'last-accepted-boundary-replay'; replay.mkdir()
    replay_command = list(command); replay_command[5] = replay
    unchanged(); replay_events, replay_m = held.run(replay, 'replay', replay_command, a.timeout); held.destroyed(replay_events)
    rr = held.one(replay_events, 'trajectory')
    assert rr['published'] and rr['domains_committed'] and rr['seed_verified'] and rr['final_verified'] and not rr['cancelled']
    for key in ('score', 'ua_score', 'initial_rng_state', 'next_rng_state', 'max_work', 'max_trials', 'max_moves', 'max_keys', 'endpoint_storage'):
        assert rr[key] == r[key], ('last accepted replay differs', key)
    for name in ('final.pb', 'final.bank', 'final.builder', 'final.plan'): assert held.same_bytes(continued/name, replay/name), ('last accepted bytes differ', name)
    qualify(replay/'final.pb', replay, 'replayed-final', (rr['score'], rr['ua_score']))
    unchanged()
    held.write(root/'science-recovery-result.json', dict(status='PASS_NEW_BUILDER_EPOCH_FRESH_PAYLOAD_GATES_AND_MATCHED_CONTINUATION_REPLAY',
        originals=originals, source_gate=gate, preserved_failed_attempt=failed, previous_completed_transaction=prior,
        previous_completed_BANK_checkpoint=checkpoint, recovery=recovery, continuation=continuation,
        verified_payloads=verified, replay_measurement=replay_m, exact_last_accepted_PB_BANK_builder_PLAN_and_RNG=True,
        best_total=r['score'], ua=r['ua_score'], target_59699_attained=r['score'] <= 59699, gap=max(0, r['score']-59699),
        original80_start_search_or46minute_BANK_checkpoint_repeated=False, construction_replay_is_fresh_coverage=False,
        elapsed_recovery_verification_continuation_replay_seconds=time.monotonic()-started,
        host_peak_rss_kib=resource.getrusage(resource.RUSAGE_SELF).ru_maxrss,
        host_user_seconds=resource.getrusage(resource.RUSAGE_SELF).ru_utime,
        host_system_seconds=resource.getrusage(resource.RUSAGE_SELF).ru_stime,
        host_cost_scope='host only; native/scorer wall/CPU/RSS remain separate wait4 child records',
        history='all50 retained sources preserved; NEW cold-builder lineage only; no lost cache/DFS/discarded endpoint-history restoration',
        new_source_domain='actual final source64-bounded BANK; no discarded-history union', completion_credit=False))

if __name__ == '__main__':
    main()
