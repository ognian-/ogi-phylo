"""ORIGINAL V3 public observers; Root alone imports/executes.

The V3 compound gate compares newly recalibrated cold and warm records from
one actual process. Historical V2 publication recovery grants no cold-record
reuse or relaxation of future complete-record numerical equality.
"""
import importlib.util
from pathlib import Path

HERE=Path(__file__).resolve().parent
spec=importlib.util.spec_from_file_location('science376v3_closed_v2_observer',HERE/'check_science376v2.py')
v2=importlib.util.module_from_spec(spec); spec.loader.exec_module(v2)
c=v2.c
FORK_W,FORK_P=396272644381,556613992091
PREFIX_W,PREFIX_P=81382568399,120851322568


def restored_gate(events,source,s):
    return v2.restored_gate(events,source,s)


def prepared_gate(events,source,warm,step,s):
    assert step['mode']=='compound' and len(step['sessions'])==3
    boundary=s.one([row for row in c.rows(events,'state') if row.get('label')=='warm-boundary'],'state')
    assert (boundary['W'],boundary['P'])==(warm['header'][10],warm['header'][12])
    # This read-only prefix/label view feeds the CLOSED validator its existing
    # final-boundary name. It creates no checkpoint, PB, event or score receipt.
    view=[]
    for row in events[:events.index(boundary)+1]:
        item=dict(row)
        if item['phase']=='state' and item.get('label')=='warm-boundary': item['label']='boundary-001'
        view.append(item)
    result=v2.prepared(view,source,warm,dict(step,mode='prepared',pilot=True),s)
    result.update(protocol_version=3,comparison_basis='same_process_newly_recalibrated_cold_and_warm',
                  historical_cold_reused=False,future_numerical_equality_relaxed=False)
    return result


def ledger(events,source,g,step,s,closed_ledger,effective_work):
    assert step['mode'] in ('compound','restore')
    compound=step['mode']=='compound'
    if compound:
        assert len(step['sessions'])==3 and 0<effective_work<=step['query_cap']<=c.W_LIMIT
        transport=dict(step,mode='query',work=effective_work)
    else:
        assert not step['sessions']
        transport=step
    # The CLOSED V1 ledger already charges successive prepared-session totals
    # as well as the query call, while retaining each actual persistence cost.
    result=closed_ledger(events,source,g,transport,s)
    assert len(c.rows(events,'restore'))==1
    assert len(c.rows(events,'checkpoint'))==(2 if compound else 1)
    snapshots=c.rows(events,'snapshot')
    assert [row['file'] for row in snapshots]==(['warm.local','final.local'] if compound else ['final.local'])
    assert all(row['okay'] for row in snapshots)
    assert len(c.rows(events,'query_admission'))==int(compound)
    done=s.one(events,'phase_complete')
    assert done['protocol_version']==3 and done['presearch_checkpoint_calls']==0
    assert done['warm_checkpoint_calls']==done['query_calls']==int(compound)
    assert done['prepared_sessions']==(3 if compound else 0) and done['restore_only']==(not compound)
    return dict(result,protocol_version=3,native_restore_calls=1,final_checkpoint_calls=1,
                warm_checkpoint_calls=int(compound),presearch_checkpoint_calls=0)


def query_admission(events,warm,step,s):
    assert step['mode']=='compound' and 0<step['query_cap']<=c.W_LIMIT
    row=s.one(events,'query_admission')
    remaining=c.W_LIMIT-warm['header'][10]
    effective=min(step['query_cap'],remaining)
    assert effective>0
    assert row['requested_cap']==step['query_cap'] and row['actual_remaining']==remaining
    assert row['effective_work']==effective and row['prefixes']==step['prefixes']
    assert (row['before_W'],row['before_P'])==(warm['header'][10],warm['header'][12])
    boundary=s.one([item for item in c.rows(events,'state') if item.get('label')=='warm-boundary'],'state')
    assert events.index(boundary)<events.index(row)
    return dict(row,status='ACTUAL_OWNER_REMAINING_W_CLAMP_BOUND')


def past_failed_warm(events,source,current,request,g,s,old):
    """Recover only the actual V2 publication whose strict pilot gate failed.

    Its native publication is checked independently of the rejected historical
    cold/warm comparison. No historical cold record becomes a fixed-baseline
    control; future V3 compound comparisons still run the strict CLOSED rule.
    """
    assert (source['header'][10],source['header'][12])==(375044178651,540941009862)
    assert (current['header'][10],current['header'][12])==(FORK_W,FORK_P)
    assert current['value_header'][1]==41 and current['header'][35]==205
    assert request['mode']=='prepared' and len(request['sessions'])==1
    assert request['sessions'][0]['close']=='publish' and len(request['sessions'][0]['starts'])==2
    checked=v2.prepared(events,source,current,dict(request,mode='prepared',pilot=False),s)
    assert not checked['adopted'] and checked['pilot'] is None
    last=checked['sessions'][0]['last']
    assert last['published'] and not any(last[key] for key in ('adopted','cancelled','discarded','error_code'))
    c.preserved(source,source,current,old,s,'prepared',False)
    expected=dict(attempts=5,finished=1,failures=1,discards=3,adoptions=0,work=61761911539,
                  candidates_scored=497688,seed_evaluations=4,starts_started=4,starts_completed=4,
                  accepted_nni=21,accepted_spr=9,retained=34)
    assert current['refinement']['prepared']['summary']==expected
    assert current['joint_trials']==4867054 and current['refinement']['acquisition_trials']==2299696
    assert current['epoch'][8]==c.ACQUIRED
    assert not any(c.rows(events,phase) for phase in ('query','query_admission','retirement','phase_complete'))
    restores=c.rows(events,'restore'); checkpoints=c.rows(events,'checkpoint')
    assert len(restores)==len(checkpoints)==1
    snapshots=c.rows(events,'snapshot'); assert len(snapshots)==1
    assert snapshots[0]['file']=='final.local' and snapshots[0]['okay']
    w,p=source['header'][10],source['header'][12]; session_work={}
    for row in events:
        phase=row['phase']
        if phase=='restore':
            assert row['completed'] and row['restored'] and not row['cancelled'] and row['extra_P']==row['work']
            assert row['reload_fresh'] and 0<row['reload_work']<=row['work']
            assert (row['reload_TOTAL'],row['reload_UA'])==source['header'][7:9]
            assert (row['leaves'],row['sites'],row['classes'])==(33039,29903,14966)
            p+=row['work']
        elif phase=='checkpoint':
            assert row['completed'] and row['published'] and not row['cancelled']
            assert row['source_fresh'] and row['reload_fresh'] and row['source_work']>0 and row['reload_work']>0
            assert row['source_work']+row['reload_work']<=row['work']
            assert (row['source_TOTAL'],row['source_UA'])==current['header'][7:9]==(row['reload_TOTAL'],row['reload_UA'])
            p+=row['work']
        elif phase=='prepared_operation':
            assert (row['before_W'],row['before_P'])==(w,p)
            prior=session_work.get(row['session'],0); assert row['work']>=prior
            w+=row['work']-prior; session_work[row['session']]=row['work']
        elif phase in ('budget','destroyed_budget','budget_before_query','budget_after_query'):
            assert row['limit']==g['role_caps'][s.ROLES.index(row['role'])]
            assert 0<=row['scratch']<=row['current']<=row['peak']<=row['limit'] and row['scratch_peak']<=row['peak']
            if phase=='destroyed_budget': assert not row['current']
        elif phase=='provider': assert not row['current']
        elif phase=='source_policy': assert not row['source_score_reused']
        if phase in ('restore','checkpoint','prepared_operation','state'):
            assert (row['W'],row['P'])==(w,p)
        if phase=='state':
            assert row['W_limit']==c.W_LIMIT and row['P_limit']==c.P_LIMIT
            assert row['loci']==1 and row['RNG']==c.RNG and row['ready'] and row['retained']
        assert w<=c.W_LIMIT and p<=c.P_LIMIT
    assert len(session_work)==1 and session_work[0]==21228465730
    assert (w,p)==(FORK_W,FORK_P)
    assert (w-source['header'][10],p-source['header'][12])==(21228465730,15672982229)
    destroyed=s.one(events,'destroyed'); assert destroyed['result']==1 and destroyed['providers_zero']
    assert len(c.rows(events,'destroyed_budget'))==len(s.ROLES)
    return dict(status='FAILED_V2_STRICT_PILOT_GATE_WITH_ACTUAL_PUBLICATION_CHECKED',
                new_W=21228465730,new_P=15672982229,publication_checked=checked,
                native_success=False,owned_finish_receipt=False,normal_final_restore=False,
                unknown_unreported_work=False,recalibration_required=True,
                historical_cold_reuse_allowed=False,future_numerical_equality_relaxed=False,
                native_restore_calls=1,final_checkpoint_calls=1,presearch_checkpoint_calls=0,
                prepared_summary=expected,joint_trials=4867054,acquisition_base=2299696,
                fork_W=FORK_W,fork_P=FORK_P,live_exact_key_diversity_credit=0)
