#!/usr/bin/env python3
"""Root-only explicit prepared-refinement stages and literal CONTROL.

No author execution is authorized by this source packet. The host transports
Root's finite declarations; native code alone constructs/searches/adopts trees.
Closed ORIGINAL qualifiers freshly audit original masks and execute a separate
four-state Sankoff program at every strict gain and every stage-final boundary.
"""
import argparse
from datetime import datetime,timezone
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import resource
import signal
import subprocess
import sys
import time

sys.dont_write_bytecode=True
HERE=Path(__file__).resolve().parent
spec=importlib.util.spec_from_file_location('science376_public_checker',HERE/'check_science376.py')
c=importlib.util.module_from_spec(spec); spec.loader.exec_module(c)
FILES=('adapter376.cpp','run_science376.py','recover_science376.py','check_science376.py','CONTRACT.md','public-inputs.json','helper-pins.json','proposed-CMake.cmake','SOURCE-MANIFEST.sha256')
KIND={'current':0,'independent':4,'perturbed':5}


def integer(value,minimum=0,maximum=c.MASK):
    assert type(value) is int and minimum<=value<=maximum; return value


def committed(expected):
    repo=Path(subprocess.check_output(['git','-C',str(HERE),'rev-parse','--show-toplevel'],text=True).strip())
    assert subprocess.check_output(['git','-C',str(repo),'rev-parse','HEAD'],text=True).strip()==expected
    for name in FILES:
        path=HERE/name
        assert subprocess.check_output(['git','-C',str(repo),'cat-file','blob',expected+':'+path.relative_to(repo).as_posix()])==path.read_bytes()
    return dict(commit=expected,files=[str(HERE/name) for name in FILES])


def normalize(raw,previous,initial,closed375):
    mode=raw['mode']; assert mode in ('prepared','query','restore')
    result=dict(mode=mode,work=1,prefixes=1,sessions=[],pilot=raw.get('pilot',False))
    assert type(result['pilot']) is bool
    if mode=='query':
        result.update(work=integer(raw['work'],1,c.W_LIMIT),prefixes=integer(raw['prefixes'],1,512))
    if mode=='prepared':
        for row in raw['sessions']:
            initial_part=integer(row['part'],0,78); members=list(initial['initial_members'][initial_part])
            part=closed375.target_part(previous,members)
            session=dict(initial_part=initial_part,part=part,members=members,close=row['close'],
                         work=integer(row['work'],1,c.W_LIMIT),neighborhoods=integer(row['neighborhoods'],1,512),
                         spr=integer(row['spr'],0,128),retain=integer(row['retain'],1,16),
                         publish_work=integer(row['publish_work'],1,c.W_LIMIT),fences=row['fences'],starts=[],advances=[])
            assert session['close'] in ('publish','discard') and type(session['fences']) is bool
            assert session['publish_work']<=session['work']
            for start in row['starts']:
                kind=KIND[start['kind']]; seed=integer(start['seed']); depth=integer(start['depth'],0,64)
                if kind==0: assert seed==depth==0
                if kind==4: assert depth==0
                if kind==5: assert depth>=1
                session['starts'].append([kind,seed,depth])
            assert 1<=len(session['starts'])<=8
            for advance in row['advances']:
                session['advances'].append(dict(start=integer(advance['start'],0,len(session['starts'])-1),
                    neighborhoods=integer(advance['neighborhoods'],1,512),work=integer(advance['work'],1,session['work'])))
            assert 1<=len(session['advances'])<=512
            ordinals=[a['start'] for a in session['advances']]; assert ordinals==sorted(ordinals)
            assert set(ordinals)==set(range(len(session['starts'])))
            result['sessions'].append(session)
        assert 1<=len(result['sessions'])<=9
        assert all(r['close']=='discard' for r in result['sessions'][:-1])
        if result['pilot']:
            cold,warm=result['sessions'][:-1],result['sessions'][-1]
            assert 2<=len(cold)<=4 and warm['close']=='publish' and len(warm['starts'])==len(cold)
            for i,row in enumerate(cold):
                assert row['close']=='discard' and row['starts']==[warm['starts'][i]]
                assert row['initial_part']==warm['initial_part']
                assert all(row[key]==warm[key] for key in ('neighborhoods','spr','retain'))
                expected=[dict(a,start=0) for a in warm['advances'] if a['start']==i]
                assert row['advances']==expected,'pilot numerical schedule must be explicitly identical per start'
            assert warm['fences'],'pilot records the explicitly limited-scope open-owner refusal probes'
    else: assert not result['pilot']
    return result


def tokens(step,path):
    mode={'prepared':0,'query':1,'restore':2}[step['mode']]
    cells=[1,mode,step['work'],step['prefixes'],len(step['sessions'])]
    for s in step['sessions']:
        cells.extend((int(s['close']=='publish'),s['part'],s['work'],s['neighborhoods'],s['spr'],s['retain'],
                      len(s['starts']),len(s['advances']),s['publish_work'],int(s['fences'])))
        for start in s['starts']: cells.extend(start)
        for a in s['advances']: cells.extend((a['start'],a['neighborhoods'],a['work']))
    with path.open('x') as target: target.write('\n'.join(map(str,cells))+'\n')


def ledger(events,previous,g,step,s):
    w,p=previous['header'][10],previous['header'][12]; session_work={}; queries=0
    for row in events:
        phase=row['phase']
        if phase=='restore':
            assert row['completed'] and row['restored'] and row['extra_P']==row['work'] and not row['cancelled']; p+=row['work']
            assert row['reload_fresh'] and 0<row['reload_work']<=row['work']
            assert (row['reload_TOTAL'],row['reload_UA'])==previous['header'][7:9]
            assert (row['leaves'],row['sites'],row['classes'])==(33039,29903,14966)
            assert (row['W'],row['P'])==(w,p)
        elif phase=='checkpoint':
            assert row['completed'] and row['published'] and not row['cancelled'] and row['source_fresh'] and row['reload_fresh']
            assert row['source_work']+row['reload_work']<=row['work']; p+=row['work']; assert (row['W'],row['P'])==(w,p)
        elif phase=='prepared_operation':
            assert (row['before_W'],row['before_P'])==(w,p)
            prior=session_work.get(row['session'],0); assert row['work']>=prior
            w+=row['work']-prior; session_work[row['session']]=row['work']; assert (row['W'],row['P'])==(w,p)
        elif phase=='query':
            queries+=1; assert (row['before_W'],row['before_P'])==(w,p)
            assert row['attempted'] and row['retained'] and not row['cancelled'] and not row['stale'] and row['error'] in (0,4)
            assert 0<row['work']<=step['work']; w+=row['work']; assert (row['W'],row['P'])==(w,p)
            assert sum(row[key] for key in s.PHASES)==row['work']
        elif phase=='state':
            assert (row['W'],row['P'])==(w,p) and row['W_limit']==c.W_LIMIT and row['P_limit']==c.P_LIMIT
            assert row['loci']==1 and row['RNG']==c.RNG and row['ready'] and row['retained']
        elif phase in ('budget','destroyed_budget','budget_before_query','budget_after_query'):
            assert row['limit']==g['role_caps'][s.ROLES.index(row['role'])]
            assert 0<=row['scratch']<=row['current']<=row['peak']<=row['limit'] and row['scratch_peak']<=row['peak']
            if phase=='destroyed_budget': assert not row['current']
        elif phase=='provider': assert not row['current']
        elif phase=='source_policy': assert not row['source_score_reused']
        assert w<=c.W_LIMIT and p<=c.P_LIMIT
    assert queries==(step['mode']=='query') and len(session_work)==len(step['sessions'])
    retired,done,destroyed=s.one(events,'retirement'),s.one(events,'phase_complete'),s.one(events,'destroyed')
    assert retired['owner_reset'] and retired['owned_usable'] and retired['owned_nodes']>0 and not retired['extra_score_calls']
    assert (retired['owned_leaves'],retired['owned_sites'],retired['owned_classes'])==(33039,29903,14966)
    assert done['query_calls']==(step['mode']=='query') and done['restore_only']==(step['mode']=='restore')
    assert done['prepared_sessions']==len(step['sessions']) and not done['acquisition_calls'] and not done['refinement_calls'] and not done['fork_calls'] and done['usable']
    assert destroyed['providers_zero'] and not destroyed['result']
    return dict(W=w,P=p,new_W=w-previous['header'][10],new_P=p-previous['header'][12])


def measured(base,legacy,prior373,closed375,closed,old,held,s,args,g,initial,previous,step,source,directory,forward,remaining,stage_final):
    source_pin=held.pin(source); tokens(step,directory/'request.tokens'); started=time.monotonic(); checker=os.fork()
    if checker==0:
        def interrupt(signum,frame): raise RuntimeError('native ended before the independent boundary gate')
        signal.signal(signal.SIGTERM,interrupt); status,label=1,'prepared'
        try:
            while not (directory/'prepared.ready').exists(): remaining(); time.sleep(.1)
            events=legacy.prefix_rows(directory/'native.stdout')
            prepared=c.archive(directory/'prepared.local',old,legacy,prior373,g,closed375,directory/'prepared.pb')
            c.preserved(initial,previous,prepared,old,s,'restore'); base.bind_whole(prepared,old,held); domain=base.metadata(events,held)
            for request in step['sessions']:
                assert closed375.target_part(prepared,request['members'])==request['part']
            if forward: assert held.same_bytes(directory/'prepared.local',forward/'prepared.local')
            s.write(directory/'prepared-gate.json',dict(status='EXACT_CURRENT_MEMBERS_PROTECTION_OLD_AND_PREPARED_HISTORY_BOUND',
                input_revision=prepared['value_header'][1],prepared_attempts=prepared['refinement']['prepared']['summary']['attempts']))
            remaining(); (directory/'allow-prepared').touch(exist_ok=False); label='boundary-001'
            while not (directory/'boundary-001.ready').exists(): remaining(); time.sleep(.1)
            events=legacy.prefix_rows(directory/'native.stdout')
            current=c.archive(directory/'final.local',old,legacy,prior373,g,closed375,directory/'boundary-001.pb')
            checked=None
            if step['mode']=='prepared': checked=c.validate_prepared(events,prepared,current,step,s)
            if step['mode']=='query': checked=closed375.validate_query(events,prepared,current,step,base,closed,s)
            adopted=bool(checked and (checked['adopted'] if step['mode']=='prepared' else checked['call']['adopted']))
            c.preserved(initial,prepared,current,old,s,step['mode'],adopted); binding=base.bind_whole(current,old,held)
            native=[r for r in events if r['phase']=='checkpoint'][-1]
            assert (native['source_TOTAL'],native['source_UA'])==current['header'][7:9]==(native['reload_TOTAL'],native['reload_UA'])
            qualification=old.qualify(held,directory/'boundary-001.pb',directory,
                'gain-full-domain' if adopted else 'stage-final-full-domain',current['header'][7:9],domain,remaining,native) if adopted or stage_final or step['mode']=='restore' else None
            if forward: assert held.same_bytes(directory/'final.local',forward/'final.local')
            result=dict(status='CURRENT_NATIVE_PREPARED_QUERY_OR_RESTORE_BOUND',adopted=adopted,checked=checked,binding=binding,qualification=qualification)
            s.write(directory/'checker-result.json',result); remaining(); (directory/'allow-boundary-001').touch(exist_ok=False); status=0
        except BaseException as exc:
            (directory/('refuse-'+label)).touch(exist_ok=False)
            s.write(directory/'checker-failure.json',dict(error=repr(exc),gate=label,no_retry_refill_or_refund=True))
        finally:
            s.write(directory/'checker-exit.json',dict(status=status,seconds=time.monotonic()-started)); os._exit(status)
    failure=result=None
    try: result=held.run(directory,'native',[args.adapter,source,directory,directory/'request.tokens',*g['role_caps']],remaining())
    except BaseException as exc: failure=exc
    finally:
        if failure is not None:
            try: os.kill(checker,signal.SIGTERM)
            except ProcessLookupError: pass
        _,status,usage=os.wait4(checker,0)
        s.write(directory/'checker.measurement.json',dict(exit_code=os.waitstatus_to_exitcode(status),wall_seconds=time.monotonic()-started,
            user_seconds=usage.ru_utime,system_seconds=usage.ru_stime,peak_rss_kib=usage.ru_maxrss,process_drained=True,
            input_blocks=usage.ru_inblock,output_blocks=usage.ru_oublock,
            scope='public-data gates plus fresh actually executed original-mask and separate four-state Sankoff qualifications'))
    if failure is not None: raise failure
    assert os.waitstatus_to_exitcode(status)==0 and held.pin(source)==source_pin
    return (*result,s.read(directory/'checker-result.json'))


def main():
    host_started=time.monotonic(); host_usage=resource.getrusage(resource.RUSAGE_SELF)
    parser=argparse.ArgumentParser(description=__doc__)
    for name in ('root','adapter','grant','closed369','compile-record','link-record'): parser.add_argument('--'+name,type=Path,required=True)
    parser.add_argument('--originals-commit',required=True); args=parser.parse_args(); assert not sys.flags.optimize
    pins=json.loads((HERE/'helper-pins.json').read_text()); support_item=pins['closed374_host']
    assert hashlib.sha256(Path(support_item['path']).read_bytes()).hexdigest()==support_item['sha256']
    spec=importlib.util.spec_from_file_location('science376_closed374',support_item['path']); s=importlib.util.module_from_spec(spec); spec.loader.exec_module(s)
    inputs,g=s.read(HERE/'public-inputs.json'),s.read(args.grant); p375=s.read(pins['closed375_pins']['path']); s.verify(pins['closed375_pins'])
    assert g['authorized_by']=='Root' and g['scope']=='SCIENCE376_PREPARED_REFINEMENT_STAGE'
    root=args.root.resolve(); assert str(root)==g['root'] and g['originals_commit']==args.originals_commit
    assert g['exclusive_native_reservation'] and g['native_builds_and_checkpoint_drained'] and g['normal_extra_P']==0
    integer(g['window_seconds'],1,18000); start=datetime.fromisoformat(g['window_start_utc']); assert start.tzinfo is not None
    assert start.timestamp()<=time.time(); deadline=start.timestamp()+g['window_seconds']
    def remaining():
        value=deadline-time.time(); assert value>0,'fixed inclusive scientific window expired'; return value
    remaining(); assert g['W_limit']==c.W_LIMIT and g['P_limit']==c.P_LIMIT
    assert g['source_first']['sha256']==inputs['source_first_sha256']; s.verify(g['source_first'])
    for key,name in (('public_inputs_sha256','public-inputs.json'),('helper_pins_sha256','helper-pins.json'),('checker_sha256','check_science376.py'),('host_sha256','run_science376.py')):
        assert g[key]==s.sha(HERE/name)
    assert str(args.adapter)==g['frozen_adapter_path'] and args.adapter.is_absolute() and s.sha(args.adapter)==g['adapter_sha256']
    assert str(args.compile_record)==g['compile_record']['path'] and str(args.link_record)==g['link_record']['path']; s.verify(g['compile_record']); s.verify(g['link_record'])
    assert len(g['role_caps'])==8 and all(type(n) is int and 0<n<=48<<30 for n in g['role_caps']) and sum(g['role_caps'])+75*(1<<28)<=48<<30
    integer(g['current_native_process_P_bound'],1,c.P_LIMIT); integer(g['reserve_after_process_W'],0,c.W_LIMIT); integer(g['reserve_after_process_P'],0,c.P_LIMIT)
    originals=committed(args.originals_commit)
    support=[s.verify(p) for p in pins['public_contracts']+pins['closed_originals']+p375['completed_originals']+p375['public_contracts']]
    support += [s.verify(p375[key]) for key in ('science371_host','science372_host','science373_host','science374_host')]
    support += [s.verify(inputs[key]) for key in ('parent_archive','parent_pb','original_MAT','original_reference')]
    assert s.sha(args.closed369)==p375['closed369_sha256']
    base=s.definitions(p375['science371_host'],'science376_closed371'); legacy=s.definitions(p375['science372_host'],'science376_closed372')
    prior373=s.definitions(p375['science373_host'],'science376_closed373'); closed375=s.definitions(pins['closed375_checker'],'science376_closed375')
    closed,old,held=base.helpers(args.closed369)
    assert s.sha(held.MAT)==inputs['original_MAT']['sha256'] and s.sha(held.REF)==inputs['original_reference']['sha256']
    initial=c.archive(inputs['parent_archive']['path'],old,legacy,prior373,g,closed375)
    assert initial['whole']==Path(inputs['parent_pb']['path']).read_bytes() and initial['header'][7:13]==(59879,2,c.W_LIMIT,c.W0,c.P_LIMIT,c.P0)
    assert initial['refinement']['prepared']['summary']['attempts']==0
    assert initial['refinement']['acquisition_trials']+initial['refinement']['summary']['candidates_scored']+initial['refinement']['summary']['seed_evaluations']==4369362
    previous_stage=recovery_parent=prior_unmatched_CONTROL=None
    assert not (g.get('previous_stage') and g.get('recovery_parent'))
    if g.get('previous_stage'):
        s.verify(g['previous_stage']); previous_stage=s.read(g['previous_stage']['path'])
        assert previous_stage['status']=='PREPARED_STAGE_QUALIFIED_LITERAL_CONTROL'
        assert previous_stage['window_start_utc']==g['window_start_utc'] and previous_stage['window_seconds']==g['window_seconds']
        assert previous_stage['campaign_initial_archive']==inputs['parent_archive']; parents=previous_stage['final_archives']
        prior_unmatched_CONTROL=previous_stage.get('prior_unmatched_CONTROL')
    elif g.get('recovery_parent'):
        s.verify(g['recovery_parent']); recovery_parent=s.read(g['recovery_parent']['path'])
        assert recovery_parent['status']=='FAILED_BEGIN_LITERAL_CONTROL_MATCHED_COSTS_PRESERVED'
        assert recovery_parent['native_success'] is False and recovery_parent['expected_native_exit']==1
        assert recovery_parent['CONTROL_literal'] and not recovery_parent['unknown_unreported_work']
        assert recovery_parent['failed_boundaries_independently_qualified'] and len(recovery_parent['executed_failed_boundary_qualifications'])==2
        assert recovery_parent['campaign_initial_archive']==inputs['parent_archive'] and recovery_parent['source_first']==g['source_first']
        assert recovery_parent['window_start_utc']==g['window_start_utc'] and recovery_parent['window_seconds']==g['window_seconds']
        assert recovery_parent['final_normal_fresh_restore_still_required'] and not recovery_parent['normal_fresh_restore_completed']
        parents=recovery_parent['final_archives']
        prior_unmatched_CONTROL=recovery_parent['prior_unmatched_CONTROL']
    else: parents={side:inputs['parent_archive'] for side in ('science1','science2')}
    assert g['parents']==parents and type(g['final_stage']) is bool
    if prior_unmatched_CONTROL:
        assert prior_unmatched_CONTROL['status']=='PRIOR_UNMATCHED_CONTROL_PATH_GEOMETRY_COST_PRESERVED'
        assert (prior_unmatched_CONTROL['new_W'],prior_unmatched_CONTROL['new_P'])==(9810328430,26294583795)
        assert prior_unmatched_CONTROL['CONTROL_literal'] is False and prior_unmatched_CONTROL['continuation_parent'] is False
    parent_policies={}
    for side,item in parents.items():
        parent=c.archive(item['path'],old,legacy,prior373,g,closed375)
        assert list(parent['refinement']['policy'])==g['expected_parent_old_refinement_policy']
        assert parent['epoch'][24]==g['expected_parent_local_trial_ceiling']
        if recovery_parent:
            assert (parent['header'][10],parent['header'][12])==(recovery_parent['W'],recovery_parent['P'])==(344321061272,514646420908)
            assert parent['refinement']['prepared']['summary']==recovery_parent['failed_prepared_summary']
            assert parent['refinement']['prepared']['last']==recovery_parent['failed_prepared_last']
        parent_policies[side]=dict(old_refinement_policy=list(parent['refinement']['policy']),
            saved_local_trial_ceiling=parent['epoch'][24],effective_prepared_trial_ceiling=parent['prepared_trial_ceiling'],
            joint_actual_trials=parent['joint_trials'],remaining_prepared_trials=parent['prepared_trial_ceiling']-parent['joint_trials'],
            W=parent['header'][10],P=parent['header'][12])
    assert 1<=len(g['steps'])<=8
    if not previous_stage and not recovery_parent:
        assert g['steps'][0]['mode']=='prepared' and g['steps'][0]['pilot']
    if g['final_stage']: assert g['steps'][-1]['mode']=='restore','final campaign stage requires an actual normal fresh-process restore'
    root.mkdir(parents=True,exist_ok=False)
    all_pins=support+[held.pin(p) for p in (args.grant,args.adapter,args.compile_record,args.link_record,args.closed369)]
    all_pins += [held.pin(HERE/name) for name in FILES]+[s.verify(g['source_first'])]+[s.verify(p) for p in parents.values()]
    if previous_stage: all_pins.append(s.verify(g['previous_stage']))
    if recovery_parent: all_pins.append(s.verify(g['recovery_parent']))
    if prior_unmatched_CONTROL:
        all_pins += [s.verify(prior_unmatched_CONTROL[key]) for key in ('admission','failure_record')]
        all_pins += [s.verify(item) for item in prior_unmatched_CONTROL['process_files'].values()]
    s.write(root/'admission.json',dict(originals=originals,grant=g,pins=all_pins,window_start_utc=g['window_start_utc'],
        absolute_deadline_utc=datetime.fromtimestamp(deadline,timezone.utc).isoformat(),remaining_seconds=remaining(),
        actual_public_parent_policies=parent_policies,
        one_trajectory_plus_literal_shadow=True,no_new_allowance_domain_or_trials=True,campaign_credit=False))
    forwards,finals,costs,qualifications,observations,actual_schedule={},{},{},[],[],[]
    for side in ('science1','science2'):
        source=Path(parents[side]['path']); previous=c.archive(source,old,legacy,prior373,g,closed375); start_w,start_p=previous['header'][10],previous['header'][12]
        for i,raw in enumerate(g['steps']):
            step=normalize(raw,previous,initial,closed375); name=f'{i+1:02d}-{step["mode"]}'; directory=root/side/name
            if step['mode']=='query' and previous['query_cells'][33] and previous['query_cells'][34] and previous['query_cells'][16]==previous['value_header'][1]:
                if side=='science1': actual_schedule.append(dict(step=i+1,mode='query_skipped_unchanged_closed_language'))
                else: assert actual_schedule[i]['mode']=='query_skipped_unchanged_closed_language'
                assert i+1<len(g['steps']),'a skipped unchanged closed query cannot supply the stage-final qualification'
                continue
            directory.mkdir(parents=True,exist_ok=False)
            try:
                maximum_new_W=sum(row['work'] for row in step['sessions']) if step['mode']=='prepared' else step['work'] if step['mode']=='query' else 0
                assert c.W_LIMIT-previous['header'][10]>=maximum_new_W+g['reserve_after_process_W']
                assert c.P_LIMIT-previous['header'][12]>=g['current_native_process_P_bound']+g['reserve_after_process_P']
                history=previous['refinement']; joint=history['acquisition_trials']+history['summary']['candidates_scored']+history['summary']['seed_evaluations']
                if step['mode']=='prepared': assert joint<previous['prepared_trial_ceiling']
                s.write(directory/'request.json',step)
                events,measurement,checked=measured(base,legacy,prior373,closed375,closed,old,held,s,args,g,initial,previous,step,source,directory,forwards.get(i),remaining,i+1==len(g['steps']))
                actual=ledger(events,previous,g,step,s); current=c.archive(directory/'final.local',old,legacy,prior373,g,closed375,directory/'final.pb')
                assert (actual['W'],actual['P'])==(current['header'][10],current['header'][12])
                assert actual['new_P']<=g['current_native_process_P_bound'],'actual P exceeded Root conservative process bound; preserve prefix and stop'
                assert held.same_bytes(directory/'final.pb',directory/'boundary-001.pb')
                assert (s.one(events,'retirement')['TOTAL'],s.one(events,'retirement')['UA'])==current['header'][7:9]
                assert s.summary(events,'final')==list(current['query_cells'][10:])
                if side=='science1':
                    forwards[i]=directory; actual_schedule.append(dict(step=i+1,mode=step['mode'],request=step))
                    if step['mode']=='prepared': observations.append(dict(step=i+1,prepared=checked['checked']))
                else:
                    assert actual_schedule[i]['mode']==step['mode']
                    for file in ('request.tokens','native.stdout','native.stderr','prepared.local','prepared.pb','final.local','final.pb','boundary-001.pb'):
                        assert held.same_bytes(directory/file,forwards[i]/file),('literal CONTROL mismatch',name,file)
                if checked['qualification']: qualifications.append(dict(arm=side,step=i+1,qualification=checked['qualification']))
                s.write(directory/'result.json',dict(status='OWNED_CURRENT_STEP_SAVED_AFTER_RETIREMENT',request=step,measurement=measurement,
                    ledger=actual,checker=checked,owned_payload=held.pin(directory/'final.pb'),native_whole_method='Fitch',campaign_credit=False))
                previous,source=current,directory/'final.local'; remaining()
            except BaseException as exc:
                native_started=(directory/'native.stdout').exists(); prefix=legacy.prefix_rows(directory/'native.stdout') if native_started else []
                s.write(directory/'failure.json',dict(status='STOP_PRESERVE_ACTUAL_PREFIX_AND_UNAPPLIED_COST_NO_RETRY_REFUND',error=repr(exc),
                    refused_before_native_process=not native_started,new_native_work_if_not_started=0 if not native_started else None,
                    source_pin=held.pin(source),reported_native_prefix=prefix,
                    unknown_unreported_work=native_started and not any(r.get('phase')=='destroyed' for r in prefix),
                    existing_owned_prefixes=[held.pin(p) for p in directory.glob('*.local')],campaign_credit=False)); raise
        finals[side]=held.pin(source); costs[side]=dict(new_W=previous['header'][10]-start_w,new_P=previous['header'][12]-start_p,
            campaign_new_W=previous['header'][10]-c.W0,campaign_new_P=previous['header'][12]-c.P0)
    assert held.same_bytes(finals['science1']['path'],finals['science2']['path'])
    assert all(held.pin(item['path'])==item for item in all_pins); remaining()
    final=c.archive(finals['science1']['path'],old,legacy,prior373,g,closed375); history=final['refinement']; q=final['query_cells']
    assert len([x for x in qualifications if x['step']==len(g['steps'])])==2
    host_finished=resource.getrusage(resource.RUSAGE_SELF)
    s.write(root/'result.json',dict(status='PREPARED_STAGE_QUALIFIED_LITERAL_CONTROL',campaign_initial_archive=inputs['parent_archive'],final_archives=finals,
        TOTAL=final['header'][7],UA=final['header'][8],target=59699,gap=max(0,final['header'][7]-59699),whole_gain=59879-final['header'][7],
        W=final['header'][10],P=final['header'][12],W_limit=c.W_LIMIT,P_limit=c.P_LIMIT,
        stage_physical_costs_by_arm=costs,inherited_campaign_W_once=c.W0,inherited_campaign_P_once=c.P0,
        campaign_new_physical_W_both_arms=sum(v['campaign_new_W'] for v in costs.values()),
        campaign_new_physical_P_both_arms=sum(v['campaign_new_P'] for v in costs.values()),
        prior_unmatched_CONTROL=prior_unmatched_CONTROL,
        campaign_new_physical_W_all_native_processes=sum(v['campaign_new_W'] for v in costs.values())+(prior_unmatched_CONTROL['new_W'] if prior_unmatched_CONTROL else 0),
        campaign_new_physical_P_all_native_processes=sum(v['campaign_new_P'] for v in costs.values())+(prior_unmatched_CONTROL['new_P'] if prior_unmatched_CONTROL else 0),
        host_control_measurement=dict(wall_seconds=time.monotonic()-host_started,
            user_seconds=host_finished.ru_utime-host_usage.ru_utime,system_seconds=host_finished.ru_stime-host_usage.ru_stime,
            input_blocks=host_finished.ru_inblock-host_usage.ru_inblock,output_blocks=host_finished.ru_oublock-host_usage.ru_oublock,
            peak_rss_kib=host_finished.ru_maxrss,scope='orchestrator self only; excludes separately measured native/checker/qualifier children; RSS is process lifetime peak'),
        previous_stage=g.get('previous_stage'),recovery_parent=g.get('recovery_parent'),prepared_observations_this_stage=observations,actual_schedule=actual_schedule,
        prepared_summary=history['prepared']['summary'],prepared_last=history['prepared']['last'],old_refinement_summary=history['summary'],
        joint_actual_trials=history['acquisition_trials']+history['summary']['candidates_scored']+history['summary']['seed_evaluations'],
        saved_local_refinement_policy=history['policy'],query_summary=q[10:],current_language_closed=bool(q[33] and q[34] and q[16]==final['value_header'][1]),
        saved_local_trial_ceiling=final['epoch'][24],effective_prepared_trial_ceiling=final['prepared_trial_ceiling'],
        normal_fresh_restore_completed=bool(g['steps'][-1]['mode']=='restore'),final_stage=g['final_stage'],
        executed_gain_and_stage_final_qualifications=qualifications,native_whole_method='Fitch',independent_whole_method='actually_executed_four_state_Sankoff',
        CONTROL_literal=True,CONTROL_discovery_credit=0,exact_live_key_diversity_credit=0,complete_semantic_survivors=True,
        global_optimum_claim=False,forced_gain=False,timing_win_claim=False,
        window_start_utc=g['window_start_utc'],window_seconds=g['window_seconds'],absolute_deadline_utc=datetime.fromtimestamp(deadline,timezone.utc).isoformat(),
        remaining_seconds=remaining(),campaign_credit=False))


if __name__=='__main__': main()
