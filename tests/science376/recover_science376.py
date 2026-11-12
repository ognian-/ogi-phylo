#!/usr/bin/env python3
"""Root-only literal replay of the observed failed begin, then qualification.

Native exit1 and failed prepared history remain failures. This protocol creates
no native restore process, no repaired scientific result and no new allowance.
It uses the frozen OLD ELF and original request despite the new host commit.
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
import sys
import time

sys.dont_write_bytecode=True
HERE=Path(__file__).resolve().parent
spec=importlib.util.spec_from_file_location('science376_recovery_current_host',HERE/'run_science376.py')
r=importlib.util.module_from_spec(spec); spec.loader.exec_module(r)
c=r.c
WINDOW_START='2026-11-12T07:47:14.506164+00:00'
WINDOW_SECONDS=18000
FAILED_FILES=('request_json','request_tokens','native_stdout','native_stderr','prepared_archive','prepared_pb',
              'final_archive','boundary_pb','native_measurement','checker_measurement','checker_failure','failure_record')
OLD_ORIGINAL_FILES=('adapter376.cpp','run_science376.py','check_science376.py','CONTRACT.md',
                    'public-inputs.json','helper-pins.json','proposed-CMake.cmake','SOURCE-MANIFEST.sha256')
UNMATCHED_FILES=('request_json','request_tokens','native_stdout','native_stderr','prepared_archive','prepared_pb',
                 'final_archive','boundary_pb','native_measurement','checker_measurement','boundary_refusal','checker_exit')


def load_support(args,g):
    pins=json.loads((HERE/'helper-pins.json').read_text()); item=pins['closed374_host']
    assert hashlib.sha256(Path(item['path']).read_bytes()).hexdigest()==item['sha256']
    spec=importlib.util.spec_from_file_location('science376_recovery_closed374',item['path'])
    s=importlib.util.module_from_spec(spec); spec.loader.exec_module(s)
    inputs=s.read(HERE/'public-inputs.json'); s.verify(pins['closed375_pins']); p375=s.read(pins['closed375_pins']['path'])
    support=[s.verify(p) for p in pins['public_contracts']+pins['closed_originals']+p375['completed_originals']+p375['public_contracts']]
    support += [s.verify(p375[key]) for key in ('science371_host','science372_host','science373_host','science374_host')]
    support += [s.verify(inputs[key]) for key in ('parent_archive','parent_pb','original_MAT','original_reference')]
    assert s.sha(args.closed369)==p375['closed369_sha256']
    base=s.definitions(p375['science371_host'],'science376_recovery_closed371')
    legacy=s.definitions(p375['science372_host'],'science376_recovery_closed372')
    prior373=s.definitions(p375['science373_host'],'science376_recovery_closed373')
    closed375=s.definitions(pins['closed375_checker'],'science376_recovery_closed375')
    closed,old,held=base.helpers(args.closed369)
    assert s.sha(held.MAT)==inputs['original_MAT']['sha256'] and s.sha(held.REF)==inputs['original_reference']['sha256']
    return s,inputs,support,base,legacy,prior373,closed375,old,held


def prior_unmatched_control(g,s,legacy,prior373,closed375,old,held,parent,original_events):
    """Retain the one actual longer-path replay as an unmatched physical cost.

    This never relaxes the new replay's literal comparisons or supplies a
    continuation parent. Only the observed five path-copy rows may differ.
    """
    prior=g['prior_unmatched_control']; files=prior['process_files']
    assert set(files)==set(UNMATCHED_FILES)
    pins=[s.verify(prior[key]) for key in ('admission','failure_record')]+[s.verify(item) for item in files.values()]
    admission=s.read(prior['admission']['path']); prior_grant=admission['grant']
    failure=s.read(prior['failure_record']['path'])
    assert failure['status']=='STOP_PRESERVE_FAILED_OR_UNMATCHED_CONTROL_NO_RETRY'
    assert failure['error']=="AssertionError(('failed literal CONTROL mismatch', 'native.stdout'))" and failure['native_success'] is False
    assert prior_grant['scope']=='SCIENCE376_FAILED_BEGIN_CONTROL_REPLAY' and prior_grant['authorized_by']=='Root'
    assert prior_grant['window_start_utc']==g['window_start_utc'] and prior_grant['window_seconds']==g['window_seconds']
    assert prior_grant['source_first']==g['source_first'] and prior_grant['original_parent']==g['original_parent']
    assert prior_grant['old_adapter']==g['old_adapter'] and prior_grant['role_caps']==g['role_caps']
    assert prior_grant['failed_science1_files']==g['failed_science1_files']
    assert admission['originals']['commit']==prior_grant['originals_commit']
    original_files=g['failed_science1_files']; original_directory=Path(original_files['native_stdout']['path']).parent
    directory=Path(files['native_stdout']['path']).parent
    assert all(Path(item['path']).parent==directory for item in files.values())
    assert len(str(directory).encode('utf-8'))-len(str(original_directory).encode('utf-8'))==17
    assert prior_grant['root']==str(directory.parent.parent)
    assert Path(prior['admission']['path']).parent==Path(prior_grant['root']) and Path(prior['failure_record']['path']).parent==Path(prior_grant['root'])
    assert failure['original_failed_archive']==original_files['final_archive']
    for key in ('request_json','request_tokens','native_stderr','prepared_archive','prepared_pb','final_archive','boundary_pb'):
        assert held.same_bytes(files[key]['path'],original_files[key]['path']),('prior unmatched archive/request identity',key)
    measurement=s.read(files['native_measurement']['path'])
    assert measurement['exit_code']==1 and not measurement['hard_timeout'] and measurement['process_group_drained']
    assert measurement['argv']==[g['old_adapter']['path'],g['original_parent']['path'],str(directory),files['request_tokens']['path'],*map(str,g['role_caps'])]
    assert measurement['stdout']==files['native_stdout'] and measurement['stderr']==files['native_stderr']
    checker=s.read(files['checker_measurement']['path'])
    assert checker['exit_code']==0 and checker['process_drained'] and s.read(files['checker_exit']['path'])['status']==0
    assert s.read(files['boundary_refusal']['path'])['not_a_success_gate'] is True
    events=legacy.prefix_rows(Path(files['native_stdout']['path']))
    assert failure['reported_CONTROL_prefix']==events
    prepared=c.archive(files['prepared_archive']['path'],old,legacy,prior373,g,closed375)
    failed=c.archive(files['final_archive']['path'],old,legacy,prior373,g,closed375)
    classification=c.validate_failed_begin(events,parent,prepared,failed,s.read(files['request_json']['path']),g,s,True)
    original_lines=Path(original_files['native_stdout']['path']).read_bytes().splitlines(keepends=True)
    actual_lines=Path(files['native_stdout']['path']).read_bytes().splitlines(keepends=True)
    assert len(events)==len(original_events)==len(original_lines)==len(actual_lines)
    differences=[]
    for i,(a,b,line,actual) in enumerate(zip(original_events,events,original_lines,actual_lines)):
        changes={}
        if a['phase']=='checkpoint': changes={'copy_bytes':102}
        elif a['phase']=='provider' and a['role']=='cp_io': changes={'peak':68,'copy_bytes':68}
        elif a['phase']=='destroyed_budget' and a['role']=='scratch': changes={'copy_bytes':68}
        expected=dict(a)
        for key,delta in changes.items():
            expected[key]+=delta
            token=f'"{key}":{a[key]}'.encode('ascii'); replacement=f'"{key}":{expected[key]}'.encode('ascii')
            assert line.count(token)==1; line=line.replace(token,replacement,1)
        assert b==expected and actual==line,('prior mismatch exceeds observed host path-copy geometry',i)
        if changes: differences.append(dict(row=i,phase=a['phase'],role=a.get('role'),deltas=changes))
    assert len(differences)==5 and not held.same_bytes(files['native_stdout']['path'],original_files['native_stdout']['path'])
    record=dict(status='PRIOR_UNMATCHED_CONTROL_PATH_GEOMETRY_COST_PRESERVED',admission=prior['admission'],failure_record=prior['failure_record'],
        process_files=files,native_measurement=measurement,checker_measurement=checker,classification=classification,
        new_W=classification['new_W'],new_P=classification['new_P'],observed_raw_differences=differences,
        CONTROL_literal=False,native_success=False,discovery_credit=0,continuation_parent=False,qualifications_executed=False)
    assert (record['new_W'],record['new_P'])==(9810328430,26294583795)
    return record,pins


def replay(args,g,s,base,legacy,prior373,closed375,old,held,parent,failed_source,directory,remaining):
    files=g['failed_science1_files']; request=s.read(files['request_json']['path'])
    for key,name in (('request_json','request.json'),('request_tokens','request.tokens')):
        with (directory/name).open('xb') as target: target.write(Path(files[key]['path']).read_bytes())
    started=time.monotonic(); checker=os.fork()
    if checker==0:
        def interrupt(signum,frame): raise RuntimeError('OLD native process ended before its expected failed boundary')
        signal.signal(signal.SIGTERM,interrupt); status,label=1,'prepared'
        try:
            while not (directory/'prepared.ready').exists(): remaining(); time.sleep(.1)
            prefix=legacy.prefix_rows(directory/'native.stdout')
            prepared=c.archive(directory/'prepared.local',old,legacy,prior373,g,closed375,directory/'prepared.pb')
            c.preserved(parent,parent,prepared,old,s,'restore'); base.bind_whole(prepared,old,held)
            assert held.same_bytes(directory/'prepared.local',files['prepared_archive']['path'])
            assert held.same_bytes(directory/'prepared.pb',files['prepared_pb']['path'])
            base.metadata(prefix,held)
            s.write(directory/'prepared-gate.json',dict(status='LITERAL_ORIGINAL_PREPARED_BOUNDARY_ALLOWED',native_success=False))
            remaining(); (directory/'allow-prepared').touch(exist_ok=False); label='boundary-001'
            while not (directory/'boundary-001.ready').exists(): remaining(); time.sleep(.1)
            prefix=legacy.prefix_rows(directory/'native.stdout')
            failed=c.archive(directory/'final.local',old,legacy,prior373,g,closed375,directory/'boundary-001.pb')
            classification=c.validate_failed_begin(prefix,parent,prepared,failed,request,g,s,False)
            assert failed['whole']==failed_source['whole']; base.bind_whole(failed,old,held)
            assert held.same_bytes(directory/'final.local',files['final_archive']['path'])
            assert held.same_bytes(directory/'boundary-001.pb',files['boundary_pb']['path'])
            s.write(directory/'boundary-refusal.json',dict(status='EXPECTED_FAILED_BEGIN_SAVED_CP_REFUSED',
                classification=classification,not_a_success_gate=True,original_checker_failure=s.read(files['checker_failure']['path'])))
            remaining(); (directory/'refuse-boundary-001').touch(exist_ok=False); status=0
        except BaseException as exc:
            path=directory/('refuse-'+label)
            if not path.exists(): path.touch(exist_ok=False)
            s.write(directory/'replay-checker-failure.json',dict(status='CONTROL_REPLAY_DID_NOT_MATCH_EXPECTED_FAILURE',error=repr(exc),gate=label))
        finally:
            s.write(directory/'checker-exit.json',dict(status=status,seconds=time.monotonic()-started)); os._exit(status)
    caught=None; measurement=None
    try:
        try:
            held.run(directory,'native',[args.adapter,g['original_parent']['path'],directory,directory/'request.tokens',*g['role_caps']],remaining())
        except AssertionError as exc:
            # The CLOSED runner writes complete exit/usage/raw records before
            # rejecting exit1. Catch only to validate this exact expected exit.
            caught=repr(exc)
        measurement=s.read(directory/'native.measurement.json')
        assert caught is not None and measurement['exit_code']==1 and not measurement['hard_timeout'] and measurement['process_group_drained']
    finally:
        if not (directory/'refuse-boundary-001').exists():
            try: os.kill(checker,signal.SIGTERM)
            except ProcessLookupError: pass
        _,status,usage=os.wait4(checker,0)
        s.write(directory/'checker.measurement.json',dict(exit_code=os.waitstatus_to_exitcode(status),
            wall_seconds=time.monotonic()-started,user_seconds=usage.ru_utime,system_seconds=usage.ru_stime,
            peak_rss_kib=usage.ru_maxrss,input_blocks=usage.ru_inblock,output_blocks=usage.ru_oublock,
            process_drained=True,scope='expected-failure public boundary gates only; qualifications measured separately'))
    assert os.waitstatus_to_exitcode(status)==0
    events=legacy.prefix_rows(directory/'native.stdout')
    prepared=c.archive(directory/'prepared.local',old,legacy,prior373,g,closed375)
    failed=c.archive(directory/'final.local',old,legacy,prior373,g,closed375)
    classification=c.validate_failed_begin(events,parent,prepared,failed,request,g,s,True)
    for key,name in (('native_stdout','native.stdout'),('native_stderr','native.stderr'),('prepared_archive','prepared.local'),
                     ('prepared_pb','prepared.pb'),('final_archive','final.local'),('boundary_pb','boundary-001.pb'),
                     ('request_json','request.json'),('request_tokens','request.tokens')):
        assert held.same_bytes(directory/name,files[key]['path']),('failed literal CONTROL mismatch',name)
    assert classification['new_P']<=g['current_native_process_P_bound']
    s.write(directory/'replay-result.json',dict(status='EXPECTED_NATIVE_FAILURE_LITERAL_CONTROL_MATCHED',classification=classification,
        native_measurement=measurement,caught_closed_runner_nonzero_exit=caught,native_success=False,discovery_credit=0))
    return events,failed,classification,measurement


def main():
    host_started=time.monotonic(); host_usage=resource.getrusage(resource.RUSAGE_SELF)
    parser=argparse.ArgumentParser(description=__doc__)
    for name in ('root','adapter','grant','closed369'): parser.add_argument('--'+name,type=Path,required=True)
    parser.add_argument('--originals-commit',required=True); args=parser.parse_args(); assert not sys.flags.optimize
    g=json.loads(args.grant.read_text())
    root=args.root.resolve(); assert str(root)==g['root']
    original_directory=Path(g['failed_science1_files']['native_stdout']['path']).parent
    directory=root/'science2'/'01-prepared'
    original_path_bytes=len(str(original_directory).encode('utf-8')); replay_path_bytes=len(str(directory).encode('utf-8'))
    assert replay_path_bytes==original_path_bytes,('literal CONTROL requires equal UTF-8 native output-directory path lengths before any native process',replay_path_bytes,original_path_bytes)
    s,inputs,support,base,legacy,prior373,closed375,old,held=load_support(args,g)
    assert g['authorized_by']=='Root' and g['scope']=='SCIENCE376_FAILED_BEGIN_CONTROL_REPLAY'
    assert g['originals_commit']==args.originals_commit; originals=r.committed(args.originals_commit)
    assert g['exclusive_native_reservation'] and g['native_builds_and_checkpoint_drained'] and g['normal_extra_P']==0
    assert g['W_limit']==c.W_LIMIT and g['P_limit']==c.P_LIMIT
    assert datetime.fromisoformat(g['window_start_utc'])==datetime.fromisoformat(WINDOW_START) and g['window_seconds']==WINDOW_SECONDS
    deadline=datetime.fromisoformat(WINDOW_START).timestamp()+WINDOW_SECONDS
    def remaining():
        value=deadline-time.time(); assert value>0,'original inclusive scientific window expired; recovery never restarts it'; return value
    remaining(); assert g.get('qualify_failed_boundaries',True) is True
    for key,name in (('public_inputs_sha256','public-inputs.json'),('helper_pins_sha256','helper-pins.json'),
                     ('checker_sha256','check_science376.py'),('host_sha256','run_science376.py'),('recovery_host_sha256','recover_science376.py')):
        assert g[key]==s.sha(HERE/name)
    assert g['source_first']['sha256']==inputs['source_first_sha256']; support.append(s.verify(g['source_first']))
    assert set(g['failed_science1_files'])==set(FAILED_FILES)
    failed_files=g['failed_science1_files']; original_directory=Path(failed_files['native_stdout']['path']).parent
    assert all(Path(item['path']).parent==original_directory for item in failed_files.values())
    support += [s.verify(item) for item in failed_files.values()]
    for key in ('original_stage_admission','old_originals_manifest','old_adapter','old_compile_record','old_link_record','original_parent'):
        support.append(s.verify(g[key]))
    admission=s.read(g['original_stage_admission']['path']); old_grant=admission['grant']
    assert admission['originals']['commit']==old_grant['originals_commit']==g['old_originals_commit']
    old_manifest=s.read(g['old_originals_manifest']['path'])
    assert old_manifest['commit']==g['old_originals_commit'] and set(old_manifest['files'])==set(OLD_ORIGINAL_FILES)
    admitted_sources=admission['originals']['files']
    assert len(admitted_sources)==len(OLD_ORIGINAL_FILES) and {Path(path).name for path in admitted_sources}==set(OLD_ORIGINAL_FILES)
    for path in admitted_sources:
        admitted_pins=[pin for pin in admission['pins'] if pin['path']==path]
        assert admitted_pins and all(pin['sha256']==old_manifest['files'][Path(path).name] for pin in admitted_pins),('old source snapshot differs from original admitted source',path)
    old_directory=Path(g['old_originals_manifest']['path']).parent
    support += [s.verify(dict(path=str(old_directory/name),sha256=old_manifest['files'][name])) for name in OLD_ORIGINAL_FILES]
    if g.get('old_originals_archive'):
        assert g['old_originals_archive']['sha256']=='69b93c5c600ba76f686bc8d8fdbe59b0459577a105c716dfc36256601931f10f'
        assert g['old_originals_archive']['bytes']==112640
        support.append(s.verify(g['old_originals_archive']))  # Opaque ONLY-originals tar hash; no extraction or body import.
    assert old_grant['scope']=='SCIENCE376_PREPARED_REFINEMENT_STAGE' and old_grant['root']==str(original_directory.parent.parent)
    assert old_grant['window_start_utc']==g['window_start_utc'] and old_grant['window_seconds']==g['window_seconds']
    assert old_grant['source_first']==g['source_first']
    assert g['original_parent']==inputs['parent_archive'] and old_grant['parents']=={side:inputs['parent_archive'] for side in ('science1','science2')}
    assert g['old_adapter']['path']==str(args.adapter)==old_grant['frozen_adapter_path'] and args.adapter.is_absolute()
    assert g['old_adapter']['sha256']==old_grant['adapter_sha256']
    assert g['old_compile_record']==old_grant['compile_record'] and g['old_link_record']==old_grant['link_record']
    assert g['role_caps']==old_grant['role_caps'] and len(g['role_caps'])==8
    assert all(type(n) is int and 0<n<=48<<30 for n in g['role_caps']) and sum(g['role_caps'])+75*(1<<28)<=48<<30
    original_measurement=s.read(failed_files['native_measurement']['path'])
    assert original_measurement['exit_code']==1 and not original_measurement['hard_timeout'] and original_measurement['process_group_drained']
    assert original_measurement['argv'][0]==str(args.adapter) and original_measurement['argv'][1]==g['original_parent']['path']
    assert original_measurement['argv'][2]==str(original_directory) and original_measurement['argv'][3]==failed_files['request_tokens']['path']
    assert list(map(int,original_measurement['argv'][4:]))==g['role_caps']
    assert original_measurement['stdout']==failed_files['native_stdout'] and original_measurement['stderr']==failed_files['native_stderr']
    original_checker_measurement=s.read(failed_files['checker_measurement']['path'])
    assert original_checker_measurement['exit_code']==1 and original_checker_measurement['process_drained']
    assert s.read(failed_files['checker_failure']['path'])['gate']=='boundary-001'
    parent=c.archive(g['original_parent']['path'],old,legacy,prior373,g,closed375)
    prepared=c.archive(failed_files['prepared_archive']['path'],old,legacy,prior373,g,closed375)
    failed=c.archive(failed_files['final_archive']['path'],old,legacy,prior373,g,closed375)
    assert prepared['whole']==Path(failed_files['prepared_pb']['path']).read_bytes()
    assert failed['whole']==Path(failed_files['boundary_pb']['path']).read_bytes()
    request=s.read(failed_files['request_json']['path'])
    assert request==r.normalize(old_grant['steps'][0],parent,parent,closed375),'complete original request differs from original stage admission'
    original_events=legacy.prefix_rows(Path(failed_files['native_stdout']['path']))
    original_classification=c.validate_failed_begin(original_events,parent,prepared,failed,request,g,s,True)
    unmatched,unmatched_pins=prior_unmatched_control(g,s,legacy,prior373,closed375,old,held,parent,original_events)
    support+=unmatched_pins
    assert g['expected_failure_native_exit']==1 and g['expected_failed_W']==failed['header'][10] and g['expected_failed_P']==failed['header'][12]
    r.integer(g['current_native_process_P_bound'],1,c.P_LIMIT); r.integer(g['reserve_after_process_W'],0,c.W_LIMIT); r.integer(g['reserve_after_process_P'],0,c.P_LIMIT)
    assert c.W_LIMIT-parent['header'][10]>=original_classification['new_W']+g['reserve_after_process_W']
    assert c.P_LIMIT-parent['header'][12]>=g['current_native_process_P_bound']+g['reserve_after_process_P']
    root.mkdir(parents=True,exist_ok=False); directory.mkdir(parents=True,exist_ok=False)
    all_pins=support+[held.pin(args.grant),held.pin(args.closed369)]+[held.pin(HERE/name) for name in r.FILES]
    s.write(root/'admission.json',dict(status='EXPLICIT_OLD_ELF_FAILED_CONTROL_REPLAY_ADMITTED',grant=g,originals=originals,
        old_originals_manifest=s.verify(g['old_originals_manifest']),old_originals_commit=g['old_originals_commit'],
        original_failure=original_classification,pins=all_pins,absolute_deadline_utc=datetime.fromtimestamp(deadline,timezone.utc).isoformat(),
        native_output_directory_utf8_bytes=replay_path_bytes,original_native_output_directory_utf8_bytes=original_path_bytes,
        prior_unmatched_CONTROL=unmatched,
        no_native_restore_process_added=True,no_new_allowance_or_domain=True,native_success=False))
    try:
        events,control,control_classification,measurement=replay(args,g,s,base,legacy,prior373,closed375,old,held,parent,failed,directory,remaining)
        qualifications=[]
        for side,current,source_events,payload in (
            ('science1',failed,original_events,Path(failed_files['boundary_pb']['path'])),
            ('science2',control,events,directory/'boundary-001.pb')):
            qualifier_directory=root/'qualifications'/side; qualifier_directory.mkdir(parents=True,exist_ok=False)
            domain=base.metadata(source_events,held); native=[row for row in source_events if row['phase']=='checkpoint'][-1]
            qualification=old.qualify(held,payload,qualifier_directory,'failed-boundary-full-domain',current['header'][7:9],domain,remaining,native)
            qualifications.append(dict(arm=side,qualification=qualification,failed_CP_qualified=True,native_failure_unchanged=True))
        finals=dict(science1=s.verify(failed_files['final_archive']),science2=held.pin(directory/'final.local'))
        assert held.same_bytes(finals['science1']['path'],finals['science2']['path'])
        assert all(held.pin(item['path'])==item for item in all_pins); remaining()
        costs={side:dict(new_W=classification['new_W'],new_P=classification['new_P']) for side,classification in (
            ('science1',original_classification),('science2',control_classification))}
        host_finished=resource.getrusage(resource.RUSAGE_SELF)
        s.write(root/'result.json',dict(status='FAILED_BEGIN_LITERAL_CONTROL_MATCHED_COSTS_PRESERVED',native_success=False,
            campaign_initial_archive=inputs['parent_archive'],source_first=g['source_first'],final_archives=finals,
            failed_prepared_summary=failed['refinement']['prepared']['summary'],failed_prepared_last=failed['refinement']['prepared']['last'],
            W=failed['header'][10],P=failed['header'][12],TOTAL=59879,UA=2,whole_gain=0,discovery_credit=0,
            expected_native_exit=1,process_outcomes=dict(science1=original_classification,science2=control_classification),
            original_native_measurement=original_measurement,CONTROL_native_measurement=measurement,
            original_checker_measurement=original_checker_measurement,CONTROL_checker_measurement=s.read(directory/'checker.measurement.json'),
            recovery_host_control_measurement=dict(wall_seconds=time.monotonic()-host_started,
                user_seconds=host_finished.ru_utime-host_usage.ru_utime,system_seconds=host_finished.ru_stime-host_usage.ru_stime,
                input_blocks=host_finished.ru_inblock-host_usage.ru_inblock,output_blocks=host_finished.ru_oublock-host_usage.ru_oublock,
                peak_rss_kib=host_finished.ru_maxrss,scope='recovery orchestrator self only; children separately measured; RSS is lifetime peak'),
            historical_failed_orchestrator_self_measurement_available=False,
            stage_physical_costs_by_arm=costs,inherited_campaign_W_once=c.W0,inherited_campaign_P_once=c.P0,
            campaign_new_physical_W_both_arms=sum(x['new_W'] for x in costs.values()),campaign_new_physical_P_both_arms=sum(x['new_P'] for x in costs.values()),
            prior_unmatched_CONTROL=unmatched,
            campaign_new_physical_W_all_native_processes=sum(x['new_W'] for x in costs.values())+unmatched['new_W'],
            campaign_new_physical_P_all_native_processes=sum(x['new_P'] for x in costs.values())+unmatched['new_P'],
            native_output_directory_utf8_bytes=replay_path_bytes,original_native_output_directory_utf8_bytes=original_path_bytes,
            W_remaining=c.W_LIMIT-failed['header'][10],P_remaining=c.P_LIMIT-failed['header'][12],
            failed_boundaries_independently_qualified=True,executed_failed_boundary_qualifications=qualifications,
            normal_fresh_restore_completed=False,final_normal_fresh_restore_still_required=True,no_native_restore_process_added=True,
            CONTROL_literal=True,CONTROL_discovery_credit=0,owned_finish_receipt=False,unknown_unreported_work=False,
            old_originals_commit=g['old_originals_commit'],old_originals_manifest=g['old_originals_manifest'],old_adapter=g['old_adapter'],
            old_originals_archive=g.get('old_originals_archive'),
            window_start_utc=g['window_start_utc'],window_seconds=g['window_seconds'],absolute_deadline_utc=datetime.fromtimestamp(deadline,timezone.utc).isoformat(),
            remaining_seconds=remaining(),continuation_requires_new_Root_grant=True,campaign_credit=False))
    except BaseException as exc:
        prefix=legacy.prefix_rows(directory/'native.stdout') if (directory/'native.stdout').exists() else []
        s.write(root/'recovery-failure.json',dict(status='STOP_PRESERVE_FAILED_OR_UNMATCHED_CONTROL_NO_RETRY',error=repr(exc),
            original_failed_archive=s.verify(failed_files['final_archive']),reported_CONTROL_prefix=prefix,
            prior_unmatched_CONTROL=unmatched,
            native_success=False,no_refill_refund_or_hidden_next_step=True,campaign_credit=False)); raise


if __name__=='__main__': main()
