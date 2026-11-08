#!/usr/bin/env python3
"""Independent C322 conditional authored/owned persistence workflow.

Only Root executes. The provider emits inert PB graphs. Whole-tree four-state
DP and an independently constructed active language validate all literal math.
Exact frozen child roster48; each process is owned, bounded and reaped once.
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

MIB=1<<20
MAX64=(1<<64)-1
WORK=5294967296
PREFIXES=10000
WITNESSES=100
LIMITS=('--memory-bytes',str(64*MIB),'--aggregate-bytes',str(512*MIB),
        '--controller-bytes',str(32*MIB),'--score-bytes',str(16*MIB),
        '--output-bytes',str(16*MIB),'--merge-bytes',str(32*MIB),
        '--seed-bytes',str(16*MIB),'--working-bytes',str(16*MIB),
        '--max-node-site-work',str(WORK),'--tile-sites','4','--workers','4','--storage','chain')
CONTRACT=OPTIONS=ARTIFACTS=None
EXPECTED_CHILDREN=48
B=('version', 'donors', 'ports', 'mandatory_ports', 'optional_ports', 'partitions', 'options', 'compiled_nodes', 'compiled_partitions', 'compiled_slots', 'compiled_alternatives', 'active_words_available', 'active_words', 'domain_current_bytes', 'domain_peak_bytes', 'ready')
U=('before_version', 'work', 'compatibility_work', 'index_work', 'selection_work', 'delta_work', 'family_work', 'compile_work', 'control_work', 'normalization_work', 'copied_bytes', 'growth_copied_bytes', 'changed_ports', 'rebuilt_ports', 'reused_ports', 'rebuilt_families', 'reused_families', 'new_source_maps', 'reused_source_maps', 'compiled_nodes_new', 'compiled_nodes_shared', 'candidate_contexts', 'canonical_contexts', 'before_active_words_available', 'before_active_words', 'after_active_words_available', 'after_active_words', 'attempted', 'completed', 'changed', 'source_added', 'whole_duplicate', 'domain_grew', 'root_rebuilt', 'cancelled')
PORT=('ordinal', 'carrier_preorder', 'carrier_cut', 'role', 'parent', 'depth', 'leaves', 'partitions', 'local_selectors', 'active_words_available', 'active_words', 'family_revision', 'compiled_revision')
S=('version', 'phase', 'status', 'outcome', 'stop', 'stop_error', 'stop_error_offset', 'work', 'advances', 'prefixes_completed', 'next_port', 'next_local_selector', 'next_rank_available', 'next_rank', 'active_words_available', 'active_words', 'lower_bound_available', 'lower_bound', 'selected_rank_available', 'selected_rank', 'total', 'ua', 'retained_budget', 'completed', 'optimal', 'improved', 'cancelled', 'last_prefix_present')
PERSIST=('work', 'io_work', 'identity_work', 'structure_work', 'rebuild_work', 'verification_work', 'bytes', 'mapped_bytes', 'copy_bytes', 'io_peak_bytes', 'domain_peak_bytes', 'query_peak_bytes', 'attempted', 'completed', 'published', 'restored', 'integrity_checked', 'snapshot_matched', 'cancelled')
RUNTIME=('workers_requested', 'workers_used', 'lanes_peak', 'parallel_tiles', 'serial_tiles', 'serial_tail_tiles', 'submitted', 'succeeded', 'failed', 'peak_active_jobs', 'planning_work', 'kernel_work', 'reduction_work', 'scratch_peak_bytes', 'runtime_control_bytes', 'runtime_stack_bytes', 'joins', 'drains', 'attempted', 'prepared', 'completed', 'cancelled', 'serial_fallback', 'joined', 'drained', 'total_ns')
SEARCH=S[:1]+('projection_work','projection_copy_bytes','shared_domain_bytes')+S[1:]
BPA={'domain_peak_bytes':'builder_domain_peak_bytes'}
SPA={'work':'session_work','completed':'session_completed','cancelled':'session_cancelled'}
BP=tuple(BPA.get(k,k) for k in B)+PERSIST
SP=tuple(SPA.get(k,k) for k in S)+PERSIST
PHASE_WORK=tuple('compatibility_work index_work selection_work delta_work family_work compile_work control_work'.split())
CONFIG=tuple('logical_version initial_donors current_donors band_min_leaves band_max_leaves construction_max_work max_classes tile_classes max_sources max_options max_derivations domain_limit_bytes port_count mandatory_count optional_count'.split())
CLOSED_HELPER_PIN={'head': 'b04e0693e2ebedbc41ef973a2619857ba53680f7', 'file': 'test_larch3_rs_chart_builder_cli.py', 'bytes': 73127, 'sha256': 'c29ffebb5e0875666485a633e160c23fca46f27331d7c6fa0c05710ac13afd5c'}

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


def root_costs(tree,masks,site):
    if isinstance(tree,str):
        return tuple(0 if masks[tree][site] >> state & 1 else 10**9 for state in range(4))
    left,right = (root_costs(child,masks,site) for child in tree)
    return tuple(min(left[k]+(k!=p) for k in range(4))+min(right[k]+(k!=p) for k in range(4)) for p in range(4))


def members(tree):
    return frozenset((tree,)) if isinstance(tree,str) else members(tree[0])|members(tree[1])


def subtree(tree,wanted):
    if members(tree)==wanted:return tree
    if isinstance(tree,str):return None
    left = subtree(tree[0],wanted)
    return left if left is not None else subtree(tree[1],wanted)


def objective(tree,masks,reference):
    totals,uas = [],[]
    for site,base in enumerate(reference):
        costs = root_costs(tree,masks,site);inside = min(costs)
        ua = int(costs[base]!=inside)
        total = min(costs[k]+(k!=base) for k in range(4))
        assert total==inside+ua
        totals.append(total);uas.append(ua)
    return sum(totals),sum(uas),tuple(totals),tuple(uas)


class Reader:
    def __init__(self,data):self.data,self.at=data,0
    def raw(self,size):
        assert 0<=size<=len(self.data)-self.at
        value=self.data[self.at:self.at+size];self.at+=size;return value
    def word(self):return struct.unpack('<Q',self.raw(8))[0]
    def words(self,count):
        assert 0<=count<=(len(self.data)-self.at)//8
        return tuple(self.word() for _ in range(count))
    def blob(self):return self.raw(self.word())
    def done(self):assert self.at==len(self.data)


def framed(data,magic,header,sections,tail):
    assert header<=len(data)<=4*MIB and data[:8]==magic and data[-8:]==tail
    body,checksum=struct.unpack_from('<QQ',data,len(data)-24)
    assert body==len(data)-24 and checksum==fnv(data[:body])
    cursor=header;result={};offsets={}
    for expected in range(1,sections+1):
        assert cursor+16<=body
        tag,size=struct.unpack_from('<QQ',data,cursor)
        assert tag==expected and size<=body-cursor-16
        offsets[tag]=cursor+16;result[tag]=data[cursor+16:cursor+16+size];cursor+=16+size
    assert cursor==body
    return result,offsets


def changed_word(raw,offset,value,seal=True):
    data=bytearray(raw);struct.pack_into('<Q',data,offset,value)
    if seal:struct.pack_into('<QQ',data,len(data)-24,len(data)-24,fnv(data[:-24]))
    return bytes(data)



def freeze(tree):
    return tuple(freeze(x) for x in tree) if isinstance(tree,list) else tree

def named(tree):
    return CONTRACT['names'][tree] if isinstance(tree,int) else tuple(named(x) for x in tree)

class Literal:
    def __init__(self,index):
        self.index=index;self.spec=CONTRACT['datasets'][index];self.name=self.spec['name']
        self.sources=[named(tree) for tree in CONTRACT['sources']]
        self.patterns=self.spec['patterns'];self.reference=tuple(0 for p in self.patterns for _ in range(p['weight']))
        self.reference_bytes=b'A'*len(self.reference)
        self.identity=('conditional354-'+self.name+'-weighted-v1').encode()
        self.masks={name:tuple(p['masks'][leaf] for p in self.patterns for _ in range(p['weight'])) for leaf,name in enumerate(CONTRACT['names'])}
        self.ports=[frozenset(CONTRACT['names'][i] for i in p['members']) for p in CONTRACT['ports']]
        self.parents=[p['parent'] for p in CONTRACT['ports']]
        assert len(self.reference)==(12 if index==0 else 16) and len(self.patterns)==(7 if index==0 else 9)
        # All main literal whole vectors, root costs and complete active words
        # are recomputed at runtime from inert input-independent JSON trees.
        for stage in CONTRACT['stages']:
            domain=Domain(self,list(range(stage['source_count'])))
            assert len(domain.words)==stage['active_words']
            assert domain.catalog==stage['catalog']
            for rank,row in enumerate(stage['words']):
                path,tree=domain.words[rank];assert [list(x) for x in path]==row['path'] and tree==named(row['tree']) and row['rank']==rank
                value=objective(tree,self.masks,self.reference);expected=row['scores'][index]
                assert value[:2]==(expected['total'],expected['ua'])
                at=0
                for k,p in enumerate(self.patterns):
                    costs=root_costs(tree,self.masks,at);inside=min(costs)
                    assert list(costs)==expected['root_costs'][k]
                    assert value[2][at:at+p['weight']]==(expected['class_total'][k],)*p['weight']
                    assert value[3][at:at+p['weight']]==(expected['class_ua'][k],)*p['weight']
                    assert int(costs[0]!=inside)==expected['class_ua'][k];at+=p['weight']
            for row in stage['prefixes']:
                prefix=tuple(map(tuple,row['path']));selected=domain.completions(prefix)
                assert selected and selected[0][0]==row['first'] and len(selected)==row['words']
                assert min(domain.scores[rank][0] for rank,_,_ in selected)==row['minimum_total'][index]
                floor=sum(min(domain.scores[rank][2][s] for rank,_,_ in selected) for s in range(len(self.reference)))
                assert floor==row['class_floor'][index]

class Domain:
    def __init__(self,literal,roster):
        self.literal,self.roster=literal,tuple(roster);self.sources=[literal.sources[i] for i in roster]
        self.catalog=[];self.options=[];self.annotations=[]
        def annotation(tree,parent):
            for child,m in enumerate(literal.ports):
                if literal.parents[child]==parent and members(tree)==m:return ['R',child]
            return ['L',CONTRACT['names'].index(tree)] if isinstance(tree,str) else ['B',annotation(tree[0],parent),annotation(tree[1],parent)]
        def refs(a):
            if a[0]=='R':return [a[1]]
            if a[0]=='L':return []
            return refs(a[1])+refs(a[2])
        for port,wanted in enumerate(literal.ports):
            parts=[]
            for source in self.sources:
                root=subtree(source,wanted)
                if root is None:continue
                key=[sorted(CONTRACT['names'].index(x) for x in members(side)) for side in root]
                found=next((i for i,p in enumerate(parts) if p['members']==key),None)
                if found is None:found=len(parts);parts.append(dict(members=key,sides=[[],[]]))
                for side,tree in enumerate(root):
                    a=annotation(tree,port)
                    if a not in parts[found]['sides'][side]:parts[found]['sides'][side].append(a)
            locals=[]
            for part,p in enumerate(parts):
                for l,left in enumerate(p['sides'][0]):
                    for r,right in enumerate(p['sides'][1]):
                        a=['B',left,right];locals.append(dict(partition=part,left=l,right=r,annotation=a,children=sorted(refs(a))))
            assert locals
            self.catalog.append(dict(partitions=parts,locals=locals))
            self.options.append(sum(len(side) for p in parts for side in p['sides']))
        self.outside=annotation(self.sources[0],None)
        def materialize(a,children):
            if a[0]=='L':return CONTRACT['names'][a[1]]
            if a[0]=='R':return children[a[1]]
            return (materialize(a[1],children),materialize(a[2],children))
        memo={}
        def expand(port):
            if port in memo:return memo[port]
            result=[]
            for ordinal,local in enumerate(self.catalog[port]['locals']):
                children=local['children']
                for rows in itertools.product(*(expand(child) for child in children)):
                    path=((port,ordinal),)+tuple(x for row in rows for x in row[0])
                    result.append((path,materialize(local['annotation'],{child:row[1] for child,row in zip(children,rows)})))
            memo[port]=result;return result
        top=sorted(refs(self.outside));self.words=[]
        for rows in itertools.product(*(expand(port) for port in top)):
            self.words.append((tuple(x for row in rows for x in row[0]),materialize(self.outside,{p:r[1] for p,r in zip(top,rows)})))
        self.counts=[len(expand(i)) for i in range(len(literal.ports))]
        self.scores=[objective(tree,literal.masks,literal.reference) for _,tree in self.words]
        self.best=min(range(len(self.words)),key=lambda i:self.scores[i][0])
        self.identity=self.scores[0]
    def completions(self,prefix):
        return [(rank,path,tree) for rank,(path,tree) in enumerate(self.words) if path[:len(prefix)]==prefix]
    def changed(self,prior):
        dirty=[i for i,(a,b) in enumerate(zip(prior.catalog,self.catalog)) if a!=b]
        affected=set(dirty)
        for port in dirty:
            parent=self.literal.parents[port]
            while parent is not None:affected.add(parent);parent=self.literal.parents[parent]
        return dirty,sorted(affected)

def plan(reverse=False):
    rows=[('M' if p['role']=='mandatory' else 'O')+':'+str(p['carrier_preorder']) for p in CONTRACT['ports']]
    return ','.join(reversed(rows) if reverse else rows)

def load(path,name):return f'load(raw,{quote(path)});rs_fold_input({name},raw);drop(raw);'
def setup(paths):
    return load(paths[0],'carrier')+'rs_part_bank_begin(bank,carrier,clade("conditional354-leaf-000",12),partitioned);rs_drop(carrier);'+load(paths[1],'donor')+'rs_part_bank_add(bank,donor);rs_drop(donor);'
def begin(marked=None,name='builder'):
    return f'rs_conditional_chart_builder_begin({name},bank,3,12,{quote(plan() if marked is None else marked)});'
def search(prefixes=PREFIXES,witnesses=WITNESSES):return f'rs_conditional_chart_search(search,builder,{prefixes},{witnesses});'
def add(path,bank=True):return load(path,'incoming')+'rs_conditional_chart_builder_add(builder,incoming);'+('rs_part_bank_add(bank,incoming);' if bank else '')+'rs_drop(incoming);'
def finish(path,objects=True):return 'rs_conditional_chart_finish(winner,search);rs_conditional_chart_drop(search);rs_score(winner);'+f'rs_checkpoint(winner,{quote(path)});rs_drop(winner);'+('objects;' if objects else '')
def builder_restore(bank_file,state):return f'rs_part_bank_restore(bank,{quote(bank_file)});rs_conditional_chart_builder_restore(builder,bank,3,12,{quote(plan())},{quote(state)});'
def session_restore(bank_file,state):return f'rs_part_bank_restore(bank,{quote(bank_file)});rs_conditional_chart_restore(search,bank,3,12,{quote(plan())},{quote(state)});'
def retire_builder():return 'rs_conditional_chart_builder_drop(builder);rs_part_bank_retire(bank);'

class ConditionalCli(unittest.TestCase):
    children=0

    def invoke(self,label,program=None,flags=(),expected=0,check=False,provider=False):
        type(self).children += 1
        folder = self.root/f'{self.children:02d}-{label}';folder.mkdir()
        if provider:
            command=[str(OPTIONS.provider),'--emit',str(self.inputs)]
        else:
            script=folder/'submission.larch';script.write_text(program,encoding='ascii')
            command=[str(OPTIONS.larch3),*LIMITS,*map(str,flags),'--script-mode','submission','--script',str(script)]
            if check:command.append('--check')
        (folder/'argv.json').write_text(json.dumps(command,indent=2)+'\n')
        (folder/'before-binary.json').write_text(json.dumps(digest(command[0]),indent=2)+'\n')
        (folder/'source-paths.json').write_text(json.dumps(dict(original=str(self.root/'original.py'),
            public_contract=str(self.root/'public-contract.json'),pins=str(self.root/'source-pins.json')),indent=2)+'\n')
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
        if expected is None:self.assertIn(child.returncode,(0,1),(label,err_path.read_text(errors='replace')))
        else:self.assertEqual(child.returncode,expected,(label,err_path.read_text(errors='replace')))
        actual=subprocess.CompletedProcess(command,child.returncode,out_path.read_text(errors='replace'),err_path.read_text(errors='replace'))
        print(f'chart_builder_cli child={self.children} label={label} artifacts={folder}',flush=True)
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


    @staticmethod
    def payload(row):
        return {k:v for k,v in row.items() if not k.startswith('_')}


    def rejected(self,actual,command,committed=None):
        self.assertEqual(actual.returncode,1)
        self.assertEqual(self.rows(actual,command),[])
        self.assertNotIn('loaded forbidden ',actual.stdout)
        if committed is not None:self.assertIn(f'committed_commands={committed};',actual.stderr)
        for problem in ('ownership imbalance','AddressSanitizer','runtime error:'):self.assertNotIn(problem,actual.stderr)


    def shape(self,row,keys,text=()):
        self.assertEqual(tuple(self.payload(row)),tuple(keys),row)
        for key in keys:
            if key in text:continue
            self.assertTrue(row[key].isdigit(),(key,row));self.assertLessEqual(int(row[key]),MAX64)

    def empty(self,actual):
        self.assertEqual(actual.stderr,'',actual.stdout)
        self.values(self.rows(actual,'objects')[-1],graphs=0,folds=0,has_part_bank=0,private_owned_bytes=0,private_reserved_bytes=0)
        for command in ('rs_conditional_chart_drop','rs_conditional_chart_builder_drop'):
            for row in self.rows(actual,command):self.assertEqual(self.payload(row),{'dropped':'1'})

    def builder(self,row,domain,version,donors=None):
        self.values(row,version=version,donors=len(domain.roster)-1 if donors is None else donors,ports=7,mandatory_ports=3,optional_ports=4,
                    partitions=sum(len(c['partitions']) for c in domain.catalog),options=sum(domain.options),active_words_available=1,active_words=len(domain.words),ready=1)
        for key in ('compiled_nodes','compiled_partitions','compiled_slots','compiled_alternatives'):self.assertGreater(int(row[key]),0)
        self.assertTrue(0<int(row['domain_current_bytes'])<=int(row['domain_peak_bytes']))
        self.assertLessEqual(int(row['domain_peak_bytes']),32*MIB)

    def update(self,row,domain,version,prior=None,duplicate=False):
        self.shape(row,B+U);self.builder(row,domain,version)
        self.values(row,attempted=1,completed=1,cancelled=0,after_active_words_available=1,after_active_words=len(domain.words))
        if prior is not None:self.values(row,before_active_words_available=1,before_active_words=len(prior.words))
        self.assertEqual(int(row['work']),sum(int(row[k]) for k in PHASE_WORK))
        self.assertLessEqual(int(row['normalization_work']),int(row['compile_work']))
        self.assertGreater(int(row['work']),0);self.assertLessEqual(int(row['work']),WORK)
        self.assertLessEqual(int(row['growth_copied_bytes']),int(row['copied_bytes']))
        if prior is None:
            self.values(row,before_version=0,changed_ports=7,rebuilt_ports=7,reused_ports=0,rebuilt_families=7,reused_families=0,new_source_maps=len(domain.roster),reused_source_maps=0,root_rebuilt=1,compiled_nodes_shared=0)
        else:
            dirty,affected=domain.changed(prior)
            self.values(row,before_version=version if duplicate else version-1,whole_duplicate=int(duplicate),source_added=int(not duplicate),changed=int(not duplicate),domain_grew=int(bool(dirty)),
                        changed_ports=len(dirty),rebuilt_ports=len(affected),reused_ports=7-len(affected),rebuilt_families=len(dirty),reused_families=7-len(dirty),root_rebuilt=int(bool(dirty)))
            if not duplicate:self.values(row,new_source_maps=1,reused_source_maps=len(prior.roster))
            if not dirty:self.values(row,compiled_nodes_new=0)
        self.assertEqual(int(row['compiled_nodes_new'])+int(row['compiled_nodes_shared']),int(row['compiled_nodes']))

    def statuses(self,actual,domain,version):
        rows=self.rows(actual,'rs_conditional_chart_builder_status');ports=self.rows(actual,'rs_conditional_chart_port')
        self.assertTrue(rows)
        result=[]
        for s in rows:
            if int(s['version'])!=version:continue
            self.shape(s,B);self.builder(s,domain,version)
            selected=[r for r in ports if s['_line']<r['_line']<=s['_line']+7]
            self.assertEqual(len(selected),7)
            for i,(row,spec,cat) in enumerate(zip(selected,CONTRACT['ports'],domain.catalog)):
                self.shape(row,PORT,('role',))
                self.values(row,ordinal=i,carrier_preorder=spec['carrier_preorder'],role=spec['role'],parent=MAX64 if spec['parent'] is None else spec['parent'],
                            depth=1 if i==0 else 2 if i in (1,4) else 3,leaves=len(spec['members']),partitions=len(cat['partitions']),local_selectors=len(cat['locals']),active_words_available=1,active_words=domain.counts[i])
                self.assertLess(int(row['carrier_cut']),27)
                self.assertTrue(1<=int(row['family_revision'])<=int(row['compiled_revision'])<=version)
            result.append((s,selected))
        self.assertTrue(result,(version,rows));return result

    def progress(self,row,domain,version,finished=False,complete=False):
        self.values(row,version=version,active_words_available=1,active_words=len(domain.words),retained_budget=row['retained_budget'],cancelled=0)
        self.assertIn(row['retained_budget'],('0','1','2') if finished else ('1','2'))
        self.assertLessEqual(int(row['work']),WORK)
        self.assertGreater(int(row['work']),0)
        self.assertIn(row['completed'],('0','1'));self.assertEqual(row['completed'],row['optimal'])
        if finished:self.values(row,phase='finished')
        if complete:
            rank=domain.best;wanted=domain.scores[rank]
            self.values(row,status='complete',outcome='complete',completed=1,optimal=1,lower_bound_available=1,lower_bound=wanted[0],selected_rank_available=1,selected_rank=rank,total=wanted[0],ua=wanted[1],improved=int(wanted[0]<domain.identity[0]),stop_error='none',stop_error_offset=0)
            self.assertIn(row['stop'],('root_bound','exhausted'))
            self.values(row,next_port=0,next_local_selector=0,next_rank_available=0,next_rank=0)
        else:
            self.assertLessEqual(int(row['lower_bound']),min(v[0] for v in domain.scores))
        self.assertLessEqual(int(row['ua']),int(row['total']))

    def pure_search(self,a,b):
        self.assertEqual({k:a[k] for k in S},{k:b[k] for k in S})

    def parallel(self,actual,workers,required=False):
        lines=actual.stdout.splitlines();bases=self.rows(actual,'rs_conditional_chart_advance_parallel');runtime=self.rows(actual,'rs_conditional_chart_parallel_runtime')
        self.assertEqual(len(bases),len(runtime));jobs=0;four=False
        for base,row in zip(bases,runtime):
            self.shape(base,S,('phase','status','outcome','stop','stop_error'))
            self.assertEqual(row['_line'],base['_line']+1);self.assertEqual(row['_name'],base['_name'])
            self.shape(row,('scope','mode')+RUNTIME,('scope','mode'))
            self.values(row,scope='same_prefix_class_tiles',workers_requested=workers,attempted=1,completed=1,cancelled=0)
            self.assertEqual(row['mode']=='parallel',int(row['parallel_tiles'])>0)
            self.assertIn(row['mode'],('parallel','serial','passive'))
            count=int(row['submitted']);jobs+=count
            self.assertLessEqual(int(row['runtime_stack_bytes']),int(row['runtime_control_bytes']));self.assertLessEqual(int(row['runtime_control_bytes']),32*MIB);self.assertLessEqual(int(row['scratch_peak_bytes']),16*MIB)
            self.assertLessEqual(sum(int(row[k]) for k in ('planning_work','kernel_work','reduction_work')),int(base['work']))
            if count:
                self.values(row,prepared=1,succeeded=count,failed=0,joined=1,drained=1)
                self.assertEqual(int(row['workers_used']),min(workers,int(row['lanes_peak'])))
                self.assertTrue(1<int(row['workers_used'])<=workers);self.assertLessEqual(int(row['peak_active_jobs']),workers)
                for key in ('joins','drains','planning_work','kernel_work','reduction_work'):self.assertGreater(int(row[key]),0)
                four|=int(row['workers_used'])==4
            else:self.values(row,succeeded=0,failed=0)
            if row['mode']=='passive':
                for key in RUNTIME:
                    if key not in ('workers_requested','workers_used','attempted','completed','total_ns'):self.values(row,**{key:0})
            if workers==1:self.values(row,submitted=0,parallel_tiles=0,prepared=0,runtime_control_bytes=0,runtime_stack_bytes=0,scratch_peak_bytes=0,planning_work=0,joins=0,drains=0,joined=0,drained=0)
        if required:self.assertTrue(jobs>=4 and four)

    def owned(self,actual,path,domain,expected_rank=None):
        tree,masks=decode_native(path.read_bytes(),domain.literal.reference_bytes,domain.literal.identity)
        self.assertEqual(masks,domain.literal.masks)
        matching=[rank for rank,(_,candidate) in enumerate(domain.words) if candidate==tree]
        self.assertTrue(matching)
        value=objective(tree,masks,domain.literal.reference)
        if expected_rank is not None:self.assertEqual(tree,domain.words[expected_rank][1]);self.assertEqual(value,domain.scores[expected_rank])
        scores=[r for r in self.rows(actual,'rs_score') if r.get('_name')=='winner' and (int(r['total']),int(r['ua']))==value[:2]]
        self.assertTrue(scores)
        for row in scores:self.values(row,status='complete',completed=1,sites=len(domain.literal.reference),classes=len(domain.literal.patterns),logical_leaves=14)
        saves=[r for r in self.rows(actual,'rs_checkpoint') if r.get('_name')=='winner' and int(r['total'])==value[0] and int(r['ua'])==value[1]]
        self.assertTrue(saves)
        for row in saves:self.values(row,completed=1,verified=1,published=1,verified_total=value[0],verified_ua=value[1],observations_compatible=1,compatibility_completed=1,source_score_completed=1,reload_score_completed=1)
        self.assertEqual(list(path.parent.glob(path.name+'.tmp.*')),[])
        return value

    def persist(self,row,saved,session=False,restored=False):
        keys=SP if session else BP
        self.shape(row,keys,('phase','status','outcome','stop','stop_error') if session else ())
        self.values(row,attempted=1,completed=1,published=1,restored=int(restored),cancelled=0,bytes=len(saved['raw']))
        if restored:self.values(row,integrity_checked=1,snapshot_matched=1,mapped_bytes=len(saved['raw']))
        else:self.values(row,mapped_bytes=0)
        self.assertEqual(int(row['work']),sum(int(row[k]) for k in ('io_work','identity_work','structure_work','rebuild_work','verification_work')))
        self.assertGreater(int(row['work']),0);self.assertLessEqual(int(row['work']),WORK)
        self.assertLessEqual(int(row['io_peak_bytes']),16*MIB)
        if not session:self.values(row,verification_work=0)
        return {k:row[(SPA if session else BPA).get(k,k)] for k in (S if session else B)}


def compact_masks(masks,reference):
    # Canonical expected stream comes from every complete literal mask.
    masks=bytes(masks);assert 0<=reference<4 and all(1<=m<=15 for m in masks)
    result=bytearray();ref=1<<reference
    for first in range(0,len(masks),64):
        block=masks[first:first+64];changed=[(i,m) for i,m in enumerate(block) if m!=ref]
        if not changed:result.append(0)
        elif 2+2*len(changed)<1+len(block):
            result.extend((1,len(changed)))
            for i,m in changed:result.extend((i,m))
        else:result.append(2);result.extend(block)
    return bytes(result)


def snapshot_identity(data,domain,compact=False):
    literal=domain.literal;c=Reader(data);count=c.word();assert count==len(domain.roster)
    assert c.words(count)==tuple(range(count))
    leaves,sites,classes=c.words(3);assert (leaves,sites,classes)==(14,len(literal.reference),len(literal.patterns))
    assert c.blob()==literal.identity
    names=tuple(c.blob().decode() for _ in range(leaves));assert names==tuple(CONTRACT['names'])
    assert c.raw(sites)==bytes(literal.reference)
    site_class=tuple(i for i,p in enumerate(literal.patterns) for _ in range(p['weight']))
    assert c.words(sites)==site_class
    for i,p in enumerate(literal.patterns):
        assert c.words(3)==(site_class.index(i)+1,p['weight'],p['reference'])
        expected=compact_masks(p['masks'],p['reference']) if compact else bytes(p['masks'])
        assert c.raw(len(expected))==expected
    for expected in domain.sources:
        nodes,root=c.words(2);assert nodes==27 and root<nodes
        built=[];used=[]
        for _ in range(nodes):
            leaf,children=c.words(2);assert children in (0,2)
            if children:
                assert leaf==MAX64;a,b=c.words(2);assert a<len(built) and b<len(built)
                built.append((built[a],built[b]))
            else:
                assert leaf<14;used.append(leaf);built.append(names[leaf])
        assert sorted(used)==list(range(14)) and built[root]==expected
    c.done()

def archive(path,domain,version,session=False,status=None):
    raw=path.read_bytes();assert struct.unpack_from('<QQQ',raw,8)==(1 if session else 2,1,8 if session else 4)
    sections,offsets=framed(raw,b'L3CCST1\0' if session else b'L3CCBL2\0',32,8 if session else 4,b'L3CCSE1\0' if session else b'L3CCBE2\0')
    c=Reader(sections[1]);config_names=CONFIG[:11]+CONFIG[12:] if session else CONFIG
    config=dict(zip(config_names,c.words(len(config_names))))
    assert config['logical_version']==version and config['initial_donors']==1 and config['current_donors']==len(domain.roster)-1
    assert (config['band_min_leaves'],config['band_max_leaves'])==(3,12)
    assert config['construction_max_work']==WORK and config['tile_classes']==4
    assert (config['port_count'],config['mandatory_count'],config['optional_count'])==(7,3,4)
    assert config['max_classes']>=len(domain.literal.patterns) and 1<=config['max_sources']<=64 and 1<=config['max_options']<=64 and 1<=config['max_derivations']<=100000
    if session:
        keys=('search_max_work','search_max_classes','search_tile_classes','search_max_sources','search_max_options','search_max_derivations','max_prefixes','max_extra_witnesses','primary_limit','alternate_limit','domain_limit','query_limit','output_storage','output_collisions','output_max_nodes','output_max_edges')
        extra=dict(zip(keys,c.words(16)));config.update(extra)
        assert tuple(extra[k] for k in ('search_max_work','search_tile_classes','max_prefixes','max_extra_witnesses','primary_limit','alternate_limit','domain_limit','query_limit','output_storage','output_collisions'))==(WORK,4,PREFIXES,WITNESSES,16*MIB,16*MIB,32*MIB,16*MIB,0,0)
        for search_key,build_key in (('search_max_classes','max_classes'),('search_max_sources','max_sources'),('search_max_options','max_options'),('search_max_derivations','max_derivations')):assert 0<extra[search_key]<=config[build_key]
        assert extra['search_max_classes']>=len(domain.literal.patterns) and extra['search_max_sources']>=len(domain.roster)-1 and extra['search_max_derivations']>=max(len(cat['locals']) for cat in domain.catalog)
        assert extra['output_max_nodes']>=27 and extra['output_max_edges']>=26
    else:assert config['domain_limit_bytes']==32*MIB
    c.done();snapshot_identity(sections[2],domain,compact=not session)
    c=Reader(sections[3]);assert c.word()==7;lineage=[]
    for i,p in enumerate(CONTRACT['ports']):
        ordinal,preorder,role,parent,depth,leaves,fr,cr,n=c.words(9)
        assert (ordinal,preorder,role,parent,depth,leaves,n)==(i,p['carrier_preorder'],int(p['role']=='optional'),MAX64 if p['parent'] is None else p['parent'],1 if i==0 else 2 if i in (1,4) else 3,len(p['members']),len(p['members']))
        assert c.words(n)==tuple(p['members']) and 1<=fr<=cr<=version
        lineage.append((fr,cr))
    c.done()
    def annotation(c):
        count=c.word();assert count and count<1000;built=[];uses=[]
        for _ in range(count):
            kind=c.word();assert kind<=2
            if kind==0:
                leaf=c.word();assert leaf<14;built.append(['L',leaf]);uses.append(())
            elif kind==2:
                port=c.word();assert port<7;built.append(['R',port]);uses.append(())
            else:
                a,b=c.words(2);assert a<len(built) and b<len(built) and a!=b
                built.append(['B',built[a],built[b]]);uses.append((a,b))
        visited=set()
        def walk(i):
            assert i not in visited;visited.add(i)
            for child in uses[i]:walk(child)
        walk(count-1);assert len(visited)==count
        return built[-1]
    c=Reader(sections[4]);assert c.word()==7;assert c.words(2)==(1,len(domain.words));compiled=c.words(4);assert all(compiled)
    for i,cat in enumerate(domain.catalog):
        assert c.words(5)==(i,len(cat['locals']),1,domain.counts[i],len(cat['partitions']))
        for part,p in enumerate(cat['partitions']):
            assert c.word()==part
            for side in range(2):assert c.words(c.word())==tuple(p['members'][side])
            for side in range(2):
                assert c.word()==len(p['sides'][side])
                for n,a in enumerate(p['sides'][side]):
                    ordinal,first,preorder=c.words(3);assert ordinal==n and first<len(domain.roster) and preorder<27
                    assert annotation(c)==a
    assert annotation(c)==domain.outside
    assert c.word()==8;shapes=[]
    for i in range(8):
        ordinal,revision,*shape=c.words(6);assert ordinal==(i if i<7 else MAX64) and 1<=revision<=version
        if i<7:assert revision==lineage[i][1]
        shapes.append(tuple(shape))
    assert tuple(sum(row[k] for row in shapes) for k in range(4))==compiled;c.done()
    result=dict(raw=raw,sections=sections,offsets=offsets,config=config,lineage=lineage,compiled=compiled)
    if not session:return result
    c=Reader(sections[5]);head=c.words(13)
    assert head[0]==1 and head[5] in (1,2) and head[6]==sum(head[7:13]) and 0<head[4]<PREFIXES
    assert c.words(3)==(3,1,0)
    numeric_names=tuple('max_prefixes max_extra_witnesses work setup_work control_work restore_work bound_work witness_work prefix_transactions dp_attempts bounds_completed pruned_prefixes exact_leaves_completed identity_skipped max_prefix_depth bound_tiles bound_classes_completed bound_node_class_cells provisional_gains witness_attempts emission_attempts emissions_completed whole_score_attempts whole_scores_completed improvements seed_emission_attempts seed_emissions_completed seed_score_attempts seed_scores_completed verification_work lower_bound upper_bound selected_derivation materialized_nodes materialized_clade_members topology_copy_bytes source_copy_bytes extra_copy_bytes prefix_trace_rows trace_copy_bytes trace_capacity_bytes trace_charge_bytes'.split())
    nums=dict(zip(numeric_names,c.words(len(numeric_names))))
    flags=dict(zip(('selected_derivation_available','lower_bound_available','returned_identity','witness_verified','completed','optimal','improved','cancelled'),c.words(8)))
    assert all(x in (0,1) for x in flags.values())
    assert (flags['witness_verified'],flags['completed'],flags['optimal'],flags['cancelled'])==(1,0,0,0)
    assert nums['max_prefixes']==PREFIXES and nums['max_extra_witnesses']==WITNESSES
    assert head[1]==head[2]+nums['work']<=WORK
    assert nums['work']==head[6]+sum(nums[k] for k in ('setup_work','control_work','restore_work','bound_work','witness_work'))
    assert head[4]==nums['prefix_transactions']==nums['dp_attempts']==nums['bounds_completed']
    verification_status,resolution=c.words(2);assert verification_status==2 and resolution in (0,1,2)
    score_keys=tuple('nodes edges physical_leaves logical_leaves payloads sites classes observation_entries work score ua_score row_scan_work pattern_work pattern_entries pattern_probes pattern_comparisons pattern_scratch_bytes row_prepare_work row_active_entries row_state_updates row_sort_comparisons row_peak_active row_state_bytes row_active_bytes row_snapshot_bytes'.split())
    verification=dict(zip(score_keys,c.words(len(score_keys))));assert c.words(2)==(1,1);c.done()
    assert verification['logical_leaves']==14 and verification['sites']==len(domain.literal.reference) and verification['classes']==len(domain.literal.patterns)
    assert verification['score']==nums['upper_bound'] and verification['ua_score']<=verification['score']
    if status is not None:
        assert (head[1],head[3],head[4],head[5])==tuple(int(status[k]) for k in ('work','advances','prefixes_completed','retained_budget'))
        assert (verification['score'],verification['ua_score'])==(int(status['total']),int(status['ua']))
    c=Reader(sections[6]);count=c.word();assert 0<count<=7
    frames=[c.words(6) for _ in range(count)];c.done();chosen=[]
    for i,(port,choice,next_local,available,rank,ident) in enumerate(frames):
        assert port<7 and available in (0,1) and ident in (0,1) and (available or rank==0)
        assert rank<len(domain.words)
        assert i==0 or frames[i-1][0]<port
        if i+1<count:
            assert choice<len(domain.catalog[port]['locals']) and next_local==choice+1;chosen.append((port,choice))
        else:
            assert choice==MAX64 and next_local<len(domain.catalog[port]['locals'])
            assert domain.completions(tuple(chosen)+((port,next_local),))
    if status is not None:assert frames[-1][0]==int(status['next_port']) and frames[-1][2]==int(status['next_local_selector'])
    c=Reader(sections[7]);assert c.word()==1;n=c.word();assert 0<n<=7;last=tuple(c.words(2) for _ in range(n));depth,fa,first,wa,words,bound=c.words(6);c.done()
    completions=domain.completions(last);assert depth==n and completions and fa==wa==1 and first==completions[0][0] and words==len(completions)
    assert bound<=min(domain.scores[rank][0] for rank,_,_ in completions)
    c=Reader(sections[8]);role,n=c.words(2);incumbent=tuple(c.words(2) for _ in range(n));available,rank,returned,total,ua=c.words(5);c.done()
    assert role==head[5] and available==1 and returned in (0,1) and rank<len(domain.words)
    assert incumbent==domain.words[rank][0] and domain.scores[rank][:2]==(total,ua)==(verification['score'],verification['ua_score'])
    assert returned==int(rank==0) and flags['returned_identity']==returned and nums['selected_derivation']==rank and flags['selected_derivation_available']==available
    result.update(head=head,numerics=nums,flags=flags,frames=frames,last=last,incumbent=incumbent,rank=rank,total=total,ua=ua)
    return result


class ConditionalWorkflow(ConditionalCli):
    def test_bounded_conditional_workflow(self):
        self.root=ARTIFACTS;self.inputs=self.root/'literal-inputs';self.inputs.mkdir()
        self.literal={name:Literal(i) for i,name in enumerate(('active','absent'))}
        self.assertEqual(sum(len(s['words']) for s in CONTRACT['stages'])*2,258)
        domains={(name,tuple(range(stage['source_count']))):Domain(literal,list(range(stage['source_count']))) for name,literal in self.literal.items() for stage in CONTRACT['stages']}
        get=lambda name,roster:domains.get((name,tuple(roster))) or Domain(self.literal[name],roster)
        provided=self.invoke('inert-14-PB-provider',provider=True);self.assertEqual(provided.stderr,'')
        paths={name:[self.inputs/f'{name}-{i}.pb' for i in range(7)] for name in self.literal}
        self.assertEqual(sorted(p.name for p in self.inputs.iterdir()),sorted(p.name for row in paths.values() for p in row))
        immutable={};owned=[];numeric={}
        for name,literal in self.literal.items():
            for p,tree in zip(paths[name],literal.sources):
                self.assertEqual(decode_native(p.read_bytes(),literal.reference_bytes,literal.identity),(tree,literal.masks));immutable[p]=p.read_bytes()
        # Two fully weighted cases contain all canonical optional activity and
        # both mandatory sibling contexts. DP, not the provider, supplies winners.
        for name in ('active','absent'):
            d0,d1,d2=[get(name,list(range(n))) for n in (2,3,4)]
            output=self.root/f'{name}-weighted.pb';script=setup(paths[name])+begin()+'rs_conditional_chart_builder_status(builder);'
            script+=add(paths[name][2])+'rs_conditional_chart_builder_status(builder);'+add(paths[name][3])+'rs_conditional_chart_builder_status(builder);'
            script+=search()+retire_builder()+'rs_conditional_chart_advance_parallel(search,0,4);'
            script+=f'rs_conditional_chart_advance_parallel(search,{MAX64},4);'+finish(output)
            actual=self.invoke('weighted-'+name,script);self.empty(actual);self.parallel(actual,4,required=True)
            self.update(self.one(actual,'rs_conditional_chart_builder_begin'),d0,1)
            for i,(domain,row,prior) in enumerate(zip((d1,d2),self.rows(actual,'rs_conditional_chart_builder_add'),(d0,d1)),2):self.update(row,domain,i,prior)
            for i,domain in enumerate((d0,d1,d2),1):self.statuses(actual,domain,i)
            start=self.one(actual,'rs_conditional_chart_search');self.shape(start,SEARCH,('phase','status','outcome','stop','stop_error'))
            self.values(start,version=3,prefixes_completed=0,total=d2.identity[0],ua=d2.identity[1]);self.assertGreater(int(start['projection_work']),0);self.assertGreater(int(start['projection_copy_bytes']),0)
            self.pure_search(start,self.rows(actual,'rs_conditional_chart_advance_parallel')[0])
            end=self.one(actual,'rs_conditional_chart_finish');self.shape(end,('session',)+S,('session','phase','status','outcome','stop','stop_error'));self.values(end,session='search')
            self.progress(end,d2,3,finished=True,complete=True);self.owned(actual,output,d2,d2.best);owned.append((output,d2,d2.best));numeric[name]=end
        # Canonical row order, ASCII token whitespace and exact duplicate source
        # do not create choices. A distinct outside-only source grows roster only.
        literal=self.literal['active'];d0=get('active',[0,1]);d4=get('active',[0,1,4]);canonical=self.root/'canonical.pb'
        marked='  '+', '.join(' '+row.split(':')[0]+' : 0'+row.split(':')[1]+' ' for row in plan(True).split(','))+'  '
        script=setup(paths['active'])+begin(marked)+'rs_conditional_chart_builder_status(builder);'+add(paths['active'][0],False)+'rs_conditional_chart_builder_status(builder);'
        script+=add(paths['active'][4])+'rs_conditional_chart_builder_status(builder);'+search()+retire_builder()+f'rs_conditional_chart_advance(search,{MAX64});'+finish(canonical)
        actual=self.invoke('canonical-reversed-plan-duplicate-and-outside-roster',script);self.empty(actual)
        updates=self.rows(actual,'rs_conditional_chart_builder_add');self.assertEqual(len(updates),2);self.update(updates[0],d0,1,d0,duplicate=True);self.update(updates[1],d4,2,d0)
        groups=self.statuses(actual,d0,1);self.assertEqual(len(groups),2)
        self.assertEqual([self.payload(r) for r in groups[0][1]],[self.payload(r) for r in groups[1][1]])
        finalports=self.statuses(actual,d4,2)[0][1];self.assertEqual([r['family_revision'] for r in finalports],['1']*7);self.assertEqual([r['compiled_revision'] for r in finalports],['1']*7)
        self.progress(self.one(actual,'rs_conditional_chart_finish'),d4,2,True,True);self.owned(actual,canonical,d4,0);owned.append((canonical,d4,0))

        # One actual facade session at a time. OLD is durable before any append;
        # NEW uses its own separately saved BANK and history at the same plan/band.
        old=get('absent',[0,1]);six=get('absent',[0,1,6]);middle=get('absent',[0,1,6,2]);new=get('absent',[0,1,6,2,3])
        self.assertEqual(len(six.words),6);self.assertEqual(six.changed(old),([2],[0,1,2]));self.assertEqual(len(new.words),100)
        old_bank=self.root/'old.bank';new_bank=self.root/'new.bank';old_builder=self.root/'old.builder';new_builder=self.root/'new.builder';old_state=self.root/'old.session';new_state=self.root/'new.session'
        old_output=self.root/'producer-old.pb';new_output=self.root/'producer-new.pb'
        script=setup(paths['absent'])+f'rs_part_bank_checkpoint(bank,{quote(old_bank)});'+begin()+'rs_conditional_chart_builder_status(builder);'
        script+=f'rs_conditional_chart_builder_checkpoint(builder,{quote(old_builder)});'+search()+'rs_conditional_chart_advance(search,1);rs_conditional_chart_status(search);'
        script+=f'rs_conditional_chart_checkpoint(search,{quote(old_state)});rs_conditional_chart_drop(search);'
        for index in (6,2,3):script+=add(paths['absent'][index])+'rs_conditional_chart_builder_status(builder);'
        script+=f'rs_part_bank_checkpoint(bank,{quote(new_bank)});rs_conditional_chart_builder_checkpoint(builder,{quote(new_builder)});'
        script+=search()+'rs_conditional_chart_advance_parallel(search,1,4);rs_conditional_chart_status(search);'
        script+=f'rs_conditional_chart_checkpoint(search,{quote(new_state)});'+retire_builder()+'rs_conditional_chart_advance(search,0);'
        script+=f'rs_conditional_chart_advance_parallel(search,{MAX64},4);'+finish(new_output)
        # Reread OLD from only its saved BANK after every original source name,
        # NEW builder and NEW search have retired. This supplies scalar calibration.
        script+=session_restore(old_bank,old_state)+'rs_part_bank_retire(bank);'+f'rs_conditional_chart_advance(search,{MAX64});'+finish(old_output)
        producer=self.invoke('old-pin-append6-2-3-new-pin-and-owned-retirement',script);self.empty(producer);self.parallel(producer,4,required=True)
        for i,(domain,row,prior) in enumerate(zip((six,middle,new),self.rows(producer,'rs_conditional_chart_builder_add'),(old,six,middle)),2):self.update(row,domain,i,prior)
        self.update(self.one(producer,'rs_conditional_chart_builder_begin'),old,1)
        old_status=self.statuses(producer,old,1)[0];new_status=self.statuses(producer,new,4)[0]
        six_status=self.statuses(producer,six,2)[0]
        for i,row in enumerate(six_status[1]):
            self.values(row,family_revision=2 if i==2 else 1,compiled_revision=2 if i in (0,1,2) else 1)
        saved_old_builder=archive(old_builder,old,1);saved_new_builder=archive(new_builder,new,4)
        checkpoints=self.rows(producer,'rs_conditional_chart_builder_checkpoint');self.assertEqual(len(checkpoints),2)
        self.persist(checkpoints[0],saved_old_builder);self.persist(checkpoints[1],saved_new_builder)
        statuses=self.rows(producer,'rs_conditional_chart_status');self.assertEqual(len(statuses),2)
        for row,domain,version in zip(statuses,(old,new),(1,4)):
            self.shape(row,S,('phase','status','outcome','stop','stop_error'));self.progress(row,domain,version)
            self.values(row,phase='paused',status='incomplete',outcome='retained_incomplete',stop='none',stop_error='none',stop_error_offset=0,prefixes_completed=1,completed=0,optimal=0,last_prefix_present=1)
        saved_old=archive(old_state,old,1,True,statuses[0]);saved_new=archive(new_state,new,4,True,statuses[1])
        session_saves=self.rows(producer,'rs_conditional_chart_checkpoint');self.assertEqual(len(session_saves),2)
        self.assertEqual(self.persist(session_saves[0],saved_old,True),{k:statuses[0][k] for k in S})
        self.assertEqual(self.persist(session_saves[1],saved_new,True),{k:statuses[1][k] for k in S})
        self.pure_search(statuses[1],self.rows(producer,'rs_conditional_chart_advance')[1])
        restored=self.persist(self.one(producer,'rs_conditional_chart_restore'),saved_old,True,True);self.assertEqual(restored,{k:statuses[0][k] for k in S})
        ends=self.rows(producer,'rs_conditional_chart_finish');self.assertEqual(len(ends),2)
        for row,domain,version,out in zip(ends,(new,old),(4,1),(new_output,old_output)):
            self.progress(row,domain,version,True,True);self.owned(producer,out,domain,domain.best);owned.append((out,domain,domain.best))
        old_scalar_work=int(self.rows(producer,'rs_conditional_chart_advance')[-1]['work'])
        self.assertEqual(old_scalar_work,int(ends[-1]['work']))
        for path in (old_bank,new_bank,old_builder,new_builder,old_state,new_state):immutable[path]=path.read_bytes()

        # Two fresh search restores cross worker counts, then one further fresh
        # process starts both old/new manifest searches independently.
        for label,domain,version,bank,state,saved,workers,direct in (
                ('old',old,1,old_bank,old_state,saved_old,4,ends[1]),('new',new,4,new_bank,new_state,saved_new,1,ends[0])):
            output=self.root/f'fresh-{label}-session.pb'
            script=session_restore(bank,state)+'rs_conditional_chart_status(search);rs_part_bank_retire(bank);'
            script+=f'rs_conditional_chart_advance_parallel(search,0,{workers});rs_conditional_chart_advance_parallel(search,{MAX64},{workers});'+finish(output)
            actual=self.invoke('fresh-'+label+'-session-owned-roster',script);self.empty(actual);self.parallel(actual,workers,required=workers==4)
            restored=self.persist(self.one(actual,'rs_conditional_chart_restore'),saved,True,True);self.assertEqual(restored,{k:statuses[0 if label=='old' else 1][k] for k in S})
            self.pure_search(self.one(actual,'rs_conditional_chart_status'),self.rows(actual,'rs_conditional_chart_advance_parallel')[0])
            end=self.one(actual,'rs_conditional_chart_finish');self.progress(end,domain,version,True,True)
            for key in ('prefixes_completed','selected_rank_available','selected_rank','total','ua','stop','completed','optimal','improved','last_prefix_present'):self.assertEqual(end[key],direct[key],key)
            self.assertGreaterEqual(int(end['work']),int(restored['work']))
            self.owned(actual,output,domain,domain.best);owned.append((output,domain,domain.best))
        script='';manifest_outputs=[]
        for label,domain,version,bank,state,workers in (('old',old,1,old_bank,old_builder,1),('new',new,4,new_bank,new_builder,4)):
            output=self.root/f'fresh-{label}-builder.pb';manifest_outputs.append((output,domain,domain.best))
            script+=builder_restore(bank,state)+'rs_conditional_chart_builder_status(builder);'+search()+retire_builder()
            script+=f'rs_conditional_chart_advance_parallel(search,{MAX64},{workers});'+finish(output)
        actual=self.invoke('fresh-old-and-new-builder-independent-searches',script);self.empty(actual)
        for i,(domain,version,saved,output) in enumerate(zip((old,new),(1,4),(saved_old_builder,saved_new_builder),manifest_outputs)):
            self.persist(self.rows(actual,'rs_conditional_chart_builder_restore')[i],saved,False,True)
            self.statuses(actual,domain,version);self.progress(self.rows(actual,'rs_conditional_chart_finish')[i],domain,version,True,True);self.owned(actual,output[0],domain,domain.best)
        owned.extend(manifest_outputs)
        # One owner-only replay after producer processes and all source bindings
        # retired checks full masks/reference, full TOTAL/UA and no bank dependency.
        script=''
        for i,(path,domain,rank) in enumerate(owned):script+=load(path,f'owned{i}')+f'rs_score(owned{i});rs_drop(owned{i});'
        actual=self.invoke('fresh-owned-PB-only-reload',script+'objects;');self.empty(actual)
        self.assertEqual([(int(r['total']),int(r['ua'])) for r in self.rows(actual,'rs_score')],[d.scores[r][:2] for _,d,r in owned])

        # Genuine hard stops retain only complete verified whole witnesses. Zero
        # hard-prefix admission may already stop; it is not positively advanced.
        script=setup(paths['absent'])+begin();hard_outputs=[]
        for pc,wc in ((0,WITNESSES),(7,WITNESSES),(PREFIXES,0)):
            output=self.root/f'hard-{pc}-{wc}.pb';hard_outputs.append(output);script+=search(pc,wc)
            if pc:script+=f'rs_conditional_chart_advance(search,{MAX64});'
            script+=finish(output,False)
        script+=retire_builder()+'objects;'
        actual=self.invoke('hard-prefix-and-witness-stops',script);self.empty(actual)
        for row,path,(pc,wc) in zip(self.rows(actual,'rs_conditional_chart_finish'),hard_outputs,((0,WITNESSES),(7,WITNESSES),(PREFIXES,0))):
            self.values(row,phase='finished',status='incomplete',outcome='retained_incomplete',completed=0,optimal=0,stop='prefix_limit' if pc!=PREFIXES else 'witness_limit',stop_error='resource_limit')
            self.assertLessEqual(int(row['prefixes_completed']),pc)
            self.owned(actual,path,old)
        cap=old_scalar_work-1;self.assertGreater(cap,0);output=self.root/'hard-WORK.pb'
        script=setup(paths['absent'])+begin()+search()+'rs_conditional_chart_advance(search,1);'+retire_builder()+f'rs_conditional_chart_advance(search,{MAX64});'+finish(output)
        actual=self.invoke('same-scalar-stage-WORK-minus-one',script,('--max-node-site-work',cap),expected=None)
        admitted=bool(self.rows(actual,'rs_conditional_chart_search'))
        if admitted:
            self.assertEqual(actual.returncode,0);self.empty(actual);row=self.one(actual,'rs_conditional_chart_finish')
            self.values(row,phase='finished',status='incomplete',outcome='retained_incomplete',stop='resource_limit',stop_error='resource_limit',completed=0,optimal=0)
            self.assertLessEqual(int(row['work']),cap);self.owned(actual,output,old)
        else:
            self.assertEqual(actual.returncode,1);self.assertFalse(output.exists());self.assertEqual(self.rows(actual,'rs_conditional_chart_finish'),[]);self.assertIn('committed_commands=',actual.stderr)
        (self.root/'WORK-actual-prefix.json').write_text(json.dumps(dict(cap=cap,scalar_complete_advance_work=old_scalar_work,search_admitted=admitted,claim='Search hard-stop only if admitted; otherwise observed separate construction prefix under the global ceiling.'),indent=2)+'\n')
        for label,flag in (('domain','--controller-bytes'),('score','--score-bytes'),('output','--output-bytes')):
            absent=self.root/f'tiny-{label}-absent.pb';script=setup(paths['absent'])+begin()+search()+finish(absent)
            actual=self.invoke('positive-tiny-'+label,script,(flag,1),expected=1)
            self.assertFalse(absent.exists());self.assertIn('committed_commands=',actual.stderr);self.assertNotIn('ownership imbalance',actual.stderr)
        actual=self.invoke('controller-zero-is-usage',setup(paths['absent'])+begin(),('--controller-bytes',0),expected=2)
        self.assertEqual(actual.stdout,'');self.assertIn('usage',actual.stderr.lower());self.assertNotIn('committed_commands=',actual.stderr)

        # Every one of eight session sections receives a genuinely changed,
        # independently invalid field, with fresh integrity and same old BANK.
        mutations={1:(saved_old['offsets'][1]+3*8,4),2:(saved_old['offsets'][2],3),3:(saved_old['offsets'][3]+3*8,1),4:(saved_old['offsets'][4],8),
                   5:(saved_old['offsets'][5],0),6:(saved_old['offsets'][6],0),7:(saved_old['offsets'][7],0),8:(saved_old['offsets'][8],0)}
        forbidden=load(paths['absent'][0],'forbidden')
        for tag,(offset,value) in mutations.items():
            self.assertNotEqual(struct.unpack_from('<Q',saved_old['raw'],offset)[0],value)
            payload=changed_word(saved_old['raw'],offset,value);path=self.root/f'bad-session-section{tag}.bin';path.write_bytes(payload)
            actual=self.invoke('reject-session-section-'+str(tag),session_restore(old_bank,path)+forbidden,expected=1)
            self.rejected(actual,'rs_conditional_chart_restore',1);self.assertEqual(path.read_bytes(),payload)
        for label,script,command in (
                ('old-session-new-roster',session_restore(new_bank,old_state),'rs_conditional_chart_restore'),
                ('new-builder-old-roster',builder_restore(old_bank,new_builder),'rs_conditional_chart_builder_restore')):
            actual=self.invoke(label,script+forbidden,expected=1);self.rejected(actual,command,1)
        actual=self.invoke('builder-checkpoint-no-replace',builder_restore(old_bank,old_builder)+f'rs_conditional_chart_builder_checkpoint(builder,{quote(old_builder)});'+forbidden,expected=1)
        self.rejected(actual,'rs_conditional_chart_builder_checkpoint',2)
        actual=self.invoke('conditional-name-wrong-strict-mode',setup(paths['absent'])+begin()+'rs_chart_builder_status(builder);'+forbidden,expected=1)
        self.rejected(actual,'rs_chart_builder_status')
        actual=self.invoke('builder-shared-namespace-bank-collision',setup(paths['absent'])+begin(name='bank')+forbidden,expected=1)
        self.rejected(actual,'rs_conditional_chart_builder_begin')

        # Authored fourteen-form success, once-only commits, constant folding and
        # whole-submission rejection stay separate from runtime handle checks.
        once_builder=self.root/'once.builder';once_session=self.root/'once.session';once_output=self.root/'once.pb'
        commands=[f'rs_part_bank_restore(bank,{quote(old_bank)});',
            f'rs_conditional_chart_builder_restore(builder,bank,lo,hi,marked,{quote(old_builder)});',
            'rs_conditional_chart_builder_status(builder);',
            f'load(raw,{quote(paths["absent"][0])});','rs_fold_input(incoming,raw);','drop(raw);',
            'rs_conditional_chart_builder_add(builder,incoming);','rs_drop(incoming);',
            f'rs_conditional_chart_builder_checkpoint(builder,{quote(once_builder)});',
            'rs_conditional_chart_search(search,builder,hard,extra);','rs_conditional_chart_advance(search,0);',
            'rs_conditional_chart_advance_parallel(search,1,one);','rs_conditional_chart_status(search);',
            f'rs_conditional_chart_checkpoint(search,{quote(once_session)});','rs_conditional_chart_drop(search);','rs_conditional_chart_builder_drop(builder);',
            f'rs_conditional_chart_restore(search,bank,lo,hi,marked,{quote(once_session)});',
            f'rs_conditional_chart_advance_parallel(search,{MAX64},4);','rs_conditional_chart_finish(winner,search);','rs_conditional_chart_drop(search);','rs_score(winner);',
            f'rs_checkpoint(winner,{quote(once_output)});','rs_drop(winner);',
            'rs_conditional_chart_builder_begin(builder,bank,lo,hi,marked);','rs_conditional_chart_builder_drop(builder);','rs_part_bank_retire(bank);','objects;']
        constants=f'const lo=1+2;const hi=lo*4;const hard=100*100;const extra=10*10;const one=2-1;const marked={quote(plan())};'
        actual=self.invoke('all-fourteen-forms-commit-once',constants+''.join(commands)+'rs_conditional_chart_status(search);'+forbidden,expected=1)
        self.assertIn(f'committed_commands={len(commands)};',actual.stderr);self.assertNotIn('loaded forbidden ',actual.stdout)
        self.values(self.rows(actual,'objects')[-1],graphs=0,folds=0,has_part_bank=0,private_owned_bytes=0,private_reserved_bytes=0)
        for command in ('builder_begin','builder_add','builder_status','builder_drop','search','advance','advance_parallel','status','finish','drop','builder_checkpoint','builder_restore','checkpoint','restore'):
            self.assertTrue(self.rows(actual,'rs_conditional_chart_'+command),command)
        self.owned(actual,once_output,old,old.best)
        static_path=self.root/'static-must-not-exist.session'
        forms=[('builder_begin','b,bank,lo,hi,marked'),('builder_add','b,donor'),('builder_status','b'),('builder_drop','b'),('search','s,b,hard,extra'),('advance','s,1'),('advance_parallel','s,1,4'),('status','s'),('finish','dest,s'),('drop','s'),('builder_checkpoint','b,path'),('builder_restore','b,bank,lo,hi,marked,path'),('checkpoint','s,path'),('restore','s,bank,lo,hi,marked,path')]
        valid=constants+f'const path={quote(static_path)};'+''.join('rs_conditional_chart_'+name+'('+args+');' for name,args in forms)+' '*5000
        actual=self.invoke('silent-check-all-fourteen',valid,check=True);self.assertEqual((actual.stdout,actual.stderr),('',''));self.assertFalse(static_path.exists())
        for name,args in forms:
            words=args.split(',');bad=','.join(words[:-1]) if len(words)>1 else args+',1'
            malformed='rs_conditional_chart_'+name+'('+bad+');'
            actual=self.invoke('static-arity-'+name,'help;'+valid+malformed+forbidden,expected=1)
            self.assertEqual(actual.stdout,'');self.assertIn('committed_commands=0;',actual.stderr);self.assertFalse(static_path.exists())
        actual=self.invoke('optional-without-mandatory-parent',setup(paths['absent'])+begin('O:3')+forbidden,expected=1)
        self.rejected(actual,'rs_conditional_chart_builder_begin')
        for workers in (0,65,-1):
            actual=self.invoke('static-worker-domain-'+str(workers),'help;'+valid+f'rs_conditional_chart_advance_parallel(s,1,{workers});'+forbidden,expected=1)
            self.assertEqual(actual.stdout,'');self.assertIn('committed_commands=0;',actual.stderr);self.assertFalse(static_path.exists())
        for path,before in immutable.items():self.assertEqual(path.read_bytes(),before,str(path))
        self.assertEqual(list(self.root.glob('*.tmp.*')),[])
        self.assertEqual(type(self).children,EXPECTED_CHILDREN)
        (self.root/'result-summary.json').write_text(json.dumps(dict(children=self.children,main_literal_vectors=258,standard_active_words=[4,25,100],incremental_words=6,
            paired_rosters=dict(old=[0,1],new=[0,1,6,2,3]),owned_outputs=len(owned)+1,limits='All closed C321 limits held; no science/timing improvement or exact pruning-count requirement.',
            coverage='Fourteen authored forms, independent active language and whole physical vectors, real optional absence, genuine D/C reuse, fresh own-roster archives, all8session sections, no-refuel, owned reload, exact26 runtime keys.'),indent=2)+'\n')


if __name__=='__main__':
    parser=argparse.ArgumentParser();parser.add_argument('--larch3',type=Path,required=True);parser.add_argument('--provider',type=Path,required=True);parser.add_argument('--artifacts',type=Path)
    OPTIONS,remaining=parser.parse_known_args();OPTIONS.larch3=OPTIONS.larch3.resolve(strict=True);OPTIONS.provider=OPTIONS.provider.resolve(strict=True)
    directory=Path(__file__).resolve().parent
    contract_path=directory/'rs_conditional_chart_public_contract.json';contract_bytes=contract_path.read_bytes()
    assert len(contract_bytes)==747408 and hashlib.sha256(contract_bytes).hexdigest()=='7f32c91b03b677dcf7479c480859af57885529ad9f156a8ad47f69b78a2555bc'
    CONTRACT=json.loads(contract_bytes)
    if OPTIONS.artifacts:OPTIONS.artifacts.mkdir(parents=True,exist_ok=True)
    ARTIFACTS=Path(tempfile.mkdtemp(prefix='ogi-conditional-chart-cli-',dir=OPTIONS.artifacts))
    (ARTIFACTS/'original.py').write_bytes(Path(__file__).read_bytes());(ARTIFACTS/'public-contract.json').write_bytes(contract_bytes)
    (ARTIFACTS/'source-pins.json').write_text(json.dumps(dict(test=digest(__file__),contract=digest(contract_path),closed_helper=CLOSED_HELPER_PIN),indent=2)+'\n')
    for number in (signal.SIGTERM,signal.SIGINT):signal.signal(number,interrupted)
    print('conditional_chart_cli retained_artifacts='+str(ARTIFACTS),flush=True)
    unittest.main(argv=[sys.argv[0],*remaining])
