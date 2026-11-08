#!/usr/bin/env python3
"""Root-only drained real acquisition and independent legacy/compact comparison.

Authoring this program does not execute any production command or verifier.
Root reviews/freezes it and supplies the unchanged-closure audit before running.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import resource
import signal
import struct
import subprocess
import time

MIB=1<<20
MAX64=(1<<64)-1
WORK=300000000000
OLD=Path('/home/ogi-agent/github/ogi-phylo-results/campaign328-larch360.xkeeyumq')
PROTECTED=OLD/'startmat-protected-retry2'
PAYLOADS=(
    ('bank-frame-0.pb','af3545d78e25eea5d26a354c0245c80308e4083b0e1a33da2cb4592b2a797524'),
    ('bank-frame-1.pb','0ece8d0bc62e53d6a4de19adabe3e85113a775f19f57453d2dad5fadc4a81d66'),
    ('bank-frame-2.pb','41746d5f5d0fa3d168339cff5f86448823bf97ec2034adaf13ea160a453b7aa4'))

def digest(path):
    h=hashlib.sha256();n=0
    with Path(path).open('rb') as f:
        while True:
            b=f.read(MIB)
            if not b:break
            h.update(b);n+=len(b)
    return dict(path=str(path),bytes=n,sha256=h.hexdigest())

def dump(path,value):Path(path).write_text(json.dumps(value,indent=2)+'\n')

class Reader:
    def __init__(self,path,offset=0,length=None):
        self.file=Path(path).open('rb');self.file.seek(offset);self.left=length
    def raw(self,n):
        assert n>=0 and (self.left is None or n<=self.left)
        b=self.file.read(n);assert len(b)==n
        if self.left is not None:self.left-=n
        return b
    def word(self):return struct.unpack('<Q',self.raw(8))[0]
    def blob(self):return self.raw(self.word())
    def done(self):assert self.left==0;self.file.close()

def sections(path,version):
    size=Path(path).stat().st_size;r=Reader(path,0,size)
    assert r.raw(8)==f'L3CCBL{version}\0'.encode()
    assert (r.word(),r.word(),r.word())==(version,1,4)
    out=[]
    for tag in range(1,5):
        assert r.word()==tag;n=r.word();assert n<=r.left-24
        out.append((size-r.left,n));r.file.seek(n,1);r.left-=n
    assert r.left==24 and r.word()==size-24
    checksum=r.word();assert r.raw(8)==f'L3CCBE{version}\0'.encode();r.done()
    return out,checksum

def compare_section(a,a_section,b,b_section):
    assert a_section[1]==b_section[1]
    x=Reader(a,*a_section);y=Reader(b,*b_section)
    while x.left:
        n=min(MIB,x.left);assert x.raw(n)==y.raw(n)
    x.done();y.done()

def exact_compact_comparison(old,new):
    """Compare every original legacy byte outside masks and every full mask.

    Reads one 33,039-leaf class at a time; masks come from the independently
    preserved v1 wire, never a compact decode or hash-only scientific proxy.
    """
    old_sections,_=sections(old,1);new_sections,expected_checksum=sections(new,2)
    h=14695981039346656037;remaining=Path(new).stat().st_size-24
    with Path(new).open('rb') as checked:
        while remaining:
            chunk=checked.read(min(MIB,remaining));assert chunk
            for byte in chunk:h=((h^byte)*1099511628211)&MAX64
            remaining-=len(chunk)
    assert h==expected_checksum
    assert all(n<=64*MIB for _,n in new_sections)
    for tag in (0,2,3):compare_section(old,old_sections[tag],new,new_sections[tag])
    a=Reader(old,*old_sections[1]);b=Reader(new,*new_sections[1])
    def equal_word():
        x=a.word();assert x==b.word();return x
    roster=equal_word();assert roster==3
    aliases=tuple(equal_word() for _ in range(roster));assert aliases==(0,1,2)
    leaves,sites,classes=(equal_word() for _ in range(3));assert (leaves,sites,classes)==(33039,29903,14966)
    assert a.blob()==b.blob()
    names=[]
    for _ in range(leaves):
        x=a.blob();assert x==b.blob() and x;names.append(x)
    assert len(set(names))==leaves
    assert a.raw(sites)==b.raw(sites)
    assert a.raw(sites*8)==b.raw(sites*8)
    modes=[0,0,0]
    total_blocks=0;mask_bytes=0
    for _ in range(classes):
        representative,weight,ref=(equal_word() for _ in range(3))
        assert 1<=representative<=sites and weight>0 and ref<4
        full=a.raw(leaves);assert all(0<x<16 for x in full)
        for first in range(0,leaves,64):
            window=full[first:first+64];deviations=[(i,m) for i,m in enumerate(window) if m!=1<<ref]
            if not deviations:expected=b'\0';mode=0
            elif 2+2*len(deviations)<1+len(window):
                expected=bytes((1,len(deviations)))+bytes(c for pair in deviations for c in pair);mode=1
            else:expected=b'\2'+window;mode=2
            assert b.raw(len(expected))==expected
            modes[mode]+=1;total_blocks+=1;mask_bytes+=len(expected)
    # Complete per-source topology records, node IDs, root, children and aliases
    # remain byte-exact after every original observation has been compared.
    assert a.left==b.left
    while a.left:
        n=min(MIB,a.left);assert a.raw(n)==b.raw(n)
    a.done();b.done()
    return dict(leaves=leaves,sites=sites,classes=classes,roster=roster,aliases=aliases,
                blocks=total_blocks,modes=modes,encoded_mask_bytes=mask_bytes,
                legacy_identity_bytes=old_sections[1][1],compact_identity_bytes=new_sections[1][1],
                all_nonmask_sections_equal=True,full_masks_compared=leaves*classes)

def bounded_child():
    resource.setrlimit(resource.RLIMIT_CORE,(0,0))
    resource.setrlimit(resource.RLIMIT_AS,(16<<30,16<<30))

def run(root,label,argv,source=None):
    started=time.monotonic();before=resource.getrusage(resource.RUSAGE_CHILDREN)
    process=subprocess.Popen(argv,stdin=subprocess.PIPE if source is not None else subprocess.DEVNULL,
                             stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True,
                             start_new_session=True,preexec_fn=bounded_child)
    try:stdout,stderr=process.communicate(source,timeout=1800)
    except BaseException:
        os.killpg(process.pid,signal.SIGKILL);process.communicate();raise
    after=resource.getrusage(resource.RUSAGE_CHILDREN)
    (root/f'{label}.stdout').write_text(stdout);(root/f'{label}.stderr').write_text(stderr)
    journal=dict(label=label,argv=list(map(str,argv)),exit_code=process.returncode,
                 wall_seconds=time.monotonic()-started,
                 user_seconds=after.ru_utime-before.ru_utime,system_seconds=after.ru_stime-before.ru_stime,
                 child_peak_rss_kib=after.ru_maxrss,peak_scope='nonadditive child maximum; not kernel RSS',
                 stdout=digest(root/f'{label}.stdout'),stderr=digest(root/f'{label}.stderr'))
    dump(root/f'{label}.json',journal)
    assert process.returncode==0 and not stderr,(label,stdout,stderr)
    return stdout,journal

def json_rows(output):return [json.loads(line) for line in output.splitlines() if line.startswith('{')]
def score_rows(output):
    return [dict(item.split('=',1) for item in line.split() if '=' in item)
            for line in output.splitlines() if line.startswith('rs_score ')]

def fresh_authored_score_run(root,larch3,restored_output):
    """Run only the fresh CLI score/footer block in a supplied journal directory."""
    root=Path(root);restored_output=Path(restored_output)
    assert root.is_dir() and not (root/'fresh-explicit-work.larch').exists()
    payload_paths=(restored_output,PROTECTED/'bank-frame-1.pb',PROTECTED/'bank-frame-2.pb')
    for path,(_,expected) in zip(payload_paths,PAYLOADS):
        assert digest(path)['sha256']==expected
    flags=('--workers','1','--storage','chain','--memory-bytes',str(2<<30),
           '--parser-bytes',str(16*MIB),'--aggregate-bytes',str(16<<30),
           '--score-bytes',str(1<<30),'--output-bytes',str(1<<30),
           '--working-bytes',str(512*MIB),'--controller-bytes',str(512*MIB),
           '--merge-bytes',str(512*MIB),'--seed-bytes',str(512*MIB),
           '--max-input-bytes',str(1<<30),'--max-search-nodes','100000',
           '--max-search-leaves','40000','--max-active-sites','1000000',
           '--tile-sites','64','--max-node-site-work',str(WORK))
    script='const explicit_work=300000000000;objects;'
    for filename in payload_paths:
        script+=f'load(raw,{json.dumps(str(filename))});rs_fold_input(frame,raw);drop(raw);objects;'
        script+='rs_score(frame,explicit_work);rs_drop(frame);objects;'
    script+='objects;';(root/'fresh-explicit-work.larch').write_text(script+'\n')
    out,journal=run(root,'fresh-authored-explicit-work',[str(larch3),*flags],script)
    scored=score_rows(out);assert len(scored)==3
    for row in scored:
        assert tuple(int(row[k]) for k in ('total','ua','classes','sites','logical_leaves'))==(59918,2,14966,29903,33039)
        assert row['status']=='complete' and int(row['requested_work'])==int(row['effective_work'])==WORK
        assert int(row['score_work'])>100000000 and row['score_current_bytes']=='0'
    inventories=[dict(t.split('=',1) for t in l.split() if '=' in t) for l in out.splitlines() if l.startswith('objects ')]
    assert len(inventories)==8
    assert [(int(r['graphs']),int(r['folds'])) for r in inventories]==[(0,0)]+[(0,1),(0,0)]*3+[(0,0)]
    budget_fields=('main_owned_bytes','main_reserved_bytes','owned_bytes','reserved_bytes')
    baseline={key:int(inventories[0][key]) for key in budget_fields}
    payload_zero_fields=('graphs','folds','has_run','has_part_bank','private_owned_bytes',
                         'private_reserved_bytes','run_owned_bytes','run_reserved_bytes')
    for index in (0,2,4,6,7):
        row=inventories[index]
        assert all(int(row[key])==0 for key in payload_zero_fields)
        assert all(int(row[key])==value for key,value in baseline.items())
    return dict(scores=scored,journal=journal,live_workspace_baseline=baseline,
                payload_owners_drained=True,live_workspace_baseline_restored=True,
                raw_retired_before_each_score=True)

def main():
    p=argparse.ArgumentParser();p.add_argument('--adapter',type=Path,required=True)
    p.add_argument('--larch3',type=Path,required=True);p.add_argument('--output',type=Path,required=True)
    p.add_argument('--closure-proof',type=Path,required=True)
    args=p.parse_args();root=args.output;root.mkdir(parents=True,exist_ok=False)
    proof=json.loads(args.closure_proof.read_text())
    assert proof['same_original_input_closure']
    if proof['status']=='PASS_UNCHANGED_PINNED_ACTUAL_CLOSURE':
        assert proof['same_scientific_verifier_closure']
    elif proof['status']=='PASS_FRESH_CURRENT_PINNED_ACTUAL_CLOSURE':
        assert proof['fresh_current_scientific_verification']
        fresh=proof['fresh_payloads']
        assert isinstance(fresh,list) and len(fresh)==3
        assert {row['sha256'] for row in fresh}=={sha for _,sha in PAYLOADS}
        for row in fresh:
            assert row['original_observations']['status']=='PASS'
            sankoff=row['independent_sankoff']
            assert sankoff['status']=='PASS' and sankoff['score']==59918 and sankoff['ua']==2
    else:raise AssertionError('unqualified actual scientific closure')
    # Every proof entry is an actual full path/hash, including original data,
    # verifier sources/binaries, and the retained C328 result/evidence journals.
    assert proof['files'] and all(digest(row['path'])['sha256']==row['sha256'] for row in proof['files'])
    prior=json.loads((OLD/'science-result.json').read_text());assert prior['science_gates_complete']
    assert digest(OLD/'science-result.json')['sha256']==proof['c328_science_result_sha256']
    payloads=[]
    for filename,expected in PAYLOADS:
        item=digest(PROTECTED/filename);assert item['sha256']==expected;payloads.append(item)
    for row in prior['payloads']['verification']:
        assert row['sha256'] in {h for _,h in PAYLOADS}
        assert 'PASS' in row['original_observations']['status']
        assert row['independent_sankoff']['status']=='FRESH_CURRENT_CLOSURE_PASS'
        assert row['independent_sankoff']['result']['verified']=='exact_fitch_sankoff'
        assert (int(row['independent_sankoff']['result']['score']),int(row['independent_sankoff']['result']['ua_score']))==(59918,2)
    bank=PROTECTED/'final.bank';legacy=PROTECTED/'final.builder';carrier=PROTECTED/'bank-frame-0.pb'
    before={str(x):digest(x) for x in (bank,legacy,carrier)}
    dump(root/'input-pins.json',dict(inputs=before,payloads=payloads,closure_proof=digest(args.closure_proof),
                                   adapter=digest(args.adapter),larch3=digest(args.larch3)))
    compact=root/'compact.builder';first_output=root/'converted-owned.pb'
    out,_=run(root,'convert-v1',[str(args.adapter),'convert-v1',str(bank),str(legacy),str(carrier),str(compact),str(first_output)])
    conversion=json_rows(out);wire=exact_compact_comparison(legacy,compact);dump(root/'exact-wire-comparison.json',wire)
    resave=root/'resaved.builder';restored_output=root/'restored-owned.pb'
    out,_=run(root,'fresh-restore-v2',[str(args.adapter),'restore-v2',str(bank),str(compact),str(carrier),str(resave),str(restored_output)])
    restore=json_rows(out);assert digest(compact)['sha256']==digest(resave)['sha256']
    for output in (first_output,restored_output):
        # A distinct output needs BOTH fresh original-observation and Sankoff
        # runs. Do not silently reuse score/topology or proceed past this stop.
        actual=digest(output)
        if actual['sha256']!=PAYLOADS[0][1]:
            dump(root/'distinct-payload-needs-both-verifiers.json',actual)
            raise AssertionError('new biological payload requires both independent scientific verifiers')
    for run_rows in (conversion,restore):
        phase={row['phase']:row for row in run_rows if row['phase']!='port'}
        assert phase['bank_restore']['version']==3 and phase['bank_restore']['donors']==2
        roster=phase['exact_roster_PLAN'];assert tuple(roster[k] for k in ('donors','ports','mandatory','optional'))==(2,3,2,1)
        ports=[r for r in run_rows if r['phase']=='port']
        assert tuple(r['preorder'] for r in ports)==(592,593,598)
        assert tuple(r['leaves'] for r in ports)==(13,12,3)
        assert phase['finite_query']['completed'] and phase['finite_query']['prefixes']==0
        assert (phase['finite_query']['total'],phase['finite_query']['ua'])==(59918,2)
        checkpoint=phase['owned_checkpoint'];assert checkpoint['verified']
        assert tuple(checkpoint[k] for k in ('total','ua','reload_total','reload_ua','classes'))==(59918,2,59918,2,14966)
        assert phase['payloads_retired']['main_current_bytes']==phase['workspace_destroyed']['main_current_bytes']==0
    cli=fresh_authored_score_run(root,args.larch3,restored_output)
    assert all(digest(path)==value for path,value in before.items())
    dump(root/'result.json',dict(status='PASS',full_geometry=[33039,29903,14966],total=59918,ua=2,
         wire=wire,payloads=payloads,compact=digest(compact),restored=digest(restored_output),
         full_actual_roster_and_PLAN=True,default_section_limit=64*MIB,explicit_WORK=WORK,
         authored_fresh_payloads=3,raw_retired_before_each_score=cli['raw_retired_before_each_score'],
         payload_owners_drained=cli['payload_owners_drained'],
         live_workspace_baseline_restored=cli['live_workspace_baseline_restored'],
         live_workspace_baseline=cli['live_workspace_baseline'],
         evidence_reuse='Exact full bytes plus supplied pinned actual closure audit',scientific_closure_status=proof['status'],
         scope='Exact persistence and actual full-pattern authored scoring; no optimizer/new gain/global convergence claim'))

if __name__=='__main__':main()
