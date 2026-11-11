#!/usr/bin/env python3
"""Root-only continuation of Science374's preserved interrupted query.

Offline mode launches no scientific process. Continue mode runs only the one
remaining CONTROL query (with deliberate matched refusal), then two restores.
"""
import argparse
from datetime import datetime, timezone
import importlib.util
from pathlib import Path
import subprocess
import sys
import time

sys.dont_write_bytecode = True
HERE = Path(__file__).resolve().parent
spec = importlib.util.spec_from_file_location('corrected_science374',HERE/'run_science374.py')
s = importlib.util.module_from_spec(spec); spec.loader.exec_module(s)
EXPECTED_STDERR = b'phase=saved_final code=6 offset=0 message=host refused boundary\n'
ORIGINAL_UTC = '2026-11-11T14:26:20.197055+00:00'
DEADLINE_UTC = '2026-11-11T16:26:20.197055+00:00'
REQUIRED_RAW = ('native.stdout','native.stderr','native.measurement.json','prepared.local','final.local')


def committed(expected):
    original = s.committed(expected)
    repo = Path(subprocess.check_output(['git','-C',str(HERE),'rev-parse','--show-toplevel'],text=True).strip())
    for name in ('continue_science374.py','CONTINUATION.md'):
        path = HERE/name
        assert subprocess.check_output(['git','-C',str(repo),'cat-file','blob',expected+':'+path.relative_to(repo).as_posix()]) == path.read_bytes()
    return dict(**original,continuation_files=[str(HERE/name) for name in ('continue_science374.py','CONTINUATION.md')])


def check_refused(events, measured, directory, initial, grant):
    assert measured['exit_code'] == 1 and not measured['hard_timeout'] and measured['process_group_drained']
    assert Path(directory/'native.stderr').read_bytes() == EXPECTED_STDERR
    assert not any(r['phase'] in ('retirement','phase_complete') for r in events)
    assert len([r for r in events if r['phase'] == 'checkpoint']) == 2
    return s.ledger(events,initial,grant,True,expected_final_refusal=True)


def offline_query(directory, audit_dir, initial, grant, base, legacy, prior373, closed, old, held, create):
    """Corrected static verification of the real first query; no rerun/score."""
    events = legacy.rows(directory/'native.stdout'); measured = s.read(directory/'native.measurement.json')
    prepared = s.archive(directory/'prepared.local',old,legacy,prior373,grant,
                         audit_dir/'prepared.pb' if create else None)
    current = s.archive(directory/'final.local',old,legacy,prior373,grant,
                        audit_dir/'final.pb' if create else None)
    s.preserved(initial,initial,prepared,old,restore_only=True)
    checked = s.validate_query(events,prepared,current,base,closed,old,grant)
    s.preserved(initial,prepared,current,old,checked['gain'])
    actual = check_refused(events,measured,directory,initial,grant)
    assert (actual['W'],actual['P']) == (current['header'][10],current['header'][12])
    # This is the reported preserved completed query. Its enclosing native
    # process remains interrupted/exit1 without finish/owner-retirement credit.
    assert checked['call']['finished'] and checked['search']['completed'] and checked['search']['optimal']
    assert not checked['gain'] and current['header'][7:9] == (59882,2)
    assert prepared['whole'] == (audit_dir/'prepared.pb').read_bytes()
    assert current['whole'] == (audit_dir/'final.pb').read_bytes()
    binding = base.bind_whole(current,old,held); base.bind_whole(prepared,old,held); base.metadata(events,held)
    pins = [held.pin(directory/name) for name in REQUIRED_RAW]
    record = dict(status='CORRECTED_OFFLINE_QUERY_VALIDATION_NATIVE_PROCESS_REMAINS_INTERRUPTED',
        source_directory=str(directory),pins=pins,ledger=actual,query=checked,binding=binding,
        prepared_payload=held.pin(audit_dir/'prepared.pb'),final_payload=held.pin(audit_dir/'final.pb'),
        original_native_measurement=measured,native_exit_success=False,owner_finish_or_retirement=False,
        extra_query_calls=0,extra_native_work=0,independent_final_audits_pending=True,campaign_credit=False)
    return events,current,record


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('root','original-grant','closed369'):
        parser.add_argument('--'+name,type=Path,required=True)
    parser.add_argument('--originals-commit',required=True)
    parser.add_argument('--offline-only',action='store_true')
    parser.add_argument('--grant',type=Path)
    args = parser.parse_args(); assert not sys.flags.optimize
    inputs,pins,g = s.read(HERE/'public-inputs.json'),s.read(HERE/'helper-pins.json'),s.read(args.original_grant)
    assert g['authorized_by'] == 'Root' and g['scope'] == 'CURRENT162_ONE_QUERY_RESTORE_LITERAL_CONTROL'
    assert g['utc'] == ORIGINAL_UTC and g['window_seconds'] == 7200
    deadline = datetime.fromisoformat(g['utc']).timestamp()+g['window_seconds']
    assert datetime.fromtimestamp(deadline,timezone.utc).isoformat() == DEADLINE_UTC
    def remaining():
        value = deadline-time.time()
        assert value > 0,'original7200s absolute grant deadline expired; no restarted window'
        return value
    remaining()
    assert g['W_limit'] == s.W_LIMIT and g['P_limit'] == s.P_LIMIT and g['joint_actual_trials'] == s.ACQUIRED+s.REFINED
    assert g['normal_extra_P'] == 0 and 0 < g['call_work'] <= 60000000000 and g['max_prefixes'] == 512
    assert s.sha(HERE/'public-inputs.json') == g['public_inputs_sha256'] and s.sha(HERE/'helper-pins.json') == g['helper_pins_sha256']
    assert g['source_first'] == inputs['source_first']; s.verify(g['source_first'])
    assert len(g['role_caps']) == 8 and sum(g['role_caps'])+75*(1<<28) <= 48<<30
    assert all(0 < c <= 48<<30 for c in g['role_caps'])
    args.adapter = Path(g['frozen_adapter_path']); assert args.adapter.is_absolute() and s.sha(args.adapter) == g['adapter_sha256']
    s.verify(g['compile_record']); s.verify(g['link_record'])  # Opaque unchanged binary/build pins only.
    originals = committed(args.originals_commit)
    support = [s.verify(p) for p in pins['completed_originals']+pins['public_contracts']]
    support += [s.verify(inputs[k]) for k in ('parent_archive','parent_pb','previous_qualified_result','accepted_historical_audit')]
    base = s.definitions(pins['science371_host'],'continued_science371')
    legacy = s.definitions(pins['science372_host'],'continued_science372')
    prior373 = s.definitions(pins['science373_host'],'continued_science373')
    assert s.sha(args.closed369) == pins['closed369_sha256']; closed,old,held = base.helpers(args.closed369)
    assert s.sha(held.MAT) == inputs['original_MAT']['sha256'] and s.sha(held.REF) == inputs['original_reference']['sha256']
    initial_source = Path(inputs['parent_archive']['path']); initial = s.archive(initial_source,old,legacy,prior373,g)
    assert initial['whole'] == Path(inputs['parent_pb']['path']).read_bytes()
    assert initial['header'][7:13] == (59882,2,s.W_LIMIT,s.W0,s.P_LIMIT,s.P0)
    assert initial['value_header'][1] == 5 and initial['header'][35] == 162 and initial['query_cells'] == (1,)+(0,)*36
    old_root,root = Path(g['root']),args.root.resolve(); first = old_root/'science1/query'
    assert old_root.name == 'science374-run1' and root.name == 'science374-rec1' and old_root.parent == root.parent
    assert len(str(old_root)) == len(str(root)), 'retain literal native IO path extents'
    original_grant_pin = held.pin(args.original_grant)
    if args.offline_only:
        assert args.grant is None; root.mkdir(parents=True,exist_ok=False)
        audit_dir = root/'preserved-query'; audit_dir.mkdir(exist_ok=False)
        _,_,offline = offline_query(first,audit_dir,initial,g,base,legacy,prior373,closed,old,held,True)
        offline.update(original_grant=original_grant_pin,originals=originals,original_utc=g['utc'],absolute_deadline_utc=DEADLINE_UTC)
        remaining(); s.write(root/'offline-validation.json',offline); return
    assert args.grant is not None
    continuation = s.read(args.grant)
    assert continuation['authorized_by'] == 'Root' and continuation['scope'] == 'SCIENCE374_INTERRUPTED_QUERY_CONTINUATION'
    assert continuation['root'] == str(root) and continuation['originals_commit'] == args.originals_commit
    assert continuation['exclusive_native_reservation'] and continuation['native_builds_and_checkpoint_drained']
    assert continuation['original_grant'] == original_grant_pin and continuation['absolute_deadline_utc'] == DEADLINE_UTC
    assert continuation['corrected_validator_sha256'] == s.sha(HERE/'run_science374.py')
    assert continuation['continuation_host_sha256'] == s.sha(HERE/'continue_science374.py')
    assert continuation['continuation_plan_sha256'] == s.sha(HERE/'CONTINUATION.md')
    assert Path(continuation['offline_validation']['path']) == root/'offline-validation.json'
    s.verify(continuation['offline_validation']); offline = s.read(root/'offline-validation.json')
    assert offline['original_grant'] == original_grant_pin and offline['originals'] == originals
    assert all(held.pin(p['path']) == p for p in offline['pins'])
    _,first_current,rechecked = offline_query(first,root/'preserved-query',initial,g,base,legacy,prior373,closed,old,held,False)
    assert all(rechecked[k] == offline[k] for k in rechecked)
    all_pins = support+offline['pins']+[original_grant_pin,held.pin(args.grant),held.pin(args.adapter),
        held.pin(HERE/'run_science374.py'),held.pin(HERE/'continue_science374.py'),held.pin(HERE/'CONTINUATION.md')]
    remaining(); s.write(root/'continuation-admission.json',dict(originals=originals,grant=continuation,pins=all_pins,
        original_utc=g['utc'],absolute_deadline_utc=DEADLINE_UTC,remaining_seconds_observed=remaining(),
        arm1_query_not_repeated=True,only_remaining_original_schedule=True,campaign_credit=False))
    current,query_directories,query_ledgers = {'science1':first_current},{'science1':first},{'science1':offline['ledger']}
    final_records,qualifications,forward = {},[],None
    try:
        directory = root/'science2/query'; directory.mkdir(parents=True,exist_ok=False)
        events,measurement,checked = s.measured_call(base,old,held,legacy,prior373,closed,args,g,initial,initial,'query',initial_source,
            directory,first,remaining,refuse_final=True)
        control_current = s.archive(directory/'final.local',old,legacy,prior373,g,directory/'final.pb')
        actual = check_refused(events,measurement,directory,initial,g)
        assert (actual['W'],actual['P']) == (control_current['header'][10],control_current['header'][12])
        for name in ('native.stdout','native.stderr','prepared.local','final.local'):
            assert held.same_bytes(directory/name,first/name), ('literal interrupted CONTROL mismatch',name)
        assert held.same_bytes(directory/'prepared.pb',root/'preserved-query/prepared.pb')
        assert held.same_bytes(directory/'final.pb',root/'preserved-query/final.pb')
        assert held.same_bytes(directory/'boundary-001.pb',directory/'final.pb')
        assert checked['deliberate_final_refusal'] and not checked['adopted']
        s.write(directory/'result.json',dict(status='LITERAL_CONTROL_QUERY_DELIBERATELY_REFUSED_EXIT1_DRAINED',
            measurement=measurement,checker=checked,ledger=actual,native_exit_success=False,owner_finish_or_retirement=False,
            discovery_credit=0,first_query_replayed=False,campaign_credit=False))
        current['science2'],query_directories['science2'],query_ledgers['science2'] = control_current,directory,actual
        for side in ('science1','science2'):
            source = query_directories[side]/'final.local'; directory = root/side/'restore'; directory.mkdir(parents=True,exist_ok=False)
            events,measurement,checked = s.measured_call(base,old,held,legacy,prior373,closed,args,g,initial,current[side],'restore',source,
                directory,forward,remaining)
            actual = s.ledger(events,current[side],g,False)
            final = s.archive(directory/'final.local',old,legacy,prior373,g,directory/'final.pb')
            assert (actual['W'],actual['P']) == (final['header'][10],final['header'][12])
            assert s.summary(events,'final') == list(final['query_cells'][10:])
            assert held.same_bytes(directory/'final.pb',directory/'boundary-001.pb')
            assert (s.one(events,'retirement')['TOTAL'],s.one(events,'retirement')['UA']) == final['header'][7:9]
            assert checked['qualification'] is not None
            assert held.same_bytes(directory/'final.pb',checked['qualification']['payload']['path'])
            if forward:
                for name in ('native.stdout','native.stderr','prepared.local','prepared.pb','final.local','final.pb','boundary-001.pb'):
                    assert held.same_bytes(directory/name,forward/name), ('literal RESTORE CONTROL mismatch',name)
            else: forward = directory
            record = dict(status='FRESH_RESTORE_FINISHED_RETIRED_AND_INDEPENDENTLY_QUALIFIED',measurement=measurement,checker=checked,
                ledger=actual,owned_final_after_retirement=held.pin(directory/'final.pb'),native_whole_method='Fitch',
                independent_whole_method='actually_executed_four_state_Sankoff',current_language=base.inventory(final),campaign_credit=False)
            s.write(directory/'result.json',record); final_records[side] = record
            qualifications.append(dict(arm=side,qualification=checked['qualification'])); current[side] = final; remaining()
        assert all(held.pin(p['path']) == p for p in all_pins)
        costs = {side:dict(new_W=query_ledgers[side]['new_W']+final_records[side]['ledger']['new_W'],
                           new_P=query_ledgers[side]['new_P']+final_records[side]['ledger']['new_P']) for side in current}
        final = current['science1']; q = final['query_cells']
        assert all(v['new_W'] == final['header'][10]-s.W0 and v['new_P'] == final['header'][12]-s.P0 for v in costs.values())
        s.write(root/'result.json',dict(status='INTERRUPTED_QUERY_PRESERVED_LITERAL_REFUSAL_CONTROL_AND_FRESH_RESTORES_QUALIFIED',
            TOTAL=final['header'][7],UA=final['header'][8],target=59699,gap=max(0,final['header'][7]-59699),whole_gain=59882-final['header'][7],
            W=final['header'][10],P=final['header'][12],W_limit=s.W_LIMIT,P_limit=s.P_LIMIT,
            native_whole_method='Fitch',independent_whole_method='actually_executed_four_state_Sankoff',
            native_physical_costs_by_arm=costs,physical_new_W_both_arms=sum(v['new_W'] for v in costs.values()),
            physical_new_P_both_arms=sum(v['new_P'] for v in costs.values()),inherited_W_once=s.W0,inherited_P_once=s.P0,
            historical_counter_audit_physical_cost_separate=True,joint_actual_trials=s.ACQUIRED+s.REFINED,
            scientific_query_calls_total=1,CONTROL_query_calls_total=1,extra_arm1_query_calls=0,CONTROL_discovery_credit=0,
            query_processes_exit1_interrupted=True,query_process_finish_or_retirement_credit=False,
            query=offline['query'],input_language_search_completed=bool(q[33]),input_language_optimal=bool(q[34]),
            current_language_closed=bool(q[33] and q[34] and q[16] == final['value_header'][1]),
            executed_final_qualifications=qualifications,actually_executed_final_qualifications=2,
            complete_semantic_survivors=True,CONTROL_literal=True,no_new_acquisition_refinement_or_domain=True,
            original_utc=g['utc'],absolute_deadline_utc=DEADLINE_UTC,original_window_seconds=g['window_seconds'],
            remaining_seconds_at_completion=remaining(),global_optimum_claim=False,forced_gain=False,timing_win_claim=False,campaign_credit=False))
    except BaseException as exc:
        s.write(root/'continuation-failure.json',dict(status='STOP_PRESERVE_ACTUAL_PREFIX_NO_AUTOMATIC_RETRY_REFILL',error=repr(exc),
            original_query_unchanged=True,raw_owned_prefixes_preserved=True,unreported_work='unknown; never inferred zero',campaign_credit=False))
        raise


if __name__ == '__main__': main()
