#!/usr/bin/env python3
"""Independent App357 original whole-tree/path SPR and authored ownership checks.

Only Root executes. The fixture supplies inert PBs plus a coordinate-only map;
literal topology, legal path moves, four-state truth and winner ordering are
reconstructed here. The held _fields helper supplies wire transport only.
"""
import argparse
import itertools
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

MIB=1<<20
MAX64=(1<<64)-1
WEIGHTS=(1,7,3,11,2,1,5,17)
REFS=(0,1,3,0,0,0,0,3)
REFERENCE=bytes(base for ref,weight in zip(REFS,WEIGHTS) for base in [b'ACGT'[ref]]*weight)
IDENTITY=b'local357-original-outside-v1'
NAMES=tuple(f'local357-leaf-{leaf:03d}' for leaf in range(22))
LIMITS=('--memory-bytes',str(64*MIB),'--aggregate-bytes',str(512*MIB),
        '--controller-bytes',str(32*MIB),'--score-bytes',str(16*MIB),
        '--output-bytes',str(16*MIB),'--merge-bytes',str(32*MIB),
        '--seed-bytes',str(16*MIB),'--working-bytes',str(16*MIB),
        '--max-node-site-work','1000000000','--tile-sites','3')

def mask(leaf,pattern):
    if pattern==0:return (1,2,1,2)[leaf] if leaf<4 else (2 if (leaf-4)%2 else 1)
    if pattern==1:return (2,1,2,1)[leaf] if leaf<4 else (1 if (leaf-4)%2 else 2)
    if pattern==2:return (3,1,15,2)[leaf] if leaf<4 else (3,5,10,15)[(leaf-4)%4]
    if pattern==3:return 1
    if pattern==4:return 1 if leaf<4 else 2
    if pattern==5:return 1 if leaf<4 else (2 if (leaf-4)%2 else 1)
    if pattern==6:return 2 if leaf<4 else 8
    assert pattern==7;return 8

MASKS={name:tuple(mask(leaf,p) for p,weight in enumerate(WEIGHTS) for _ in range(weight))
       for leaf,name in enumerate(NAMES)}

def nodes(tree,path=()):
    yield path,tree
    if not isinstance(tree,int):
        yield from nodes(tree[0],path+(0,));yield from nodes(tree[1],path+(1,))

def at(tree,path):
    for side in path:tree=tree[side]
    return tree

def replace(tree,path,value):
    if not path:return value
    parts=list(tree);parts[path[0]]=replace(parts[path[0]],path[1:],value);return tuple(parts)

def unordered(tree):
    if isinstance(tree,int):return ('leaf',tree)
    return ('node',*sorted((unordered(tree[0]),unordered(tree[1]))))

def costs(tree,pattern):
    if isinstance(tree,int):return tuple(0 if mask(tree,pattern)&(1<<s) else 10**8 for s in range(4))
    a,b=costs(tree[0],pattern),costs(tree[1],pattern)
    return tuple(min(a[x]+(x!=s) for x in range(4))+min(b[x]+(x!=s) for x in range(4)) for s in range(4))

def objective(tree):
    total=ua=0
    for p,(weight,ref) in enumerate(zip(WEIGHTS,REFS)):
        row=costs(tree,p);adjustment=int(row[ref]!=min(row))
        closed=min(value+(s!=ref) for s,value in enumerate(row))
        assert closed==min(row)+adjustment
        total+=closed*weight;ua+=adjustment*weight
    return total,ua

class Oracle:
    def __init__(self,coordinates):
        # Independently authored creation IDs match only the inert coordinate
        # provider's node labels. Expected moves/scores never come from it.
        creation={leaf:leaf for leaf in range(22)};next_id=22
        def join(a,b):
            nonlocal next_id
            value=(a,b);assert value not in creation;creation[value]=next_id;next_id+=1;return value
        local=join(join(join(0,1),2),3);anchor=join(local,4)
        outside=[5]+[join(6+2*p,7+2*p) for p in range(8)]
        while len(outside)>1:
            outside=[join(outside[i],outside[i+1]) if i+1<len(outside) else outside[i]
                     for i in range(0,len(outside),2)]
        self.base=join(anchor,outside[0]);assert next_id==43
        leaf_paths={node:path for path,node in nodes(self.base) if isinstance(node,int)}
        self.donor=replace(replace(self.base,leaf_paths[11],12),leaf_paths[12],11)
        assert unordered(self.donor)!=unordered(self.base)
        for path in ((0,),(0,0),(0,0,0,0)):
            assert at(self.donor,path)==at(self.base,path)
        assert sorted(coordinates)==list(range(43)) and len(set(coordinates.values()))==43
        self.ids={path:coordinates[creation[node]] for path,node in nodes(self.base)}
        preorders={path:i for i,(path,_) in enumerate(nodes(self.base))}
        outside_pair=next(path for path,node in nodes(self.base) if node==(6,7))
        assert at(self.donor,outside_pair)==(6,7)
        self.plan=','.join(f'{role}:{preorders[path]}' for role,path in
                           (('M',(0,)),('M',(0,0)),('O',(0,0,0,0)),('M',outside_pair)))
        self.moves=[];cuts=stems=0
        for cut_path,cut in nodes(local):
            if not cut_path:continue
            cuts+=1;parent=cut_path[:-1];sibling_path=parent+(1-cut_path[-1],)
            residual=replace(local,parent,at(local,sibling_path));survivors={}
            for old_path,node in nodes(local):
                if old_path[:len(cut_path)]==cut_path or old_path==parent:continue
                new_path=(parent+old_path[len(sibling_path):]
                          if old_path[:len(sibling_path)]==sibling_path else old_path)
                # Identity paths survive even when a removed descendant alters
                # the ancestor's current shape. Recompute exactly that expected
                # shape; sibling descendants merely shift one path step.
                expected=(replace(node,parent[len(old_path):],at(local,sibling_path))
                          if parent[:len(old_path)]==old_path else node)
                assert at(residual,new_path)==expected;survivors[old_path]=new_path
            assert len(survivors)==len(set(survivors.values()))
            assert set(survivors.values())=={path for path,_ in nodes(residual)}
            for target_path,target in nodes(local):
                if target_path not in survivors or target_path==sibling_path:continue
                residual_path=survivors[target_path]
                changed=replace(residual,residual_path,(cut,at(residual,residual_path)))
                whole=replace(self.base,(0,0),changed)
                stems+=not residual_path
                self.moves.append(dict(cut=self.ids[(0,0)+cut_path],target=self.ids[(0,0)+target_path],
                                       whole=whole,objective=objective(whole),stem=not residual_path))
        assert cuts==6 and len(self.moves)==18 and stems==4
        self.moves.sort(key=lambda row:(row['cut'],row['target']))
        self.seed=objective(self.base);self.best=self.base;self.optimum=self.seed;self.selected=(MAX64,MAX64)
        for row in self.moves:
            if row['objective'][0]<self.optimum[0]:
                self.best=row['whole'];self.optimum=row['objective'];self.selected=(row['cut'],row['target'])
        assert self.optimum[0]<self.seed[0]
        assert len({tuple([REFS[p]]+[mask(leaf,p) for leaf in range(22)]) for p in range(8)})==8

def decode(data):
    names={};edges=[];reference=identity=None
    for field,payload in FIELDS(data):
        if field==4:assert reference is None;reference=payload
        elif field==3:assert identity is None;identity=payload
        elif field==2:
            entries=list(FIELDS(payload));assert len(entries)==len(dict(entries));row=dict(entries)
            assert row[1] not in names;names[row[1]]=row.get(2,b'').decode()
        elif field==1:
            row={};changes=[]
            for key,value in FIELDS(payload):
                if key==5:
                    entries=list(FIELDS(value));assert len(entries)==len(dict(entries));mutation=dict(entries)
                    alleles=mutation[3];alleles=[alleles] if isinstance(alleles,int) else list(alleles)
                    assert alleles and all(0<=state<4 for state in alleles) and len(alleles)==len(set(alleles))
                    changes.append((mutation[1]-1,sum(1<<state for state in alleles)))
                else:assert key not in row;row[key]=value
            edges.append((row[2],row[4],row.get(3,0),changes))
    assert reference==REFERENCE and identity==IDENTITY
    children={};incoming=set()
    for parent,child,side,changes in edges:
        assert parent in names and child in names and child not in incoming and parent!=child
        assert len(changes)==len(dict(changes)) and all(0<=s<len(REFERENCE) and 0<m<16 for s,m in changes)
        children.setdefault(parent,[]).append((side,child,changes));incoming.add(child)
    roots=set(names)-incoming;assert len(roots)==1;root,=roots;visited=set();observed={}
    def walk(node,state):
        assert node not in visited;visited.add(node);rows=sorted(children.get(node,()))
        if not rows:
            assert names[node] in NAMES and names[node] not in observed
            observed[names[node]]=tuple(state);return NAMES.index(names[node])
        assert not names[node] and [side for side,_,_ in rows]==([0] if node==root else [0,1])
        output=[]
        for _,child,changes in rows:
            current=list(state)
            for site,value in changes:current[site]=value
            output.append(walk(child,current))
        return output[0] if node==root else tuple(output)
    tree=walk(root,[1<<b'ACGT'.index(base) for base in REFERENCE])
    assert visited==set(names) and observed==MASKS and len(edges)+1==len(names)==44
    return tree

def rows(output,tag):
    found=[]
    for line in output.splitlines():
        if line.startswith(tag+' '):
            entries=[word.split('=',1) for word in line.split() if '=' in word]
            assert len(entries)==len(dict(entries)),line;found.append(dict(entries))
    return found

def one(output,tag):
    found=rows(output,tag);assert len(found)==1,(tag,found,output);return found[0]

def values(row,**expected):
    for key,wanted in expected.items():assert row[key]==str(wanted),(key,wanted,row)

def quote(value):return json.dumps(str(value))
def load(path,name):return f'load(raw,{quote(path)});rs_fold_input({name},raw);drop(raw);'

class Runner:
    def __init__(self,options,root):self.options=options;self.root=root;self.children=0
    def invoke(self,label,program,storage,workers,expected=0):
        self.children+=1;folder=self.root/f'child-{self.children:02d}-{label}';folder.mkdir()
        (folder/'submission.larch').write_text(program)
        command=[str(self.options.larch3),*LIMITS,'--storage',storage,'--workers',str(workers)]
        (folder/'argv.json').write_text(json.dumps(command,indent=2)+'\n')
        # Open the artifacts first so timeout/KeyboardInterrupt preserve even
        # partial child output. run owns/kills/reaps its child on exceptions.
        with (folder/'stdout').open('w') as out,(folder/'stderr').open('w') as err:
            result=subprocess.run(command,input=program,text=True,stdout=out,stderr=err,timeout=180)
        result.stdout=(folder/'stdout').read_text(errors='replace')
        result.stderr=(folder/'stderr').read_text(errors='replace')
        assert result.returncode==expected,(label,result.returncode,result.stdout,result.stderr)
        if not expected:assert not result.stderr,(label,result.stderr)
        print(f'local357_cli_child={self.children} label={label} exit={result.returncode}',flush=True)
        return result

def report(row,math,full=True,leaf=False):
    expected=math.optimum if full and not leaf else math.seed
    values(row,status='complete' if full else 'retained_incomplete',scope='fixed_context_local_spr_neighborhood',
           stop_error='none' if full else 'resource_limit',total=expected[0],ua=expected[1],
           identity_total=math.seed[0],baseline_total=math.seed[0],baseline_ua=math.seed[1],
           seed_verified=1,verification_completed=1,prepared=1,retained=1,retained_is_seed=int(not full or leaf),
           completed=int(full),improved=int(full and not leaf),no_eligible=int(leaf),published=1,cancelled=0,
           anchor_leaves=5,slot=int(leaf),part_leaves=1 if leaf else 4,local_nodes=1 if leaf else 7,
           classes=8,sites=47,cuts=0 if leaf else 6,moves=0 if leaf else 18,
           moves_scored=18 if full and not leaf else 0,
           max_trials=18 if full and not leaf else 0)
    assert int(row['anchor_cut'])==math.ids[(0,)]
    assert int(row['part_cut'])==math.ids[(0,1) if leaf else (0,0)]
    if full:values(row,cuts_completed=0 if leaf else 6)
    else:assert 0<=int(row['cuts_completed'])<=6
    if full and not leaf:values(row,selected_cut=math.selected[0],selected_target=math.selected[1])
    work=int(row['work']);assert 0<work<=int(row['max_work'])
    for field in ('selector_work','context_work','preparation_work','sweep_work'):assert 0<=int(row[field])<=work
    for field in ('seed_work','search_work','emit_work','verification_work'):assert 0<=int(row[field])<=int(row['sweep_work'])
    assert 1<=int(row['prepared_tile_classes'])<=64 and int(row['prepared_scratch_bytes'])>=0
    if not leaf:assert int(row['prepared_scratch_bytes'])>0
    for prefix in ('context_owner','local_owner','scratch'):
        assert int(row[prefix+'_current_bytes'])==0 and 0<=int(row[prefix+'_peak_bytes'])<=int(row[prefix+'_limit_bytes'])
    assert 0<=int(row['output_current_bytes'])<=int(row['output_limit_bytes'])

def good(r,folder,source,donor,math,storage,workers):
    paths={name:folder/(name+'.pb') for name in ('full','early','leaf','old')}
    script=load(source,'carrier')+f'rs_part_bank_begin(bank,carrier,clade({quote(NAMES[6])},2),partitioned);'
    script+=load(donor,'outside_donor')+'rs_part_bank_add_chart(bank,outside_donor,22,22);rs_drop(outside_donor);'
    script+=f'rs_conditional_chart_builder_begin(builder,bank,2,5,{quote(math.plan)});'
    script+='rs_conditional_chart_search(old,builder,10000,100);rs_conditional_chart_status(old);'
    script+='const anchor=2+3;const trials=3*6;'
    script+=f'rs_locus_spr(full,carrier,{quote(NAMES[0])},anchor,0,trials);'
    script+=f'rs_locus_spr(early,carrier,{quote(NAMES[0])},5,0,0);rs_locus_spr(leaf,carrier,{quote(NAMES[0])},5,1,0);'
    script+='rs_part_bank_add_chart(bank,full,4,4);rs_conditional_chart_builder_add(builder,full);rs_conditional_chart_status(old);'
    script+='rs_drop(carrier);rs_conditional_chart_builder_drop(builder);rs_part_bank_retire(bank);'
    script+='rs_conditional_chart_finish(old_point,old);rs_conditional_chart_drop(old);'
    for name in ('full','early','leaf','old'):
        handle='old_point' if name=='old' else name
        script+=f'rs_score({handle});rs_checkpoint({handle},{quote(paths[name])});rs_drop({handle});'
    script+='objects;'
    result=r.invoke(f'produce-{storage}-{workers}',script,storage,workers)
    results=rows(result.stdout,'rs_locus_spr');assert len(results)==3
    report(results[0],math);report(results[1],math,False);report(results[2],math,True,True)
    additions=rows(result.stdout,'rs_part_bank_add_chart');assert len(additions)==2
    for addition in additions:
        values(addition,source_added=1,published=1,whole_duplicate=0,primary_changed=0,
               append_attempted=1,append_completed=1,family_reused=1,context_reused=1,seed_reused=1)
        assert int(addition['stage_work'])>=int(addition['append_work'])>0
    statuses=rows(result.stdout,'rs_conditional_chart_status');assert len(statuses)==2
    for status in statuses:values(status,active_words_available=1,active_words=1)
    for key in ('version','work','prefixes_completed'):assert statuses[0][key]==statuses[1][key]
    scores=rows(result.stdout,'rs_score');assert len(scores)==4
    for index,name in enumerate(('full','early','leaf','old')):
        expected_tree=math.best if name=='full' else math.base
        tree=decode(paths[name].read_bytes());assert unordered(tree)==unordered(expected_tree)
        total,ua=objective(tree);values(scores[index],total=total,ua=ua)
    values(one(result.stdout,'objects'),graphs=0,folds=0,has_part_bank=0,private_owned_bytes=0,private_reserved_bytes=0)
    reload_script=''
    for name,path in paths.items():reload_script+=load(path,name)+f'rs_score({name});rs_drop({name});'
    result=r.invoke(f'reload-{storage}-{workers}',reload_script+'objects;',storage,workers)
    scores=rows(result.stdout,'rs_score');assert len(scores)==4
    for row,name in zip(scores,paths):
        total,ua=math.optimum if name=='full' else math.seed;values(row,total=total,ua=ua)
    values(one(result.stdout,'objects'),graphs=0,folds=0,has_part_bank=0,private_owned_bytes=0,private_reserved_bytes=0)

def negative(r,root,source):
    for label,anchor,leaves,slot in (('absent','missing-original-leaf',5,0),('whole-root',NAMES[0],22,0),('bad-slot',NAMES[0],5,2)):
        forbidden=root/(label+'.pb')
        script=load(source,'carrier')+f'rs_locus_spr(forbidden,carrier,{quote(anchor)},{leaves},{slot},18);rs_checkpoint(forbidden,{quote(forbidden)});'
        result=r.invoke(label,script,'chain',1,1)
        assert not rows(result.stdout,'rs_locus_spr') and not forbidden.exists()
    forbidden=root/'malformed.pb'
    script='help;'+load(source,'carrier')+f'rs_locus_spr(forbidden,carrier,{quote(NAMES[0])},5,0);rs_checkpoint(forbidden,{quote(forbidden)});'
    result=r.invoke('malformed-six-argument-whole-submission',script,'chain',4,1)
    assert not result.stdout and not forbidden.exists() and 'committed_commands=0;' in result.stderr

def main():
    parser=argparse.ArgumentParser();parser.add_argument('--larch3',type=Path,required=True)
    parser.add_argument('--fixture',type=Path,required=True);parser.add_argument('--helpers',type=Path,required=True)
    options=parser.parse_args();sys.path.insert(0,str(options.helpers))
    global FIELDS
    from rs_scaffold_oracle import _fields as FIELDS
    root=Path(tempfile.mkdtemp(prefix='ogi-local357-cli-'));r=Runner(options,root)
    try:
        inputs=root/'inputs';inputs.mkdir()
        with (root/'fixture.stdout').open('w') as out,(root/'fixture.stderr').open('w') as err:
            made=subprocess.run([str(options.fixture),'--emit',str(inputs)],text=True,stdout=out,stderr=err,timeout=60)
        made.stdout=(root/'fixture.stdout').read_text(errors='replace')
        made.stderr=(root/'fixture.stderr').read_text(errors='replace')
        assert made.returncode==0,(made.stdout,made.stderr)
        coordinate_rows=[tuple(map(int,line.split())) for line in (inputs/'coordinates.tsv').read_text().splitlines()]
        assert len(coordinate_rows)==len(dict(coordinate_rows))==43
        math=Oracle(dict(coordinate_rows));assert unordered(decode((inputs/'locus.pb').read_bytes()))==unordered(math.base)
        assert unordered(decode((inputs/'outside-donor.pb').read_bytes()))==unordered(math.donor)
        for storage,workers in itertools.product(('chain','cdra'),(1,4)):
            folder=root/f'{storage}-{workers}';folder.mkdir();good(r,folder,inputs/'locus.pb',inputs/'outside-donor.pb',math,storage,workers)
        negative(r,root,inputs/'locus.pb');assert r.children==12
    except BaseException:
        print(f'local357_cli_failure_artifacts={root}',file=sys.stderr,flush=True);raise
    else:shutil.rmtree(root)
    print(json.dumps(dict(status='PASS',cli_children=r.children,fixture_children=1,original_sites=47,
                          weighted_classes=8,legal_local_pairs=18,stem_pairs=4,backends=2,worker_modes=2,
                          owned_whole_checks=16,independent_per_pattern_whole_scores=True,forced_timing=False)))

if __name__=='__main__':main()
