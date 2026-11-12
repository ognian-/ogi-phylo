"""ORIGINAL V2 public observers; Root alone imports/executes.

No presearch snapshot is produced or inferred. The closed V1 scientific
validators are reused through explicit state/debit field aliases only.
"""
import importlib.util
from pathlib import Path

HERE=Path(__file__).resolve().parent
spec=importlib.util.spec_from_file_location('science376v2_closed_observer',HERE/'check_science376.py')
c=importlib.util.module_from_spec(spec); spec.loader.exec_module(c)
FORK_W,FORK_P=375044178651,540941009862
PREFIX_W,PREFIX_P=60154102669,105178340339


def restored_gate(events,source,s):
    restore=s.one(events,'restore'); state=s.one([row for row in events if row.get('label')=='restored-gate'],'state')
    assert restore['completed'] and restore['restored'] and not restore['cancelled'] and restore['extra_P']==restore['work']
    assert restore['reload_fresh'] and 0<restore['reload_work']<=restore['work']
    assert (restore['reload_TOTAL'],restore['reload_UA'])==source['header'][7:9]
    assert (restore['leaves'],restore['sites'],restore['classes'])==(33039,29903,14966)
    assert (state['W'],state['P'])==(source['header'][10],source['header'][12]+restore['work'])
    assert (state['TOTAL'],state['UA'])==source['header'][7:9] and state['revision']==source['value_header'][1]
    assert (state['values'],state['retired_ports'],state['retired_contexts'])==(source['header'][35],source['header'][40],source['header'][41])
    assert state['loci']==1 and state['RNG']==c.RNG and state['ready'] and state['retained']
    assert not [row for row in events if row.get('label')=='prepared']
    assert not [row for row in events if row['phase'] in ('checkpoint','snapshot')]
    return dict(status='ACTUAL_FRESH_NATIVE_RESTORE_AND_METADATA_BOUND',snapshot_created=False,
                source_archive_P=source['header'][12],actual_owner_P=state['P'],restore_work=restore['work'])


def prepared(events,before,current,step,s):
    # A CLOSED client validator names its input state "prepared" and its
    # acquisition debit "acquire_work". V2 supplies an actual restored-gate
    # state and an explicit debit. This read-only field view creates no event,
    # checkpoint, PB or score receipt; full raw literal checks use actual bytes.
    view=[]
    for row in events:
        item=dict(row)
        if item['phase']=='state' and item.get('label')=='restored-gate': item['label']='prepared'
        if item['phase']=='open_fences':
            assert item['allowances_unchanged'] and item['inventory_unchanged'] and item['acquire_work_debit']==0
            assert item['before_W']==item['after_W'] and item['before_P']==item['after_P']
            assert 'acquire_metric_work' in item and 'acquire_work' not in item
            item['acquire_work']=item['acquire_work_debit']
        view.append(item)
    result=c.validate_prepared(view,before,current,step,s)
    result.update(input_snapshot_created=False,input_authority='actual_native_restore_plus_pinned_source_archive',protocol_version=2)
    return result


def ledger(events,source,g,step,s,closed_ledger):
    result=closed_ledger(events,source,g,step,s)
    assert len(c.rows(events,'restore'))==len(c.rows(events,'checkpoint'))==1
    snapshots=c.rows(events,'snapshot'); assert len(snapshots)==1 and snapshots[0]['file']=='final.local' and snapshots[0]['okay']
    done=s.one(events,'phase_complete')
    assert done['protocol_version']==2 and done['presearch_checkpoint_calls']==0
    return dict(result,native_restore_calls=1,final_checkpoint_calls=1,presearch_checkpoint_calls=0)


def failed_pilot(events,parent,prepared_boundary,failed,request,g,s):
    """Actual R2 cold prefix plus the original cumulative-work fence mistake."""
    assert (parent['header'][10],parent['header'][12])==(344321061272,514646420908)
    assert (failed['header'][10],failed['header'][12])==(FORK_W,FORK_P)
    assert request['mode']=='prepared' and request['pilot'] and len(request['sessions'])==3
    cold=request['sessions'][:2]; warm=request['sessions'][2]
    assert cold[0]['starts']==[[0,0,0]] and cold[1]['starts']==[[5,376037064,64]] and warm['starts']==[cold[0]['starts'][0],cold[1]['starts'][0]]
    for item in (prepared_boundary,failed):
        for key in ('whole','identity','language','raw','value_header','metadata','durable_rows','selected','changed_members','epoch_tail','initial_members','query_cells'):
            assert item[key]==parent[key],('failed pilot changed committed carrier/language/identity',key)
        assert item['epoch'][:2]==parent['epoch'][:2] and item['epoch'][6:]==parent['epoch'][6:]
        assert item['header'][35:42]==parent['header'][35:42]; c.same_old(parent,item); s.minima(parent,item)
    expected=dict(attempts=4,finished=0,failures=1,discards=3,adoptions=0,work=40533445809,
                  candidates_scored=190762,seed_evaluations=2,starts_started=2,starts_completed=2,accepted_nni=14,accepted_spr=3,retained=18)
    assert failed['refinement']['prepared']['summary']==expected and failed['joint_trials']==4560126
    assert failed['refinement']['acquisition_trials']==1992768 and failed['epoch'][8]==1802004
    requests=c.rows(events,'prepared_request'); targets=c.rows(events,'target'); assert len(requests)==len(targets)==3
    running=dict(parent['refinement']['prepared']['summary']); controls=[]; w=parent['header'][10]
    costs=(10052857990,10859731497,9810527892)
    for i,root_request in enumerate(request['sessions']):
        assert root_request['initial_part']==root_request['part']==37 and tuple(root_request['members'])==parent['initial_members'][37]
        assert targets[i]['members']==root_request['members'] and targets[i]['role']==0
        operations=c.rows(events,'prepared_operation',i); assert operations[0]['operation']=='begin' and operations[-1]['operation']=='discard'
        assert operations[0]['before_W']==w; before_work=0; prior=dict.fromkeys(c.ACTUAL_COUNTERS,0)
        for ordinal,op in enumerate(operations):
            assert op['op']==ordinal and op['before_W']==w and op['error']==0 and not op['cancelled'] and not op['stale']
            for key in c.ACTUAL_COUNTERS: assert op[key]>=prior[key]; prior[key]=op[key]
            assert sum(op[key] for key in c.PHASES)==op['work']
            w+=op['work']-before_work; before_work=op['work']; assert op['W']==w
        closing=operations[-1]; assert closing['work']==costs[i] and not closing['open']
        last=c.single(events,'prepared_last',i,origin='closed-inspect'); aggregate=c.single(events,'prepared_summary',i,origin='closed-inspect')
        assert last['work']==costs[i] and last['discarded'] and not any(last[key] for key in ('published','adopted','cancelled','error_code','new_contexts','retired_ports','retired_contexts'))
        assert (last['input_revision'],last['result_revision'],last['part'])==(25,25,37)
        assert last['declared']==root_request['starts']+[[0,0,0]]*(8-len(root_request['starts']))
        for key,native in (('neighborhoods','max_neighborhoods'),('spr','max_spr_escapes'),('retain','retain_limit')):
            assert last[native]==root_request[key]
        live=c.rows(events,'prepared_start',i,closing['op']); assert len(live)==len(root_request['starts'])
        for key in ('candidates_scored','seed_evaluations','accepted_nni','accepted_spr'):
            assert sum(row[key] for row in live)==closing[key]==last[key]
        delta=dict.fromkeys(c.AGG,0); delta.update(attempts=1,discards=1,work=costs[i])
        for key in c.AGG[6:]: delta[key]=last[key]
        for key in c.AGG: assert aggregate[key]==running[key]+delta[key]
        running={key:aggregate[key] for key in c.AGG}
        closed=c.single(events,'prepared_closed',i)
        assert not any(closed[key] for key in ('open','live_work','live_starts','live_node_class_cells','live_edge_class_cells','close_error'))
        if i<2:
            assert closed['usable'] and closing['completed'] and live[0]['finished'] and live[0]['stop'] in (1,2,3,4,5)
            assert last['candidates_scored']==(36960,153802)[i] and last['seed_evaluations']==1 and last['retained']==(2,16)[i]
            assert (live[0]['seed_kind'],live[0]['generator_seed'],live[0]['generator_depth'])==tuple(root_request['starts'][0])
            controls.append(dict(request=root_request,last={key:last[key] for key in c.LAST},operations=operations,starts=live))
        else:
            assert not closed['usable'] and not closing['completed'] and not last['starts_started']
            assert [row['operation'] for row in operations]==['begin','discard'] and not closing['search_work']
    assert w==FORK_W and running==expected
    probe=s.one(events,'open_fences')
    assert probe['session']==2 and probe['scope']=='open_owner_refusal_observation_with_WORK1' and not probe['fence_order_proven']
    assert all(probe[key]==6 for key in ('query_error','refine_error','acquire_error','checkpoint_error'))
    assert not any(probe[key] for key in ('checkpoint_okay','query_work','refine_work','checkpoint_work','checkpoint_file'))
    assert probe['acquire_work']==probe['before_W']==probe['after_W']==375044178555 and probe['before_P']==probe['after_P']
    baseline=s.one([row for row in c.rows(events,'state') if row['label']=='prepared'],'state')
    for row in c.rows(events,'state'):
        for key in c.STATE_INVENTORY: assert row[key]==baseline[key]
    w,p=parent['header'][10],parent['header'][12]; used={}; restores=checkpoints=0
    for row in events:
        if row['phase']=='restore':
            restores+=1; assert row['completed'] and row['restored'] and row['reload_fresh'] and row['extra_P']==row['work']; p+=row['work']
            assert (row['reload_TOTAL'],row['reload_UA'])==parent['header'][7:9]
        elif row['phase']=='checkpoint':
            checkpoints+=1; assert row['completed'] and row['published'] and row['source_fresh'] and row['reload_fresh']; p+=row['work']
            assert (row['source_TOTAL'],row['source_UA'])==(row['reload_TOTAL'],row['reload_UA'])==parent['header'][7:9]
        elif row['phase']=='prepared_operation':
            old=used.get(row['session'],0); w+=row['work']-old; used[row['session']]=row['work']
        elif row['phase']=='destroyed_budget': assert not row['current']
        elif row['phase']=='provider': assert not row['current']
        elif row['phase']=='source_policy': assert not row['source_score_reused']
        if row['phase'] in ('restore','checkpoint','prepared_operation','state'): assert (row['W'],row['P'])==(w,p)
    assert restores==1 and checkpoints==2 and (w,p)==(FORK_W,FORK_P)
    assert s.one(events,'destroyed')['result']==1 and s.one(events,'destroyed')['providers_zero']
    assert not c.rows(events,'retirement') and not c.rows(events,'phase_complete')
    return dict(status='FAILED_PILOT_COLD_CONTROLS_COMPLETE_WARM_DISCARDED_BY_ORIGINAL_FENCE_PREMISE',
                native_success=False,owned_finish_receipt=False,normal_final_restore=False,unknown_unreported_work=False,
                new_W=FORK_W-parent['header'][10],new_P=FORK_P-parent['header'][12],cold_controls=controls,
                original_warm_request=warm,prepared_summary=expected,joint_trials=4560126,acquisition_base=1992768,
                fork_W=FORK_W,fork_P=FORK_P,live_exact_key_diversity_credit=0)
