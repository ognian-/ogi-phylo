#!/usr/bin/env python3
"""Root-only continued LARGE stages, exact terminal restart and literal CONTROL.

No author execution. Root declares every finite operation, seed, trial target,
budget and new UTC window. Native code alone constructs/searches/adopts trees.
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
FILES=('adapter378.cpp','run_science378.py','check_science378.py','client-schema.md','CONTRACT.md','parameters.json','pins.json','proposed-CMake.cmake')
FROZEN_FILES=FILES
FILES=FILES+('RECOVERY.md','recovery-grant-template.json')
PRIOR_W,PRIOR_P=1538552683277,812633367788
def module(name,path):
    spec=importlib.util.spec_from_file_location(name,path); value=importlib.util.module_from_spec(spec); spec.loader.exec_module(value); return value
c=module('science378_original_observer',HERE/'check_science378.py')
def integer(value,lo=0,hi=(1<<64)-1): assert type(value) is int and lo<=value<=hi; return value


def support(args):
    p=json.loads((HERE/'pins.json').read_text()); item=p['closed374_host']
    assert hashlib.sha256(Path(item['path']).read_bytes()).hexdigest()==item['sha256']
    s=module('science378_closed374',item['path']); pins=[s.verify(p[key]) for key in p if isinstance(p[key],dict) and 'path' in p[key]]
    pins += [s.verify(item) for item in p['public_contracts']]
    catalog=s.read(p['closed375_catalog']['path'])
    pins += [s.verify(catalog[key]) for key in ('science371_host','science372_host','science373_host','science374_host')]
    pins += [s.verify(item) for item in catalog['completed_originals']]
    base=s.definitions(catalog['science371_host'],'science378_closed371')
    closed375=s.definitions(p['closed375_checker'],'science378_closed375')
    closed377=s.definitions(p['closed377_checker'],'science378_closed377')
    closed,old,held=base.helpers(args.closed369); pins.append(held.pin(args.closed369))
    assert str(held.MAT)==p['original_MAT']['path'] and str(held.REF)==p['reference']['path']
    return s,p,pins,base,closed375,closed377,closed,old,held


def normalize(raw,source):
    result=dict(mode=raw['mode'],checkpoint_P_cap=integer(raw['checkpoint_P_cap'],1,600000000000),
        restore_P_prefix=integer(raw['restore_P_prefix'],0,source['header'][11]-source['header'][12]),selection_cap=integer(raw['selection_cap'],1,48<<30),operations=[])
    assert result['mode'] in ('operations','normal_restore')
    for row in raw['operations']:
        assert row['kind'] in ('query','grant','prepared','inspect')
        if row['kind']=='query':
            item=dict(kind='query',work=integer(row['work'],1,600000000000),prefixes=integer(row['prefixes'],1,100000))
            if source['query_cells'][1]: assert item['prefixes']<=source['query_cells'][8],'Root query prefix request must respect captured saved policy'
        elif row['kind']=='grant':
            item=dict(kind='grant',expected_query=integer(row['expected_query'],1),J=integer(row['J'],1),old_cap=integer(row['old_cap'],1),
                new_cap=integer(row['new_cap'],1,c.MAX_CAP),work=integer(row['work'],13,600000000000))
            assert item['J']==item['old_cap'] and item['old_cap']<item['new_cap']
        elif row['kind']=='inspect': item=dict(kind='inspect')
        else:
            item=dict(kind='prepared',close=row['close'],target=integer(row['target'],0,1),work=integer(row['work'],1,600000000000),
                neighborhoods=integer(row['neighborhoods'],1,512),spr=integer(row['spr'],0,128),retain=integer(row['retain'],1,16),
                publish_work=integer(row['publish_work'],1,600000000000),spr_policy=integer(row['spr_policy'],0,1),
                fences=row['fences'],require_terminal_bank=row['require_terminal_bank'],starts=[],advances=[])
            assert item['close'] in ('publish','discard') and item['publish_work']<=item['work']
            assert type(item['fences']) is bool and not item['fences']
            assert type(item['require_terminal_bank']) is bool and (not item['require_terminal_bank'] or item['close']=='publish')
            for start in row['starts']:
                kind={'current':0,'independent':4,'perturbed':5,'terminal':6}[start['kind']]
                seed=integer(start.get('seed',0)); depth=integer(start.get('depth',0),0,64)
                attempt=integer(start.get('terminal_attempt',0)); index=integer(start.get('terminal_index',0),0,7)
                if kind in (0,6): assert seed==depth==0
                if kind==4: assert depth==0
                if kind==5: assert depth>0
                if kind==6: assert attempt>0
                else: assert attempt==index==0
                item['starts'].append([kind,seed,depth,attempt,index])
            assert 1<=len(item['starts'])<=8
            for advance in row['advances']:
                item['advances'].append(dict(start=integer(advance['start'],0,len(item['starts'])-1),neighborhoods=integer(advance['neighborhoods'],1,512),work=integer(advance['work'],1,item['work'])))
            assert 1<=len(item['advances'])<=8192
            order=[a['start'] for a in item['advances']]; assert order==sorted(order) and set(order)==set(range(len(item['starts'])))
        result['operations'].append(item)
    assert len(result['operations'])<=32
    assert bool(result['operations'])==(result['mode']=='operations')
    return result


def token_cells(step,source):
    h=source['header']; cells=[1,0 if step['mode']=='operations' else 2,h[9],h[11],h[10],h[12],h[7],h[8],source['epoch'][7],
        step['checkpoint_P_cap'],step['restore_P_prefix'],step['selection_cap'],len(step['operations'])]
    for row in step['operations']:
        if row['kind']=='query': cells.extend((0,row['work'],row['prefixes']))
        elif row['kind']=='grant': cells.extend((1,row['expected_query'],row['J'],row['old_cap'],row['new_cap'],row['work']))
        elif row['kind']=='inspect': cells.append(3)
        else:
            cells.extend((2,int(row['close']=='publish'),row['target'],row['work'],row['neighborhoods'],row['spr'],row['retain'],len(row['starts']),len(row['advances']),row['publish_work'],row['spr_policy'],int(row['fences']),int(row['require_terminal_bank'])))
            for start in row['starts']: cells.extend(start)
            for advance in row['advances']: cells.extend((advance['start'],advance['neighborhoods'],advance['work']))
    return cells


def tokens(step,source,path):
    with path.open('x') as target: target.write('\n'.join(map(str,token_cells(step,source)))+'\n')


def matched_controls(step,prepared_results,declared,closed377):
    comparisons=[]
    for group in declared:
        cold_index=integer(group['cold_operation'],0,len(step['operations'])-1); warm_index=integer(group['warm_operation'],0,len(step['operations'])-1)
        if warm_index not in prepared_results: continue
        assert cold_index in prepared_results and cold_index<warm_index
        cold,warm=step['operations'][cold_index],step['operations'][warm_index]; start=integer(group['warm_start'],0,len(warm['starts'])-1)
        assert cold['close']=='discard' and warm['close']=='publish' and len(cold['starts'])==1 and cold['starts'][0]==warm['starts'][start]==[0,0,0,0,0]
        assert cold['target']==warm['target'] and all(cold[key]==warm[key] for key in ('neighborhoods','spr','retain','spr_policy'))
        assert cold['advances']==[dict(row,start=0) for row in warm['advances'] if row['start']==start]
        a,b=prepared_results[cold_index],prepared_results[warm_index]
        assert all(a['last'][key]==b['last'][key] for key in ('input_revision','before_total','before_ua'))
        assert all(a['last'][key]==b['last'][key] for key in ('max_neighborhoods','max_spr_escapes','retain_limit','spr_policy'))
        x,y=a['starts'][0],b['starts'][start]
        complete=all(row['finished'] and row['seed_evaluations']==1 and row['stop'] in (1,2,3,4,5) and not row['duplicate_starts'] for row in (x,y))
        keys=(*closed377.NUMERICAL,'spr_improving_prefixes') if hasattr(closed377,'NUMERICAL') else ('seed_total','seed_ua','endpoint_total','endpoint_ua','candidates_scored','nni_attempted','nni_completed','spr_attempted','spr_completed','accepted_nni','accepted_spr','spr_improving_prefixes','stop','outcome','finished')
        differences={key:[x[key],y[key]] for key in keys if x[key]!=y[key]}
        if complete: assert not differences,('complete current-only/mixed public numerical control mismatch',differences)
        comparisons.append(dict(declaration=group,complete_resource_free=complete,differences=differences,
            cold_actual_work=a['last']['work'],warm_actual_work=b['last']['work'],scope='same paid carrier/exact members/protection/declared current policy; no live-key equality claim'))
    return comparisons


def measured(args,g,s,base,closed375,closed377,closed,old,held,source,step,directory,remaining):
    tokens(step,source,directory/'request.tokens'); began=time.monotonic(); child=os.fork()
    if child==0:
        status,label=1,'restored'
        def interrupt(signum,frame): raise RuntimeError('native ended before actual checkpoint gate')
        signal.signal(signal.SIGTERM,interrupt)
        try:
            while not (directory/'restored.ready').exists(): remaining(); time.sleep(.1)
            events=held_rows(directory/'native.stdout'); domain=base.metadata(events,held)
            restore=c.one(events,'restore'); live=[r for r in c.rows(events,'state') if r['label']=='restored-gate']; assert len(live)==1; live=live[0]
            assert restore['completed'] and restore['restored'] and restore['reload_fresh'] and not restore['cancelled']
            assert restore['extra_P']==step['restore_P_prefix']+restore['work'] and 0<restore['reload_work']<=restore['work']<=step['checkpoint_P_cap']
            assert (restore['reload_TOTAL'],restore['reload_UA'])==source['header'][7:9] and (restore['leaves'],restore['sites'],restore['classes'])==(33039,29903,14966)
            assert (live['W'],live['P'])==(source['header'][10],source['header'][12]+restore['extra_P'])
            assert live['revision']==source['value_header'][1] and live['RNG']==source['epoch'][7] and not live['loci']
            recovered=c.rows(events,'recovered_target_keys'); assert [r['target'] for r in recovered]==[0,1]
            assert [tuple(r['members']) for r in recovered]==list(source['initial_members'])
            s.write(directory/'restored-gate.json',dict(status='ACTUAL_FRESH_NORMAL_RESTORE',state=live,restore=restore,saved_source_W=source['header'][10],saved_source_P=source['header'][12],logical_live_state_is_checkpoint=False))
            remaining(); (directory/'allow-restored').touch(exist_ok=False)
            previous=source; basis=live; last_event=0; snapshots=[]; checks=[]; pending=[]; cp=0; captures=[]; restarts=[]
            running_summary=dict(source['refinement']['prepared']['summary'],spr_improving_prefixes=source['spr_prefixes'][1]); prepared_results={}; comparisons=[]
            operations=step['operations'] if step['mode']=='operations' else [dict(kind='restore')]
            for index,op in enumerate(operations):
                pending.append((index,op))
                last=index+1==len(operations)
                if op['kind']=='inspect' or (op['kind']=='prepared' and op['close']=='discard'):
                    if not last: continue
                cp+=1; label='boundary-%03d'%cp
                while not (directory/(label+'.ready')).exists(): remaining(); time.sleep(.1)
                events=held_rows(directory/'native.stdout'); snapshots_rows=c.rows(events,'snapshot'); assert len(snapshots_rows)==cp
                filename=snapshots_rows[-1]['file']; assert filename in (label+'.local','final.local') and snapshots_rows[-1]['okay']
                payload=directory/(label+'.pb'); raw=c.extract(directory/filename,old,payload)
                native=c.rows(events,'checkpoint')[-1]
                assert native['completed'] and native['published'] and native['source_fresh'] and native['reload_fresh'] and not native['cancelled']
                assert (native['source_TOTAL'],native['source_UA'])==raw['header'][7:9]==(native['reload_TOTAL'],native['reload_UA'])
                qualification=old.qualify(held,payload,directory,label,raw['header'][7:9],domain,remaining,native)
                s.write(directory/(label+'-qualification.json'),qualification)
                current=c.archive(directory/filename,old,closed377,closed375,g)
                assert current['identity']==source['identity'] and current['initial_members']==source['initial_members']
                base.bind_whole(current,old,held)
                checked=[]
                for ordinal,declared in pending:
                    if declared['kind']=='query':
                        recent=events[last_event:]; admission=c.one(recent,'query_admission')
                        assert (admission['before_W'],admission['before_P'])==(basis['W'],basis['P'])
                        assert admission['requested_cap']==declared['work'] and admission['prefixes']==declared['prefixes']
                        result=closed377.validate_large_query(recent,previous,current,dict(work=admission['effective_work'],prefixes=declared['prefixes']),base,closed,s)
                        if g['purpose']=='query49':
                            assert current['query_cells'][31] and current['query_cells'][17]==current['value_header'][1],'first current-bank query has no freshly verified feasible boundary'
                        c.preserved(previous,current,old,'query',result['call']['adopted'])
                    elif declared['kind']=='grant':
                        result=c.validate_grant(events,previous,current,declared,ordinal); c.preserved(previous,current,old,'grant')
                    elif declared['kind']=='prepared':
                        result=c.validate_prepared(events,previous,current if declared['close']=='publish' else None,declared,ordinal,basis,closed375,running_summary)
                        basis=result['after_state']; running_summary=result['summary']
                        prepared_results[ordinal]=result
                        if declared['close']=='publish':
                            c.preserved(previous,current,old,'prepared',result['adopted'])
                            if result['new_bank_captured']: captures.append(dict(operation=ordinal,bank=current['terminal_bank'],archive=held.pin(directory/filename)))
                            restarts.extend(result['restarts'])
                    elif declared['kind']=='restore': result=dict(normal_restore=True); c.preserved(previous,current,old,'restore')
                    else: result=dict(passive_inspection=True)
                    checked.append(dict(operation=ordinal,kind=declared['kind'],result=result))
                pending=[]; boundary=[r for r in c.rows(events,'state') if r['label']==label]; assert len(boundary)==1; basis=boundary[0]
                assert current['refinement']['prepared']['summary']=={key:running_summary[key] for key in c.AGG}
                comparisons=matched_controls(step,prepared_results,g.get('matched_controls',[]),closed377)
                assert (basis['W'],basis['P'],basis['revision'],basis['TOTAL'],basis['UA'])==(current['header'][10],current['header'][12],current['value_header'][1],*current['header'][7:9])
                checks.extend(checked); snapshots.append(dict(archive=held.pin(directory/filename),payload=held.pin(payload),qualification=qualification))
                s.write(directory/(label+'-gate.json'),dict(status='ACTUAL_CP_ALL_MASK_AND_SEPARATE_FOURSTATE_QUALIFIED',checked=checked,qualification=qualification))
                previous=current; last_event=events.index(boundary[0])+1
                remaining(); (directory/('allow-'+label)).touch(exist_ok=False)
                if filename=='final.local': break  # Explicit actual stopped prefix, including missing capture.
            s.write(directory/'checker-result.json',dict(status='ACTUAL_QUALIFIED_PREFIX',snapshots=snapshots,checks=checks,captures=captures,restarts=restarts,matched_controls=comparisons,
                final_archive=snapshots[-1]['archive'],final_payload=snapshots[-1]['payload'],presearch_checkpoint_calls=0))
            status=0
        except BaseException as exc:
            refuse=directory/('refuse-'+label)
            if not refuse.exists(): refuse.touch(exist_ok=False)
            s.write(directory/'checker-failure.json',dict(error=repr(exc),traceback=traceback.format_exc(),gate=label,no_refill_reset_retry=True))
        finally:
            s.write(directory/'checker-exit.json',dict(status=status,wall_seconds=time.monotonic()-began)); os._exit(status)
    error=result=None
    try: result=held.run(directory,'native',[args.adapter,g['_source_path'],directory,directory/'request.tokens',*g['role_caps']],remaining())
    except BaseException as exc: error=exc
    finally:
        if error is not None:
            try: os.kill(child,signal.SIGTERM)
            except ProcessLookupError: pass
        _,status,usage=os.wait4(child,0)
        s.write(directory/'checker.measurement.json',dict(exit_code=os.waitstatus_to_exitcode(status),process_drained=True,wall_seconds=time.monotonic()-began,
            user_seconds=usage.ru_utime,system_seconds=usage.ru_stime,peak_rss_kib=usage.ru_maxrss,input_blocks=usage.ru_inblock,output_blocks=usage.ru_oublock))
    if error is not None: raise error
    assert os.waitstatus_to_exitcode(status)==0
    return (*result,s.read(directory/'checker-result.json'))


def held_rows(path):
    return [json.loads(line) for line in Path(path).read_text().splitlines() if line.startswith('{')]


def ledger(events,source,step,g,s,failed_prefix=False):
    w,p=source['header'][10],source['header'][12]+step['restore_P_prefix']; sessions={}; queries=grants=0
    for row in events:
        phase=row['phase']
        if phase=='restore':
            assert row['completed'] and row['restored'] and row['reload_fresh'] and not row['cancelled']
            assert row['extra_P']==step['restore_P_prefix']+row['work'] and 0<row['reload_work']<=row['work']<=step['checkpoint_P_cap']
            p+=row['work']; assert (row['W'],row['P'])==(w,p)
        elif phase=='checkpoint':
            assert row['completed'] and row['published'] and row['source_fresh'] and row['reload_fresh'] and not row['cancelled']
            assert row['source_work']>0 and row['reload_work']>0 and row['source_work']+row['reload_work']<=row['work']<=step['checkpoint_P_cap']
            p+=row['work']; assert (row['W'],row['P'])==(w,p)
        elif phase=='query':
            queries+=1; assert (row['before_W'],row['before_P'])==(w,p)
            assert row['attempted'] and row['retained'] and not row['cancelled'] and not row['stale'] and row['error'] in (0,4)
            assert sum(row[key] for key in s.PHASES)==row['work'] and 0<row['work']<=600000000000
            w+=row['work']; assert (row['W'],row['P'])==(w,p)
        elif phase=='continuation_operation':
            grants+=1; assert (row['before_W'],row['before_P'])==(w,p)
            assert row['okay'] and row['attempted'] and row['published'] and not row['stale'] and not row['error'] and row['work']==13
            w+=13; assert (row['W'],row['P'])==(w,p)
        elif phase=='prepared_operation':
            assert (row['before_W'],row['before_P'])==(w,p)
            prior=sessions.get(row['session'],0); assert prior<=row['work']<=step['operations'][row['session']]['work']
            w+=row['work']-prior; sessions[row['session']]=row['work']; assert (row['W'],row['P'])==(w,p)
        elif phase=='state':
            assert (row['W'],row['P'])==(w,p) and row['W_limit']==source['header'][9] and row['P_limit']==source['header'][11]
            assert row['ready'] and row['retained'] and row['RNG']==source['epoch'][7] and not row['loci']
        elif phase in ('budget','destroyed_budget','budget_before_query','budget_after_query'):
            assert row['limit']==g['role_caps'][s.ROLES.index(row['role'])] and 0<=row['scratch']<=row['current']<=row['peak']<=row['limit'] and row['scratch_peak']<=row['peak']
            if phase=='destroyed_budget': assert not row['current']
        elif phase=='provider': assert not row['current']
        assert w<=source['header'][9] and p<=source['header'][11]
    destroyed=c.one(events,'destroyed')
    if failed_prefix:
        assert not c.rows(events,'phase_complete') and not c.rows(events,'retirement')
        assert destroyed['result']==1 and destroyed['providers_zero'] and not queries and not grants and set(sessions)=={0}
        assert len(c.rows(events,'restore'))==len(c.rows(events,'checkpoint'))==1 and len(c.rows(events,'destroyed_budget'))==8
        return dict(W=w,P=p,new_W=w-source['header'][10],new_P=p-source['header'][12]-step['restore_P_prefix'],
            engineering_gate_complete=False,executed_operations=1,unexecuted_operations=len(step['operations'])-1,providers_zero=True,owned_finish=False,native_success=False)
    done=c.one(events,'phase_complete'); retired=c.one(events,'retirement')
    assert done['protocol_version']==1 and done['campaign']==378 and done['usable'] and not destroyed['result'] and destroyed['providers_zero']
    assert not any(done[key] for key in ('presearch_checkpoint_calls','initializer_calls','acquisition_calls','refinement_calls','fork_calls'))
    assert done['query_calls']==queries and done['continuation_calls']==grants and done['prepared_sessions']==len(sessions) and done['checkpoint_calls']==len(c.rows(events,'checkpoint'))
    assert done['declared_operations']==len(step['operations']) and done['operations_executed']+done['unexecuted_operations']==len(step['operations'])
    assert len(c.rows(events,'restore'))==1 and len(c.rows(events,'destroyed_budget'))==8
    assert retired['owner_reset'] and retired['owned_usable'] and not retired['extra_score_calls']
    assert (retired['owned_leaves'],retired['owned_sites'],retired['owned_classes'])==(33039,29903,14966)
    final=[row for row in c.rows(events,'state') if row['label']=='final']; assert len(final)==1
    assert (retired['TOTAL'],retired['UA'])==(final[0]['TOTAL'],final[0]['UA'])
    if done['unexecuted_operations']:
        evidence=c.rows(events,'engineering_gate'); assert evidence and not evidence[-1]['engineering_gate_complete']
        assert evidence[-1]['dependent_operations_unexecuted']==done['unexecuted_operations'] and not evidence[-1]['automatic_retry'] and not evidence[-1]['trial_regrant']
    return dict(W=w,P=p,new_W=w-source['header'][10],new_P=p-source['header'][12]-step['restore_P_prefix'],
        engineering_gate_complete=bool(done['engineering_gate_complete']),executed_operations=done['operations_executed'],unexecuted_operations=done['unexecuted_operations'],providers_zero=True,owned_finish=True)


def scope_check(g,source,step,previous,p):
    purpose=g['purpose']; assert purpose in ('query49','grant_capture','continued_attempt','terminal_restart','enriched_query','normal_restore')
    if purpose=='query49':
        assert previous is None and source['wire_header'][1]==2 and source['joint_trials']==c.OLD_CAP
        assert source['value_header'][1]==45 and source['header'][35]==49
        assert len(step['operations'])==1 and step['operations'][0]['kind']=='query'
    elif purpose=='normal_restore': assert step['mode']=='normal_restore' and previous is not None
    else:
        assert previous is not None and step['mode']=='operations'
        if purpose=='grant_capture':
            assert source['wire_header'][1]==2 and source['query_cells'][17]==source['value_header'][1] and source['query_cells'][31]
            assert step['operations'][0]['kind']=='grant'
        else: assert source['wire_header'][1]==3 and not any(op['kind']=='grant' for op in step['operations'])
    assert sum(op['kind']=='grant' for op in step['operations'])<=1
    if purpose=='terminal_restart':
        assert source['terminal_bank']['count']>0 and any(op['kind']=='prepared' and any(start[0]==6 for start in op['starts']) for op in step['operations'])
    if purpose in ('grant_capture','continued_attempt'):
        generated=[start for op in step['operations'] if op['kind']=='prepared' and op['close']=='publish' for start in op['starts'] if start[0] in (4,5)]
        query_changed=source['whole']!=Path(p['parent_pb']['path']).read_bytes()
        publications=[op for op in step['operations'] if op['kind']=='prepared' and op['close']=='publish']
        if publications:
            assert query_changed or any(start[1] not in (376037064,377037101) for start in generated),'Root must declare a new seed or supply the actual query-changed carrier'
            if not query_changed:
                assert g.get('seed_novelty_attested_by')=='Root'
                declared={tuple(row) for row in g['new_seed_declarations']}
                assert declared and declared<={tuple(start[:3]) for start in generated}
                assert all(kind in (4,5) and seed not in (376037064,377037101) for kind,seed,depth in declared)
            assert g.get('matched_controls'),'Root declares a meaningful current-only/mixed matched-control scope for new search'


def failed_prefix(g,previous,root,s,base,closed375,closed377,old,held,pins):
    """Validate one preserved failed process; reuse its executed qualification.

    This is neither a successful previous stage nor another native process.
    Its one physical marginal is added to the shared history exactly once.
    """
    f=g['failed_prefix']; assert f['authorized_by']=='Root' and previous is not None
    pins.append(s.verify(f['diagnosis'])); diagnosis=s.read(f['diagnosis']['path'])
    assert f['diagnosis']['sha256']=='5e34b11bf7cef67f72e3a11fe058158e8f546d946c62f4e94fd2bd4801b52161'
    assert diagnosis['status']=='FAILED_PROCESS_NUMERICALLY_QUALIFIED_PAID_PREFIX_NOT_OWNED_FINISH'
    assert not any(diagnosis[key] for key in ('owned_finish','normal_finish','phase_complete','recovery_authorized','campaign_credit'))
    pins += [s.verify(diagnosis[key]) for key in ('preservation','failure')]
    failure=s.read(diagnosis['failure']['path']); assert failure['success'] is False
    pins += [s.verify(f['admission']),s.verify(f['original_manifest'])]
    admission=s.read(f['admission']['path']); original=admission['grant']
    assert Path(f['admission']['path']).parent==Path(original['root'])
    pins.append(s.verify(failure['grant'])); assert s.read(failure['grant']['path'])==original
    assert original['authorized_by']=='Root' and original['scope']==g['scope'] and original['purpose']=='terminal_restart'
    assert original['previous_stage']==g['previous_stage'] and original['parents']==previous['final_archives']
    for key in ('source_first','role_caps','window_start_utc','window_seconds','compile_record','link_record'):
        assert original[key]==g[key]
    assert (original['adapter']['sha256'],original['adapter']['bytes'])==(g['adapter']['sha256'],g['adapter']['bytes'])
    assert original['original_manifest']==f['original_manifest'] and f['original_manifest']['sha256']=='85828df956c7c490f9319a431856f6375c61293f99a9635b3339c6e1ad83a06e'
    entries=[line.split('  ',1) for line in Path(f['original_manifest']['path']).read_text().splitlines()]
    assert len(entries)==len(FROZEN_FILES) and {name for _,name in entries}==set(FROZEN_FILES)
    saved_pins={item['path']:item for item in admission['pins']}
    for digest,name in entries:
        path=Path(f['original_manifest']['path']).parent/name; assert saved_pins[str(path)]['sha256']==digest
        pins.append(s.verify(saved_pins[str(path)]))
    assert s.sha(HERE/'adapter378.cpp')==dict((name,digest) for digest,name in entries)['adapter378.cpp']
    expected={'request.json','request.tokens','native.stdout','native.stderr','native.measurement.json','checker.measurement.json','checker-failure.json','boundary-001.local','boundary-001-qualification.json'}
    files=f['files']; assert set(files)==expected
    directory=Path(f['admission']['path']).parent/'science1'/'01-stage'
    for name,item in files.items():
        assert Path(item['path'])==directory/name; pins.append(s.verify(item))
    for key,name in (('raw','native.stdout'),('checkpoint','boundary-001.local'),('qualification','boundary-001-qualification.json')):
        assert diagnosis[key]==files[name]
    assert not (directory.parent.parent/'science2'/'01-stage'/'native.stdout').exists(),'no second failed-prefix arm may be invented'
    native=s.read(files['native.measurement.json']['path']); checker=s.read(files['checker.measurement.json']['path'])
    assert native['exit_code']==checker['exit_code']==1 and native['process_group_drained'] and checker['process_drained'] and not native['hard_timeout']
    assert native['stdout']==files['native.stdout'] and native['stderr']==files['native.stderr']
    assert native['argv'][0]==original['adapter']['path'] and native['argv'][1]==original['parents']['science1']['path']
    assert native['argv'][2:4]==[str(directory),str(directory/'request.tokens')] and list(map(int,native['argv'][4:]))==g['role_caps']
    pins.append(s.verify(original['parents']['science1']))
    rejected=s.read(files['checker-failure.json']['path'])
    assert rejected['gate']=='boundary-001' and rejected['error']=='AssertionError()' and 'member_count' in rejected['traceback']
    events=held_rows(directory/'native.stdout'); domain=base.metadata(events,held)
    # Bind the already executed all-mask audit and independent four-state run
    # before interpreting any diagnostic checkpoint fields.
    qualification=s.read(files['boundary-001-qualification.json']['path'])
    for key in ('payload','vector'): pins.append(s.verify(qualification[key]))
    for key in ('original_observations','independent_fourstate'):
        call=qualification[key]; assert call['exit_code']==0 and call['process_group_drained'] and not call['hard_timeout']
        pins += [s.verify(call[stream]) for stream in ('stdout','stderr')]
    assert qualification['original_observations']['argv'][-3:]==[str(held.MAT),str(held.REF),qualification['payload']['path']]
    assert qualification['independent_fourstate']['argv'][1:]==[qualification['payload']['path'],qualification['vector']['path']]
    assert qualification['original_audit']['path']==str(held.MAT) and qualification['candidate_audit']['path']==qualification['payload']['path']
    assert qualification['original_audit']['unique_mutation_coordinates_per_record'] and qualification['candidate_audit']['unique_mutation_coordinates_per_record']
    observations=s.read(qualification['original_observations']['stdout']['path'])
    assert observations['status']=='PASS' and len(observations['outputs'])==1
    observed=observations['outputs'][0]
    assert observed['path']==qualification['payload']['path'] and observed['exact_sparse_rows_equal']
    assert (observed['leaves'],observed['reference_sites'],observed['implied_leaf_site_masks'])==(33039,29903,987965217)
    score=s.read(qualification['independent_fourstate']['stdout']['path']); assert score==qualification['score']
    assert score['status']=='PASS' and score['method']=='independent_four_state_sankoff_raw_allele_masks'
    assert (score['leaves'],score['sites'],score['allowed_masks'])==(33039,29903,987965217)
    mapped=held.vectors(qualification['vector']['path'],domain,root/'failed-prefix-weighted.tsv')
    assert mapped==qualification['mapped'] and mapped['classes']==14966
    checkpoint=c.one(events,'checkpoint'); assert checkpoint==qualification['P_charged_current_native_reload']
    source=c.archive(original['parents']['science1']['path'],old,closed377,closed375,g)
    current=c.archive(files['boundary-001.local']['path'],old,closed377,closed375,g)
    assert Path(qualification['payload']['path']).read_bytes()==current['whole']
    assert (score['total'],score['ua'])==current['header'][7:9]==(mapped['total'],mapped['ua'])
    step=normalize(original['request'],source); assert s.read(files['request.json']['path'])==step and step['restore_P_prefix']==0
    assert Path(files['request.tokens']['path']).read_text()=='\n'.join(map(str,token_cells(step,source)))+'\n'
    assert len(step['operations'])==2 and all(op['kind']=='prepared' and op['close']=='publish' for op in step['operations'])
    assert [row['session'] for row in c.rows(events,'prepared_request')]==[0]
    restore=c.one(events,'restore'); basis=[row for row in c.rows(events,'state') if row['label']=='restored-gate']; assert len(basis)==1; basis=basis[0]
    assert restore['completed'] and restore['restored'] and restore['reload_fresh'] and not restore['cancelled']
    assert (restore['reload_TOTAL'],restore['reload_UA'])==source['header'][7:9] and (restore['leaves'],restore['sites'],restore['classes'])==(33039,29903,14966)
    assert (basis['W'],basis['P'])==(source['header'][10],source['header'][12]+restore['work'])
    assert basis['revision']==source['value_header'][1] and basis['RNG']==source['epoch'][7] and not basis['loci']
    recovered=c.rows(events,'recovered_target_keys'); assert [row['target'] for row in recovered]==[0,1]
    assert [tuple(row['members']) for row in recovered]==list(source['initial_members'])
    assert checkpoint['source_TOTAL']==checkpoint['reload_TOTAL']==current['header'][7] and checkpoint['source_UA']==checkpoint['reload_UA']==current['header'][8]
    assert (checkpoint['leaves'],checkpoint['sites'],checkpoint['classes'])==(33039,29903,14966)
    result=c.validate_prepared(events,source,current,step['operations'][0],0,basis,closed375)
    c.preserved(source,current,old,'prepared',result['adopted']); base.bind_whole(current,old,held)
    assert result['new_bank_captured'] and len(result['restarts'])==1
    assert result['restarts'][0]['attempt']==source['terminal_bank']['attempt']==6
    assert current['terminal_bank']['attempt']==7 and current['terminal_bank']['count']==1
    assert current['terminal_bank']['terminals'][0]['canonical_identity']==source['terminal_bank']['terminals'][0]['canonical_identity']
    assert current['joint_trials']==13113126 and current['epoch'][7]==377037001
    paid=ledger(events,source,step,original,s,failed_prefix=True)
    assert (paid['W'],paid['P'])==current['header'][10:13:2]==(diagnosis['owner_W'],diagnosis['owner_P'])
    assert (paid['new_W'],paid['new_P'])==(f['physical_W'],f['physical_P'])==(diagnosis['new_W'],diagnosis['new_P'])==(18991176630,15638860141)
    assert previous['campaign_new_physical_W']+paid['new_W']==diagnosis['campaign_new_physical_W']
    assert previous['campaign_new_physical_P']+paid['new_P']==diagnosis['campaign_new_physical_P']
    assert (PRIOR_W+diagnosis['campaign_new_physical_W'],PRIOR_P+diagnosis['campaign_new_physical_P'])==(diagnosis['all_native_physical_W'],diagnosis['all_native_physical_P'])
    accepted=dict(status='ACTUAL_FAILED_PREFIX_QUALIFIED_NOT_OWNED_FINISH',paid=paid,qualification=files['boundary-001-qualification.json'],
        restart_evidence=result['restarts'],checkpoint=files['boundary-001.local'],normal_finish=False,native_success=False,shared_physical_count=1,diagnosis=f['diagnosis'])
    s.write(root/'failed-prefix-validation.json',accepted)
    return accepted


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    for name in ('root','adapter','grant','closed369','compile-record','link-record'): parser.add_argument('--'+name,type=Path,required=True)
    args=parser.parse_args(); assert not sys.flags.optimize
    s,p,pins,base,closed375,closed377,closed,old,held=support(args)
    g=s.read(args.grant); assert g['authorized_by']=='Root' and g['scope']=='SCIENCE378_CONTINUED_LARGE_STAGE'
    assert g['root']==str(args.root.resolve()) and g['exclusive_native_reservation'] and g['native_builds_and_checkpoint_drained']
    pins += [held.pin(args.grant),s.verify(g['source_first']),s.verify(g['original_manifest']),s.verify(g['adapter']),s.verify(g['compile_record']),s.verify(g['link_record'])]
    assert str(args.adapter)==g['adapter']['path'] and str(args.compile_record)==g['compile_record']['path'] and str(args.link_record)==g['link_record']['path']
    assert Path(g['original_manifest']['path'])==HERE/'SOURCE-MANIFEST.sha256'
    entries=[line.split('  ',1) for line in Path(g['original_manifest']['path']).read_text().splitlines()]
    assert {name for _,name in entries}==set(FILES)
    for digest,name in entries: assert s.sha(HERE/name)==digest; pins.append(held.pin(HERE/name))
    assert len(g['role_caps'])==8 and all(type(cap) is int and cap>0 for cap in g['role_caps'])
    assert sum(g['role_caps'])+g['request']['selection_cap']+(10<<30)<=48<<30
    assert type(g['window_seconds']) is int and 0<g['window_seconds']<=43200
    start=datetime.fromisoformat(g['window_start_utc']).timestamp(); deadline=start+g['window_seconds']
    def remaining():
        now=datetime.now(timezone.utc).timestamp(); assert start<=now<deadline,'Root declared Science378 window exhausted'; return deadline-now
    remaining(); previous=None
    prior=s.read(p['previous_result']['path'])
    assert prior['normal_final_restore_completed'] and (prior['all_native_physical_W'],prior['all_native_physical_P'])==(PRIOR_W,PRIOR_P)
    assert prior['final_archives']['science1']['sha256']==p['parent_archive']['sha256']
    if g.get('previous_stage'):
        pins.append(s.verify(g['previous_stage'])); previous=s.read(g['previous_stage']['path'])
        assert previous['status']=='SCIENCE378_STAGE_QUALIFIED_LITERAL_CONTROL' and previous['source_first']==g['source_first']
        if g.get('begin_main_window_after_query',False):
            assert previous['purpose']=='query49' and g['purpose']=='grant_capture' and g['request']['operations'][0]['kind']=='grant'
        else: assert previous['window_start_utc']==g['window_start_utc'] and previous['window_seconds']==g['window_seconds']
        pins += [s.verify(item) for item in previous['pins']]; parents=previous['final_archives']
    else: parents={side:p['parent_archive'] for side in ('science1','science2')}
    root=args.root.resolve(); root.mkdir(parents=True,exist_ok=False); results={}; failed=None
    if g.get('failed_prefix'):
        assert previous is not None and not previous.get('failed_prefix_history') and not g.get('begin_main_window_after_query',False)
        assert g['purpose']=='terminal_restart' and g['request']['restore_P_prefix']==0
        failed=failed_prefix(g,previous,root,s,base,closed375,closed377,old,held,pins)
        parents={side:failed['checkpoint'] for side in ('science1','science2')}
    assert g['parents']==parents
    s.write(root/'admission.json',dict(grant=g,pins=pins,prior_physical_W_once=PRIOR_W,prior_physical_P_once=PRIOR_P,no_new_experiment=True,no_WP_refill=True))
    try:
        for side in ('science1','science2'):
            pins.append(s.verify(parents[side])); source=c.archive(parents[side]['path'],old,closed377,closed375,g)
            step=normalize(g['request'],source); scope_check(g,source,step,previous,p)
            directory=root/side/'01-stage'; directory.mkdir(parents=True,exist_ok=False); s.write(directory/'request.json',step)
            if side=='science2':
                assert len(str(directory).encode())==len(results['science1']['directory'].encode())
                assert len(parents[side]['path'].encode())==len(parents['science1']['path'].encode())
            runtime_grant=dict(g,_source_path=parents[side]['path'])
            events,measurement,checked=measured(args,runtime_grant,s,base,closed375,closed377,closed,old,held,source,step,directory,remaining)
            paid=ledger(events,source,step,g,s); final=c.archive(checked['final_archive']['path'],old,closed377,closed375,g,directory/'final.pb')
            assert (paid['W'],paid['P'])==(final['header'][10],final['header'][12])
            names=['request.json','request.tokens','native.stdout','native.stderr','final.pb']
            for snap in checked['snapshots']: names += [Path(snap['archive']['path']).name,Path(snap['payload']['path']).name]
            artifacts={name:held.pin(directory/name) for name in sorted(set(names))}
            if side=='science2':
                assert artifacts.keys()==results['science1']['artifacts'].keys()
                for name in artifacts: assert held.same_bytes(artifacts[name]['path'],results['science1']['artifacts'][name]['path']),('literal CONTROL mismatch',name)
            old_restarts=previous['arms'][side]['restart_evidence'] if previous else []
            cross_process=[]
            # New native process, actual source bank and one fresh terminal seed
            # trial establish restart. Historical TOTAL is never substituted.
            if checked['restarts']:
                assert source['wire_header'][1]==3 and source['terminal_bank']['count']>0
                for proof in checked['restarts']:
                    if proof['attempt']==source['terminal_bank']['attempt'] and proof['terminal_index']<source['terminal_bank']['count']:
                        assert tuple(proof['source_structural_identity'])==source['terminal_bank']['terminals'][proof['terminal_index']]['canonical_identity']
                        cross_process.append(dict(proof,restored_source=parents[side],fresh_native_process=measurement,
                            old_source_stage=None if failed else g.get('previous_stage'),source_owned_finish=not bool(failed),failed_source_prefix=g.get('failed_prefix')))
            restart_evidence=old_restarts+cross_process
            independent_restart=any(proof.get('source_descriptor',{}).get('seed_kind')==4 and proof.get('source_owned_finish',False) for proof in restart_evidence)
            results[side]=dict(directory=str(directory),measurement=measurement,checked=checked,paid=paid,artifacts=artifacts,
                final_archive=checked['final_archive'],TOTAL=final['header'][7],UA=final['header'][8],restart_evidence=restart_evidence,
                terminal_restart_gate=bool(restart_evidence),independent_terminal_restart_gate=independent_restart,new_terminal_bank_captured=bool(checked['captures']))
        for item in pins: s.verify(item)
        remaining(); new_w=sum(item['paid']['new_W'] for item in results.values()); new_p=sum(item['paid']['new_P'] for item in results.values())
        cumulative_w=(previous['campaign_new_physical_W'] if previous else 0)+(failed['paid']['new_W'] if failed else 0)+new_w
        cumulative_p=(previous['campaign_new_physical_P'] if previous else 0)+(failed['paid']['new_P'] if failed else 0)+new_p
        restart_gate=all(item['terminal_restart_gate'] for item in results.values())
        independent_restart_gate=all(item['independent_terminal_restart_gate'] for item in results.values())
        normal=step['mode']=='normal_restore'
        s.write(root/'result.json',dict(status='SCIENCE378_STAGE_QUALIFIED_LITERAL_CONTROL',purpose=g['purpose'],arms=results,
            final_archives={side:item['final_archive'] for side,item in results.items()},previous_stage=g.get('previous_stage'),
            failed_prefix_history=(previous.get('failed_prefix_history',[]) if previous else [])+([failed] if failed else []),
            prior_physical_W_once=PRIOR_W,prior_physical_P_once=PRIOR_P,campaign_new_physical_W=cumulative_w,campaign_new_physical_P=cumulative_p,
            all_native_physical_W=PRIOR_W+cumulative_w,all_native_physical_P=PRIOR_P+cumulative_p,prior_counted_once=True,
            terminal_restart_gate=restart_gate,independent_terminal_restart_gate=independent_restart_gate,normal_final_restore_completed=normal,engineering_complete=normal and independent_restart_gate,
            TOTAL=results['science1']['TOTAL'],UA=results['science1']['UA'],campaign_credit=False,pins=pins,source_first=g['source_first'],window_start_utc=g['window_start_utc'],window_seconds=g['window_seconds']))
    except BaseException as exc:
        actual={}
        for side in ('science1','science2'):
            directory=root/side/'01-stage'; path=directory/'native.stdout'; events=held_rows(path) if path.exists() else []
            actual[side]=dict(completed_result=results.get(side),events=events,unknown_unreported_work=path.exists() and not c.rows(events,'destroyed'),
                saved_checkpoints=[held.pin(item) for item in directory.glob('*.local')] if directory.exists() else [])
        s.write(root/'failure.json',dict(status='STOP_PRESERVE_ALL_ACTUAL_PAID_PREFIXES_NO_RETRY',error=repr(exc),traceback=traceback.format_exc(),actual=actual,grant=held.pin(args.grant),success=False))
        raise


if __name__=='__main__': main()
