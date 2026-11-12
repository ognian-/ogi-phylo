#!/usr/bin/env python3
"""Root-only explicit LARGE experiment, actual CP gates and literal CONTROL.

Reuse CLOSED original mask/four-state qualifiers; no host topology proposal or
objective scorer. Source authoring alone grants no execution or allowances.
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
import traceback

sys.dont_write_bytecode=True
HERE=Path(__file__).resolve().parent
def module(name,path):
    spec=importlib.util.spec_from_file_location(name,path); value=importlib.util.module_from_spec(spec); spec.loader.exec_module(value); return value
c=module('science377_original_public_checker',HERE/'check_science377.py')
FILES=('adapter377r3.cpp','run_science377.py','check_science377.py','client-schema.md','CONTRACT.md','proposal.json','closed-pins.json','proposed-CMake.cmake')
OLD_FILES=('adapter377.cpp',*FILES[1:])
FORK_W,FORK_P=683688028090,634313803308
PREFIX_W,PREFIX_P=211798486498,35729950241
RESTORE_P_PREFIX=5030467426
SHARED_P=PREFIX_P
QUERY_W,QUERY_P=24823571387,15633145394
WINDOW_START='2026-11-12T14:01:36.607834+00:00'
WINDOW_SECONDS=18000
KIND={'current':0,'independent':4,'perturbed':5}


def integer(value,minimum=0,maximum=c.MASK):
    assert type(value) is int and minimum<=value<=maximum; return value


def support(args):
    p=json.loads((HERE/'closed-pins.json').read_text()); item=p['closed374_host']
    assert hashlib.sha256(Path(item['path']).read_bytes()).hexdigest()==item['sha256']
    s=module('science377_closed374',item['path']); pins=[s.verify(p[key]) for key in ('closed374_host','closed375_catalog','closed375_checker','closed376_checker','closed376_client','parent_archive','parent_pb','previous_result')]
    pins += [s.verify(item) for item in p['public_contracts']]
    catalog=s.read(p['closed375_catalog']['path'])
    pins += [s.verify(catalog[key]) for key in ('science371_host','science372_host','science373_host','science374_host')]
    pins += [s.verify(item) for item in catalog['completed_originals']]
    base=s.definitions(catalog['science371_host'],'science377_closed371')
    legacy=s.definitions(catalog['science372_host'],'science377_closed372')
    prior373=s.definitions(catalog['science373_host'],'science377_closed373')
    closed375=s.definitions(p['closed375_checker'],'science377_closed375')
    closed376=s.definitions(p['closed376_checker'],'science377_closed376')
    closed,old,held=base.helpers(args.closed369)
    pins.append(held.pin(args.closed369))
    return s,p,pins,base,legacy,prior373,closed375,closed376,closed,old,held


def normalize(raw,g):
    mode=raw['mode']; assert mode in ('experiment','continuation','restore')
    result={key:integer(raw[key],1,c.OPIMUM) for key in ('kernel_work','initialization_W_cap','import_P_cap','checkpoint_P_cap','clade_work_cap')}
    result.update(mode=mode,W_limit=integer(g['W_limit'],c.W0,c.MAXIMUM),P_limit=integer(g['P_limit'],c.P0,c.MAXIMUM),
                  W_spent=integer(raw['W_spent'],c.W0,g['W_limit']),P_spent=integer(raw['P_spent'],c.P0,g['P_limit']),
                  acquisition_seed=integer(g['acquisition_seed']),max_loci=integer(g['max_loci'],1,16),
                  expected_TOTAL=integer(raw['expected_TOTAL']),expected_UA=integer(raw['expected_UA']),operations=[])
    result['restore_P_prefix']=integer(raw['restore_P_prefix'],0,result['P_limit']-result['P_spent'])
    if mode=='restore': assert not result['restore_P_prefix']
    assert result['expected_UA']<=result['expected_TOTAL']
    result['input_caps']=[integer(v,1,1<<40) for v in raw['input_caps']]; assert len(result['input_caps'])==4
    for operation in raw['operations']:
        assert operation['kind'] in ('prepared','query')
        if operation['kind']=='query':
            item=dict(kind='query',work=integer(operation['work'],1,c.OPIMUM),prefixes=integer(operation['prefixes'],1,512))
        else:
            item=dict(kind='prepared',target=integer(operation['target'],0,1),close=operation['close'],work=integer(operation['work'],1,c.OPIMUM),
                neighborhoods=integer(operation['neighborhoods'],1,512),spr=integer(operation['spr'],0,128),retain=integer(operation['retain'],1,16),
                publish_work=integer(operation['publish_work'],1,c.OPIMUM),fences=operation['fences'],starts=[],advances=[])
            assert item['close'] in ('discard','publish') and type(item['fences']) is bool and not item['fences']
            assert item['publish_work']<=item['work']
            for start in operation['starts']:
                kind=KIND[start['kind']]; seed=integer(start['seed']); depth=integer(start['depth'],0,64)
                assert (kind!=0 or seed==depth==0) and (kind!=4 or depth==0) and (kind!=5 or depth>0)
                item['starts'].append([kind,seed,depth])
            assert 1<=len(item['starts'])<=8
            for advance in operation['advances']:
                item['advances'].append(dict(start=integer(advance['start'],0,len(item['starts'])-1),
                    neighborhoods=integer(advance['neighborhoods'],1,512),work=integer(advance['work'],1,item['work'])))
            assert 1<=len(item['advances'])<=512
            order=[a['start'] for a in item['advances']]; assert order==sorted(order) and set(order)==set(range(len(item['starts'])))
        result['operations'].append(item)
    assert len(result['operations'])<=16
    if mode=='experiment':
        assert (result['W_spent'],result['P_spent'],result['expected_TOTAL'],result['expected_UA'])==(c.W0,c.P0,59879,2)
        assert [op['kind'] for op in result['operations']]==['prepared','prepared','query','prepared','prepared']
        a,b,q,d,e=result['operations']
        assert a['close']=='discard' and all(op['close']=='publish' for op in (b,d,e))
        assert [op['target'] for op in (a,b,d,e)]==[0,0,0,1]
        assert a['starts']==[[0,0,0]] and [start[0] for start in b['starts']]==[0,5,4]
        assert all(a[key]==b[key] for key in ('work','neighborhoods','spr','retain','publish_work'))
        assert a['advances']==[dict(row,start=0) for row in b['advances'] if row['start']==0]
        assert sum(op['work'] for op in result['operations'])+result['initialization_W_cap']<=result['W_limit']-c.W0
        assert result['import_P_cap']+4*result['checkpoint_P_cap']+g['normal_restore_P_reserve']<=result['P_limit']-c.P0
    elif mode=='continuation':
        assert [op['kind'] for op in result['operations']]==['prepared','prepared']
        assert [op['target'] for op in result['operations']]==[0,1]
        assert all(op['close']=='publish' for op in result['operations']) and not result['restore_P_prefix']
        assert sum(op['work'] for op in result['operations'])<=result['W_limit']-result['W_spent']
        assert 3*result['checkpoint_P_cap']+g['normal_restore_P_reserve']<=result['P_limit']-result['P_spent']
    else: assert not result['operations']
    return result


def token_cells(step):
    cells=[2,{'experiment':0,'restore':2,'continuation':3}[step['mode']],step['W_limit'],step['P_limit'],step['W_spent'],step['P_spent'],
           step['acquisition_seed'],step['max_loci'],step['kernel_work'],step['initialization_W_cap'],step['import_P_cap'],
           step['checkpoint_P_cap'],step['clade_work_cap'],*step['input_caps'],step['expected_TOTAL'],step['expected_UA'],len(step['operations']),step['restore_P_prefix']]
    for operation in step['operations']:
        if operation['kind']=='query': cells.extend((1,operation['work'],operation['prefixes']))
        else:
            row=operation
            cells.extend((0,int(row['close']=='publish'),row['target'],row['work'],row['neighborhoods'],row['spr'],row['retain'],
                          len(row['starts']),len(row['advances']),row['publish_work'],int(row['fences'])))
            for start in row['starts']: cells.extend(start)
            for advance in row['advances']: cells.extend((advance['start'],advance['neighborhoods'],advance['work']))
    return cells


def tokens(step,path):
    with path.open('x') as out: out.write('\n'.join(map(str,token_cells(step)))+'\n')


def old_parent(p,s,old):
    data=Path(p['parent_archive']['path']).read_bytes(); stream=old.framed(data,b'L3LOCA3\0',b'L3LOCE3\0'); stream.take(8); h=stream.record(48)
    assert h[:3]==(3,1,6) and h[4:9]==(33039,29903,14966,59879,2)
    assert (h[10],h[12])==(c.W0,c.P0)
    sections=[stream.take(n) for n in h[31:37]]; stream.end(); assert sections[0]==Path(p['parent_pb']['path']).read_bytes()
    previous=s.read(p['previous_result']['path'])
    assert previous['status']=='V3_SUFFIX_STAGE_QUALIFIED_LITERAL_CONTROL' and previous['normal_final_restore_completed']
    assert (previous['campaign_baseline_W_once']+previous['all_native_process_new_W'],previous['campaign_baseline_P_once']+previous['all_native_process_new_P'])==(567127095663,693142881633)
    assert previous['final_archives']['science1']['sha256']==p['parent_archive']['sha256']
    return dict(old_archive=p['parent_archive'],old_payload=p['parent_pb'],old_full_history_preserved=True,imported_history=False,
                carried_owner_W=c.W0,carried_owner_P=c.P0,previous_result=p['previous_result'],
                prior_all_native_physical_W_once=567127095663,prior_all_native_physical_P_once=693142881633,
                old_identity=sections[1])


def compare_control(cold,warm,closed376):
    a,b=cold['starts'][0],warm['starts'][0]
    same_policy=all(cold['last'][key]==warm['last'][key] for key in ('max_neighborhoods','max_spr_escapes','retain_limit'))
    comparable=same_policy and all(row['finished'] and row['seed_evaluations']==1 and row['stop'] in (1,2,3,4,5) and not row['duplicate_starts'] for row in (a,b))
    differences={key:[a[key],b[key]] for key in closed376.NUMERICAL if a[key]!=b[key]}
    if comparable: assert not differences,('same-basis complete CURRENT numerical mismatch',differences)
    return dict(status='COMPLETE_RESOURCE_FREE_CURRENT_NUMERICAL_EQUALITY' if comparable else 'ACTUAL_PARTIAL_OR_RESOURCE_LIMITED_CURRENT_COMPARISON',
                comparable=comparable,differences=differences,cold_work=cold['last']['work'],warm_work=warm['last']['work'],
                cold_preparation_work=cold['operations'][-1]['preparation_work'],warm_preparation_work=warm['operations'][-1]['preparation_work'],
                basis='same_process_same_paid_carrier_exact_members_protection',cold_discard_actual_cost_retained=True,exact_live_key_diversity_credit=0)


def measured(args,g,s,base,legacy,closed375,closed376,closed,old,held,step,source,previous,directory,remaining,prior):
    tokens(step,directory/'request.tokens'); checker_started=time.monotonic(); checker=os.fork()
    if checker==0:
        status=1; label='initialized' if previous is None else 'restored'
        def interrupt(signum,frame): raise RuntimeError('native ended before actual gate')
        signal.signal(signal.SIGTERM,interrupt)
        try:
            while not (directory/(label+'.ready')).exists(): remaining(); time.sleep(.1)
            events=legacy.prefix_rows(directory/'native.stdout'); domain=base.metadata(events,held)
            states=[row for row in c.rows(events,'state') if row.get('label')==label+'-gate']; assert len(states)==1; state=states[0]
            assert state['ready'] and state['retained'] and state['W_limit']==g['W_limit'] and state['P_limit']==g['P_limit']
            assert not any(state[k] for k in ('loci','moves','starts','adoptions')) and state['RNG']==g['acquisition_seed']
            assert (state['TOTAL'],state['UA'])==(step['expected_TOTAL'],step['expected_UA'])
            if previous is None:
                members=c.hierarchy(events,Path(source).read_bytes(),old,held)
                histories=c.one(events,'histories')
                assert histories['cold_required'] and not any(histories[k] for k in ('query_attempts','refinement_attempts','prepared_attempts','prepared_open','old_checkpoint_history_imported'))
                assert len(c.rows(events,'restore'))==len(c.rows(events,'checkpoint'))==0
                assert state['W']-c.W0<=step['initialization_W_cap'] and c.W0<=state['W']
                assert c.P0<=state['P']<=c.P0+step['import_P_cap']
            else:
                members=previous['initial_members']; restore=c.one(events,'restore')
                assert restore['reload_fresh'] and restore['completed'] and restore['restored'] and not restore['cancelled']
                assert restore['extra_P']==step['restore_P_prefix']+restore['work'] and 0<restore['reload_work']<=restore['work']<=step['checkpoint_P_cap']
                assert (restore['reload_TOTAL'],restore['reload_UA'])==previous['header'][7:9]
                assert (restore['leaves'],restore['sites'],restore['classes'])==(33039,29903,14966)
                assert (state['W'],state['P'])==(previous['header'][10],previous['header'][12]+step['restore_P_prefix']+restore['work'])
                carry=c.one(events,'restore_costs')
                assert (carry['prior_extra'],carry['current_call_work'],carry['cumulative_extra'])==(step['restore_P_prefix'],restore['work'],restore['extra_P'])
                assert (carry['source_saved_P'],carry['logical_paid_before_P'],carry['logical_paid_after_P'],carry['installed_P'])==(
                    previous['header'][12],previous['header'][12]+step['restore_P_prefix'],state['P'],state['P'])
                assert carry['restore_okay'] and carry['cost_accumulator_consistent']
                recovered=c.rows(events,'recovered_target_keys')
                if step['mode']=='continuation':
                    assert [row['target'] for row in recovered]==[0,1]
                    assert [tuple(row['members']) for row in recovered]==list(members)
                    assert previous['metadata']['primary']==members[0] and set(previous['metadata']['protected'])==set(members)
                    for row in recovered:
                        matches=[i for i,port in enumerate(previous['language']['ports']) if port[0]==(tuple(row['members']),'M')]
                        assert len(matches)==1 and row['current_part']==matches[0] and row['mandatory']
                        assert (row['W'],row['P'],row['RNG'],row['revision'])==(state['W'],state['P'],state['RNG'],state['revision'])
                    metadata=c.one(events,'recovered_target_metadata')
                    assert metadata['owner_allowances_unchanged'] and metadata['owner_history_unchanged'] and not metadata['reselection_from_current_topology'] and not metadata['new_W_granted']
            s.write(directory/(label+'-gate.json'),dict(status='ACTUAL_LARGE_METADATA_READY',members=members,state=state,presearch_checkpoint_calls=0,
                logical_live_basis_is_saved_checkpoint=False,source_saved_W=step['W_spent'],source_saved_P=step['P_spent'],
                carried_restore_P_prefix=step['restore_P_prefix'],actual_restore_call_work=c.one(events,'restore')['work'] if previous is not None else 0))
            remaining(); (directory/('allow-'+label)).touch(exist_ok=False)
            snapshots=[]; checks=[]; qualifications=[]; summary=previous['refinement']['prepared']['summary'] if previous else dict.fromkeys(c.AGG,0)
            previous_snapshot=previous; basis=state; cold=None; checkpoint_index=0; last_event=0
            operations=step['operations'] if step['mode'] in ('experiment','continuation') else [dict(kind='restore')]
            pending=[]
            for operation_index,operation in enumerate(operations):
                pending.append((operation_index,operation))
                if operation['kind']=='prepared' and operation['close']=='discard': continue
                checkpoint_index+=1; label='boundary-%03d'%checkpoint_index
                while not (directory/(label+'.ready')).exists(): remaining(); time.sleep(.1)
                events=legacy.prefix_rows(directory/'native.stdout'); records=c.rows(events,'snapshot'); assert len(records)==checkpoint_index
                filename=records[-1]['file']; expected='final.local' if operation_index==len(operations)-1 else label+'.local'
                assert filename in (label+'.local','final.local') and records[-1]['okay']
                payload=directory/(label+'.pb'); current=c.archive(directory/filename,old,g,closed376,payload)
                assert current['identity']==prior['old_identity']
                assert current['initial_members']==tuple(map(tuple,members))
                base.bind_whole(current,old,held)
                native=c.rows(events,'checkpoint')[-1]
                assert native['source_fresh'] and native['reload_fresh'] and not native['cancelled']
                assert native['source_work']>0 and native['reload_work']>0 and native['source_work']+native['reload_work']<=native['work']<=step['checkpoint_P_cap']
                assert (native['source_TOTAL'],native['source_UA'])==current['header'][7:9]==(native['reload_TOTAL'],native['reload_UA'])
                # Every actual CP is independently qualified BEFORE comparisons
                # or diagnostics can refuse its gate, including a no-gain CP.
                qualification=old.qualify(held,payload,directory,label,current['header'][7:9],domain,remaining,native)
                s.write(directory/(label+'-qualification.json'),qualification); qualifications.append(qualification)
                assert filename==expected,'actual early final CP qualified; failed/incomplete operation earns no success'
                if previous is None and checkpoint_index==1: assert current['query_cells']==(1,)+(0,)*36
                checked=[]
                for index,op in pending:
                    if op['kind']=='prepared':
                        target=current if op['close']=='publish' else None
                        result=c.prepared(events,previous_snapshot,target,op,index,members,s,summary,basis)
                        summary=result['summary']; basis=result['after_state']
                        if op['close']=='discard': cold=result
                        elif cold is not None:
                            result['current_control']=compare_control(cold,result,closed376); cold=None
                        if previous_snapshot is not None: c.preserved(previous_snapshot,current,old,'prepared',result['adopted'])
                    elif op['kind']=='query':
                        assert previous_snapshot is not None
                        recent=events[last_event:]
                        admission=c.one(recent,'query_admission'); effective=min(op['work'],g['W_limit']-previous_snapshot['header'][10])
                        assert admission['requested_cap']==op['work'] and admission['effective_work']==effective and admission['actual_remaining']==g['W_limit']-previous_snapshot['header'][10]
                        assert (admission['before_W'],admission['before_P'])==(basis['W'],basis['P'])
                        assert basis['W']==previous_snapshot['header'][10] and basis['P']>=previous_snapshot['header'][12]
                        result=c.validate_large_query(recent,previous_snapshot,current,dict(mode='query',work=effective,prefixes=op['prefixes']),base,closed,s)
                        c.preserved(previous_snapshot,current,old,'query',result['call']['adopted'])
                    else:
                        result=dict(normal_fresh_restore=True); c.preserved(previous_snapshot,current,old,'restore')
                    checked.append(dict(operation=index,request=op,checked=result))
                pending=[]; checks.extend(checked); snapshots.append(dict(archive=held.pin(directory/filename),payload=held.pin(payload),qualification=qualification))
                boundary=[r for r in c.rows(events,'state') if r.get('label')==label]; assert len(boundary)==1; basis=boundary[0]
                assert (basis['W'],basis['P'])==(current['header'][10],current['header'][12])
                assert (basis['revision'],basis['TOTAL'],basis['UA'],basis['values'])==(current['value_header'][1],*current['header'][7:9],current['header'][35])
                previous_snapshot=current; last_event=events.index(boundary[0])+1
                s.write(directory/(label+'-gate.json'),dict(status='ACTUAL_LARGE_CP_FRESH_MASK_AND_FOURSTATE_QUALIFIED',checks=checked,qualification=qualification))
                remaining(); (directory/('allow-'+label)).touch(exist_ok=False)
            s.write(directory/'checker-result.json',dict(status='LARGE_ACTUAL_CP_GATES_QUALIFIED',snapshots=snapshots,checks=checks,qualifications=qualifications,
                presearch_checkpoint_calls=0,final_archive=snapshots[-1]['archive'],final_payload=snapshots[-1]['payload'],normal_fresh_restore=step['mode']=='restore'))
            status=0
        except BaseException as exc:
            refusal=directory/('refuse-'+label)
            if not refusal.exists(): refusal.touch(exist_ok=False)
            s.write(directory/'checker-failure.json',dict(error=repr(exc),traceback=traceback.format_exc(),gate=label,no_retry_refund_refill_or_reset=True))
        finally:
            s.write(directory/'checker-exit.json',dict(status=status,wall_seconds=time.monotonic()-checker_started)); os._exit(status)
    failure=result=None
    try: result=held.run(directory,'native',[args.adapter,source,directory,directory/'request.tokens',*g['role_caps']],remaining())
    except BaseException as exc: failure=exc
    finally:
        if failure is not None:
            try: os.kill(checker,signal.SIGTERM)
            except ProcessLookupError: pass
        _,status,usage=os.wait4(checker,0)
        s.write(directory/'checker.measurement.json',dict(exit_code=os.waitstatus_to_exitcode(status),wall_seconds=time.monotonic()-checker_started,user_seconds=usage.ru_utime,
            system_seconds=usage.ru_stime,peak_rss_kib=usage.ru_maxrss,input_blocks=usage.ru_inblock,output_blocks=usage.ru_oublock,process_drained=True))
    if failure is not None: raise failure
    assert os.waitstatus_to_exitcode(status)==0
    return (*result,s.read(directory/'checker-result.json'))


def ledger(events,step,g,s,initial_state,prefix_only=False,query_prefix_only=False):
    w,p=step['W_spent'],step['P_spent']+step['restore_P_prefix']; session_work={}; query_index=0
    initialized=step['mode'] in ('restore','continuation')
    for row in events:
        phase=row['phase']
        if phase=='initialize':
            assert not initialized and row['okay']; initialized=True
            assert initial_state['W']==row['W'] and initial_state['P']==row['P']
            assert 0<=row['W']-w<=step['initialization_W_cap'] and 0<=row['P']-p<=step['import_P_cap']
            paid=c.one(events,'input_cost_final')
            assert row['before_W']==paid['geometry_W'] and row['before_P']==paid['input_P']
            assert row['initialization_work_debit']==row['W']-row['before_W']>=0
            assert row['P']==row['before_P']
            phases=c.rows(events,'input_phase'); assert len(phases)==5 and all(item['okay'] for item in phases)
            assert sum(item['entered_P']+item['inner_work'] for item in phases)==paid['input_P']-p
            assert paid['geometry_W']>=w
            w,p=row['W'],row['P']
        elif phase=='restore':
            assert step['mode'] in ('restore','continuation') and row['completed'] and row['restored'] and not row['cancelled']
            assert row['reload_fresh'] and row['extra_P']==step['restore_P_prefix']+row['work'] and 0<row['reload_work']<=row['work']<=step['checkpoint_P_cap']
            assert (row['reload_TOTAL'],row['reload_UA'])==(step['expected_TOTAL'],step['expected_UA'])
            assert (row['leaves'],row['sites'],row['classes'])==(33039,29903,14966)
            p+=row['work']; assert (row['W'],row['P'])==(w,p)
        elif phase=='checkpoint':
            assert initialized and row['completed'] and row['published'] and not row['cancelled']
            assert row['source_fresh'] and row['reload_fresh'] and row['source_work']>0 and row['reload_work']>0
            assert row['source_work']+row['reload_work']<=row['work']<=step['checkpoint_P_cap']
            assert (row['source_TOTAL'],row['source_UA'])==(row['reload_TOTAL'],row['reload_UA'])
            p+=row['work']; assert (row['W'],row['P'])==(w,p)
        elif phase=='prepared_operation':
            assert initialized and (row['before_W'],row['before_P'])==(w,p)
            used=session_work.get(row['session'],0); assert used<=row['work']<=step['operations'][row['session']]['work']
            w+=row['work']-used; session_work[row['session']]=row['work']; assert (row['W'],row['P'])==(w,p)
            if row['active_classes'] or row['invariant_classes']: assert row['active_classes']+row['invariant_classes']==14966
        elif phase=='query':
            declared=[op for op in step['operations'] if op['kind']=='query']; assert query_index<len(declared); op=declared[query_index]; query_index+=1
            assert (row['before_W'],row['before_P'])==(w,p) and row['requested_work']==min(op['work'],g['W_limit']-w) and row['requested_prefixes']==op['prefixes']
            assert row['attempted'] and row['retained'] and row['error'] in (0,4) and not row['cancelled'] and not row['stale']
            assert 0<row['work']<=op['work'] and sum(row[key] for key in s.PHASES)==row['work']
            w+=row['work']; assert (row['W'],row['P'])==(w,p)
        elif phase=='state':
            assert initialized and (row['W'],row['P'])==(w,p) and row['W_limit']==g['W_limit'] and row['P_limit']==g['P_limit']
            assert row['ready'] and row['retained'] and row['RNG']==g['acquisition_seed']
            assert not any(row[k] for k in ('loci','moves','starts','adoptions'))
        elif phase in ('budget','destroyed_budget','budget_before_query','budget_after_query'):
            assert row['limit']==g['role_caps'][s.ROLES.index(row['role'])]
            assert 0<=row['scratch']<=row['current']<=row['peak']<=row['limit'] and row['scratch_peak']<=row['peak']
            if phase=='destroyed_budget': assert not row['current']
        elif phase=='provider':
            assert 0<=row['current']<=row['peak']<=row['limit']
            if row['role'] not in ('input_fold','selection'): assert not row['current']
        elif phase=='source_policy': assert not row['source_score_reused']
        assert w<=g['W_limit'] and p<=g['P_limit']
    if query_prefix_only:
        assert initialized and query_index==1 and not session_work
        assert len(c.rows(events,'restore'))==len(c.rows(events,'checkpoint'))==1
        assert not c.rows(events,'retirement') and not c.rows(events,'phase_complete')
        destroyed=c.one(events,'destroyed'); assert destroyed['result']==1 and destroyed['providers_zero']
        assert len(c.rows(events,'destroyed_budget'))==8 and (w,p)==(FORK_W,FORK_P)
        return dict(W=w,P=p,new_W=w-step['W_spent'],new_P=p-step['P_spent']-step['restore_P_prefix'],
                    logical_paid_before_P=step['P_spent']+step['restore_P_prefix'],native_success=False,owned_finish=False,unknown_unreported_work=False)
    if prefix_only:
        assert initialized and not query_index and sorted(session_work)==[0,1]
        assert len(c.rows(events,'checkpoint'))==1 and not c.rows(events,'restore')
        assert not c.rows(events,'retirement') and not c.rows(events,'phase_complete')
        destroyed=c.one(events,'destroyed'); assert destroyed['result']==1 and destroyed['providers_zero']
        assert len(c.rows(events,'destroyed_budget'))==8
        assert (w,p)==(FORK_W,FORK_P)
        return dict(W=w,P=p,new_W=w-step['W_spent'],new_P=p-step['P_spent'],native_success=False,
                    owned_finish=False,unknown_unreported_work=False,control_and_publication_costs_carried_once=True)
    assert initialized and query_index==sum(op['kind']=='query' for op in step['operations'])
    assert len(session_work)==sum(op['kind']=='prepared' for op in step['operations'])
    assert len(c.rows(events,'restore'))==int(step['mode'] in ('restore','continuation'))
    assert len(c.rows(events,'checkpoint'))=={'restore':1,'experiment':4,'continuation':2}[step['mode']]
    done=c.one(events,'phase_complete'); destroyed=c.one(events,'destroyed'); retired=c.one(events,'retirement')
    assert not destroyed['result'] and destroyed['providers_zero'] and len(c.rows(events,'destroyed_budget'))==8
    for role in ('input','input_graph','input_fold','selection'):
        providers=[r for r in c.rows(events,'provider') if r['role']==role]; assert providers and not providers[-1]['current']
    assert retired['owner_reset'] and retired['owned_usable'] and not retired['extra_score_calls']
    assert (retired['owned_leaves'],retired['owned_sites'],retired['owned_classes'])==(33039,29903,14966)
    assert done['usable'] and not done['acquisition_calls'] and not done['refinement_calls'] and not done['fork_calls']
    assert done['protocol_version']==2 and done['recovery_version']==3 and done['campaign']==377 and not done['presearch_checkpoint_calls']
    assert done['operations_executed']==len(step['operations']) and done['prepared_sessions']==len(session_work) and done['query_calls']==query_index
    assert done['checkpoint_calls']==len(c.rows(events,'checkpoint')) and done['restore_only']==(step['mode']=='restore')
    final_states=[row for row in c.rows(events,'state') if row['label']=='final']; assert len(final_states)==1
    assert (retired['TOTAL'],retired['UA'])==(final_states[0]['TOTAL'],final_states[0]['UA'])
    return dict(W=w,P=p,new_W=w-step['W_spent'],new_P=p-step['P_spent']-step['restore_P_prefix'],
                saved_source_P=step['P_spent'],logical_paid_before_P=step['P_spent']+step['restore_P_prefix'],carried_restore_P_prefix=step['restore_P_prefix'],
                native_restore_calls=len(c.rows(events,'restore')),
                checkpoint_calls=len(c.rows(events,'checkpoint')),discard_control_paid=True,unknown_unreported_work=False)


def qualified_prefix_receipt(pin,s,current,events,base,held,directory,pins):
    pins.append(s.verify(pin)); q=s.read(pin['path'])
    pins.append(s.verify(q['payload']))
    assert Path(q['payload']['path']).read_bytes()==current['whole']
    assert q['P_charged_current_native_reload']==c.one(events,'checkpoint')
    score=q['score']; assert score['status']=='PASS' and score['method']=='independent_four_state_sankoff_raw_allele_masks'
    assert (score['leaves'],score['sites'],score['allowed_masks'],score['total'],score['ua'])==(33039,29903,987965217,59876,2)
    assert sum(score['mask_histogram'])==987965217 and not score['mask_histogram'][0]
    pins.append(s.verify(q['vector']))
    for key in ('original_observations','independent_fourstate'):
        measured=q[key]; assert measured['exit_code']==0 and not measured['hard_timeout'] and measured['process_group_drained']
        pins.extend(s.verify(measured[item]) for item in ('stdout','stderr'))
    observations=json.loads(Path(q['original_observations']['stdout']['path']).read_text())
    assert observations['status']=='PASS' and len(observations['outputs'])==1
    observed=observations['outputs'][0]; assert observed['path']==q['payload']['path'] and observed['exact_sparse_rows_equal']
    assert (observed['leaves'],observed['reference_sites'],observed['implied_leaf_site_masks'])==(33039,29903,987965217)
    assert json.loads(Path(q['independent_fourstate']['stdout']['path']).read_text())==score
    assert q['independent_fourstate']['argv'][1:]==[q['payload']['path'],q['vector']['path']]
    assert q['original_observations']['argv'][-3:]==[str(held.MAT),str(held.REF),q['payload']['path']]
    mapped=held.vectors(Path(q['vector']['path']),base.metadata(events,held),directory/'prefix-qualified.weighted.tsv')
    assert mapped==q['mapped'] and (mapped['total'],mapped['ua'],mapped['sites'],mapped['classes'])==(59876,2,29903,14966)
    pins.append(held.pin(directory/'prefix-qualified.weighted.tsv'))
    return dict(record=pin,qualification=q,rechecked_mapping=mapped,qualification_executed_once=True,scoring_repeated=False)


def seal_prefix(args,g,s,p,pins,base,legacy,closed375,closed376,old,held,prior,remaining):
    root=args.root.resolve(); root.mkdir(parents=True,exist_ok=False)
    for key in ('failed_admission','original_packet_manifest'): pins.append(s.verify(g[key]))
    assert g['original_packet_manifest']['sha256']=='93e3c295677a0a9e82b2cb291ba33702e1d28275865c0c256303ce66a37ce188'
    original_dir=Path(g['original_packet_manifest']['path']).parent
    names=[]
    for line in Path(g['original_packet_manifest']['path']).read_text().splitlines():
        digest,name=line.split('  ',1); names.append(name); assert s.sha(original_dir/name)==digest; pins.append(held.pin(original_dir/name))
    assert set(names)==set(OLD_FILES)
    files=g['failed_files']; assert set(files)=={'request_json','request_tokens','native_stdout','native_stderr','native_measurement','checker_measurement','checker_failure','checkpoint'}
    pins.extend(s.verify(item) for item in files.values())
    admission=s.read(g['failed_admission']['path']); original=admission['grant']
    assert original['original_manifest']==g['original_packet_manifest'] and original['mode']=='experiment'
    assert original['source_first']==g['source_first'] and original['window_start_utc']==g['window_start_utc'] and original['window_seconds']==g['window_seconds']
    assert original['W_limit']==g['W_limit'] and original['P_limit']==g['P_limit'] and original['acquisition_seed']==g['acquisition_seed']
    assert original['role_caps']==g['role_caps']
    request=s.read(files['request_json']['path']); assert request==normalize(original['request'],original)
    assert [int(value) for value in Path(files['request_tokens']['path']).read_text().split()]==token_cells(request)
    current=c.archive(files['checkpoint']['path'],old,original,closed376); current['_path']=files['checkpoint']['path']
    events=legacy.prefix_rows(Path(files['native_stdout']['path']))
    # The already executed fresh qualification is checked before any historical
    # diagnostic/comparison can refuse this saved gained checkpoint.
    qualification=qualified_prefix_receipt(g['failed_parent_qualification'],s,current,events,base,held,root,pins)
    measured=s.read(files['native_measurement']['path'])
    assert measured['exit_code']==1 and not measured['hard_timeout'] and measured['process_group_drained']
    assert measured['stdout']==files['native_stdout'] and measured['stderr']==files['native_stderr']
    assert measured['argv']==[original['adapter']['path'],p['parent_pb']['path'],str(Path(files['native_stdout']['path']).parent),files['request_tokens']['path'],*map(str,original['role_caps'])]
    failure=s.read(files['checker_failure']['path']); assert failure['gate']=='boundary-001' and failure['error']=='AssertionError()'
    checker=s.read(files['checker_measurement']['path']); assert checker['exit_code']==1 and checker['process_drained']
    initial=[row for row in c.rows(events,'state') if row['label']=='initialized-gate']; assert len(initial)==1; initial=initial[0]
    members=c.hierarchy(events,Path(p['parent_pb']['path']).read_bytes(),old,held)
    assert current['initial_members']==members and current['query_cells']==(1,)+(0,)*36
    base.bind_whole(current,old,held)
    cold=c.prepared(events,None,None,request['operations'][0],0,members,s,basis_state=initial)
    warm=c.prepared(events,None,current,request['operations'][1],1,members,s,cold['summary'],cold['after_state'])
    comparison=compare_control(cold,warm,closed376)
    paid=ledger(events,request,original,s,initial,True)
    assert (paid['new_W'],paid['new_P'])==(PREFIX_W,PREFIX_P)
    assert current['refinement']['acquisition_trials']==3048628 and current['refinement']['prepared']['summary']['attempts']==2
    remaining()
    s.write(root/'result.json',dict(status='SCIENCE377_ACTUAL_FAILED_FIRST_CP_QUALIFIED_SHARED_PREFIX',fork_declared_by='Root',fork_archive=files['checkpoint'],
        fork_payload=qualification['qualification']['payload'],fork_W=FORK_W,fork_P=FORK_P,TOTAL=59876,UA=2,
        failed_native_success=False,owned_finish_receipt=False,normal_final_restore_completed=False,normal_final_restore_required=True,
        failed_admission=g['failed_admission'],failed_files=files,original_packet_manifest=g['original_packet_manifest'],original_grant=original,
        qualification=qualification,cold_control=cold,mixed_publication=warm,current_numerical_control=comparison,
        paid=paid,shared_physical_prefix_W_once=PREFIX_W,shared_physical_prefix_P_once=PREFIX_P,tail_operations=original['request']['operations'][2:],
        old_all_native_physical_W_once=prior['prior_all_native_physical_W_once'],old_all_native_physical_P_once=prior['prior_all_native_physical_P_once'],
        all_past_native_physical_W_once=prior['prior_all_native_physical_W_once']+PREFIX_W,all_past_native_physical_P_once=prior['prior_all_native_physical_P_once']+PREFIX_P,
        pins=pins,source_first=g['source_first'],window_start_utc=g['window_start_utc'],window_seconds=g['window_seconds'],campaign_credit=False))


def seal_restore_prefix(args,g,s,p,pins,base,legacy,closed375,closed376,old,held,prior,remaining):
    root=args.root.resolve(); root.mkdir(parents=True,exist_ok=False)
    pins.extend(s.verify(g[key]) for key in ('previous_shared_prefix','failed_restore_admission'))
    previous=s.read(g['previous_shared_prefix']['path'])
    assert previous['status']=='SCIENCE377_ACTUAL_FAILED_FIRST_CP_QUALIFIED_SHARED_PREFIX'
    assert (previous['fork_W'],previous['fork_P'],previous['shared_physical_prefix_W_once'],previous['shared_physical_prefix_P_once'])==(FORK_W,FORK_P,PREFIX_W,PREFIX_P)
    assert previous['window_start_utc']==g['window_start_utc'] and previous['window_seconds']==g['window_seconds'] and previous['source_first']==g['source_first']
    pins.extend(s.verify(item) for item in previous['pins'])
    admission=s.read(g['failed_restore_admission']['path']); original=admission['grant']
    assert original['scope']=='SCIENCE377_RECOVERY1_STAGE' and original['mode']=='continuation'
    assert original['shared_prefix']==g['previous_shared_prefix'] and original['parents']=={side:previous['fork_archive'] for side in ('science1','science2')}
    assert original['window_start_utc']==g['window_start_utc'] and original['window_seconds']==g['window_seconds'] and original['source_first']==g['source_first']
    assert original['role_caps']==g['role_caps']
    files=g['failed_restore_files']
    assert set(files)=={'request_json','request_tokens','native_stdout','native_stderr','native_measurement','checker_measurement','checker_failure'}
    pins.extend(s.verify(item) for item in files.values())
    pins.append(s.verify(original['original_manifest']))
    assert original['original_manifest']['sha256']=='ded8f91ab8a42d361d062fe509645c95526bff53366654e356ff9a4caf6ce4c9'
    old_dir=Path(original['original_manifest']['path']).parent
    for line in Path(original['original_manifest']['path']).read_text().splitlines():
        digest,name=line.split('  ',1); assert s.sha(old_dir/name)==digest; pins.append(held.pin(old_dir/name))
    old_host=s.definitions(held.pin(old_dir/'run_science377.py'),'science377_recovery2_closed_recovery1')
    request=s.read(files['request_json']['path']); assert request==old_host.normalize(original['request'],original)
    assert [int(value) for value in Path(files['request_tokens']['path']).read_text().split()]==old_host.token_cells(request)
    source=c.archive(previous['fork_archive']['path'],old,original,closed376)
    assert (source['header'][10],source['header'][12],source['header'][7],source['header'][8])==(FORK_W,FORK_P,59876,2)
    events=legacy.prefix_rows(Path(files['native_stdout']['path'])); restore=c.one(events,'restore')
    assert restore['completed'] and restore['restored'] and restore['reload_fresh'] and not restore['cancelled']
    assert restore['work']==restore['extra_P']==RESTORE_P_PREFIX and 0<restore['reload_work']<=RESTORE_P_PREFIX
    assert (restore['W'],restore['P'],restore['reload_TOTAL'],restore['reload_UA'])==(FORK_W,FORK_P+RESTORE_P_PREFIX,59876,2)
    assert (restore['leaves'],restore['sites'],restore['classes'])==(33039,29903,14966)
    state=c.one(events,'state'); assert state['label']=='restored' and (state['W'],state['P'])==(FORK_W,FORK_P+RESTORE_P_PREFIX)
    assert (state['revision'],state['TOTAL'],state['UA'],state['values'])==(source['value_header'][1],59876,2,source['header'][35])
    assert state['RNG']==377037001 and not any(state[key] for key in ('loci','moves','starts','adoptions'))
    for phase in ('initialize','patterns','operation_request','query','prepared_operation','checkpoint','snapshot','recovered_target_keys','phase_complete','retirement'):
        assert not c.rows(events,phase),('failed restore process had unexpected scientific progress',phase)
    aggregate=c.one(events,'prepared_summary'); assert aggregate['origin']=='before'
    assert {key:aggregate[key] for key in c.AGG}==source['refinement']['prepared']['summary']
    last=c.one(events,'prepared_last'); assert all(last[key]==source['refinement']['prepared']['last'][key] for key in c.LAST)
    assert tuple(map(tuple,last['declared']))==source['refinement']['prepared']['declared']
    assert source['query_cells']==(1,)+(0,)*36 and source['refinement']['acquisition_trials']==3048628
    measured=s.read(files['native_measurement']['path']); assert measured['exit_code']==1 and not measured['hard_timeout'] and measured['process_group_drained']
    assert measured['stdout']==files['native_stdout'] and measured['stderr']==files['native_stderr']
    assert measured['argv']==[original['adapter']['path'],previous['fork_archive']['path'],str(Path(files['native_stdout']['path']).parent),files['request_tokens']['path'],*map(str,g['role_caps'])]
    assert 'recover_restored_target_keys' in Path(files['native_stderr']['path']).read_text()
    checker=s.read(files['checker_measurement']['path']); assert checker['process_drained'] and checker['exit_code']==1
    failure=s.read(files['checker_failure']['path']); assert failure['gate']=='restored'
    destroyed=c.one(events,'destroyed'); assert destroyed['result']==1 and destroyed['providers_zero']
    budgets=c.rows(events,'destroyed_budget'); assert len(budgets)==8
    for row in budgets: assert not row['current'] and row['limit']==g['role_caps'][s.ROLES.index(row['role'])]
    for role in ('input','input_graph','input_fold','selection'):
        providers=[row for row in c.rows(events,'provider') if row['role']==role]; assert providers and not providers[-1]['current']
    remaining()
    s.write(root/'result.json',dict(status='SCIENCE377_FAILED_RESTORE_SHARED_PREFIX_QUALIFIED',fork_declared_by='Root',previous_shared_prefix=g['previous_shared_prefix'],
        fork_archive=previous['fork_archive'],fork_payload=previous['fork_payload'],fork_W=FORK_W,fork_P=FORK_P,
        logical_paid_P=FORK_P+RESTORE_P_PREFIX,restore_P_prefix=RESTORE_P_PREFIX,TOTAL=59876,UA=2,
        original_grant=previous['original_grant'],tail_operations=previous['tail_operations'],qualification=previous['qualification'],
        first_qualification_reused=True,scoring_repeated=False,failed_restore_admission=g['failed_restore_admission'],failed_restore_files=files,
        failed_restore_native_success=False,failed_restore_new_W=0,failed_restore_new_P=RESTORE_P_PREFIX,owned_finish_receipt=False,normal_final_restore_completed=False,
        shared_physical_prefix_W_once=PREFIX_W,shared_physical_prefix_P_once=SHARED_P,
        all_past_native_physical_W_once=754102010774,all_past_native_physical_P_once=713239686480,
        pins=pins,source_first=g['source_first'],window_start_utc=g['window_start_utc'],window_seconds=g['window_seconds'],campaign_credit=False))


def seal_query_prefix(args,g,s,p,pins,base,legacy,closed375,closed376,closed,old,held,prior,remaining):
    root=args.root.resolve(); root.mkdir(parents=True,exist_ok=False)
    pins.extend(s.verify(g[key]) for key in ('previous_shared_prefix','failed_query_admission'))
    previous=s.read(g['previous_shared_prefix']['path'])
    assert previous['status']=='SCIENCE377_FAILED_RESTORE_SHARED_PREFIX_QUALIFIED'
    assert (previous['fork_W'],previous['fork_P'],previous['restore_P_prefix'])==(658864456703,613650190488,RESTORE_P_PREFIX)
    assert (previous['shared_physical_prefix_W_once'],previous['shared_physical_prefix_P_once'])==(PREFIX_W-QUERY_W,PREFIX_P-QUERY_P)
    assert previous['window_start_utc']==g['window_start_utc'] and previous['window_seconds']==g['window_seconds'] and previous['source_first']==g['source_first']
    pins.extend(s.verify(item) for item in previous['pins'])
    admission=s.read(g['failed_query_admission']['path']); original=admission['grant']
    assert original['scope']=='SCIENCE377_RECOVERY2_STAGE' and original['mode']=='continuation'
    assert original['shared_prefix']==g['previous_shared_prefix'] and original['parents']=={side:previous['fork_archive'] for side in ('science1','science2')}
    assert original['window_start_utc']==g['window_start_utc'] and original['window_seconds']==g['window_seconds'] and original['source_first']==g['source_first']
    assert original['role_caps']==g['role_caps']
    files=g['failed_query_files']
    assert set(files)=={'request_json','request_tokens','native_stdout','native_stderr','native_measurement','checker_measurement','checker_failure','checkpoint'}
    pins.extend(s.verify(item) for item in files.values()); pins.append(s.verify(original['original_manifest']))
    assert original['original_manifest']['sha256']=='67e9b183da93cb52366b9340078eba65d46679d2c9f4c87af0a8eb4c8c6c8f39'
    old_dir=Path(original['original_manifest']['path']).parent
    for line in Path(original['original_manifest']['path']).read_text().splitlines():
        digest,name=line.split('  ',1); assert s.sha(old_dir/name)==digest; pins.append(held.pin(old_dir/name))
    old_host=s.definitions(held.pin(old_dir/'run_science377.py'),'science377_recovery3_closed_recovery2')
    request=s.read(files['request_json']['path']); assert request==old_host.normalize(original['request'],original)
    assert [int(value) for value in Path(files['request_tokens']['path']).read_text().split()]==old_host.token_cells(request)
    source=c.archive(previous['fork_archive']['path'],old,original,closed376)
    current=c.archive(files['checkpoint']['path'],old,original,closed376); current['_path']=files['checkpoint']['path']
    events=legacy.prefix_rows(Path(files['native_stdout']['path']))
    qualification=qualified_prefix_receipt(g['query_qualification'],s,current,events,base,held,root,pins)
    restored=[row for row in c.rows(events,'state') if row['label']=='restored-gate']; assert len(restored)==1; restored=restored[0]
    restore=c.one(events,'restore'); carry=c.one(events,'restore_costs')
    assert restore['completed'] and restore['restored'] and restore['reload_fresh'] and not restore['cancelled']
    assert restore['work']==RESTORE_P_PREFIX and restore['extra_P']==2*RESTORE_P_PREFIX
    assert (restore['W'],restore['P'])==(source['header'][10],source['header'][12]+2*RESTORE_P_PREFIX)
    assert (carry['prior_extra'],carry['current_call_work'],carry['cumulative_extra'])==(RESTORE_P_PREFIX,RESTORE_P_PREFIX,2*RESTORE_P_PREFIX)
    assert carry['restore_okay'] and carry['cost_accumulator_consistent']
    assert (restored['W'],restored['P'])==(restore['W'],restore['P'])
    query=request['operations'][0]; assert query['kind']=='query'
    announced=c.one(events,'query_admission'); assert (announced['before_W'],announced['before_P'])==(restored['W'],restored['P'])
    assert announced['requested_cap']==announced['effective_work']==query['work'] and announced['prefixes']==query['prefixes']
    assert announced['actual_remaining']==g['W_limit']-source['header'][10]
    checked=c.validate_large_query(events,source,current,dict(mode='query',work=query['work'],prefixes=query['prefixes']),base,closed,s)
    c.preserved(source,current,old,'query',checked['call']['adopted']); base.bind_whole(current,old,held)
    assert not checked['call']['adopted'] and checked['actual_acquisition_loci']==0
    assert not c.rows(events,'prepared_operation') and not c.rows(events,'retirement') and not c.rows(events,'phase_complete')
    paid=ledger(events,request,original,s,restored,query_prefix_only=True)
    assert (paid['new_W'],paid['new_P'])==(QUERY_W,QUERY_P)
    measured=s.read(files['native_measurement']['path']); assert measured['exit_code']==1 and not measured['hard_timeout'] and measured['process_group_drained']
    assert measured['stdout']==files['native_stdout'] and measured['stderr']==files['native_stderr']
    assert measured['argv']==[original['adapter']['path'],previous['fork_archive']['path'],str(Path(files['native_stdout']['path']).parent),files['request_tokens']['path'],*map(str,g['role_caps'])]
    checker=s.read(files['checker_measurement']['path']); assert checker['exit_code']==1 and checker['process_drained']
    failure=s.read(files['checker_failure']['path']); assert failure['gate']=='boundary-001' and failure['error']=='AssertionError()'
    for item in pins: s.verify(item)
    remaining()
    s.write(root/'result.json',dict(status='SCIENCE377_FAILED_QUERY_SHARED_PREFIX_QUALIFIED',fork_declared_by='Root',previous_shared_prefix=g['previous_shared_prefix'],
        fork_archive=files['checkpoint'],fork_payload=qualification['qualification']['payload'],fork_W=FORK_W,fork_P=FORK_P,restore_P_prefix=0,logical_paid_P=FORK_P,TOTAL=59876,UA=2,
        original_grant=previous['original_grant'],tail_operations=previous['original_grant']['request']['operations'][3:],qualification=qualification,
        qualification_reused=True,scoring_repeated=False,failed_query_admission=g['failed_query_admission'],failed_query_files=files,
        failed_query_native_success=False,failed_query_new_W=QUERY_W,failed_query_new_P=QUERY_P,owned_finish_receipt=False,normal_final_restore_completed=False,
        query_checked=checked,paid=paid,diagnosis='CLOSED375 fixture literal1 for LAST.loci rejected actual0 acquired loci; public LARGE count validated without metadata rewriting',
        shared_physical_prefix_W_once=PREFIX_W,shared_physical_prefix_P_once=PREFIX_P,all_past_native_physical_W_once=778925582161,all_past_native_physical_P_once=728872831874,
        pins=pins,source_first=g['source_first'],window_start_utc=g['window_start_utc'],window_seconds=g['window_seconds'],campaign_credit=False))


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--mode',choices=('seal-prefix','stage'),default='stage')
    for name in ('root','grant','closed369'): parser.add_argument('--'+name,type=Path,required=True)
    for name in ('adapter','compile-record','link-record'): parser.add_argument('--'+name,type=Path)
    args=parser.parse_args(); assert not sys.flags.optimize
    s,p,pins,base,legacy,prior373,closed375,closed376,closed,old,held=support(args)
    g=s.read(args.grant); assert g['authorized_by']=='Root'
    assert g['scope']==('SCIENCE377_RECOVERY3_PREFIX' if args.mode=='seal-prefix' else 'SCIENCE377_RECOVERY3_STAGE')
    assert str(args.root.resolve())==g['root']
    pins.append(s.verify(g['source_first']))
    pins.append(held.pin(args.grant)); prior=old_parent(p,s,old)
    assert g['previous_campaign_result']==p['previous_result'] and g['old_parent_archive']==p['parent_archive'] and g['old_parent_pb']==p['parent_pb']
    assert g['window_start_utc']==WINDOW_START and g['window_seconds']==WINDOW_SECONDS
    assert g['W_limit']==g['P_limit']==1950000000000 and g['acquisition_seed']==377037001 and g['max_loci']==1
    deadline=datetime.fromisoformat(g['window_start_utc']).timestamp()+g['window_seconds']
    def remaining():
        now=datetime.now(timezone.utc).timestamp(); assert datetime.fromisoformat(g['window_start_utc']).timestamp()<=now<deadline,'Root fixed inclusive window exhausted'
        return deadline-now
    remaining()
    pins.append(s.verify(g['original_manifest']))
    assert Path(g['original_manifest']['path'])==HERE/'SOURCE-MANIFEST.sha256'
    for line in Path(g['original_manifest']['path']).read_text().splitlines():
        digest,name=line.split('  ',1); assert name in FILES and s.sha(HERE/name)==digest
    assert {line.split('  ',1)[1] for line in Path(g['original_manifest']['path']).read_text().splitlines()}==set(FILES)
    pins += [held.pin(HERE/name) for name in FILES]
    assert len(g['role_caps'])==8 and all(type(value) is int and 0<value<=1<<40 for value in g['role_caps'])
    if args.mode=='seal-prefix':
        seal_query_prefix(args,g,s,p,pins,base,legacy,closed375,closed376,closed,old,held,prior,remaining); return
    assert g['mode'] in ('continuation','restore') and args.adapter and args.compile_record and args.link_record
    assert str(args.adapter)==g['adapter']['path'] and held.pin(args.adapter)==s.verify(g['adapter'])
    assert str(args.compile_record)==g['compile_record']['path'] and str(args.link_record)==g['link_record']['path']
    pins += [s.verify(g[key]) for key in ('adapter','compile_record','link_record')]
    assert g['exclusive_native_reservation'] and g['native_builds_and_checkpoint_drained']
    assert sum(g['role_caps'])+sum(g['request']['input_caps'])+(10<<30)<=48<<30
    root=args.root.resolve(); root.mkdir(parents=True,exist_ok=False); results={}; previous_stage=None
    if g['mode']=='continuation':
        assert not g.get('previous_stage'); pins.append(s.verify(g['shared_prefix'])); prefix=s.read(g['shared_prefix']['path'])
        assert prefix['status']=='SCIENCE377_FAILED_QUERY_SHARED_PREFIX_QUALIFIED' and prefix['fork_declared_by']=='Root'
        parents={side:prefix['fork_archive'] for side in ('science1','science2')}
        assert g['request']['operations']==prefix['tail_operations'],'Root continuation must retain the exact remaining original scientific request'
        assert (g['request']['W_spent'],g['request']['P_spent'])==(FORK_W,FORK_P)
        assert not g['request']['restore_P_prefix']
    else:
        pins.append(s.verify(g['previous_stage'])); previous_stage=s.read(g['previous_stage']['path'])
        assert previous_stage['status']=='SCIENCE377_RECOVERY3_STAGE_QUALIFIED_LITERAL_CONTROL' and previous_stage['mode']=='continuation'
        assert previous_stage['window_start_utc']==g['window_start_utc'] and previous_stage['window_seconds']==g['window_seconds']
        assert previous_stage['W_limit']==g['W_limit'] and previous_stage['P_limit']==g['P_limit']
        assert previous_stage['acquisition_seed']==g['acquisition_seed'] and previous_stage['source_first']==g['source_first']
        pins += [s.verify(item) for item in previous_stage['pins']]; parents=previous_stage['final_archives']
        assert g['shared_prefix']==previous_stage['shared_prefix']; pins.append(s.verify(g['shared_prefix'])); prefix=s.read(g['shared_prefix']['path'])
    assert prefix['window_start_utc']==g['window_start_utc'] and prefix['window_seconds']==g['window_seconds'] and prefix['source_first']==g['source_first']
    assert g['role_caps']==prefix['original_grant']['role_caps']
    assert (prefix['fork_W'],prefix['fork_P'],prefix['shared_physical_prefix_W_once'],prefix['shared_physical_prefix_P_once'])==(FORK_W,FORK_P,PREFIX_W,SHARED_P)
    assert prefix['restore_P_prefix']==0 and prefix['logical_paid_P']==FORK_P
    pins += [s.verify(item) for item in prefix['pins']]
    assert g['parents']==parents
    s.write(root/'admission.json',dict(grant=g,pins=pins,actual_failed_checkpoint_continuation=True,new_owner_cold=False,
        original_failed_native_success=False,shared_prefix_counted_once=True,previous_campaign_history_imported=False))
    try:
        for side in ('science1','science2'):
            directory=root/side/('01-continuation' if g['mode']=='continuation' else '01-restore'); directory.mkdir(parents=True,exist_ok=False)
            pins.append(s.verify(parents[side])); source=Path(parents[side]['path'])
            previous=c.archive(source,old,g,closed376)
            step=normalize(g['request'],g); assert step['mode']==g['mode']
            if previous is not None:
                assert (step['W_spent'],step['P_spent'])==(previous['header'][10],previous['header'][12])
                assert (step['expected_TOTAL'],step['expected_UA'])==previous['header'][7:9]
                assert step['checkpoint_P_cap']*2<=g['P_limit']-step['P_spent']
                expected_request=dict(prefix['original_grant']['request'],mode=g['mode'],W_spent=previous['header'][10],P_spent=previous['header'][12],
                    expected_TOTAL=previous['header'][7],expected_UA=previous['header'][8],operations=prefix['tail_operations'] if g['mode']=='continuation' else [],
                    restore_P_prefix=0)
                assert g['request']==expected_request,'all remaining Root scientific bounds/seeds/caps stay literal'
            s.write(directory/'request.json',step)
            if side=='science2':
                forward=Path(results['science1']['directory'])
                assert len(str(directory).encode('utf-8'))==len(str(forward).encode('utf-8'))
                assert len(str(source).encode('utf-8'))==len(str(parents['science1']['path']).encode('utf-8'))
            events,measurement,checked=measured(args,g,s,base,legacy,closed375,closed376,closed,old,held,step,source,previous,directory,remaining,prior)
            initial=s.read(directory/(('initialized' if previous is None else 'restored')+'-gate.json'))['state']
            paid=ledger(events,step,g,s,initial)
            final=c.archive(checked['final_archive']['path'],old,g,closed376,directory/'final.pb')
            assert (paid['W'],paid['P'])==(final['header'][10],final['header'][12])
            assert Path(directory/'final.pb').read_bytes()==final['whole']
            names=['request.json','request.tokens','native.stdout','native.stderr','final.pb']
            for snapshot in checked['snapshots']: names.extend((Path(snapshot['archive']['path']).name,Path(snapshot['payload']['path']).name))
            names=sorted(set(names)); artifacts={name:held.pin(directory/name) for name in names}
            if side=='science2':
                assert set(artifacts)==set(results['science1']['artifacts'])
                for name in names: assert held.same_bytes(artifacts[name]['path'],results['science1']['artifacts'][name]['path']),('literal CONTROL mismatch',name)
            results[side]=dict(directory=str(directory),measurement=measurement,checked=checked,paid=paid,artifacts=artifacts,
                               final_archive=checked['final_archive'],TOTAL=final['header'][7],UA=final['header'][8])
        for item in pins: s.verify(item)
        remaining(); new_w=sum(item['paid']['new_W'] for item in results.values()); new_p=sum(item['paid']['new_P'] for item in results.values())
        earlier_w=previous_stage['campaign_new_physical_W'] if previous_stage else PREFIX_W
        earlier_p=previous_stage['campaign_new_physical_P'] if previous_stage else SHARED_P
        s.write(root/'result.json',dict(status='SCIENCE377_RECOVERY3_STAGE_QUALIFIED_LITERAL_CONTROL',mode=g['mode'],arms=results,shared_prefix=g['shared_prefix'],
            final_archives={side:item['final_archive'] for side,item in results.items()},old_parent_archive=p['parent_archive'],old_full_history=p['parent_archive'],
            old_carried_owner_W=c.W0,old_carried_owner_P=c.P0,old_all_native_physical_W_once=prior['prior_all_native_physical_W_once'],old_all_native_physical_P_once=prior['prior_all_native_physical_P_once'],
            this_stage_both_arm_W=new_w,this_stage_both_arm_P=new_p,campaign_new_physical_W=earlier_w+new_w,campaign_new_physical_P=earlier_p+new_p,
            all_native_physical_W=prior['prior_all_native_physical_W_once']+earlier_w+new_w,all_native_physical_P=prior['prior_all_native_physical_P_once']+earlier_p+new_p,
            old_prefix_counted_once=True,previous_stage=g.get('previous_stage'),normal_final_restore_completed=g['mode']=='restore',normal_final_restore_required=True,
            TOTAL=results['science1']['TOTAL'],UA=results['science1']['UA'],W_limit=g['W_limit'],P_limit=g['P_limit'],acquisition_seed=g['acquisition_seed'],
            exact_live_key_diversity_credit=0,campaign_credit=False,pins=pins,source_first=g['source_first'],window_start_utc=g['window_start_utc'],window_seconds=g['window_seconds']))
    except BaseException as exc:
        actual={}
        for side in ('science1','science2'):
            directory=root/side/('01-continuation' if g['mode']=='continuation' else '01-restore')
            raw=directory/'native.stdout'; events=legacy.prefix_rows(raw) if raw.exists() else []
            actual[side]=dict(events=events,completed_result=results.get(side),raw=held.pin(raw) if raw.exists() else None,
                unknown_unreported_work=raw.exists() and not c.rows(events,'destroyed'),
                saved_checkpoints=[held.pin(path) for path in directory.glob('*.local')] if directory.exists() else [])
        s.write(root/'failure.json',dict(status='STOP_PRESERVE_ACTUAL_LARGE_PREFIX_NO_RETRY_REFILL_RESET',error=repr(exc),traceback=traceback.format_exc(),actual=actual,grant=held.pin(args.grant),
            old_paid_prefix=prior['carried_owner_W'],old_paid_persistence_prefix=prior['carried_owner_P'],success=False,normal_final_restore_completed=False))
        raise


if __name__=='__main__': main()
