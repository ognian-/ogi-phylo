"""External failed-owner metadata recovery; Root alone executes this module.

Normative data: SCIENCE-FAILURE-RECOVERY-CONTRACT.md. This is an external
encoder, never a native checkpoint writer or biological verification.
"""
import hashlib
import json
import os
from pathlib import Path
import struct
import sys

CAP=600000000000
W0,WF,PF=379410497137,466060346225,259710488383
RNG=5453499955178905265
SOURCE_SHA='7faa4485b5099a38eb66f622de828dddc6c3b5853047e42737134f35c9ea0100'
RAW_SHA='e14b4104fb3b5997332cd3d7c0a50fdcc63c959328d21b6a29fa3823151db511'
CONTRACT_SHA='c66c21e73edd07403943a792a831c3c5b1ea4b017ccf3e2e73500bad87523a12'
POLICY_SHA='f3f41fba85d1aa7a27250f92cdee1d003a69dd4e29c8cfdd9fdd711e9b033ae7'
EVIDENCE_SHA={
 'failure.json':'6d50acf3f0c58af061286570eb6c0542d9f2917f4c40fefe6312168c8e9754b3',
 'admission.json':'0057c40713c20fced4df5974184b477b86419fd3b729f8163020fc16be65d7b4',
 'query.measurement.json':'82a0e4bb85db57992165d9b728531fb9011b875e482ef37f463a0c93806d8e7a',
 'query.stderr':'9aa1f8f97ed6de0c90a10eb66a7f1509fcea1de65d18f5b4aedcba0f0a1d78a4'}
FAILED=(1,0,1,0,86649849088,1,46,46,16,W0,WF,86649849088,
        59883,2,59883,2,0,0,0,0,5,0,0,0,0,0,0)


class Meter:
    """Completed logical codec operations; journals/grants are outside scope."""
    def __init__(self,prior):
        assert isinstance(prior,int) and 0<=prior<=CAP-PF
        self.prior=prior
        self.counts=dict(read_bytes=0,hash_bytes=0,copy_bytes=0,written_bytes=0,
                         decoded_fields=0,encoded_fields=0,visited_fields=0,operations=0)
        self.spent=prior
    def ensure(self,n):
        assert isinstance(n,int) and n>=0 and n<=CAP-PF-self.spent,'external P admission refused'
    def commit(self,**deltas):
        # All costs of one completed operation are recorded before any raise.
        assert all(isinstance(n,int) and n>=0 for n in deltas.values())
        for key,n in deltas.items():self.counts[key]+=n
        self.spent+=sum(deltas.values())
        assert self.total<=CAP-PF,'actual external P exceeded remaining allowance'
    def add(self,key,n):
        self.commit(**{key:n})
    @property
    def total(self):return self.spent
    def field(self,values,key):
        self.ensure(1);value=values[key];self.commit(visited_fields=1);return value
    def integer(self,text):
        self.ensure(2);value=int(text);self.commit(decoded_fields=1,visited_fields=1)
        assert 0<=value<(1<<64),'non-u64 numeric artifact field'
        return value
    def json(self,data):
        return json.loads(data.decode('utf-8'),parse_int=self.integer)
    def read(self,path):
        self.ensure(2)
        data=bytearray();fd=os.open(path,os.O_RDONLY)
        try:
            self.add('operations',1)
            while True:
                # Bound admission is not spending; retain one close unit.
                count=min(1<<20,(CAP-PF-self.spent-1)//2)
                assert count>0,'external P cannot admit another read/copy'
                chunk=os.read(fd,count);self.add('read_bytes',len(chunk))
                if not chunk:break
                data.extend(chunk);self.add('copy_bytes',len(chunk))
        finally:
            os.close(fd);self.add('operations',1)
        return data
    def sha(self,data):
        self.ensure(len(data))
        digest=hashlib.sha256();digest.update(memoryview(data));self.add('hash_bytes',len(data))
        return digest.hexdigest()
    def fnv(self,data):
        value=14695981039346656037
        for byte in data:
            self.ensure(1)
            value=((value^byte)*1099511628211)&((1<<64)-1)
            self.add('hash_bytes',1)
        return value
    def words(self,data,at,count):
        result=[]
        for i in range(count):
            self.ensure(1)
            value=struct.unpack_from('<Q',data,at+8*i)[0];self.add('decoded_fields',1);result.append(value)
        return result
    def encode(self,data,at,value):
        self.ensure(10);self.commit(visited_fields=1)
        assert 0<=value<(1<<64)
        struct.pack_into('<Q',data,at,value);self.commit(encoded_fields=1,copy_bytes=8)
    def clone(self,data):
        self.ensure(len(data))
        result=data.copy();self.add('copy_bytes',len(data));return result
    def replace(self,data,at,source):
        self.ensure(len(source))
        data[at:at+len(source)]=source;self.add('copy_bytes',len(source))
    def write(self,path,data):
        self.ensure(len(data)+2)
        fd=os.open(path,os.O_WRONLY|os.O_CREAT|os.O_EXCL,0o600)
        try:
            self.add('operations',1)
            view=memoryview(data);at=0
            while at<len(view):
                count=os.write(fd,view[at:]);self.add('written_bytes',count)
                assert count>0,'zero-byte artifact write'
                at+=count
        finally:
            os.close(fd);self.add('operations',1)


def record(data,phase,meter,label=None):
    """Copy/decode only the evidence rows actually used, preserving old raw bytes."""
    prefix=('{'+'"phase":"'+phase+'"').encode();found=[];view=memoryview(data);at=0
    for end,byte in enumerate(data):
        if byte!=10:continue
        if view[at:at+len(prefix)]==prefix:
            meter.ensure(end-at);line=view[at:end].tobytes();meter.add('copy_bytes',len(line))
            value=meter.json(line)
            if label is None or value.get('label')==label:found.append(value)
        at=end+1
    assert len(found)==1,('expected one evidence row',phase,label,len(found))
    return found[0]


def frame(data,meter):
    view=memoryview(data);assert len(data)>=408 and view[:8]==b'L3LOCA2\0' and view[-8:]==b'L3LOCE2\0'
    h=meter.words(data,8,47);v=lambda i:meter.field(h,i)
    assert tuple(v(i) for i in range(3))==(2,1,5)
    assert tuple(v(i) for i in range(4,7))==(33039,29903,14966)
    tail=meter.words(data,len(data)-24,2)
    assert meter.field(tail,0)==len(data)-24
    assert meter.field(tail,1)==meter.fnv(view[:-24])
    starts=[];at=8+47*8
    for i in range(31,36):
        size=v(i);assert 0<size<=len(data)-24-at;starts.append((at,size));at+=size
    assert at==len(data)-24 and v(35)==296
    return h,starts


def preflight(path,expected_sha,prior_extra,directory,write_journal,cost_record,cost_sha,extra_ledger):
    """Meter the recovered input again before native restoration, once.

    Return section identities for the later independent comparison of the
    native checkpoint. No extra unmetered pre-restore artifact pin is needed.
    """
    meter=Meter(prior_extra);directory=Path(directory);state=None
    def cost(status,error=None):
        return dict(status=status,artifact_path=str(path),artifact_sha256=expected_sha,
            prior_extra_P=prior_extra,actual_external_P=meter.total-prior_extra,
            same_checkpoint_extra_P=meter.total,counters=dict(meter.counts),saved_P=PF,
            error=error,artifact_kind='EXTERNAL_FAILURE_RECORD_RECOVERY_NOT_NATIVE_CHECKPOINT',state=state)
    try:
        previous_bytes=meter.read(cost_record);assert meter.sha(previous_bytes)==cost_sha
        previous=meter.json(previous_bytes)
        assert meter.field(previous,'same_checkpoint_extra_P')==prior_extra
        assert previous['artifact_sha256']==expected_sha and previous['artifact_published']
        assert previous['status']=='EXTERNAL_RECOVERY_WRITTEN_NATIVE_VALIDATION_REQUIRED'
        ledger_bytes=meter.read(extra_ledger);ledger_sha=meter.sha(ledger_bytes)
        ledger=meter.json(ledger_bytes)
        assert ledger['status']=='EXTERNAL_COST_AWAITING_NATIVE_RESTORE'
        assert meter.field(ledger,'extra_P')==prior_extra and meter.field(ledger,'native_restore_attempts')==0
        assert ledger['checkpoint_sha256']==expected_sha and not ledger['consumed_into_native_owner']
        data=meter.read(path);assert meter.sha(data)==expected_sha
        h,sections=frame(data,meter);f=meter.field
        assert (f(h,7),f(h,8),f(h,9),f(h,10),f(h,11),f(h,12),f(h,36))==(59883,2,CAP,WF,CAP,PF,577)
        value=meter.words(data,sections[2][0],23);epoch=meter.words(data,sections[3][0],35)
        q=meter.words(data,sections[4][0],37)
        assert f(value,1)==46 and f(epoch,3)==WF and f(epoch,5)==PF
        assert f(epoch,7)==RNG and f(epoch,30)==16
        assert tuple(f(q,i) for i in range(10,37))==FAILED
        assert tuple(f(q,i) for i in range(10))==(1,1,100000000000,1000000,64,64,64,100000,100000,64)
        section_sha=[];view=memoryview(data)
        for at,size in sections:section_sha.append(meter.sha(view[at:at+size]))
        at,size=sections[3];tail_sha=meter.sha(view[at+35*8:at+size])
        state=dict(header=h[:35]+h[36:],value_header=value,epoch=epoch,query_cells=q,
                   section_sha256=section_sha,epoch_tail_sha256=tail_sha)
        result=cost('METERED_EXTERNAL_INPUT_READY_FOR_FRESH_NATIVE_RESTORE')
        result['prior_extra_ledger_sha256']=ledger_sha
        write_journal(directory/'external-preflight-cost.json',result);return result
    except BaseException as exc:
        result=cost('STOP_PREFLIGHT_ACTUAL_EXTERNAL_PREFIX_DEBIT',repr(exc))
        try:write_journal(directory/'external-preflight-failure-cost.json',result)
        except BaseException as journal_error:
            try:print(json.dumps(dict(recovery_cost=result,journal_error=repr(journal_error),retry='UNKNOWN/NO RETRY unless exact cost retained')),file=sys.stderr,flush=True)
            except BaseException:pass
        raise


def recover(directory,evidence,policy_file,contract_file,prior_extra,write_journal,compare_path=None):
    """One explicitly granted attempt; every exception retains its actual debit.

    write_journal publishes ordinary exclusive cost/evidence journals outside
    the artifact meter, as the Root contract explicitly specifies.
    """
    meter=Meter(prior_extra);directory=Path(directory);evidence=Path(evidence)
    source=evidence/'imported.local';temporary=directory/'recovered.external.local.partial'
    output=directory/'recovered.external.local';published=False;result=None;inputs=[]
    def read_input(path,expected=None):
        data=meter.read(path);digest=meter.sha(data)
        inputs.append(dict(path=str(path),bytes=len(data),sha256=digest))
        if expected is not None:assert digest==expected
        return data
    def snapshot(status,error=None):
        return dict(status=status,prior_extra_P=meter.prior,actual_external_P=meter.total-meter.prior,
            same_checkpoint_extra_P=meter.total,counters=dict(meter.counts),source_path=str(source),
            source_sha256=SOURCE_SHA,artifact_path=str(output),artifact_published=published,
            artifact_kind='EXTERNAL_FAILURE_RECORD_RECOVERY_NOT_NATIVE_CHECKPOINT',
            saved_P=PF,recovered_W=WF,error=error,no_native_execution=True,no_biological_evidence=True,
            failed_summary=list(FAILED),inputs=list(inputs),
            policy_provenance='derived from actual archive/request minima; NOT emitted')
    try:
        contract=read_input(contract_file,CONTRACT_SHA)
        policy_bytes=read_input(policy_file,POLICY_SHA)
        policy=meter.json(policy_bytes)
        source_bytes=read_input(source,SOURCE_SHA)
        raw=read_input(evidence/'query.stdout',RAW_SHA)
        failure=meter.json(read_input(evidence/'failure.json',EVIDENCE_SHA['failure.json']))
        admission=meter.json(read_input(evidence/'admission.json',EVIDENCE_SHA['admission.json']))
        measured=meter.json(read_input(evidence/'query.measurement.json',EVIDENCE_SHA['query.measurement.json']))
        stderr=read_input(evidence/'query.stderr',EVIDENCE_SHA['query.stderr']);stderr_sha=inputs[-1]['sha256']
        f=meter.field
        assert f(measured,'exit_code')==1 and not measured['hard_timeout'] and measured['process_group_drained']
        assert measured['stdout']['sha256']==RAW_SHA and measured['stderr']['sha256']==stderr_sha
        assert failure['status']=='STOP_NO_AUTOMATIC_RETRY'
        h,sections=frame(source_bytes,meter);hv=lambda i:f(h,i)
        assert (hv(7),hv(8),hv(9),hv(10),hv(11),hv(12),hv(36))==(59883,2,CAP,W0,CAP,PF,577)
        value=meter.words(source_bytes,sections[2][0],23);epoch=meter.words(source_bytes,sections[3][0],35)
        for actual,expected in ((value,policy['model23_header']),(epoch,policy['epoch35_header'])):
            assert len(actual)==len(expected)
            assert all(f(actual,i)==f(expected,i) for i in range(len(actual)))
        assert f(epoch,3)==W0 and f(epoch,5)==PF and f(epoch,7)==RNG and f(epoch,30)==16
        empty=meter.words(source_bytes,sections[4][0],37)
        assert tuple(f(empty,i) for i in range(37))==(1,)+(0,)*36
        before=record(raw,'state',meter,'before_query');after=record(raw,'state',meter,'after_query')
        call=record(raw,'owner_query',meter);summary=record(raw,'query_summary',meter,'query_result')['cells']
        search=record(raw,'query_search',meter);destroyed=record(raw,'destroyed',meter)
        assert tuple(f(summary,i) for i in range(27))==FAILED
        assert f(destroyed,'result')==1 and f(destroyed,'current_bytes')==0
        expected_state=dict(revision=46,TOTAL=59883,UA=2,P_spent=PF,loci=16,local_entries=577,next_rng=RNG)
        for state in (before,after):
            assert all(f(state,k)==expected for k,expected in expected_state.items())
        assert f(before,'W_spent')==W0 and f(after,'W_spent')==WF
        assert f(call,'work')==WF-W0 and f(call,'W_spent')==WF and f(call,'P_spent')==PF
        assert sum(f(call,k) for k in ('search_work','transfer_work','identity_work','rebase_work',
                   'compile_work','inventory_work','verification_work','control_work'))==f(call,'work')
        assert all(f(call,k)==0 for k in ('outcome','finished','adopted','published','cancelled','stale',
                                         'retired_ports','retired_contexts','transfer_work','identity_work','rebase_work','compile_work','inventory_work'))
        assert f(call,'error')==4 and f(call,'attempted')==f(call,'retained')==1
        assert f(call,'revision')==46 and f(call,'local_entries')==577
        assert f(search,'prefix_transactions')==6 and f(search,'bounds_completed')==5
        assert f(search,'stop')==5 and f(search,'stop_error')==4
        assert not f(search,'completed') and not f(search,'optimal') and not f(search,'improvements')
        mirror=failure['actual_query_report'];assert set(mirror)==set(call)
        for key,number in call.items():
            if isinstance(number,int):assert f(mirror,key)==f(call,key)
            else:assert mirror[key]==number
        request=admission['grant']['request']
        derived=(min(f(request,'work'),f(value,8),f(epoch,27)),min(f(value,9),f(epoch,28)),
                 min(f(value,10),f(epoch,29)),f(value,11),f(value,12),f(value,13),
                 f(request,'max_prefixes'),f(request,'max_extra_witnesses'))
        confirmed=policy['first_bound_policy']
        assert derived==tuple(f(confirmed,i) for i in range(8))
        # Every failure-record field is independently checked, without using
        # the inner witness/rank as outer query authority.
        q=(1,1)+derived+tuple(summary)
        assert len(q)==37 and tuple(f(q,i) for i in range(2))==(1,1)
        assert tuple(f(q,i) for i in range(10,15))==(1,0,1,0,WF-W0)
        assert tuple(f(q,i) for i in range(15,22))==(1,46,46,16,W0,WF,WF-W0)
        assert tuple(f(q,i) for i in range(22,26))==(59883,2,59883,2)
        assert not any(f(q,i) for i in range(26,30)) and f(q,30)==5 and not any(f(q,i) for i in range(31,37))
        assert f(q,10)>0 and f(q,11)+f(q,12)==f(q,10) and f(q,13)<=f(q,11)
        assert f(q,15)==f(q,10) and 0<f(q,16)<=f(q,17)<=f(value,1)
        assert f(q,18)<=f(epoch,30) and f(q,21)>0
        assert f(q,19)+f(q,21)==f(q,20)<=WF
        assert f(q,21)<=f(q,14)<=f(q,20) and f(q,14)-f(q,21)<=f(q,19)
        assert f(q,23)<=f(q,22) and f(q,25)<=f(q,24) and f(q,27)<=f(q,26)
        assert f(q,16)==f(q,17) and f(q,22)==f(q,24) and f(q,23)==f(q,25)
        changed=meter.clone(source_bytes)
        meter.encode(changed,8+10*8,WF);meter.encode(changed,sections[3][0]+3*8,WF)
        for i,number in enumerate(q):meter.encode(changed,sections[4][0]+8*i,number)
        body=len(changed)-24;checksum=meter.fnv(memoryview(changed)[:body])
        meter.encode(changed,body,body);meter.encode(changed,body+8,checksum)
        meter.replace(changed,body+16,b'L3LOCE2\0')
        assert len(changed)==len(source_bytes)
        # Exact unchanged regions, including outer acquisition outcome/stop,
        # every model value and all literal acquisition rows/history/RNG.
        allowed=((8+10*8,8),(sections[3][0]+3*8,8),(sections[4][0],296),(body,24))
        at=0;old_view=memoryview(source_bytes);new_view=memoryview(changed)
        for start,size in allowed:
            assert old_view[at:start]==new_view[at:start];at=start+size
        assert old_view[at:]==new_view[at:]
        frame(changed,meter)
        artifact_sha=meter.sha(changed)
        meter.write(temporary,changed)
        # No replace publication of the actual completed file.
        meter.ensure(2);os.link(temporary,output);published=True;meter.add('operations',1)
        os.unlink(temporary);meter.add('operations',1)
        readback=meter.read(output);assert meter.sha(readback)==artifact_sha
        assert memoryview(readback)==memoryview(changed)
        # Both forward and control execute this same additional read/hash and
        # literal comparison. Forward re-reads its published output; control
        # reads the forward output. Actual counters stay directly comparable.
        comparison=read_input(output if compare_path is None else compare_path,artifact_sha)
        assert memoryview(comparison)==memoryview(readback)
        result=snapshot('EXTERNAL_RECOVERY_WRITTEN_NATIVE_VALIDATION_REQUIRED')
        result.update(artifact_sha256=artifact_sha,artifact_bytes=len(changed),policy=list(derived),inputs=inputs)
        write_journal(directory/'recovery-cost.json',result)
        return result
    except BaseException as exc:
        cost=snapshot('STOP_EXTERNAL_RECOVERY_ACTUAL_PREFIX_DEBIT',repr(exc))
        try:write_journal(directory/'recovery-failure-cost.json',cost)
        except BaseException as journal_error:
            # A second ordinary evidence sink may retain the exact known prefix.
            # If both sinks fail, Root must treat cost persistence as UNKNOWN
            # and refuse any retry; this helper never resets or retries it.
            try:print(json.dumps(dict(recovery_cost=cost,journal_error=repr(journal_error),
                      retry='FORBIDDEN unless this exact prefix is retained; otherwise UNKNOWN')),file=sys.stderr,flush=True)
            except BaseException:pass
        raise
