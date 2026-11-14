#!/usr/bin/env python3
"""INERT Root-only Science383 public scaffold transport and qualifier host.

The author neither grants nor runs this file. It never decodes private local
archive offsets. Root alone supplies every actual domain/seed/work/cap/window,
executes the pinned native client and both independent scientific qualifiers.
"""
import argparse
import ctypes
from datetime import datetime,timezone
import hashlib
import importlib.util
import json
import os
import resource
from pathlib import Path
import signal
import sys
import time
import traceback
sys.dont_write_bytecode=True
HERE=Path(__file__).resolve().parent
PRIOR_FLOOR_W,PRIOR_FLOOR_P=5339571754601,1607850329070
U64=(1<<64)-1
EXPECTED=('W_limit','P_limit','W_spent','P_spent','TOTAL','UA','RNG','J','profile','revision','query_ordinal','closed_words')
WS=('main_cap','aggregate','workers','controller','seed','working','score','merge','output','max_nodes','max_edges','search_nodes','search_leaves','node_work','active_sites','tile_sites')
PERSIST=('cp_work','cp_bytes','cp_record','export_work','export_bytes','export_record')
SCAFFOLD=('pilot_work','discovery_work','discovery_bytes','minimum_envelope_members','target_atoms','max_atoms','max_neighborhoods','max_candidates','retain','new_seed','max_loci','new_J_cap')
QUERY=('work','prefixes','sources','options','derivations','witnesses')
CORE_FILES=('adapter383.cpp','transport383.hpp','run_science383.py','check_science383.py','pins.json','request-schema.json')

def read(p):return json.loads(Path(p).read_text())
def write(p,value):
    with Path(p).open('x') as f:json.dump(value,f,indent=2);f.write('\n')
def sha(p):
    digest=hashlib.sha256()
    with Path(p).open('rb') as stream:
        for part in iter(lambda:stream.read(1<<20),b''):digest.update(part)
    return digest.hexdigest()
def pin(p):return dict(path=str(Path(p).resolve()),sha256=sha(p),bytes=Path(p).stat().st_size)
def verify(item):
    actual=pin(item['path']);assert actual['sha256']==item['sha256'],item['path']
    if 'bytes' in item:assert actual['bytes']==item['bytes']
    return actual
def module(name,path):
    spec=importlib.util.spec_from_file_location(name,path);value=importlib.util.module_from_spec(spec);spec.loader.exec_module(value);return value
def integer(value,lo=0,hi=U64):assert type(value) is int and lo<=value<=hi;return value
def events(path):
    if not Path(path).exists():return []
    return [json.loads(line) for line in Path(path).read_text().splitlines() if line.startswith('{')]
def manifest():
    pairs=[line.split('  ',1) for line in (HERE/'SOURCE-MANIFEST.sha256').read_text().splitlines()]
    names=[name for _,name in pairs]
    assert len(names)==len(set(names)) and set(CORE_FILES)<=set(names)
    assert all(Path(name).name==name and name not in ('','.','..','SOURCE-MANIFEST.sha256') for name in names)
    for digest,name in pairs:assert sha(HERE/name)==digest
    return [pin(HERE/name) for name in names]

def normalize(g,c):
    mode=integer(g['request']['mode'],0,2)
    assert g['phase']==('scaffold','query','normal_restore')[mode]
    assert type(g['expected_query_current']) is bool
    for key in EXPECTED:integer(g['expected_saved'][key])
    x=g['expected_saved'];assert x['profile']==4
    assert 0<x['W_limit']<=2000000000000 and 0<x['P_limit']<=2000000000000
    assert x['W_spent']<=x['W_limit'] and x['P_spent']<x['P_limit'] and x['UA']<=x['TOTAL']
    for key in WS:integer(g['workspace'][key],1)
    ws=g['workspace'];assert 1<=ws['workers']<=4 and ws['aggregate']<=48<<30
    assert ws['max_nodes']>=66077 and ws['max_edges']>=66076 and ws['active_sites']>=14966 and ws['tile_sites']<=64
    for key in PERSIST:integer(g['persistence'][key],1)
    p=g['persistence'];assert p['cp_work']<=600000000000 and p['export_work']<=600000000000
    assert p['cp_record']<=p['cp_bytes']<=1<<30 and p['export_record']<=p['export_bytes']<=1<<30
    for key in SCAFFOLD:integer(g['scaffold'][key])
    for key in QUERY:integer(g['query'][key])
    c.exact_key(g['intent']['old_members'],1167,1167)
    assert g['intent']['required_nodes']==[], 'real protections require a separately reviewed explicit coordinate strategy'
    if mode==0:
        s=g['scaffold']
        assert x['profile']==4 and g['previous_stage'] is None
        assert all(g['query'][key]==0 for key in QUERY)
        assert g['new_domain_authorized_by']=='Root' and g['new_domain_decision']=='explicit_scaffold_profile4'
        assert g['carry_spent_binding']=='actual_source_after_preservation'
        integer(s['pilot_work'],1,min(600000000000,x['W_limit']-x['W_spent']))
        integer(s['discovery_work'],1,s['pilot_work']);integer(s['discovery_bytes'],1)
        integer(s['minimum_envelope_members'],len(g['intent']['old_members'])+1,33038)
        integer(s['target_atoms'],2,33038);integer(s['max_atoms'],s['target_atoms'])
        integer(s['max_neighborhoods'],1,64);integer(s['max_candidates'],1,1000000);integer(s['retain'],1,8)
        integer(s['max_loci'],1,16);integer(s['new_J_cap'],1)
        assert g['intent']['target_atoms']==s['target_atoms'] and g['intent']['max_atoms']==s['max_atoms']
        assert s['max_candidates']<=s['new_J_cap']
    elif mode==1:
        assert x['profile']==4 and g['previous_stage'] is not None
        assert all(g['scaffold'][key]==0 for key in SCAFFOLD)
        q=g['query']
        for key,high in (('work',600000000000),('prefixes',100000),('sources',64),('options',64),('derivations',100000),('witnesses',64)):integer(q[key],1,high)
        assert g['expected_query_current'] is False, 'no repeated DFS of unchanged current closed language'
    else:
        assert x['profile']==4 and g['previous_stage'] is not None
        assert all(g['scaffold'][key]==0 for key in SCAFFOLD) and all(g['query'][key]==0 for key in QUERY)
        assert g['expected_query_current'] is True
    return g['request']

def tokens(g,source,r,path):
    # source is public expected metadata, never a private archive decoder.
    assert source==g['expected_saved']
    cells=[383,r['mode']]+[source[key] for key in EXPECTED]+[g['workspace'][key] for key in WS]
    cells += [g['persistence'][key] for key in PERSIST]+[g['scaffold'][key] for key in SCAFFOLD]+[g['query'][key] for key in QUERY]
    key=g['intent']['old_members'];cells += [len(key),*key]
    with path.open('x') as stream:stream.write('\n'.join(map(str,cells))+'\n')

# Linux host-control only. No scientific scheduling, retry or run allowance.
STOP_SIGNALS=(signal.SIGTERM,signal.SIGHUP,signal.SIGINT)
_first_signal=None
_terminating=False
_subreaper_armed=False

class HostSignal(BaseException):
    def __init__(self,signum):self.signum=signum;super().__init__('host received signal '+str(signum))

def stop_signal(signum,frame):
    global _first_signal
    if _first_signal is not None:return
    _first_signal=signum
    if _terminating:return
    raise HostSignal(signum)

def arm_host_control():
    global _subreaper_armed
    for signum in STOP_SIGNALS:signal.signal(signum,stop_signal)
    assert sys.platform=='linux', 'bounded separate-session descendant reaping requires Linux subreaper/proc support'
    libc=ctypes.CDLL(None,use_errno=True)
    # PR_SET_CHILD_SUBREAPER: orphaned grandchildren become reapable here.
    if libc.prctl(36,1,0,0,0)!=0:raise OSError(ctypes.get_errno(),'PR_SET_CHILD_SUBREAPER')
    assert Path('/proc/self/task').is_dir()
    _subreaper_armed=True

def child_pids(pid):
    result=set()
    try:tasks=list((Path('/proc')/str(pid)/'task').iterdir())
    except FileNotFoundError:return result
    for task in tasks:
        try:result.update(map(int,(task/'children').read_text().split()))
        except FileNotFoundError:pass
    result.discard(os.getpid());return result

def descendants():
    result=set();todo=list(child_pids(os.getpid()))
    while todo:
        pid=todo.pop()
        if pid in result:continue
        result.add(pid);todo.extend(child_pids(pid)-result)
    return result

def drain_descendants():
    """Bounded TERM then KILL; re-scan all sessions and reap adopted orphans.

    Called only after work admission has stopped and synchronous helpers have
    unwound. Never reap a child out from under a running scientific helper.
    """
    global _terminating
    _terminating=True
    if not _subreaper_armed:
        remaining=sorted(descendants())
        return dict(subreaper=False,observed=remaining,reaped=[],remaining=remaining,all_descendants_reaped=not remaining,scope='arming failed before any child admission')
    began=time.monotonic();reaped=[];observed=set();sent=[];errors=[];stable=0
    host_group=os.getpgrp()
    while time.monotonic()-began<8:
        elapsed=time.monotonic()-began;sig=signal.SIGTERM if elapsed<2 else signal.SIGKILL
        current=descendants();observed.update(current)
        for pid in sorted(current):
            try:
                group=os.getpgid(pid)
                if group!=host_group:os.killpg(group,sig)
                else:os.kill(pid,sig)
                key=(pid,int(sig))
                if key not in sent:sent.append(key)
            except ProcessLookupError:pass
            except OSError as exc:errors.append(dict(pid=pid,error=repr(exc)))
        while True:
            try:pid,status,usage=os.wait4(-1,os.WNOHANG)
            except ChildProcessError:break
            if pid==0:break
            reaped.append(dict(pid=pid,status=os.waitstatus_to_exitcode(status),user_seconds=usage.ru_utime,system_seconds=usage.ru_stime,maxrss_kib=usage.ru_maxrss))
        if not descendants():
            stable+=1
            if stable>=2:break
        else:stable=0
        time.sleep(.05)
    remaining=sorted(descendants())
    return dict(subreaper=True,seconds=time.monotonic()-began,term_grace_seconds=2,total_bound_seconds=8,
        observed=sorted(observed),signals=sent,reaped=reaped,remaining=remaining,all_descendants_reaped=not remaining,errors=errors)

def failure_events(path):
    if not Path(path).exists():return []
    result=[]
    for number,line in enumerate(Path(path).read_text(errors='replace').splitlines(),1):
        if not line.startswith('{'):continue
        try:result.append(json.loads(line))
        except json.JSONDecodeError:result.append(dict(phase='unparsed_native_stdout',line=number,text=line))
    return result

def preserve_host_stop(root,exc,cleanup):
    # Called after final process drain. Existing raw/result/failure files are
    # retained; this exclusive receipt does not rewrite their interpretation.
    root=Path(root).resolve();root.mkdir(parents=True,exist_ok=True)
    files=[]
    for item in root.iterdir():
        if item.is_file():files.append(pin(item))
        elif item.is_dir():files.extend(pin(x) for x in item.iterdir() if x.is_file())
    value=dict(status='HOST_STOP_PRESERVE_ALL_ACTUAL',signal=_first_signal,error=repr(exc),cleanup=cleanup,artifacts=files,
        result_preserved=(root/'result.json').exists(),failure_preserved=(root/'failure.json').exists(),no_retry_reset_refill=True)
    target=root/('host-stop-%d.json'%os.getpid());write(target,value)
    return target

def native_call(g,source,r,source_pin,directory,adapter,c,base,old,held,closed377,remaining):
    directory.mkdir(parents=True,exist_ok=False);tokens(g,source,r,directory/'request.tokens');write(directory/'request.json',r)
    write(directory/'input-state.json',dict(source=source_pin,W=source['W_spent'],P=source['P_spent'],mode=r['mode'],fresh=None,expected_saved=source))
    out=directory/'native.stdout';err=directory/'native.stderr';began=time.monotonic()
    input_identity,input_observation=c.whole_identity(g['parent_payload']['path'],old,held)
    write(directory/'input-whole-identity.json',dict(payload=g['parent_payload'],identity=input_observation))
    old_mask=signal.pthread_sigmask(signal.SIG_BLOCK,STOP_SIGNALS)
    try:child=os.fork()
    except BaseException:
        signal.pthread_sigmask(signal.SIG_SETMASK,old_mask);raise
    if child==0:
        try:
            for signum in STOP_SIGNALS:signal.signal(signum,signal.SIG_DFL)
            os.setsid();signal.pthread_sigmask(signal.SIG_SETMASK,old_mask)
            a=os.open(out,os.O_WRONLY|os.O_CREAT|os.O_EXCL,0o600);b=os.open(err,os.O_WRONLY|os.O_CREAT|os.O_EXCL,0o600)
            os.dup2(a,1);os.dup2(b,2);os.close(a);os.close(b)
            os.execv(str(adapter),[str(adapter),source_pin['path'],str(directory),str(directory/'request.tokens')])
        except BaseException:traceback.print_exc()
        os._exit(127)
    signal.pthread_sigmask(signal.SIG_SETMASK,old_mask)
    completed=False;seen=set();snapshots=[];restored_gate=False;domain=None;status=None;usage=None
    try:
        while True:
            remaining()
            for ready in sorted(directory.glob('*.ready')):
                label=ready.name[:-6]
                if label in seen:continue
                ev=events(out);domain=base.metadata(ev,held)
                if label=='restored':
                    native=c.one(ev,'restore');actual=public_snapshot(ev,'restored',c)
                    assert native['completed'] and native['restored'] and native['reload_fresh'] and not native['cancelled']
                    assert native['extra_P']==native['work'] and 0<native['reload_work']<=native['work']<=g['persistence']['cp_work']
                    assert (native['reload_TOTAL'],native['reload_UA'])==(source['TOTAL'],source['UA'])
                    expected=dict(source,P_spent=source['P_spent']+native['work'])
                    assert actual['expected']==expected and actual['query_current']==g['expected_query_current']
                    assert actual['logical']['trials']['joint_ceiling']==g['expected_trial_ceiling']
                    if g.get('_parent_public') is not None:
                        assert_parent_logical(actual,g['_parent_public'])
                    if g.get('_initial_input_members') is not None:
                        assert any(row[1]==0 and row[2]==tuple(g['_initial_input_members']) for row in actual['logical']['plan'])
                    restored_gate=True;write(directory/'restored-check.json',dict(status='ACTUAL_PUBLIC_NATIVE_RESTORE',native=native,actual=actual))
                elif label=='failed-attempt':
                    before=public_snapshot(ev,'old_before',c);after=public_snapshot(ev,'old_after_failed_attempt',c)
                    assert before==after
                    write(directory/'failed-attempt-observed.json',dict(status='OLD_OWNER_PRESERVED_FRESH_ATTEMPT_PAID',before=before,after=after))
                else:
                    listed=[x for x in c.rows(ev,'snapshot') if x['label']==label];assert len(listed)==1
                    item=listed[0];assert item['okay']
                    cp=directory/item['file'];pb=directory/item['pbfile']
                    assert cp.parent==pb.parent==directory and cp.suffix=='.local' and pb.suffix=='.pb' and cp.exists() and pb.exists()
                    state=public_snapshot(ev,label.replace('-','_'),c)
                    checkpoints=c.rows(ev,'checkpoint');assert len(checkpoints)==len(snapshots)+1
                    native=checkpoints[-1]
                    named=[x for x in c.rows(ev,'persistence_label') if x['operation']=='checkpoint' and x['label']==label];assert len(named)==1
                    assert (named[0]['work'],named[0]['W'],named[0]['P'])==(native['work'],native['W'],native['P'])
                    c.native_checkpoint(native,dict(TOTAL=state['expected']['TOTAL'],UA=state['expected']['UA'],W=state['expected']['W_spent'],P=state['expected']['P_spent']))
                    exported=[x for x in c.rows(ev,'pb_export') if x['label']==label];assert len(exported)==1
                    verify_export(exported[0],state,g['persistence'])
                    # Both actual external methods execute before later semantic
                    # observer predicates. Their paid/raw receipts survive HOLD.
                    qualification=old.qualify(held,pb,directory,label,(state['expected']['TOTAL'],state['expected']['UA']),domain,remaining,native)
                    write(directory/(label+'-qualification.json'),qualification)
                    actual_identity,identity_observation=c.whole_identity(pb,old,held)
                    write(directory/(label+'-whole-identity.json'),dict(payload=pin(pb),identity=identity_observation))
                    if label=='old-preserved':
                        assert r['mode']==0
                        assert_same_logical(public_snapshot(ev,'restored',c),state)
                        assert actual_identity==input_identity
                    elif label.startswith('gain-'):
                        earlier=snapshots[-1]['public']['expected']['TOTAL'] if snapshots else source['TOTAL']
                        assert state['expected']['TOTAL']<earlier
                    snapshots.append(dict(label=label,archive=pin(cp),payload=pin(pb),public=state,checkpoint=native,export=exported[0],qualification=qualification))
                remaining();(directory/('allow-'+label)).touch(exist_ok=False);seen.add(label)
            waited,wait_status,ru=os.wait4(child,os.WNOHANG)
            if waited:
                completed=True;status=os.waitstatus_to_exitcode(wait_status);usage=ru;break
            time.sleep(.1)
        measurement=dict(status=status,seconds=time.monotonic()-began,user_seconds=usage.ru_utime,system_seconds=usage.ru_stime,maxrss_kib=usage.ru_maxrss,pid=child,process_drained=True)
        write(directory/'native-measurement.json',measurement)
        ev=events(out)
        assert status==0,'native failure; actual raw, returned paid prefixes and archives remain preserved'
        assert restored_gate and snapshots and snapshots[-1]['label']=='final'
        final=snapshots[-1]['public'];paid=paid_accounting(ev,source,final,snapshots,r,c);detail=None
        if r['mode']==0:
            cover=c.verify_cover(ev,dict(g['intent'],target_atoms=g['scaffold']['target_atoms'],max_atoms=g['scaffold']['max_atoms'],minimum_envelope_members=g['scaffold']['minimum_envelope_members']))
            detail=c.scaffold_diagnostics(ev,dict(g['scaffold'],work=g['scaffold']['pilot_work']),source['TOTAL'],source['UA'],dict(TOTAL=final['expected']['TOTAL'],UA=final['expected']['UA']))
            current_input=c.exact_key(g['_initial_input_members'],2210,2210)
            envelope_set=set(cover['envelope_members']);current_set=set(current_input)
            cover['newly_searched_members_relative_to_anchor1167']=cover['newly_searched_members']
            cover['current_input_domain_members']=current_input
            cover['newly_searched_members']=tuple(sorted(envelope_set-current_set))
            cover['newly_eligible_members_vs_current_input']=cover['newly_searched_members']
            cover['newly_searched_members_scope']='actual envelope minus restored current2210 input domain; anchor-relative members retained separately'
            cover['admitted_members_vs_current_input']=cover['newly_searched_members']
            cover['dropped_members_vs_current_input']=tuple(sorted(current_set-envelope_set))
            cover['current_input_domain_changed']=envelope_set!=current_set
            cover['current_input_domain_enlarged']=current_set<envelope_set
            cover['global_whole_choice_novelty']='UNKNOWN'
            cover['global_whole_choice_novelty_observed']=False
            cover['membership_change_is_not_whole_choice_novelty']=True
            detail['cover']=cover
            assert detail['native']['numeric_atoms']==cover['actual_atoms']==g['scaffold']['target_atoms']
            require_new_domain(ev,g,source,final,snapshots,detail,c)
            if not detail['native']['adopted']:
                assert c.whole_identity(snapshots[-1]['payload']['path'],old,held)[0]==input_identity
                detail['nonadopted_actual_whole_structure_preserved']=True
        elif r['mode']==1:
            call=c.one(ev,'query')
            search=c.one(ev,'search')
            assert call['attempted'] and call['retained'] and not call['cancelled'] and not call['stale'] and call['error'] in (0,4)
            assert sum(call[key] for key in ('search_work','transfer_work','identity_work','rebase_work','compile_work','inventory_work','verification_work','control_work'))==call['work']
            assert final['expected']['W_spent']-source['W_spent']==call['work']
            if call['adopted']:assert final['expected']['TOTAL']<source['TOTAL']
            else:assert c.whole_identity(snapshots[-1]['payload']['path'],old,held)[0]==input_identity
            detail=dict(query=call,materialization_identity_observed=bool(call['transfer_work']>0 and call['identity_work']>0),
                refresh_observed=bool(call['rebase_work']>0 and call['compile_work']>0),
                query_search=search,materialized_verified_witness_observed=bool((search['emissions_completed']+search['seed_emissions_completed'])>0 and
                    (search['whole_scores_completed']+search['seed_scores_completed'])>0 and search['witness_verified']),
                query_scope='expanded-domain current qualification only; no new global whole-choice exploration credit',
                global_whole_choice_novelty='UNKNOWN',global_whole_choice_novelty_observed=False,
                refresh_repartition_returned={key:call[key] for key in ('rebase_work','compile_work','retired_ports','retired_contexts')},separate_fresh_qualifiers=True)
            if call['adopted']:assert detail['refresh_observed']
        else:
            assert_same_logical(public_snapshot(ev,'restored',c),final)
            assert c.whole_identity(snapshots[-1]['payload']['path'],old,held)[0]==input_identity
            assert final['expected']['W_spent']==source['W_spent']
        destroyed=c.one(ev,'destroyed');retirement=c.one(ev,'retirement')
        assert destroyed['result']==0 and destroyed['providers_zero'] and retirement['owner_reset'] and retirement['owned_usable']
        assert (retirement['owned_leaves'],retirement['owned_sites'],retirement['owned_classes'])==(33039,29903,14966)
        assert c.one(ev,'phase_complete')['boundary_gate_complete']
        return dict(directory=str(directory),measurement=measurement,snapshots=snapshots,final_archive=snapshots[-1]['archive'],final_payload=snapshots[-1]['payload'],
            public=final,paid=paid,TOTAL=final['expected']['TOTAL'],UA=final['expected']['UA'],details=detail,
            current_query_verified=final['query_current'],providers_zero=True,boundary_gate_complete=True)
    finally:
        if not completed:
            cleanup=drain_descendants();write(directory/'descendant-cleanup.json',cleanup)
            measured=[x for x in cleanup['reaped'] if x['pid']==child]
            record=measured[-1] if measured else dict(pid=child,status=None,user_seconds=None,system_seconds=None,maxrss_kib=None)
            if not (directory/'native-measurement.json').exists():write(directory/'native-measurement.json',dict(record,seconds=time.monotonic()-began,process_drained=cleanup['all_descendants_reaped'],stopped_after_host_refusal=True,returned_native_counters_only=True))
            if not cleanup['all_descendants_reaped']:raise RuntimeError('bounded cleanup has unreaped descendants; see actual preservation receipt')

def failed_paid(directory,ev):
    basis=read(directory/'input-state.json');accounting=native_accounting_return(directory,ev,basis)
    counters=[x for x in ev if isinstance(x,dict) and type(x.get('W')) is int and type(x.get('P')) is int]
    restore=[x['extra_P'] for x in ev if x.get('phase')=='restore' and type(x.get('extra_P')) is int]
    extra=max(restore) if restore else None
    discovery=[x['work'] for x in ev if x.get('phase')=='discovery' and type(x.get('work')) is int]
    discovery_floor=max(discovery) if discovery else 0
    workspace=[x['workspace_work'] for x in ev if x.get('phase')=='scaffold' and type(x.get('workspace_work')) is int]
    workspace_floor=max(workspace) if workspace else 0
    query_floor=sum(x['work'] for x in ev if x.get('phase')=='query' and type(x.get('work')) is int)
    W=max([basis['W'],basis['W']+discovery_floor+workspace_floor+query_floor]+[x['W'] for x in counters])-basis['W']
    owner_P=max([basis['P'],basis['P']+(extra if extra is not None else 0)]+[x['P'] for x in counters])-basis['P']
    exports=[x['work'] for x in ev if x.get('phase')=='pb_export' and type(x.get('work')) is int]
    return dict(W=W,P=owner_P+sum(exports),owner_P=owner_P,external_P=sum(exports),restore_extra_P=extra,
        discovery_returned_W_floor=discovery_floor,workspace_returned_W_floor=workspace_floor,query_returned_W_floor=query_floor,installed_owner_counters_inferred=False,
        interrupted_unreturned_costs_unknown=not accounting['known_complete'],returned_accounting=accounting,
        unknown_suffix_magnitude=None,scope='returned owner maxima/restore/discovery floors plus actual returned external exports charged once; missing suffix UNKNOWN, never estimated/free/reset/refilled/retried')

def native_accounting_return(directory,ev,basis):
    """H1: actual complete return, never signal presence, decides known cost."""
    measurement=None;measurement_error=None;cleanup=None;cleanup_error=None
    for name in ('native-measurement.json','descendant-cleanup.json'):
        path=directory/name
        if not path.exists():continue
        try:value=read(path)
        except (OSError,ValueError) as exc:
            if name=='native-measurement.json':measurement_error=repr(exc)
            else:cleanup_error=repr(exc)
        else:
            if name=='native-measurement.json':measurement=value
            else:cleanup=value
    ordinary=bool(isinstance(measurement,dict) and type(measurement.get('status')) is int and measurement['status']==0 and measurement.get('process_drained') is True and
        not measurement.get('stopped_after_host_refusal') and not measurement.get('returned_native_counters_only'))
    parsed=[x for x in ev if isinstance(x,dict)];malformed=len(parsed)!=len(ev) or any(x.get('phase')=='unparsed_native_stdout' for x in parsed)
    destroyed=[x for x in parsed if x.get('phase')=='destroyed'];phase=[x for x in parsed if x.get('phase')=='phase_complete']
    snapshots=[x for x in parsed if x.get('phase')=='snapshot'];final=[x for x in snapshots if x.get('label')=='final']
    checkpoints=[x for x in parsed if x.get('phase')=='checkpoint'];restores=[x for x in parsed if x.get('phase')=='restore']
    exports=[x for x in parsed if x.get('phase')=='pb_export']
    counters=[x for x in parsed if 'W' in x and 'P' in x]
    numeric=bool(counters and all(type(x[k]) is int and x[k]>=0 for x in counters for k in ('W','P')))
    terminal=bool(len(destroyed)==1 and parsed and parsed[-1] is destroyed[0] and destroyed[0].get('result')==0 and destroyed[0].get('providers_zero') and
        len(phase)==1 and phase[0].get('campaign')==383 and phase[0].get('boundary_gate_complete') and len(final)==1 and final[0].get('okay'))
    cp=checkpoints[-1] if checkpoints else {}
    cp_returned=bool(cp.get('completed') and cp.get('published') and not cp.get('cancelled') and cp.get('source_fresh') and cp.get('reload_fresh'))
    maximal=bool(numeric and cp.get('W')==max(x['W'] for x in counters) and cp.get('P')==max(x['P'] for x in counters))
    restore_returned=bool(len(restores)==1 and restores[0].get('completed') and restores[0].get('restored') and not restores[0].get('cancelled') and
        type(restores[0].get('extra_P')) is int and restores[0]['extra_P']>=0 and restores[0]['extra_P']==restores[0].get('work'))
    floor=bool(restore_returned and numeric and cp.get('P',-1)>=basis['P']+restores[0]['extra_P'])
    export_returned=bool(snapshots and len(exports)==len(snapshots) and len({x.get('label') for x in exports})==len(exports) and
        {x.get('label') for x in exports}=={x.get('label') for x in snapshots} and
        all(x.get('completed') and x.get('published') and x.get('source_fresh') and x.get('reload_fresh') and type(x.get('work')) is int and x['work']>0 for x in exports))
    cleaned=(directory/'descendant-cleanup.json').exists()
    known=bool(ordinary and not cleaned and not malformed and terminal and cp_returned and maximal and restore_returned and floor and export_returned)
    return dict(known_complete=known,ordinary_native0_drained=ordinary,cleanup_observed=cleaned,native_stdout_malformed=malformed,
        returned_terminal_boundary=terminal,returned_checkpoint=cp_returned,terminal_W_P_match_returned_maxima=maximal,returned_restore_floor_covered=floor,
        external_exports_fully_returned=export_returned,measurement=measurement,measurement_read_error=measurement_error,cleanup=cleanup,cleanup_read_error=cleanup_error,
        unknown_suffix_magnitude=None,scope='complete returned owner and external-export accounting or UNKNOWN suffix; reaping never means unreturned work was zero')

def labeled(events,phase,label,c):
    found=[x for x in c.rows(events,phase) if x.get('label',x.get('origin'))==label]
    assert len(found)==1,(phase,label,len(found))
    return found[0]

def public_snapshot(events,label,c):
    state=labeled(events,'state',label,c);policy=labeled(events,'policy',label,c)
    trials=labeled(events,'trials',label,c);query=labeled(events,'summary',label,c);language=labeled(events,'language',label,c)
    cells=query['cells'];assert len(cells)==27 and all(type(x) is int and 0<=x<=U64 for x in cells)
    names=('acquisition_trials','refinement_candidates','refinement_seed_evaluations','joint_trials','joint_ceiling')
    assert all(type(trials[k]) is int and 0<=trials[k]<=U64 for k in names)
    assert trials['joint_trials']==sum(trials[k] for k in names[:3])
    assert state['ready'] and state['retained']
    if all(k in state for k in ('leaves','sites','classes')):assert (state['leaves'],state['sites'],state['classes'])==(33039,29903,14966)
    assert language['active_words_available']
    plan=[x for x in c.rows(events,'actual_plan') if x['label']==label]
    assert len(plan)==state['ports'] and len({x['part'] for x in plan})==len(plan)
    plan_keys=[]
    port_metrics=[]
    port_revision_observations=[]
    for row in plan:
        key=c.exact_key(row['members'],2,33038);assert row['leaves']==len(key) and row['role'] in (0,1)
        plan_keys.append((row['part'],row['role'],key,row['contexts'],row['partitions']))
        assert row['parent']==U64 or row['parent'] in {item['part'] for item in plan}
        assert row['depth']>=1 and (row['parent']!=U64 or row['depth']==1)
        assert row['active_words_available'] in (0,1) and row['active_words']>=0
        if not row['active_words_available']:assert row['active_words']==0
        port_metrics.append(tuple(row[key] for key in ('part','parent','depth','active_words','active_words_available')))
        port_revision_observations.append(tuple(integer(row[key]) for key in ('part','family_revision','compiled_revision')))
    if len(plan)==1 and plan[0]['role']==0:
        assert plan[0]['parent']==U64 and plan[0]['depth']==1
        assert (plan[0]['active_words'],plan[0]['active_words_available'])==(language['active_words'],language['active_words_available'])
    history={}
    for phase in ('refinement_summary','refinement_last','prepared_summary','prepared_last','terminal_bank','continuation'):
        row=labeled(events,phase,label,c)
        excluded=('phase','label','origin','session','op','operation_index')+ (('W','P') if phase=='continuation' else ())
        history[phase]={key:value for key,value in row.items() if key not in excluded}
    terminals=[x for x in c.rows(events,'terminal_descriptor') if x.get('origin')==label]
    assert len(terminals)==history['terminal_bank']['terminal_count']
    history['terminal_descriptors']=[{key:value for key,value in row.items() if key not in ('phase','label','origin','session','op')} for row in terminals]
    x=dict(W_limit=state['W_limit'],P_limit=state['P_limit'],W_spent=state['W'],P_spent=state['P'],TOTAL=state['TOTAL'],UA=state['UA'],
        RNG=state['next_rng'],J=trials['joint_trials'],profile=policy['experiment'],revision=state['revision'],query_ordinal=cells[5],closed_words=language['active_words'])
    assert all(type(value) is int and 0<=value<=U64 for value in x.values())
    assert x['UA']<=x['TOTAL'] and x['W_spent']<=x['W_limit'] and x['P_spent']<=x['P_limit']
    logical=dict(TOTAL=x['TOTAL'],UA=x['UA'],RNG=x['RNG'],J=x['J'],profile=x['profile'],revision=x['revision'],query=tuple(cells),
        closed_words=x['closed_words'],trials={k:trials[k] for k in names},plan=tuple(plan_keys),port_metrics=tuple(port_metrics),histories=history,
        acquisition={key:state[key] for key in ('loci','moves','starts','adoptions')},
        language_counts={key:language[key] for key in ('active_words','active_words_available','mandatory_ports','optional_ports')},
        policy={k:v for k,v in policy.items() if k not in ('phase','label','origin')})
    return dict(expected=x,logical=logical,query_current=bool(cells[21] and cells[7]==x['revision'] and not cells[26]),
        port_revision_observations=tuple(port_revision_observations),port_revision_scope='actual public getter values; no cross-process revision-number equality inferred')

def assert_same_logical(before,after):
    assert before['logical']==after['logical'] and before['query_current']==after['query_current']

def assert_parent_logical(actual,parent):
    # CLOSED382 predates only the additive public port diagnostics below.
    # Every older logical/history/PLAN/currentness predicate remains exact.
    observed=actual['logical'];expected=parent['logical']
    if 'port_metrics' not in expected:
        assert set(observed)==set(expected)|{'port_metrics'}
        observed={key:value for key,value in observed.items() if key!='port_metrics'}
    assert json.dumps(observed,sort_keys=True)==json.dumps(expected,sort_keys=True)
    assert actual['query_current']==parent['query_current']

def verify_export(row,state,persistence):
    assert row['completed'] and row['published'] and row['source_fresh'] and row['reload_fresh']
    assert 0<row['source_work'] and 0<row['reload_work'] and row['source_work']+row['reload_work']<=row['work']<=persistence['export_work']
    assert (row['source_TOTAL'],row['source_UA'])==(row['reload_TOTAL'],row['reload_UA'])==(state['expected']['TOTAL'],state['expected']['UA'])
    if all(k in row for k in ('leaves','sites','classes')):assert (row['leaves'],row['sites'],row['classes'])==(33039,29903,14966)

def paid_accounting(events,source,final,snapshots,request,c):
    owner=final['expected'];restore=c.one(events,'restore');cp=c.rows(events,'checkpoint');exports=c.rows(events,'pb_export')
    assert owner['W_limit']==source['W_limit'] and owner['P_limit']==source['P_limit']
    assert len(cp)==len(exports)==len(snapshots)
    assert owner['W_spent']>=source['W_spent'] and owner['P_spent']-source['P_spent']==restore['extra_P']+sum(x['work'] for x in cp)
    external=sum(x['work'] for x in exports)
    return dict(new_W=owner['W_spent']-source['W_spent'],new_P=owner['P_spent']-source['P_spent']+external,
        owner_P=owner['P_spent']-source['P_spent'],external_P=external,restore_P=restore['extra_P'],checkpoint_P=sum(x['work'] for x in cp),
        scope='actual marginal carried-owner W/P plus separately returned public PB export work as external physical P; no CP/byte-parser cost inference or diagnostic double debit')

def require_new_domain(events,g,source,final,snapshots,detail,c):
    assert any(x['label']=='old-preserved' for x in snapshots)
    old=next(x['public']['expected'] for x in snapshots if x['label']=='old-preserved')
    discovery=c.one(events,'discovery');assert 0<=discovery['work']<=g['scaffold']['discovery_work']
    assert discovery['work']<=g['scaffold']['pilot_work']
    fresh=labeled(events,'state','after_scaffold',c)
    assert fresh['W']==source['W_spent']+discovery['work']+detail['native']['work']
    assert fresh['P']==old['P_spent'] and fresh['W_limit']==source['W_limit'] and fresh['P_limit']==source['P_limit']
    assert final['expected']['profile']==4 and final['expected']['RNG']==g['scaffold']['new_seed']
    assert final['logical']['trials']['joint_ceiling']==g['scaffold']['new_J_cap']
    assert final['expected']['J']==detail['native']['numeric_candidates']
    assert any(row[1]==0 and row[2]==tuple(detail['cover']['envelope_members']) for row in final['logical']['plan'])
    assert not any(row[1]==0 and row[2]==tuple(g['intent']['old_members']) for row in final['logical']['plan'])
    history=final['logical']['histories']
    for phase in ('refinement_summary','prepared_summary'):
        assert history[phase]['attempts']==0 and history[phase]['work']==0 and history[phase]['candidates_scored']==0 and history[phase]['seed_evaluations']==0
    assert history['refinement_last']['ordinal']==history['prepared_last']['ordinal']==0
    assert history['terminal_bank']['terminal_count']==0 and not history['terminal_descriptors'] and not history['continuation']['present']
    assert final['logical']['query'][:6]==(0,0,0,0,0,0) and not final['query_current']
    assert detail['native']['work']+discovery['work']<=g['scaffold']['pilot_work']
    handoff=c.one(events,'handoff');assert handoff['okay'] and handoff['experiment_from_fold'] and handoff['experiment_replaced_owner']
    assert handoff['experiment_source_backings'] and handoff['experiment_source_providers']
    assert not any(handoff[k] for k in ('experiment_persistence_work','experiment_input_opened','experiment_loaded','experiment_finalized','cancelled'))
    assert c.one(events,'replacement')['old_handle_invalid']
    detail['old_history_and_CP_retained_separately']=True
    detail['new_J_is_actual_scaffold_candidates_not_inherited_old_J']=True
def inherited_accounting(g,p):
    """One Root receipt binds complete returns, paid failure floors and UNKNOWN."""
    receipt_pin=verify(g['historical_accounting']);receipt=read(receipt_pin['path'])
    assert receipt['status']=='ROOT_PUBLIC_HISTORICAL_ACCOUNTING_FLOORS_WITH_FIVE_UNKNOWN_SUFFIXES'
    assert receipt['qualified_CLOSED382_predecessor']==g['qualified_predecessor']
    ledger_pin=verify(receipt['financial_receipt_pin_BODY_OFF_AUTHOR']) # hash only; no financial source traversal/body import
    assert receipt['inherited_physical_floors']==p['inherited_physical_floors']==dict(W=PRIOR_FLOOR_W,P=PRIOR_FLOOR_P)
    assert receipt['unknown_suffixes_present'] is True and type(receipt['unknown_suffix_count']) is int and receipt['unknown_suffix_count']==5
    assert receipt['unknown_suffix_magnitude'] is None and receipt['prefixes_counted_once'] is True and receipt['exact_global_totals_available'] is False
    assert receipt['C350_failed_prefix_count']==5 and receipt['inherited_before_C350_includes_OLD_historical_P922_once'] is True
    assert receipt['same_paid_scaffold6_reclassified_once_through_complete_workflow'] is True and receipt['no_native_replay_for_observer_repair'] is True
    for kind in ('inherited_before_C350','complete_C350_host_workflow_subtotals','returned_C350_failure_prefix_subtotals'):
        assert set(receipt[kind])=={'W','P'}
        for value in receipt[kind].values():integer(value)
    assert all(sum(receipt[kind][key] for kind in ('inherited_before_C350','complete_C350_host_workflow_subtotals','returned_C350_failure_prefix_subtotals'))==receipt['inherited_physical_floors'][key] for key in ('W','P'))
    return dict(receipt=receipt_pin,qualified_predecessor=g['qualified_predecessor'],financial_receipt_pin=ledger_pin,
        inherited_base_physical=receipt['inherited_before_C350'],complete_predecessor_campaign=receipt['complete_C350_host_workflow_subtotals'],
        returned_failure_prefix_subtotals=receipt['returned_C350_failure_prefix_subtotals'],
        inherited_physical_floors=receipt['inherited_physical_floors'],unknown_suffixes_present=True,unknown_suffix_count=5,
        unknown_suffix_magnitude=None,failure_prefixes_counted_once=True,physical_totals_exact=False)

def phase_result(g,r,results,previous,host_peak_rss):
    new_W=sum(x['paid']['new_W'] for x in results);new_P=sum(x['paid']['new_P'] for x in results)
    campaign_W=(previous['campaign_new_physical_W'] if previous else 0)+new_W
    campaign_P=(previous['campaign_new_physical_P'] if previous else 0)+new_P
    history=(previous['workflow_history'] if previous else [])+[dict(phase=g['phase'],request=r,results=results)]
    scaffold=any(x['phase']=='scaffold' and any(y['details']['actual_full14966_scalable_scaffold_search'] and y['details']['cover']['exact_current_cover'] for y in x['results']) for x in history)
    larger=any(x['phase']=='scaffold' and any(y['details']['larger_cover_exercised'] for y in x['results']) for x in history)
    enlarged=any(x['phase']=='scaffold' and any(y['details']['cover']['current_input_domain_enlarged'] for y in x['results']) for x in history)
    retained=any(x['phase']=='scaffold' and any(y['details']['actual_useful_retained_alternatives']>=2 for y in x['results']) for x in history)
    coherent=any(x['phase']=='query' and any(y['details']['query']['attempted'] and y['details']['materialized_verified_witness_observed'] and y['current_query_verified'] for y in x['results']) for x in history)
    normal=g['phase']=='normal_restore' and len(results)==2
    historical=g['_inherited_accounting']
    complete=dict(W=campaign_W,P=campaign_P)
    floors=dict(W=PRIOR_FLOOR_W+campaign_W,P=PRIOR_FLOOR_P+campaign_P)
    return dict(status='SCIENCE383_PHASE_QUALIFIED',campaign=383,original_revision=1,phase=g['phase'],request=r,results=results,
        final_archive=results[-1]['final_archive'],final_payload=results[-1]['final_payload'],public=results[-1]['public'],
        TOTAL=results[-1]['TOTAL'],UA=results[-1]['UA'],target_TOTAL=59699,target_met=results[-1]['TOTAL']<=59699,remaining_gap=max(0,results[-1]['TOTAL']-59699),
        historical_accounting=g['historical_accounting'],qualified_predecessor=g['qualified_predecessor'],inherited_accounting=historical,
        inherited_physical_floors=historical['inherited_physical_floors'],campaign_new_physical_W=campaign_W,campaign_new_physical_P=campaign_P,
        campaign_new_costs_scope='fully returned qualified native phases only; separate failed prefixes are not silently added or omitted',
        inherited_base_physical=historical['inherited_base_physical'],complete_predecessor_campaign=historical['complete_predecessor_campaign'],
        complete_current_campaign=complete,returned_failure_prefix_subtotals=historical['returned_failure_prefix_subtotals'],
        all_native_physical_W_floor=floors['W'],all_native_physical_P_floor=floors['P'],all_native_physical_totals_exact=False,
        unknown_suffixes_present=True,inherited_unknown_suffix_count=5,unknown_suffix_magnitude=None,new_unreturned_costs_unknown=False,
        source_first=g['source_first'],parent_handoff=g['parent_handoff'],parent_workflow=g['parent_workflow'],
        current_input_domain_metadata=g['current_input_domain_metadata'],scaffold_anchor_metadata=g['scaffold_anchor_metadata'],
        host_process_peak_rss_kib=host_peak_rss,window_start_utc=g['window_start_utc'],window_seconds=g['window_seconds'],workflow_history=history,
        normal_final_restore_completed=normal,actual_full14966_crossing_scaffold_search=scaffold,larger_cover_exercised=larger,actual_distinct_retained_language=retained,
        actual_current_input_domain_enlarged=enlarged,coherent_current_query_observed=coherent,engineering_complete=bool(normal and scaffold and larger and enlarged and retained and coherent and results[-1]['current_query_verified'] and all(y['boundary_gate_complete'] for x in history for y in x['results'])),
        global_whole_choice_novelty='UNKNOWN',global_whole_choice_novelty_observed=False,query_credit_scope='expanded-domain current qualification only; no inferred new global whole-choice exploration',
        campaign_credit=False,claim='Caller-bounded declared frozen-atom scaffold NNI only; no unrestricted SPR/global plateau, forced gain/growth/timing or target-score claim. Historical physical numbers remain floors including five UNKNOWN suffixes once, never exact totals.')

def run(a):
    assert not sys.flags.optimize
    original=manifest();p=read(HERE/'pins.json');c=module('science383_public_checker',HERE/'check_science383.py')
    verified=[verify(x) for x in p['public_reads']+p['closed_text_dependencies']+p['closed_transport_dependencies']+[p['closed382_original_manifest'],p['parent_handoff'],p['historical_accounting'],p['current_input_domain_metadata'],p['scaffold_anchor_metadata']]]
    g=read(a.grant);assert g['authorized_by']=='Root' and g['scope']=='SCIENCE383_CONTRACTED_SCAFFOLD'
    assert g['phase'] in ('scaffold','query','normal_restore') and g['root']==str(a.root.resolve())
    assert g['exclusive_science_reservation'] and g['native_builds_drained'] and 1<=g['global_native_jobs_max']<=4
    assert g['window_authorized_by']=='Root' and g['window_decision']=='explicit_new_window'
    start=datetime.fromisoformat(g['window_start_utc']).timestamp();seconds=integer(g['window_seconds'],1,43200);deadline=start+seconds
    def remaining():
        now=datetime.now(timezone.utc).timestamp();assert start<=now<deadline,'explicit Root window is not currently open';return deadline-now
    assert g['source_first']==p['source_first'];verified.append(verify(g['source_first'])) # hash only; gate body stays opaque
    assert g['original_manifest']['path']==str(HERE/'SOURCE-MANIFEST.sha256');verified.append(verify(g['original_manifest']))
    assert str(a.adapter.resolve())==g['adapter']['path'];verified.append(verify(g['adapter']))
    verified += [verify(g[key]) for key in ('compile_record','link_record','qualified_predecessor','parent_workflow','parent','parent_payload','parent_handoff','current_input_domain_metadata','scaffold_anchor_metadata')]
    for key in ('parent_handoff','historical_accounting','current_input_domain_metadata','scaffold_anchor_metadata'):assert g[key]==p[key]
    handoff=read(g['parent_handoff']['path']);current_metadata=read(g['current_input_domain_metadata']['path']);anchor_metadata=read(g['scaffold_anchor_metadata']['path'])
    assert handoff['status']=='ROOT_ROUTED_PUBLIC_SCIENCE383_PARENT_METADATA_NO_GRANT' and handoff['no_search_budget_seed_domain_or_window_granted'] is True
    assert g['qualified_predecessor']==handoff['qualified_predecessor'] and g['parent_workflow']==handoff['parent_full_workflow_pin_BODY_OFF_AUTHOR']
    verified.append(verify(handoff['parent_whole_qualification'])) # existing pinned whole qualification is opaque; new outputs still run both actual methods
    assert g['current_input_domain_metadata']==handoff['current_input_domain_metadata'] and g['scaffold_anchor_metadata']==handoff['scaffold_anchor_metadata']
    assert g['historical_accounting']==handoff['historical_accounting']
    assert g['intent']['old_members']==anchor_metadata['primary_members'] and len(g['intent']['old_members'])==1167
    assert len(current_metadata['primary_members'])==handoff['current_domain_members']==2210
    current_key=c.exact_key(current_metadata['primary_members'],2210,2210)
    assert set(g['intent']['old_members'])<set(current_key)
    assert current_metadata['genuine_protected_members']==anchor_metadata['genuine_protected_members']==[]
    historical=inherited_accounting(g,p);g=dict(g,_inherited_accounting=historical)
    predecessor=read(g['parent_workflow']['path']) # only Root runtime opens this exact pinned CLOSED workflow; its pointers are not followed
    assert predecessor['status']=='SCIENCE382_PHASE_QUALIFIED' and predecessor['campaign']==382 and predecessor['original_revision']==1
    assert historical['complete_predecessor_campaign']==dict(W=predecessor['campaign_new_physical_W'],P=predecessor['campaign_new_physical_P'])
    previous=None
    if g['previous_stage'] is None:
        assert g['phase']=='scaffold'
        assert g['parent']==predecessor['final_archive'] and g['parent_payload']==predecessor['final_payload']
        assert g['parent']==handoff['parent_checkpoint'] and g['parent_payload']==handoff['parent_payload']
        assert g['expected_saved']=={key:handoff['saved_owner'][key] for key in EXPECTED}
        assert g['expected_query_current']==handoff['saved_owner']['query_current'] and g['expected_trial_ceiling']==handoff['saved_owner']['J_cap']
        assert g['expected_saved']==predecessor['public']['expected'] and g['expected_query_current']==predecessor['public']['query_current']
        assert g['expected_trial_ceiling']==predecessor['public']['logical']['trials']['joint_ceiling']
    else:
        verified.append(verify(g['previous_stage']));previous=read(g['previous_stage']['path'])
        assert previous['status']=='SCIENCE383_PHASE_QUALIFIED' and previous['campaign']==383 and previous['original_revision']==1
        assert previous['source_first']==g['source_first'] and previous['historical_accounting']==g['historical_accounting']
        assert previous['qualified_predecessor']==g['qualified_predecessor'] and previous['inherited_accounting']==historical
        assert all(previous[key]==g[key] for key in ('parent_handoff','parent_workflow','current_input_domain_metadata','scaffold_anchor_metadata'))
        assert previous['all_native_physical_totals_exact'] is False and previous['unknown_suffixes_present'] is True
        assert previous['all_native_physical_W_floor']==PRIOR_FLOOR_W+previous['campaign_new_physical_W'] and previous['all_native_physical_P_floor']==PRIOR_FLOOR_P+previous['campaign_new_physical_P']
        assert previous['inherited_base_physical']==historical['inherited_base_physical'] and previous['complete_predecessor_campaign']==historical['complete_predecessor_campaign']
        assert previous['complete_current_campaign']==dict(W=previous['campaign_new_physical_W'],P=previous['campaign_new_physical_P'])
        assert previous['returned_failure_prefix_subtotals']==historical['returned_failure_prefix_subtotals']
        assert g['parent']==previous['final_archive'] and g['parent_payload']==previous['final_payload'] and g['expected_saved']==previous['public']['expected']
        assert g['expected_trial_ceiling']==previous['public']['logical']['trials']['joint_ceiling']
        assert g['expected_query_current']==previous['public']['query_current'] and g['phase']!='scaffold', 'no automatic refork/refill/retry of a new scaffold domain'
        if g['phase']=='query':assert previous['actual_current_input_domain_enlarged'], 'query is only expanded-domain current qualification, never replay credit for the old closed language'
    r=normalize(g,c);integer(g['expected_trial_ceiling'],1)
    assert sha(a.closed369)==p['closed369_sha256']
    base=module('science383_closed371',p['base371']['path']);closed,old,held=base.helpers(a.closed369)
    assert str(held.MAT)==p['original_MAT']['path'] and str(held.REF)==p['reference']['path']
    root=a.root.resolve();remaining();root.mkdir(parents=True,exist_ok=False)
    write(root/'admission.json',dict(grant=pin(a.grant),original=original,pins=verified,inherited_accounting=historical,no_runtime_defaults=True,
        private_archive_offsets_used=False,actual_public_trial_accounting_required=True))
    results=[];parent=g['parent'];source=g['expected_saved'];current_g=dict(g,_parent_public=previous['public'] if previous else predecessor['public'],
        _initial_input_members=current_metadata['primary_members'] if previous is None else None)
    try:
        for i in range(2 if r['mode']==2 else 1):
            item=native_call(current_g,source,r,parent,root/('restore%d'%(i+1) if r['mode']==2 else 'stage'),a.adapter,c,base,old,held,None,remaining)
            results.append(item);parent=item['final_archive'];source=item['public']['expected']
            current_g=dict(g,parent=parent,parent_payload=item['final_payload'],expected_saved=source,expected_query_current=item['public']['query_current'],
                expected_trial_ceiling=item['public']['logical']['trials']['joint_ceiling'],_parent_public=item['public'])
        assert not descendants(), 'native/checker descendants remain before result publication'
        verify(g['parent']);verify(g['parent_payload']);verify(g['adapter']);manifest();remaining()
        write(root/'result.json',phase_result(g,r,results,previous,resource.getrusage(resource.RUSAGE_SELF).ru_maxrss))
    except BaseException as exc:
        actual={str(d):dict(paid_prefix=failed_paid(d,failure_events(d/'native.stdout')),events=failure_events(d/'native.stdout'),
            archives=[pin(x) for x in sorted(d.glob('*.local'))],measurement=native_accounting_return(d,failure_events(d/'native.stdout'),read(d/'input-state.json'))['measurement'])
            for d in root.iterdir() if d.is_dir()}
        write(root/'failure.json',dict(status='STOP_PRESERVE_ALL_ACTUAL_NO_RETRY',error=repr(exc),traceback=traceback.format_exc(),grant=pin(a.grant),
            completed_native_results=results,actual=actual,historical_accounting=g['historical_accounting'],inherited_accounting=historical,failed_prefix_is_paid=True,
            inherited_physical_floors=historical['inherited_physical_floors'],inherited_unknown_suffixes_present=True,inherited_unknown_suffix_count=5,
            physical_totals_exact=False,current_failed_prefixes_returned_separately=True,
            complete_current_invocations_subtotal=dict(W=sum(item['paid']['new_W'] for item in results),P=sum(item['paid']['new_P'] for item in results)),
            returned_current_failure_prefix_floors={path:item['paid_prefix'] for path,item in actual.items() if path not in {result['directory'] for result in results}},
            new_unknown_suffixes_present=any(item['paid_prefix'].get('interrupted_unreturned_costs_unknown',True) for item in actual.values()),
            interrupted_unreturned_costs_are_unknown=any(x['paid_prefix'].get('interrupted_unreturned_costs_unknown',True) for x in actual.values()),
            unknown_suffix_magnitude=None,failed_new_domain_does_not_refill_old_owner=True,private_archive_offsets_used=False))
        raise

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    for k in ('root','adapter','grant','closed369'):parser.add_argument('--'+k,type=Path,required=True)
    a=parser.parse_args()
    try:arm_host_control();run(a)
    except BaseException as exc:
        cleanup=drain_descendants();preserve_host_stop(a.root,exc,cleanup)
        if not cleanup['all_descendants_reaped']:raise RuntimeError('bounded cleanup incomplete; actual residual PIDs recorded') from exc
        if _first_signal is not None:
            signal.signal(_first_signal,signal.SIG_DFL);os.kill(os.getpid(),_first_signal)
            raise SystemExit(128+_first_signal)
        raise

if __name__=='__main__':main()
