#!/usr/bin/env python3
"""Root-only five-process seal, compound recalibration/query and real restore.

All V1/V2 files remain closed. V3 preserves exact numerical equality and every
actual warm/final checkpoint qualifier, within the unchanged owner allowances.
"""
import argparse
from datetime import datetime,timezone
import os
from pathlib import Path
import resource
import signal
import subprocess
import sys
import time

sys.dont_write_bytecode=True
HERE=Path(__file__).resolve().parent
import importlib.util
def module(name,path):
    spec=importlib.util.spec_from_file_location(name,path); value=importlib.util.module_from_spec(spec); spec.loader.exec_module(value); return value
h=module('science376v3_closed_v2_host',HERE/'run_science376v2.py')
r,c,rec=h.r,h.c,h.rec
v=module('science376v3_observers',HERE/'check_science376v3.py')
FILES=(*h.FILES,'adapter376v3.cpp','run_science376v3.py','check_science376v3.py','CONTRACT-v3.md','proposed-CMake-v3.cmake','V3-SOURCE-MANIFEST.sha256')
WARM_FILES=('request_json','request_tokens','native_stdout','native_stderr','final_archive','boundary_pb',
            'native_measurement','checker_measurement','checker_failure','failure_record')


def committed(expected):
    repo=Path(subprocess.check_output(['git','-C',str(HERE),'rev-parse','--show-toplevel'],text=True).strip())
    assert subprocess.check_output(['git','-C',str(repo),'rev-parse','HEAD'],text=True).strip()==expected
    for name in FILES:
        path=HERE/name
        assert subprocess.check_output(['git','-C',str(repo),'cat-file','blob',expected+':'+path.relative_to(repo).as_posix()])==path.read_bytes()
    return dict(commit=expected,files=[str(HERE/name) for name in FILES])


def verify_parent_qualification(args,g,s,base,held,events,current,root,pins):
    h.add_pin(pins,s,g['parent_qualification']); receipt=s.read(g['parent_qualification']['path'])
    files=g['failed_warm_files']
    assert receipt['status']=='ACTUAL_FAILED_WARM_PARENT_FRESH_MASK_AND_FOURSTATE_QUALIFIED'
    assert receipt['parent_checkpoint']==files['final_archive'] and receipt['owned_payload']==files['boundary_pb'] and receipt['actual_native_measurement']==files['native_measurement']
    assert (receipt['W'],receipt['P'],receipt['TOTAL'],receipt['UA'])==(v.FORK_W,v.FORK_P,59879,2)
    assert receipt['native_failure_unchanged'] and not receipt['owned_finish_receipt'] and not receipt['normal_final_restore_completed'] and not receipt['discovery_credit']
    assert receipt['window_start_utc']==g['window_start_utc'] and receipt['window_seconds']==g['window_seconds']
    for key in ('parent_checkpoint','owned_payload','actual_native_measurement','source_grant','closed_qualifier_host','Root_orchestration'): h.add_pin(pins,s,receipt[key])
    assert s.read(receipt['source_grant']['path'])==s.read(g['failed_warm_admission']['path'])['grant']
    assert datetime.fromisoformat(receipt['window_start_utc'])<=datetime.fromisoformat(receipt['started_utc'])<=datetime.fromisoformat(receipt['completed_utc'])
    assert datetime.fromisoformat(receipt['completed_utc']).timestamp()<=datetime.fromisoformat(rec.WINDOW_START).timestamp()+rec.WINDOW_SECONDS
    q=receipt['qualification']; assert q['payload']==receipt['owned_payload']
    assert q['P_charged_current_native_reload']==[row for row in events if row['phase']=='checkpoint'][-1]
    score=q['score']; assert score['status']=='PASS' and score['method']=='independent_four_state_sankoff_raw_allele_masks'
    assert (score['leaves'],score['sites'],score['allowed_masks'],score['total'],score['ua'])==(33039,29903,987965217,59879,2)
    assert sum(score['mask_histogram'])==987965217 and not score['mask_histogram'][0]
    h.add_pin(pins,s,q['vector'])
    for key in ('original_observations','independent_fourstate'):
        measured=q[key]; assert measured['exit_code']==0 and not measured['hard_timeout'] and measured['process_group_drained']
        h.add_pin(pins,s,measured['stdout']); h.add_pin(pins,s,measured['stderr'])
    assert q['original_observations']['argv'][-1]==q['payload']['path'] and q['independent_fourstate']['argv'][1:]==[q['payload']['path'],q['vector']['path']]
    observation=r.json.loads(Path(q['original_observations']['stdout']['path']).read_text())
    assert observation['status']=='PASS' and len(observation['outputs'])==1
    output=observation['outputs'][0]; assert output['path']==q['payload']['path'] and output['exact_sparse_rows_equal']
    assert (output['leaves'],output['reference_sites'],output['implied_leaf_site_masks'])==(33039,29903,987965217)
    assert r.json.loads(Path(q['independent_fourstate']['stdout']['path']).read_text())==score
    mapped=held.vectors(Path(q['vector']['path']),base.metadata(events,held),root/'qualified-parent.weighted.tsv')
    assert mapped==q['mapped'] and (mapped['total'],mapped['ua'],mapped['sites'],mapped['classes'])==(59879,2,29903,14966)
    assert current['whole']==Path(q['payload']['path']).read_bytes()
    weighted=held.pin(root/'qualified-parent.weighted.tsv'); pins.append(weighted)
    return dict(record=g['parent_qualification'],qualification=q,rechecked_mapping=mapped,rechecked_weighted=weighted,qualification_executed_once=True,scoring_repeated_by_seal=False)


def seal_prefix(args,g,s,inputs,support,base,legacy,prior373,closed375,old,held,remaining,originals):
    pins=list(support)
    for key in ('previous_shared_prefix','failed_warm_admission','failed_warm_adapter'): h.add_pin(pins,s,g[key])
    previous=s.read(g['previous_shared_prefix']['path'])
    assert previous['status']=='FAILED_PILOT_SHARED_PREFIX_QUALIFIED_FOR_EXPLICIT_SUFFIX_FORK' and previous['fork_declared_by']=='Root'
    assert previous['campaign_initial_archive']==inputs['parent_archive'] and previous['source_first']==g['source_first']
    assert previous['window_start_utc']==g['window_start_utc'] and previous['window_seconds']==g['window_seconds']
    assert (previous['shared_physical_prefix_W'],previous['shared_physical_prefix_P'])==(60154102669,105178340339)
    assert len(previous['actual_past_native_processes'])==4
    pins += [s.verify(item) for item in previous['pins']]
    files=g['failed_warm_files']; assert set(files)==set(WARM_FILES)
    for item in files.values(): h.add_pin(pins,s,item)
    admission=s.read(g['failed_warm_admission']['path']); old_grant=admission['grant']
    assert old_grant['scope']=='SCIENCE376_SUFFIX_STAGE_V2' and old_grant['shared_prefix']==g['previous_shared_prefix']
    assert old_grant['parents']=={side:previous['fork_archive'] for side in ('science1','science2')}
    assert old_grant['window_start_utc']==g['window_start_utc'] and old_grant['window_seconds']==g['window_seconds']
    assert old_grant['source_first']==g['source_first'] and old_grant['role_caps']==g['role_caps']
    assert g['failed_warm_adapter']['path']==old_grant['frozen_adapter_path'] and g['failed_warm_adapter']['sha256']==old_grant['adapter_sha256']
    source=c.archive(previous['fork_archive']['path'],old,legacy,prior373,g,closed375)
    current=c.archive(files['final_archive']['path'],old,legacy,prior373,g,closed375)
    request=s.read(files['request_json']['path']); assert request==r.normalize(old_grant['steps'][0],source,source,closed375)
    events=legacy.prefix_rows(Path(files['native_stdout']['path']))
    classification=v.past_failed_warm(events,source,current,request,g,s,old)
    measurement=s.read(files['native_measurement']['path']); assert measurement['exit_code']==1 and not measurement['hard_timeout'] and measurement['process_group_drained']
    assert measurement['stdout']==files['native_stdout'] and measurement['stderr']==files['native_stderr']
    assert measurement['argv']==[g['failed_warm_adapter']['path'],previous['fork_archive']['path'],str(Path(files['native_stdout']['path']).parent),files['request_tokens']['path'],*map(str,g['role_caps'])]
    failure=s.read(files['checker_failure']['path']); assert failure['gate']=='boundary-001' and 'cold/warm complete public numerical mismatch' in failure['error']
    assert current['whole']==Path(files['boundary_pb']['path']).read_bytes()
    records=list(previous['actual_past_native_processes'])+[dict(label='failed_V2_warm_publication_numerical_control',input_archive=previous['fork_archive'],output_archive=files['final_archive'],
        native_measurement=files['native_measurement'],native_stdout=files['native_stdout'],native_stderr=files['native_stderr'],new_W=classification['new_W'],new_P=classification['new_P'],native_success=False)]
    assert len(records)==5 and sum(item['new_W'] for item in records)==v.PREFIX_W and sum(item['new_P'] for item in records)==v.PREFIX_P
    root=args.root.resolve(); root.mkdir(parents=True,exist_ok=False)
    qualification=verify_parent_qualification(args,g,s,base,held,events,current,root,pins)
    for item in pins: s.verify(item)
    remaining()
    calibration=[row['request'] for row in previous['cold_controls']]+[previous['original_warm_request']]
    s.write(root/'result.json',dict(status='FAILED_V2_WARM_FIVE_PROCESS_PREFIX_QUALIFIED_FOR_V3_FORK',originals=originals,previous_shared_prefix=g['previous_shared_prefix'],
        fork_declared_by='Root',fork_archive=files['final_archive'],fork_payload=files['boundary_pb'],campaign_initial_archive=inputs['parent_archive'],
        native_harness_success=False,owned_finish_receipt=False,normal_final_restore_completed=False,final_normal_restore_required=True,recalibration_required=True,
        fork_W=v.FORK_W,fork_P=v.FORK_P,TOTAL=59879,UA=2,revision=current['value_header'][1],values=current['header'][35],joint_trials=current['joint_trials'],
        baseline_W_once=c.W0,baseline_P_once=c.P0,shared_physical_prefix_W=v.PREFIX_W,shared_physical_prefix_P=v.PREFIX_P,
        actual_past_native_processes=records,past_failed_warm=classification,recalibration_requests=calibration,
        old_cold_controls_historical_only=True,old_cold_controls_reused_for_new_comparison=False,qualification=qualification,pins=pins,
        host_control_measurement=h.control_measurement(args),source_first=g['source_first'],window_start_utc=g['window_start_utc'],window_seconds=g['window_seconds'],
        remaining_seconds=remaining(),campaign_credit=False,discovery_credit=0))


def normalize(raw,source,prefix,closed375):
    if raw['mode']=='restore': return dict(mode='restore',query_cap=1,prefixes=1,sessions=[],pilot=False)
    assert raw['mode']=='compound'
    step=r.normalize(dict(mode='prepared',pilot=True,sessions=raw['sessions']),source,source,closed375)
    assert step['sessions']==prefix['recalibration_requests'],'new calibration scientific parameters must equal Root original declarations'
    step.update(mode='compound',query_cap=r.integer(raw['query_cap'],1,c.W_LIMIT),prefixes=r.integer(raw['prefixes'],1,512))
    assert step['query_cap']==80000000000 and step['prefixes']==512
    return step


def tokens(step,path):
    cells=[3,0 if step['mode']=='compound' else 2,step['query_cap'],step['prefixes'],len(step['sessions'])]
    for row in step['sessions']:
        cells.extend((int(row['close']=='publish'),row['part'],row['work'],row['neighborhoods'],row['spr'],row['retain'],len(row['starts']),len(row['advances']),row['publish_work'],int(row['fences'])))
        for start in row['starts']: cells.extend(start)
        for advance in row['advances']: cells.extend((advance['start'],advance['neighborhoods'],advance['work']))
    with path.open('x') as out: out.write('\n'.join(map(str,cells))+'\n')


def measured(args,g,s,base,legacy,prior373,closed375,closed,old,held,source,step,directory,remaining):
    tokens(step,directory/'request.tokens'); started=time.monotonic(); checker=os.fork()
    if checker==0:
        def interrupt(signum,frame): raise RuntimeError('V3 native ended before its actual checkpoint gate')
        signal.signal(signal.SIGTERM,interrupt); status,label=1,'restored'
        try:
            while not (directory/'restored.ready').exists(): remaining(); time.sleep(.1)
            events=legacy.prefix_rows(directory/'native.stdout'); gate=v.restored_gate(events,source,s)
            base.bind_whole(source,old,held); domain=base.metadata(events,held)
            s.write(directory/'restored-gate.json',gate); remaining(); (directory/'allow-restored').touch(exist_ok=False)
            warm=None; prepared_checked=None; warm_qualification=None
            if step['mode']=='compound':
                label='warm'
                while not (directory/'warm.ready').exists():
                    if (directory/'boundary-001.ready').exists():
                        label='boundary-001'; early=c.archive(directory/'final.local',old,legacy,prior373,g,closed375,directory/'boundary-001.pb')
                        events=legacy.prefix_rows(directory/'native.stdout'); native=[row for row in events if row['phase']=='checkpoint'][-1]
                        base.bind_whole(early,old,held)
                        qualification=old.qualify(held,directory/'boundary-001.pb',directory,'v3-early-final',early['header'][7:9],domain,remaining,native)
                        s.write(directory/'early-final-qualification.json',dict(native_success=False,qualification=qualification))
                        raise RuntimeError('compound stopped before warm publication; actual final CP qualified, no query or success credit')
                    remaining(); time.sleep(.1)
                events=legacy.prefix_rows(directory/'native.stdout'); warm=c.archive(directory/'warm.local',old,legacy,prior373,g,closed375,directory/'warm.pb')
                native=[row for row in events if row['phase']=='checkpoint']; assert len(native)==1; native=native[0]
                base.bind_whole(warm,old,held)
                # Qualify every actual CP before a diagnostic/comparison can
                # refuse the gate. A failure never omits an executed qualifier.
                warm_qualification=old.qualify(held,directory/'warm.pb',directory,'v3-warm',warm['header'][7:9],domain,remaining,native)
                s.write(directory/'warm-qualification.json',warm_qualification)
                prepared_checked=v.prepared_gate(events,source,warm,step,s)
                c.preserved(source,source,warm,old,s,'prepared',prepared_checked['adopted'])
                s.write(directory/'warm-gate.json',dict(status='ACTUAL_WARM_CP_QUALIFIED_RECALIBRATED_NUMERICAL_CONTROL_CHECKED',checked=prepared_checked,qualification=warm_qualification))
                remaining(); (directory/'allow-warm').touch(exist_ok=False)
            label='boundary-001'
            while not (directory/'boundary-001.ready').exists(): remaining(); time.sleep(.1)
            events=legacy.prefix_rows(directory/'native.stdout'); final=c.archive(directory/'final.local',old,legacy,prior373,g,closed375,directory/'boundary-001.pb')
            native=[row for row in events if row['phase']=='checkpoint'][-1]; base.bind_whole(final,old,held)
            final_qualification=old.qualify(held,directory/'boundary-001.pb',directory,'v3-final',final['header'][7:9],domain,remaining,native)
            s.write(directory/'final-qualification.json',final_qualification)
            effective=1; queried=None
            if warm is not None:
                admission=v.query_admission(events,warm,step,s); effective=admission['effective_work']
                queried=closed375.validate_query(events,warm,final,dict(mode='query',work=effective,prefixes=step['prefixes']),base,closed,s)
                c.preserved(warm,warm,final,old,s,'query',queried['call']['adopted'])
            else: c.preserved(source,source,final,old,s,'restore',False)
            s.write(directory/'checker-result.json',dict(status='V3_ACTUAL_CP_GATES_QUALIFIED',prepared=prepared_checked,query=queried,effective_query_work=effective,
                warm_qualification=warm_qualification,final_qualification=final_qualification,presearch_snapshot_created=False))
            remaining(); (directory/'allow-boundary-001').touch(exist_ok=False); status=0
        except BaseException as exc:
            refusal=directory/('refuse-'+label)
            if not refusal.exists(): refusal.touch(exist_ok=False)
            s.write(directory/'checker-failure.json',dict(error=repr(exc),gate=label,no_retry_refund_or_reset=True))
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
        s.write(directory/'checker.measurement.json',dict(exit_code=os.waitstatus_to_exitcode(status),wall_seconds=time.monotonic()-started,user_seconds=usage.ru_utime,
            system_seconds=usage.ru_stime,peak_rss_kib=usage.ru_maxrss,input_blocks=usage.ru_inblock,output_blocks=usage.ru_oublock,
            process_drained=True,scope='actual warm/final gates with independently recorded fresh mask and four-state qualifiers'))
    if failure is not None: raise failure
    assert os.waitstatus_to_exitcode(status)==0
    return (*result,s.read(directory/'checker-result.json'))


def stage(args,g,s,inputs,support,base,legacy,prior373,closed375,closed,old,held,remaining,originals):
    assert not (g.get('shared_prefix') and g.get('previous_stage')); previous=None
    if g.get('shared_prefix'):
        prefix_pin=g['shared_prefix']; s.verify(prefix_pin); prefix=s.read(prefix_pin['path']); parents={side:prefix['fork_archive'] for side in ('science1','science2')}
    else:
        s.verify(g['previous_stage']); previous=s.read(g['previous_stage']['path']); assert previous['status']=='V3_SUFFIX_STAGE_QUALIFIED_LITERAL_CONTROL'
        assert previous['actual_step']['mode']=='compound' and not previous['final_stage']
        prefix_pin=previous['shared_prefix']; s.verify(prefix_pin); prefix=s.read(prefix_pin['path']); parents=previous['final_archives']
    assert prefix['status']=='FAILED_V2_WARM_FIVE_PROCESS_PREFIX_QUALIFIED_FOR_V3_FORK' and prefix['fork_declared_by']=='Root'
    assert (prefix['fork_W'],prefix['fork_P'],prefix['shared_physical_prefix_W'],prefix['shared_physical_prefix_P'])==(v.FORK_W,v.FORK_P,v.PREFIX_W,v.PREFIX_P)
    assert prefix['campaign_initial_archive']==inputs['parent_archive'] and prefix['source_first']==g['source_first']
    assert prefix['window_start_utc']==g['window_start_utc'] and prefix['window_seconds']==g['window_seconds']
    if previous: assert previous['window_start_utc']==g['window_start_utc'] and previous['window_seconds']==g['window_seconds']
    assert g['parents']==parents and len(g['steps'])==1 and type(g['final_stage']) is bool
    assert args.adapter and args.compile_record and args.link_record
    assert str(args.adapter)==g['frozen_adapter_path'] and args.adapter.is_absolute() and s.sha(args.adapter)==g['adapter_sha256']
    assert str(args.compile_record)==g['compile_record']['path'] and str(args.link_record)==g['link_record']['path']
    pins=list(support)+[s.verify(g[key]) for key in ('compile_record','link_record')]+[held.pin(args.adapter),s.verify(prefix_pin)]
    if previous: pins.append(s.verify(g['previous_stage']))
    pins += [s.verify(item) for item in prefix['pins']]+[s.verify(item) for item in parents.values()]
    root=args.root.resolve(); root.mkdir(parents=True,exist_ok=False)
    s.write(root/'admission.json',dict(originals=originals,grant=g,shared_prefix=prefix_pin,pins=pins,explicit_Root_suffix_fork=True,presearch_checkpoint_calls=0))
    forward=None; finals={}; costs={}; checks=[]; actual_step=None
    for side in ('science1','science2'):
        source=c.archive(parents[side]['path'],old,legacy,prior373,g,closed375); step=normalize(g['steps'][0],source,prefix,closed375)
        if not previous: assert step['mode']=='compound' and not g['final_stage']
        else: assert step['mode']=='restore' and g['final_stage']
        prepared_maximum=sum(row['work'] for row in step['sessions'])
        assert c.W_LIMIT-source['header'][10]>=prepared_maximum
        assert c.P_LIMIT-source['header'][12]>=g['current_native_process_P_bound']+g['reserve_after_process_P']
        if step['mode']=='compound': assert source['joint_trials']<source['prepared_trial_ceiling']
        name='01-'+step['mode']; directory=root/side/name; directory.mkdir(parents=True,exist_ok=False)
        assert len(str(root/'science1'/name).encode('utf-8'))==len(str(root/'science2'/name).encode('utf-8'))
        assert len(parents['science1']['path'].encode('utf-8'))==len(parents['science2']['path'].encode('utf-8'))
        s.write(directory/'request.json',step)
        try:
            events,measurement,checked=measured(args,dict(g,_source_path=parents[side]['path']),s,base,legacy,prior373,closed375,closed,old,held,source,step,directory,remaining)
            ledger=v.ledger(events,source,g,step,s,r.ledger,checked['effective_query_work'])
            final=c.archive(directory/'final.local',old,legacy,prior373,g,closed375,directory/'final.pb')
            assert (ledger['W'],ledger['P'])==(final['header'][10],final['header'][12]) and ledger['new_P']<=g['current_native_process_P_bound']
            assert not (directory/'prepared.local').exists() and not (directory/'prepared.pb').exists()
            assert held.same_bytes(directory/'final.pb',directory/'boundary-001.pb') and s.summary(events,'final')==list(final['query_cells'][10:])
            actual_files=['request.json','request.tokens','native.stdout','native.stderr','final.local','boundary-001.pb','final.pb']
            if step['mode']=='compound': actual_files+=['warm.local','warm.pb']
            if forward:
                for file in actual_files: assert held.same_bytes(directory/file,forward/file),('V3 literal CONTROL mismatch',file)
            else: forward=directory; actual_step=step
            s.write(directory/'result.json',dict(status='V3_OWNED_SUFFIX_CHECKPOINTS_SAVED_QUALIFIED',measurement=measurement,ledger=ledger,checker=checked,campaign_credit=False))
            finals[side]=held.pin(directory/'final.local'); costs[side]=dict(stage_new_W=ledger['new_W'],stage_new_P=ledger['new_P'],suffix_W=final['header'][10]-v.FORK_W,suffix_P=final['header'][12]-v.FORK_P)
            checks.append(dict(arm=side,checker=checked)); remaining()
        except BaseException as exc:
            raw=legacy.prefix_rows(directory/'native.stdout') if (directory/'native.stdout').exists() else []
            s.write(directory/'failure.json',dict(status='V3_STOP_KEEP_ACTUAL_PREFIX_AND_QUALIFIERS_NO_RETRY_REFUND_OR_RESET',error=repr(exc),source=parents[side],reported_native_prefix=raw,
                actual_saved_archives=[held.pin(path) for path in directory.glob('*.local')],unknown_unreported_work=(directory/'native.stdout').exists() and not c.rows(raw,'destroyed'),
                shared_prefix=prefix_pin,campaign_credit=False)); raise
    assert held.same_bytes(finals['science1']['path'],finals['science2']['path']) and all(held.pin(item['path'])==item for item in pins)
    final=c.archive(finals['science1']['path'],old,legacy,prior373,g,closed375)
    s.write(root/'result.json',dict(status='V3_SUFFIX_STAGE_QUALIFIED_LITERAL_CONTROL',originals=originals,shared_prefix=prefix_pin,previous_stage=g.get('previous_stage'),
        final_archives=finals,actual_step=actual_step,TOTAL=final['header'][7],UA=final['header'][8],W=final['header'][10],P=final['header'][12],W_limit=c.W_LIMIT,P_limit=c.P_LIMIT,
        target=59699,gap=max(0,final['header'][7]-59699),whole_gain=59879-final['header'][7],fork_W=v.FORK_W,fork_P=v.FORK_P,
        campaign_baseline_W_once=c.W0,campaign_baseline_P_once=c.P0,shared_physical_prefix_W_once=v.PREFIX_W,shared_physical_prefix_P_once=v.PREFIX_P,
        suffix_costs_by_arm=costs,two_suffix_arms_new_W=sum(item['suffix_W'] for item in costs.values()),two_suffix_arms_new_P=sum(item['suffix_P'] for item in costs.values()),
        all_native_process_new_W=v.PREFIX_W+sum(item['suffix_W'] for item in costs.values()),all_native_process_new_P=v.PREFIX_P+sum(item['suffix_P'] for item in costs.values()),
        shared_prefix_counted_once=True,old_cold_controls_historical_only=True,new_compound_recalibration=True,executed_checkpoint_qualifications=checks,
        host_control_measurement=h.control_measurement(args),CONTROL_literal=True,CONTROL_discovery_credit=0,presearch_checkpoint_calls=0,
        prepared_summary=final['refinement']['prepared']['summary'],query_summary=final['query_cells'][10:],joint_trials=final['joint_trials'],
        normal_final_restore_completed=actual_step['mode']=='restore',final_stage=g['final_stage'],window_start_utc=g['window_start_utc'],window_seconds=g['window_seconds'],remaining_seconds=remaining(),campaign_credit=False))


def main():
    parser=argparse.ArgumentParser(description=__doc__); parser.add_argument('--mode',choices=('seal-prefix','stage'),required=True)
    for name in ('root','grant','closed369'): parser.add_argument('--'+name,type=Path,required=True)
    for name in ('adapter','compile-record','link-record'): parser.add_argument('--'+name,type=Path)
    parser.add_argument('--originals-commit',required=True); args=parser.parse_args(); assert not sys.flags.optimize
    args.host_started=time.monotonic(); args.host_usage=resource.getrusage(resource.RUSAGE_SELF)
    g=r.json.loads(args.grant.read_text()); s,inputs,support,base,legacy,prior373,closed375,old,held=rec.load_support(args,g)
    assert g['authorized_by']=='Root' and g['scope']==('SCIENCE376_FIVE_PROCESS_PREFIX_SEAL_V3' if args.mode=='seal-prefix' else 'SCIENCE376_COMPOUND_SUFFIX_STAGE_V3')
    assert str(args.root.resolve())==g['root'] and g['originals_commit']==args.originals_commit; originals=committed(args.originals_commit)
    assert g['W_limit']==c.W_LIMIT and g['P_limit']==c.P_LIMIT and g['normal_extra_P']==0
    assert g['exclusive_native_reservation'] and g['native_builds_and_checkpoint_drained']
    assert datetime.fromisoformat(g['window_start_utc'])==datetime.fromisoformat(rec.WINDOW_START) and g['window_seconds']==rec.WINDOW_SECONDS
    deadline=datetime.fromisoformat(rec.WINDOW_START).timestamp()+rec.WINDOW_SECONDS
    def remaining():
        value=deadline-time.time(); assert value>0,'original inclusive window expired'; return value
    remaining()
    for key,name in (('host_sha256','run_science376v3.py'),('checker_sha256','check_science376v3.py'),('adapter_source_sha256','adapter376v3.cpp'),('v3_manifest_sha256','V3-SOURCE-MANIFEST.sha256')): assert g[key]==s.sha(HERE/name)
    assert g['source_first']['sha256']==inputs['source_first_sha256']; support.append(s.verify(g['source_first']))
    assert len(g['role_caps'])==8 and all(type(n) is int and 0<n<=48<<30 for n in g['role_caps']) and sum(g['role_caps'])+75*(1<<28)<=48<<30
    support += [held.pin(args.grant),held.pin(args.closed369)]+[held.pin(HERE/name) for name in FILES]
    if args.mode=='seal-prefix': seal_prefix(args,g,s,inputs,support,base,legacy,prior373,closed375,old,held,remaining,originals)
    else:
        r.integer(g['current_native_process_P_bound'],1,c.P_LIMIT); r.integer(g['reserve_after_process_P'],0,c.P_LIMIT)
        closed,_,_=base.helpers(args.closed369)
        stage(args,g,s,inputs,support,base,legacy,prior373,closed375,closed,old,held,remaining,originals)


if __name__=='__main__': main()
