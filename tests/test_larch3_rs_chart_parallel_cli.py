#!/usr/bin/env python3
"""Independent App351 authored parallel workflow. Root executes after source-first.
Only frozen public declarations, closed wire primitives and ordinary literal trees
supply expectations. The provider emits inert inputs, never a numerical answer.
"""
import argparse
import hashlib
import itertools
import json
import os
from pathlib import Path
import resource
import signal
import struct
import subprocess
import sys
import tempfile
import time
import unittest

MIB = 1 << 20
MAX64 = (1 << 64) - 1
WORK = 5294967296
LIMITS = ('--memory-bytes',str(64*MIB),'--aggregate-bytes',str(512*MIB),
          '--controller-bytes',str(32*MIB),'--score-bytes',str(16*MIB),
          '--output-bytes',str(16*MIB),'--merge-bytes',str(32*MIB),
          '--seed-bytes',str(16*MIB),'--working-bytes',str(16*MIB),
          '--max-node-site-work',str(WORK),'--tile-sites','4','--workers','4','--storage','chain')
CONTRACT = None
OPTIONS = None
ARTIFACTS = None

def no_core():
    resource.setrlimit(resource.RLIMIT_CORE,(0,0))

def interrupted(number,_frame):
    raise RuntimeError(f'interrupted by signal {number}')

def quote(x):
    return json.dumps(str(x))

def digest(path):
    value = Path(path).read_bytes()
    return dict(path=str(path),bytes=len(value),sha256=hashlib.sha256(value).hexdigest())

def fnv(data):
    value = 14695981039346656037
    for byte in data:
        value = ((value ^ byte) * 1099511628211) & MAX64
    return value

def fields(data):
    # The closed App304 primitive, retained here as an ordinary bounded decoder.
    at = 0
    def integer():
        nonlocal at
        value = shift = 0
        while True:
            assert at < len(data)
            byte = data[at];at += 1
            value |= (byte & 127) << shift
            if byte < 128:return value
            shift += 7
            assert shift < 70
    while at < len(data):
        tag = integer();number,kind = tag >> 3,tag & 7
        if kind == 0:value = integer()
        elif kind == 2:
            size = integer();assert size <= len(data)-at
            value = data[at:at+size];at += size
        elif kind in (1,5):
            size = 8 if kind == 1 else 4;assert size <= len(data)-at
            value = data[at:at+size];at += size
        else:raise AssertionError('unexpected native wire kind')
        yield number,value

def decode_native(data,expected_reference,expected_identity):
    names,edges = {},[]
    reference = identity = None
    for field,payload in fields(data):
        if field == 3:assert identity is None;identity = payload
        elif field == 4:assert reference is None;reference = payload
        elif field == 2:
            row = list(fields(payload));assert len(row)==len({k for k,_ in row})
            row = dict(row);assert row[1] not in names
            names[row[1]] = row.get(2,b'').decode('utf-8')
        elif field == 1:
            row,changes = {},[]
            for k,v in fields(payload):
                if k == 5:
                    mutation = dict(fields(v));assert all(s < 4 for s in mutation[3])
                    changes.append((mutation[1]-1,sum(1<<s for s in mutation[3])))
                else:row[k]=v
            edges.append((row[2],row[4],row.get(3,0),changes))
    assert reference == expected_reference and identity == expected_identity
    children,incoming = {},set()
    for parent,child,side,changes in edges:
        assert parent in names and child in names and parent!=child and child not in incoming
        assert len(changes)==len({s for s,_ in changes})
        assert all(0 <= s < len(reference) and 0 < m < 16 for s,m in changes)
        incoming.add(child);children.setdefault(parent,[]).append((side,child,changes))
    roots = set(names)-incoming;assert len(roots)==1
    ua, = roots
    assert not names[ua]
    masks,visited = {},set()
    def visit(node,state):
        assert node not in visited;visited.add(node)
        rows = sorted(children.get(node,[]))
        if not rows:
            assert names[node] and names[node] not in masks
            masks[names[node]] = tuple(state)
            return names[node]
        assert not names[node]
        assert [side for side,_,_ in rows] == ([0] if node==ua else [0,1])
        result = []
        for _,child,changes in rows:
            updated = list(state)
            for site,mask in changes:updated[site]=mask
            result.append(visit(child,updated))
        return result[0] if node==ua else tuple(result)
    tree = visit(ua,[1 << b'ACGT'.index(c) for c in reference])
    assert visited==set(names) and len(edges)+1==len(names)
    return tree,masks

def display(bits):
    roots = []
    for p in range(4):
        a,b,c = (f'scaffold-leaf-{3*p+k:03d}' for k in range(3))
        roots.append((a,(b,c)) if bits>>p&1 else ((a,b),c))
    return ((roots[0],roots[1]),(roots[2],roots[3]))

def root_costs(tree,masks,site):
    if isinstance(tree,str):
        return tuple(0 if masks[tree][site] >> state & 1 else 10**9 for state in range(4))
    left,right = (root_costs(child,masks,site) for child in tree)
    return tuple(min(left[k]+(k!=p) for k in range(4))+min(right[k]+(k!=p) for k in range(4)) for p in range(4))

def score(tree,masks,reference):
    total = ua = 0
    closed = []
    for s,r in enumerate(reference):
        row = root_costs(tree,masks,s);inside = min(row)
        value = min(row[k]+(k!=r) for k in range(4))
        assert value==inside+(row[r]!=inside)
        total += value;ua += row[r]!=inside;closed.append(value)
    return total,ua,tuple(closed)

class Literal:
    def __init__(self):
        spec = CONTRACT['fixture']
        pairs = ((0,1),(0,2),(0,3),(1,0),(1,2),(1,3),(2,0),(2,1))
        self.reference = tuple(a for a,b in pairs for _ in range(3))
        self.masks = {f'scaffold-leaf-{l:03d}':tuple(1 << ((b,b,a)[l%3] if s<2 else (a,b,b)[l%3]) for a,b in pairs for s in range(3)) for l in range(12)}
        self.identity = b'chart-parallel-literal24-v1'
        self.reference_bytes = bytes(b'ACGT'[r] for r in self.reference)
        assert list(self.reference)==spec['reference_states']
        assert [list(v) for v in self.masks.values()]==spec['masks']
        self.radices = (4,2,2,4,2,2)
        self.digits = tuple(itertools.product(*(range(r) for r in self.radices)))
        self.trees = tuple(display(sum((1-d[k])<<i for i,k in enumerate((1,2,4,5)))) for d in self.digits)
        cache = {t:score(t,self.masks,self.reference) for t in set(self.trees)}
        self.scores = tuple(cache[t] for t in self.trees)
        assert [list(s[:2]) for s in self.scores]==spec['whole_raw_scores']
        assert min((s[0],i) for i,s in enumerate(self.scores))==(104,51)
        assert score(display(15),self.masks,self.reference)[:2]==(112,16)
        self.rows = []
        upper,ua = 112,16
        path = []
        def visit(depth):
            nonlocal upper,ua
            for ordinal in range(self.radices[depth]):
                path.append(ordinal)
                if len(path)==6 and not any(path):path.pop();continue
                candidates = [i for i,d in enumerate(self.digits) if tuple(path)==d[:len(path)]]
                lower = sum(min(self.scores[i][2][s] for i in candidates) for s in range(24))
                exact = depth==5;pruned = lower>=upper;gain = exact and not pruned
                rank = 0
                for i,o in enumerate(path):rank=rank*self.radices[i]+o
                if gain:upper,ua = self.scores[candidates[0]][:2]
                row = dict(depth=depth+1,ordinal=ordinal,lower=lower,exact=exact,pruned=pruned,
                           after_total=upper,after_ua=ua,gain=gain,rank=rank)
                self.rows.append(row)
                if not pruned and not exact:visit(depth+1)
                path.pop()
        visit(0)
        assert len(self.rows)==22 and sum(r['pruned'] for r in self.rows)==13
        assert sum(r['exact'] for r in self.rows)==2 and sum(r['gain'] for r in self.rows)==1
        for a,b in zip(self.rows,spec['prefixes']):
            for k,v in a.items():assert v==b[k],(k,v,b[k])
        assert (upper,ua)==(104,8)

def load(path,name):
    return f'load(raw,{quote(path)});rs_fold_input({name},raw);drop(raw);'

def setup(paths):
    return (load(paths[0],'carrier')+load(paths[1],'donor')+
            'rs_part_bank_begin(bank,carrier,clade("scaffold-leaf-000",3),partitioned);'
            'rs_part_bank_add(bank,donor);rs_part_bank_add(bank,donor);rs_drop(carrier);rs_drop(donor);')

def begin(name='search',workers='4',prefixes=1000,witnesses=1):
    return f'rs_chart_begin_parallel({name},bank,3,6,{prefixes},{witnesses},{workers});'

def advance(quota=MAX64,workers='4',name='search'):
    return f'rs_chart_advance_parallel({name},{quota},{workers});'

def finish(path,name='search',output='winner'):
    return (f'rs_chart_finish({name},{output});rs_chart_drop({name});rs_score({output});'
            f'rs_checkpoint({output},{quote(path)});rs_drop({output});objects;')

def archive(path,expected):
    raw = Path(path).read_bytes()
    assert raw[:8]==b'L3CHART\0' and struct.unpack_from('<QQ',raw,8)==(1,7)
    assert raw[-8:]==b'L3CHEND\0' and struct.unpack_from('<QQ',raw,len(raw)-24)==(len(raw)-24,fnv(raw[:-24]))
    at,sections = 24,{}
    for tag in range(1,8):
        got,size = struct.unpack_from('<QQ',raw,at);assert got==tag and size<=len(raw)-24-at-16
        sections[tag] = raw[at+16:at+16+size];at+=16+size
    assert at==len(raw)-24
    assert len(sections[1])==18*8 and len(sections[2])==8*8
    config = struct.unpack('<18Q',sections[1]);controller = struct.unpack('<8Q',sections[2])
    assert controller==(1,int(expected['work']),int(expected['admission_work']),int(expected['advances']),
                        int(expected['prefixes_completed']),int(expected['next_depth']),int(expected['next_ordinal']),int(expected['retained_budget']))
    assert config[0]==WORK
    # Fixed v1 framing carries no runtime row/options/lease/thread section.
    assert len(sections)==7 and struct.unpack_from('<Q',sections[3])[0]==7
    return dict(raw=raw,work=controller[1],admission=controller[2],completed=controller[4],
                depth=controller[5],ordinal=controller[6],role=controller[7])

class ParallelCli(unittest.TestCase):
    children = 0
    def invoke(self,label,program=None,flags=(),expected=0,check=False,provider=False):
        type(self).children += 1
        folder = self.root/f'{self.children:02d}-{label}';folder.mkdir()
        if provider:
            command=[str(OPTIONS.provider),'--fixtures',str(self.inputs)]
        else:
            script=folder/'submission.larch';script.write_text(program,encoding='ascii')
            command=[str(OPTIONS.larch3),*LIMITS,*map(str,flags),'--script-mode','submission','--script',str(script)]
            if check:command.append('--check')
        (folder/'argv.json').write_text(json.dumps(command,indent=2)+'\n')
        (folder/'before-binary.json').write_text(json.dumps(digest(command[0]),indent=2)+'\n')
        (folder/'environment.json').write_text(json.dumps({k:os.environ.get(k) for k in
            ('ASAN_OPTIONS','UBSAN_OPTIONS','TSAN_OPTIONS','OGI_SANITIZER_EFFECTIVE','PATH')},indent=2)+'\n')
        out_path,err_path=folder/'stdout.bin',folder/'stderr.bin'
        child=None
        started=time.monotonic()
        try:
            with out_path.open('xb') as out,err_path.open('xb') as err:
                try:
                    child=subprocess.Popen(command,stdin=subprocess.DEVNULL,stdout=out,stderr=err,start_new_session=True,preexec_fn=no_core)
                    child.wait(timeout=90)
                finally:
                    blocked=signal.pthread_sigmask(signal.SIG_BLOCK,{signal.SIGINT,signal.SIGTERM})
                    try:
                        if child is not None and child.returncode is None:
                            try:os.killpg(child.pid,signal.SIGKILL)
                            except ProcessLookupError:pass
                            child.wait()
                    finally:signal.pthread_sigmask(signal.SIG_SETMASK,blocked)
        finally:
            (folder/'result.json').write_text(json.dumps(dict(returncode=None if child is None else child.returncode,
                                                           direct_child_reaped=child is not None and child.returncode is not None,
                                                           seconds=time.monotonic()-started),indent=2)+'\n')
        self.assertEqual(child.returncode,expected,(label,err_path.read_text(errors='replace')))
        actual=subprocess.CompletedProcess(command,child.returncode,out_path.read_text(errors='replace'),err_path.read_text(errors='replace'))
        print(f'chart_parallel_cli child={self.children} label={label} artifacts={folder}',flush=True)
        return actual

    @staticmethod
    def rows(actual,command):
        rows=[]
        for index,line in enumerate(actual.stdout.splitlines()):
            words=line.split()
            if not words or words[0]!=command:continue
            row={'_line':index}
            if len(words)>1 and '=' not in words[1]:row['_name']=words[1]
            for word in words[1:]:
                if '=' in word:
                    k,v=word.split('=',1);assert k not in row
                    row[k]=v
            rows.append(row)
        return rows

    def one(self,actual,command,name=None):
        rows=self.rows(actual,command)
        if name is not None:rows=[r for r in rows if r.get('_name')==name]
        self.assertEqual(len(rows),1,(command,name,rows))
        return rows[0]

    def values(self,row,**wanted):
        for k,v in wanted.items():self.assertEqual(row[k],str(v),(k,row,wanted))

    def empty(self,actual):
        self.assertEqual(actual.stderr,'',actual.stdout)
        self.values(self.rows(actual,'objects')[-1],graphs=0,folds=0,has_part_bank=0,private_owned_bytes=0,private_reserved_bytes=0)
        for row in self.rows(actual,'rs_chart_drop'):self.values(row,domain_current_bytes=0,query_current_bytes=0,published=0)

    def accounting(self,row):
        self.assertEqual(int(row['work']),int(row['admission_work'])+int(row['kernel_work']))
        self.assertEqual(int(row['kernel_work']),sum(int(row[k]) for k in ('initial_work','setup_work','control_work','restore_work','bound_work','witness_work')))
        self.assertLessEqual(int(row['work']),int(row['max_work']))
        self.assertGreater(int(row['admission_work']),0)
        self.assertLessEqual(int(row['domain_current_bytes']),self.controller_cap)
        self.assertLessEqual(int(row['query_current_bytes']),16*MIB)

    def progress(self,row,count,phase=None,stop=None):
        self.accounting(row)
        done=count==22
        if phase is None:phase='complete' if done else 'paused'
        if stop is None:stop='exhausted' if done else 'none'
        prior=self.literal.rows[:count]
        total,ua=(prior[-1]['after_total'],prior[-1]['after_ua']) if prior else (112,16)
        gains=sum(r['gain'] for r in prior)
        self.values(row,phase=phase,stop=stop,scope='coherent_finite_chart',
                    status='complete' if done else 'incomplete',outcome='complete' if done else 'retained_incomplete',
                    total=total,ua=ua,upper_bound=total,prefixes_completed=count,prefix_transactions=count,
                    dp_attempts=count,bounds_completed=count,pruned_prefixes=sum(r['pruned'] for r in prior),
                    exact_leaves_completed=sum(r['exact'] for r in prior),improvements=gains,
                    retained_budget=1+gains,retained=1,completed=int(done),optimal=int(done),
                    improved=int(bool(gains)),cancelled=0,stop_error=0,stop_offset=0,identity_skipped=0,
                    witness_attempts=gains,whole_scores_completed=gains,
                    lower_bound_available=1,lower_bound=104 if done else 96)
        if done:self.values(row,next_depth=0,next_ordinal=0,selected_derivation_available=1,selected_derivation=51)
        else:self.values(row,next_depth=self.literal.rows[count]['depth'],next_ordinal=self.literal.rows[count]['ordinal'])

    def runtime_pairs(self,actual):
        lines=actual.stdout.splitlines()
        result=[]
        for command in ('rs_chart_begin_parallel','rs_chart_advance_parallel'):
            for base in self.rows(actual,command):
                wanted=['phase','stop','status','outcome','scope',*CONTRACT['rows']['base_keys_in_order']]
                self.assertEqual([k for k in base if not k.startswith('_')],wanted)
                self.assertLess(base['_line']+1,len(lines))
                line=lines[base['_line']+1]
                self.assertTrue(line.startswith('rs_chart_parallel_runtime '+base['_name']+' '))
                runtime=self.rows(subprocess.CompletedProcess([],0,line+'\n',''),'rs_chart_parallel_runtime')[0]
                self.assertEqual([k for k in runtime if not k.startswith('_')],['scope','mode',*CONTRACT['rows']['runtime_keys_in_order']])
                self.values(runtime,scope='same_prefix_class_tiles',completed=1)
                self.assertIn(runtime['mode'],CONTRACT['rows']['mode'])
                self.assertEqual(runtime['mode']=='parallel',int(runtime['parallel_tiles'])>0)
                if int(runtime['submitted']):
                    self.values(runtime,failed=0,joined=1,drained=1)
                    self.assertEqual(runtime['submitted'],runtime['succeeded'])
                    self.assertGreater(int(runtime['joins']),0);self.assertGreater(int(runtime['drains']),0)
                self.assertLessEqual(int(runtime['runtime_stack_bytes']),int(runtime['runtime_control_bytes']))
                self.assertLessEqual(int(runtime['runtime_control_bytes']),self.controller_cap)
                self.assertLessEqual(int(runtime['scratch_peak_bytes']),16*MIB)
                result.append((command,base,runtime))
        self.assertEqual(len(result),len(self.rows(actual,'rs_chart_parallel_runtime')))
        previous={}
        for command,base,runtime in sorted(result,key=lambda item:item[1]['_line']):
            name=base['_name'];current=int(base['work'])
            if command=='rs_chart_begin_parallel' or name in previous:
                charged=current-previous.get(name,0)
                measured=sum(int(runtime[k]) for k in ('planning_work','kernel_work','reduction_work'))
                self.assertGreaterEqual(int(runtime['planning_work']),2*int(runtime['submitted']))
                measured+=int(runtime['parallel_tiles'])+int(runtime['serial_tiles'])
                self.assertLessEqual(measured,charged)
            previous[name]=current
        return result

    def scientific(self,actual,path,total,ua,bits):
        row=self.rows(actual,'rs_score')[-1]
        self.values(row,status='complete',completed=1,total=total,ua=ua,sites=24,classes=16,logical_leaves=12)
        expected=display(bits)
        tree,masks=decode_native(Path(path).read_bytes(),self.literal.reference_bytes,self.literal.identity)
        self.assertEqual((tree,masks),(expected,self.literal.masks))
        self.assertEqual(score(tree,masks,self.literal.reference)[:2],(total,ua))
        checkpoint=self.rows(actual,'rs_checkpoint')[-1]
        self.values(checkpoint,status='complete',completed=1,verified=1,published=1,total=total,ua=ua,
                    verified_total=total,verified_ua=ua,observations_compatible=1,compatibility_completed=1,
                    source_score_completed=1,reload_score_completed=1)
        self.assertEqual(list(Path(path).parent.glob(Path(path).name+'.tmp.*')),[])
    def test_bounded_workflow(self):
        self.root=ARTIFACTS
        self.inputs=self.root/'literal-inputs';self.inputs.mkdir()
        self.controller_cap=32*MIB
        self.literal=Literal()
        actual=self.invoke('inert-provider',provider=True)
        self.assertEqual(actual.stderr,'');self.assertIn('literal provider24sites16classes:PASS',actual.stdout)
        manifest=json.loads((self.inputs/'literal-inputs.json').read_bytes())
        self.assertEqual(manifest['leaf_count'],12);self.assertEqual(manifest['site_count'],24);self.assertEqual(manifest['class_count'],16)
        self.assertEqual(manifest['reference_states'],list(self.literal.reference))
        self.assertEqual(manifest['reference_identity'],self.literal.identity.decode())
        self.assertEqual(manifest['names'],list(self.literal.masks))
        self.assertEqual(manifest['masks'],[list(v) for v in self.literal.masks.values()])
        paths=self.inputs/'carrier.pb',self.inputs/'donor.pb'
        for path,bits in zip(paths,(15,0)):
            self.assertEqual(decode_native(path.read_bytes(),self.literal.reference_bytes,self.literal.identity),
                             (display(bits),self.literal.masks))
        input_before={p:digest(p) for p in (*paths,self.inputs/'literal-inputs.json')}
        bank=self.root/'paired.bank'
        archives={'serial1':self.root/'serial1.chart',0:self.root/'parallel0.chart',1:self.root/'parallel1.chart',7:self.root/'mixed7.chart'}
        old_owned=self.root/'old-onecall.pb'
        serial_owned=self.root/'serial-owned.pb'
        direct_owned=self.root/'parallel-owned.pb'
        program=setup(paths)+f'rs_part_bank_checkpoint(bank,{quote(bank)});'
        program+=('rs_chart_optimize(control,bank,3,6,1000,1);'
                  f'rs_checkpoint(control,{quote(old_owned)});rs_drop(control);'
                  'const one=4-3;const four=one*4;const low=1+2;const high=low*2;'
                  'rs_chart_begin_parallel(serial,bank,low,high,1000,1,one);'
                  +advance(1,'one','serial')+
                  f'rs_chart_checkpoint(serial,{quote(archives["serial1"])});'
                  +advance(MAX64,'one','serial')+finish(serial_owned,'serial','serial_result'))
        program+=(begin('search','four')+advance(0,'four')+
                  f'rs_chart_checkpoint(search,{quote(archives[0])});'
                  +advance(1,'four')+f'rs_chart_checkpoint(search,{quote(archives[1])});'
                  +advance(6,'one')+f'rs_chart_checkpoint(search,{quote(archives[7])});'
                  'rs_part_bank_retire(bank);rs_chart_status(search);'
                  +advance(MAX64,'four')+advance(1,'four')+finish(direct_owned))
        direct=self.invoke('direct-old-serial-parallel-four-boundaries',program)
        self.empty(direct)
        pairs=self.runtime_pairs(direct)
        self.assertEqual(len(pairs),9)
        main_begin=self.one(direct,'rs_chart_begin_parallel','search')
        serial_begin=self.one(direct,'rs_chart_begin_parallel','serial')
        self.progress(main_begin,0);self.progress(serial_begin,0)
        self.assertEqual(int(main_begin['max_work']),WORK)
        for command,base,runtime in pairs:
            if base['_name']=='serial':
                self.values(runtime,workers_requested=1,parallel_tiles=0,submitted=0,planning_work=0,runtime_control_bytes=0,runtime_stack_bytes=0)
            elif command=='rs_chart_begin_parallel':
                self.values(runtime,workers_requested=4,workers_used=4,lanes_peak=4)
                self.assertGreater(int(runtime['parallel_tiles']),0)
                self.assertGreater(int(runtime['runtime_control_bytes']),int(runtime['runtime_stack_bytes']))
        serial_steps=self.rows(direct,'rs_chart_advance_parallel')
        serial_steps=[r for r in serial_steps if r['_name']=='serial']
        self.assertEqual(len(serial_steps),2)
        self.progress(serial_steps[0],1);self.progress(serial_steps[1],22)
        main_steps=[r for r in self.rows(direct,'rs_chart_advance_parallel') if r['_name']=='search']
        self.assertEqual(len(main_steps),5)
        for row,count in zip(main_steps,(0,1,7,22,22)):self.progress(row,count)
        self.assertEqual([int(r['advances']) for r in serial_steps],[1,2])
        self.assertEqual([int(r['advances']) for r in main_steps],[0,1,2,3,3])
        self.assertEqual(main_steps[0]['advances'],'0')
        for key in ('work','admission_work','prefixes_completed','next_depth','next_ordinal','retained_budget'):
            self.assertEqual(main_steps[0][key],main_begin[key],key)
        statuses=self.rows(direct,'rs_chart_status')
        self.assertEqual(len(statuses),1);self.progress(statuses[0],7);self.values(statuses[0],bank_current=0)
        main_runtime=[r for command,b,r in pairs if command=='rs_chart_advance_parallel' and b['_name']=='search']
        self.values(main_runtime[0],mode='passive',submitted=0,parallel_tiles=0,planning_work=0,kernel_work=0,reduction_work=0)
        self.values(main_runtime[-1],mode='passive',submitted=0,parallel_tiles=0,planning_work=0,kernel_work=0,reduction_work=0)
        self.values(main_runtime[1],mode='parallel',workers_requested=4,workers_used=4,lanes_peak=4)
        self.values(main_runtime[2],mode='serial',workers_requested=1,parallel_tiles=0,submitted=0)
        old=self.one(direct,'rs_chart_optimize')
        self.values(old,total=104,ua=8,completed=1,optimal=1,selected_derivation=51,
                    prefix_transactions=22,pruned_prefixes=13,exact_leaves_completed=2,improvements=1)
        for path in (old_owned,serial_owned,direct_owned):
            tree,masks=decode_native(path.read_bytes(),self.literal.reference_bytes,self.literal.identity)
            self.assertEqual((tree,masks),(display(0),self.literal.masks))
            self.assertEqual(score(tree,masks,self.literal.reference)[:2],(104,8))
        self.scientific(direct,direct_owned,104,8,0)
        final=self.one(direct,'rs_chart_finish','search')
        self.progress(final,22,phase='finished')
        self.values(final,published=1,bank_current=0)
        self.assertLessEqual(int(final['domain_current_bytes']),32*MIB)
        self.assertLessEqual(int(final['query_current_bytes']),16*MIB)
        saved_rows={'serial1':serial_steps[0],0:main_begin,1:main_steps[1],7:main_steps[2]}
        saved={n:archive(path,saved_rows[n]) for n,path in archives.items()}
        before_archive={p:digest(p) for p in (bank,*archives.values())}
        # Matching old BANK and chart restore in independent fresh processes.
        for key,workers in (('serial1',4),(0,1),(1,4),(7,4)):
            owned=self.root/f'restored-{key}-w{workers}.pb'
            restore=(f'rs_part_bank_restore(bank,{quote(bank)});'
                     f'rs_chart_restore(search,bank,{quote(archives[key])});rs_chart_status(search);'
                     'rs_part_bank_retire(bank);'+advance(MAX64,str(workers))+finish(owned))
            actual=self.invoke(f'fresh-restore-{key}-worker{workers}',restore)
            self.empty(actual)
            status=self.one(actual,'rs_chart_status')
            self.progress(status,saved[key]['completed'])
            self.values(status,work=saved[key]['work'],admission_work=saved[key]['admission'],
                        next_depth=saved[key]['depth'],next_ordinal=saved[key]['ordinal'],retained_budget=saved[key]['role'])
            persistence=self.one(actual,'rs_chart_restore')
            self.values(persistence,persistence_completed=1,restored=1,snapshot_matched=1,integrity_checked=1,
                        search_work=saved[key]['work'],search_max_work=WORK,admission_work=saved[key]['admission'],
                        saved_domain_limit_bytes=32*MIB,saved_query_limit_bytes=16*MIB,
                        primary_limit_bytes=16*MIB,alternate_limit_bytes=16*MIB)
            self.assertEqual(int(persistence['work']),sum(int(persistence[k]) for k in
                                                       ('io_work','identity_work','structure_work','rebuild_work','verification_work')))
            pair,=self.runtime_pairs(actual)
            self.values(pair[2],workers_requested=workers)
            self.assertEqual(pair[2]['mode'],'parallel' if workers>1 else 'serial')
            self.progress(pair[1],22)
            self.assertGreaterEqual(int(pair[1]['work']),saved[key]['work'])
            self.scientific(actual,owned,104,8,0)
        reloaded=self.invoke('owned-only-fresh-reload',load(direct_owned,'again')+'rs_score(again);rs_drop(again);objects;')
        self.empty(reloaded)
        self.values(self.one(reloaded,'rs_score'),total=104,ua=8,sites=24,classes=16,logical_leaves=12,completed=1)
        # Total hard-prefix and witness caps are independent of per-call quotas.
        for label,prefixes,witnesses,done,started,stop in (
                ('prefix-limit',7,1,7,7,'prefix_limit'),
                ('witness-limit',1000,0,9,10,'witness_limit')):
            owned=self.root/(label+'.pb')
            actual=self.invoke(label,setup(paths)+begin(prefixes=prefixes,witnesses=witnesses)+
                               'rs_part_bank_retire(bank);'+advance()+finish(owned))
            self.empty(actual);pairs=self.runtime_pairs(actual)
            row=self.one(actual,'rs_chart_finish')
            self.accounting(row)
            self.values(row,phase='finished',stop=stop,status='incomplete',completed=0,optimal=0,
                        max_prefixes=prefixes,max_extra_witnesses=witnesses,prefixes_completed=done,
                        prefix_transactions=started,total=112,ua=16,improvements=0,retained_budget=1)
            self.assertTrue(any(int(x['parallel_tiles']) for _,_,x in pairs))
            self.scientific(actual,owned,112,16,15)
        # One fixed public-accounting cap; it is not a threshold search.
        cap=int(main_begin['work'])+1
        owned=self.root/'work-stop.pb'
        actual=self.invoke('fixed-planning-work-stop',setup(paths)+begin()+'rs_part_bank_retire(bank);'+advance()+finish(owned),
                           flags=('--max-node-site-work',cap))
        self.empty(actual)
        runtime=self.runtime_pairs(actual)[-1][2]
        self.values(runtime,mode='serial',parallel_tiles=0,submitted=0,completed=1)
        row=self.one(actual,'rs_chart_finish')
        self.values(row,phase='finished',stop='resource_limit',completed=0,optimal=0,total=112,ua=16,max_work=cap)
        self.assertLessEqual(int(row['work']),cap)
        self.assertLessEqual(int(row['prefixes_completed']),22)
        self.scientific(actual,owned,112,16,15)
        # Full ownership charge, including stacks, must fit the temporary holder.
        self.controller_cap=MIB
        owned=self.root/'controller-nofit.pb'
        actual=self.invoke('controller-stack-holder-nofit',setup(paths)+begin()+'rs_part_bank_retire(bank);'+advance()+finish(owned),
                           flags=('--controller-bytes',MIB))
        self.empty(actual)
        for _,base,runtime in self.runtime_pairs(actual):
            self.values(runtime,mode='serial',workers_requested=4,serial_fallback=1,
                        parallel_tiles=0,submitted=0,runtime_control_bytes=0,runtime_stack_bytes=0)
            self.assertGreater(int(runtime['kernel_work']),0);self.assertGreater(int(runtime['reduction_work']),0)
        self.scientific(actual,owned,104,8,0)
        self.controller_cap=32*MIB
        # Begin cannot fit the full controller LIMIT; BANK retirement makes it fit for advance.
        aggregate=int(serial_begin['reserved_bytes'])+1
        owned=self.root/'aggregate-nofit.pb'
        actual=self.invoke('aggregate-complete-holder-nofit',setup(paths)+begin()+'rs_part_bank_retire(bank);'+advance()+finish(owned),
                           flags=('--aggregate-bytes',aggregate))
        self.empty(actual)
        pairs=self.runtime_pairs(actual)
        self.assertEqual([x[0] for x in pairs],['rs_chart_begin_parallel','rs_chart_advance_parallel'])
        self.values(pairs[0][2],mode='serial',workers_requested=4,serial_fallback=1,parallel_tiles=0,submitted=0)
        self.values(pairs[1][2],mode='parallel',workers_requested=4,workers_used=4,lanes_peak=4,serial_fallback=0)
        self.assertGreater(int(pairs[1][2]['parallel_tiles']),0)
        self.assertGreater(int(pairs[0][1]['reserved_bytes'])+self.controller_cap,aggregate)
        self.assertLessEqual(int(pairs[1][1]['reserved_bytes'])+self.controller_cap,aggregate)
        for _,base,runtime in pairs:
            self.assertLessEqual(int(base['reserved_bytes']),aggregate)
        self.scientific(actual,owned,104,8,0)
        # Positive output/score caps may deny an earlier runtime prerequisite.
        # Controller0 is a usage boundary with no application execution.
        for label,flag in (('output',('--output-bytes',1)),('domain',('--controller-bytes',0)),('score',('--score-bytes',1))):
            absent=self.root/f'forbidden-{label}.pb'
            actual=self.invoke('resource-'+label,setup(paths)+begin()+advance()+finish(absent),flags=flag,expected=2 if label=='domain' else 1)
            self.assertFalse(absent.exists())
            if label=='domain':
                self.assertEqual(actual.stdout,'')
                self.assertIn('usage: larch3',actual.stderr)
                self.assertNotIn('committed_commands=',actual.stderr)
            else:self.assertIn('committed_commands=',actual.stderr)
            self.assertNotIn('ownership imbalance',actual.stderr)
            self.assertNotIn('AddressSanitizer',actual.stderr)
            self.assertNotIn('runtime error:',actual.stderr)
        for workers in ('0','65','-1'):
            actual=self.invoke('invalid-workers-'+workers.replace('-','minus'),
                               setup(paths)+begin(workers=workers)+advance(),expected=1)
            self.assertEqual(actual.stdout,'')
            self.assertIn('committed_commands=0;',actual.stderr)
            self.assertEqual(self.rows(actual,'rs_chart_parallel_runtime'),[])
        grammar=('const low=1+2;const high=low*2;const workers=4;'
                 'rs_chart_begin_parallel(search,bank,low,high,1000,1,workers);'
                 'rs_chart_advance_parallel(search,1+2,workers);'
                 'rs_chart_advance_parallel(search,0,64);')
        actual=self.invoke('check-new-two-forms',grammar,check=True)
        self.assertEqual(actual.stderr,'');self.assertEqual(actual.stdout,'')
        self.assertEqual(self.rows(actual,'rs_chart_parallel_runtime'),[])
        actual=self.invoke('late-invalid-submission-atomicity','help;'+setup(paths)+begin()+advance(workers='0'),expected=1)
        self.assertEqual(actual.stdout,'');self.assertIn('committed_commands=0;',actual.stderr)
        owned=self.root/'once-owned.pb'
        actual=self.invoke('both-new-forms-commit-once',setup(paths)+begin()+advance(0,'1')+
                           'rs_part_bank_retire(bank);rs_chart_status(search);'+finish(owned))
        self.empty(actual)
        pairs=self.runtime_pairs(actual)
        self.assertEqual(len(pairs),2)
        self.assertEqual(len(self.rows(actual,'rs_chart_begin_parallel')),1)
        self.assertEqual(len(self.rows(actual,'rs_chart_advance_parallel')),1)
        self.progress(self.one(actual,'rs_chart_status'),0)
        self.values(self.one(actual,'rs_chart_status'),advances=0)
        self.values(pairs[-1][2],mode='passive',submitted=0,planning_work=0,kernel_work=0,reduction_work=0)
        self.scientific(actual,owned,112,16,15)
        self.assertEqual(self.children,21)
        for path,before in {**input_before,**before_archive}.items():self.assertEqual(digest(path),before)
        (self.root/'result-summary.json').write_text(json.dumps(dict(children=self.children,
            literal_leaves=12,literal_sites=24,literal_classes=16,ordinary_raw_wholes=256,
            exact_terminal_leaves=2,verified_gain_leaves=1,workers=[1,4],saved_boundaries=['serial1',0,1,7],
            new_forms=2,actual_parallel_rows=True,old_v1_archives_held=True,
            limit='No injected midtile cancellation/partial submission; no private hooks/timing authority.'),indent=2)+'\n')

if __name__ == '__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('--larch3',type=Path,required=True)
    parser.add_argument('--provider',type=Path,required=True)
    parser.add_argument('--artifacts',type=Path)
    OPTIONS,remaining=parser.parse_known_args()
    OPTIONS.larch3=OPTIONS.larch3.resolve(strict=True)
    OPTIONS.provider=OPTIONS.provider.resolve(strict=True)
    CONTRACT=json.loads(Path(__file__).with_name('rs_chart_parallel_public_contract.json').read_bytes())
    if OPTIONS.artifacts:
        OPTIONS.artifacts.mkdir(parents=True,exist_ok=True)
    ARTIFACTS=Path(tempfile.mkdtemp(prefix='ogi-chart-parallel-cli-',dir=OPTIONS.artifacts))
    for number in (signal.SIGTERM,signal.SIGINT):signal.signal(number,interrupted)
    print('chart_parallel_cli retained_artifacts='+str(ARTIFACTS),flush=True)
    unittest.main(argv=[sys.argv[0],*remaining])
