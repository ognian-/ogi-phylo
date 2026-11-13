#!/usr/bin/env python3
"""ORIGINAL observer; Root alone imports or executes this file.

The unchanged public307 archive and completed prepared laws reuse the closed
Science378 observer. New live SPR/H fields are diagnostic subsets, not bills.
"""
import hashlib
import importlib.util
import json
from pathlib import Path

HERE=Path(__file__).resolve().parent
_pin=json.loads((HERE/'pins.json').read_text())['closed_checker']
assert hashlib.sha256(Path(_pin['path']).read_bytes()).hexdigest()==_pin['sha256']
_spec=importlib.util.spec_from_file_location('science379_closed378_observer',_pin['path'])
_old=importlib.util.module_from_spec(_spec); _spec.loader.exec_module(_old)
for _name in dir(_old):
    if not _name.startswith('_'): globals()[_name]=getattr(_old,_name)
_backend=None
_scratch_cap=None


def configure(backend,scratch_cap):
    global _backend,_scratch_cap
    assert backend in ('old_first','first_h') and type(scratch_cap) is int and scratch_cap>0
    _backend,_scratch_cap=backend,scratch_cap


def validate_prepared(events,before,after,request,index,basis,closed375,prior_summary=None):
    result=_old.validate_prepared(events,before,after,request,index,basis,closed375,prior_summary)
    assert _backend in ('old_first','first_h')
    result['input_scope']=dict(whole_sha256=hashlib.sha256(before['whole']).hexdigest(),
        members=before['initial_members'][request['target']],protected=before['metadata']['protected'],
        joint_before=result['summary']['candidates_scored']+result['summary']['seed_evaluations']-result['last']['candidates_scored']-result['last']['seed_evaluations'],
        trial_ceiling=before['epoch'][24],full_patterns=14966)
    bank=after['terminal_bank'] if after is not None and result['new_bank_captured'] else None
    result['actual_terminal_bank']=bank
    if _backend=='old_first':
        result['spr_diagnostics']=dict(available=False,reason='immutable legacy image predates live SPR/H export; missing is not zero')
        return result
    counters=('spr_scan_work','spr_candidates_scored','spr_cuts_completed','spr_tiles','spr_frozen_cells','spr_patched_cells','spr_reused_rows',
        'spr_batches_started','spr_batches_completed','spr_batch_freezes','spr_batch_cut_replays','spr_batch_target_class_leases','spr_batch_copy_bytes')
    gauges=('spr_batch_requested','spr_batch_max_cuts_used','spr_batch_metadata_capacity_bytes','spr_batch_subtotal_capacity_bytes','spr_batch_outside_capacity_bytes','spr_scratch_peak_bytes')
    previous=dict.fromkeys(counters+gauges,0); diagnostics=[]
    for operation in result['operations']:
        assert operation['spr_scope']=='live_session_totals' and operation['spr_accounting']=='diagnostic_subset'
        assert operation['spr_scratch_peak_scope']=='provider_lifetime'
        for key in counters+gauges:
            value=operation[key]; assert type(value) is int and value>=previous[key]; previous[key]=value
        assert operation['spr_attempted'] in (0,1)
        assert operation['spr_work']==operation['spr_scan_work'] and operation['spr_batch_target_rows']==operation['spr_batch_target_class_leases']
        assert operation['spr_batch_target_rows_units']=='target_class_leases'
        assert operation['spr_scan_work']<=operation['search_work'] and operation['spr_candidates_scored']<=operation['candidates_scored']
        assert operation['spr_batch_copy_bytes']<=operation['copy_bytes']
        assert operation['spr_batches_completed']<=operation['spr_batches_started']
        assert 0<=operation['spr_scratch_entry_bytes']<=operation['spr_scratch_peak_bytes']<=_scratch_cap
        assert 0<=operation['spr_scratch_return_bytes']<=operation['spr_scratch_peak_bytes']
        assert operation['spr_batch_requested']<=1 and operation['spr_batch_max_cuts_used']<=1
        if operation['spr_cuts_completed']: assert operation['spr_attempted']
        if operation['spr_batches_started'] or operation['spr_batch_outside_capacity_bytes']:
            assert operation['spr_attempted'] and operation['spr_batch_requested']==1
        diagnostics.append({key:value for key,value in operation.items() if key.startswith('spr_')})
    result['spr_diagnostics']=dict(available=True,scope='live_session_totals',accounting='subset_of_existing_W_J_copies',
        reports=diagnostics,closing=diagnostics[-1],provider_peak_scope='external_scratch_provider_lifetime',
        H_capacity_scope='logical_payload_capacity_not_provider_allocation_or_fit_guarantee',target_rows_scope='completed_target_class_leases_not_candidates')
    return result
