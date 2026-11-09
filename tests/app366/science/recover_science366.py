#!/usr/bin/env python3
"""Root-only affected retry: qualified pilot group00 -> failed group01 -> replay.

Acquired after restore-sharing-source-first.json08:03:38Z. The author executes
nothing. This imports only the exact preserved independent host runner at Root
runtime, never production code, and does not call that runner's main workflow.
"""
import argparse
import collections
import importlib.util
import json
from pathlib import Path
import sys

HELD_RUNNER_SHA = '3bf0644308ca76827644e14a21793a4fc7c1f5b94419deb0313122dfd8c4e841'
sys.dont_write_bytecode = True

def read(file):
    return json.loads(Path(file).read_text())

def json_rows(file):
    text = Path(file).read_text()
    try:
        return [json.loads(text)]
    except json.JSONDecodeError:
        return [json.loads(line) for line in text.splitlines() if line.startswith('{')]

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--evidence', type=Path, required=True)
    p.add_argument('--adapter', type=Path, required=True)
    p.add_argument('--output', type=Path, required=True)
    p.add_argument('--originals-commit', required=True)
    p.add_argument('--timeout', type=float, default=5400)
    args = p.parse_args(); e = args.evidence.resolve(); old = e/'science-pilot1'; group00 = old/'group-00'
    failure = e/'failures/Science-pilot1-resume-R1'; source_gate = e/'restore-sharing-source-first.json'
    helper = failure/'run_science366.py'
    # Hash before the only runtime import, with no unpinned path/module lookup.
    import hashlib
    assert hashlib.sha256(helper.read_bytes()).hexdigest() == HELD_RUNNER_SHA
    spec = importlib.util.spec_from_file_location('closed_independent_science366', helper)
    held = importlib.util.module_from_spec(spec); spec.loader.exec_module(held)
    root = args.output.resolve(); root.mkdir(parents=True, exist_ok=False)
    assert len(args.originals_commit)==40 and all(c in '0123456789abcdef' for c in args.originals_commit)
    gate = read(source_gate)
    assert gate['original_acquisition_authorized_after_this_utc'] is True
    assert gate['code_epochs']['App'] == '5aeee5d' and gate['code_epochs']['App_original_telemetry'] == 'fb66272'
    assert args.timeout > 0
    pinned = {}
    def capture(file):
        item = held.pin(file); prior = pinned.setdefault(item['path'],item); assert prior == item
        return item
    def unchanged():
        assert all(held.pin(item['path'])==item for item in pinned.values()), 'pinned source/evidence/input changed'
    def measurement(directory,label):
        file = directory/(label+'.measurement.json'); capture(file); result = read(file)
        assert result['exit_code']==0 and not result['hard_timeout'] and result['process_group_drained']
        for stream in ('stdout','stderr'):
            item = result[stream]; assert held.pin(item['path'])==item; capture(item['path'])
        return json_rows(result['stdout']['path']),result
    for file in (Path(__file__),helper,args.adapter,source_gate,e/'sankoff366',held.MAT,held.REF,held.OLD_OBS,
                 e/'Science-restore-sharing-compile1.json',e/'Science-restore-sharing-link1.json',
                 old/'input-pins.json',old/'controls.json',group00/'qualified-boundary.json',
                 failure/'qualified-predecessor-pins.json',failure/'failed-attempt/acquire.measurement.json',
                 failure/'failed-attempt/acquire.stdout',failure/'failed-attempt/acquire.stderr'):
        capture(file)
    original_pins = read(old/'input-pins.json')
    prior_by_path = {row['path']:row for row in original_pins['inputs']}
    for file in (held.MAT,held.REF,held.OLD_OBS,e/'sankoff366'):
        assert held.pin(file)==prior_by_path[str(file.resolve())], 'scientific input/oracle changed'
    # Preserve old code epochs explicitly; current repair is a distinct source.
    assert held.pin(failure/'acquire366')['sha256'] == prior_by_path[str((e/'acquire366').resolve())]['sha256']
    for file in ('acquire366','acquire366.cpp','run_science366.py','sankoff366','sankoff366.cpp','checker_selftest366.py',
                 'current-coherent-source-first.json','root-originals-commit-correction.json'):
        capture(failure/file)
    for name in ('acquire366.cpp','run_science366.py','sankoff366.cpp','checker_selftest366.py'):
        expected=next(row for row in original_pins['inputs'] if Path(row['path']).name==name)
        actual=held.pin(failure/name)
        assert (actual['bytes'],actual['sha256'])==(expected['bytes'],expected['sha256'])
    selftest,_=measurement(old,'checker-selftest'); assert len(selftest)==1 and selftest[0]['status']=='PASS'
    capture(old/'checker-selftest/result.json'); selftest_result=read(old/'checker-selftest/result.json')
    assert selftest_result['status']=='PASS' and selftest_result['actually_executed']
    for row in read(failure/'qualified-predecessor-pins.json'):
        assert held.pin(row['path'])==row; capture(row['path'])
    controls = read(old/'controls.json'); prior = read(group00/'qualified-boundary.json'); previous = prior['trajectory']
    assert previous['published'] and previous['domains_committed'] and previous['seed_verified'] and previous['final_verified']
    assert previous['loci_published']==8 and previous['after_sources']==17 and previous['score']==59887 and previous['ua_score']==2
    assert prior['cumulative_trajectory_work']==previous['work'] and prior['cumulative_moves']==previous['moves_scored']
    # Reuse the original domain metadata by exact raw-control log identity,
    # without another import, calibration, production score or control search.
    raw_log = Path(controls['controls']['input']['measure']['stdout']['path'])
    assert held.pin(raw_log)==controls['controls']['input']['measure']['stdout']; capture(raw_log)
    domain = dict(weights={},site_class={}); names = []
    for line in raw_log.open():
        row = json.loads(line)
        if row.get('phase')=='class': domain['weights'][row['id']]=row
        elif row.get('phase')=='site_class': domain['site_class'][row['site']]=row['class']
        elif row.get('phase')=='logical_name': names.append((row['rank'],bytes.fromhex(row['hex'])))
    names.sort(); assert [r for r,_ in names]==list(range(33039))
    assert [n for _,n in names]==sorted(set(n for _,n in names))
    assert len(domain['weights'])==14966 and set(domain['site_class'])==set(range(1,29904))
    counts = collections.Counter(domain['site_class'].values())
    assert all(counts[key]==row['weight'] and domain['site_class'][row['site']]==key for key,row in domain['weights'].items())
    verified = []
    def retained(payload,directory,label,expected=None):
        capture(payload)
        alias=next((row for row in verified if held.same_bytes(payload,row['path'])),None)
        if alias is not None:
            if expected is not None: assert (alias['score']['total'],alias['score']['ua'])==expected
            alias['aliases'].append(str(payload)); return alias
        obs,obs_measure = measurement(directory,label+'-original-observations')
        score,score_measure = measurement(directory,label+'-independent-fourstate')
        reload,reload_measure = measurement(directory,label+'-fresh-reload')
        assert obs_measure['argv'][1:]==['-I','-B',str(held.OLD_OBS),str(held.MAT),str(held.REF),str(payload)]
        assert score_measure['argv']==[str(e/'sankoff366'),str(payload),str(directory/(label+'.sites.tsv'))]
        old_adapter_path=next(row['path'] for row in original_pins['inputs'] if Path(row['path']).name=='acquire366')
        assert reload_measure['argv']==[old_adapter_path,'reload',str(payload)]
        assert len(obs)==len(score)==1 and obs[0]['status']==score[0]['status']=='PASS'
        observations = obs[0]['outputs']; assert len(observations)==1 and observations[0]['path']==str(payload)
        assert (observations[0]['leaves'],observations[0]['reference_sites'],observations[0]['implied_leaf_site_masks'])==(33039,29903,987965217)
        assert observations[0]['exact_sparse_rows_equal']
        score=score[0]; assert score['method']=='independent_four_state_sankoff_raw_allele_masks'
        assert (score['leaves'],score['sites'],score['allowed_masks'])==(33039,29903,987965217)
        assert sum(score['mask_histogram'])==987965217 and score['mask_histogram'][0]==0
        fresh=held.one(reload,'fresh_reload'); held.destroyed(reload)
        assert fresh['completed'] and (fresh['leaves'],fresh['sites'],fresh['classes'])==(33039,29903,14966)
        assert (fresh['total'],fresh['ua'])==(score['total'],score['ua'])
        if expected is not None: assert (score['total'],score['ua'])==expected
        capture(directory/(label+'.sites.tsv')); capture(directory/(label+'.weighted.tsv'))
        result=dict(**held.pin(payload),score=score,aliases=[str(payload)],
                    qualification='retained exact existing actually-executed observation/fourstate/reload gates',
                    prior_label=str(directory/label))
        verified.append(result); return result
    for policy in ('lexical','input'):
        control=controls['controls'][policy]; retained(Path(control['path']),old/policy,'control',(control['score'],control['ua']))
    retained(group00/'final.pb',group00,'final',(previous['score'],previous['ua_score']))
    inherited=root/'inherited-bank-frames'; inherited.mkdir(); old_roster=held.frames(group00/'final.bank',inherited)
    assert len(old_roster['payloads'])==17 and held.same_bytes(group00/'final.pb',old_roster['payloads'][0])
    for ordinal,payload in enumerate(old_roster['payloads']):
        original=Path(prior['roster']['payloads'][ordinal]); capture(original)
        assert held.same_bytes(payload,original), 'qualified BANK frame changed'
        if ordinal: retained(original,group00,f'roster-{ordinal}')
    old_acquisition,_=measurement(group00,'acquire'); held.destroyed(old_acquisition)
    assert held.one(old_acquisition,'trajectory')==previous
    failed=read(failure/'failed-attempt/acquire.measurement.json'); command=failed['argv']
    assert failed['exit_code']==1 and not failed['hard_timeout'] and failed['process_group_drained']
    assert command[1]=='resume' and command[2:5]==[str(group00/name) for name in ('final.bank','final.builder','final.plan')]
    assert int(command[6])==previous['next_rng_state']==8166725934108110725
    assert command[7:]==['8','30000000000000','12672320']
    assert int(command[8])<=200000000000000-prior['cumulative_trajectory_work']
    # Audit exact support of the retained observation helper before new use.
    original_audit=held.audit_observation_helper_domain(held.MAT,usher=True)
    held.write(root/'adopted-evidence.json',dict(status='ADOPTED_UNCHANGED_QUALIFIED_PREFIX',pins=list(pinned.values()),
        old_input_pins=original_pins,controls=controls,qualified_boundary=prior,retained_payloads=verified,
        failed_attempt=failed,current_source_gate=gate,recovery_originals_commit=args.originals_commit,
        no_repeated_controls_or_forward_group00=True))
    def qualify(payload,directory,label,expected=None):
        unchanged()
        capture(payload)
        alias=next((row for row in verified if held.same_bytes(payload,row['path'])),None)
        if alias is not None:
            if expected is not None: assert (alias['score']['total'],alias['score']['ua'])==expected
            alias['aliases'].append(str(payload)); return alias
        payload_pin=held.pin(payload); candidate_audit=held.audit_observation_helper_domain(payload)
        obs,_=held.run(directory,label+'-original-observations',[sys.executable,'-I','-B',held.OLD_OBS,held.MAT,held.REF,payload],1200)
        assert len(obs)==1 and obs[0]['status']=='PASS' and len(obs[0]['outputs'])==1
        observed=obs[0]['outputs'][0]
        assert observed['exact_sparse_rows_equal'] and (observed['leaves'],observed['reference_sites'],observed['implied_leaf_site_masks'])==(33039,29903,987965217)
        vector=directory/(label+'.sites.tsv')
        scored,measure=held.run(directory,label+'-independent-fourstate',[e/'sankoff366',payload,vector],1800)
        assert len(scored)==1 and scored[0]['status']=='PASS'; score=scored[0]
        assert score['method']=='independent_four_state_sankoff_raw_allele_masks'
        assert (score['leaves'],score['sites'],score['allowed_masks'])==(33039,29903,987965217)
        assert sum(score['mask_histogram'])==987965217 and score['mask_histogram'][0]==0
        if expected is not None: assert (score['total'],score['ua'])==expected
        mapped=held.vectors(vector,domain,directory/(label+'.weighted.tsv'))
        assert (mapped['total'],mapped['ua'])==(score['total'],score['ua'])
        reload,_=held.run(directory,label+'-fresh-reload',[args.adapter,'reload',payload],1200)
        held.destroyed(reload); fresh=held.one(reload,'fresh_reload')
        assert fresh['completed'] and (fresh['leaves'],fresh['sites'],fresh['classes'])==(33039,29903,14966)
        assert (fresh['total'],fresh['ua'])==(score['total'],score['ua'])
        assert held.pin(payload)==payload_pin
        result=dict(**payload_pin,score=score,aliases=[str(payload)],measure=measure,mapped=mapped,vector=held.pin(vector),
                    qualification='fresh current-source original-mask/fourstate/reload gates',
                    observation_helper_preconditions=dict(original=original_audit,candidate=candidate_audit))
        verified.append(result); unchanged(); return result
    retry=root/'group-01-retry'; retry.mkdir(); retried=list(command); retried[0]=str(args.adapter.resolve()); retried[5]=str(retry)
    unchanged(); rows,measured=held.run(retry,'acquire',retried,args.timeout); held.destroyed(rows)
    r=held.one(rows,'trajectory'); boundary=held.one(rows,'published_boundary'); options=held.one(rows,'actual_workspace_options')
    assert options['working_bytes']==options['output_bytes']==536870912 and options['aggregate_bytes']==48<<30
    assert options['controller_bytes']==options['score_bytes']==1<<30
    assert r['published'] and r['domains_committed'] and r['seed_verified'] and r['final_verified'] and not r['cancelled']
    assert (r['min'],r['max'],r['starts'],r['sweeps'],r['perturbations'])==(13,100,10,3,1)
    assert (r['temporary_capacity'],r['retain_per_locus'],r['max_keys'],r['max_trials'],r['max_moves'])==(16,2,128,12672320,39601)
    assert r['before_sources']==17 and r['after_sources']<=64
    assert 0<r['max_work']<=min(30000000000000,previous['max_work'],old_roster['header'][7]) and r['work']<=r['max_work']
    assert r['initial_rng_state']==previous['next_rng_state'] and r['score']<=previous['score']
    assert r['work']==sum(r[key] for key in ('seed_work','index_work','selector_work','locus_work','final_work','publication_work'))
    assert boundary['observer_failed']==0 and boundary['next_rng']==r['next_rng_state'] and boundary['work']==r['work']
    assert r['loci_published']<=r['loci_committed']<=r['loci_attempted']<=8
    member_events={row['locus']:row for row in rows if row.get('phase')=='private_members'}
    local_events={row['locus']:row for row in rows if row.get('phase')=='private_local'}
    published=[row for row in rows if row.get('phase')=='locus' and row['committed'] and row['ordinal']<r['loci_published']]
    assert len(published)==r['loci_published']; exact_sets=[]
    for row in published:
        i=row['ordinal']; event=member_events[i]; members=tuple(event['members']); exact_sets.append(members)
        assert members==tuple(sorted(set(members))) and len(members)==event['count']==row['leaves'] and 13<=len(members)<=100
        assert row['whole_locus'] and row['slot']==held.NONE
        assert row['local_endpoints']==row['retained_endpoints']+row['discarded_endpoints'] and row['retained_endpoints']<=2
        assert local_events[i]['active_classes']+local_events[i]['invariant_classes']==14966
        starts=[s for s in rows if s.get('phase')=='private_start' and s['locus']==i]
        assert len(starts)==row['starts_attempted'] and sum(bool(s['start_duplicate']) for s in starts)==row['start_duplicates']
        assert all(s['ordinal']==0 or s['perturbations']>=1 or s['no_eligible'] for s in starts if s['completed'] and not s['start_duplicate'])
    assert len(exact_sets)==len(set(exact_sets))
    roster=held.frames(retry/'final.bank',retry)
    for name in ('final.bank','final.builder','final.plan','final.pb'): capture(retry/name)
    assert len(roster['payloads'])==r['after_sources'] and held.same_bytes(retry/'final.pb',roster['payloads'][0])
    qualify(retry/'final.pb',retry,'final',(r['score'],r['ua_score']))
    for i,payload in enumerate(roster['payloads']): qualify(Path(payload),retry,f'roster-{i}')
    old_sets={tuple(m) for m in prior['exact_member_sets']}; union=old_sets|set(exact_sets)
    recovered=dict(trajectory=r,measurement=measured,command=retried,roster=roster,exact_member_sets=[list(m) for m in exact_sets],
        fresh_prior_call_sets=sum(m not in old_sets for m in exact_sets),repeated_prior_call_sets=sum(m in old_sets for m in exact_sets),
        cumulative_trajectory_work=prior['cumulative_trajectory_work']+r['work'],
        cumulative_moves=prior['cumulative_moves']+r['moves_scored'],cumulative_unique_member_sets=len(union))
    assert recovered['cumulative_trajectory_work']<=200000000000000
    held.write(retry/'qualified-boundary.json',recovered)
    # Earliest winner on a TOTAL tie: group00 remains the winning boundary when
    # the repaired continuation merely enriches the grammar without a gain.
    winner=retry if r['score']<previous['score'] else group00
    winning_report=r if winner==retry else previous
    replay=root/'winning-replay'; replay.mkdir()
    replay_command=list(retried if winner==retry else prior['input_boundary']['command'])
    replay_command[0]=str(args.adapter.resolve()); replay_command[5 if winner==retry else 3]=str(replay)
    unchanged(); replay_rows,replay_measure=held.run(replay,'replay',replay_command,args.timeout); held.destroyed(replay_rows)
    replay_report=held.one(replay_rows,'trajectory')
    assert replay_report['published'] and replay_report['domains_committed'] and replay_report['seed_verified'] and replay_report['final_verified']
    assert not replay_report['cancelled'] and (replay_report['score'],replay_report['ua_score'])==(winning_report['score'],winning_report['ua_score'])
    for key in ('initial_rng_state','max_work','max_trials','max_moves','max_keys','temporary_capacity',
                'retain_per_locus','min','max','tile_classes','starts','sweeps','perturbations','domain'):
        assert replay_report[key]==winning_report[key], ('replay effective policy differs',key)
    assert replay_report['next_rng_state']==winning_report['next_rng_state']
    for name in ('final.pb','final.bank','final.builder','final.plan'):
        assert held.same_bytes(winner/name,replay/name), ('deterministic winning state differs',name)
    qualify(replay/'final.pb',replay,'replayed-final',(winning_report['score'],winning_report['ua_score']))
    unchanged()
    held.write(root/'science-recovery-result.json',dict(status='PASS_AFFECTED_CONTINUATION_AND_WINNING_BOUNDARY_REPLAY',
        current_source_gate=gate,prior_qualified_boundary=str(group00/'qualified-boundary.json'),
        preserved_failed_attempt=failed,recovered=recovered,retained_and_fresh_payloads=verified,
        winning_boundary=str(winner),replay_command=replay_command,replay_measurement=replay_measure,
        exact_PB_BANK_builder_PLAN_and_RNG_replay=True,best_total=winning_report['score'],ua=winning_report['ua_score'],
        input_resolution_gain=controls['input_resolution_gain'],search_gain=59887-winning_report['score'],
        target_59699_attained=winning_report['score']<=59699,gap=max(0,winning_report['score']-59699),
        cumulative_trajectory_work=recovered['cumulative_trajectory_work'],
        cumulative_reported_trajectory_seconds=(previous['total_ns']+r['total_ns'])/1e9,
        separate_replay_work=replay_report['work'],separate_replay_reported_trajectory_seconds=replay_report['total_ns']/1e9,
        total_forward_and_replay_trajectory_work=recovered['cumulative_trajectory_work']+replay_report['work'],
        no_repeated_controls_or_calibration=True,forward_group00_retained_without_rerun=True,
        scope='exact paired continuation after restore-sharing repair; source64/working512MiB held; no discarded-history union/global plateau/optimum claim',
        source_epochs='old qualified gates retained by exact pinned/full-byte identity; new retry/replay and newly distinct gains gated on current source',
        completion_credit=False))

if __name__=='__main__':
    main()
