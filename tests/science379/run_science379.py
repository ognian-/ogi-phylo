#!/usr/bin/env python3
"""Root-only static OLD-FIRST versus prepared FIRST-H and useful continuation.

No author execution. Every actual window, request, seed and budget comes from
Root. Import the closed transport definitions, never its stale support pins.
"""
import argparse
from datetime import datetime,timezone
import hashlib
import importlib.util
import json
from pathlib import Path
import sys
import traceback
sys.dont_write_bytecode=True
HERE=Path(__file__).resolve().parent
FILES=('adapter379.cpp','run_science379.py','check_science379.py','pins.json','README.md','parameters-template.json','client-schema.md','proposed-CMake.cmake')
PRIOR_W,PRIOR_P=2625225350329,1058398303393
OLD_DEADLINE='2026-11-13T04:01:48.388346+00:00'


def module(name,path):
    spec=importlib.util.spec_from_file_location(name,path); value=importlib.util.module_from_spec(spec); spec.loader.exec_module(value); return value


def support(args):
    p=json.loads((HERE/'pins.json').read_text()); item=p['closed374_host']
    assert hashlib.sha256(Path(item['path']).read_bytes()).hexdigest()==item['sha256']
    s=module('science379_closed374',item['path'])
    pins=[s.verify(p[key]) for key in p if isinstance(p[key],dict) and 'path' in p[key]]
    pins += [s.verify(item) for item in p['public_contracts']+p['closed_cpp_includes']]
    # Validate immutable old ORIGINAL bodies only. Do not follow old live
    # public-contract pins, call old support(), or recursively repin old results.
    for line in Path(p['closed_manifest']['path']).read_text().splitlines():
        digest,name=line.split('  ',1); assert s.sha(Path(p['closed_manifest']['path']).parent/name)==digest
    catalog=s.read(p['closed375_catalog']['path'])
    pins += [s.verify(catalog[key]) for key in ('science371_host','science372_host','science373_host','science374_host')]
    pins += [s.verify(item) for item in catalog['completed_originals']]
    base=s.definitions(catalog['science371_host'],'science379_closed371')
    closed375=s.definitions(p['closed375_checker'],'science379_closed375')
    closed377=s.definitions(p['closed377_checker'],'science379_closed377')
    closed,old,held=base.helpers(args.closed369); pins.append(held.pin(args.closed369))
    assert str(held.MAT)==p['original_MAT']['path'] and str(held.REF)==p['reference']['path']
    driver=module('science379_closed378_transport',p['closed_driver']['path'])
    c=module('science379_current_observer',HERE/'check_science379.py')
    driver.c=c  # An explicit observer dependency; native records stay literal.
    return s,p,pins,base,closed375,closed377,closed,old,held,driver,c


def ledger(events,source,step,g,s,c,backend):
    w,p=source['header'][10],source['header'][12]+step['restore_P_prefix']; sessions={}; queries=0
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
            assert sum(row[key] for key in s.PHASES)==row['work'] and 0<row['work']<=80000000000
            w+=row['work']; assert (row['W'],row['P'])==(w,p)
        elif phase=='continuation_operation': raise AssertionError('no trial regrant in Science379')
        elif phase=='prepared_operation':
            assert (row['before_W'],row['before_P'])==(w,p)
            prior=sessions.get(row['session'],0); assert prior<=row['work']<=step['operations'][row['session']]['work']
            w+=row['work']-prior; sessions[row['session']]=row['work']; assert (row['W'],row['P'])==(w,p)
        elif phase=='state':
            assert (row['W'],row['P'])==(w,p) and (row['W_limit'],row['P_limit'])==(source['header'][9],source['header'][11])
            assert row['ready'] and row['retained'] and row['RNG']==source['epoch'][7] and not any(row[key] for key in ('loci','moves','starts','adoptions'))
        elif phase in ('budget','destroyed_budget','budget_before_query','budget_after_query'):
            assert row['limit']==g['role_caps'][s.ROLES.index(row['role'])] and 0<=row['scratch']<=row['current']<=row['peak']<=row['limit'] and row['scratch_peak']<=row['peak']
            if phase=='destroyed_budget': assert not row['current']
        elif phase=='provider': assert not row['current']
        assert w<=source['header'][9] and p<=source['header'][11]
    done=c.one(events,'phase_complete'); destroyed=c.one(events,'destroyed'); retired=c.one(events,'retirement')
    assert done['protocol_version']==1 and done['campaign']==(378 if backend=='old_first' else 379) and done['usable']
    assert not destroyed['result'] and destroyed['providers_zero']
    assert not any(done[key] for key in ('presearch_checkpoint_calls','initializer_calls','acquisition_calls','refinement_calls','fork_calls','continuation_calls'))
    assert done['query_calls']==queries and done['prepared_sessions']==len(sessions) and done['checkpoint_calls']==len(c.rows(events,'checkpoint'))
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


def comparison(results,step):
    numerical=('seed_total','seed_ua','endpoint_total','endpoint_ua','nni_attempted','nni_completed','spr_attempted','spr_completed',
        'spr_improving_prefixes','candidates_scored','accepted_nni','accepted_spr','stop','finished','nni_plateau','spr_plateau','seed_evaluations',
        'generator_seed','generator_depth','generator_draws','generator_edits','generator_next_rng','constructions','duplicate_starts')
    checks={backend:{row['operation']:row['result'] for row in results[backend]['science1']['checked']['checks'] if row['kind']=='prepared'} for backend in ('old_first','first_h')}
    out=[]
    for index,request in enumerate(step['operations']):
        if request['kind']!='prepared' or index not in checks['old_first'] or index not in checks['first_h']: continue
        a,b=checks['old_first'][index],checks['first_h'][index]
        same_scope=a['input_scope']==b['input_scope'] and a['last']['input_revision']==b['last']['input_revision']
        complete=same_scope and all(row['finished'] and row['seed_evaluations']==1 and row['stop'] in (1,2,3,4,5) and not row['duplicate_starts'] for row in a['starts']+b['starts'])
        differences=[dict(start=i,fields={key:[x[key],y[key]] for key in numerical if x[key]!=y[key]}) for i,(x,y) in enumerate(zip(a['starts'],b['starts']))]
        if complete: assert all(not item['fields'] for item in differences),('completed public OLD-FIRST/FIRST-H mismatch',differences)
        keys={}
        for backend,result in (('old_first',a),('first_h',b)):
            bank=result['actual_terminal_bank']; keys[backend]={row['descriptor']['declaration']:row['canonical_identity'] for row in bank['terminals']} if bank else {}
        common=sorted(keys['old_first'].keys()&keys['first_h'].keys())
        key_differences=[i for i in common if keys['old_first'][i]!=keys['first_h'][i]]
        if complete: assert not key_differences,('completed retained endpoint key mismatch',key_differences)
        out.append(dict(operation=index,same_input_authority=same_scope,complete_resource_free_public_agreement=complete,differences=differences,
            actual_common_terminal_declarations=common,terminal_key_differences=key_differences,cut_by_cut_trace_available=False,
            old_actual_session_W=a['last']['work'],first_h_actual_session_W=b['last']['work'],
            old_stops=[row['stop'] for row in a['starts']],first_h_stops=[row['stop'] for row in b['starts']],
            H_diagnostics=b['spr_diagnostics'],legacy_H_diagnostics=a['spr_diagnostics'],
            interpretation='Completed public outcomes and available full keys only; partial equal-budget frontiers and costs may differ without an equivalence or plateau claim.'))
    return out


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    for name in ('root','new-adapter','legacy-adapter','grant','closed369','compile-record','link-record'): parser.add_argument('--'+name,type=Path,required=True)
    args=parser.parse_args(); assert not sys.flags.optimize
    s,p,pins,base,closed375,closed377,closed,old,held,driver,c=support(args)
    g=s.read(args.grant); assert g['authorized_by']=='Root' and g['scope']=='SCIENCE379_PAIRED_FIRST_H'
    assert g['root']==str(args.root.resolve()) and g['exclusive_native_reservation'] and g['native_builds_and_checkpoint_drained']
    assert all(g['source_first'][key]==p['source_first'][key] for key in ('path','sha256'))
    pins.append(s.verify(g['source_first']))
    assert g['window_authorized_by']=='Root' and g['original_parent_deadline_utc']==OLD_DEADLINE
    assert g['window_decision'] in ('carry_previous_deadline','explicit_new_window') and type(g['window_seconds']) is int and 0<g['window_seconds']<=43200
    start=datetime.fromisoformat(g['window_start_utc']).timestamp(); deadline=start+g['window_seconds']
    if g['window_decision']=='carry_previous_deadline': assert deadline==datetime.fromisoformat(OLD_DEADLINE).timestamp()
    def remaining():
        now=datetime.now(timezone.utc).timestamp(); assert start<=now<deadline,'Root declared Science379 window exhausted'; return deadline-now
    pins += [held.pin(args.grant),s.verify(g['original_manifest']),s.verify(g['adapters']['first_h']),s.verify(g['compile_record']),s.verify(g['link_record'])]
    assert Path(g['original_manifest']['path'])==HERE/'SOURCE-MANIFEST.sha256'
    entries=[line.split('  ',1) for line in Path(g['original_manifest']['path']).read_text().splitlines()]; assert len(entries)==len(FILES) and {name for _,name in entries}==set(FILES)
    for digest,name in entries: assert s.sha(HERE/name)==digest; pins.append(held.pin(HERE/name))
    assert str(args.new_adapter)==g['adapters']['first_h']['path'] and str(args.legacy_adapter)==p['legacy_adapter']['path']
    assert g['adapters']['old_first']==p['legacy_adapter'] and str(args.compile_record)==g['compile_record']['path'] and str(args.link_record)==g['link_record']['path']
    assert len(g['role_caps'])==8 and all(type(cap) is int and cap>0 for cap in g['role_caps'])
    assert sum(g['role_caps'])+g['request']['selection_cap']+(10<<30)<=48<<30
    assert g['phase'] in ('paired_comparison','continuation','normal_restore')
    backends=g['backends']; assert backends and len(set(backends))==len(backends) and set(backends)<={'old_first','first_h'}
    if g['phase']=='paired_comparison': assert set(backends)=={'old_first','first_h'}
    prior=s.read(p['previous_result']['path']); assert prior['normal_final_restore_completed'] and prior['engineering_complete'] and prior['independent_terminal_restart_gate']
    assert (prior['all_native_physical_W'],prior['all_native_physical_P'])==(PRIOR_W,PRIOR_P)
    assert all(item['sha256']==p['parent_archive']['sha256'] for item in prior['final_archives'].values())
    previous=None
    if g.get('previous_stage'):
        pins.append(s.verify(g['previous_stage'])); previous=s.read(g['previous_stage']['path'])
        assert previous['status']=='SCIENCE379_PHASE_QUALIFIED_LITERAL_CONTROLS' and previous['source_first']==g['source_first']
        assert (previous['window_start_utc'],previous['window_seconds'],previous['window_decision'])==(g['window_start_utc'],g['window_seconds'],g['window_decision'])
        # These are this campaign's fresh current pins, not the C346 live pins.
        pins += [s.verify(item) for item in previous['pins']]
        parents={backend:previous['final_archives'][backend] for backend in backends}
    else: parents={backend:{side:p['parent_archive'] for side in ('science1','science2')} for backend in backends}
    assert g['parents']==parents
    if g['phase']=='paired_comparison': assert len({item['sha256'] for arms in parents.values() for item in arms.values()})==1
    remaining(); root=args.root.resolve(); root.mkdir(parents=True,exist_ok=False); results={}; current_directories=[]
    s.write(root/'admission.json',dict(grant=g,pins=pins,prior_physical_W_once=PRIOR_W,prior_physical_P_once=PRIOR_P,no_initializer=True,no_trial_grant=True,no_WP_refill=True,old_window_not_implicit_authority=True))
    try:
        for backend in backends:
            results[backend]={}; c.configure(backend,g['role_caps'][s.ROLES.index('scratch')])
            for side in ('science1','science2'):
                pins.append(s.verify(parents[backend][side])); source=c.archive(parents[backend][side]['path'],old,closed377,closed375,g)
                assert (source['header'][9],source['header'][11],source['epoch'][24],source['epoch'][7])==(1950000000000,1950000000000,50689280,377037001)
                if previous is None: assert (source['header'][10],source['header'][12],source['joint_trials'])==(1616333500489,806895969138,13947825)
                step=driver.normalize(g['request'],source); assert not step['restore_P_prefix'] and not any(op['kind']=='grant' for op in step['operations'])
                assert (g['phase']=='normal_restore')==(step['mode']=='normal_restore')
                for op in step['operations']:
                    if op['kind']=='prepared': assert op['spr_policy']==1
                    if op['kind']=='query': assert op['work']<=80000000000 and op['prefixes']<=512
                if g['phase']=='paired_comparison': assert step['operations'] and step['operations'][0]['kind']=='prepared'
                if any(op['kind']=='query' for op in step['operations']):
                    assert len(step['operations'])==1 and step['operations'][0]['kind']=='query','Root chooses query after the actual publication has qualified'
                    assert source['query_cells'][17]!=source['value_header'][1],'do not repeat the unchanged closed query as search'
                directory=root/('first_h__' if backend=='first_h' else 'old_first')/side/'01-stage'; directory.mkdir(parents=True,exist_ok=False); current_directories.append(directory); s.write(directory/'request.json',step)
                if side=='science2':
                    assert len(str(directory).encode())==len(results[backend]['science1']['directory'].encode())
                    assert len(parents[backend][side]['path'].encode())==len(parents[backend]['science1']['path'].encode())
                runtime=dict(g,purpose='science379',matched_controls=[],_source_path=parents[backend][side]['path'])
                args.adapter=args.legacy_adapter if backend=='old_first' else args.new_adapter
                events,measurement,checked=driver.measured(args,runtime,s,base,closed375,closed377,closed,old,held,source,step,directory,remaining)
                paid=ledger(events,source,step,g,s,c,backend)
                final=c.archive(checked['final_archive']['path'],old,closed377,closed375,g,directory/'final.pb')
                assert (paid['W'],paid['P'])==(final['header'][10],final['header'][12])
                names=['request.json','request.tokens','native.stdout','native.stderr','final.pb']
                for snap in checked['snapshots']: names += [Path(snap['archive']['path']).name,Path(snap['payload']['path']).name]
                artifacts={name:held.pin(directory/name) for name in sorted(set(names))}
                if side=='science2':
                    assert artifacts.keys()==results[backend]['science1']['artifacts'].keys()
                    for name in artifacts: assert held.same_bytes(artifacts[name]['path'],results[backend]['science1']['artifacts'][name]['path']),('literal CONTROL mismatch',backend,name)
                results[backend][side]=dict(directory=str(directory),measurement=measurement,checked=checked,paid=paid,artifacts=artifacts,
                    final_archive=checked['final_archive'],TOTAL=final['header'][7],UA=final['header'][8],owned_finish=True,
                    current_query_verified=bool(final['query_cells'][31] and final['query_cells'][17]==final['value_header'][1]),
                    current_language_revision=final['value_header'][1],query_result_revision=final['query_cells'][17],query_ordinal=final['query_cells'][15])
        if g['phase']=='paired_comparison':
            a,b=results['old_first']['science1']['artifacts'],results['first_h']['science1']['artifacts']
            assert len(results['old_first']['science1']['directory'].encode())==len(results['first_h']['science1']['directory'].encode())
            for name in ('request.json','request.tokens'): assert held.same_bytes(a[name]['path'],b[name]['path'])
        compared=comparison(results,step) if g['phase']=='paired_comparison' else []
        for item in pins: s.verify(item)
        remaining(); new_w=sum(item['paid']['new_W'] for arms in results.values() for item in arms.values()); new_p=sum(item['paid']['new_P'] for arms in results.values() for item in arms.values())
        cumulative_w=(previous['campaign_new_physical_W'] if previous else 0)+new_w; cumulative_p=(previous['campaign_new_physical_P'] if previous else 0)+new_p
        normal=g['phase']=='normal_restore' and 'first_h' in backends and previous is not None
        comparisons=(previous.get('comparison_history',[]) if previous else [])+compared
        publications=(previous.get('publication_history',[]) if previous else [])+[
            dict(backend=backend,side=side,operation=row['operation'],result=row['result'])
            for backend,arms in results.items() for side,item in arms.items() for row in item['checked']['checks']
            if backend=='first_h' and row['kind']=='prepared' and row['result']['last']['published']]
        queries=(previous.get('query_history',[]) if previous else [])+[
            dict(backend=backend,side=side,operation=row['operation'],result=row['result'])
            for backend,arms in results.items() for side,item in arms.items() for row in item['checked']['checks'] if backend=='first_h' and row['kind']=='query']
        observed_H=any(row['result']['spr_diagnostics']['closing']['spr_batch_outside_capacity_bytes']>0 for row in publications)
        current_queries=bool('first_h' in results and all(item['current_query_verified'] for item in results['first_h'].values()))
        s.write(root/'result.json',dict(status='SCIENCE379_PHASE_QUALIFIED_LITERAL_CONTROLS',phase=g['phase'],results=results,comparisons=compared,
            final_archives={backend:{side:item['final_archive'] for side,item in arms.items()} for backend,arms in results.items()},previous_stage=g.get('previous_stage'),
            prior_physical_W_once=PRIOR_W,prior_physical_P_once=PRIOR_P,campaign_new_physical_W=cumulative_w,campaign_new_physical_P=cumulative_p,
            all_native_physical_W=PRIOR_W+cumulative_w,all_native_physical_P=PRIOR_P+cumulative_p,prior_counted_once=True,
            normal_final_restore_completed=normal,engineering_complete=bool(normal and comparisons and publications and queries and observed_H and current_queries),
            comparison_history=comparisons,publication_history=publications,query_history=queries,actual_H_response_capacity_observed=observed_H,
            final_current_queries_verified=current_queries,
            campaign_credit=False,pins=pins,source_first=g['source_first'],window_start_utc=g['window_start_utc'],window_seconds=g['window_seconds'],window_decision=g['window_decision']))
    except BaseException as exc:
        actual={str(directory):dict(events=driver.held_rows(directory/'native.stdout') if (directory/'native.stdout').exists() else [],
            checkpoints=[held.pin(item) for item in directory.glob('*.local')]) for directory in current_directories}
        s.write(root/'failure.json',dict(status='STOP_PRESERVE_ALL_ACTUAL_PAID_PREFIXES_NO_RETRY',success=False,error=repr(exc),traceback=traceback.format_exc(),actual=actual,grant=held.pin(args.grant),no_reset_refill_replay=True))
        raise


if __name__=='__main__': main()
