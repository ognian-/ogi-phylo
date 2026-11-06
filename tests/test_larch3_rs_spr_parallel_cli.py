#!/usr/bin/env python3
"""Independent App352 authored SPR/descent parallel workflows.

Frozen public declarations, immutable closed wire primitives and ordinary
literal whole trees supply expectations. ROOT installs/runs after source-first.
Author verification is HOST text/AST/hash only; no helper or science executes.
"""
import argparse
import hashlib
import importlib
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
MAX64 = (1 << 64)-1
WORK = 1000000000
LIMITS = ('--memory-bytes',str(64*MIB),'--aggregate-bytes',str(512*MIB),
          '--controller-bytes',str(32*MIB),'--score-bytes',str(16*MIB),
          '--output-bytes',str(16*MIB),'--merge-bytes',str(32*MIB),
          '--seed-bytes',str(16*MIB),'--working-bytes',str(16*MIB),
          '--max-node-site-work',str(WORK),'--tile-sites','4','--workers','1','--storage','chain')
CALL_PLAN = {'old_serial_and_explicit_max1':1,'two_lanes':1,'four_cold_warm':1,
             'uneven_five_and_scalar_tail':1,'crossworker_prefix_producer':1,
             'fresh_crossworker_restore':4,'fresh_owned_only':1,
             'fixed_WORK_stop':2,'runtime_controller_nofit':1,'aggregate_call_scope':1,
             'resource_usage_prefixes':3,'semantic_worker_domains':6,
             'silent_check':1,'both_forms_once_commit':1,'late_malformed':1}
EXPECTED_CHILDREN = 26
EXECUTION_FIELDS = ('attempted','prepared','completed','cancelled','serial_fallback',
                    'workers_requested','workers_used','lanes_peak','parallel_tiles','serial_tiles',
                    'serial_tail_tiles','submitted','succeeded','failed','peak_active_jobs',
                    'planning_work','kernel_work','reduction_work','scratch_peak_bytes',
                    'runtime_control_bytes','runtime_stack_bytes','joins','drains','joined','drained','total_ns')
BOOL_FIELDS = {'attempted','prepared','completed','cancelled','serial_fallback','joined','drained'}
CLOSED_PINS = [
    ('test_larch3_extract_cli.py',8007,'e63827e86a76f29968dd1e63f7c646fdb01699b33106be6f77127618dda7d158'),
    ('test_larch3_genome_access_cli.py',17899,'8520b91fee2d964c8149d04933b03e2ecec62c8e8446e9a05ed5c31df7eeb7a5'),
    ('test_larch3_rs_checkpoint_cli.py',17968,'c1f66ff2ddac369ba666b3a9bd467c631fc90ff80e0a82932b4137231ea11dbb'),
    ('test_larch3_rs_context_joint_cli.py',14187,'d0482ae5d31a05e80f492f97d7715fd5bf705a6b97f7fa63ff3b8f83d09284fd'),
    ('test_larch3_rs_joint_cli.py',19347,'a8bf969d3b4ed9ce2295a1da0669f93386a2596b27aec17ca1b009d671e286ef'),
    ('test_larch3_rs_joint_profiles_cli.py',14761,'289a1f7176e742bac7cec0db10fdac8f3b1b9d9657b5f9e115ed778848d6cefa'),
    ('test_larch3_rs_score_cli.py',9365,'d69ad13ac8015dfa449791af79b0dd94e9396ded7eb2d66b5628e26e6f8b75a9')]
SOURCE = ((('a','b'),'c'),(('d','e'),'f'))
FIRST = (('b',('c','a')),(('d','e'),'f'))
FINAL = (('b',('c','a')),('e',('f','d')))
CONTRACT = OPTIONS = ARTIFACTS = None
encoded = wire_checkpoint = None


def quote(value):
    return json.dumps(str(value))


def digest(path):
    data = Path(path).read_bytes()
    return dict(path=str(path),bytes=len(data),sha256=hashlib.sha256(data).hexdigest())


def no_core():
    resource.setrlimit(resource.RLIMIT_CORE,(0,0))


def interrupted(number,_frame):
    raise RuntimeError(f'interrupted by signal {number}')


def load(path,name='carrier'):
    return f'load(raw,{quote(path)});rs_fold_input({name},raw);drop(raw);'


def begin(family,path,name='search',batch=1):
    tail = ',3' if family == 'descent' else ''
    return load(path)+f'rs_{family}_begin({name},carrier,{batch}{tail});'


def advance(family,quota=MAX64,workers=4,name='search',serial=False):
    return (f'rs_{family}_advance({name},{quota});' if serial else
            f'rs_{family}_advance_parallel({name},{quota},{workers});')


def finish(family,path,name='search',output='winner'):
    arguments = f'{output},{name}' if family == 'spr' else f'{name},{output}'
    return (f'rs_{family}_finish({arguments});rs_{family}_drop({name});rs_score({output});'
            f'rs_checkpoint({output},{quote(path)});rs_drop({output});objects;')


def root_costs(tree,column):
    """Ordinary whole-tree endpoint costs, independent of lane/message code."""
    if isinstance(tree,str):
        mask = column[ord(tree)-ord('a')]
        return tuple(0 if mask >> state & 1 else 1000000 for state in range(4))
    left,right = (root_costs(child,column) for child in tree)
    return tuple(min(left[k]+(k!=parent) for k in range(4))+
                 min(right[k]+(k!=parent) for k in range(4)) for parent in range(4))


def objective(tree,reference,columns):
    total = ua = 0
    for base,column in zip(reference,columns):
        costs = root_costs(tree,column);inside = min(costs);ref = 'ACGT'.index(base)
        adjustment = costs[ref] != inside
        assert min(costs[k]+(k!=ref) for k in range(4)) == inside+adjustment
        total += inside+adjustment;ua += adjustment
    return total,ua


def members(tree):
    return frozenset((tree,)) if isinstance(tree,(str,bytes)) else members(tree[0])|members(tree[1])


def clades(tree):
    if isinstance(tree,(str,bytes)):
        return frozenset((tree,)),set()
    left,a = clades(tree[0]);right,b = clades(tree[1]);whole = left|right
    return whole,a|b|{whole}


def named(tree):
    return (f'{tree}-full-original-profile-name'.encode() if isinstance(tree,str) else
            tuple(named(child) for child in tree))


def neighborhood(tree,reference,columns):
    """Closed tuple prune/graft law; score every complete legal whole anew."""
    ids = {leaf:ordinal for ordinal,leaf in enumerate(sorted(members(tree)))}
    def number(part):
        if isinstance(part,tuple):
            number(part[0]);number(part[1]);ids[part] = len(ids)
    number(tree)
    def tag(part):
        return ids[part],part if isinstance(part,str) else tuple(tag(child) for child in part)
    def nodes(part):
        return [part] if isinstance(part[1],str) else [part,*nodes(part[1][0]),*nodes(part[1][1])]
    def untag(part):
        return part[1] if isinstance(part[1],str) else tuple(untag(child) for child in part[1])
    def remove(part,cut):
        left,right = part[1]
        if left[0] == cut:return right,right[0]
        if right[0] == cut:return left,left[0]
        side = 0 if any(node[0] == cut for node in nodes(left)) else 1
        residual,bridge = remove((left,right)[side],cut)
        return (part[0],(residual,right) if side == 0 else (left,residual)),bridge
    def insert(part,target,cut):
        if part[0] == target:return untag(part),cut
        return part[1] if isinstance(part[1],str) else tuple(insert(child,target,cut) for child in part[1])
    rows = [];best = objective(tree,reference,columns);winner = None;winner_tree = tree
    for cut,ordinal in sorted(ids.items(),key=lambda pair:pair[1]):
        if cut == tree:continue
        residual,bridge = remove(tag(tree),ordinal)
        for target in sorted(node[0] for node in nodes(residual) if node[0] != bridge):
            candidate = insert(residual,target,cut);score = objective(candidate,reference,columns)
            row = dict(ordinal=len(rows)+1,cut=ordinal,target=target,total=score[0],ua=score[1]);rows.append(row)
            if score[0] < best[0]:best,winner,winner_tree = score,row,candidate
    return dict(rows=rows,winner=winner,tree=winner_tree,score=best)


def fnv(data):
    value = 14695981039346656037
    for byte in data:value = ((value^byte)*1099511628211)&MAX64
    return value


def archive(path,family,row):
    """Unchanged closed v1 headers/progress/field counts and full integrity."""
    raw = Path(path).read_bytes();assert 416 <= len(raw) <= MIB
    if family == 'spr':
        assert raw[:8] == b'L3SPRST\0' and raw[-8:] == b'L3SPEND\0'
        assert struct.unpack_from('<QQ',raw,8) == (1,1)
        config = struct.unpack_from('<8Q',raw,24)
        assert struct.unpack_from('<Q',raw,88) == (2,)
        cursor = struct.unpack_from('<7Q',raw,96)
        assert cursor[:3] == tuple(int(row[k]) for k in ('advances','next_source','completed_batches'))
        assert struct.unpack_from('<QQ',raw,152) == (3,60)
        counters = struct.unpack_from('<60Q',raw,168)
        assert counters[41] == int(row['work']) and config[:2] == (16*MIB,WORK)
    else:
        assert raw[:8] == b'L3DESCT\0' and raw[-8:] == b'L3DESEN\0'
        assert struct.unpack_from('<QQ',raw,8) == (1,1)
        config = struct.unpack_from('<16Q',raw,24)
        assert struct.unpack_from('<Q',raw,152) == (2,)
        cursor = struct.unpack_from('<4Q',raw,160)
        assert cursor[:3] == tuple(int(row[k]) for k in ('advances','completed_batches','active_sweep'))
        assert cursor[3] == 25
        counters = struct.unpack_from('<25Q',raw,192)
        assert counters[4] == int(row['work']) and config[:4] == (16*MIB,16*MIB,16*MIB,WORK)
    assert struct.unpack_from('<QQ',raw,len(raw)-24) == (len(raw)-24,fnv(raw[:-24]))
    return dict(raw=raw,config=config,cursor=cursor,counters=counters)


class ParallelSprCli(unittest.TestCase):
    children = 0

    def invoke(self,label,program,flags=(),expected=0,check=False):
        type(self).children += 1
        folder = self.root/f'{self.children:02d}-{label}';folder.mkdir()
        script = folder/'submission.larch';script.write_text(program,encoding='ascii')
        command = [str(OPTIONS.larch3),*LIMITS,*map(str,flags),'--script-mode','submission','--script',str(script)]
        if check:command.append('--check')
        (folder/'argv.json').write_text(json.dumps(command,indent=2)+'\n')
        (folder/'before-binary.json').write_text(json.dumps(digest(command[0]),indent=2)+'\n')
        (folder/'source-paths.json').write_text(json.dumps(dict(test=digest(__file__),
            contract=digest(Path(__file__).with_name('rs_spr_parallel_public_contract.json')),
            closed_helpers=[str(Path(__file__).with_name(name)) for name,_,_ in CLOSED_PINS]),indent=2)+'\n')
        (folder/'environment.json').write_text(json.dumps({k:os.environ.get(k) for k in
            ('ASAN_OPTIONS','UBSAN_OPTIONS','TSAN_OPTIONS','OGI_SANITIZER_EFFECTIVE','PATH')},indent=2)+'\n')
        out_path,err_path = folder/'stdout.bin',folder/'stderr.bin';child = None;started = time.monotonic()
        try:
            with out_path.open('xb') as out,err_path.open('xb') as err:
                try:
                    child = subprocess.Popen(command,stdin=subprocess.DEVNULL,stdout=out,stderr=err,
                                             start_new_session=True,preexec_fn=no_core)
                    child.wait(timeout=90)
                finally:
                    blocked = signal.pthread_sigmask(signal.SIG_BLOCK,{signal.SIGINT,signal.SIGTERM})
                    try:
                        if child is not None and child.returncode is None:
                            try:os.killpg(child.pid,signal.SIGKILL)
                            except ProcessLookupError:pass
                            child.wait()
                    finally:signal.pthread_sigmask(signal.SIG_SETMASK,blocked)
        finally:
            (folder/'result.json').write_text(json.dumps(dict(returncode=None if child is None else child.returncode,
                direct_child_reaped=child is not None and child.returncode is not None,seconds=time.monotonic()-started),indent=2)+'\n')
        self.assertEqual(child.returncode,expected,(label,err_path.read_text(errors='replace')))
        actual = subprocess.CompletedProcess(command,child.returncode,out_path.read_text(errors='replace'),err_path.read_text(errors='replace'))
        print(f'spr_parallel_cli child={self.children} label={label} artifacts={folder}',flush=True)
        return actual

    @staticmethod
    def rows(actual,command):
        rows = []
        for index,line in enumerate(actual.stdout.splitlines()):
            words = line.split()
            if not words or words[0] != command:continue
            row = {'_line':index}
            if len(words)>1 and '=' not in words[1]:row['_name'] = words[1]
            for word in words[1:]:
                if '=' in word:
                    key,value = word.split('=',1);assert key not in row;row[key] = value
            rows.append(row)
        return rows

    def one(self,actual,command,name=None):
        rows = self.rows(actual,command)
        if name is not None:rows = [row for row in rows if row.get('_name') == name]
        self.assertEqual(len(rows),1,(command,name,rows,actual.stderr))
        return rows[0]

    def values(self,row,**wanted):
        for key,value in wanted.items():self.assertEqual(row[key],str(value),(key,row,wanted))

    @staticmethod
    def payload(row):
        return {key:value for key,value in row.items() if not key.startswith('_')}

    def empty(self,actual):
        self.assertEqual(actual.stderr,'',actual.stdout)
        self.values(self.rows(actual,'objects')[-1],graphs=0,folds=0,private_owned_bytes=0,private_reserved_bytes=0)
        for family in ('spr','descent'):
            for row in self.rows(actual,f'rs_{family}_drop'):self.values(row,query_current_bytes=0)

    def pure(self,a,b):
        self.assertEqual({k:v for k,v in self.payload(a).items() if k!='total_ns'},
                         {k:v for k,v in self.payload(b).items() if k!='total_ns'})

    def execution_pairs(self,actual):
        lines = actual.stdout.splitlines();result = [];previous = {}
        for line_number,line in enumerate(lines):
            words = line.split()
            if not words:continue
            command = words[0]
            family = 'descent' if command.startswith('rs_descent_') else 'spr' if command.startswith('rs_spr_') else None
            if family is None:continue
            base = self.rows(subprocess.CompletedProcess([],0,line+'\n',''),command)[0]
            key = (family,base.get('_name'))
            if command in (f'rs_{family}_begin',f'rs_{family}_status',f'rs_{family}_advance'):
                previous[key] = int(base['work'])
            elif command == f'rs_{family}_restore':previous[key] = int(base['search_work'])
            if command != f'rs_{family}_advance_parallel':continue
            self.assertEqual(tuple(self.payload(base)),self.old_order[family])
            after = line_number+1
            while after<len(lines) and not lines[after].strip():after += 1
            self.assertLess(after,len(lines));self.assertTrue(lines[after].startswith(f'rs_{family}_execution '))
            runtime = self.rows(subprocess.CompletedProcess([],0,lines[after]+'\n',''),f'rs_{family}_execution')[0]
            if '_name' in runtime:self.assertEqual(runtime['_name'],base['_name'])
            self.assertEqual(tuple(self.payload(runtime)),EXECUTION_FIELDS)
            for field in EXECUTION_FIELDS:
                self.assertTrue(runtime[field].isdigit(),(field,runtime))
                self.assertLessEqual(int(runtime[field]),MAX64)
                if field in BOOL_FIELDS:self.assertIn(runtime[field],('0','1'))
            self.values(runtime,attempted=1,completed=1,cancelled=0)
            self.assertLessEqual(int(runtime['runtime_stack_bytes']),int(runtime['runtime_control_bytes']))
            self.assertLessEqual(int(runtime['runtime_control_bytes']),self.controller_cap)
            self.assertLessEqual(int(runtime['scratch_peak_bytes']),16*MIB)
            submitted = int(runtime['submitted'])
            if submitted:
                self.values(runtime,prepared=1,failed=0,joined=1,drained=1)
                self.assertEqual(runtime['submitted'],runtime['succeeded'])
                for field in ('joins','drains','peak_active_jobs'):self.assertGreater(int(runtime[field]),0)
                self.assertLessEqual(int(runtime['peak_active_jobs']),min(submitted,int(runtime['workers_used'])))
            else:self.values(runtime,succeeded=0,failed=0)
            self.assertGreaterEqual(int(runtime['planning_work']),2*submitted+int(runtime['parallel_tiles'])+int(runtime['serial_tail_tiles']))
            measured = sum(int(runtime[k]) for k in ('planning_work','kernel_work','reduction_work'))
            if key in previous:self.assertLessEqual(measured,int(base['work'])-previous[key])
            self.assertLessEqual(int(base['work']),int(base.get('max_work',WORK)))
            previous[key] = int(base['work']);base['_line'] = line_number
            result.append((family,base,runtime))
        self.assertEqual(len(result),sum(len(self.rows(actual,f'rs_{family}_execution')) for family in ('spr','descent')))
        return result

    def passive(self,runtime,requested):
        for key in EXECUTION_FIELDS:
            if key == 'total_ns':continue
            self.assertEqual(runtime[key],str(requested if key=='workers_requested' else int(key in ('attempted','completed'))),(key,runtime))

    def numerical(self,runtime,workers,uneven=False):
        self.values(runtime,workers_requested=workers,workers_used=workers,cancelled=0,serial_tail_tiles=0)
        self.assertGreater(int(runtime['kernel_work']),0)
        if workers == 1:
            self.values(runtime,prepared=0,parallel_tiles=0,submitted=0,lanes_peak=0,planning_work=0,
                        reduction_work=0,scratch_peak_bytes=0,runtime_control_bytes=0,runtime_stack_bytes=0,
                        joins=0,drains=0,joined=0,drained=0)
            self.assertGreater(int(runtime['serial_tiles']),0)
        else:
            self.values(runtime,prepared=1,lanes_peak=workers)
            self.assertGreater(int(runtime['parallel_tiles']),0);self.assertGreaterEqual(int(runtime['submitted']),workers)
            self.assertGreater(int(runtime['planning_work']),0);self.assertGreater(int(runtime['reduction_work']),0)
            self.assertGreater(int(runtime['scratch_peak_bytes']),0);self.assertGreater(int(runtime['runtime_control_bytes']),0)
            if uneven:self.assertGreater(int(runtime['serial_tiles']),0)
            else:self.values(runtime,serial_tiles=0)

    def scientific(self,actual,path,total,tree):
        ref,identity,masks,observed = wire_checkpoint(path)
        expected_masks = {named(chr(97+i)):tuple(row) for i,row in enumerate(self.masks)}
        self.assertEqual((ref,identity,masks),(self.reference.encode(),b'synthetic-rs-stage1',expected_masks))
        self.assertEqual(clades(observed),clades(named(tree)))
        def unname(part):
            return part[:1].decode() if isinstance(part,bytes) else tuple(unname(child) for child in part)
        self.assertEqual(objective(unname(observed),self.reference,self.columns),(total,2))
        scores = [r for r in self.rows(actual,'rs_score') if r['total']==str(total)]
        self.assertTrue(scores)
        for row in scores:self.values(row,status='complete',completed=1,total=total,ua=2,sites=8,classes=6,logical_leaves=6)
        patterns = [(base,tuple(masks[named(chr(97+i))][site] for i in range(6))) for site,base in enumerate(self.reference)]
        unique = list(dict.fromkeys(patterns));self.assertEqual([patterns.count(x) for x in unique],[2,1,1,2,1,1])
        rows = [r for r in self.rows(actual,'rs_checkpoint') if r['total']==str(total)]
        self.assertTrue(rows)
        for row in rows:
            self.values(row,completed=1,verified=1,published=1,total=total,ua=2,verified_total=total,verified_ua=2,
                        source_score_completed=1,reload_score_completed=1,observations_compatible=1,compatibility_completed=1)
        self.assertEqual(list(path.parent.glob(path.name+'.tmp.*')),[])

    def finished(self,row,family,total,complete=True):
        self.values(row,phase='finished',retained=1,total=total,ua=2,published=1,
                    completed=int(complete),status='complete' if complete else 'incomplete',source_current=0)
        self.assertLessEqual(int(row['work']),int(row.get('max_work',WORK)))
        self.assertLessEqual(int(row['query_current_bytes']),16*MIB)
        if complete:
            self.values(row,scope='full_legal_rooted_binary_spr',stop='none',seed_total=14,seed_ua=2,
                        cuts_completed=10,moves_scored=68,selected_cut=0,selected_target=2,
                        classes_completed=6,target_class_cells=408) if family=='spr' else self.values(
                row,scope='fullpattern_spr_descent',stop='none',plateau=1,improvements=2,
                sweeps_attempted=3,sweeps_completed=3,cuts_completed=30,moves_scored=204,target_class_cells=1224)

    def test_bounded_workflow(self):
        self.root = ARTIFACTS;self.controller_cap = 32*MIB;self.old_order = {};self.serial_advance_work = {}
        spec = CONTRACT['fixture'];self.reference = 'AAACGGGT';self.columns = spec['columns']
        self.assertEqual(spec['reference'],self.reference);self.assertEqual(spec['weights'],[2,1,1,2,1,1])
        self.masks = [[column[i] for column in self.columns] for i in range(6)]
        for tree,expected in zip((SOURCE,FIRST,FINAL),(14,10,8)):
            self.assertEqual(objective(tree,self.reference,self.columns),(expected,2))
        self.truth = [neighborhood(tree,self.reference,self.columns) for tree in (SOURCE,FIRST,FINAL)]
        for actual,wanted in zip(self.truth,CONTRACT['complete_neighborhoods']):
            self.assertEqual(actual['rows'],wanted['rows']);self.assertEqual(actual['winner'],wanted['winner'])
            self.assertEqual(len(actual['rows']),68)
        self.assertEqual([x['score'] for x in self.truth],[(10,2),(8,2),(8,2)])
        self.assertEqual([x['winner']['ordinal'] if x['winner'] else 0 for x in self.truth],[1,28,0])
        self.assertEqual(clades(self.truth[0]['tree']),clades(FIRST));self.assertEqual(clades(self.truth[1]['tree']),clades(FINAL))
        source,basis = self.root/'source.pb',self.root/'different-topology-basis.pb'
        source.write_bytes(encoded(SOURCE,self.reference,self.masks));basis.write_bytes(encoded(FINAL,self.reference,self.masks))
        immutable = {path:digest(path) for path in (source,basis)};owned = []
        # One old serial control per family supplies held progress FIELD ORDER,
        # not numerical authority. Explicit max1 adds no planning/reduction WORK.
        program = '';outputs = {}
        for family in ('spr','descent'):
            for mode in ('old','one'):
                name = f'{family}_{mode}';path = self.root/f'{name}.pb';outputs[family,mode] = path
                program += begin(family,source,name)+'rs_drop(carrier);'+f'rs_{family}_status({name});'
                if mode == 'one':program += advance(family,0,64,name)
                quotas = (MAX64,) if family=='spr' else (10,10,10)
                for quota in quotas:program += advance(family,quota,1,name,serial=mode=='old')
                if mode == 'one':program += advance(family,MAX64,64,name)
                program += finish(family,path,name,name+'_out')
        actual = self.invoke('old-serial-and-explicit-max1',program);self.empty(actual)
        for family in ('spr','descent'):
            old = self.rows(actual,f'rs_{family}_advance');self.old_order[family] = tuple(self.payload(old[0]))
            self.serial_advance_work[family] = int(old[-1]['work'])
            new = self.rows(actual,f'rs_{family}_advance_parallel')
            self.assertEqual(len(new),len(old)+2)
            for a,b in zip(old,new[1:-1]):
                for key in ('work','prepare_work','seed_work','cuts_completed','moves_scored','completed_batches'):
                    self.assertEqual(a[key],b[key],key)
            self.pure(self.one(actual,f'rs_{family}_status',f'{family}_one'),new[0]);self.pure(new[-2],new[-1])
            for mode in ('old','one'):
                end = self.one(actual,f'rs_{family}_finish',f'{family}_{mode}_out' if family=='spr' else f'{family}_{mode}')
                self.finished(end,family,10 if family=='spr' else 8)
                self.scientific(actual,outputs[family,mode],10 if family=='spr' else 8,FIRST if family=='spr' else FINAL)
                owned.append((outputs[family,mode],10 if family=='spr' else 8,FIRST if family=='spr' else FINAL))
        pairs = self.execution_pairs(actual)
        for family in ('spr','descent'):
            runtimes = [r for f,_,r in pairs if f==family];self.passive(runtimes[0],64);self.passive(runtimes[-1],64)
            for runtime in runtimes[1:-1]:self.numerical(runtime,1)
        self.begin_rows = {family:self.one(actual,f'rs_{family}_begin',f'{family}_one') for family in ('spr','descent')}

        # Real successful2/4 lanes, warm second call and uneven5/1 class tiles.
        for label,workers,tile,batch,chunk in (('two-lanes',2,4,1,False),('four-cold-warm',4,4,1,True),('uneven-five',4,5,64,False)):
            program = '';paths = {}
            for family in ('spr','descent'):
                name = family+'_parallel';path = self.root/f'{label}-{family}.pb';paths[family] = path
                program += begin(family,source,name,batch)+'rs_drop(carrier);'
                if chunk:program += advance(family,1,workers,name)
                if family=='descent' and batch==1 and not chunk:
                    program += advance(family,10,workers,name)*3
                else:program += advance(family,MAX64,workers,name)
                program += finish(family,path,name,name+'_out')
            result = self.invoke(label,program,('--tile-sites',tile,'--storage','cdra' if workers==4 else 'chain'));self.empty(result)
            for family,progress,runtime in self.execution_pairs(result):self.numerical(runtime,workers,uneven=tile==5)
            if workers==2:
                trajectory = self.rows(result,'rs_descent_advance_parallel')
                self.assertEqual([r['retained_total'] for r in trajectory],['10','8','8'])
                self.assertEqual([r['improvements'] for r in trajectory],['1','2','2'])
            for family in ('spr','descent'):
                end = self.one(result,f'rs_{family}_finish');self.finished(end,family,10 if family=='spr' else 8)
                self.scientific(result,paths[family],10 if family=='spr' else 8,FIRST if family=='spr' else FINAL)
                owned.append((paths[family],10 if family=='spr' else 8,FIRST if family=='spr' else FINAL))

        # Four direct switched-worker histories, then four actual fresh children
        # replay only the saved suffix with the same separately frozen WORK cap.
        program = '';saved = {};direct_outputs = {}
        for family in ('spr','descent'):
            for initial,later in ((1,4),(4,1)):
                name = f'{family}_{initial}_{later}';path = self.root/(name+'.state');output = self.root/(name+'.pb')
                saved[family,initial,later] = (path,name);direct_outputs[family,initial,later] = output
                program += begin(family,source,name)+advance(family,1,initial,name)+f'rs_{family}_status({name});'
                program += f'const file_{name}={quote(path)};rs_{family}_checkpoint({name},file_{name});'
                program += advance(family,0,later,name)+f'rs_{family}_status({name});rs_drop(carrier);'
                program += advance(family,MAX64,later,name)+finish(family,output,name,name+'_out')
        producer = self.invoke('four-crossworker-prefix-controls',program);self.empty(producer);self.execution_pairs(producer)
        histories = {}
        for key,(path,name) in saved.items():
            family,initial,later = key;statuses = [r for r in self.rows(producer,f'rs_{family}_status') if r['_name']==name]
            self.assertEqual(len(statuses),2);self.pure(*statuses);row = statuses[0]
            self.values(row,phase='paused',completed_batches=1)
            self.assertEqual(int(row['cuts_completed']),1)
            framed = archive(path,family,row);immutable[path] = digest(path)
            end = self.one(producer,f'rs_{family}_finish',name+'_out' if family=='spr' else name)
            self.finished(end,family,10 if family=='spr' else 8)
            self.scientific(producer,direct_outputs[key],10 if family=='spr' else 8,FIRST if family=='spr' else FINAL)
            histories[key] = (row,framed,end)
        for key,(path,name) in saved.items():
            family,initial,later = key;prior,framed,direct = histories[key];output = self.root/f'fresh-{name}.pb'
            inp = source if family=='spr' else basis
            program = load(inp)+f'rs_{family}_restore({name},carrier,{quote(path)});rs_{family}_status({name});'
            program += advance(family,0,later,name)+f'rs_{family}_status({name});rs_drop(carrier);'
            program += advance(family,MAX64,later,name)+finish(family,output,name,name+'_out')
            resumed = self.invoke('fresh-'+name,program);self.empty(resumed)
            status = self.rows(resumed,f'rs_{family}_status');self.assertEqual(len(status),2);self.pure(*status)
            for field in ('work','advances','completed_batches','cuts_completed','moves_scored'):
                self.assertEqual(status[0][field],prior[field],field)
            for field in prior:
                if 'selected' in field and field in status[0]:self.assertEqual(status[0][field],prior[field],field)
            self.assertEqual(status[0]['next_source' if family=='spr' else 'active_next_source'],prior['next_source' if family=='spr' else 'active_next_source'])
            persistence = self.one(resumed,f'rs_{family}_restore')
            self.values(persistence,persistence_completed=1,restored=1,integrity_checked=1,carrier_matched=1,
                        search_work=prior['work'],search_max_work=WORK,saved_query_limit_bytes=16*MIB)
            if family=='descent':
                self.values(prior,retained_budget=0,retained_total=14,retained_ua=2,improvements=0)
                self.values(status[0],retained_budget=2,retained_total=14,retained_ua=2,improvements=0)
                self.values(persistence,primary_limit_bytes=16*MIB,alternate_limit_bytes=16*MIB)
            runtime = self.execution_pairs(resumed);self.passive(runtime[0][2],later);self.numerical(runtime[-1][2],later)
            end = self.one(resumed,f'rs_{family}_finish');self.finished(end,family,10 if family=='spr' else 8)
            fields = ('work','prepare_work','seed_work','cuts_completed','moves_scored','target_class_cells','completed_batches')
            for field in fields:self.assertEqual(end[field],direct[field],field)
            self.scientific(resumed,output,10 if family=='spr' else 8,FIRST if family=='spr' else FINAL)
            self.assertEqual(path.read_bytes(),framed['raw']);owned.append((output,10 if family=='spr' else 8,FIRST if family=='spr' else FINAL))

        reloads = owned[-4:]+owned[:4];program = ''
        for index,(path,_,_) in enumerate(reloads):program += load(path,f'owned{index}')+f'rs_score(owned{index});rs_drop(owned{index});'
        reloaded = self.invoke('owned-only-fresh-process',program+'objects;');self.empty(reloaded)
        self.assertEqual([(int(r['total']),int(r['ua'])) for r in self.rows(reloaded,'rs_score')],[(total,2) for _,total,_ in reloads])

        for family in ('spr','descent'):
            # One fixed OLD serial complete-ADVANCE WORK-minus1 cap. Scalar
            # preparation/kernel/administration is held; parallel work adds
            # planning/private resets/reduction. Cheaper scalar tails may avoid
            # parallel overhead, but cannot complete below that scalar bound.
            # Finish/persistence work is excluded; no particular lost cut is required.
            cap = self.serial_advance_work[family]-1;output = self.root/f'work-{family}.pb';name = family+'_parallel'
            self.assertGreater(cap,int(self.begin_rows[family]['work']))
            program = begin(family,source,name)+'rs_drop(carrier);'+advance(family,1,4,name)
            program += advance(family,MAX64,4,name)+finish(family,output,name,name+'_out')
            stopped = self.invoke('fixed-WORK-'+family,program,('--max-node-site-work',cap,'--storage','cdra'));self.empty(stopped)
            self.execution_pairs(stopped);end = self.one(stopped,f'rs_{family}_finish')
            self.values(end,phase='finished',stop='resource_limit',status='incomplete',completed=0,published=1)
            if 'max_work' in end:self.values(end,max_work=cap)
            self.assertLessEqual(int(end['work']),cap);self.assertGreater(int(end['stop_error']),0)
            value = int(end['total']);self.assertIn(value,(14,10,8));self.assertEqual(end['ua'],'2')
            self.scientific(stopped,output,value,{14:SOURCE,10:FIRST,8:FINAL}[value])

        self.controller_cap = MIB;program = '';paths = {}
        for family in ('spr','descent'):
            path = self.root/f'controller-nofit-{family}.pb';paths[family] = path
            program += begin(family,source,family)+'rs_drop(carrier);'+advance(family,name=family)+finish(family,path,family,family+'_out')
        nofit = self.invoke('runtime-controller-holder-nofit',program,('--controller-bytes',MIB));self.empty(nofit)
        for _,_,runtime in self.execution_pairs(nofit):
            self.values(runtime,workers_requested=4,workers_used=1,serial_fallback=1,parallel_tiles=0,submitted=0,
                        runtime_control_bytes=0,runtime_stack_bytes=0,planning_work=0,reduction_work=0,
                        prepared=0,lanes_peak=0,scratch_peak_bytes=0,joins=0,drains=0,joined=0,drained=0)
            self.assertGreater(int(runtime['serial_tiles']),0)
        for family in ('spr','descent'):self.scientific(nofit,paths[family],10 if family=='spr' else 8,FIRST if family=='spr' else FINAL)
        self.controller_cap = 32*MIB
        # Keep every begin reservation, admit the new finish OUTPUT, then cover
        # the OLD checkpoint writer +two WORKING holders +one SCORE holder.
        # The full runtime-controller LIMIT remains larger than this headroom.
        begin_reserved = int(self.begin_rows['spr']['reserved_bytes'])
        output_limit = working_limit = score_limit = 16*MIB
        checkpoint_reserve = 65552+2*working_limit+score_limit
        self.controller_cap = 128*MIB
        aggregate = begin_reserved+output_limit+checkpoint_reserve+1;output = self.root/'aggregate.pb'
        self.assertLess(aggregate,begin_reserved+self.controller_cap)
        program = begin('spr',source)+advance('spr',1)+f'rs_spr_status(search);rs_drop(carrier);'+advance('spr')+finish('spr',output)
        bounded = self.invoke('aggregate-call-scoped-admission',program,('--aggregate-bytes',aggregate,'--controller-bytes',self.controller_cap));self.empty(bounded)
        self.assertEqual(int(self.one(bounded,'rs_spr_begin')['reserved_bytes']),begin_reserved)
        pairs = self.execution_pairs(bounded)
        self.values(pairs[0][2],serial_fallback=1,submitted=0,parallel_tiles=0,runtime_control_bytes=0,runtime_stack_bytes=0,
                    prepared=0,lanes_peak=0,scratch_peak_bytes=0,planning_work=0,reduction_work=0,joined=0,drained=0)
        for _,base,runtime in pairs:self.assertLessEqual(int(base['reserved_bytes']),aggregate)
        # Retirement can alter full-LIMIT fit; it is not promised to do so for
        # every source owner. The actual public reservation decides this case.
        if int(pairs[-1][1]['reserved_bytes'])+self.controller_cap <= aggregate:self.numerical(pairs[-1][2],4)
        else:self.values(pairs[-1][2],serial_fallback=1,submitted=0,runtime_control_bytes=0)
        self.scientific(bounded,output,10,FIRST)
        self.controller_cap = 32*MIB

        for label,flag,code in (('output',('--output-bytes',1),1),('score',('--score-bytes',1),1),('controller-zero',('--controller-bytes',0),2)):
            absent = self.root/f'forbidden-{label}.pb'
            failure = self.invoke('resource-'+label,begin('spr',source)+advance('spr')+finish('spr',absent),flag,expected=code)
            self.assertFalse(absent.exists());self.assertNotIn('ownership imbalance',failure.stderr)
            if code==2:self.assertEqual(failure.stdout,'');self.assertIn('usage: larch3',failure.stderr);self.assertNotIn('committed_commands=',failure.stderr)
            else:self.assertIn('committed_commands=',failure.stderr)
        for family in ('spr','descent'):
            for workers in ('0','65','-1'):
                failure = self.invoke(f'{family}-invalid-workers-{workers.replace("-","minus")}',
                    'help;'+begin(family,source)+advance(family,1,workers),expected=1)
                self.assertEqual(failure.stdout,'');self.assertIn('committed_commands=0;',failure.stderr)
                self.assertEqual(self.rows(failure,f'rs_{family}_execution'),[])
        grammar = ('const one=4-3;const four=one*4;const zero=one-1;'
                   'rs_spr_advance_parallel(s,one+0,four);rs_descent_advance_parallel(d,zero,64);')
        checked = self.invoke('silent-check-both-new-forms',grammar,check=True)
        self.assertEqual((checked.stdout,checked.stderr),('',''))
        # Prefix counts are actual runtime statements; compile-time constants
        # do not count. Both passive commands commit once without state work.
        program = begin('spr',source,'single')+advance('spr',0,64,'single')+'rs_spr_drop(single);rs_drop(carrier);'
        program += begin('descent',source,'repeated')+advance('descent',0,64,'repeated')+'rs_descent_drop(repeated);rs_drop(carrier);objects;'
        program += 'rs_spr_status(missing);'+f'load(forbidden,{quote(source)});'
        counted = self.invoke('both-new-forms-commit-once',program,expected=1)
        self.assertIn('committed_commands=15;',counted.stderr);self.assertNotIn('loaded forbidden ',counted.stdout)
        self.values(self.rows(counted,'objects')[-1],graphs=0,folds=0,private_owned_bytes=0,private_reserved_bytes=0)
        for _,_,runtime in self.execution_pairs(counted):self.passive(runtime,64)
        malformed = self.invoke('late-malformed-submission','help;'+begin('spr',source)+advance('spr')+
                                'rs_descent_advance_parallel(search,1);',expected=1)
        self.assertEqual(malformed.stdout,'');self.assertIn('committed_commands=0;',malformed.stderr)
        for path,before in immutable.items():self.assertEqual(digest(path),before)
        self.assertEqual(list(self.root.glob('*.tmp.*')),[]);self.assertEqual(self.children,EXPECTED_CHILDREN)
        (self.root/'result-summary.json').write_text(json.dumps(dict(children=self.children,call_plan=CALL_PLAN,
            weighted_sites=8,classes=6,class_weights=[2,1,1,2,1,1],neighborhood_rows=204,
            trajectory=[14,10,8,8],workers=[1,2,4],fresh_worker_switches=4,execution_fields=26,
            limits='No CLI cancellation token or deterministic partial-submit/midtile fault control is exposed; native public-token originals own that coverage. No timing/CPU-overlap gate.'),indent=2)+'\n')


if __name__ == '__main__':
    parser = argparse.ArgumentParser();parser.add_argument('--larch3',type=Path,required=True);parser.add_argument('--artifacts',type=Path)
    OPTIONS,remaining = parser.parse_known_args();OPTIONS.larch3 = OPTIONS.larch3.resolve(strict=True)
    directory = Path(__file__).resolve().parent
    for name,size,wanted in CLOSED_PINS:
        data = (directory/name).read_bytes()
        if len(data)!=size or hashlib.sha256(data).hexdigest()!=wanted:raise ValueError('closed helper changed: '+name)
    CONTRACT = json.loads((directory/'rs_spr_parallel_public_contract.json').read_bytes())
    assert tuple(CONTRACT['execution_fields']) == EXECUTION_FIELDS and sum(CALL_PLAN.values()) == EXPECTED_CHILDREN
    sys.path.insert(0,str(directory));encoded = importlib.import_module('test_larch3_rs_joint_profiles_cli').encoded
    wire_checkpoint = importlib.import_module('test_larch3_rs_checkpoint_cli').wire_checkpoint
    if OPTIONS.artifacts:OPTIONS.artifacts.mkdir(parents=True,exist_ok=True)
    ARTIFACTS = Path(tempfile.mkdtemp(prefix='ogi-spr-parallel-cli-',dir=OPTIONS.artifacts))
    for number in (signal.SIGTERM,signal.SIGINT):signal.signal(number,interrupted)
    print('spr_parallel_cli retained_artifacts='+str(ARTIFACTS),flush=True)
    unittest.main(argv=[sys.argv[0],*remaining])
