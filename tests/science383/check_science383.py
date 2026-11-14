#!/usr/bin/env python3
"""Public-coordinate/scaffold observer; Root alone imports.

No private checkpoint offsets, scoring kernel or optimizer are used. Clade
membership reconstruction supplies identity/cover checks, never an objective.
Gain/final scoring still needs fresh native Fitch and the separately executed
original-mask/name and four-state qualifier closure.
"""
from pathlib import Path
import hashlib

U64=(1<<64)-1
LEAVES,SITES,CLASSES=33039,29903,14966
T,OP=2000000000000,600000000000


def rows(events,phase):
    return [x for x in events if x['phase']==phase]


def one(events,phase):
    found=rows(events,phase);assert len(found)==1,(phase,len(found))
    return found[0]


def integer(value,lo=0,hi=U64):
    assert type(value) is int and lo<=value<=hi
    return value


def whole_identity(path,old,held):
    """Actual PB rooted-unordered structure; no checkpoint decode or scorer."""
    root=old.pb_tree(held,Path(path).read_bytes());todo=[(root,False)];records=[];built={};seen=set()
    while todo:
        node,closing=todo.pop()
        if node[0]=='leaf':
            rank=node[1];assert type(rank) is int and 0<=rank<LEAVES and rank not in seen;seen.add(rank)
            built[id(node)]=len(records);records.append((-1,-1,rank,rank))
        elif not closing:
            assert len(node)==3;todo.extend(((node,True),(node[2],False),(node[1],False)))
        else:
            left,right=built[id(node[1])],built[id(node[2])]
            if records[left][3]>records[right][3]:left,right=right,left
            built[id(node)]=len(records);records.append((left,right,U64,records[left][3]))
    assert seen==set(range(LEAVES)) and len(records)==2*LEAVES-1
    pending=[built[id(root)]];canonical=[]
    while pending:
        left,right,word,_=records[pending.pop()];canonical.append(word)
        if word==U64:pending.extend((right,left))
    digest=hashlib.sha256(b''.join(word.to_bytes(8,'little') for word in canonical)).hexdigest()
    return tuple(canonical),dict(sha256=digest,nodes=len(canonical),leaves=LEAVES,scope='actual complete rooted-unordered PB tree over global biological leaf ranks; no score authority')


def exact_key(values,minimum=1,maximum=LEAVES):
    assert isinstance(values,(list,tuple)) and minimum<=len(values)<=maximum
    assert all(type(x) is int and 0<=x<LEAVES for x in values)
    assert list(values)==sorted(set(values))
    return tuple(values)


def source_tree(event,old_members):
    """Derive O(nodes) metadata, without a node-by-all-leaves set plane."""
    old=set(exact_key(old_members,1167,1167));root=integer(event['root'])
    records=event['nodes'];assert isinstance(records,list) and len(records)==2*LEAVES-1
    nodes={}
    for record in records:
        node=integer(record['id']);assert node!=U64 and node not in nodes
        leaf=integer(record['leaf']);left=integer(record['left']);right=integer(record['right'])
        if leaf==U64:assert left!=U64 and right!=U64 and left!=right
        else:assert leaf<LEAVES and left==right==U64
        nodes[node]=(leaf,left,right)
    assert root in nodes
    parent={};seen_leaves=set()
    for node,(leaf,left,right) in nodes.items():
        if leaf!=U64:
            assert leaf not in seen_leaves;seen_leaves.add(leaf)
        else:
            for child in (left,right):
                assert child in nodes and child not in parent and child!=root
                parent[child]=node
    assert seen_leaves==set(range(LEAVES)) and len(parent)==len(nodes)-1
    count={};old_count={};entry={};leave={};entered=set();clock=0;pending=[(root,False)]
    while pending:
        node,closing=pending.pop();leaf,left,right=nodes[node]
        if not closing:
            assert node not in entered
            entered.add(node);entry[node]=clock;clock+=1;pending.append((node,True))
            if leaf==U64:pending.extend(((right,False),(left,False)))
        else:
            count[node]=count[left]+count[right] if leaf==U64 else 1
            old_count[node]=old_count[left]+old_count[right] if leaf==U64 else int(leaf in old)
            leave[node]=clock
    assert len(entered)==len(nodes) and count[root]==LEAVES and old_count[root]==len(old)
    return dict(root=root,nodes=nodes,parent=parent,count=count,old_count=old_count,entry=entry,leave=leave)


def clade_members(tree,node):
    assert node in tree['nodes']
    found=[];pending=[node]
    while pending:
        leaf,left,right=tree['nodes'][pending.pop()]
        if leaf==U64:pending.extend((right,left))
        else:found.append(leaf)
    assert len(found)==tree['count'][node]
    return tuple(sorted(found))


def descendant(tree,node,ancestor):
    return tree['entry'][ancestor]<=tree['entry'][node]<tree['leave'][ancestor]


def deterministic_atoms(tree,envelope,old_node,target,cap):
    """Open the former boundary, then deterministic largest-first refinement."""
    target=integer(target,2,tree['count'][envelope]);cap=integer(cap,2);assert target<=cap
    leaf,left,right=tree['nodes'][envelope];assert leaf==U64
    atoms=[left,right]
    while True:
        mandatory=[node for node in atoms if node==old_node or 0<tree['old_count'][node]<tree['count'][node]]
        if not mandatory:break
        assert len(atoms)<cap,'boundary refinement exceeds explicit atom ceiling'
        node=mandatory[0];index=atoms.index(node);leaf,left,right=tree['nodes'][node];assert leaf==U64
        atoms[index:index+1]=[left,right]
    assert len(atoms)<=target,'target atom count is too small to remove the old boundary'
    while len(atoms)<target:
        splittable=[node for node in atoms if tree['nodes'][node][0]==U64]
        if not splittable:break
        assert len(atoms)<cap
        node=min(splittable,key=lambda x:(-tree['count'][x],x))
        index=atoms.index(node);_,left,right=tree['nodes'][node];atoms[index:index+1]=[left,right]
    assert len(atoms)==target,'requested atom count exceeds splittable exact envelope'
    return tuple(atoms)


def verify_cover(events,intent):
    """Actual current IDs, exact crossing cover and no inherited protection."""
    old=exact_key(intent['old_members'],1167,1167)
    minimum=integer(intent['minimum_envelope_members'],len(old)+1,LEAVES-1)
    target=integer(intent['target_atoms'],2,LEAVES-1);cap=integer(intent['max_atoms'],2);assert target<=cap
    selected=one(events,'domain_selected')
    assert exact_key(selected['old_members'],1167,1167)==old and selected['target_atoms']==target
    assert selected['minimum_envelope_members']==minimum
    tree=source_tree(one(events,'source_tree'),old)
    matches=[node for node in tree['nodes'] if tree['count'][node]==len(old) and tree['old_count'][node]==len(old)]
    assert len(matches)==1 and selected['old_node']==matches[0]
    old_node=matches[0]
    candidates=[node for node in tree['nodes'] if node!=tree['root'] and tree['old_count'][node]==len(old) and tree['count'][node]>=minimum]
    assert candidates,'no proper current crossing envelope meets the explicit minimum member count'
    envelope=min(candidates,key=lambda x:(tree['count'][x],x))
    assert selected['envelope']==envelope and selected['primary']==envelope and descendant(tree,old_node,envelope)
    assert target<=tree['count'][envelope], 'explicit target exceeds the complete proper envelope'
    actual=selected['atoms'];assert isinstance(actual,list) and 2<=len(actual)<=cap and len(set(actual))==len(actual)
    assert all(type(node) is int and node in tree['nodes'] for node in actual)
    assert tuple(actual)==deterministic_atoms(tree,envelope,old_node,target,cap) and old_node not in actual
    intervals=sorted((tree['entry'][node],tree['leave'][node],node) for node in actual)
    assert all(descendant(tree,node,envelope) for node in actual)
    assert all(left[1]<=right[0] for left,right in zip(intervals,intervals[1:]))
    assert sum(tree['count'][node] for node in actual)==tree['count'][envelope]
    inside=[node for node in actual if tree['old_count'][node]==tree['count'][node]]
    outside=[node for node in actual if tree['old_count'][node]==0]
    mixed=[node for node in actual if 0<tree['old_count'][node]<tree['count'][node]]
    assert len(inside)>=2 and outside and not mixed and sum(tree['count'][node] for node in inside)==len(old)
    required=intent['required_nodes'];assert isinstance(required,list) and len(required)==len(set(required))
    assert selected['required']==required and old_node not in required
    assert all(type(node) is int and node in tree['nodes'] and node!=tree['root'] for node in required)
    plan=selected['plan'];assert isinstance(plan,list) and 1<=len(plan)<=64
    assert all(type(row['node']) is int and row['node'] in tree['nodes'] and row['node']!=tree['root'] and row['role'] in ('mandatory','optional') for row in plan)
    assert len({row['node'] for row in plan})==len(plan) and old_node not in {row['node'] for row in plan}
    assert any(row['node']==envelope and row['role']=='mandatory' for row in plan)
    envelope_key=clade_members(tree,envelope);atom_keys=[clade_members(tree,node) for node in actual]
    assert minimum<=len(envelope_key)<tree['count'][tree['root']]
    assert set().union(*(set(key) for key in atom_keys))==set(envelope_key)
    return dict(old_current_node=old_node,old_members=old,envelope=envelope,primary=envelope,envelope_members=envelope_key,
        minimum_envelope_members=minimum,actual_envelope_members=len(envelope_key),minimum_envelope_members_met=len(envelope_key)>=minimum,
        newly_searched_members=tuple(sorted(set(envelope_key)-set(old))),formerly_outside_old1167=tuple(sorted(set(envelope_key)-set(old))),
        target_atoms=target,actual_atoms=len(actual),max_atoms=cap,
        atoms=[dict(node=node,members=key,inside_old1167=node in inside,outside_old1167=node in outside) for node,key in zip(actual,atom_keys)],
        required=[dict(node=node,members=clade_members(tree,node)) for node in required],
        plan=[dict(node=row['node'],role=row['role'],members=clade_members(tree,row['node'])) for row in plan],
        exact_current_cover=True,old1167_neither_atom_nor_required=True,old1167_represented_by_multiple_atoms=True,
        actual_biological_leaf_ranks_preserved=True,source_coordinate_scope='actual named fixed fold native IDs; never PB/preorder/port/atom aliases',
        inherited_pruning=False,inherited_query_authority=False)


def native_checkpoint(row,state):
    """Fitch receipt only; separate actually executed four-state remains required."""
    assert row['completed'] and row['published'] and not row['cancelled']
    assert row['source_fresh'] and row['reload_fresh'] and 0<row['source_work'] and 0<row['reload_work']
    assert row['source_work']+row['reload_work']<=row['work']<=OP
    assert (row['leaves'],row['sites'],row['classes'])==(LEAVES,SITES,CLASSES)
    assert (row['source_TOTAL'],row['source_UA'])==(row['reload_TOTAL'],row['reload_UA'])==(state['TOTAL'],state['UA'])
    assert (row['W'],row['P'])==(state['W'],state['P'])
    return dict(fresh_native_Fitch_source_reload=True,work=row['work'],TOTAL=state['TOTAL'],UA=state['UA'])


def scaffold_diagnostics(events,limits,before_total,before_ua,final_state=None):
    """One integrated public operation, never a replayed primitive search."""
    reported=one(events,'scaffold');row=dict(reported)
    if 'numeric_atoms' not in row:
        for key in ('atoms','logical_leaves','classes','neighborhoods','candidates','accepted','retained','work','response_work','search_work','copy_bytes','response_bytes','score','ua','source_bindings','descriptor_candidates','descriptor_duplicates','expanded_keys','prepared','completed','plateau','cancelled'):
            row['numeric_'+key]=reported[key]
        row['work']=reported['workspace_work'];row['copy_bytes']=reported['workspace_copy_bytes']
    for key in ('numeric_atoms','numeric_logical_leaves','numeric_classes','numeric_neighborhoods','numeric_candidates','numeric_accepted','numeric_retained',
                'numeric_work','numeric_response_work','numeric_search_work','numeric_copy_bytes','numeric_response_bytes','numeric_source_bindings',
                'numeric_descriptor_candidates','numeric_descriptor_duplicates','numeric_expanded_keys','work','copy_bytes','new_contexts'):
        integer(row[key])
    assert 2<=row['numeric_atoms']<=integer(limits['max_atoms'],2)
    assert row['numeric_atoms']<=row['numeric_logical_leaves']
    assert 2<=row['numeric_logical_leaves']<LEAVES and row['numeric_classes']==CLASSES
    assert row['numeric_neighborhoods']<=integer(limits['max_neighborhoods'],1,64)
    assert row['numeric_candidates']<=integer(limits['max_candidates'],1,1000000)
    assert row['numeric_retained']<=integer(limits['retain'],1,8)
    assert row['numeric_work']<=row['work']<=integer(limits['work'],1,OP)
    assert row['numeric_response_work']+row['numeric_search_work']<=row['numeric_work']
    assert not row['numeric_plateau'] or row['numeric_completed']
    assert not row['numeric_cancelled'] or not row['published']
    scores={}
    for label in ('scaffold_winner','scaffold_round','scaffold_final'):
        found=[x for x in rows(events,'score') if x['label']==label];assert len(found)==1;scores[label]=found[0]
    published=bool(row['published'] and row['attempted'] and not row['cancelled'])
    if published:
        assert row['numeric_prepared'] and row['numeric_candidates']>0 and row['numeric_retained']>0 and not row['numeric_cancelled']
        winner=scores['scaffold_winner'];round_score=scores['scaffold_round'];final=scores['scaffold_final']
        assert all(x['completed'] and x['work']>0 for x in (round_score,final))
        assert (round_score['TOTAL'],round_score['UA'])==(final['TOTAL'],final['UA'])
        if row['adopted']:
            assert winner['completed'] and winner['work']>0 and winner['TOTAL']<before_total
            assert (winner['TOTAL'],winner['UA'])==(final['TOTAL'],final['UA'])
        else:
            assert not winner['completed'] and winner['work']==0
            assert (final['TOTAL'],final['UA'])==(before_total,before_ua)
        if final_state is not None:assert (final['TOTAL'],final['UA'])==(final_state['TOTAL'],final_state['UA'])
    nni_lower=max(0,row['numeric_candidates']-1-row['numeric_neighborhoods']-row['numeric_accepted'])
    useful=bool(published and row['numeric_prepared'] and row['numeric_classes']==CLASSES and row['numeric_neighborhoods']>0 and
        nni_lower>0 and row['numeric_response_work']>0 and row['numeric_search_work']>0 and row['numeric_retained']>=2)
    assert row['numeric_descriptor_duplicates']<=row['numeric_descriptor_candidates']
    return dict(native=row,scores=scores,published=published,positive_complete_candidates=row['numeric_candidates'],
        actual_useful_retained_alternatives=row['numeric_retained'],retention_cap=limits['retain'],actual_full14966_scaffold_search=useful,
        larger_cover_exercised=row['numeric_atoms']>64,actual_full14966_scalable_scaffold_search=bool(useful and row['numeric_atoms']>64),
        plateau_scope='declared fixed atom-cover eligible NNI neighborhood only' if row['numeric_plateau'] else None,
        partial_or_budget=not bool(row['numeric_completed']),no_forced_gain_or_growth=True,
        complete_NNI_candidate_lower_bound=nni_lower,identity_objective_upper_bound=1+row['numeric_neighborhoods']+row['numeric_accepted'],
        candidate_counter_includes_identity_objectives=True,all_actual_candidates_remain_charged_to_J=True,
        retention_diagnostics={key:row['numeric_'+key] for key in ('source_bindings','descriptor_candidates','descriptor_duplicates','expanded_keys')},
        retention_diagnostics_are_metadata_not_extra_objective_J=True,
        copy_scope='numeric_copy_bytes and workspace tracked copy_bytes are retained separately; no additive debit or scope equivalence inferred',
        scaffold_diagnostics_are_subsets_not_extra_W_or_J=True)
