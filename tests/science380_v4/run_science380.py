#!/usr/bin/env python3
"""Root-only explicit changed-domain handoff / sustained prepared work / restore.

Authoring this file grants no execution. No source/ELF inspection, optimizer,
scoring kernel, imported witness, automatic retry, budget grant or seed exists.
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
PRIOR_W,PRIOR_P=3473799652221,1214852475383
OLD_DEADLINE='2026-11-13T04:01:48.388346+00:00'
FILES=('adapter380.cpp','transport379.hpp','run_science380.py','check_science380.py','pins.json','request-schema.json','client-schema.md','README.md','proposed-CMake.cmake','READLIST.txt','ROLE-DECLARATION.json','REVISION.md','V1-TO-V2.diff','STOP-CONTROL-CASES.md','V2-TO-V3.diff','V3-TO-V4.diff','OPTIONAL-CONTINUATION.md','CONTROL-BYTE-IDENTITY.json')
ROLES=('controller','domain','observations','context','local_owner','scratch','primary','alternate')
WS=('main_cap','aggregate','workers','controller','seed','working','score','merge','output','max_nodes','max_edges','search_nodes','search_leaves','node_work','active_sites','tile_sites')

def read(p):return json.loads(Path(p).read_text())
def write(p,value):
    with Path(p).open('x') as f:json.dump(value,f,indent=2);f.write('\n')
def sha(p):
    d=hashlib.sha256()
    with Path(p).open('rb') as f:
        for b in iter(lambda:f.read(1<<20),b''):d.update(b)
    return d.hexdigest()
def pin(p):return dict(path=str(Path(p).resolve()),sha256=sha(p),bytes=Path(p).stat().st_size)
def verify(item):
    actual=pin(item['path']);assert actual['sha256']==item['sha256'],item['path']
    if 'bytes' in item:assert actual['bytes']==item['bytes']
    return actual

def module(name,path):
    s=importlib.util.spec_from_file_location(name,path);m=importlib.util.module_from_spec(s);s.loader.exec_module(m);return m

def integer(x,lo=0,hi=(1<<64)-1):assert type(x) is int and lo<=x<=hi;return x

def events(path):
    if not Path(path).exists():return []
    result=[]
    for line in Path(path).read_text().splitlines():
        if line.startswith('{'):result.append(json.loads(line))
    return result

def manifest():
    entries=[line.split('  ',1) for line in (HERE/'SOURCE-MANIFEST.sha256').read_text().splitlines()]
    assert len(entries)==len(FILES) and {n for _,n in entries}==set(FILES)
    for digest,name in entries:assert sha(HERE/name)==digest
    return [pin(HERE/n) for _,n in entries]

def normalize(g,source,c):
    r=g['request'];assert r['mode'] in ('handoff','work','normal_restore')
    assert (g['phase']=='handoff')==(r['mode']=='handoff') and (g['phase']=='normal_restore')==(r['mode']=='normal_restore')
    assert r['checkpoint_work']>0 and r['checkpoint_work']<=600000000000
    assert 0<r['checkpoint_record_bytes']<=r['checkpoint_bytes']<=1<<30
    assert len(r['checkpoint_role_caps'])==4 and all(type(x) is int and x>0 for x in r['checkpoint_role_caps'])
    assert len(g['role_caps'])==8 and all(type(x) is int and x>0 for x in g['role_caps'])
    assert type(r['selection_cap']) is int and r['selection_cap']>0
    assert sum(g['role_caps'])+sum(r['checkpoint_role_caps'])+r['selection_cap']<=48<<30
    expected=g['expected_saved'];h=source['header'];eh=source['epoch']
    assert (expected['W_limit'],expected['P_limit'],expected['W_spent'],expected['P_spent'],expected['TOTAL'],expected['UA'],expected['RNG'])==(h[9],h[11],h[10],h[12],h[7],h[8],eh[7])
    if r['mode']!='handoff':assert tuple(h[14:22])==tuple(g['role_caps'])
    d=g['domain'];assert 1<=len(d['plan'])<=64
    for x in d['plan']:
        c.exact(x['members']);integer(x['node']);assert x['role'] in ('mandatory','optional')
    assert [len(c.exact(x)) for x in d['old_searched_members']]==[505,292]
    if r['mode']=='handoff':
        f=g['fresh'];assert f['profile']=='large' and f['cold_history'] is True
        assert all(type(f[k]) is int for k in ('W_limit','P_limit','W_spent','P_spent','seed','max_loci','kernel_work','primary'))
        assert 0<=f['W_spent']<f['W_limit']<=2000000000000 and 0<=f['P_spent']<f['P_limit']<=2000000000000
        assert f['seed']==d['seed'] and 0<f['kernel_work']<=600000000000 and f['max_loci']>0
        assert len(d['primary_members'])>=301
        for k in WS:integer(g['workspace'][k],1)
        assert 1<=g['workspace']['workers']<=4 and g['workspace']['aggregate']<=48<<30
        assert g['new_owner_paid_history_is_separate'] is True
    elif r['mode']=='work':
        assert r['operation'] in ('acquire','prepared','query','continue_trials')
        if r['operation']=='acquire':integer(r['acquisition_quanta'],1,64)
        elif r['operation']=='continue_trials':
            x=r['continue_trials'];assert x['basis_binding']=='actual_current_after_restore'
            for k in ('expected_revision','query_ordinal','joint_usage','old_ceiling'):integer(x[k],1)
            integer(x['new_ceiling'],1,50689280);integer(x['operation_work'],13,600000000000)
            assert source['header'][1]==2 and source['epoch'][35]==2, 'only an unextended large owner may continue trials'
            assert x['expected_revision']==source['value_header'][1]
            q=source['query'];assert q[1] and q[31] and not q[36] and q[17]==source['value_header'][1]
            assert x['query_ordinal']==q[15] and q[15]>0
            assert x['joint_usage']==source['joint_trials']==x['old_ceiling']==source['epoch'][24]
            assert x['old_ceiling']<x['new_ceiling']<=50689280
        elif r['operation']=='query':
            for k,high in (('work',600000000000),('prefixes',100000),('sources',64),('options',64),('derivations',100000),('witnesses',64)):integer(r['query'][k],1,high)
            assert not source['query'][1] or source['query'][17]!=source['value_header'][1], 'do not re-search an unchanged current closed language'
            if source['query'][1]:assert r['query']['prefixes']<=source['query'][8]
        else:
            p=r['prepared'];integer(p['target'],0,len(d['plan'])-1)
            assert d['plan'][p['target']]['role']=='mandatory'
            for k,hi in (('work',600000000000),('neighborhoods',512),('retain',16),('publish_work',600000000000)):integer(p[k],1,hi)
            integer(p['spr'],0,128);integer(p['spr_policy'],0,1);assert p['publish_work']<=p['work']
            assert type(p['require_terminal_bank']) is bool and 1<=len(p['starts'])<=8 and 1<=len(p['advances'])<=8192
            for start in p['starts']:
                assert len(start)==5;kind,seed,depth,attempt,index=start
                for x in start:integer(x)
                assert kind in (0,4,5,6)
                if kind in (0,6):assert seed==depth==0
                if kind==4:assert depth==0
                if kind==5:assert 1<=depth<=64
                if kind==6:assert source['header'][1]==3 and attempt>0 and index<8
                else:assert attempt==index==0
            order=[]
            for a in p['advances']:
                order.append(integer(a['start'],0,len(p['starts'])-1));integer(a['neighborhoods'],1,512);integer(a['work'],1,p['work'])
            assert order==sorted(order) and set(order)==set(range(len(p['starts'])))
    return r

def tokens(g,source,r,path):
    h,ep=source['header'],source['epoch'];m={'handoff':0,'work':1,'normal_restore':2}[r['mode']]
    cells=[380,m,h[9],h[11],h[10],h[12],h[7],h[8],ep[7],r['checkpoint_work'],r['checkpoint_bytes'],r['checkpoint_record_bytes'],r['selection_cap'],*r['checkpoint_role_caps'],*g['role_caps']]
    if m==0:
        f=g['fresh'];cells += [g['workspace'][k] for k in WS]
        cells += [f[k] for k in ('W_limit','P_limit','W_spent','P_spent','seed','max_loci','kernel_work','primary')]
        key=g['domain']['primary_members'];cells += [len(key),*key]
    plan=g['domain']['plan'];cells.append(len(plan))
    for p in plan:cells += [p['node'],0 if p['role']=='mandatory' else 1,len(p['members']),*p['members']]
    old=g['domain']['old_searched_members'];cells.append(len(old))
    for k in old:cells += [len(k),*k]
    if m==1:
        op={'acquire':1,'prepared':2,'query':3,'continue_trials':4}[r['operation']];cells.append(op)
        if op==1:cells.append(r['acquisition_quanta'])
        elif op==4:
            x=r['continue_trials'];assert x['basis_binding']=='actual_current_after_restore'
            cells += [1]+[x[k] for k in ('expected_revision','query_ordinal','joint_usage','old_ceiling','new_ceiling','operation_work')]
        elif op==3:cells += [r['query'][k] for k in ('work','prefixes','sources','options','derivations','witnesses')]
        else:
            p=r['prepared'];cells += [p['target'],p['work'],p['neighborhoods'],p['spr'],p['retain'],len(p['starts']),len(p['advances']),p['publish_work'],p['spr_policy'],int(p['require_terminal_bank'])]
            for start in p['starts']:cells.extend(start)
            for a in p['advances']:cells += [a['start'],a['neighborhoods'],a['work']]
    with path.open('x') as f:f.write('\n'.join(map(str,cells))+'\n')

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
    write(directory/'input-state.json',dict(source=source_pin,W=source['header'][10],P=source['header'][12],mode=r['mode'],fresh=g.get('fresh')))
    out=directory/'native.stdout';err=directory/'native.stderr';began=time.monotonic()
    identity_receipts=[];current_identity=None;current_identity_score=source['header'][7:9]
    if r['mode']=='work' and r['operation']=='acquire':
        with (directory/'input.whole.pb').open('xb') as f:f.write(source['whole'])
        current_identity,input_identity=c.whole_identity(directory/'input.whole.pb',old,held)
        write(directory/'input-whole-identity.json',dict(payload=pin(directory/'input.whole.pb'),identity=input_identity,scope='independent exact structural observation, not a score or mask qualification'))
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
                    native=c.one(ev,'restore');assert native['completed'] and native['restored'] and native['reload_fresh'] and not native['cancelled']
                    assert native['extra_P']==native['work'] and 0<native['reload_work']<=native['work']<=r['checkpoint_work']
                    assert (native['reload_TOTAL'],native['reload_UA'])==source['header'][7:9]
                    state=[x for x in c.rows(ev,'state') if x['label']=='restored'];assert len(state)==1
                    assert (state[0]['W'],state[0]['P'])==(source['header'][10],source['header'][12]+native['work'])
                    restored_gate=True;write(directory/'restored-check.json',dict(status='ACTUAL_NORMAL_NATIVE_RESTORE',native=native,state=state[0]))
                elif label.startswith('acquisition-identity-'):
                    assert r['mode']=='work' and r['operation']=='acquire'
                    step=int(label.rsplit('-',1)[1]);assert step==len(identity_receipts)
                    current_identity,current_identity_score,receipt=c.acquisition_identity_step(ev,step,current_identity,current_identity_score,child)
                    if identity_receipts:assert receipt['owner_cookie']==identity_receipts[0]['owner_cookie']
                    write(directory/(label+'-check.json'),receipt);identity_receipts.append(receipt)
                elif label=='failed-attempt':
                    before=[x for x in c.rows(ev,'state') if x['label']=='old_before'];after=[x for x in c.rows(ev,'state') if x['label']=='old_after_failed_attempt'];assert len(before)==len(after)==1
                    assert {k:v for k,v in before[0].items() if k!='label'}=={k:v for k,v in after[0].items() if k!='label'}
                    h=c.one(ev,'handoff');assert not h['okay'] and not h['published']
                    before_history=[{k:v for k,v in x.items() if k not in ('label','origin')} for x in ev if x.get('origin',x.get('label'))=='old_before' and x['phase']!='state']
                    after_history=[{k:v for k,v in x.items() if k not in ('label','origin')} for x in ev if x.get('origin',x.get('label'))=='old_after_failed_attempt' and x['phase']!='state']
                    assert before_history==after_history and before_history
                    assert all(x['current']==0 for x in c.rows(ev,'handoff_role'))
                    assert c.one(ev,'handoff_result_handle')['empty']
                    write(directory/'failed-attempt-observed.json',dict(status='FAILED_FRESH_PAID_PREFIX_OLD_OWNER_PRESERVED',handoff=h,before=before,after=after))
                else:
                    candidates=[x for x in c.rows(ev,'snapshot') if x['label']==label];assert len(candidates)==1;cand=candidates[0];assert cand['okay']
                    cp=directory/cand['file'];assert cp.parent==directory and cp.suffix=='.local'
                    pb=directory/(label+'.pb');current=c.framed(cp,old,closed377,pb)
                    native=c.rows(ev,'checkpoint')[len(snapshots)];c.native_checkpoint(native,current)
                    # Execute both independent external methods BEFORE later
                    # semantic diagnostics; preserve their actual receipts even
                    # when a subsequent domain/history diagnostic refuses.
                    qualification=old.qualify(held,pb,directory,label,current['header'][7:9],domain,remaining,native)
                    write(directory/(label+'-qualification.json'),qualification)
                    if r['mode']=='work' and r['operation']=='acquire':
                        actual_identity,observation=c.whole_identity(pb,old,held)
                        assert identity_receipts and actual_identity==current_identity
                        assert current['header'][7:9]==tuple(current_identity_score)
                        write(directory/(label+'-whole-identity.json'),dict(payload=pin(pb),identity=observation,last_quantum=identity_receipts[-1]['step'],binds_actual_final_carrier=True))
                    if label=='old-preserved':
                        assert r['mode']=='handoff' and current['whole']==source['whole'] and current['identity']==source['identity']
                        assert all(current['sections'][i]==source['sections'][i] for i in (2,4,5))
                        assert current['epoch'][6:]==source['epoch'][6:] and current['sections'][3][37*8:]==source['sections'][3][37*8:]
                        assert current['header'][10]==source['header'][10]
                    else:
                        c.admitted_domain(current,g['domain'],cold=(r['mode']=='handoff'))
                        if r['mode']=='handoff':
                            change=c.domain_change(source,current,g['domain']);write(directory/'actual-domain-change.json',change)
                            reported=c.one(ev,'domain_delta');assert reported['newly_searched']==change['newly_searched'] and reported['formerly_frozen_in_new_primary']==change['formerly_frozen_in_new_primary']
                            actual=c.rows(ev,'actual_domain_key');assert [x['members'] for x in actual if x['label']=='new_primary']==[g['domain']['primary_members']]
                            assert [x['members'] for x in actual if x['label']=='new_plan']==[x['members'] for x in g['domain']['plan']]
                        if label.startswith('gain-'):
                            prior=snapshots[-1]['header'] if snapshots else source['header'];assert current['header'][7]<prior[7]
                    snapshots.append(dict(label=label,archive=pin(cp),payload=pin(pb),header=current['header'],qualification=qualification))
                remaining();(directory/('allow-'+label)).touch(exist_ok=False);seen.add(label)
            waited,wait_status,ru=os.wait4(child,os.WNOHANG)
            if waited:
                completed=True;status=os.waitstatus_to_exitcode(wait_status);usage=ru;break
            time.sleep(.1)
        measurement=dict(status=status,seconds=time.monotonic()-began,user_seconds=usage.ru_utime,system_seconds=usage.ru_stime,maxrss_kib=usage.ru_maxrss,pid=child,process_drained=True)
        write(directory/'native-measurement.json',measurement)
        ev=events(out)
        assert status==0,'native failure; actual raw, paid prefix and archives remain preserved'
        assert snapshots and snapshots[-1]['label']=='final'
        if r['mode']!='handoff':assert restored_gate
        final=c.framed(snapshots[-1]['archive']['path'],old,closed377)
        paid=c.closing(ev,source,final,r,g)
        detail=None
        if r['mode']=='work' and r['operation']=='continue_trials':
            detail=c.continuation_diagnostics(ev,source,final,r);assert detail['request']['pid']==child
        if r['mode']=='work' and r['operation']=='prepared':
            detail=c.prepared_diagnostics(ev,r,g['role_caps'][5]);target=c.one(ev,'target');binding=c.one(ev,'target_binding');announced=c.one(ev,'prepared_request')
            exact_target=tuple(g['domain']['plan'][r['prepared']['target']]['members']);assert tuple(target['members'])==exact_target and target['role']==0
            assert binding['exact_matches']==1 and binding['revision']==source['value_header'][1] and binding['current_part']==target['current_part']==announced['part']
            old_union=set().union(*map(set,g['domain']['old_searched_members']));newly=sorted(set(exact_target)-old_union)
            detail['actual_search_members']=exact_target;detail['newly_searched_members']=newly;detail['formerly_frozen_members']=newly
            detail['crossed_old_boundaries']=[k for k in g['domain']['old_searched_members'] if set(k)<set(exact_target)]
            detail['actual_target_members']=len(exact_target);detail['changed_domain_target']=bool(301<=len(exact_target)<=1300 and newly and detail['crossed_old_boundaries'])
            assert c.one(ev,'prepared_request')['pid']==child
            for start in detail['starts']:
                if start['candidates_scored']:assert start['member_count']==len(exact_target)
        if r['mode']=='work' and r['operation']=='acquire':
            detail=c.acquisition_diagnostics(ev,r,identity_receipts)
            old_union=set().union(*map(set,g['domain']['old_searched_members']))
            for locus in detail['actual_loci']:locus['newly_searched_members']=sorted(set(locus['exact_members'])-old_union)
            if not any(x['adopted'] for x in identity_receipts):
                source_identity,_=c.whole_identity(directory/'input.whole.pb',old,held)
                final_identity,_=c.whole_identity(snapshots[-1]['payload']['path'],old,held)
                assert final_identity==source_identity, 'no-adoption stage changed the actual whole carrier'
            detail['no_adoption_final_structure_preserved']=not any(x['adopted'] for x in identity_receipts)
        return dict(directory=str(directory),measurement=measurement,snapshots=snapshots,final_archive=snapshots[-1]['archive'],final_payload=snapshots[-1]['payload'],paid=paid,
            TOTAL=final['header'][7],UA=final['header'][8],input_entries=source['header'][37],final_entries=final['header'][37],input_revision=source['value_header'][1],actual_domain=c.admitted_domain(final,g['domain'],cold=r['mode']=='handoff'),details=detail,
            current_query_verified=bool(final['query'][31] and final['query'][17]==final['value_header'][1]),language_revision=final['value_header'][1],query_result_revision=final['query'][17],providers_zero=True,boundary_gate_complete=(True if r['mode']=='handoff' else bool(c.one(ev,'phase_complete')['boundary_gate_complete'])))
    finally:
        if not completed:
            cleanup=drain_descendants();write(directory/'descendant-cleanup.json',cleanup)
            measured=[x for x in cleanup['reaped'] if x['pid']==child]
            record=measured[-1] if measured else dict(pid=child,status=None,user_seconds=None,system_seconds=None,maxrss_kib=None)
            if not (directory/'native-measurement.json').exists():write(directory/'native-measurement.json',dict(record,seconds=time.monotonic()-began,process_drained=cleanup['all_descendants_reaped'],stopped_after_host_refusal=True,returned_native_counters_only=True))
            if not cleanup['all_descendants_reaped']:raise RuntimeError('bounded cleanup has unreaped descendants; see actual preservation receipt')

def failed_paid(directory,ev):
    basis=read(directory/'input-state.json');mode=basis['mode'];counters=[x for x in ev if 'W' in x and 'P' in x]
    returned_restore=[x['extra_P'] for x in ev if x['phase']=='restore' and 'extra_P' in x]
    extra_P=max(returned_restore) if returned_restore else None
    known_restore_P=basis['P']+(extra_P if extra_P is not None else 0)
    if mode!='handoff':
        return dict(W=max([basis['W']]+[x['W'] for x in counters])-basis['W'],P=max([basis['P'],known_restore_P]+[x['P'] for x in counters])-basis['P'],restore_extra_P=extra_P,installed_owner_P_inferred=False,interrupted_unreturned_costs_unknown=_first_signal is not None,scope='actual returned owner counters and restore extra_P floor charged once; no installed owner counter inferred; interrupted unreturned prefixes are unknown, never free; unqualified receipt')
    checkpoints=[x for x in ev if x['phase']=='checkpoint'];attempt=[x for x in ev if x['phase']=='state' and x['label']=='fresh_attempt_returned']
    oldrows=[x for x in ev if x['phase']=='restore' or (x['phase']=='state' and x['label'] in ('old_restored','old_before','old_after_failed_attempt'))]
    oldP=max([basis['P'],known_restore_P]+[x['P'] for x in oldrows]+([checkpoints[0]['P']] if checkpoints else []))-basis['P']
    if not attempt:return dict(old_owner_P=oldP,restore_extra_P=extra_P,fresh_attempt_W=None,fresh_attempt_P=None,scope='fresh operation report absent; do not assume zero or reuse allowance')
    fresh=basis['fresh'];w=attempt[-1]['W']-fresh['W_spent'];p=attempt[-1]['P']-fresh['P_spent']
    if len(checkpoints)>1:p=checkpoints[-1]['P']-fresh['P_spent']
    return dict(W=w,P=oldP+p,old_owner_P=oldP,restore_extra_P=extra_P,fresh_attempt_W=w,fresh_attempt_P=p,interrupted_unreturned_costs_unknown=_first_signal is not None,scope='actual returned separate-owner counters; interrupted unreturned prefixes remain unknown; unqualified paid prefix')

def run(a):
    assert not sys.flags.optimize
    original=manifest();p=read(HERE/'pins.json')
    verified=[verify(x) for x in p['public_reads']+p['closed_text_dependencies']+p['public_peer_findings']+[p['v1_original_manifest'],p['v2_original_manifest'],p['v3_original_manifest']]]
    g=read(a.grant);assert g['authorized_by']=='Root' and g['scope']=='SCIENCE380_CHANGED_DOMAIN_OWNED_HANDOFF'
    assert g['phase'] in ('handoff','work','normal_restore') and g['root']==str(a.root.resolve())
    assert g['exclusive_science_reservation'] and g['native_builds_drained'] and 1<=g['global_native_jobs_max']<=4
    assert g['window_authorized_by']=='Root' and g['window_decision']=='explicit_new_window' and g['expired_parent_deadline_utc']==OLD_DEADLINE
    start=datetime.fromisoformat(g['window_start_utc']).timestamp();seconds=integer(g['window_seconds'],1,43200);deadline=start+seconds
    def remaining():
        now=datetime.now(timezone.utc).timestamp();assert start<=now<deadline,'explicit Root window is not currently open';return deadline-now
    assert g['source_first']==p['source_first'];verified.append(verify(g['source_first'])) # hash only; no gate-body import
    assert g['original_manifest']['path']==str(HERE/'SOURCE-MANIFEST.sha256');verified.append(verify(g['original_manifest']))
    assert str(a.adapter.resolve())==g['adapter']['path'];verified.append(verify(g['adapter']))
    verified += [verify(g[k]) for k in ('compile_record','link_record')]
    assert sha(a.closed369)==p['closed369_sha256']
    base=module('science380_closed371',p['base371']['path']);closed,old,held=base.helpers(a.closed369)
    closed377=module('science380_closed377_value_decoder',p['value_decoder']['path']);c=module('science380_checker',HERE/'check_science380.py')
    assert str(held.MAT)==p['original_MAT']['path'] and str(held.REF)==p['reference']['path']
    assert g['prior_physical_once']==dict(W=PRIOR_W,P=PRIOR_P)
    previous=None
    if g['previous_stage'] is not None:
        verified.append(verify(g['previous_stage']));previous=read(g['previous_stage']['path']);assert previous['status']=='SCIENCE380_PHASE_QUALIFIED' and previous['original_revision'] in (3,4)
        assert previous['source_first']==g['source_first'] and previous['domain']==g['domain']
        # A different window is legal only through these explicit Root fields;
        # elapsed time and a previous result never authorize renewal.
        assert g['window_authorized_by']=='Root' and g['window_decision']=='explicit_new_window'
        assert g['parent']==previous['final_archive']
    else:
        assert g['phase']=='handoff' and g['parent']==p['qualified_parent']
        verified.append(verify(p['qualified_result']))
    verified.append(verify(g['parent']));source=c.framed(g['parent']['path'],old,closed377);r=normalize(g,source,c)
    remaining();root=a.root.resolve();root.mkdir(parents=True,exist_ok=False)
    write(root/'admission.json',dict(grant=pin(a.grant),original=original,pins=verified,prior_physical_once=g['prior_physical_once'],no_runtime_defaults=True))
    results=[]
    try:
        parent=g['parent'];current=source
        count=2 if g['phase']=='normal_restore' else 1
        for i in range(count):
            # Restore2 consumes Restore1's ACTUAL checkpoint and actual P,
            # preserving the logical lineage; physical costs also add once.
            step_g=dict(g,expected_saved=dict(W_limit=current['header'][9],P_limit=current['header'][11],W_spent=current['header'][10],P_spent=current['header'][12],TOTAL=current['header'][7],UA=current['header'][8],RNG=current['epoch'][7]))
            item=native_call(step_g,current,r,parent,root/('restore%d'%(i+1) if count==2 else 'stage'),a.adapter,c,base,old,held,closed377,remaining)
            results.append(item);parent=item['final_archive'];current=c.framed(parent['path'],old,closed377)
        assert not descendants(), 'native/checker descendants remain before result publication'
        verify(g['parent']);verify(g['adapter']);manifest();remaining()
        new_W=sum(x['paid']['new_W'] for x in results);new_P=sum(x['paid']['new_P'] for x in results)
        campaign_W=(previous['campaign_new_physical_W'] if previous else 0)+new_W;campaign_P=(previous['campaign_new_physical_P'] if previous else 0)+new_P
        history=(previous['workflow_history'] if previous else [])+[dict(phase=g['phase'],request=r,results=results)]
        prepared=any(x['phase']=='work' and x['request']['operation']=='prepared' and any(y['details']['last']['published'] for y in x['results']) for x in history)
        acquisition=any(x['phase']=='work' and x['request']['operation']=='acquire' and any(y['details']['multiple_useful_same_owner_quanta'] for y in x['results']) for x in history)
        queries=any(x['phase']=='work' and x['request']['operation']=='query' for x in history)
        sustained=any(x['phase']=='work' and x['request']['operation']=='prepared' and any(y['details']['changed_domain_target'] and y['details']['multiple_useful_same_context_quanta'] and y['details']['last']['published'] and y['details']['last']['candidates_scored']>0 and any(z['nni_attempted'] for z in y['details']['starts']) and any(z['spr_attempted'] for z in y['details']['starts']) for y in x['results']) for x in history)
        enriched=any(x['phase']=='work' and any(y['final_entries']>y['input_entries'] for y in x['results']) for x in history)
        normal=g['phase']=='normal_restore' and len(results)==2
        write(root/'result.json',dict(status='SCIENCE380_PHASE_QUALIFIED',original_revision=4,phase=g['phase'],domain=g['domain'],results=results,final_archive=results[-1]['final_archive'],final_payload=results[-1]['final_payload'],
            TOTAL=results[-1]['TOTAL'],UA=results[-1]['UA'],target_TOTAL=59699,target_met=results[-1]['TOTAL']<=59699,remaining_gap=max(0,results[-1]['TOTAL']-59699),
            prior_physical_once=g['prior_physical_once'],campaign_new_physical_W=campaign_W,campaign_new_physical_P=campaign_P,all_native_physical_W=PRIOR_W+campaign_W,all_native_physical_P=PRIOR_P+campaign_P,
            host_process_peak_rss_kib=resource.getrusage(resource.RUSAGE_SELF).ru_maxrss,source_first=g['source_first'],predecessor_original_revision=previous['original_revision'] if previous else None,window_start_utc=g['window_start_utc'],window_seconds=seconds,workflow_history=history,normal_final_restore_completed=normal,actual_prepared_multiple_useful_same_context_NNI_SPR_observed=sustained,actual_multiple_useful_same_owner_acquisition_observed=acquisition,actual_retained_domain_growth_observed=enriched,
            engineering_complete=bool(normal and prepared and sustained and enriched and acquisition and queries and results[-1]['current_query_verified'] and all(y['boundary_gate_complete'] for x in history for y in x['results'])),campaign_credit=False,
            claim='Bounded changed-domain native search only; partial/budget/no-winner stops are not convergence, forced gain, full SPR exhaustion or global optimality.'))
    except BaseException as exc:
        actual={str(d):dict(paid_prefix=failed_paid(d,failure_events(d/'native.stdout')),events=failure_events(d/'native.stdout'),archives=[pin(x) for x in sorted(d.glob('*.local'))],measurement=read(d/'native-measurement.json') if (d/'native-measurement.json').exists() else None) for d in root.iterdir() if d.is_dir()}
        write(root/'failure.json',dict(status='STOP_PRESERVE_ALL_ACTUAL_NO_RETRY',error=repr(exc),traceback=traceback.format_exc(),grant=pin(a.grant),completed_native_results=results,actual=actual,
            prior_physical_once=g['prior_physical_once'],failed_prefix_is_paid=True,interrupted_unreturned_costs_are_unknown=_first_signal is not None,failed_fresh_attempt_does_not_refill_old_owner=True))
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
