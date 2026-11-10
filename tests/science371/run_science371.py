#!/usr/bin/env python3
"""Root-only fixed query/restore plus matched CONTROL; one shared <=3600s window.

Native Larch3 selects, scores, composes and adopts. This host schedules calls,
checks accounting/persistence and invokes the pinned completed independent
original-mask and four-state verifiers. No acquisition/recovery route exists.
"""
import argparse
import collections
import hashlib
import importlib.machinery
import importlib.util
import json
import os
from pathlib import Path
import signal
import subprocess
import sys
import time

sys.dont_write_bytecode=True
HERE=Path(__file__).resolve().parent
E=Path('/home/ogi-agent/github/ogi-phylo-results/campaign339-larch371.3ff3uxnz')
INPUT=Path('/home/ogi-agent/github/ogi-phylo-results/campaign338-larch370.tg1ih2zo/science370-run1/science1/restore')
GATE_SHA='ac4575e521f5ee7d000b939919a6040d1cafdd074077d1fc5e80b560a9be6fea'
CLOSED369_SHA='41a2c0ce89a57f1d86e22321c03a5fc87c00049d18f32d3766c3571ad9095bff'
INPUT_SHA='4eb6be0b024618c2577b1a9c33e6b32c55218bd8a22067fcec3e5853ca400779'
PB_SHA='076524e88621a18692aa8ee9a31b913a89ae836d8d1a43b475c5128f4380b5db'
CAP=600000000000
W0,P0,RNG=537160245623,360740404053,5453499955178905265
ROLES=('controller','domain','observations','context','local_owner','scratch','primary','alternate')


def read(path):return json.loads(Path(path).read_text())
def write(path,value):
    with Path(path).open('x') as stream:json.dump(value,stream,indent=2);stream.write('\n')
def sha(path):
    digest=hashlib.sha256()
    with Path(path).open('rb') as stream:
        for chunk in iter(lambda:stream.read(1<<20),b''):digest.update(chunk)
    return digest.hexdigest()
def rows(path):return [json.loads(line) for line in Path(path).read_text().splitlines() if line.startswith('{')]


def helpers(path):
    assert sha(path)==CLOSED369_SHA
    loader=importlib.machinery.SourceFileLoader('closed_independent_science369',str(path))
    spec=importlib.util.spec_from_loader(loader.name,loader);closed=importlib.util.module_from_spec(spec)
    loader.exec_module(closed)  # definitions only: no old main, recovery or acquisition
    old,held=closed.closed_helpers()  # retained SHA pins for C368/C334/MAT/ref/scorer
    return closed,old,held


def committed(expected):
    repo=Path(subprocess.check_output(['git','-C',str(HERE),'rev-parse','--show-toplevel'],text=True).strip())
    assert subprocess.check_output(['git','-C',str(repo),'rev-parse','HEAD'],text=True).strip()==expected
    selected=[HERE/name for name in ('adapter371.cpp','run_science371.py','README.md','proposed-CMake.cmake','metadata-parser-fixture.json','helper-pins.json')]
    for path in selected:
        relative=path.relative_to(repo).as_posix()
        assert subprocess.check_output(['git','-C',str(repo),'cat-file','blob',expected+':'+relative])==path.read_bytes()
    return dict(commit=expected,files=[str(p) for p in selected])


def minima(previous,current):
    assert current['header'][3]==previous['header'][3]
    assert all(a<=b for a,b in zip(current['header'][13:31],previous['header'][13:31]))
    assert current['header'][44]<=previous['header'][44] and current['header'][45]<=previous['header'][45]


def same_state(closed,previous,current):
    for key in ('whole','identity','language','raw','value_header','metadata','query_cells'):
        assert previous[key]==current[key],('restored value changed',key)
    closed.literal_epoch(previous,current);minima(previous,current)
    assert current['header'][10]==previous['header'][10]
    assert current['header'][12]>=previous['header'][12]


def validate_compact(compact,call,budgets,class_count):
    """Public evidence subsets only; no private geometry or debit calculation."""
    assert all(isinstance(v,int) and 0<=v<(1<<64) for k,v in compact.items() if k!='phase')
    assert all(compact[k] in (0,1) for k in ('requested','plan_ready','responses_ready'))
    if compact['plan_ready']:assert compact['requested']
    if compact['responses_ready']:
        assert compact['plan_ready'] and compact['classes']==class_count
    work=sum(compact[k] for k in ('compile_work','prepare_work','selection_work','evaluation_work'))
    assert work<=call['search_work'] and work<=call['work']
    assert compact['encoding_work']<=compact['prepare_work']
    assert compact['application_work']<=compact['evaluation_work']
    assert compact['copy_bytes']<=call['copy_bytes']
    payload,capacity,charge=(compact[k] for k in ('cache_payload_bytes','cache_capacity_bytes','cache_charge_bytes'))
    assert capacity<=charge
    # Required payload may precede a refused allocation; it is not live capacity.
    if compact['responses_ready'] or capacity:assert payload<=capacity
    local=budgets['local_owner'];scratch=budgets['scratch']
    geometry=compact['geometry_capacity_bytes']
    assert charge<=local['limit'] and charge<=local['peak']
    assert geometry<=local['limit'] and geometry<=local['peak']
    if charge:assert geometry+charge<=local['peak']
    # These are separate preparation/evaluation phases, not simultaneous planes.
    scratch_peak=max(compact['preparation_scratch_peak_bytes'],compact['live_plane_capacity_bytes'])
    assert scratch_peak<=scratch['limit'] and scratch_peak<=scratch['peak']


def inventory(snapshot):
    ports=snapshot['language']['ports']
    return dict(revision=snapshot['value_header'][1],logical_entries=snapshot['header'][35],
        ports=len(ports),partitions=sum(len(p[3]) for p in ports),
        contexts=sum(len(side) for p in ports for geometry,sides in p[3] for side in sides),
        identity_sha256=hashlib.sha256(snapshot['identity']).hexdigest(),
        value_section_sha256=hashlib.sha256(snapshot['sections'][2]).hexdigest())


def bind_whole(snapshot,old,held):
    """Only structural metadata: reuse the completed PB tuple reader, never DP."""
    whole=old.pb_tree(held,snapshot['whole'])
    members={};by_members={};todo=[(whole,False)]
    while todo:
        node,closing=todo.pop()
        if node[0]=='leaf':
            bits=1<<node[1]
        elif closing:
            left,right=members[id(node[1])],members[id(node[2])]
            assert not left&right;bits=left|right
        else:
            assert node[0]=='binary'
            todo.extend(((node,True),(node[2],False),(node[1],False)));continue
        assert bits not in by_members
        members[id(node)]=bits;by_members[bits]=node
    assert members[id(whole)]==(1<<33039)-1
    ports=snapshot['language']['ports']
    references={old.member_bits(key[0]):key for key,parent,depth,parts in ports}
    assert len(references)==len(ports)
    assert old.member_bits(snapshot['metadata']['primary']) in by_members
    assert all(old.member_bits(key) in by_members for key in snapshot['metadata']['protected'])
    def project(root,skip=None):
        out={};todo=[(root,False)]
        while todo:
            node,closing=todo.pop();bits=members[id(node)]
            if bits in references and bits!=skip:out[id(node)]=('reference',references[bits])
            elif node[0]=='leaf':out[id(node)]=node
            elif closing:out[id(node)]=('binary',out[id(node[1])],out[id(node[2])])
            else:todo.extend(((node,True),(node[2],False),(node[1],False)))
        return out[id(root)]
    for key,parent,depth,parts in ports:
        root=by_members[old.member_bits(key[0])]
        assert root[0]=='binary' and parts
        geometry=tuple(old.bits_members(members[id(child)]) for child in root[1:])
        expected=tuple(project(child) for child in root[1:])
        assert parts[0][0]==geometry,'partition0 differs from actual current whole'
        assert all(parts[0][1][side][0]==expected[side] for side in range(2)), 'context0 differs from actual current whole'
    assert snapshot['language']['outside']==project(whole),'outside differs from actual current whole'
    return dict(status='ACTUAL_CURRENT_WHOLE_IDENTITY_AND_OUTSIDE_BOUND',
                ports=len(ports),leaves=33039,source='completed independent PB tuple reader',
                stored_internal_labels_used_as_objective=False)


def metadata(events,held,expected=(33039,29903,14966)):
    row=held.one(events,'patterns')
    leaves,sites,class_count=expected
    assert (row['leaves'],row['sites'],len(row['classes']),len(row['site_classes']))==(leaves,sites,class_count,sites)
    classes=row['classes'];counts=collections.Counter(row['site_classes'])
    assert set(counts)==set(range(class_count))
    result=dict(weights={},site_class={i+1:k for i,k in enumerate(row['site_classes'])})
    for key,(site,weight,reference) in enumerate(classes):
        assert 1<=site<=sites and 0<=reference<4 and counts[key]==weight>0
        assert result['site_class'][site]==key
        result['weights'][key]=dict(id=key,site=site,weight=weight,reference=reference)
    return result


def ledger(events,saved,work,held):
    w,p=saved['header'][10],saved['header'][12];queries=[]
    for row in events:
        phase=row['phase']
        if phase=='restore':
            assert row['extra_P']==row['work'] and row['restored'] and row['completed']
            p+=row['work']
        elif phase=='checkpoint':
            assert row['completed'] and row['published'] and not row['cancelled']
            assert row['source_fresh'] and row['reload_fresh']
            assert row['source_work']+row['reload_work']<=row['work']
            p+=row['work']
        elif phase=='query':
            assert not queries;queries.append(row)
            assert 0<row['work']<=work<=40000000000
            assert sum(row[k] for k in ('search_work','transfer_work','identity_work','rebase_work',
                'compile_work','inventory_work','verification_work','control_work'))==row['work']
            w+=row['work']
            assert row['attempted'] and row['finished'] and row['retained'] and not row['cancelled'] and not row['stale']
            assert row['published']==row['adopted']
        if phase in ('restore','checkpoint','state'):
            assert row['W']==w and row['P']==p
        if phase=='state':
            assert row['W_limit']==row['P_limit']==CAP and row['loci']==16 and row['RNG']==RNG
        if phase=='budget':assert 0<=row['current']<=row['peak']<=row['limit']
        if phase=='reservation':assert row['bytes']<=row['limit']==48<<30
        assert w<=CAP and p<=CAP
    held.destroyed(events)
    return dict(W=w,P=p,W_remaining=CAP-w,P_remaining=CAP-p,query_calls=len(queries)),queries


def query_call(closed,old,held,adapter,input_file,directory,work,remaining,saved):
    """Reviewed wait4 runner + separate bounded host-only restored-state checker."""
    started=time.monotonic();checker=os.fork()
    if checker==0:
        def interrupted(signum,frame):raise RuntimeError('native stopped before query admission')
        signal.signal(signal.SIGTERM,interrupted);status=1
        try:
            while not (directory/'restored.ready').exists():remaining();time.sleep(.1)
            restored=closed.archive(old,directory/'restored.local')
            same_state(closed,saved,restored)
            metadata(rows(directory/'native.stdout'),held)
            bind_whole(restored,old,held)
            assert restored['query_cells'][10:13]==(3,2,1)
            assert restored['query_cells'][14]==157749748486
            write(directory/'pre-query-gate.json',dict(status='NORMAL_V2_FULL_ORDERED_STATE_HISTORY_QUERY_PRESERVED',
                W=restored['header'][10],P=restored['header'][12],RNG=RNG,acquisition_loci=16,
                historical_failures=1,normal_restore_extra_P=0))
            remaining()
            (directory/'allow-query').touch(exist_ok=False);status=0
        except BaseException as exc:
            (directory/'refuse-query').touch(exist_ok=False)
            write(directory/'pre-query-refusal.json',dict(error=repr(exc),no_query_admission=True))
        finally:
            write(directory/'checker-exit.json',dict(status=status,seconds=time.monotonic()-started));os._exit(status)
    error=None;result=None
    try:
        result=held.run(directory,'native',[adapter,'query',input_file,directory,work],remaining())
        assert (directory/'allow-query').exists()
    except BaseException as exc:error=exc
    finally:
        if error is not None:
            try:os.kill(checker,signal.SIGTERM)
            except ProcessLookupError:pass
        _,status,usage=os.wait4(checker,0)
        write(directory/'checker.measurement.json',dict(exit_code=os.waitstatus_to_exitcode(status),
            wall_seconds=time.monotonic()-started,user_seconds=usage.ru_utime,system_seconds=usage.ru_stime,
            peak_rss_kib=usage.ru_maxrss,process_drained=True,scope='host-only restored-state gate'))
    if error is not None:raise error
    assert os.waitstatus_to_exitcode(status)==0
    return result


def failure(directory,input_file,error):
    complete=[];stdout=directory/'native.stdout'
    if stdout.exists():
        for line in stdout.read_text().splitlines():
            if line.startswith('{'):
                try:complete.append(json.loads(line))
                except json.JSONDecodeError:pass
    costs=[r for r in complete if r.get('phase') in ('state','restore','checkpoint','query')]
    write(directory/'failure.json',dict(status='STOP_NO_AUTOMATIC_RETRY_NO_HISTORY_RESET',error=repr(error),
        same_input=str(input_file),last_reported_costs=costs,
        unknown_unreported_prefix=not any(r.get('phase')=='destroyed' for r in complete),
        retained_checkpoint=('final.local' if (directory/'final.local').exists() else None),
        raw_logs_and_frozen_source_ELF_preserved=True,fresh_acquisition_credit=0))


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--root',type=Path,required=True);parser.add_argument('--adapter',type=Path,required=True)
    parser.add_argument('--grant',type=Path,required=True);parser.add_argument('--originals-commit',required=True)
    parser.add_argument('--closed369',type=Path,required=True)
    parser.add_argument('--compile-record',type=Path,required=True);parser.add_argument('--link-record',type=Path,required=True)
    args=parser.parse_args();started=time.monotonic();grant=read(args.grant);root=args.root.resolve()
    assert not sys.flags.optimize
    assert grant['authorized_by']=='Root' and grant['scope']=='ONE_QUERY_AND_FRESH_RESTORE_WITH_MATCHED_CONTROL'
    assert grant['root']==str(root) and grant['originals_commit']==args.originals_commit
    assert grant['native_builds_and_checkpoint_drained'] and grant['exclusive_native_reservation']
    assert 0<grant['window_seconds']<=3600 and 0<grant['work']<=40000000000
    assert args.adapter.is_absolute() and str(args.adapter)==grant['frozen_adapter_path']
    assert sha(args.adapter)==grant['adapter_sha256']
    assert sha(E/'all-four-source-first.json')==GATE_SHA
    assert sha(INPUT/'final.local')==INPUT_SHA and (INPUT/'final.local').stat().st_size==23527228
    assert sha(INPUT/'final.pb')==PB_SHA
    originals=committed(args.originals_commit)
    closed,old,held=helpers(args.closed369)
    saved=closed.archive(old,INPUT/'final.local');closed.query_record(saved)
    assert saved['version']==2 and saved['header'][7:13]==(59883,2,CAP,W0,CAP,P0)
    assert saved['header'][35]==577 and saved['value_header'][1]==46
    assert saved['query_cells'][10:13]==(3,2,1) and saved['query_cells'][14]==157749748486
    assert saved['query_cells'][3:10]==(1000000,64,64,64,100000,100000,64)
    assert grant['work']<=saved['query_cells'][2]
    assert saved['whole']==(INPUT/'final.pb').read_bytes()
    root.mkdir(parents=True,exist_ok=False)
    pins=[held.pin(p) for p in (args.grant,args.adapter,args.closed369,args.compile_record,args.link_record,E/'all-four-source-first.json')]
    held.write(root/'admission.json',dict(grant=grant,originals=originals,pins=pins,
        input_checkpoint=held.pin(INPUT/'final.local'),input_payload=held.pin(INPUT/'final.pb'),normal_extra_P=0))
    def remaining():
        seconds=grant['window_seconds']-(time.monotonic()-started)
        assert seconds>0,'shared scientific reservation exhausted; preserve prefix and stop'
        return seconds
    forward={};qualification=None;qualified_sha=None;qualification_binding=None;qualification_count=0
    for side in ('science1','science2'):
        previous=None;domain=None
        for mode in ('query','restore'):
            directory=root/side/mode;directory.mkdir(parents=True,exist_ok=False)
            source=INPUT/'final.local' if mode=='query' else previous/'final.local'
            before=saved if mode=='query' else closed.archive(old,source)
            try:
                if mode=='query':
                    events,measured=query_call(closed,old,held,args.adapter,source,directory,grant['work'],remaining,before)
                    domain=metadata(events,held)
                else:events,measured=held.run(directory,'native',[args.adapter,'restore',source,directory,grant['work']],remaining())
                actual,calls=ledger(events,before,grant['work'],held)
                current=closed.archive(old,directory/'final.local',directory/'final.pb');closed.query_record(current)
                assert (current['header'][10],current['header'][12])==(actual['W'],actual['P'])
                closed.literal_epoch(before,current);minima(before,current)
                assert current['metadata']==before['metadata']
                binding=bind_whole(current,old,held)
                q=current['query_cells'];assert q[10:13]==(4,3,1) and q[18]==16
                assert tuple(held.one([r for r in events if r.get('phase')=='summary' and r['label']=='final'],'summary')['cells'])==q[10:]
                if mode=='query':
                    assert len(calls)==1;call=calls[0];search=held.one(events,'search')
                    assert actual['W']==W0+call['work'] and q[14]==157749748486+call['work']
                    assert q[19]==W0 and q[20]==actual['W'] and q[21]==call['work']
                    assert q[16]==before['value_header'][1] and q[17]==current['value_header'][1]
                    assert q[35]==call['adopted']==bool(current['header'][7]<59883)
                    assert q[33]==search['completed'] and q[34]==search['optimal']
                    assert search['completed']==search['optimal'] and q[31] and not q[36]
                    assert q[13]==before['query_cells'][13]+q[35] and q[26]==search['upper_bound']
                    assert q[29]==call['outcome'] and q[30]==search['stop']
                    assert q[2:10]==(grant['work'],1000000,64,64,64,100000,100000,64)
                    old.ordered_survivors(before['language'],before['language'],current['language'],bool(call['adopted']))
                    if not call['adopted']:
                        assert current['whole']==before['whole'] and current['language']==before['language']
                        assert current['identity']==before['identity']
                    pruning=held.one(events,'pruning');last=held.one(events,'last_bound')
                    assert all(isinstance(v,int) and 0<=v<(1<<64) for k,v in pruning.items() if k!='phase')
                    assert all(pruning[k] in (0,1) for k in ('requested','baseline_ready','fallback','last_valid','last_exact','last_sufficient'))
                    if last['present']:assert last['bound_exact'] in (0,1)
                    compact=held.one(events,'compact')
                    at=events.index(call)
                    left=max(i for i,r in enumerate(events[:at]) if r['phase']=='reservation')
                    right=next(i for i in range(at+1,len(events)) if events[i]['phase']=='reservation')
                    previous_roles={r['role']:r for r in events[left-8:left]}
                    after_roles={r['role']:r for r in events[right-8:right]}
                    assert set(previous_roles)==set(after_roles)==set(ROLES)
                    validate_compact(compact,call,after_roles,len(domain['weights']))
                    secondary=held.one(events,'secondary')
                    assert secondary['current']==0 and secondary['limit']==min(after_roles[k]['limit'] for k in ('context','primary','alternate'))
                    assert sum(after_roles[k]['copy_bytes']-previous_roles[k]['copy_bytes'] for k in ROLES)+secondary['copy_bytes']==call['copy_bytes']
                    assert after_roles['scratch']['current']==after_roles['context']['current']==0
                    scores={r['label']:r for r in events if r['phase']=='score'}
                    assert scores['source']['completed'] and (scores['source']['TOTAL'],scores['source']['UA'])==(59883,2)
                    assert scores['source']['work']+scores['round']['work']+scores['final']['work']<=call['verification_work']
                    assert scores['winner']['work']<=call['transfer_work']
                    assert all(scores[k]['completed'] for k in ('source','round','final'))
                    assert all((scores[k]['TOTAL'],scores[k]['UA'])==current['header'][7:9] for k in ('round','final'))
                    if call['adopted']:
                        assert all(scores[k]['completed'] for k in scores)
                        assert all((scores[k]['TOTAL'],scores[k]['UA'])==current['header'][7:9] for k in ('winner','round','final'))
                else:
                    assert not calls;same_state(closed,before,current)
                    assert (directory/'final.pb').read_bytes()==(previous/'final.pb').read_bytes()
                cp=[r for r in events if r.get('phase')=='checkpoint'][-1]
                if side=='science1':forward[mode]=(events,directory)
                else:
                    expected_events,expected_dir=forward[mode];assert events==expected_events
                    for name in (('restored.local','final.local','final.pb') if mode=='query' else ('final.local','final.pb')):
                        assert held.same_bytes(directory/name,expected_dir/name),('literal matched bytes differ',mode,name)
                if side=='science1' and ((mode=='query' and call['adopted']) or mode=='restore'):
                    payload=directory/'final.pb';digest=sha(payload)
                    if qualification is None or digest!=qualified_sha:
                        remaining()
                        qualification=old.qualify(held,payload,directory,
                            'adopted-full-domain' if mode=='query' else 'final-full-domain',
                            current['header'][7:9],domain,remaining,cp)
                        qualified_sha=digest;qualification_count+=1
                        remaining()
                    qualification_binding=dict(final_payload=held.pin(payload),
                        qualified_payload=qualification['payload'],
                        byte_identical_same_window_alias=str(payload)!=qualification['payload']['path'],
                        fresh_verification_for_this_path=int(str(payload)==qualification['payload']['path']),
                        current_native_source_reload=cp)
                remaining()
                held.write(directory/'result.json',dict(status='CURRENT_NATIVE_BOUNDARY_CHECKED',measurement=measured,
                    ledger=actual,query_summary=q[10:],fresh_acquisition_credit=0,control_credit=0,
                    pruning=(held.one(events,'pruning') if mode=='query' else None),
                    compact=(held.one(events,'compact') if mode=='query' else None),
                    input_language=inventory(before),current_language=inventory(current),current_whole_binding=binding,
                    search=(held.one(events,'search') if mode=='query' else None),
                    last_bound=(held.one(events,'last_bound') if mode=='query' else None)))
                previous=directory
            except BaseException as exc:failure(directory,source,exc);raise
    assert all(held.pin(p['path'])==p for p in pins);remaining()
    final=closed.archive(old,root/'science1/restore/final.local');q=final['query_cells']
    remaining()
    held.write(root/'result.json',dict(status='ONE_CURRENT_QUERY_RESTORE_AND_LITERAL_CONTROL_QUALIFIED',
        TOTAL=final['header'][7],UA=final['header'][8],W=final['header'][10],P=final['header'][12],
        final_qualification=qualification,final_qualification_binding=qualification_binding,
        fresh_independent_payload_qualifications=qualification_count,control_qualification='literal byte-identical retained alias; zero fresh credit',
        initial_TOTAL=59883,input_order_TOTAL=59887,lexical_TOTAL=59918,resolution_delta=31,
        query_gain=59883-final['header'][7],target=59699,gap=max(0,final['header'][7]-59699),
        input_language_headroom_bound_from_public_steering=1,forced_gain=False,global_optimum_claim=False,
        input_language_search_completed=bool(q[33]),input_language_optimal=bool(q[34]),
        finite_language_closed=bool(q[33] and q[16]==final['value_header'][1]),
        finite_completion_input_revision=q[16],current_revision=final['value_header'][1],
        current_language=inventory(final),
        elapsed_seconds=time.monotonic()-started,shared_window_seconds=grant['window_seconds'],
        scientific_query_calls=1,control_query_calls=1,fresh_acquisition_credit=0,control_credit=0,campaign_credit=False))


if __name__=='__main__':main()
