#!/usr/bin/env python3
"""Root-only shared-prefix seal and literal V2 suffix stages.

The failed historical prefix is charged once. Two explicitly declared new
suffix arms restore its actual CP without a redundant presearch checkpoint.
"""
import argparse
from datetime import datetime,timezone
import importlib.util
import os
from pathlib import Path
import resource
import signal
import subprocess
import sys
import time

sys.dont_write_bytecode=True
HERE=Path(__file__).resolve().parent
def module(name,path):
    spec=importlib.util.spec_from_file_location(name,path); value=importlib.util.module_from_spec(spec); spec.loader.exec_module(value); return value
rec=module('science376v2_closed_recovery',HERE/'recover_science376.py')
r,c=rec.r,rec.c
v=module('science376v2_observers',HERE/'check_science376v2.py')
FILES=(*r.FILES,'adapter376v2.cpp','run_science376v2.py','check_science376v2.py','CONTRACT-v2.md','proposed-CMake-v2.cmake','V2-SOURCE-MANIFEST.sha256')


def committed(expected):
    repo=Path(subprocess.check_output(['git','-C',str(HERE),'rev-parse','--show-toplevel'],text=True).strip())
    assert subprocess.check_output(['git','-C',str(repo),'rev-parse','HEAD'],text=True).strip()==expected
    for name in FILES:
        path=HERE/name
        assert subprocess.check_output(['git','-C',str(repo),'cat-file','blob',expected+':'+path.relative_to(repo).as_posix()])==path.read_bytes()
    return dict(commit=expected,files=[str(HERE/name) for name in FILES])


def add_pin(pins,s,item): pins.append(s.verify(item)); return item


def control_measurement(args):
    now=resource.getrusage(resource.RUSAGE_SELF); before=args.host_usage
    return dict(wall_seconds=time.monotonic()-args.host_started,user_seconds=now.ru_utime-before.ru_utime,system_seconds=now.ru_stime-before.ru_stime,
                input_blocks=now.ru_inblock-before.ru_inblock,output_blocks=now.ru_oublock-before.ru_oublock,
                peak_rss_kib=now.ru_maxrss,scope='V2 host self only; child/qualifier measurements separate; RSS is lifetime peak')


def qualification_receipt(g,s,held,base,events,failed,root,pins):
    add_pin(pins,s,g['parent_qualification']); receipt=s.read(g['parent_qualification']['path'])
    assert receipt['status']=='ACTUAL_FAILED_PILOT_PARENT_FRESH_MASK_AND_FOURSTATE_QUALIFIED'
    assert receipt['parent_checkpoint']==g['failed_pilot_files']['final_archive'] and receipt['owned_payload']==g['failed_pilot_files']['boundary_pb']
    assert receipt['actual_native_measurement']==g['failed_pilot_files']['native_measurement']
    assert (receipt['W'],receipt['P'],receipt['TOTAL'],receipt['UA'])==(v.FORK_W,v.FORK_P,59879,2)
    assert receipt['native_failure_unchanged'] and not receipt['owned_finish_receipt'] and not receipt['normal_final_restore_completed'] and not receipt['discovery_credit']
    assert receipt['window_start_utc']==g['window_start_utc'] and receipt['window_seconds']==g['window_seconds']
    for key in ('parent_checkpoint','owned_payload','actual_native_measurement','source_grant','closed_qualifier_host','Root_orchestration'): add_pin(pins,s,receipt[key])
    assert s.read(receipt['source_grant']['path'])==s.read(g['failed_pilot_admission']['path'])['grant']
    assert datetime.fromisoformat(receipt['window_start_utc'])<=datetime.fromisoformat(receipt['started_utc'])<=datetime.fromisoformat(receipt['completed_utc'])
    assert datetime.fromisoformat(receipt['completed_utc']).timestamp()<=datetime.fromisoformat(rec.WINDOW_START).timestamp()+rec.WINDOW_SECONDS
    q=receipt['qualification']; assert q['payload']==receipt['owned_payload']
    assert q['P_charged_current_native_reload']==[row for row in events if row['phase']=='checkpoint'][-1]
    score=q['score']; assert score['status']=='PASS' and score['method']=='independent_four_state_sankoff_raw_allele_masks'
    assert (score['leaves'],score['sites'],score['allowed_masks'],score['total'],score['ua'])==(33039,29903,987965217,59879,2)
    assert sum(score['mask_histogram'])==987965217 and not score['mask_histogram'][0]
    add_pin(pins,s,q['vector'])
    for key in ('original_observations','independent_fourstate'):
        measured=q[key]; assert measured['exit_code']==0 and not measured['hard_timeout'] and measured['process_group_drained']
        add_pin(pins,s,measured['stdout']); add_pin(pins,s,measured['stderr'])
    assert q['original_observations']['argv'][-1]==q['payload']['path'] and q['independent_fourstate']['argv'][1:]==[q['payload']['path'],q['vector']['path']]
    observations=[r.json.loads(Path(q['original_observations']['stdout']['path']).read_text())]
    assert len(observations)==1 and observations[0]['status']=='PASS' and len(observations[0]['outputs'])==1
    output=observations[0]['outputs'][0]
    assert output['path']==q['payload']['path'] and output['exact_sparse_rows_equal']
    assert (output['leaves'],output['reference_sites'],output['implied_leaf_site_masks'])==(33039,29903,987965217)
    scores=[r.json.loads(Path(q['independent_fourstate']['stdout']['path']).read_text())]
    assert scores==[score]
    mapped=held.vectors(Path(q['vector']['path']),base.metadata(events,held),root/'qualified-parent.weighted.tsv')
    assert mapped==q['mapped'] and (mapped['total'],mapped['ua'],mapped['sites'],mapped['classes'])==(59879,2,29903,14966)
    assert failed['whole']==Path(q['payload']['path']).read_bytes()
    weighted=held.pin(root/'qualified-parent.weighted.tsv'); pins.append(weighted)
    return dict(record=g['parent_qualification'],qualification=q,rechecked_mapping=mapped,rechecked_weighted=weighted,qualification_executed_once=True,scoring_repeated_by_seal=False)


def seal_prefix(args,g,s,inputs,support,base,legacy,prior373,closed375,old,held,remaining,originals):
    pins=list(support)
    for key in ('recovery_result','recovery_admission','failed_pilot_admission','failed_pilot_adapter'): add_pin(pins,s,g[key])
    recovery=s.read(g['recovery_result']['path']); recovery_admission=s.read(g['recovery_admission']['path']); recovery_grant=recovery_admission['grant']
    assert recovery['status']=='FAILED_BEGIN_LITERAL_CONTROL_MATCHED_COSTS_PRESERVED' and recovery['CONTROL_literal'] and recovery['failed_boundaries_independently_qualified']
    assert recovery['campaign_initial_archive']==inputs['parent_archive'] and recovery['window_start_utc']==g['window_start_utc'] and recovery['window_seconds']==g['window_seconds']
    assert recovery['campaign_new_physical_W_all_native_processes']==29430985290 and recovery['campaign_new_physical_P_all_native_processes']==78883751385
    assert g['role_caps']==recovery_grant['role_caps']
    source=c.archive(inputs['parent_archive']['path'],old,legacy,prior373,g,closed375)
    old_files=recovery_grant['failed_science1_files']; prior_files=recovery['prior_unmatched_CONTROL']['process_files']
    control_directory=Path(recovery['final_archives']['science2']['path']).parent
    control_files={key:held.pin(control_directory/name) for key,name in (
        ('request_json','request.json'),('request_tokens','request.tokens'),('native_stdout','native.stdout'),('native_stderr','native.stderr'),
        ('prepared_archive','prepared.local'),('prepared_pb','prepared.pb'),('final_archive','final.local'),('boundary_pb','boundary-001.pb'),('native_measurement','native.measurement.json'))}
    records=[]
    for label,files in (('original_failed_begin',old_files),('unmatched_old_CONTROL',prior_files),('literal_old_CONTROL',control_files)):
        for item in files.values(): add_pin(pins,s,item)
        events=legacy.prefix_rows(Path(files['native_stdout']['path'])); prepared=c.archive(files['prepared_archive']['path'],old,legacy,prior373,g,closed375)
        output=c.archive(files['final_archive']['path'],old,legacy,prior373,g,closed375)
        classification=c.validate_failed_begin(events,source,prepared,output,s.read(files['request_json']['path']),g,s,True)
        measurement=s.read(files['native_measurement']['path']); assert measurement['exit_code']==1 and not measurement['hard_timeout'] and measurement['process_group_drained']
        assert measurement['stdout']==files['native_stdout'] and measurement['stderr']==files['native_stderr']
        records.append(dict(label=label,input_archive=inputs['parent_archive'],output_archive=files['final_archive'],
            native_measurement=files['native_measurement'],native_stdout=files['native_stdout'],native_stderr=files['native_stderr'],
            new_W=classification['new_W'],new_P=classification['new_P'],native_success=False))
    assert held.same_bytes(old_files['native_stdout']['path'],control_files['native_stdout']['path'])
    assert not held.same_bytes(old_files['native_stdout']['path'],prior_files['native_stdout']['path'])
    files=g['failed_pilot_files']; assert set(files)==set(rec.FAILED_FILES)
    for item in files.values(): add_pin(pins,s,item)
    admission=s.read(g['failed_pilot_admission']['path']); pilot_grant=admission['grant']
    assert pilot_grant['scope']=='SCIENCE376_PREPARED_REFINEMENT_STAGE' and pilot_grant['recovery_parent']==g['recovery_result']
    assert pilot_grant['window_start_utc']==g['window_start_utc'] and pilot_grant['window_seconds']==g['window_seconds']
    assert pilot_grant['source_first']==g['source_first'] and pilot_grant['role_caps']==g['role_caps']
    assert pilot_grant['parents']==recovery['final_archives']
    assert g['failed_pilot_adapter']['path']==pilot_grant['frozen_adapter_path'] and g['failed_pilot_adapter']['sha256']==pilot_grant['adapter_sha256']
    parent=c.archive(pilot_grant['parents']['science1']['path'],old,legacy,prior373,g,closed375)
    prepared=c.archive(files['prepared_archive']['path'],old,legacy,prior373,g,closed375)
    failed=c.archive(files['final_archive']['path'],old,legacy,prior373,g,closed375)
    request=s.read(files['request_json']['path']); assert request==r.normalize(pilot_grant['steps'][0],parent,parent,closed375)
    events=legacy.prefix_rows(Path(files['native_stdout']['path']))
    classification=v.failed_pilot(events,parent,prepared,failed,request,g,s)
    measurement=s.read(files['native_measurement']['path']); assert measurement['exit_code']==1 and not measurement['hard_timeout'] and measurement['process_group_drained']
    assert measurement['stdout']==files['native_stdout'] and measurement['stderr']==files['native_stderr']
    assert measurement['argv']==[g['failed_pilot_adapter']['path'],pilot_grant['parents']['science1']['path'],str(Path(files['native_stdout']['path']).parent),files['request_tokens']['path'],*map(str,g['role_caps'])]
    records.append(dict(label='failed_R2_pilot',input_archive=pilot_grant['parents']['science1'],output_archive=files['final_archive'],
        native_measurement=files['native_measurement'],native_stdout=files['native_stdout'],native_stderr=files['native_stderr'],
        new_W=classification['new_W'],new_P=classification['new_P'],native_success=False))
    assert len(records)==4 and sum(item['new_W'] for item in records)==v.PREFIX_W and sum(item['new_P'] for item in records)==v.PREFIX_P
    assert failed['whole']==Path(files['boundary_pb']['path']).read_bytes() and prepared['whole']==Path(files['prepared_pb']['path']).read_bytes()
    root=args.root.resolve(); root.mkdir(parents=True,exist_ok=False)
    qualification=qualification_receipt(g,s,held,base,events,failed,root,pins)
    for item in pins: s.verify(item)
    remaining()
    s.write(root/'result.json',dict(status='FAILED_PILOT_SHARED_PREFIX_QUALIFIED_FOR_EXPLICIT_SUFFIX_FORK',originals=originals,
        fork_declared_by='Root',fork_archive=files['final_archive'],fork_payload=files['boundary_pb'],campaign_initial_archive=inputs['parent_archive'],
        native_success=False,owned_finish_receipt=False,normal_final_restore_completed=False,final_normal_restore_required=True,
        fork_W=v.FORK_W,fork_P=v.FORK_P,TOTAL=59879,UA=2,revision=25,values=188,joint_trials=4560126,acquisition_base=1992768,
        baseline_W_once=c.W0,baseline_P_once=c.P0,shared_physical_prefix_W=v.PREFIX_W,shared_physical_prefix_P=v.PREFIX_P,
        actual_past_native_processes=records,cold_controls=classification['cold_controls'],original_warm_request=classification['original_warm_request'],
        failed_pilot_classification=classification,qualification=qualification,pins=pins,
        host_control_measurement=control_measurement(args),physical_prefix_scope='four actual domain-adapter W/P process marginals; independent qualifiers/control measurements separate',
        historical_cold_prefix_occurrences=1,historical_cold_prefix_replayed=False,cross_process_owner_identity_claim=False,
        source_first=g['source_first'],window_start_utc=g['window_start_utc'],window_seconds=g['window_seconds'],
        absolute_deadline_utc=datetime.fromtimestamp(rec.datetime.fromisoformat(rec.WINDOW_START).timestamp()+rec.WINDOW_SECONDS,timezone.utc).isoformat(),
        remaining_seconds=remaining(),campaign_credit=False,discovery_credit=0))


def measured(args,g,s,base,legacy,prior373,closed375,closed,old,held,source,step,directory,prefix,remaining):
    r.tokens(step,directory/'request.tokens'); started=time.monotonic(); checker=os.fork()
    if checker==0:
        def interrupt(signum,frame): raise RuntimeError('V2 native ended before its independent boundary gate')
        signal.signal(signal.SIGTERM,interrupt); status,label=1,'restored'
        try:
            while not (directory/'restored.ready').exists(): remaining(); time.sleep(.1)
            events=legacy.prefix_rows(directory/'native.stdout'); gate=v.restored_gate(events,source,s)
            base.bind_whole(source,old,held); domain=base.metadata(events,held)
            s.write(directory/'restored-gate.json',gate); remaining(); (directory/'allow-restored').touch(exist_ok=False); label='boundary-001'
            while not (directory/'boundary-001.ready').exists(): remaining(); time.sleep(.1)
            events=legacy.prefix_rows(directory/'native.stdout'); current=c.archive(directory/'final.local',old,legacy,prior373,g,closed375,directory/'boundary-001.pb')
            checked=None
            if step['mode']=='prepared':
                checked=v.prepared(events,source,current,step,s)
                comparison=c.pilot_comparison(prefix['cold_controls']+checked['sessions'])
                comparison.update(kind='historical_cold_prefix_vs_new_warm_suffix_same_immutable_carrier',historical_cold_prefix_replayed=False,cross_process_owner_identity_claim=False)
                checked['historical_cold_comparison']=comparison
            if step['mode']=='query': checked=closed375.validate_query(events,source,current,step,base,closed,s)
            adopted=bool(checked and (checked['adopted'] if step['mode']=='prepared' else checked['call']['adopted']))
            c.preserved(source,source,current,old,s,step['mode'],adopted); binding=base.bind_whole(current,old,held)
            native=[row for row in events if row['phase']=='checkpoint']; assert len(native)==1; native=native[0]
            assert (native['source_TOTAL'],native['source_UA'])==current['header'][7:9]==(native['reload_TOTAL'],native['reload_UA'])
            qualification=old.qualify(held,directory/'boundary-001.pb',directory,'v2-gain' if adopted else 'v2-stage-final',current['header'][7:9],domain,remaining,native)
            s.write(directory/'checker-result.json',dict(status='V2_ACTUAL_FINAL_CP_FRESHLY_QUALIFIED',checked=checked,adopted=adopted,binding=binding,qualification=qualification,presearch_snapshot_created=False))
            remaining(); (directory/'allow-boundary-001').touch(exist_ok=False); status=0
        except BaseException as exc:
            (directory/('refuse-'+label)).touch(exist_ok=False); s.write(directory/'checker-failure.json',dict(error=repr(exc),gate=label,no_retry_refund_or_reset=True))
        finally:
            s.write(directory/'checker-exit.json',dict(status=status,seconds=time.monotonic()-started)); os._exit(status)
    failure=result=None
    try: result=held.run(directory,'native',[args.adapter,g['_source_path'],directory,directory/'request.tokens',*g['role_caps']],remaining())
    except BaseException as exc: failure=exc
    finally:
        if failure is not None:
            try: os.kill(checker,signal.SIGTERM)
            except ProcessLookupError: pass
        _,status,usage=os.wait4(checker,0)
        s.write(directory/'checker.measurement.json',dict(exit_code=os.waitstatus_to_exitcode(status),wall_seconds=time.monotonic()-started,
            user_seconds=usage.ru_utime,system_seconds=usage.ru_stime,peak_rss_kib=usage.ru_maxrss,input_blocks=usage.ru_inblock,output_blocks=usage.ru_oublock,
            process_drained=True,scope='public restore/final gates plus separately recorded actually executed mask and four-state qualifiers'))
    if failure is not None: raise failure
    assert os.waitstatus_to_exitcode(status)==0
    return (*result,s.read(directory/'checker-result.json'))


def suffix_stage(args,g,s,inputs,support,base,legacy,prior373,closed375,closed,old,held,remaining,originals):
    assert not (g.get('shared_prefix') and g.get('previous_stage'))
    previous=None
    if g.get('shared_prefix'):
        s.verify(g['shared_prefix']); prefix=s.read(g['shared_prefix']['path']); prefix_pin=g['shared_prefix']
        parents={side:prefix['fork_archive'] for side in ('science1','science2')}
    else:
        s.verify(g['previous_stage']); previous=s.read(g['previous_stage']['path']); assert previous['status']=='V2_SUFFIX_STAGE_QUALIFIED_LITERAL_CONTROL'
        prefix_pin=previous['shared_prefix']; s.verify(prefix_pin); prefix=s.read(prefix_pin['path']); parents=previous['final_archives']
    assert prefix['status']=='FAILED_PILOT_SHARED_PREFIX_QUALIFIED_FOR_EXPLICIT_SUFFIX_FORK' and prefix['fork_declared_by']=='Root'
    assert prefix['campaign_initial_archive']==inputs['parent_archive'] and prefix['source_first']==g['source_first']
    assert prefix['window_start_utc']==g['window_start_utc'] and prefix['window_seconds']==g['window_seconds']
    assert (prefix['fork_W'],prefix['fork_P'],prefix['shared_physical_prefix_W'],prefix['shared_physical_prefix_P'])==(v.FORK_W,v.FORK_P,v.PREFIX_W,v.PREFIX_P)
    if previous: assert previous['window_start_utc']==g['window_start_utc'] and previous['window_seconds']==g['window_seconds']
    if previous: assert not previous['final_stage'],'a completed final suffix stage cannot schedule more work'
    assert g['parents']==parents and len(g['steps'])==1 and type(g['final_stage']) is bool
    assert args.adapter and args.compile_record and args.link_record
    assert str(args.adapter)==g['frozen_adapter_path'] and args.adapter.is_absolute() and s.sha(args.adapter)==g['adapter_sha256']
    assert str(args.compile_record)==g['compile_record']['path'] and str(args.link_record)==g['link_record']['path']
    pins=list(support)+[s.verify(g[key]) for key in ('compile_record','link_record')]+[held.pin(args.adapter),s.verify(prefix_pin)]
    if previous: pins.append(s.verify(g['previous_stage']))
    pins += [s.verify(item) for item in prefix['pins']]
    pins += [s.verify(item) for item in parents.values()]
    fork=c.archive(prefix['fork_archive']['path'],old,legacy,prior373,g,closed375)
    assert (fork['header'][10],fork['header'][12])==(v.FORK_W,v.FORK_P)
    root=args.root.resolve(); root.mkdir(parents=True,exist_ok=False)
    s.write(root/'admission.json',dict(originals=originals,grant=g,shared_prefix=prefix_pin,pins=pins,explicit_Root_suffix_fork=True,presearch_checkpoint_calls=0))
    finals,costs,forward,checks,actual_step={},{},None,[],None
    for side in ('science1','science2'):
        source=c.archive(parents[side]['path'],old,legacy,prior373,g,closed375); step=r.normalize(g['steps'][0],source,fork,closed375)
        assert not step['pilot']
        if not previous:
            assert step['mode']=='prepared' and len(step['sessions'])==1 and step['sessions'][0]==prefix['original_warm_request']
        else: assert step['mode'] in ('query','restore')
        if step['mode']=='query':
            q=source['query_cells']; assert not (q[33] and q[34] and q[16]==source['value_header'][1]),'unchanged closed query unavailable; no native process authorized by this row'
        if g['final_stage']: assert step['mode']=='restore'
        maximum_W=sum(row['work'] for row in step['sessions']) if step['mode']=='prepared' else step['work'] if step['mode']=='query' else 0
        if step['mode']=='prepared': assert source['joint_trials']<source['prepared_trial_ceiling']
        assert c.W_LIMIT-source['header'][10]>=maximum_W+g['reserve_after_process_W']
        assert c.P_LIMIT-source['header'][12]>=g['current_native_process_P_bound']+g['reserve_after_process_P']
        name='01-'+step['mode']; directory=root/side/name; directory.mkdir(parents=True,exist_ok=False)
        assert len(str(root/'science1'/name).encode('utf-8'))==len(str(root/'science2'/name).encode('utf-8'))
        assert len(parents['science1']['path'].encode('utf-8'))==len(parents['science2']['path'].encode('utf-8'))
        s.write(directory/'request.json',step); call_grant=dict(g,_source_path=parents[side]['path'])
        try:
            events,measurement,checked=measured(args,call_grant,s,base,legacy,prior373,closed375,closed,old,held,source,step,directory,prefix,remaining)
            ledger=v.ledger(events,source,g,step,s,r.ledger); current=c.archive(directory/'final.local',old,legacy,prior373,g,closed375,directory/'final.pb')
            assert (ledger['W'],ledger['P'])==(current['header'][10],current['header'][12]) and ledger['new_P']<=g['current_native_process_P_bound']
            assert not (directory/'prepared.local').exists() and not (directory/'prepared.pb').exists()
            assert held.same_bytes(directory/'final.pb',directory/'boundary-001.pb')
            assert s.summary(events,'final')==list(current['query_cells'][10:])
            if forward:
                for file in ('request.json','request.tokens','native.stdout','native.stderr','final.local','boundary-001.pb','final.pb'):
                    assert held.same_bytes(directory/file,forward/file),('V2 literal CONTROL mismatch',file)
            else: forward=directory; actual_step=step
            s.write(directory/'result.json',dict(status='V2_OWNED_SUFFIX_CP_SAVED_QUALIFIED',measurement=measurement,ledger=ledger,checker=checked,campaign_credit=False))
            finals[side]=held.pin(directory/'final.local'); costs[side]=dict(stage_new_W=ledger['new_W'],stage_new_P=ledger['new_P'],
                suffix_W=current['header'][10]-v.FORK_W,suffix_P=current['header'][12]-v.FORK_P)
            checks.append(dict(arm=side,checker=checked)); remaining()
        except BaseException as exc:
            raw=legacy.prefix_rows(directory/'native.stdout') if (directory/'native.stdout').exists() else []
            s.write(directory/'failure.json',dict(status='V2_STOP_KEEP_ACTUAL_PREFIX_NO_RETRY_REFUND_OR_RESET',error=repr(exc),source=parents[side],reported_native_prefix=raw,
                unknown_unreported_work=(directory/'native.stdout').exists() and not c.rows(raw,'destroyed'),shared_prefix=prefix_pin,campaign_credit=False)); raise
    assert held.same_bytes(finals['science1']['path'],finals['science2']['path']) and all(held.pin(item['path'])==item for item in pins)
    final=c.archive(finals['science1']['path'],old,legacy,prior373,g,closed375)
    s.write(root/'result.json',dict(status='V2_SUFFIX_STAGE_QUALIFIED_LITERAL_CONTROL',originals=originals,shared_prefix=prefix_pin,previous_stage=g.get('previous_stage'),
        final_archives=finals,actual_step=actual_step,TOTAL=final['header'][7],UA=final['header'][8],W=final['header'][10],P=final['header'][12],
        W_limit=c.W_LIMIT,P_limit=c.P_LIMIT,W_remaining=c.W_LIMIT-final['header'][10],P_remaining=c.P_LIMIT-final['header'][12],
        prepared_summary=final['refinement']['prepared']['summary'],prepared_last=final['refinement']['prepared']['last'],joint_trials=final['joint_trials'],
        query_summary=final['query_cells'][10:],current_language_closed=bool(final['query_cells'][33] and final['query_cells'][34] and final['query_cells'][16]==final['value_header'][1]),
        target=59699,gap=max(0,final['header'][7]-59699),whole_gain=59879-final['header'][7],fork_W=v.FORK_W,fork_P=v.FORK_P,
        campaign_baseline_W_once=c.W0,campaign_baseline_P_once=c.P0,shared_physical_prefix_W_once=v.PREFIX_W,shared_physical_prefix_P_once=v.PREFIX_P,
        suffix_costs_by_arm=costs,two_suffix_arms_new_W=sum(item['suffix_W'] for item in costs.values()),two_suffix_arms_new_P=sum(item['suffix_P'] for item in costs.values()),
        all_native_process_new_W=v.PREFIX_W+sum(item['suffix_W'] for item in costs.values()),all_native_process_new_P=v.PREFIX_P+sum(item['suffix_P'] for item in costs.values()),
        physical_prefix_scope='four actual historical domain-adapter marginals once plus each actual new suffix difference from the fork; independent qualifier/control measurements separate',
        host_control_measurement=control_measurement(args),
        shared_prefix_counted_once=True,historical_cold_prefix_replayed=False,cross_process_owner_identity_claim=False,
        executed_final_qualifications=checks,CONTROL_literal=True,CONTROL_discovery_credit=0,presearch_checkpoint_calls=0,
        normal_final_restore_completed=actual_step['mode']=='restore',final_stage=g['final_stage'],
        window_start_utc=g['window_start_utc'],window_seconds=g['window_seconds'],remaining_seconds=remaining(),campaign_credit=False))


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--mode',choices=('seal-prefix','stage'),required=True)
    for name in ('root','grant','closed369'): parser.add_argument('--'+name,type=Path,required=True)
    for name in ('adapter','compile-record','link-record'): parser.add_argument('--'+name,type=Path)
    parser.add_argument('--originals-commit',required=True); args=parser.parse_args(); assert not sys.flags.optimize
    args.host_started=time.monotonic(); args.host_usage=resource.getrusage(resource.RUSAGE_SELF)
    g=r.json.loads(args.grant.read_text()); s,inputs,support,base,legacy,prior373,closed375,old,held=rec.load_support(args,g)
    assert g['authorized_by']=='Root' and g['scope']==('SCIENCE376_SHARED_PREFIX_SEAL' if args.mode=='seal-prefix' else 'SCIENCE376_SUFFIX_STAGE_V2')
    assert str(args.root.resolve())==g['root'] and g['originals_commit']==args.originals_commit
    originals=committed(args.originals_commit)
    assert g['W_limit']==c.W_LIMIT and g['P_limit']==c.P_LIMIT and g['normal_extra_P']==0
    assert g['exclusive_native_reservation'] and g['native_builds_and_checkpoint_drained']
    assert datetime.fromisoformat(g['window_start_utc'])==datetime.fromisoformat(rec.WINDOW_START) and g['window_seconds']==rec.WINDOW_SECONDS
    deadline=datetime.fromisoformat(rec.WINDOW_START).timestamp()+rec.WINDOW_SECONDS
    def remaining():
        value=deadline-time.time(); assert value>0,'original inclusive window expired'; return value
    remaining()
    for key,name in (('host_sha256','run_science376v2.py'),('checker_sha256','check_science376v2.py'),('adapter_source_sha256','adapter376v2.cpp'),('v2_manifest_sha256','V2-SOURCE-MANIFEST.sha256')): assert g[key]==s.sha(HERE/name)
    assert g['source_first']['sha256']==inputs['source_first_sha256']; support.append(s.verify(g['source_first']))
    assert len(g['role_caps'])==8 and all(type(n) is int and 0<n<=48<<30 for n in g['role_caps']) and sum(g['role_caps'])+75*(1<<28)<=48<<30
    support += [held.pin(args.grant),held.pin(args.closed369)]+[held.pin(HERE/name) for name in FILES]
    if args.mode=='seal-prefix': seal_prefix(args,g,s,inputs,support,base,legacy,prior373,closed375,old,held,remaining,originals)
    else:
        r.integer(g['current_native_process_P_bound'],1,c.P_LIMIT); r.integer(g['reserve_after_process_W'],0,c.W_LIMIT); r.integer(g['reserve_after_process_P'],0,c.P_LIMIT)
        closed,_,_=base.helpers(args.closed369)
        suffix_stage(args,g,s,inputs,support,base,legacy,prior373,closed375,closed,old,held,remaining,originals)


if __name__=='__main__': main()
