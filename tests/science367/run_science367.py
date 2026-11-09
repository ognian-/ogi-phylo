#!/usr/bin/env python3
"""Root-only compact STARTMAT continuation; author never imports or runs it.

Reuse only the SHA-pinned closed independent C334 host utilities. Controls,
calibration and qualified byte aliases are retained evidence, never fresh work.
"""
import argparse
import collections
import hashlib
import importlib.util
import json
from pathlib import Path
import subprocess
import sys
import time

sys.dont_write_bytecode = True
OLD = Path('/home/ogi-agent/github/ogi-phylo-results/campaign334-larch366.tx3pdmj5')
HELPER_SHA = '3bf0644308ca76827644e14a21793a4fc7c1f5b94419deb0313122dfd8c4e841'
OBS_SHA = '1a25bb62a98dc600443be2c185c3b3c015fb0e1651485f38d38b6dd357f57517'
CHECKER_SHA = '52ac5442ac7a92038893fb6f52b38aab2548fec93f86f142772203b714b5a7b3'
OLD_RESULT_SHA = 'a907bfc622a069ee19ad99cf5fa6f1406fe638f950815a529036dbc9cdb56fe2'
PAIR_SHA = dict(
    pb='f87f49a9ab09f8d34c6d1d7fa62b7167713baac5b2886a61a8c5f8a52f110b8a',
    bank='00f553552b57d9bd03eec426666b9596ea32cad889f101e779fa32d6fa6f5fc0',
    builder='45bf53874db74060888a4b396a6b82ddf2d082c3109af393a3ced5b9a46607b1',
    plan='74e4ce5622b3e8661fda204130a551d50a480099129e36e688f60e307243be49')
SEED = 16333451868195960341
SOURCE_COMMIT = 'fa6ea84b67b73aa26574a8ffa25bac4fef035817'
SAVED_WORK = 600000000000
TRIALS = 12672320

def read(file):
    return json.loads(Path(file).read_text())

def rows(file):
    text = Path(file).read_text()
    try:
        return [json.loads(text)]
    except json.JSONDecodeError:
        return [json.loads(line) for line in text.splitlines() if line.startswith('{')]

def sha(file):
    h = hashlib.sha256()
    with Path(file).open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            h.update(block)
    return h.hexdigest()

def committed_originals(expected, selected):
    """Root runtime: exact installed original blobs at actual Git HEAD only."""
    directory = Path(__file__).resolve().parent
    repo = Path(subprocess.check_output(['git', '-C', str(directory), 'rev-parse', '--show-toplevel'], text=True).strip()).resolve()
    actual = subprocess.check_output(['git', '-C', str(repo), 'rev-parse', 'HEAD'], text=True).strip()
    assert actual == expected, 'originals-commit differs from actual installed source HEAD'
    for file in selected:
        file = Path(file).resolve(); relative = file.relative_to(repo).as_posix()
        committed = subprocess.check_output(['git', '-C', str(repo), 'cat-file', 'blob', actual+':'+relative])
        assert committed == file.read_bytes(), ('uncommitted or mismatched installed original', relative)
    return dict(repository=str(repo), commit=actual, files=[str(Path(f).resolve()) for f in selected])

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--adapter', type=Path, required=True)
    p.add_argument('--source-gate', type=Path, required=True)
    p.add_argument('--compile-record', type=Path, required=True)
    p.add_argument('--link-record', type=Path, required=True)
    p.add_argument('--originals-commit', required=True)
    p.add_argument('--output', type=Path, required=True)
    p.add_argument('--seconds', type=float, default=14400)
    p.add_argument('--group-timeout', type=float, default=5400)
    p.add_argument('--max-groups', type=int, default=2)
    p.add_argument('--experiment-work', type=int, default=1200000000000)
    p.add_argument('--group-work', type=int, default=SAVED_WORK)
    args = p.parse_args()
    if sys.flags.optimize:
        raise RuntimeError('assertions are scientific admission gates; optimized Python is refused')
    assert len(args.originals_commit) == 40 and all(c in '0123456789abcdef' for c in args.originals_commit)
    assert 0 < args.max_groups <= 2 and args.seconds > 0 and args.group_timeout > 0
    assert 0 < args.group_work <= SAVED_WORK and args.experiment_work > 0
    committed_originals(args.originals_commit, [Path(__file__), Path(__file__).with_name('acquire367.cpp'), Path(__file__).with_name('manifest.json')])
    # Hash BEFORE the only runtime import. No closed main routine is invoked.
    helper = OLD/'originals-Science/run_science366.py'
    assert sha(helper) == HELPER_SHA
    spec = importlib.util.spec_from_file_location('closed_independent_science366', helper)
    held = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(held)
    root = args.output.resolve(); root.mkdir(parents=True, exist_ok=False)
    args.adapter = args.adapter.resolve()
    pinned = {}
    def capture(file, expected=None):
        item = held.pin(file)
        if expected is not None:
            assert item['sha256'] == expected, ('pin mismatch', str(file))
        assert pinned.setdefault(item['path'], item) == item
        return item
    def unchanged():
        assert all(held.pin(item['path']) == item for item in pinned.values()), 'pinned input/evidence changed'
    def old_measure(directory, label):
        file = directory/(label+'.measurement.json'); capture(file)
        value = read(file)
        assert value['exit_code'] == 0 and not value['hard_timeout'] and value['process_group_drained']
        for stream in ('stdout', 'stderr'):
            assert capture(value[stream]['path']) == value[stream]
        return rows(value['stdout']['path']), value
    gate = read(args.source_gate)
    assert gate['original_acquisition_authorized_after_this_utc'] is True
    assert gate['heads']['ogi-phylo'] == SOURCE_COMMIT
    capture(args.source_gate); capture(args.compile_record); capture(args.link_record)
    capture(args.adapter); capture(__file__); capture(Path(__file__).with_name('acquire367.cpp'))
    capture(helper, HELPER_SHA); capture(held.OLD_OBS, OBS_SHA)
    checker = OLD/'sankoff366'; capture(checker, CHECKER_SHA)
    capture(OLD/'originals-Science/sankoff366.cpp', '90339b5de896dede1c5d25584c102116d609f6d10a3ad3fb3d98a7121c1d84d2')
    capture(held.MAT, held.MAT_SHA); capture(held.REF, held.REF_SHA)
    previous_dir = OLD/'science-recovery1/group-01-retry'
    previous = read(previous_dir/'qualified-boundary.json')
    capture(previous_dir/'qualified-boundary.json', '67ac0b541a5f9a100dbf1f81c86c8389bfa5b97496f37994b45be2c36adcd6ca')
    old_result_file = OLD/'science-recovery1/science-recovery-result.json'
    capture(old_result_file, OLD_RESULT_SHA); old_result = read(old_result_file)
    assert old_result['status'] == 'PASS_AFFECTED_CONTINUATION_AND_WINNING_BOUNDARY_REPLAY'
    assert old_result['exact_PB_BANK_builder_PLAN_and_RNG_replay']
    prior = previous['trajectory']
    assert prior['after_sources'] == 34 and (prior['score'], prior['ua_score']) == (59886, 2)
    assert prior['max_work'] == SAVED_WORK and prior['next_rng_state'] == SEED
    for suffix, expected in PAIR_SHA.items():
        capture(previous_dir/('final.'+suffix), expected)
    controls_file = OLD/'science-pilot1/controls.json'
    capture(controls_file, '8d69d582f8410e51a10bddc20d5c6521ac33a56f60c69e7339fcc174ad707975')
    controls = read(controls_file)
    assert (controls['controls']['lexical']['score'], controls['controls']['lexical']['ua']) == (59918, 2)
    assert (controls['controls']['input']['score'], controls['controls']['input']['ua']) == (59887, 2)
    # Retain the already executed independent checker self-test, never rerun it.
    selftest_file = OLD/'science-pilot1/checker-selftest/result.json'
    capture(selftest_file, 'b843629e9fb9bbf9cc81ff643498f44ab0e634080c03a61acd7b2c3006202f91')
    selftest = read(selftest_file)
    assert selftest['status'] == 'PASS' and selftest['actually_executed']
    # Calibration is explicitly a held sample on the old carrier. The node-pair
    # bound remains safe for any <=100-leaf binary locus after perturbation.
    capture(OLD/'science-pilot1/calibration.measurement.json', '6aed8325d0635f2abe52de4799b99017c486a36f7e583571e71da8cfa8403631')
    calibration_rows, calibration_measure = old_measure(OLD/'science-pilot1', 'calibration')
    calibration = held.one(calibration_rows, 'calibration')
    assert calibration['safe_pair_upper_bound'] == 199*199
    assert calibration['conservative_trial_allowance'] == TRIALS == 8*10*4*199*199
    assert calibration['maximum_actual_initial_eligible_moves'] == 32286
    first_prior_file = OLD/'science-pilot1/group-00/qualified-boundary.json'
    capture(first_prior_file, '9ebdc7f013a4b0b2b137d51dc0a2ef69a29d1e83a293946b65a78a006ef0a9d8')
    prior_sets = {tuple(m) for m in read(first_prior_file)['exact_member_sets']}
    prior_sets.update(tuple(m) for m in previous['exact_member_sets'])
    assert len(prior_sets) == 16
    # Reuse exact logical names/class mapping; it is metadata, not the oracle.
    raw_log = controls['controls']['input']['measure']['stdout']
    assert capture(raw_log['path']) == raw_log
    domain = dict(weights={}, site_class={}); names = []
    for item in rows(raw_log['path']):
        if item.get('phase') == 'class': domain['weights'][item['id']] = item
        elif item.get('phase') == 'site_class': domain['site_class'][item['site']] = item['class']
        elif item.get('phase') == 'logical_name': names.append((item['rank'], item['hex']))
    names.sort(); assert [r for r, _ in names] == list(range(33039))
    assert [n for _, n in names] == sorted(set(n for _, n in names))
    assert len(domain['weights']) == 14966 and set(domain['site_class']) == set(range(1, 29904))
    counts = collections.Counter(domain['site_class'].values())
    assert all(counts[k] == row['weight'] and domain['site_class'][row['site']] == k for k, row in domain['weights'].items())
    verified = []
    def check_score(score, expected=None):
        assert score['status'] == 'PASS' and score['method'] == 'independent_four_state_sankoff_raw_allele_masks'
        assert (score['leaves'], score['sites'], score['allowed_masks']) == (33039, 29903, 987965217)
        assert sum(score['mask_histogram']) == 987965217 and score['mask_histogram'][0] == 0
        if expected is not None: assert (score['total'], score['ua']) == expected
    def adopt(record):
        payload = Path(record['path'])
        assert capture(payload) == {k: record[k] for k in ('path', 'bytes', 'sha256')}
        if 'prior_label' in record:
            label = Path(record['prior_label'])
        else:
            label = Path(record['measure']['stdout']['path'])
            assert label.name.endswith('-independent-fourstate.stdout')
            label = label.with_name(label.name.removesuffix('-independent-fourstate.stdout'))
        obs, om = old_measure(label.parent, label.name+'-original-observations')
        scores, sm = old_measure(label.parent, label.name+'-independent-fourstate')
        reloaded, rm = old_measure(label.parent, label.name+'-fresh-reload')
        assert om['argv'][1:] == ['-I', '-B', str(held.OLD_OBS), str(held.MAT), str(held.REF), str(payload)]
        assert sm['argv'] == [str(checker), str(payload), str(label)+'.sites.tsv']
        assert rm['argv'][1:] == ['reload', str(payload)]
        assert len(obs) == len(scores) == 1 and obs[0]['status'] == 'PASS'
        actual = obs[0]['outputs']; assert len(actual) == 1 and actual[0]['path'] == str(payload)
        assert actual[0]['exact_sparse_rows_equal']
        assert (actual[0]['leaves'], actual[0]['reference_sites'], actual[0]['implied_leaf_site_masks']) == (33039, 29903, 987965217)
        assert scores[0] == record['score']; check_score(scores[0])
        held.destroyed(reloaded); fresh = held.one(reloaded, 'fresh_reload')
        assert fresh['completed'] and (fresh['total'], fresh['ua']) == (scores[0]['total'], scores[0]['ua'])
        capture(str(label)+'.sites.tsv'); capture(str(label)+'.weighted.tsv')
        row = dict(**held.pin(payload), score=scores[0], aliases=list(record['aliases']),
            qualification='retained pinned C334 actually executed original-mask/fourstate/old-source-reload evidence',
            retained_native_reload_epoch='C334; explicitly not current-source new verification', old_record=record)
        verified.append(row)
    for record in old_result['retained_and_fresh_payloads']: adopt(record)
    inherited = root/'inherited-bank-frames'; inherited.mkdir()
    roster = held.frames(previous_dir/'final.bank', inherited)
    assert len(roster['payloads']) == 34 and roster['header'][2:5] == (34, 33, 64)
    assert roster['header'][7] == SAVED_WORK
    assert held.same_bytes(previous_dir/'final.pb', roster['payloads'][0])
    for payload in roster['payloads']:
        alias = next((r for r in verified if held.same_bytes(payload, r['path'])), None)
        assert alias is not None, 'unqualified inherited source'
        alias['aliases'].append(str(payload))
    held.write(root/'inherited-evidence.json', dict(pins=list(pinned.values()), controls=controls,
        prior_boundary=previous, prior_exact_member_sets=[list(m) for m in sorted(prior_sets)],
        calibration=calibration, calibration_measurement=calibration_measure,
        payloads=verified, inherited_roster=roster, originals_commit=args.originals_commit,
        no_repeated_controls_calibration_or_old_search=True))
    original_audit = held.audit_observation_helper_domain(held.MAT, usher=True)
    def qualify(payload, directory, label, expected=None):
        unchanged(); payload_pin = capture(payload)
        alias = next((r for r in verified if held.same_bytes(payload, r['path'])), None)
        if alias is not None:
            check_score(alias['score'], expected); alias['aliases'].append(str(payload))
            return alias
        candidate_audit = held.audit_observation_helper_domain(payload)
        observed, om = held.run(directory, label+'-original-observations',
            [sys.executable, '-I', '-B', held.OLD_OBS, held.MAT, held.REF, payload], 1200)
        assert len(observed) == 1 and observed[0]['status'] == 'PASS'
        output = observed[0]['outputs']; assert len(output) == 1 and output[0]['path'] == str(payload)
        assert output[0]['exact_sparse_rows_equal']
        assert (output[0]['leaves'], output[0]['reference_sites'], output[0]['implied_leaf_site_masks']) == (33039, 29903, 987965217)
        vector = directory/(label+'.sites.tsv')
        scored, sm = held.run(directory, label+'-independent-fourstate', [checker, payload, vector], 1800)
        assert len(scored) == 1; score = scored[0]; check_score(score, expected)
        mapped = held.vectors(vector, domain, directory/(label+'.weighted.tsv'))
        assert (mapped['total'], mapped['ua']) == (score['total'], score['ua'])
        reloaded, rm = held.run(directory, label+'-fresh-reload', [args.adapter, 'reload', payload], 1200)
        held.destroyed(reloaded); fresh = held.one(reloaded, 'fresh_reload')
        assert held.one(reloaded, 'adapter_contract')['app'] == 367
        assert fresh['completed'] and (fresh['leaves'], fresh['sites'], fresh['classes']) == (33039, 29903, 14966)
        assert (fresh['total'], fresh['ua']) == (score['total'], score['ua'])
        assert held.pin(payload) == payload_pin
        row = dict(**payload_pin, score=score, aliases=[str(payload)], vector=capture(vector),
            weighted_vector=capture(directory/(label+'.weighted.tsv')), mapped=mapped,
            original_observation_measurement=om, fourstate_measurement=sm, current_source_reload_measurement=rm,
            qualification='fresh original-MAT equality, actually executed four-state Sankoff and current-source owned reload/retirement',
            observation_helper_preconditions=dict(original=original_audit, candidate=candidate_audit))
        verified.append(row); unchanged(); return row
    groups = []; cumulative_work = 0; search_seconds = 0.0; seen = set(prior_sets)
    seed = SEED; base = previous_dir; before_sources = 34; previous_total = 59886
    started = time.monotonic(); stop = 'configured_group_limit'
    for ordinal in range(args.max_groups):
        if ordinal and search_seconds >= args.seconds: stop = 'wall_admission'; break
        if before_sources+3 > 64: stop = 'source64_admission'; break
        work = min(args.group_work, args.experiment_work-cumulative_work, SAVED_WORK)
        if work <= 0: stop = 'experiment_WORK_admission'; break
        group = root/f'group-{ordinal:02d}'; group.mkdir()
        command = [args.adapter, 'resume', base/'final.bank', base/'final.builder', base/'final.plan',
            group, seed, 8, work, TRIALS]
        # Save exact boundaries before execution; failures keep commands/raw logs.
        held.write(group/'input-boundary.json', dict(command=list(map(str, command)), input_pins=[capture(base/('final.'+s)) for s in PAIR_SHA],
            source_count=before_sources, completed_rng=seed, effective_saved_WORK_ceiling=SAVED_WORK))
        unchanged(); events, measured = held.run(group, 'acquire', command, args.group_timeout)
        held.destroyed(events); r = held.one(events, 'trajectory'); boundary = held.one(events, 'published_boundary')
        assert held.one(events, 'adapter_contract')['default_eager'] and r['owned_local_requested']
        configured = held.one(events, 'actual_workspace_options')
        assert configured['working_bytes'] == 4 << 30 and configured['aggregate_bytes'] == 48 << 30
        assert configured['output_bytes'] == configured['seed_bytes'] == configured['merge_bytes'] == 512 << 20
        assert configured['controller_bytes'] == configured['score_bytes'] == 1 << 30
        restore_budgets = {e['role']: e for e in events if e.get('phase') == 'budget' and e['role'].startswith('restore_')}
        assert restore_budgets['restore_backing']['limit_bytes'] == restore_budgets['restore_reload_graph']['limit_bytes'] == 4 << 30
        assert restore_budgets['restore_controller']['limit_bytes'] == restore_budgets['restore_query']['limit_bytes'] == 1 << 30
        assert all(0 <= e['current_bytes'] <= e['peak_bytes'] <= e['limit_bytes'] for e in restore_budgets.values())
        assert held.one(events, 'bank_restore')['reserved_bytes'] <= configured['aggregate_bytes']
        assert r['published'] and r['domains_committed'] and r['seed_verified'] and r['final_verified'] and not r['cancelled']
        assert (r['min'], r['max'], r['starts'], r['sweeps'], r['perturbations']) == (13, 100, 10, 3, 1)
        assert (r['temporary_capacity'], r['retain_per_locus'], r['max_keys'], r['max_moves'], r['max_trials']) == (16, 2, 128, 39601, TRIALS)
        assert r['initial_rng_state'] == seed and r['before_sources'] == before_sources and r['after_sources'] <= 64
        assert r['score'] <= previous_total and r['max_work'] <= work and r['work'] <= r['max_work']
        assert r['work'] == sum(r[k] for k in ('seed_work', 'index_work', 'selector_work', 'locus_work', 'final_work', 'publication_work'))
        assert not boundary['observer_failed'] and boundary['next_rng'] == r['next_rng_state'] and boundary['work'] == r['work']
        assert r['loci_published'] <= r['loci_committed'] <= r['loci_attempted'] <= 8
        member_events = {e['locus']: e for e in events if e.get('phase') == 'private_members'}
        local_events = {e['locus']: e for e in events if e.get('phase') == 'private_local'}
        published = [e for e in events if e.get('phase') == 'locus' and e['committed'] and e['ordinal'] < r['loci_published']]
        exact = []; start_rows = []; local_rows = []
        for locus in published:
            i = locus['ordinal']; members = tuple(member_events[i]['members']); local = local_events[i]
            assert members == tuple(sorted(set(members))) and len(members) == locus['leaves'] == member_events[i]['count']
            assert 13 <= len(members) <= 100 and locus['whole_locus'] and locus['slot'] == held.NONE
            assert local['owned_local_endpoints'] and local['active_classes']+local['invariant_classes'] == 14966
            assert locus['local_endpoints'] == locus['retained_endpoints']+locus['discarded_endpoints'] and locus['retained_endpoints'] <= 2
            actual_starts = [e for e in events if e.get('phase') == 'private_start' and e['locus'] == i]
            assert len(actual_starts) == locus['starts_attempted']
            assert sum(bool(s['start_duplicate']) for s in actual_starts) == locus['start_duplicates']
            assert all(s['ordinal'] == 0 or s['perturbations'] >= 1 or s['no_eligible'] for s in actual_starts if s['completed'] and not s['start_duplicate'])
            assert all((s['objective_status_name'] == 'whole_verified') == bool(s['verified']) for s in actual_starts)
            exact.append(members); start_rows.extend(actual_starts); local_rows.append(local)
        assert len(exact) == r['loci_published'] == len(set(exact))
        actual_roster = held.frames(group/'final.bank', group)
        assert actual_roster['header'][4] == 64 and actual_roster['header'][7] <= SAVED_WORK
        assert len(actual_roster['payloads']) == r['after_sources']
        assert held.same_bytes(group/'final.pb', actual_roster['payloads'][0])
        qualify(group/'final.pb', group, 'final', (r['score'], r['ua_score']))
        for i, payload in enumerate(actual_roster['payloads']): qualify(Path(payload), group, f'roster-{i}')
        fresh_prior = sum(m not in prior_sets for m in exact); fresh_all = sum(m not in seen for m in exact); seen.update(exact)
        cumulative_work += r['work']; search_seconds += r['total_ns']/1e9
        bank_cp = held.one(events, 'bank_checkpoint'); public_cp = held.one(events, 'owned_checkpoint_after_domain_retirement')
        assert bank_cp['source_scores_reused']+bank_cp['source_scores_fresh'] == r['after_sources']
        assert bank_cp['reload_scores_fresh'] == r['after_sources']
        assert public_cp['verified'] and (public_cp['total'], public_cp['ua']) == (r['score'], r['ua_score'])
        phase_names = ('bank_restore', 'builder_restore', 'bank_checkpoint', 'builder_checkpoint', 'owned_checkpoint_after_domain_retirement')
        qualified = dict(ordinal=ordinal, trajectory=r, measurement=measured, command=list(map(str, command)), roster=actual_roster,
            exact_member_sets=[list(m) for m in exact], fresh_vs_C334_16=fresh_prior, repeated_vs_C334_16=len(exact)-fresh_prior,
            fresh_vs_all_prior_calls=fresh_all, repeated_vs_all_prior_calls=len(exact)-fresh_all,
            requested_initial_8_loci_complete=(r['loci_published'] == 8), fresh_8_vs_C334=(len(exact) == fresh_prior == 8),
            actual_start_records=start_rows, actual_local_records=local_rows,
            optional_retirements=[e for e in events if e.get('phase') == 'private_optional_retirement'],
            endpoint_and_checkpoint_metadata=held.one(events, 'adapter_contract'), bank_checkpoint=bank_cp,
            public_checkpoint_dp=held.one(events, 'checkpoint_dp'),
            resource_records=[e for e in events if e.get('phase') in ('budget', 'owned_budget', 'actual_workspace_options')],
            separate_phase_costs={name:[e for e in events if e.get('phase') == name] for name in phase_names},
            cumulative_trajectory_WORK=cumulative_work, cumulative_reported_trajectory_seconds=search_seconds,
            retained_domain='actual matched source64 BANK/builder/PLAN only; no discarded endpoint/history union')
        held.write(group/'qualified-boundary.json', qualified); groups.append(qualified)
        base = group; seed = r['next_rng_state']; before_sources = r['after_sources']; previous_total = r['score']
        if not r['loci_published']: stop = 'no_published_loci'; break
        if before_sources+3 > 64: stop = 'source64_admission'; break
    assert groups
    # Replaying the last accepted boundary checks every final retained source
    # byte. Earlier groups received a genuine current-source matched continuation.
    replay = root/'final-boundary-replay'; replay.mkdir()
    command = list(groups[-1]['command']); command[5] = str(replay)
    unchanged(); replay_events, replay_measure = held.run(replay, 'replay', command, args.group_timeout)
    held.destroyed(replay_events); rr = held.one(replay_events, 'trajectory'); last = groups[-1]['trajectory']
    assert rr['published'] and rr['domains_committed'] and rr['seed_verified'] and rr['final_verified'] and not rr['cancelled']
    assert rr['next_rng_state'] == last['next_rng_state']
    for key in ('score', 'ua_score', 'initial_rng_state', 'max_work', 'max_trials', 'max_moves', 'max_keys', 'endpoint_storage'):
        assert rr[key] == last[key], ('replay mismatch', key)
    for suffix in PAIR_SHA: assert held.same_bytes(base/('final.'+suffix), replay/('final.'+suffix)), ('replay bytes differ', suffix)
    qualify(replay/'final.pb', replay, 'replayed-final', (rr['score'], rr['ua_score']))
    unchanged()
    held.write(root/'science-result.json', dict(status='PASS_BOUNDED_COMPACT_CURRENT_SOURCE_CONTINUATION',
        source_gate=gate, originals_commit=args.originals_commit, groups=groups, payloads=verified,
        inherited_C334_best=59886, inherited_UA=2, retained_controls=controls, retained_calibration=calibration,
        best_total=last['score'], ua=last['ua_score'], new_search_gain=59886-last['score'],
        target_59699_attained=last['score'] <= 59699, gap=max(0, last['score']-59699),
        actual_distinct_new_exact_member_sets=len(seen-prior_sets), prior_C334_exact_member_sets=16,
        cumulative_new_trajectory_WORK=cumulative_work, cumulative_new_reported_trajectory_seconds=search_seconds,
        actual_native_forward_wall_seconds=sum(g['measurement']['wall_seconds'] for g in groups),
        separate_replay_measurement=replay_measure, separate_replay_WORK=rr['work'],
        elapsed_forward_gates_and_replay_seconds=time.monotonic()-started,
        requested_admission_seconds=args.seconds, requested_group_WORK=args.group_work, saved_effective_WORK_ceiling=SAVED_WORK,
        host_stop=stop, final_source_count=last['after_sources'], source_cap=64,
        exact_final_PB_BANK_builder_PLAN_and_RNG_replay=True,
        earlier_new_boundaries='current-source matched continuation; last accepted boundary exact replay',
        no_repeated_closed_controls_calibration_or_old_search=True,
        scope='proper whole13-100; fresh-vs-prior counts are observations; no global plateau/optimality or discarded-history union claim',
        memory_plan='8-16GiB allowance; wait4 RSS separate; actual requested/owned/scratch/copy rows and metadata sizes retained',
        completion_credit=False))

if __name__ == '__main__':
    main()
