#!/usr/bin/env python3
"""Root-only staged generated-start enrichment, whole query and literal CONTROL.

One native scientific trajectory plus its literal shadow. Host code schedules
explicit Root rows, checks public data and runs completed independent audits;
it never constructs a start, scores a topology or selects an optimizer move.
"""
import argparse
from datetime import datetime,timezone
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import signal
import subprocess
import sys
import time

sys.dont_write_bytecode=True
HERE=Path(__file__).resolve().parent
spec=importlib.util.spec_from_file_location('science375_public_checker',HERE/'check_science375.py')
c=importlib.util.module_from_spec(spec); spec.loader.exec_module(c)
FILES=('adapter375.cpp','run_science375.py','check_science375.py','README.md','public-inputs.json','helper-pins.json','proposed-CMake.cmake')
KIND={'last':3,'independent':4,'perturbed':5}


def committed(expected):
    repo=Path(subprocess.check_output(['git','-C',str(HERE),'rev-parse','--show-toplevel'],text=True).strip())
    assert subprocess.check_output(['git','-C',str(repo),'rev-parse','HEAD'],text=True).strip() == expected
    for name in FILES:
        path=HERE/name
        assert subprocess.check_output(['git','-C',str(repo),'cat-file','blob',expected+':'+path.relative_to(repo).as_posix()]) == path.read_bytes()
    return dict(commit=expected,files=[str(HERE/name) for name in FILES])


def step_row(row):
    result=dict(mode=row['mode'],part=row.get('part',0),kind=KIND.get(row.get('kind'),0),seed=row.get('seed',0),
        depth=row.get('depth',0),work=row.get('work',50000000000),prefixes=row.get('prefixes',512),
        neighborhoods=row.get('neighborhoods',64),spr=row.get('spr',3),trials=row.get('trials',1000000),pilot=row.get('pilot',False))
    assert result['mode'] in ('refine','query','restore') and 0 < result['work'] <= 60000000000
    assert 0 < result['prefixes'] <= 512 and 1 <= result['neighborhoods'] <= 64 and 0 <= result['spr'] <= 3
    assert 0 < result['trials'] <= c.TRIALS and 0 <= result['seed'] <= c.MASK and 0 <= result['part'] < 79
    if result['mode'] == 'refine':
        assert result['kind'] in (3,4,5)
        if result['kind'] == 3: assert result['seed'] == result['depth'] == 0
        if result['kind'] == 4: assert result['depth'] == 0
        if result['kind'] == 5: assert 1 <= result['depth'] <= 64
    else: assert not result['kind'] and not result['seed'] and not result['depth']
    return result


def ledger(events,previous,g,step,s):
    w,p=previous['header'][10],previous['header'][12]; calls=[]
    for r in events:
        phase=r['phase']
        if phase == 'restore':
            assert r['completed'] and r['restored'] and r['extra_P'] == r['work'] and not r['cancelled']; p+=r['work']
            assert (r['W'],r['P']) == (w,p)
        elif phase == 'checkpoint':
            assert r['completed'] and r['published'] and not r['cancelled'] and r['source_fresh'] and r['reload_fresh']
            assert r['source_work']+r['reload_work'] <= r['work']; p+=r['work']; assert (r['W'],r['P']) == (w,p)
        elif phase in ('refinement','query'):
            calls.append(r); assert len(calls) == 1 and (r['before_W'],r['before_P']) == (w,p)
            assert r['attempted'] and r['retained'] and not r['cancelled'] and not r['stale'] and r['error'] in (0,4)
            assert 0 < r['work'] <= step['work']; w+=r['work']; assert (r['W'],r['P']) == (w,p)
            if phase == 'query': assert sum(r[k] for k in s.PHASES) == r['work']
        elif phase == 'state':
            assert (r['W'],r['P']) == (w,p) and r['W_limit'] == c.W_LIMIT and r['P_limit'] == c.P_LIMIT
            assert r['loci'] == 1 and r['RNG'] == c.RNG and r['ready'] and r['retained']
        elif phase in ('budget','destroyed_budget','budget_before_query','budget_after_query'):
            assert r['limit'] == g['role_caps'][s.ROLES.index(r['role'])]
            assert 0 <= r['scratch'] <= r['current'] <= r['peak'] <= r['limit'] and r['scratch_peak'] <= r['peak']
            if phase == 'destroyed_budget': assert not r['current']
        elif phase == 'provider': assert not r['current']
        elif phase == 'source_policy': assert not r['source_score_reused']
        assert w <= c.W_LIMIT and p <= c.P_LIMIT
    assert len(calls) == (step['mode'] != 'restore')
    retired,done,destroyed=s.one(events,'retirement'),s.one(events,'phase_complete'),s.one(events,'destroyed')
    assert retired['owner_reset'] and retired['owned_usable'] and retired['owned_nodes'] > 0 and not retired['extra_score_calls']
    assert (retired['owned_leaves'],retired['owned_sites'],retired['owned_classes']) == (33039,29903,14966)
    assert done['query_calls'] == (step['mode'] == 'query') and done['refinement_calls'] == (step['mode'] == 'refine')
    assert done['restore_only'] == (step['mode'] == 'restore') and not done['acquisition_calls'] and not done['fork_calls'] and done['usable']
    assert destroyed['providers_zero'] and not destroyed['result']
    return dict(W=w,P=p,new_W=w-previous['header'][10],new_P=p-previous['header'][12])


def measured(base,legacy,prior373,closed,old,held,s,args,g,initial,previous,step,source,directory,forward,remaining):
    members=initial['initial_members'][step['part']]
    if step['mode'] == 'refine' and step['kind'] == 3:
        r=previous['refinement']['last']
        assert r['result_revision'] == previous['value_header'][1] and r['finished'] and r['seed_ready'] and r['prefix_ready']
        assert r['endpoint_choice_count'] and not r['cancelled'] and r['outcome'] == 2 and r['stop'] != 3
        members=previous['refinement']['members']
        assert tuple(members) == initial['initial_members'][step['part']]
        changed=c.key_identity(previous['refinement']['endpoint_key'],members) != c.key_identity(previous['refinement']['seed_key'],members)
        assert r['accepted_nni']+r['accepted_spr'] > 0 or changed, 'unchanged zero-progress prefix does not authorize productive LAST'
    part=c.target_part(previous,members); source_pin=held.pin(source); started=time.monotonic(); checker=os.fork()
    if checker == 0:
        def interrupt(signum,frame): raise RuntimeError('native ended before independent boundary gate')
        signal.signal(signal.SIGTERM,interrupt); status,label=1,'prepared'
        try:
            while not (directory/'prepared.ready').exists(): remaining(); time.sleep(.1)
            events=legacy.prefix_rows(directory/'native.stdout')
            prepared=c.archive(directory/'prepared.local',old,legacy,prior373,g,directory/'prepared.pb')
            c.preserved(initial,previous,prepared,old,s,'restore'); base.bind_whole(prepared,old,held); domain=base.metadata(events,held)
            assert c.target_part(prepared,members) == part
            if forward: assert held.same_bytes(directory/'prepared.local',forward/'prepared.local')
            s.write(directory/'prepared-gate.json',dict(status='EXACT_CURRENT_MEMBER_CONTEXT_AND_V2_HISTORY_BOUND',
                part=part,members=list(members),input_revision=prepared['value_header'][1],refinement_wire_version=prepared['refinement']['wire_version']))
            remaining(); (directory/'allow-prepared').touch(exist_ok=False); label='boundary-001'
            while not (directory/'boundary-001.ready').exists(): remaining(); time.sleep(.1)
            events=legacy.prefix_rows(directory/'native.stdout')
            current=c.archive(directory/'final.local',old,legacy,prior373,g,directory/'boundary-001.pb')
            checked=None
            if step['mode'] == 'refine': checked=c.validate_refine(events,prepared,current,step,members,old,held,prior373,s)
            if step['mode'] == 'query': checked=c.validate_query(events,prepared,current,step,base,closed,s)
            adopted=bool(checked and checked['call']['adopted'])
            c.preserved(initial,prepared,current,old,s,step['mode'],adopted); binding=base.bind_whole(current,old,held)
            native=[r for r in events if r['phase'] == 'checkpoint'][-1]
            assert (native['source_TOTAL'],native['source_UA']) == current['header'][7:9] == (native['reload_TOTAL'],native['reload_UA'])
            qualification=old.qualify(held,directory/'boundary-001.pb',directory,
                'gain-full-domain' if adopted else 'final-full-domain',current['header'][7:9],domain,remaining,native) if adopted or step['mode'] == 'restore' else None
            if forward: assert held.same_bytes(directory/'final.local',forward/'final.local')
            result=dict(status='CURRENT_NATIVE_REFINEMENT_QUERY_OR_RESTORE_CHECKED',adopted=adopted,checked=checked,binding=binding,
                qualification=qualification,refinement_LAST_current=current['refinement']['last']['result_revision'] == current['value_header'][1])
            s.write(directory/'checker-result.json',result); remaining(); (directory/'allow-boundary-001').touch(exist_ok=False); status=0
        except BaseException as exc:
            (directory/('refuse-'+label)).touch(exist_ok=False)
            s.write(directory/'checker-failure.json',dict(error=repr(exc),gate=label,no_retry_or_refill=True))
        finally:
            s.write(directory/'checker-exit.json',dict(status=status,seconds=time.monotonic()-started)); os._exit(status)
    failure=result=None
    argv=[args.adapter,step['mode'],source,directory,step['work'],step['prefixes'],part,step['kind'],step['seed'],step['depth'],
          step['neighborhoods'],step['spr'],step['trials'],*g['role_caps']]
    try: result=held.run(directory,'native',argv,remaining())
    except BaseException as exc: failure=exc
    finally:
        if failure is not None:
            try: os.kill(checker,signal.SIGTERM)
            except ProcessLookupError: pass
        _,status,usage=os.wait4(checker,0)
        s.write(directory/'checker.measurement.json',dict(exit_code=os.waitstatus_to_exitcode(status),wall_seconds=time.monotonic()-started,
            user_seconds=usage.ru_utime,system_seconds=usage.ru_stime,peak_rss_kib=usage.ru_maxrss,process_drained=True,
            scope='public-data structural gates plus actually executed independent gain/final qualifiers'))
    if failure is not None: raise failure
    assert os.waitstatus_to_exitcode(status) == 0 and held.pin(source) == source_pin
    return (*result,s.read(directory/'checker-result.json'))


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    for name in ('root','adapter','grant','closed369','compile-record','link-record'): parser.add_argument('--'+name,type=Path,required=True)
    parser.add_argument('--originals-commit',required=True); args=parser.parse_args(); assert not sys.flags.optimize
    # The completed loader is used only at Root runtime; its old main never runs.
    pins=json.loads((HERE/'helper-pins.json').read_text()); helper=HERE.parent/'science374/run_science374.py'
    assert hashlib.sha256(helper.read_bytes()).hexdigest() == pins['science374_host']['sha256']
    spec=importlib.util.spec_from_file_location('closed_science374',helper)
    s=importlib.util.module_from_spec(spec); spec.loader.exec_module(s)
    inputs,pins,g=s.read(HERE/'public-inputs.json'),s.read(HERE/'helper-pins.json'),s.read(args.grant)
    assert s.sha(HERE.parent/'science374/run_science374.py') == pins['science374_host']['sha256']
    assert g['authorized_by'] == 'Root' and g['scope'] == 'SCIENCE375_GENERATED_STARTS_STAGE'
    root=args.root.resolve(); assert str(root) == g['root'] and g['originals_commit'] == args.originals_commit
    assert g['exclusive_native_reservation'] and g['native_builds_and_checkpoint_drained'] and g['normal_extra_P'] == 0
    assert 0 < g['window_seconds'] <= 18000
    assert 0 < g['reserve_after_refine_W'] <= c.W_LIMIT and 0 < g['reserve_after_refine_P'] <= c.P_LIMIT
    assert 0 < g['current_native_process_P_bound'] <= c.P_LIMIT
    start=datetime.fromisoformat(g['window_start_utc']); assert start.tzinfo is not None
    assert start.timestamp() <= time.time(), 'a future start cannot extend the inclusive window'
    deadline=start.timestamp()+g['window_seconds']
    def remaining():
        value=deadline-time.time(); assert value > 0,'fixed inclusive scientific window expired'; return value
    remaining(); assert g['W_limit'] == c.W_LIMIT and g['P_limit'] == c.P_LIMIT
    assert g['source_first'] == inputs['source_first']; s.verify(g['source_first'])
    assert g['public_inputs_sha256'] == s.sha(HERE/'public-inputs.json') and g['helper_pins_sha256'] == s.sha(HERE/'helper-pins.json')
    assert g['checker_sha256'] == s.sha(HERE/'check_science375.py') and g['host_sha256'] == s.sha(HERE/'run_science375.py')
    assert str(args.adapter) == g['frozen_adapter_path'] and args.adapter.is_absolute() and s.sha(args.adapter) == g['adapter_sha256']
    assert str(args.compile_record) == g['compile_record']['path'] and str(args.link_record) == g['link_record']['path']
    s.verify(g['compile_record']); s.verify(g['link_record'])
    assert len(g['role_caps']) == 8 and all(0 < n <= 48<<30 for n in g['role_caps']) and sum(g['role_caps'])+75*(1<<28) <= 48<<30
    originals=committed(args.originals_commit)
    support=[s.verify(p) for p in pins['completed_originals']+pins['public_contracts']]
    support += [s.verify(pins[name]) for name in ('science371_host','science372_host','science373_host','science374_host')]
    support += [s.verify(inputs[k]) for k in ('parent_archive','parent_pb','public_metadata')]
    assert s.sha(args.closed369) == pins['closed369_sha256']
    base=s.definitions(pins['science371_host'],'science375_closed371'); legacy=s.definitions(pins['science372_host'],'science375_closed372')
    prior373=s.definitions(pins['science373_host'],'science375_closed373'); closed,old,held=base.helpers(args.closed369)
    assert s.sha(held.MAT) == inputs['original_MAT']['sha256'] and s.sha(held.REF) == inputs['original_reference']['sha256']
    initial_source=Path(inputs['parent_archive']['path']); initial=c.archive(initial_source,old,legacy,prior373,g)
    assert initial['whole'] == Path(inputs['parent_pb']['path']).read_bytes() and initial['header'][7:13] == (59882,2,c.W_LIMIT,c.W0,c.P_LIMIT,c.P0)
    assert initial['value_header'][1] == 5 and initial['header'][35] == 162 and initial['refinement']['wire_version'] == 1
    metadata=s.read(inputs['public_metadata']['path'])
    assert [len(k) for k in initial['initial_members']] == [r['members'] for r in metadata['parts']]
    previous_stage=None; observations=[]; previous_refines=previous_lasts=previous_processes=previous_restores=previous_queries=0
    if g.get('previous_stage'):
        s.verify(g['previous_stage']); previous_stage=s.read(g['previous_stage']['path'])
        assert previous_stage['status'] == 'GENERATED_STARTS_STAGE_RESTORED_QUALIFIED_LITERAL_CONTROL'
        assert previous_stage['window_start_utc'] == g['window_start_utc'] and previous_stage['window_seconds'] == g['window_seconds']
        assert previous_stage['campaign_initial_archive'] == inputs['parent_archive']
        parents=previous_stage['final_archives']; observations=list(previous_stage['generated_start_observations'])
        previous_refines=previous_stage['refine_requests_total']; previous_lasts=previous_stage['LAST_requests_total']
        previous_processes=previous_stage['native_processes_per_arm_total']; previous_restores=previous_stage['restore_calls_per_arm_total']
        previous_queries=previous_stage['new_query_calls_per_arm_total']
    else: parents={side:inputs['parent_archive'] for side in ('science1','science2')}
    assert g['parents'] == parents
    for p in parents.values(): s.verify(p)
    rows=[step_row(row) for row in g['steps']]; assert rows and rows[-1]['mode'] == 'restore'
    assert sum(r['mode'] == 'restore' for r in rows) == 1
    total_refines=previous_refines+sum(r['mode'] == 'refine' for r in rows)
    total_lasts=previous_lasts+sum(r['mode'] == 'refine' and r['kind'] == 3 for r in rows)
    assert 2 <= total_refines <= 12 and total_lasts <= 4
    assert previous_processes+len(rows) <= 15 and previous_restores+1 <= 2
    assert previous_queries+sum(r['mode'] == 'query' for r in rows) <= 1
    if not previous_stage:
        assert len(rows) == 3 and rows[0]['mode'] == rows[1]['mode'] == 'refine' and rows[2]['mode'] == 'restore'
        assert rows[0]['kind'] == 5 and rows[0]['depth'] == 16 and rows[1]['kind'] == 4
        assert rows[0]['part'] == rows[1]['part'] == 63 and rows[0]['pilot'] and rows[1]['pilot']
        assert rows[0]['seed'] != rows[1]['seed']
        assert all(rows[0][key] == rows[1][key] for key in ('work','neighborhoods','spr','trials'))
    root.mkdir(parents=True,exist_ok=False)
    all_pins=support+[held.pin(p) for p in (args.grant,args.adapter,args.compile_record,args.link_record,args.closed369)]
    all_pins += [held.pin(HERE/name) for name in FILES]
    all_pins += [s.verify(g['source_first'])]+[s.verify(p) for p in parents.values()]
    if previous_stage: all_pins.append(s.verify(g['previous_stage']))
    for observation in observations:
        all_pins.append(s.verify(observation['basis_payload']))
    s.write(root/'admission.json',dict(originals=originals,grant=g,pins=all_pins,window_start_utc=g['window_start_utc'],
        absolute_deadline_utc=datetime.fromtimestamp(deadline,timezone.utc).isoformat(),remaining_seconds=remaining(),
        one_trajectory_plus_literal_shadow=True,no_new_allowance_or_domain=True,campaign_credit=False))
    forwards,actual_schedule,finals,stage_costs,qualifications={},[],{},{},[]
    for side in ('science1','science2'):
        source=Path(parents[side]['path']); previous=c.archive(source,old,legacy,prior373,g); start_w,start_p=previous['header'][10],previous['header'][12]
        for i,row in enumerate(rows):
            name=f'{i+1:02d}-{row["mode"]}'; directory=root/side/name
            if row['mode'] == 'query' and previous['query_cells'][33] and previous['query_cells'][34] and previous['query_cells'][16] == previous['value_header'][1]:
                if side == 'science1': actual_schedule.append(dict(step=i+1,mode='query_skipped_unchanged_closed_language'))
                else: assert actual_schedule[i]['mode'] == 'query_skipped_unchanged_closed_language'
                continue
            directory.mkdir(parents=True,exist_ok=False)
            try:
                if row['mode'] == 'refine':
                    assert c.W_LIMIT-previous['header'][10] >= row['work']+g['reserve_after_refine_W']
                    assert c.P_LIMIT-previous['header'][12] >= g['current_native_process_P_bound']+g['reserve_after_refine_P']
                    assert c.ACQUIRED+previous['refinement']['summary']['candidates_scored']+previous['refinement']['summary']['seed_evaluations'] < c.TRIALS
                events,measurement,checked=measured(base,legacy,prior373,closed,old,held,s,args,g,initial,previous,row,source,directory,forwards.get(i),remaining)
                actual=ledger(events,previous,g,row,s); current=c.archive(directory/'final.local',old,legacy,prior373,g,directory/'final.pb')
                assert (actual['W'],actual['P']) == (current['header'][10],current['header'][12])
                assert actual['new_P'] <= g['current_native_process_P_bound'], 'actual persistence exceeded Root conservative process bound; preserve and stop'
                if row['mode'] == 'refine': assert c.P_LIMIT-current['header'][12] >= g['reserve_after_refine_P']
                assert held.same_bytes(directory/'final.pb',directory/'boundary-001.pb')
                assert (s.one(events,'retirement')['TOTAL'],s.one(events,'retirement')['UA']) == current['header'][7:9]
                assert s.summary(events,'final') == list(current['query_cells'][10:])
                if side == 'science1':
                    forwards[i]=directory; actual_schedule.append(dict(step=i+1,mode=row['mode'],request=row))
                    if row['mode'] == 'refine' and checked['checked']['observation']:
                        observation=checked['checked']['observation']; observation['pilot']=row['pilot']
                        observation['basis_payload']=held.pin(directory/'prepared.pb'); observations.append(observation)
                        all_pins.append(observation['basis_payload'])
                else:
                    assert actual_schedule[i]['mode'] == row['mode']
                    for file in ('native.stdout','native.stderr','prepared.local','prepared.pb','final.local','final.pb','boundary-001.pb'):
                        assert held.same_bytes(directory/file,forwards[i]/file), ('literal CONTROL mismatch',name,file)
                if checked['qualification']: qualifications.append(dict(arm=side,step=i+1,qualification=checked['qualification']))
                s.write(directory/'result.json',dict(status='OWNED_CURRENT_STEP_SAVED_AFTER_RETIREMENT',request=row,measurement=measurement,
                    ledger=actual,checker=checked,owned_payload=held.pin(directory/'final.pb'),native_whole_method='Fitch',campaign_credit=False))
                if checked['checked'] and not checked['checked']['call']['finished']:
                    raise RuntimeError('retained failed call saved; stop without another refinement/query or automatic retry')
                previous,source=current,directory/'final.local'; remaining()
            except BaseException as exc:
                native_started=(directory/'native.stdout').exists()
                prefix=legacy.prefix_rows(directory/'native.stdout') if native_started else []
                s.write(directory/'failure.json',dict(status='STOP_PRESERVE_ACTUAL_PREFIX_AND_UNAPPLIED_COST_NO_RETRY_REFUND',error=repr(exc),
                    refused_before_native_process=not native_started,new_native_work_if_not_started=0 if not native_started else None,
                    source_pin=held.pin(source),reported_native_prefix=prefix,unknown_unreported_work=native_started and not any(r.get('phase') == 'destroyed' for r in prefix),
                    existing_owned_prefixes=[held.pin(p) for p in directory.glob('*.local')],campaign_credit=False))
                raise
        finals[side]=held.pin(source); stage_costs[side]=dict(new_W=previous['header'][10]-start_w,new_P=previous['header'][12]-start_p,
            campaign_new_W=previous['header'][10]-c.W0,campaign_new_P=previous['header'][12]-c.P0)
    assert held.same_bytes(finals['science1']['path'],finals['science2']['path'])
    assert all(held.pin(p['path']) == p for p in all_pins); remaining()
    final=c.archive(Path(finals['science1']['path']),old,legacy,prior373,g); r=final['refinement']; q=final['query_cells']
    assert len([x for x in qualifications if x['step'] == len(rows)]) == 2
    s.write(root/'result.json',dict(status='GENERATED_STARTS_STAGE_RESTORED_QUALIFIED_LITERAL_CONTROL',
        campaign_initial_archive=inputs['parent_archive'],final_archives=finals,
        TOTAL=final['header'][7],UA=final['header'][8],target=59699,gap=max(0,final['header'][7]-59699),whole_gain=59882-final['header'][7],
        W=final['header'][10],P=final['header'][12],W_limit=c.W_LIMIT,P_limit=c.P_LIMIT,
        stage_physical_costs_by_arm=stage_costs,inherited_campaign_W_once=c.W0,inherited_campaign_P_once=c.P0,
        campaign_new_physical_W_both_arms=sum(v['campaign_new_W'] for v in stage_costs.values()),
        campaign_new_physical_P_both_arms=sum(v['campaign_new_P'] for v in stage_costs.values()),historical_counter_audit_physical_cost_separate=True,
        refine_requests_total=total_refines,LAST_requests_total=total_lasts,generated_start_observations=observations,
        native_processes_per_arm_total=previous_processes+sum(r['mode'] != 'query_skipped_unchanged_closed_language' for r in actual_schedule),
        restore_calls_per_arm_total=previous_restores+1,
        new_query_calls_per_arm_total=previous_queries+sum(r['mode'] == 'query' for r in actual_schedule),
        diversity=c.diversity(observations),pilot_comparison=c.pilot_comparison(observations),actual_schedule=actual_schedule,
        refinement_summary=r['summary'],refinement_last=r['last'],joint_actual_trials=c.ACQUIRED+r['summary']['candidates_scored']+r['summary']['seed_evaluations'],
        query_summary=q[10:],current_language_closed=bool(q[33] and q[34] and q[16] == final['value_header'][1]),
        executed_gain_and_final_qualifications=qualifications,native_whole_method='Fitch',independent_whole_method='actually_executed_four_state_Sankoff',
        CONTROL_literal=True,CONTROL_discovery_credit=0,complete_semantic_survivors=True,global_optimum_claim=False,forced_gain=False,timing_win_claim=False,
        window_start_utc=g['window_start_utc'],window_seconds=g['window_seconds'],absolute_deadline_utc=datetime.fromtimestamp(deadline,timezone.utc).isoformat(),
        remaining_seconds=remaining(),campaign_credit=False))


if __name__ == '__main__': main()
