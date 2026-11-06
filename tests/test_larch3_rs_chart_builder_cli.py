#!/usr/bin/env python3
"""Independent App353 builder authored workflow; ROOT executes after source-first.

The inert native provider supplies ordinary PB graphs only. Literal source
contexts, full observations, an independent finite tuple language and whole-tree
endpoint DP supply expectations. Author verification is HOST AST/hash only.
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
MAX64 = (1 << 64)-1
WORK = 5294967296
PREFIXES = 10000
WITNESSES = 100
LIMITS = ('--memory-bytes',str(64*MIB),'--aggregate-bytes',str(512*MIB),
          '--controller-bytes',str(32*MIB),'--score-bytes',str(16*MIB),
          '--output-bytes',str(16*MIB),'--merge-bytes',str(32*MIB),
          '--seed-bytes',str(16*MIB),'--working-bytes',str(16*MIB),
          '--max-node-site-work',str(WORK),'--tile-sites','4','--workers','4','--storage','chain')
B = tuple('version donors ports partitions options compiled_nodes compiled_partitions compiled_slots compiled_alternatives domain_current_bytes domain_peak_bytes ready'.split())
U = tuple('before_version work compatibility_work index_work selection_work delta_work family_work compile_work control_work copied_bytes growth_copied_bytes changed_ports rebuilt_ports reused_ports rebuilt_families reused_families new_source_maps reused_source_maps compiled_nodes_new compiled_nodes_shared attempted completed changed source_added whole_duplicate domain_grew root_rebuilt cancelled'.split())
PORT = tuple('ordinal carrier_cut parent depth leaves partitions options derivations family_revision compiled_revision'.split())
SEARCH = tuple('version projection_work projection_copy_bytes shared_domain_bytes phase work prefixes_completed next_depth next_ordinal retained_budget total ua'.split())
PERSIST = tuple('work io_work identity_work structure_work rebuild_work bytes mapped_bytes copy_bytes io_peak_bytes attempted completed published restored integrity_checked snapshot_matched cancelled'.split())
CONFIG = tuple('content_version initial_donors donors min_leaves max_leaves max_work max_classes tile_classes max_sources max_options max_derivations port_count domain_limit_bytes'.split())
PHASE_WORK = tuple('compatibility_work index_work selection_work delta_work family_work compile_work control_work'.split())
CALL_PLAN = {'provider':1,'three_growth_workflows':3,'old_snapshot_new_version':1,
             'fresh_builder':2,'fresh_old_and_new_search':2,'owned_reload':1,
             'hard_caps':1,'frozen_work':1,'tiny_domain_and_query':2,'exact_domain':1,
             'four_manifest_corruptions':4,'two_roster_mismatches':2,'no_replace':1,
             'all_seven_once_commit':1,'silent_check':1,'seven_static_zeroeffects':7,
             'lost_frozen_clade':1,'namespace':1}
EXPECTED_CHILDREN = 33
CONTRACT = OPTIONS = ARTIFACTS = None
OLD_CONTROL = ('phase', 'stop', 'status', 'outcome', 'scope', 'session', 'bank_generation', 'bank_current', 'advances', 'prefixes_completed', 'next_depth', 'next_ordinal', 'retained_budget', 'retained', 'total', 'ua', 'completed', 'optimal', 'improved', 'cancelled', 'stop_error', 'stop_offset', 'max_work', 'max_prefixes', 'max_extra_witnesses', 'work', 'admission_work', 'kernel_work', 'initial_work', 'setup_work', 'control_work', 'restore_work', 'bound_work', 'witness_work', 'verification_work', 'prefix_transactions', 'dp_attempts', 'bounds_completed', 'pruned_prefixes', 'exact_leaves_completed', 'identity_skipped', 'witness_attempts', 'whole_scores_completed', 'improvements', 'lower_bound_available', 'lower_bound', 'upper_bound', 'selected_derivation_available', 'selected_derivation', 'domain_current_bytes', 'domain_peak_bytes', 'query_current_bytes', 'query_peak_bytes', 'reserved_bytes', 'published', 'result_slot', 'result_generation', 'total_ns')
OLD_PERSIST = ('phase', 'status', 'scope', 'trusted_saved_computation', 'session', 'bank_generation', 'bank_current', 'advances', 'prefixes_completed', 'next_depth', 'next_ordinal', 'retained_budget', 'total', 'ua', 'search_work', 'admission_work', 'search_max_work', 'max_prefixes', 'max_extra_witnesses', 'persistence_completed', 'archive_published', 'restored', 'integrity_checked', 'snapshot_matched', 'cancelled', 'work', 'io_work', 'identity_work', 'structure_work', 'rebuild_work', 'verification_work', 'bytes', 'mapped_bytes', 'copy_bytes', 'io_peak_bytes', 'saved_domain_limit_bytes', 'saved_query_limit_bytes', 'primary_limit_bytes', 'alternate_limit_bytes', 'domain_current_bytes', 'domain_peak_bytes', 'query_current_bytes', 'query_peak_bytes', 'reserved_bytes', 'total_ns')
CLOSED_PINS = [('test_larch3_rs_chart_parallel_cli.py', 36606, 'ac99b3177e3fd55e39f891fc2918ce29cd6826b6f9a108d1b480b3f7dcff1a23'), ('test_larch3_rs_chart_session_cli.py', 41725, 'aaa11f4eea22929fb8d0e6e4bf8a77d2088d3e2d8a9585e8103c708b9962e0a2'), ('rs_chart_oracle.py', 14382, 'd32bd0e812a950ec5917a85d60e9df357ff7155ccc8b6402a47bf20b7958f5eb'), ('rs_chart_optimize_oracle.py', 11996, 'd72b5b5e40982e529e863d25d744b4e082334c7792d355eae77980f1bf6bf393'), ('test_larch3_rs_part_bank_add_chart_cli.py', 19878, '282da1e121c00f2b8cb5bc173976c59009ed1016af3b1c666bc335e7dec4e6b6'), ('rs_chart_session_public_contract.json', 70520, 'a18ae843079f6b8ae7796513028ac66dd41f4f3a6f6f2cb9dd2e20f5dbe5b01c')]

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


def source_tree(word,outside=False):
    roots = []
    for port,variant in enumerate(word):
        a,b,c,d = (f'builder-leaf-{4*port+i:03d}' for i in range(4))
        roots.append((((a,b),c),d) if variant==0 else (((a,b),d),c) if variant==1 else ((a,b),(c,d)))
    order = (0,2,1,3) if outside else (0,1,2,3)
    return ((roots[order[0]],roots[order[1]]),(roots[order[2]],roots[order[3]]))


def objective(tree,masks,reference):
    totals,uas = [],[]
    for site,base in enumerate(reference):
        costs = root_costs(tree,masks,site);inside = min(costs)
        ua = int(costs[base]!=inside)
        total = min(costs[k]+(k!=base) for k in range(4))
        assert total==inside+ua
        totals.append(total);uas.append(ua)
    return sum(totals),sum(uas),tuple(totals),tuple(uas)


class Literal:
    def __init__(self,kind):
        self.kind = kind;self.spec = CONTRACT['data'][kind]
        d = self.spec
        self.reference = tuple(d['reference_states'])
        self.reference_bytes = bytes(b'ACGT'[x] for x in self.reference)
        self.identity = d['reference_identity'].encode()
        self.masks = {name:tuple(row) for name,row in zip(d['names'],d['masks'])}
        initial,second = d['initial_contexts'];third = d['third_context']
        self.sources = [source_tree([initial]*4),source_tree([second]*4)]
        for port in range(4):
            word = [initial]*4;word[port] = third
            self.sources.append(source_tree(word))
        self.sources.append(source_tree([initial]*4,outside=True))
        self.values = {}
        for row in d['physical_rows']:
            tree = source_tree(row['word']);value = objective(tree,self.masks,self.reference)
            assert value==(row['total'],row['ua'],tuple(row['site_totals']),tuple(row['site_ua']))
            self.values[tree] = value
        assert len(self.values)==81
        patterns = [(r,tuple(self.masks[name][s] for name in d['names'])) for s,r in enumerate(self.reference)]
        unique = list(dict.fromkeys(patterns))
        assert [patterns.count(p) for p in unique]==d['class_weights']
        assert [unique.index(p) for p in patterns]==d['site_class']
        self.patterns = unique


class Domain:
    """Closed first-contributor partitions, then ordinary complete whole trees.

    No compiled-node shape, pointer, reported bound or native winner supplies the
    grammar or score. Nested options are replaced recursively at exact clades.
    """
    def __init__(self,literal,stage,nested=False):
        self.literal,self.stage,self.nested = literal,stage,nested
        self.band = (4,8 if nested else 4)
        self.sources = literal.sources[:2+stage];self.carrier = self.sources[0]
        self.parts = []
        def select(tree,root=False):
            if isinstance(tree,str):return
            wanted = members(tree)
            if not root and self.band[0]<=len(wanted)<=self.band[1] and all(subtree(t,wanted) is not None for t in self.sources):self.parts.append(wanted)
            select(tree[0]);select(tree[1])
        select(self.carrier,True)
        self.parents = []
        for wanted in self.parts:
            supersets = [(len(other),i) for i,other in enumerate(self.parts) if wanted<other]
            self.parents.append(min(supersets)[1] if supersets else MAX64)
        self.depths = []
        for parent in self.parents:
            depth = 1
            while parent!=MAX64:depth+=1;parent=self.parents[parent]
            self.depths.append(depth)
        self.partitions,self.alternatives,self.options = [],[],[]
        for wanted in self.parts:
            partitions = []
            for source in self.sources:
                root = subtree(source,wanted);key = members(root[0]),members(root[1])
                row = next((x for x in partitions if x[0]==key),None)
                if row is None:row=[key,[],[]];partitions.append(row)
                for slot,child in zip(row[1:],root):
                    if child not in slot:slot.append(child)
            alternatives = [(left,right) for _,lhs,rhs in partitions for left in lhs for right in rhs]
            self.partitions.append(len(partitions));self.options.append(sum(len(lhs)+len(rhs) for _,lhs,rhs in partitions))
            self.alternatives.append(alternatives)
        self.radices = tuple(map(len,self.alternatives))
        by_part = {part:i for i,part in enumerate(self.parts)}
        def compose(tree,choices):
            rank = by_part.get(members(tree))
            if rank is not None:
                left,right = choices[rank]
                return compose(left,choices),compose(right,choices)
            return tree if isinstance(tree,str) else tuple(compose(c,choices) for c in tree)
        self.digits = tuple(itertools.product(*(range(r) for r in self.radices)))
        self.trees = tuple(compose(self.carrier,[self.alternatives[i][digit] for i,digit in enumerate(digits)]) for digits in self.digits)
        self.scores = tuple(literal.values[t] for t in self.trees)
        self.identity = literal.values[self.carrier]
        self.lower = sum(min(s[2][site] for s in self.scores) for site in range(len(literal.reference)))
        expected = literal.spec['stages'][stage]
        assert len(self.digits)==expected['nested_raw_derivations' if nested else 'physical_wholes']
        assert len(set(self.trees))==expected['physical_wholes']
        self.first_rank = min(range(len(self.scores)),key=lambda i:self.scores[i][0])
        assert self.scores[self.first_rank][:2]==(expected['minimum_total'],expected['ua_of_first_minimum'])
        if not nested:assert self.first_rank==expected['flat_first_minimum_ordinal']
        self.truth = self.run()
        assert self.truth['score'][:2]==self.scores[self.first_rank][:2]
        assert self.truth['rank']==self.first_rank

    def bound(self,digits):
        candidates = [i for i,d in enumerate(self.digits) if d[:len(digits)]==digits]
        return sum(min(self.scores[i][2][site] for i in candidates) for site in range(len(self.literal.reference)))

    def run(self,prefix_cap=PREFIXES,witness_cap=WITNESSES):
        rows = [];best = self.identity;tree = self.carrier;rank = gains = skipped = witnesses = 0
        stop = 'root_bound' if self.lower==best[0] else 'prefix_limit' if prefix_cap==0 else None
        def visit(digits):
            nonlocal best,tree,rank,gains,skipped,witnesses,stop
            for digit in range(self.radices[len(digits)]):
                current = digits+(digit,)
                if len(current)==len(self.parts) and not any(current):skipped+=1;continue
                if len(rows)==prefix_cap:stop='prefix_limit';return
                lower = self.bound(current);exact = len(current)==len(self.parts);pruned = lower>=best[0]
                row = dict(depth=len(current),ordinal=digit,lower=lower,exact=exact,pruned=pruned,gain=False)
                rows.append(row)
                if not pruned:
                    if exact:
                        if witnesses==witness_cap:stop='witness_limit';return
                        witnesses+=1;gains+=1;row['gain']=True
                        rank = self.digits.index(current);tree = self.trees[rank];best = self.scores[rank]
                        if self.lower==best[0]:stop='root_bound'
                    else:visit(current)
                row['total'],row['ua'] = best[:2]
                if stop is not None:return
        if stop is None:
            visit(())
            if stop is None:stop='exhausted'
        return dict(rows=rows,score=best,tree=tree,rank=rank,gains=gains,witnesses=witnesses,
                    skipped=skipped,stop=stop,complete=stop in ('root_bound','exhausted'))


def load(path,name):
    return f'load(raw,{quote(path)});rs_fold_input({name},raw);drop(raw);'


def setup(paths):
    return (load(paths[0],'carrier')+
            'rs_part_bank_begin(bank,carrier,clade("builder-leaf-000",4),partitioned);rs_drop(carrier);'+
            load(paths[1],'donor')+'rs_part_bank_add(bank,donor);rs_drop(donor);')


def builder_begin(nested=False,name='builder'):
    return f'rs_chart_builder_begin({name},bank,4,{8 if nested else 4});'


def builder_search(prefixes=PREFIXES,witnesses=WITNESSES):
    return f'rs_chart_builder_search(search,builder,{prefixes},{witnesses});'


def add(path,nested=False,bank=True):
    return (load(path,'incoming')+'rs_chart_builder_add(builder,incoming);'+
            (f'rs_part_bank_add_chart(bank,incoming,4,{8 if nested else 4});' if bank else '')+'rs_drop(incoming);')


def finish(path,objects=True):
    return ('rs_chart_finish(search,winner);rs_chart_drop(search);rs_score(winner);'+
            f'rs_checkpoint(winner,{quote(path)});rs_drop(winner);'+('objects;' if objects else ''))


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


def snapshot_identity(data,literal,sources):
    c=Reader(data);count=c.word();assert count==len(sources)
    aliases=c.words(count);assert aliases==tuple(range(count))
    leaves,sites,classes=c.words(3)
    assert (leaves,sites,classes)==(16,len(literal.reference),len(literal.patterns))
    assert c.blob()==literal.identity
    names=tuple(c.blob().decode() for _ in range(leaves));assert names==tuple(literal.masks)
    assert c.raw(sites)==bytes(literal.reference)
    assert c.words(sites)==tuple(literal.spec['site_class'])
    for index,(reference,masks) in enumerate(literal.patterns):
        representative,weight,base=c.words(3)
        assert (representative,weight,base)==(literal.spec['site_class'].index(index)+1,literal.spec['class_weights'][index],reference)
        assert c.raw(leaves)==bytes(masks)
    source_nodes=[]
    for expected in sources:
        count,root=c.words(2);assert count==31 and root<count
        built=[];used=[]
        for node in range(count):
            leaf,children=c.words(2);assert children in (0,2)
            if children:
                assert leaf==MAX64
                ids=c.words(2);assert all(child<node for child in ids)
                built.append(tuple(built[child] for child in ids))
            else:
                assert leaf<leaves;used.append(leaf);built.append(names[leaf])
        assert sorted(used)==list(range(leaves)) and built[root]==expected
        source_nodes.append(tuple(built))
    c.done();return source_nodes


def manifest(path,domain,status,ports,extra_source=False):
    raw=path.read_bytes();assert struct.unpack_from('<QQQ',raw,8)==(1,1,4)
    sections,offsets=framed(raw,b'L3CBLD1\0',32,4,b'L3CBEND\0')
    c=Reader(sections[1]);config=dict(zip(CONFIG,c.words(13)));c.done()
    assert config['content_version']==1+domain.stage+int(extra_source)
    assert config['initial_donors']==1 and config['donors']==1+domain.stage+int(extra_source)
    assert (config['min_leaves'],config['max_leaves'])==domain.band
    assert config['max_work']==WORK and config['tile_classes']==4
    assert config['domain_limit_bytes']==32*MIB and config['port_count']==len(domain.parts)
    assert 1<=config['max_sources']<=64 and 1<=config['max_options']<=64 and 1<=config['max_derivations']<=100000
    sources=domain.sources+([domain.literal.sources[6]] if extra_source else [])
    nodes=snapshot_identity(sections[2],domain.literal,sources)
    c=Reader(sections[3]);assert c.word()==len(domain.parts)
    saved_ports=[]
    for i,wanted in enumerate(domain.parts):
        row=dict(zip(PORT,c.words(10)));count=c.word();ranks=c.words(count)
        assert row=={k:int(ports[i][k]) for k in PORT}
        assert ranks==tuple(sorted(domain.literal.spec['names'].index(name) for name in wanted))
        assert row['carrier_cut']<len(nodes[0]) and members(nodes[0][row['carrier_cut']])==wanted
        assert 1<=row['family_revision']<=row['compiled_revision']<=config['content_version']
        saved_ports.append(row)
    c.done()
    c=Reader(sections[4]);global_counts=c.words(4);assert c.word()==len(domain.parts)+1
    fragments=tuple(c.words(4) for _ in range(len(domain.parts)+1));c.done()
    assert tuple(sum(row[i] for row in fragments) for i in range(4))==global_counts
    assert global_counts==tuple(int(status[k]) for k in B[5:9]) and all(global_counts)
    return dict(raw=raw,config=config,ports=saved_ports,sections=sections,offsets=offsets)


def search_archive(path,domain,status):
    raw=path.read_bytes();assert struct.unpack_from('<QQ',raw,8)==(1,7)
    sections,offsets=framed(raw,b'L3CHART\0',24,7,b'L3CHEND\0')
    config=struct.unpack('<18Q',sections[1]);controller=struct.unpack('<8Q',sections[2])
    assert config[0]==WORK and config[6:10]==(PREFIXES,WITNESSES,*domain.band)
    assert config[10:14]==(32*MIB,16*MIB,16*MIB,16*MIB)
    keys=('work','admission_work','advances','prefixes_completed','next_depth','next_ordinal','retained_budget')
    assert controller==(1,*(int(status[k]) for k in keys))
    snapshot_identity(sections[4],domain.literal,domain.sources)
    return dict(raw=raw,controller=controller,sections=sections,offsets=offsets)


def changed_word(raw,offset,value,seal=True):
    data=bytearray(raw);struct.pack_into('<Q',data,offset,value)
    if seal:struct.pack_into('<QQ',data,len(data)-24,len(data)-24,fnv(data[:-24]))
    return bytes(data)


class BuilderCli(unittest.TestCase):
    children = 0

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

    def shape(self,row,keys):
        self.assertEqual(tuple(self.payload(row)),tuple(keys),row)
        for key in keys:
            if key=='phase':continue
            self.assertTrue(row[key].isdigit(),(key,row))
            self.assertLessEqual(int(row[key]),MAX64)
            if key in ('ready','attempted','completed','changed','source_added','whole_duplicate','domain_grew',
                       'root_rebuilt','cancelled','published','restored','integrity_checked','snapshot_matched'):
                self.assertIn(row[key],('0','1'))

    def empty(self,actual):
        self.assertEqual(actual.stderr,'',actual.stdout)
        self.values(self.rows(actual,'objects')[-1],graphs=0,folds=0,has_part_bank=0,private_owned_bytes=0,private_reserved_bytes=0)
        for row in self.rows(actual,'rs_chart_drop'):
            self.values(row,domain_current_bytes=0,query_current_bytes=0,published=0)
        for row in self.rows(actual,'rs_chart_builder_drop'):self.assertEqual(self.payload(row),{'dropped':'1'})

    def builder_metric(self,row,domain,version=None,donors=None):
        self.values(row,version=version if version is not None else domain.stage+1,
                    donors=donors if donors is not None else domain.stage+1,
                    ports=len(domain.parts),partitions=sum(domain.partitions),options=sum(domain.options),ready=1)
        for key in B[5:9]:self.assertGreater(int(row[key]),0)
        self.assertGreater(int(row['domain_current_bytes']),0)
        self.assertLessEqual(int(row['domain_current_bytes']),int(row['domain_peak_bytes']))
        self.assertLessEqual(int(row['domain_peak_bytes']),32*MIB)

    def update(self,row,domain,initial=False,duplicate=False,no_growth=False):
        self.shape(row,B+U)
        self.builder_metric(row,domain,domain.stage+2 if no_growth else None,domain.stage+2 if no_growth else None)
        self.values(row,attempted=1,completed=1,cancelled=0)
        self.assertEqual(int(row['work']),sum(int(row[k]) for k in PHASE_WORK))
        self.assertGreater(int(row['work']),0);self.assertLessEqual(int(row['work']),WORK)
        self.assertLessEqual(int(row['growth_copied_bytes']),int(row['copied_bytes']))
        ports=len(domain.parts)
        if initial:
            self.values(row,before_version=0,version=1,donors=1,changed_ports=ports,
                        rebuilt_ports=ports,reused_ports=0,rebuilt_families=ports,reused_families=0,
                        root_rebuilt=1,new_source_maps=2,reused_source_maps=0,compiled_nodes_shared=0)
        elif duplicate:
            # Whole duplicate may do real incoming indexing/staging first.
            self.values(row,before_version=row['version'],changed=0,source_added=0,whole_duplicate=1,
                        domain_grew=0,changed_ports=0,rebuilt_ports=0,reused_ports=ports,
                        rebuilt_families=0,reused_families=ports,root_rebuilt=0,compiled_nodes_new=0)
        elif no_growth:
            self.values(row,before_version=domain.stage+1,changed=1,source_added=1,whole_duplicate=0,
                        domain_grew=0,changed_ports=0,rebuilt_ports=0,reused_ports=ports,
                        rebuilt_families=0,reused_families=ports,root_rebuilt=0,compiled_nodes_new=0,
                        new_source_maps=1,reused_source_maps=domain.stage+2)
        else:
            changed=[domain.stage-1] if not domain.nested else ([0,1],[0,2],[3,4],[3,5])[domain.stage-1]
            self.values(row,before_version=domain.stage,changed=1,source_added=1,whole_duplicate=0,
                        domain_grew=1,changed_ports=len(changed),rebuilt_ports=len(changed),
                        rebuilt_families=len(changed),reused_ports=ports-len(changed),reused_families=ports-len(changed),
                        root_rebuilt=1,new_source_maps=1,reused_source_maps=domain.stage+1)
            for key in ('index_work','delta_work','family_work','compile_work','copied_bytes','compiled_nodes_new','compiled_nodes_shared'):
                self.assertGreater(int(row[key]),0,key)
        self.assertEqual(int(row['compiled_nodes_new'])+int(row['compiled_nodes_shared']),int(row['compiled_nodes']))

    def status_groups(self,actual):
        statuses=self.rows(actual,'rs_chart_builder_status');ports=self.rows(actual,'rs_chart_builder_port');groups=[]
        for i,status in enumerate(statuses):
            end=statuses[i+1]['_line'] if i+1<len(statuses) else len(actual.stdout.splitlines())
            rows=[r for r in ports if status['_line']<r['_line']<end]
            self.shape(status,B);self.assertEqual(len(rows),int(status['ports']))
            for row in rows:self.shape(row,PORT)
            groups.append((status,rows))
        return groups

    def port_metrics(self,rows,domain,family_revisions=None,compiled_revisions=None):
        self.assertEqual(len(rows),len(domain.parts))
        family_revisions=family_revisions or [1]*len(rows)
        compiled_revisions=compiled_revisions or family_revisions
        for i,(row,wanted) in enumerate(zip(rows,domain.parts)):
            self.values(row,ordinal=i,parent=domain.parents[i],depth=domain.depths[i],leaves=len(wanted),
                        partitions=domain.partitions[i],options=domain.options[i],derivations=domain.radices[i],
                        family_revision=family_revisions[i],compiled_revision=compiled_revisions[i])
            self.assertLess(int(row['carrier_cut']),31)

    def pure_builder(self,first,second):
        self.assertEqual(self.payload(first[0]),self.payload(second[0]))
        self.assertEqual([self.payload(r) for r in first[1]],[self.payload(r) for r in second[1]])

    def search_begin(self,row,domain,before_status):
        self.shape(row,SEARCH)
        self.values(row,version=before_status['version'],prefixes_completed=0,
                    total=domain.identity[0],ua=domain.identity[1],retained_budget=1,
                    shared_domain_bytes=before_status['domain_current_bytes'])
        self.assertGreater(int(row['projection_work']),0)
        self.assertGreater(int(row['projection_copy_bytes']),0)
        self.assertGreater(int(row['work']),0);self.assertLessEqual(int(row['work']),WORK)
        self.assertIn(row['phase'],('complete','paused'))
        self.assertEqual(row['phase']=='complete',domain.truth['stop']=='root_bound' and not domain.truth['rows'])

    def accounting(self,row):
        self.assertEqual(tuple(self.payload(row)),OLD_CONTROL)
        self.assertEqual(int(row['work']),int(row['admission_work'])+int(row['kernel_work']))
        self.assertEqual(int(row['kernel_work']),sum(int(row[k]) for k in ('initial_work','setup_work','control_work','restore_work','bound_work','witness_work')))
        self.assertLessEqual(int(row['work']),int(row['max_work']))
        self.assertLessEqual(int(row['domain_current_bytes']),32*MIB)
        self.assertLessEqual(int(row['query_current_bytes']),16*MIB)

    def progress(self,row,domain,count=None,finished=False,prefixes=PREFIXES,witnesses=WITNESSES):
        self.accounting(row)
        truth=domain.run(prefixes,witnesses) if count is None else domain.run(count,witnesses)
        complete=truth['complete']
        self.values(row,phase='finished' if finished else 'complete' if complete else 'paused',
                    total=truth['score'][0],ua=truth['score'][1],retained=1,completed=int(complete),optimal=int(complete),
                    outcome='complete' if complete else 'retained_incomplete',scope='coherent_finite_chart',
                    prefix_transactions=len(truth['rows']),dp_attempts=len(truth['rows']),bounds_completed=len(truth['rows']),
                    prefixes_completed=len(truth['rows'])-int(truth['stop']=='witness_limit'),
                    pruned_prefixes=sum(r['pruned'] for r in truth['rows']),exact_leaves_completed=sum(r['exact'] for r in truth['rows']),
                    improvements=truth['gains'],witness_attempts=truth['witnesses'],whole_scores_completed=truth['witnesses'],
                    identity_skipped=truth['skipped'],max_prefixes=prefixes,max_extra_witnesses=witnesses,
                    lower_bound=truth['score'][0] if complete else domain.lower,upper_bound=truth['score'][0],
                    cancelled=0,stop_error=4 if count is None and truth['stop'] in ('prefix_limit','witness_limit') else 0,stop_offset=len(truth['rows']) if count is None and truth['stop']=='prefix_limit' else truth['witnesses'] if count is None and truth['stop']=='witness_limit' else 0,published=int(finished))
        if complete:self.values(row,selected_derivation_available=1,selected_derivation=truth['rank'])
        if count is None or complete:
            self.values(row,stop=truth['stop'],status='complete' if complete else 'incomplete')
        else:self.values(row,stop='none',status='incomplete')
        if complete or finished:self.values(row,next_depth=0,next_ordinal=0)
        else:
            next_row=domain.truth['rows'][count]
            self.values(row,next_depth=next_row['depth'],next_ordinal=next_row['ordinal'])
        return truth

    def pure_search(self,a,b):
        # Handle currentness, live ownership observations and wall time are
        # intentionally separate from frozen DFS/numerical history.
        ignore={'total_ns','bank_current','domain_current_bytes','domain_peak_bytes','query_current_bytes',
                'query_peak_bytes','reserved_bytes','published','result_slot','result_generation'}
        self.assertEqual({k:v for k,v in self.payload(a).items() if k not in ignore},
                         {k:v for k,v in self.payload(b).items() if k not in ignore})

    def scientific(self,actual,path,domain,truth=None):
        truth=truth or domain.truth;literal=domain.literal
        observed,masks=decode_native(path.read_bytes(),literal.reference_bytes,literal.identity)
        self.assertEqual((observed,masks),(truth['tree'],literal.masks))
        self.assertEqual(objective(observed,masks,literal.reference),truth['score'])
        total,ua=truth['score'][:2]
        self.assertTrue(any(r.get('_name')=='winner' and r.get('total')==str(total) and r.get('ua')==str(ua) for r in self.rows(actual,'rs_score')))
        for row in self.rows(actual,'rs_score'):
            self.values(row,status='complete',completed=1,sites=len(literal.reference),classes=len(literal.patterns),logical_leaves=16)
        saved=[r for r in self.rows(actual,'rs_checkpoint') if r.get('_name')=='winner' and r.get('total')==str(total) and r.get('ua')==str(ua)]
        self.assertTrue(saved)
        for row in saved:
            self.values(row,completed=1,verified=1,published=1,verified_total=total,verified_ua=ua,
                        observations_compatible=1,compatibility_completed=1,source_score_completed=1,reload_score_completed=1)
        self.assertEqual(list(path.parent.glob(path.name+'.tmp.*')),[])

    def persistence(self,row,domain,saved,restored=False):
        self.shape(row,B+PERSIST)
        self.builder_metric(row,domain,saved['config']['content_version'],saved['config']['donors'])
        self.values(row,attempted=1,completed=1,published=1,restored=int(restored),cancelled=0,bytes=len(saved['raw']))
        # Root public addendum: new-builder successful owner publication is
        # published=1 on restore too; the OLD chart archive row remains false.
        if restored:self.values(row,integrity_checked=1,snapshot_matched=1,mapped_bytes=len(saved['raw']))
        else:self.values(row,mapped_bytes=0)
        self.assertEqual(int(row['work']),sum(int(row[k]) for k in ('io_work','identity_work','structure_work','rebuild_work')))
        self.assertGreater(int(row['work']),0);self.assertLessEqual(int(row['work']),WORK)
        self.assertLessEqual(int(row['io_peak_bytes']),16*MIB)

    def search_persistence(self,row,saved,restored):
        self.assertEqual(tuple(self.payload(row)),OLD_PERSIST)
        self.values(row,persistence_completed=1,archive_published=int(not restored),restored=int(restored),
                    search_work=saved['controller'][1],search_max_work=WORK,bytes=len(saved['raw']),
                    max_prefixes=PREFIXES,max_extra_witnesses=WITNESSES,
                    saved_domain_limit_bytes=32*MIB,saved_query_limit_bytes=16*MIB,
                    primary_limit_bytes=16*MIB,alternate_limit_bytes=16*MIB)
        if restored:self.values(row,integrity_checked=1,snapshot_matched=1)
        self.assertEqual(int(row['work']),sum(int(row[k]) for k in ('io_work','identity_work','structure_work','rebuild_work','verification_work')))

    def rejected(self,actual,command,committed=None):
        self.assertEqual(actual.returncode,1)
        self.assertEqual(self.rows(actual,command),[])
        self.assertNotIn('loaded forbidden ',actual.stdout)
        if committed is not None:self.assertIn(f'committed_commands={committed};',actual.stderr)
        for problem in ('ownership imbalance','AddressSanitizer','runtime error:'):self.assertNotIn(problem,actual.stderr)

    def parallel_rows(self,actual,workers,require_jobs=False):
        runtime_fields=tuple('workers_requested workers_used lanes_peak parallel_tiles serial_tiles serial_tail_tiles submitted succeeded failed peak_active_jobs planning_work kernel_work reduction_work scratch_peak_bytes runtime_control_bytes runtime_stack_bytes joins drains attempted prepared completed cancelled serial_fallback joined drained total_ns'.split())
        lines=actual.stdout.splitlines();rows=self.rows(actual,'rs_chart_advance_parallel');jobs=0
        self.assertEqual(len(rows),len(self.rows(actual,'rs_chart_parallel_runtime')))
        for base in rows:
            self.assertEqual(tuple(self.payload(base)),OLD_CONTROL)
            self.assertLess(base['_line']+1,len(lines))
            line=lines[base['_line']+1]
            self.assertTrue(line.startswith('rs_chart_parallel_runtime '+base['_name']+' '))
            runtime=self.rows(subprocess.CompletedProcess([],0,line+'\n',''),'rs_chart_parallel_runtime')[0]
            self.assertEqual(tuple(self.payload(runtime)),('scope','mode')+runtime_fields)
            for key in runtime_fields:
                self.assertTrue(runtime[key].isdigit(),(key,runtime))
                self.assertLessEqual(int(runtime[key]),MAX64)
            for key in ('attempted','prepared','completed','cancelled','serial_fallback','joined','drained'):
                self.assertIn(runtime[key],('0','1'))
            self.values(runtime,scope='same_prefix_class_tiles',workers_requested=workers,completed=1,cancelled=0)
            self.assertIn(runtime['mode'],('passive','serial','parallel'))
            self.assertEqual(runtime['mode']=='parallel',int(runtime['parallel_tiles'])>0)
            self.assertLessEqual(int(runtime['runtime_stack_bytes']),int(runtime['runtime_control_bytes']))
            self.assertLessEqual(int(runtime['runtime_control_bytes']),32*MIB)
            self.assertLessEqual(int(runtime['scratch_peak_bytes']),16*MIB)
            submitted=int(runtime['submitted']);jobs+=submitted
            if submitted:
                self.values(runtime,workers_used=workers,prepared=1,failed=0,joined=1,drained=1)
                self.assertEqual(runtime['submitted'],runtime['succeeded'])
                for key in ('joins','drains','planning_work','kernel_work','reduction_work'):self.assertGreater(int(runtime[key]),0)
                self.assertLessEqual(int(runtime['peak_active_jobs']),workers)
            else:self.values(runtime,succeeded=0,failed=0)
            if runtime['mode']=='passive':
                self.values(runtime,prepared=0,parallel_tiles=0,serial_tiles=0,serial_tail_tiles=0,
                            submitted=0,succeeded=0,failed=0,peak_active_jobs=0,planning_work=0,kernel_work=0,
                            reduction_work=0,scratch_peak_bytes=0,runtime_control_bytes=0,runtime_stack_bytes=0,
                            joins=0,drains=0,joined=0,drained=0)
            if workers==1:
                self.values(runtime,submitted=0,parallel_tiles=0,prepared=0,runtime_control_bytes=0,runtime_stack_bytes=0,
                            scratch_peak_bytes=0,planning_work=0,joins=0,drains=0,joined=0,drained=0)
        if require_jobs:self.assertGreaterEqual(jobs,workers)

    def test_bounded_builder_workflow(self):
        self.root=ARTIFACTS;self.inputs=self.root/'literal-inputs';self.inputs.mkdir()
        self.literal={kind:Literal(kind) for kind in ('flat','open')}
        domains={(kind,nested,stage):Domain(literal,stage,nested) for kind,literal in self.literal.items() for nested in (False,True) for stage in range(5)}
        provided=self.invoke('inert-provider',provider=True)
        self.assertEqual((provided.returncode,provided.stderr),(0,''))
        paths={kind:[self.inputs/f'{kind}-{i}.pb' for i in range(7)] for kind in self.literal}
        self.assertEqual(sorted(p.name for p in self.inputs.glob('*.pb')),sorted(p.name for row in paths.values() for p in row))
        immutable={};owned=[];saved_builders={};producer_status={};saved_banks={}
        for kind,literal in self.literal.items():
            for path,tree in zip(paths[kind],literal.sources):
                self.assertEqual(decode_native(path.read_bytes(),literal.reference_bytes,literal.identity),(tree,literal.masks))
                immutable[path]=path.read_bytes()
        # These bounded complete-word assertions run only after Root executes
        # this original; authoring never imports or executes this reference.
        self.assertEqual([domains['flat',False,s].truth['score'][0] for s in range(5)],[22,21,19,16,12])
        self.assertEqual([domains['open',True,s].truth['rank'] for s in range(5)],[51,51,67,147,328])
        self.assertEqual([domains['flat',True,s].truth['rank'] for s in range(5)],[0,64,128,292,656])
        self.assertEqual([len(domains['open',True,s].digits) for s in range(5)],[256,576,1296,2916,6561])

        # Three separate complete scripts retain all four genuine additions.
        # OLD one-call output is a control, never a provider of expectations.
        for kind,nested in (('flat',False),('flat',True),('open',False)):
            label=f'{kind}-'+('nested' if nested else 'flat')
            bank=self.root/(label+'.bank');state=self.root/(label+'.builder')
            program=setup(paths[kind])+builder_begin(nested)
            outputs={};controls={}
            for stage in range(5):
                if stage:program+=add(paths[kind][stage+1],nested)
                program+='rs_chart_builder_status(builder);rs_chart_builder_status(builder);'
                output=self.root/f'{label}-stage{stage}.pb';control=self.root/f'{label}-control{stage}.pb'
                outputs[stage]=output;controls[stage]=control
                program+=f'rs_chart_optimize(control,bank,4,{8 if nested else 4},{PREFIXES},{WITNESSES});'
                program+=f'rs_checkpoint(control,{quote(control)});rs_drop(control);'
                program+=builder_search()+'rs_chart_status(search);rs_chart_advance(search,0);'
                program+=f'rs_chart_advance(search,{MAX64});'+finish(output,objects=False)
            if kind=='flat' and not nested:
                # A whole duplicate consumes neither version nor donor slot.
                program+=load(paths[kind][5],'incoming')+'rs_chart_builder_add(builder,incoming);rs_drop(incoming);'
                program+='rs_chart_builder_status(builder);'
                # Different outside backbone, same selected four ports: roster
                # growth with no language growth. Durable BANK changes ONLY
                # through the separate explicit old add_chart operation.
                program+=add(paths[kind][6],nested)
                program+='rs_chart_builder_status(builder);'
                program+=load(paths[kind][6],'incoming')+'rs_chart_builder_add(builder,incoming);rs_drop(incoming);'
                program+='rs_chart_builder_status(builder);'
            program+=f'rs_part_bank_checkpoint(bank,{quote(bank)});rs_chart_builder_checkpoint(builder,{quote(state)});'
            program+='rs_chart_builder_status(builder);rs_chart_builder_drop(builder);rs_part_bank_retire(bank);objects;'
            actual=self.invoke(label+'-four-growth-stages',program);self.empty(actual)
            updates=self.rows(actual,'rs_chart_builder_add');self.assertEqual(len(updates),7 if kind=='flat' and not nested else 4)
            self.update(self.one(actual,'rs_chart_builder_begin'),domains[kind,nested,0],initial=True)
            groups=self.status_groups(actual);revisions=[1]*len(domains[kind,nested,0].parts)
            for stage in range(5):
                domain=domains[kind,nested,stage]
                if stage:
                    self.update(updates[stage-1],domain)
                    dirty=[stage-1] if not nested else ([0,1],[0,2],[3,4],[3,5])[stage-1]
                    for i in dirty:revisions[i]=stage+1
                before,after=groups[2*stage:2*stage+2]
                self.builder_metric(before[0],domain);self.port_metrics(before[1],domain,revisions)
                self.pure_builder(before,after)
                self.search_begin(self.rows(actual,'rs_chart_builder_search')[stage],domain,after[0])
                statuses=self.rows(actual,'rs_chart_status');advances=self.rows(actual,'rs_chart_advance')
                self.progress(statuses[stage],domain,0 if domain.truth['rows'] else None)
                self.pure_search(statuses[stage],advances[2*stage])
                self.progress(advances[2*stage+1],domain)
                end=self.rows(actual,'rs_chart_finish')[stage];self.progress(end,domain,finished=True)
                self.scientific(actual,outputs[stage],domain)
                control=self.rows(actual,'rs_chart_optimize')[stage]
                self.values(control,completed=1,optimal=1,total=domain.truth['score'][0],ua=domain.truth['score'][1],
                            selected_derivation=domain.truth['rank'],prefix_transactions=len(domain.truth['rows']))
                observed,masks=decode_native(controls[stage].read_bytes(),self.literal[kind].reference_bytes,self.literal[kind].identity)
                self.assertEqual((observed,masks),(domain.truth['tree'],self.literal[kind].masks))
                owned.append((outputs[stage],domain,domain.truth))
            extra=kind=='flat' and not nested
            if extra:
                domain=domains[kind,nested,4]
                self.update(updates[4],domain,duplicate=True)
                self.update(updates[5],domain,no_growth=True)
                self.update(updates[6],domain,duplicate=True,no_growth=True)
                self.port_metrics(groups[10][1],domain,revisions)
                self.port_metrics(groups[11][1],domain,revisions);self.port_metrics(groups[12][1],domain,revisions)
                self.assertEqual([self.payload(r) for r in groups[10][1]],[self.payload(r) for r in groups[12][1]])
                for before,after in ((groups[9][0],groups[10][0]),(groups[11][0],groups[12][0])):
                    self.assertEqual({k:before[k] for k in B[:9]},{k:after[k] for k in B[:9]})
            last=groups[-1];domain=domains[kind,nested,4]
            saved=manifest(state,domain,*last,extra_source=extra)
            self.persistence(self.one(actual,'rs_chart_builder_checkpoint'),domain,saved)
            saved_builders[kind,nested]=saved;producer_status[kind,nested]=last;saved_banks[kind,nested]=bank
            immutable[bank]=bank.read_bytes();immutable[state]=saved['raw']

        # OLD paused nested search and NEW builder stay on the SAME 4..8 band.
        # Old BANK/search files and current BANK/manifest are separately durable.
        old_domain=domains['open',True,0];new_domain=domains['open',True,4]
        old_bank=self.root/'old-open.bank';new_bank=self.root/'new-open.bank'
        old_state=self.root/'old-open.chart';new_manifest=self.root/'new-open.builder'
        old_owned=self.root/'old-open-owned.pb'
        program=setup(paths['open'])+builder_begin(True)+'rs_chart_builder_status(builder);'
        program+=f'rs_part_bank_checkpoint(bank,{quote(old_bank)});'+builder_search()
        program+='rs_chart_advance(search,1);rs_chart_status(search);'
        program+=f'rs_chart_checkpoint(search,{quote(old_state)});'
        for stage in range(1,5):program+=add(paths['open'][stage+1],True)+'rs_chart_builder_status(builder);'
        program+='rs_chart_status(search);'
        program+=f'rs_part_bank_checkpoint(bank,{quote(new_bank)});rs_chart_builder_checkpoint(builder,{quote(new_manifest)});'
        program+='rs_chart_builder_status(builder);rs_chart_builder_drop(builder);rs_part_bank_retire(bank);'
        program+='rs_chart_status(search);rs_chart_advance(search,0);'
        program+=f'rs_chart_advance(search,{MAX64});'+finish(old_owned)
        producer=self.invoke('old-paused-snapshot-survives-all-adds-and-builder-drop',program);self.empty(producer)
        groups=self.status_groups(producer)
        self.search_begin(self.one(producer,'rs_chart_builder_search'),old_domain,groups[0][0])
        statuses=self.rows(producer,'rs_chart_status');self.assertEqual(len(statuses),3)
        for row in statuses:self.progress(row,old_domain,1)
        self.pure_search(statuses[0],statuses[1]);self.pure_search(statuses[0],statuses[2])
        self.values(statuses[2],bank_current=0)
        advances=self.rows(producer,'rs_chart_advance');self.pure_search(statuses[2],advances[1])
        self.progress(advances[-1],old_domain);old_final=self.one(producer,'rs_chart_finish');self.progress(old_final,old_domain,finished=True)
        self.scientific(producer,old_owned,old_domain);owned.append((old_owned,old_domain,old_domain.truth))
        for stage,row in enumerate(self.rows(producer,'rs_chart_builder_add'),1):self.update(row,domains['open',True,stage])
        saved_old=search_archive(old_state,old_domain,statuses[0]);self.search_persistence(self.one(producer,'rs_chart_checkpoint'),saved_old,False)
        saved_new=manifest(new_manifest,new_domain,*groups[-1]);self.persistence(self.one(producer,'rs_chart_builder_checkpoint'),new_domain,saved_new)
        for path in (old_bank,new_bank,old_state,new_manifest):immutable[path]=path.read_bytes()
        self.old_open_setup_work=max(int(r.get('work',0)) for command in ('rs_chart_builder_begin','rs_part_bank_begin','rs_part_bank_add') for r in self.rows(producer,command))
        self.old_open_full_work=int(advances[-1]['work']);self.old_open_begin_work=int(self.one(producer,'rs_chart_builder_search')['work'])

        # Fresh process manifest reload has no old source/builder variables.
        flat_domain=domains['flat',False,4];flat_manifest=self.root/'flat-flat.builder';flat_bank=saved_banks['flat',False]
        fresh_outputs=[];new_search_state=self.root/'new-open-prefix1.chart';new_saved=None;new_final=None
        for kind,domain,bank,state,saved in (('flat',flat_domain,flat_bank,flat_manifest,saved_builders['flat',False]),
                                           ('open',new_domain,new_bank,new_manifest,saved_new)):
            output=self.root/f'fresh-{kind}-builder.pb'
            script=f'rs_part_bank_restore(bank,{quote(bank)});rs_chart_builder_restore(builder,bank,{quote(state)});rs_chart_builder_status(builder);'
            script+=builder_search()+'rs_chart_status(search);'
            if kind=='open':
                script+='rs_chart_advance_parallel(search,1,4);rs_chart_status(search);'
                script+=f'rs_chart_checkpoint(search,{quote(new_search_state)});'
            script+='rs_chart_builder_drop(builder);rs_part_bank_retire(bank);rs_chart_advance(search,0);'
            script+=f'rs_chart_advance_parallel(search,{MAX64},4);'+finish(output)
            actual=self.invoke('fresh-'+kind+'-builder-manifest',script);self.empty(actual)
            self.parallel_rows(actual,4,require_jobs=kind=='open')
            self.persistence(self.one(actual,'rs_chart_builder_restore'),domain,saved,True)
            group=self.status_groups(actual)[0]
            self.search_begin(self.one(actual,'rs_chart_builder_search'),domain,group[0])
            for i,port in enumerate(group[1]):self.assertEqual({k:int(port[k]) for k in PORT},saved['ports'][i])
            self.progress(self.rows(actual,'rs_chart_status')[0],domain,0 if domain.truth['rows'] else None)
            end=self.one(actual,'rs_chart_finish');self.progress(end,domain,finished=True)
            self.scientific(actual,output,domain);owned.append((output,domain,domain.truth));fresh_outputs.append(output)
            if kind=='open':
                status=self.rows(actual,'rs_chart_status')[1];self.progress(status,domain,1)
                self.pure_search(status,self.one(actual,'rs_chart_advance'))
                new_saved=search_archive(new_search_state,domain,status)
                self.search_persistence(self.one(actual,'rs_chart_checkpoint'),new_saved,False)
                immutable[new_search_state]=new_saved['raw'];new_final=end

        # A builder snapshot uses the OLD chart archive codec and restores
        # without builder identity. Cross-worker suffixes retain frozen history.
        for label,domain,bank,state,saved,direct,workers in (
                ('old',old_domain,old_bank,old_state,saved_old,old_final,4),
                ('new',new_domain,new_bank,new_search_state,new_saved,new_final,1)):
            output=self.root/f'fresh-{label}-chart.pb'
            script=f'rs_part_bank_restore(bank,{quote(bank)});rs_chart_restore(search,bank,{quote(state)});rs_chart_status(search);'
            script+='rs_part_bank_retire(bank);rs_chart_advance_parallel(search,0,'+str(workers)+');'
            script+=f'rs_chart_advance_parallel(search,{MAX64},{workers});'+finish(output)
            actual=self.invoke('fresh-'+label+'-search-with-own-roster',script);self.empty(actual)
            self.parallel_rows(actual,workers,require_jobs=workers==4)
            status=self.one(actual,'rs_chart_status');self.progress(status,domain,1)
            self.search_persistence(self.one(actual,'rs_chart_restore'),saved,True)
            self.pure_search(status,self.rows(actual,'rs_chart_advance_parallel')[0])
            end=self.one(actual,'rs_chart_finish');self.progress(end,domain,finished=True)
            # Worker changes add real planning/kernel/reduction WORK. Compare
            # exact science/cursors/counters, not cumulative cross-worker WORK.
            for key in ('prefixes_completed','prefix_transactions','dp_attempts','bounds_completed','pruned_prefixes',
                        'exact_leaves_completed','identity_skipped','witness_attempts','whole_scores_completed',
                        'improvements','selected_derivation','next_depth','next_ordinal','total','ua'):
                self.assertEqual(end[key],direct[key],key)
            self.scientific(actual,output,domain);owned.append((output,domain,domain.truth))

        # Reload outputs alone after source BANK, builder and search processes
        # have all retired. Full PB observation equality was checked above.
        selections=owned[:5]+owned[-4:];script=''
        for i,(path,_,_) in enumerate(selections):script+=load(path,f'owned{i}')+f'rs_score(owned{i});rs_drop(owned{i});'
        actual=self.invoke('fresh-owned-output-only',script+'objects;');self.empty(actual)
        self.assertEqual([(int(r['total']),int(r['ua'])) for r in self.rows(actual,'rs_score')],[truth['score'][:2] for _,_,truth in selections])

        # Construction WORK is not a search refuel. Each new snapshot has its
        # own frozen prefix/witness allowance; early output is still owned and
        # freshly whole-verified after builder/name retirement.
        script=setup(paths['open'])+builder_begin(True);hard_paths=[]
        for prefix_cap,witness_cap in ((0,0),(7,WITNESSES),(PREFIXES,0)):
            output=self.root/f'hard-{prefix_cap}-{witness_cap}.pb';hard_paths.append(output)
            script+=builder_search(prefix_cap,witness_cap)
            if prefix_cap:script+=f'rs_chart_advance(search,{MAX64});'
            script+=finish(output,objects=False)
        script+='rs_chart_builder_drop(builder);rs_part_bank_retire(bank);objects;'
        actual=self.invoke('hard-prefix-and-witness-stops',script);self.empty(actual)
        for row,path,(pc,wc) in zip(self.rows(actual,'rs_chart_finish'),hard_paths,((0,0),(7,WITNESSES),(PREFIXES,0))):
            truth=self.progress(row,old_domain,finished=True,prefixes=pc,witnesses=wc)
            self.assertFalse(truth['complete']);self.scientific(actual,path,old_domain,truth)

        # Fixed scalar complete-ADVANCE WORK minus one, from the SAME version,
        # band, source order, scalar prefix history and cumulative search limit.
        # Finish/persistence work and OLD one-call compilation are excluded.
        cap=self.old_open_full_work-1
        self.assertGreater(cap,0)
        output=self.root/'hard-WORK.pb'
        script=setup(paths['open'])+builder_begin(True)+builder_search()+'rs_chart_advance(search,1);'
        script+='rs_chart_builder_drop(builder);rs_part_bank_retire(bank);'
        script+=f'rs_chart_advance(search,{MAX64});'+finish(output)
        actual=self.invoke('frozen-scalar-WORK-hard-stop',script,('--max-node-site-work',cap),expected=None)
        admitted=bool(self.rows(actual,'rs_chart_builder_search'))
        if admitted:
            self.assertEqual(actual.returncode,0);self.empty(actual)
            end=self.one(actual,'rs_chart_finish');self.accounting(end)
            self.values(end,phase='finished',stop='resource_limit',status='incomplete',completed=0,optimal=0,published=1,max_work=cap)
            self.assertGreater(int(end['stop_error']),0);self.assertLessEqual(int(end['work']),cap)
            self.assertLessEqual(int(end['prefixes_completed']),len(old_domain.truth['rows']))
            tree,masks=decode_native(output.read_bytes(),self.literal['open'].reference_bytes,self.literal['open'].identity)
            self.assertEqual(masks,self.literal['open'].masks)
            self.assertIn(tree,(old_domain.carrier,old_domain.truth['tree']))
            value=objective(tree,masks,self.literal['open'].reference)
            self.values(end,total=value[0],ua=value[1]);self.scientific(actual,output,old_domain,dict(tree=tree,score=value))
        else:
            # The CLI global ceiling ALSO clamps each separate construction
            # allowance. Public law does not promise this cap admits those
            # calls. Do not invent a narrower CLI knob or claim an unvisited
            # search hard stop; lowlevel native originals isolate that case.
            self.assertEqual(actual.returncode,1);self.assertFalse(output.exists())
            self.assertEqual(self.rows(actual,'rs_chart_finish'),[])
            self.assertIn('committed_commands=',actual.stderr)
        (self.root/'WORK-actual-prefix.json').write_text(json.dumps(dict(cap=cap,
            scalar_complete_advance_work=self.old_open_full_work,admission_work=self.old_open_begin_work,
            largest_published_setup_work=self.old_open_setup_work,search_admitted=admitted,
            claim='Search resource stop only if snapshot admission actually completed; otherwise separate bounded construction prefix.'),indent=2)+'\n')

        # Positive tiny caps are runtime resource failures, not the successful
        # hard-WORK return above. Source/BANK preparation can reject first; the
        # exact observed prefix is retained instead of claiming unvisited code.
        for label,flag in (('domain','--controller-bytes'),('query','--score-bytes')):
            absent=self.root/f'tiny-{label}-must-not-exist.builder'
            script=setup(paths['open'])+builder_begin(True)+f'rs_chart_builder_checkpoint(builder,{quote(absent)});'
            actual=self.invoke('positive-tiny-'+label,script,(flag,1),expected=1)
            self.assertEqual(self.rows(actual,'rs_chart_builder_begin'),[])
            self.assertFalse(absent.exists());self.assertIn('committed_commands=',actual.stderr)
            self.assertNotIn('ownership imbalance',actual.stderr)
            (self.root/f'tiny-{label}-actual-prefix.json').write_text(json.dumps(dict(
                bank_begin=len(self.rows(actual,'rs_part_bank_begin')),bank_add=len(self.rows(actual,'rs_part_bank_add')),
                builder_begin=len(self.rows(actual,'rs_chart_builder_begin')),claim='Only the observed bounded resource prefix, no injected late failure.'),indent=2)+'\n')

        suffix=load(paths['open'][0],'forbidden')
        mismatched_limit=self.root/'different-DOMAIN-limit.builder'
        mismatched_bytes=changed_word(saved_new['raw'],saved_new['offsets'][1]+12*8,32*MIB+1)
        mismatched_limit.write_bytes(mismatched_bytes)
        actual=self.invoke('restore-exact-DOMAIN-limit',f'rs_part_bank_restore(bank,{quote(new_bank)});'
                           f'rs_chart_builder_restore(builder,bank,{quote(mismatched_limit)});'+suffix,expected=1)
        self.rejected(actual,'rs_chart_builder_restore',1)
        self.assertEqual(mismatched_limit.read_bytes(),mismatched_bytes)

        # Four CLI packet failures, bounded representative coverage. Native
        # originals own exhaustive alias/extent/revision/cancellation/fault rows.
        raw=saved_new['raw'];bad_revision=saved_new['offsets'][3]+8+8*8
        variants={
            'integrity':raw[:64]+bytes((raw[64]^1,))+raw[65:],
            'TLV-order':changed_word(raw,32,2),
            'zero-family-revision':changed_word(raw,bad_revision,0),
            'truncated-tail':raw[:-1]}
        for label,payload in variants.items():
            path=self.root/f'bad-{label}.builder';path.write_bytes(payload)
            script=f'rs_part_bank_restore(bank,{quote(new_bank)});rs_chart_builder_restore(builder,bank,{quote(path)});'+suffix
            actual=self.invoke('reject-'+label,script,expected=1);self.rejected(actual,'rs_chart_builder_restore',1)
            self.assertEqual(path.read_bytes(),payload)

        actual=self.invoke('new-manifest-rejects-old-roster',f'rs_part_bank_restore(bank,{quote(old_bank)});'
                           f'rs_chart_builder_restore(builder,bank,{quote(new_manifest)});'+suffix,expected=1)
        self.rejected(actual,'rs_chart_builder_restore',1)
        actual=self.invoke('old-search-rejects-new-roster',f'rs_part_bank_restore(bank,{quote(new_bank)});'
                           f'rs_chart_restore(search,bank,{quote(old_state)});'+suffix,expected=1)
        self.rejected(actual,'rs_chart_restore',1)
        actual=self.invoke('manifest-save-no-replace',f'rs_part_bank_restore(bank,{quote(new_bank)});'
                           f'rs_chart_builder_restore(builder,bank,{quote(new_manifest)});'
                           f'rs_chart_builder_checkpoint(builder,{quote(new_manifest)});'+suffix,expected=1)
        self.rejected(actual,'rs_chart_builder_checkpoint',2)

        # Every successful new authored command commits ONCE. Constants are
        # compile-time declarations; count concrete runtime statements only.
        once=self.root/'once.builder';commands=[f'rs_part_bank_restore(bank,{quote(old_bank)});',
            'rs_chart_builder_begin(builder,bank,lo,hi);',
            f'load(raw,{quote(paths["open"][2])});','rs_fold_input(incoming,raw);','drop(raw);',
            'rs_chart_builder_add(builder,incoming);','rs_part_bank_add_chart(bank,incoming,lo,hi);','rs_drop(incoming);',
            'rs_chart_builder_status(builder);','rs_chart_builder_checkpoint(builder,path);','rs_chart_builder_drop(builder);',
            'rs_chart_builder_restore(builder,bank,alias);','rs_chart_builder_status(builder);',
            'rs_chart_builder_search(search,builder,hard,extra);','rs_chart_drop(search);',
            'rs_chart_builder_drop(builder);','rs_part_bank_retire(bank);','objects;']
        constants=f'const lo=2+2;const hi=lo*2;const hard=100*100;const extra=10*10;const path={quote(once)};const alias=path;'
        actual=self.invoke('all-seven-commit-once',constants+''.join(commands)+'rs_chart_builder_status(builder);'+suffix,expected=1)
        self.assertIn(f'committed_commands={len(commands)};',actual.stderr)
        self.assertNotIn('loaded forbidden ',actual.stdout)
        self.values(self.rows(actual,'objects')[-1],graphs=0,folds=0,has_part_bank=0,private_owned_bytes=0,private_reserved_bytes=0)
        for command in ('begin','add','status','drop','search','checkpoint','restore'):
            self.assertTrue(self.rows(actual,'rs_chart_builder_'+command),command)
        self.assertEqual(len(self.rows(actual,'rs_chart_builder_status')),2)

        static_path=self.root/'must-not-publish-static.builder'
        valid=(f'const lo=2+2;const hi=lo*2;const hard=100*100;const extra=10*10;const p={quote(static_path)};const alias=p;'
               'rs_chart_builder_begin(b,bank,lo+0,hi);rs_chart_builder_add(b,donor);rs_chart_builder_status(b);'
               'rs_chart_builder_search(s,b,hard,extra);rs_chart_drop(s);rs_chart_builder_checkpoint(b,alias);'
               'rs_chart_builder_drop(b);'+' '*5000+'rs_chart_builder_restore(b,bank,p);rs_chart_builder_drop(b);')
        actual=self.invoke('silent-seven-authored-forms',valid,check=True)
        self.assertEqual((actual.stdout,actual.stderr),('',''))
        invalids={
            'begin':'rs_chart_builder_begin(b,bank,4);',
            'add':'rs_chart_builder_add(b);',
            'status':'rs_chart_builder_status(b,1);',
            'drop':'rs_chart_builder_drop(b,1);',
            'search':'rs_chart_builder_search(s,b,1);',
            'checkpoint':'rs_chart_builder_checkpoint(b,1);',
            'restore':'rs_chart_builder_restore(b,bank,1);'}
        for label,malformed in invalids.items():
            actual=self.invoke('late-invalid-'+label,'help;'+valid+malformed+suffix,expected=1)
            self.assertEqual(actual.stdout,'');self.assertIn('committed_commands=0;',actual.stderr)
            self.assertFalse(static_path.exists())

        actual=self.invoke('reject-lost-frozen-nested-clades',setup(paths['open'])+builder_begin(True)+
                           load(paths['open'][6],'incoming')+'rs_chart_builder_add(builder,incoming);'+suffix,expected=1)
        self.rejected(actual,'rs_chart_builder_add')
        self.assertEqual(len(self.rows(actual,'rs_chart_builder_begin')),1)
        actual=self.invoke('shared-namespace-bank-collision',setup(paths['open'])+builder_begin(True,'bank')+suffix,expected=1)
        self.rejected(actual,'rs_chart_builder_begin')

        for path,before in immutable.items():self.assertEqual(path.read_bytes(),before,str(path))
        self.assertEqual(list(self.root.glob('*.tmp.*')),[])
        self.assertEqual(type(self).children,EXPECTED_CHILDREN)
        (self.root/'result-summary.json').write_text(json.dumps(dict(children=self.children,call_plan=CALL_PLAN,
            physical_vectors=162,ports=[4,6],flat_trajectory=[22,21,19,16,12],open=[112,16,104,8],
            flat_raw=[16,24,36,54,81],nested_raw=[256,576,1296,2916,6561],
            paired_rosters='OLD search/BANK and NEW manifest/BANK are separate exact ordered snapshots at the SAME band.',
            limits='No CLI cancellation/fault control is exposed. Native originals own lowlevel cancellation, staged failure, simultaneous sessions and comprehensive wire corruption. No timing or fixed byte/WORK improvement gate.'),indent=2)+'\n')


if __name__=='__main__':
    parser=argparse.ArgumentParser();parser.add_argument('--larch3',type=Path,required=True)
    parser.add_argument('--provider',type=Path,required=True);parser.add_argument('--artifacts',type=Path)
    OPTIONS,remaining=parser.parse_known_args()
    OPTIONS.larch3=OPTIONS.larch3.resolve(strict=True);OPTIONS.provider=OPTIONS.provider.resolve(strict=True)
    directory=Path(__file__).resolve().parent
    for name,size,wanted in CLOSED_PINS:
        data=(directory/name).read_bytes()
        if len(data)!=size or hashlib.sha256(data).hexdigest()!=wanted:raise ValueError('closed fixture changed: '+name)
    contract_path=directory/'rs_chart_builder_public_contract.json';contract_bytes=contract_path.read_bytes()
    assert len(contract_bytes)==148403 and hashlib.sha256(contract_bytes).hexdigest()=='8da2fb9569c221bf0ce50d7401384d261c8d3685d71ffa4cd6623c0e1fcaa07e'
    CONTRACT=json.loads(contract_bytes)
    assert CONTRACT['paired_manifest']['port_metric_words']==10
    assert sum(CALL_PLAN.values())==EXPECTED_CHILDREN
    if OPTIONS.artifacts:OPTIONS.artifacts.mkdir(parents=True,exist_ok=True)
    ARTIFACTS=Path(tempfile.mkdtemp(prefix='ogi-chart-builder-cli-',dir=OPTIONS.artifacts))
    (ARTIFACTS/'original.py').write_bytes(Path(__file__).read_bytes())
    (ARTIFACTS/'public-contract.json').write_bytes(contract_bytes)
    (ARTIFACTS/'source-pins.json').write_text(json.dumps(dict(test=digest(__file__),contract=digest(contract_path),
        closed=[digest(directory/name) for name,_,_ in CLOSED_PINS]),indent=2)+'\n')
    for number in (signal.SIGTERM,signal.SIGINT):signal.signal(number,interrupted)
    print('chart_builder_cli retained_artifacts='+str(ARTIFACTS),flush=True)
    unittest.main(argv=[sys.argv[0],*remaining])
