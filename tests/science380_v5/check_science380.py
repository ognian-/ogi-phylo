#!/usr/bin/env python3
"""Independent public archive/domain/accounting observer. Root alone imports.

This checker never constructs a topology or computes a phylogenetic objective.
Whole evidence is accepted only after the separate actually executed original
mask/name audit and four-state Sankoff qualifier used by the host.
"""
from pathlib import Path
import hashlib

U64=(1<<64)-1
T,OP=2000000000000,600000000000
ROLES=('controller','domain','observations','context','local_owner','scratch','primary','alternate')

def rows(events,phase): return [x for x in events if x['phase']==phase]
def one(events,phase):
    x=rows(events,phase); assert len(x)==1,(phase,len(x)); return x[0]
def exact(a):
    assert isinstance(a,(list,tuple)) and 2<=len(a)<=1300
    assert all(type(x) is int and 0<=x<33039 for x in a) and list(a)==sorted(set(a))
    return tuple(a)
def framed(path,old,closed377,output=None):
    s=old.framed(Path(path).read_bytes(),b'L3LOCA3\0',b'L3LOCE3\0');s.take(8);h=s.record(48)
    assert h[0]==3 and h[1] in (2,3) and h[2]==6 and h[4:7]==(33039,29903,14966)
    assert h[8]<=h[7] and 0<h[9]<=T and h[10]<=h[9] and 0<h[11]<=T and h[12]<=h[11]
    lengths=h[31:37];assert all(lengths) and sum(lengths)==len(s.data)-s.at
    sections=[s.take(n) for n in lengths];s.end()
    language,raw,vh,meta=closed377.values_payload(sections[2],old,h[9])
    ep=old.Words(sections[3]);eh=ep.record(37)
    assert eh[0] in (3,4) and eh[1]==33039 and eh[2:6]==h[9:13]
    assert eh[12:17]==(1,1,301,1300,2) and eh[28:30]==(14966,64) and eh[35] in (2,3)
    assert (eh[0],eh[35],h[1]) in ((3,2,2),(4,3,3)) and eh[26]==1 and 1<=eh[25]<=4
    qp=old.Words(sections[4]);q=qp.record(37);qp.end();assert q[0]==1
    ref=old.Words(sections[5]);fixed=ref.record(84);extension=ref.record(17)
    assert fixed[0] in (2,3,4) and fixed[1]==1
    prepared=ref.record(67) if fixed[0]>=3 else (0,)*67
    admission=ref.record(9) if fixed[0]==4 else (0,)*9
    assert fixed[2]<=eh[24] and prepared[6]+prepared[7]<=fixed[2]
    keys=None
    if eh[30]==0:
        assert eh[31]==eh[33]==0
        members=ep.record(eh[32]);keys=tuple(old.exact_members(old.slice_range(members,ep.record(2))) for _ in range(eh[34]));roles=ep.record(eh[34]);ep.end()
        assert all(role in (0,1) for role in roles) and all(101<=len(k)<=1300 for k in keys)
    value=dict(header=h,sections=sections,whole=sections[0],identity=sections[1],language=language,raw=raw,value_header=vh,metadata=meta,
        epoch=eh,query=q,joint_trials=fixed[2],refinement_fixed=fixed,prepared=prepared,admission=admission,initial_members=keys)
    if output is not None:
        with Path(output).open('xb') as f:f.write(sections[0])
    return value

def admitted_domain(snapshot,domain,cold=False):
    p=exact(domain['primary_members']);plan=domain['plan'];keys=[exact(x['members']) for x in plan]
    assert 301<=len(p)<=1300 and 1<=len(keys)<=64 and len(set(keys))==len(keys)
    for key in keys:assert 101<=len(key)<=1300 and set(key)<=set(p)
    assert tuple(snapshot['metadata']['primary'])==p
    expected_protected=tuple(exact(k) for k in domain['protected_members'])
    assert set(snapshot['metadata']['protected'])==set(expected_protected)
    # Actual archive metadata is authoritative; requested convenience rows do
    # not inherit old protected status. Mandatory rows must remain represented.
    actual={(tuple(x['members']),x['role']) for x in snapshot['raw']['ports']}
    for item,k in zip(plan,keys):
        if cold or item['role']=='mandatory':assert (k,'M' if item['role']=='mandatory' else 'O') in actual
    if cold:
        assert set(snapshot['initial_members'])==set(keys)
        assert snapshot['epoch'][6:11]==(domain['seed'],domain['seed'],0,0,0)
        assert snapshot['epoch'][30:32]==(0,0) and snapshot['joint_trials']==0
        assert snapshot['query']==(1,)+(0,)*36
        assert not any(snapshot['prepared']) and not any(snapshot['refinement_fixed'][3:18])
    return dict(primary_members=p,protected_members=expected_protected,actual_ports=[dict(members=x['members'],role=x['role'],parent=x['parent'],depth=x['depth']) for x in snapshot['raw']['ports']],
        revision=snapshot['value_header'][1],joint_trials=snapshot['joint_trials'],trial_ceiling=snapshot['epoch'][24],seed=snapshot['epoch'][6],next_rng=snapshot['epoch'][7])

def domain_change(old,new,domain):
    old_keys=[exact(x) for x in domain['old_searched_members']]
    assert [len(k) for k in old_keys]==[505,292] and set(old_keys[1])<set(old_keys[0])
    old_actual={tuple(x['members']) for x in old['raw']['ports']}
    assert set(old_keys)<=old_actual
    p=set(exact(domain['primary_members']));searched=set().union(*map(set,old_keys));fresh=sorted(p-searched)
    assert fresh,'Root must choose a genuinely changed domain with formerly frozen members'
    crossed=[k for k in old_keys if set(k)<p]
    assert crossed,'new primary must cross at least one prior exact convenience boundary'
    assert not p<=searched and len(p)<=1300
    old_protected=set(map(tuple,old['metadata']['protected']));new_protected=set(map(tuple,new['metadata']['protected']))
    old_ports={(tuple(x['members']),x['role']) for x in old['raw']['ports']};new_ports={(tuple(x['members']),x['role']) for x in new['raw']['ports']}
    admitted=sorted(new_ports-old_ports);dropped=sorted(old_ports-new_ports)
    assert admitted or old_protected!=new_protected
    return dict(old_searched_members=old_keys,new_primary_members=sorted(p),newly_searched=fresh,formerly_frozen_in_new_primary=fresh,
        previously_searched_retained=sorted(p&searched),old_primary_members=old['metadata']['primary'],
        old_protected_members=sorted(old_protected),new_protected_members=sorted(new_protected),dropped_protected_members=sorted(old_protected-new_protected),crossed_old_boundaries=crossed,
        admitted_ports=[dict(members=k,role=r) for k,r in admitted],dropped_ports=[dict(members=k,role=r) for k,r in dropped],
        old_entries=old['header'][37],new_entries=new['header'][37],old_revision=old['value_header'][1],new_revision=new['value_header'][1],
        old_value_sha256=hashlib.sha256(old['sections'][2]).hexdigest(),new_value_sha256=hashlib.sha256(new['sections'][2]).hexdigest(),
        old_alternatives_preserved_in_old_archive=True,new_owner_is_carrier_only=True,inherited_pruning=False,inherited_exclusions=False)

def native_checkpoint(row,snapshot):
    assert row['completed'] and row['published'] and not row['cancelled']
    assert row['source_fresh'] and row['reload_fresh'] and 0<row['source_work'] and 0<row['reload_work']
    assert row['source_work']+row['reload_work']<=row['work']<=OP
    assert (row['leaves'],row['sites'],row['classes'])==(33039,29903,14966)
    assert (row['source_TOTAL'],row['source_UA'])==(row['reload_TOTAL'],row['reload_UA'])==snapshot['header'][7:9]
    assert (row['W'],row['P'])==tuple(snapshot['header'][i] for i in (10,12))

def prepared_diagnostics(events,request,scratch_cap):
    calls=rows(events,'prepared_operation');assert calls and calls[0]['operation']=='begin'
    assert sum(x['operation']=='begin' for x in calls)==1 and len({x['op'] for x in calls})==len(calls)
    declared=request['prepared'];binding=one(events,'prepared_request');session=(binding['pid'],binding['session'],binding['basis_generation'],binding['basis_revision'],binding['part'])
    advances=rows(events,'prepared_advance_request');assert len({x['op'] for x in advances})==len(advances)
    by_op={x['op']:x for x in advances};previous_work=0;last=None;useful=[];actual_advances=[]
    for call in calls:
        assert (call['pid'],call['session'])==session[:2]
        assert previous_work<=call['work']<=declared['work']
        assert sum(call[k] for k in ('preparation_work','search_work','staging_work','verification_work','control_work'))==call['work']
        delta_W=call['work']-previous_work
        assert call['W']==call['before_W']+delta_W and call['P']==call['before_P']
        assert call['spr_policy']==declared['spr_policy'] and call['spr_accounting']=='diagnostic_subset'
        assert call['spr_work']==call['spr_scan_work']<=call['search_work']
        pattern_sum=call['active_classes']+call['invariant_classes']
        assert pattern_sum in (0,14966), 'a nonzero partial class roster cannot be called full-pattern'
        assert call['spr_candidates_scored']<=call['candidates_scored'] and call['spr_batch_copy_bytes']<=call['copy_bytes']
        assert 0<=call['spr_scratch_entry_bytes']<=call['spr_scratch_peak_bytes']<=scratch_cap
        assert 0<=call['spr_scratch_return_bytes']<=call['spr_scratch_peak_bytes']
        assert call['spr_batches_completed']<=call['spr_batches_started']
        if last:
            for k in ('work','copy_bytes','candidates_scored','seed_evaluations','starts_started','starts_completed','accepted_nni','accepted_spr','spr_improving_prefixes','spr_scan_work','spr_cuts_completed'):
                assert call[k]>=last[k],k
        if call['operation']=='advance':
            assert last is not None and call['op'] in by_op
            a=by_op[call['op']]
            assert (a['pid'],a['session'],a['basis_generation'],a['basis_revision'],a['part'])==session
            assert a['row']<len(declared['advances']) and a['start']==declared['advances'][a['row']]['start']
            assert a['neighborhoods']==declared['advances'][a['row']]['neighborhoods'] and a['work']==declared['advances'][a['row']]['work']
            numerical=call['candidates_scored']-last['candidates_scored'];search=call['search_work']-last['search_work']
            effective=bool(delta_W>0 and numerical>0 and search>0 and pattern_sum==14966 and not call['cancelled'] and not call['stale'] and call['error'] in (0,4))
            quantum=dict(op=call['op'],row=a['row'],start=a['start'],positive_W=delta_W,new_candidates=numerical,new_full_pattern_candidates=(numerical if pattern_sum==14966 else None),search_W=search,
                pattern_classes=pattern_sum,full14966_patterns=pattern_sum==14966,useful=effective,session_binding=session,error=call['error'])
            actual_advances.append(quantum)
            if effective:useful.append(quantum)
        previous_work=call['work'];last=call
    assert len(actual_advances)==len(advances)
    closed=one(events,'prepared_closed');assert not closed['open']
    bound=one(events,'prepared_schedule_bound');assert bound['declared_rows']==len(declared['advances'])
    assert bound['advance_calls']==len(actual_advances)
    assert bound['visited_rows']==bound['advance_calls']+bound['skipped_rows'] and bound['unexecuted_tail']==bound['declared_rows']-bound['visited_rows']
    assert not bound['plateau_inferred_from_bound']
    starts=[x for x in rows(events,'prepared_start') if x['op']==max(x['op'] for x in rows(events,'prepared_start'))]
    assert len(starts)==len(declared['starts'])
    return dict(calls=calls,last=last,starts=starts,schedule=bound,completed=bool(last['completed']),retained=last['retained'],
        complete_spr_neighborhoods=sum(x['spr_completed'] for x in starts),improving_cut_prefixes=last['spr_improving_prefixes'],
        accepted_nni=last['accepted_nni'],accepted_spr=last['accepted_spr'],partial=bool(bound['finite_call_cap_reached'] or bound['public_resource_terminal']),
        actual_advances=actual_advances,useful_advances=useful,useful_advance_count=len(useful),single_context_session=session,
        multiple_useful_same_context_quanta=len(useful)>=2,full_pattern_evidence_scope='each counted useful advance, positive complete candidate delta; zero is unknown, never full',
        diagnostic_work_and_copies_are_subsets=True)


def prepared_details(events,source,final,request,domain,scratch_cap,native_pid):
    """Shared public scope/numerical observer for ordinary and preserved runs.

    Per-start extent fields are reported diagnostics. They are not authority
    for the prepared binding and no zero/nonzero promise is imposed on any kind.
    """
    detail=prepared_diagnostics(events,request,scratch_cap)
    target=one(events,'target');binding=one(events,'target_binding');announced=one(events,'prepared_request')
    exact_target=exact(domain['plan'][request['prepared']['target']]['members'])
    assert exact(target['members'])==exact_target and target['leaves']==len(exact_target) and target['role']==0
    assert binding['exact_matches']==1 and binding['revision']==source['value_header'][1]==announced['basis_revision']
    assert binding['target']==announced['target']==request['prepared']['target']
    assert binding['current_part']==target['current_part']==announced['part']
    assert (binding['W'],binding['P'])==(source['header'][10],source['header'][12]+one(events,'restore')['work'])
    assert announced['pid']==native_pid and detail['single_context_session']==(native_pid,announced['session'],announced['basis_generation'],announced['basis_revision'],announced['part'])
    patterns=one(events,'patterns')
    assert (patterns['leaves'],patterns['sites'],len(patterns['classes']),len(patterns['site_classes']))==(33039,29903,14966,29903)
    profiles=rows(events,'pattern_profile');assert len(profiles)==len(detail['calls'])
    counted={x['op'] for x in detail['useful_advances']}
    for call,profile in zip(detail['calls'],profiles):
        assert profile['origin']==call['operation'] and profile['classes'] in (0,14966)
        assert profile['active_classes']+profile['invariant_classes']==profile['classes']
        assert all(call[k]>=0 for k in ('node_class_cells','edge_class_cells','tiles','active_classes','invariant_classes'))
        if call['op'] in counted:
            assert profile['prepared'] and not profile['cancelled'] and profile['classes']==14966
            assert (profile['active_classes'],profile['invariant_classes'])==(call['active_classes'],call['invariant_classes'])
            if profile['active_classes']:assert 1<=profile['numeric_tile_classes']<=64
    old_union=set().union(*map(set,domain['old_searched_members']));newly=sorted(set(exact_target)-old_union)
    detail['actual_search_members']=exact_target;detail['newly_searched_members']=newly;detail['formerly_frozen_members']=newly
    detail['crossed_old_boundaries']=[k for k in domain['old_searched_members'] if set(k)<set(exact_target)]
    detail['actual_target_members']=len(exact_target);detail['changed_domain_target']=bool(301<=len(exact_target)<=1300 and newly and detail['crossed_old_boundaries'])
    detail['target_binding']=binding;detail['prepared_binding']=announced
    detail['scope_authority']='complete target.members + unique current-part/revision binding + one pinned PID/session/basis/part; per-start extents are diagnostic only'
    # The public67-word completed prepared history binds actual aggregate/LAST
    # and declaration triples; no per-start member extent is substituted.
    aggregate=('attempts','finished','failures','discards','adoptions','work','candidates_scored','seed_evaluations','starts_started','starts_completed','accepted_nni','accepted_spr','retained')
    last_names=('ordinal','input_revision','result_revision','part','before_work','after_work','work','before_total','before_ua','after_total','after_ua','starts','starts_started','starts_completed','candidates_scored','seed_evaluations','accepted_nni','accepted_spr','retained','new_contexts','retired_ports','retired_contexts','max_neighborhoods','max_spr_escapes','retain_limit','published','adopted','cancelled','discarded','error_code')
    summaries=[x for x in rows(events,'prepared_summary') if x['origin']=='closed-inspect'];lasts=[x for x in rows(events,'prepared_last') if x['origin']=='closed-inspect'];assert len(summaries)==len(lasts)==1
    saved=final['prepared'];assert tuple(summaries[0][k] for k in aggregate)==saved[:13]
    assert tuple(lasts[0][k] for k in last_names)==saved[13:43]
    declarations=tuple(tuple(saved[i:i+3]) for i in range(43,67,3))
    expected=tuple(tuple(x[:3]) for x in request['prepared']['starts'])+((0,0,0),)*(8-len(request['prepared']['starts']))
    assert declarations==expected
    assert final['joint_trials']-source['joint_trials']==detail['last']['candidates_scored']+detail['last']['seed_evaluations']
    assert final['epoch'][6:]==source['epoch'][6:] and final['sections'][3][37*8:]==source['sections'][3][37*8:]
    assert detail['last']['adopted']==lasts[0]['adopted']
    detail['saved_completed_history_matched']=True
    return detail

def structure_identity(tokens):
    """Exact rooted-unordered whole structure, not a score or mask oracle.

    Canonicalize actual binary observations by each child's unique minimum
    logical leaf rank; compare full canonical token tuples, not only digests.
    """
    tokens=tuple(tokens);assert len(tokens)==66077
    node=[];pending=[];seen=set()
    for word in reversed(tokens):
        assert type(word) is int and 0<=word<=U64
        if word!=U64:
            assert word<33039 and word not in seen;seen.add(word)
            node.append((-1,-1,word,word));pending.append(len(node)-1)
        else:
            assert len(pending)>=2
            left,right=pending.pop(),pending.pop()
            if node[left][3]>node[right][3]:left,right=right,left
            node.append((left,right,U64,node[left][3]));pending.append(len(node)-1)
    assert len(pending)==1 and seen==set(range(33039))
    todo=pending;canonical=[]
    while todo:
        left,right,word,_=node[todo.pop()];canonical.append(word)
        if word==U64:todo.extend((right,left))
    assert len(canonical)==66077
    digest=hashlib.sha256(b''.join(x.to_bytes(8,'little') for x in canonical)).hexdigest()
    return tuple(canonical),dict(sha256=digest,nodes=66077,leaves=33039,scope='exact_full_rooted_unordered_global_logical_leaf_rank_tree')


def whole_identity(path,old,held):
    """Independently parse the actual PB carrier, preserving all leaf ranks."""
    tree=old.pb_tree(held,Path(path).read_bytes());todo=[tree];tokens=[]
    while todo:
        node=todo.pop()
        if node[0]=='leaf':tokens.append(node[1])
        else:
            assert len(node)==3;tokens.append(U64);todo.extend((node[2],node[1]))
    return structure_identity(tokens)


def acquisition_identity_step(events,step,previous,previous_score,native_pid):
    def pick(phase):
        found=[x for x in rows(events,phase) if x['step']==step];assert len(found)==1,(phase,step,len(found));return found[0]
    boundary=pick('acquisition_identity_boundary');q=pick('acquisition_quantum')
    pair=[x for x in rows(events,'carrier_structure') if x['step']==step];assert len(pair)==2
    parts={x['side']:x for x in pair};assert set(parts)=={'before','after'}
    identity=(native_pid,q['owner_cookie'])
    assert q['pid']==native_pid and boundary['pid']==native_pid and boundary['owner_cookie']==identity[1]
    for x in pair:
        assert (x['pid'],x['owner_cookie'])==identity and (x['leaves'],x['nodes'])==(33039,66077)
        assert x['encoding']=='fixed_binary_preorder_global_rank_uint64max_internal'
    before,before_observation=structure_identity(parts['before']['tokens']);after,after_observation=structure_identity(parts['after']['tokens'])
    assert before==previous, 'actual quantum input is not the qualified/preceding whole carrier'
    assert (boundary['before_total'],boundary['before_ua'])==tuple(previous_score)
    change=boundary['after_adoptions']-boundary['before_adoptions'];assert change in (0,1) and bool(change)==bool(boundary['adopted'])
    if boundary['adopted']:assert boundary['committed'] and boundary['after_total']<boundary['before_total']
    else:
        assert before==after, 'non-adopted acquisition changed the actual whole carrier structure'
        assert (boundary['after_total'],boundary['after_ua'])==tuple(previous_score)
    loci=[x for x in rows(events,'acquired_locus') if x['step']==step]
    if boundary['committed']:
        assert len(loci)==1 and loci[0]['committed'] and bool(loci[0]['adopted'])==bool(boundary['adopted'])
        assert (loci[0]['pid'],loci[0]['owner_cookie'])==identity
    else:assert not loci and not boundary['adopted']
    receipt=dict(step=step,pid=native_pid,owner_cookie=identity[1],before=before_observation,after=after_observation,
        exact_structure_preserved=before==after,adopted=bool(boundary['adopted']),committed=bool(boundary['committed']),
        before_TOTAL=boundary['before_total'],before_UA=boundary['before_ua'],after_TOTAL=boundary['after_total'],after_UA=boundary['after_ua'])
    return after,(boundary['after_total'],boundary['after_ua']),receipt


def acquisition_diagnostics(events,request,identity_receipts):
    quanta=rows(events,'acquisition_quantum');calls=rows(events,'acquisition');loci=rows(events,'acquired_locus')
    assert len(quanta)==len(calls)==len(identity_receipts)<=request['acquisition_quanta']
    assert [x['step'] for x in quanta]==list(range(len(quanta)))==[x['step'] for x in calls]
    assert len({(x['pid'],x['owner_cookie']) for x in quanta})==1
    useful=[];details=[]
    for q,a,identity in zip(quanta,calls,identity_receipts):
        assert a['step']==identity['step']==q['step'] and a['W']-q['before_W']==a['work'] and a['P']==q['before_P']
        current=[x for x in loci if x['step']==q['step']]
        full=a['profile_complete'] and a['classes']==14966 and a['active_classes']+a['invariant_classes']==14966
        real=bool(a['work']>0 and identity['committed'] and a['committed'] and a['search_entered'] and a['search_returned'] and a['search_retained'] and a['moves_scored']>0 and full)
        if current:
            key=exact(current[0]['exact_members']);assert 301<=len(key)<=1300 and current[0]['members']==len(key)
        detail=dict(step=q['step'],work=a['work'],moves_scored=a['moves_scored'],full14966_patterns=bool(full),committed=identity['committed'],useful=real,identity=identity)
        details.append(detail)
        if real:useful.append(detail)
    return dict(actual_loci=loci,attempts=calls,declared_quanta=request['acquisition_quanta'],executed_quanta=len(quanta),
        useful_quanta=useful,useful_quantum_count=len(useful),multiple_useful_same_owner_quanta=len(useful)>=2,quanta=details,
        same_owner_binding=(quanta[0]['pid'],quanta[0]['owner_cookie']) if quanta else None,identity_checked_at_every_quantum=True)

def continuation_diagnostics(events,source,final,request):
    c=request['continue_trials'];announced=one(events,'continuation_request');call=one(events,'continuation_operation');next_basis=one(events,'continuation_basis_after')
    assert announced['basis_binding']==c['basis_binding']=='actual_current_after_restore' and announced['basis_binding_code']==1
    for name,field in (('expected_revision','expected_revision'),('expected_query','query_ordinal'),('expected_joint','joint_usage'),('expected_old_ceiling','old_ceiling'),('new_joint_ceiling','new_ceiling'),('operation_work','operation_work')):
        assert announced[name]==c[field]
    assert announced['actual_owner_matched'] and announced['actual_basis_generation']>0
    assert announced['actual_basis_revision']==c['expected_revision']==source['value_header'][1]
    assert source['header'][1]==2 and source['epoch'][0]==3 and source['epoch'][35]==2 and source['refinement_fixed'][0] in (2,3)
    assert final['header'][1]==3 and final['epoch'][0]==4 and final['epoch'][35]==3 and final['refinement_fixed'][0]==4
    assert source['query'][31] and not source['query'][36] and source['query'][17]==source['value_header'][1] and source['query'][15]==c['query_ordinal']
    assert c['joint_usage']==source['joint_trials']==source['epoch'][24]==c['old_ceiling']<c['new_ceiling']<=50689280
    assert call['okay'] and call['basis_matched'] and call['attempted'] and call['published'] and not call['stale'] and not call['error']
    assert call['work']==13<=c['operation_work'] and call['W']==call['before_W']+13 and call['P']==call['before_P']
    assert (call['before_W'],call['before_P'])==(source['header'][10],source['header'][12]+one(events,'restore')['work'])
    assert final['header'][3:10]==source['header'][3:10]
    assert final['header'][10]==source['header'][10]+13 and final['joint_trials']==source['joint_trials']
    assert final['epoch'][24]==c['new_ceiling']
    # Exact whole/observation/language/query/epoch history preservation.
    for i in (0,1,2,4):assert final['sections'][i]==source['sections'][i]
    assert final['value_header']==source['value_header'] and final['metadata']==source['metadata']
    assert final['epoch'][1:3]==source['epoch'][1:3] and final['epoch'][4]==source['epoch'][4]
    assert final['epoch'][6:24]==source['epoch'][6:24] and final['epoch'][25:35]==source['epoch'][25:35] and final['epoch'][36]==source['epoch'][36]
    assert final['sections'][3][37*8:]==source['sections'][3][37*8:]
    assert final['refinement_fixed'][1:]==source['refinement_fixed'][1:] and final['prepared']==source['prepared']
    assert final['sections'][5][8:101*8]==source['sections'][5][8:101*8]
    old_fixed=168 if source['refinement_fixed'][0]>=3 else 101
    assert final['sections'][5][307*8:]==source['sections'][5][old_fixed*8:]
    admission=(1,source['value_header'][1],c['query_ordinal'],c['joint_usage'],c['old_ceiling'],c['new_ceiling'],call['before_W'],call['W'],13)
    assert final['admission']==admission
    assert next_basis['revision']==c['expected_revision'] and next_basis['old_basis_expired'] and next_basis['generation']!=announced['actual_basis_generation']
    return dict(operation=call,request=announced,admission=admission,basis_after=next_basis,one_explicit_transaction=True,
        work_limits_preserved=True,persistence_limits_preserved=True,whole_language_query_rng_history_preserved=True,
        actual_trials_unchanged=final['joint_trials'],old_ceiling=c['old_ceiling'],new_ceiling=c['new_ceiling'],actual_W=13,no_search_executed=True)

def closing(events,source,final,request,g):
    destroyed=one(events,'destroyed');assert destroyed['result']==0 and destroyed['providers_zero']
    retired=one(events,'retirement');assert retired['owner_reset'] and retired['owned_usable']
    assert (retired['owned_leaves'],retired['owned_sites'],retired['owned_classes'])==(33039,29903,14966)
    for b in rows(events,'budget')+rows(events,'destroyed_budget'):
        assert b['limit']==g['role_caps'][ROLES.index(b['role'])] and 0<=b['current']<=b['peak']<=b['limit']
        if b['phase']=='destroyed_budget':assert b['current']==0
    for b in rows(events,'provider'):assert b['current']==0
    if request['mode']=='handoff':
        h=one(events,'handoff');assert h['okay'] and h['experiment_from_fold'] and h['experiment_replaced_owner'] and h['attempted'] and h['published']
        assert h['experiment_source_backings'] and h['experiment_source_providers']
        assert not any(h[k] for k in ('experiment_persistence_work','experiment_input_opened','experiment_loaded','experiment_finalized','cancelled'))
        replacement=one(events,'replacement');assert replacement['old_handle_invalid'] and replacement['source_alive']
        assert tuple(final['header'][14:22])==tuple(g['role_caps'])
        assert [x['limit'] for x in rows(events,'handoff_role')]==g['role_caps']
        assert len(rows(events,'handoff_role'))==8 and len(rows(events,'handoff_temporary'))==5
        for b in rows(events,'handoff_role')+rows(events,'handoff_temporary'):assert 0<=b['current']<=b['peak']<=b['limit']
        for b in rows(events,'handoff_temporary'):
            if b['index']!=3:assert b['limit']==b['current']==b['peak']==b['copies']==0
        attempt=[x for x in rows(events,'state') if x['label']=='fresh_attempt_returned'];assert len(attempt)==1;attempt=attempt[0]
        fresh=g['fresh'];assert attempt['W']==fresh['W_spent']+attempt['work'] and attempt['P']==fresh['P_spent']
        assert final['header'][10]==attempt['W'] and final['header'][12]>=attempt['P']
        assert (final['header'][9],final['header'][11])==(fresh['W_limit'],fresh['P_limit'])
        assert source['whole']==final['whole'] and source['identity']==final['identity']
        oldcp=rows(events,'checkpoint')[0]
        assert oldcp['P']-source['header'][12]==one(events,'restore')['work']+oldcp['work']
        assert final['header'][12]-fresh['P_spent']==rows(events,'checkpoint')[-1]['work']
        clean=[x for x in rows(events,'workspace_inventory') if x['label']=='cleanup'];assert len(clean)==1
        assert clean[0]['okay'] and not any(clean[0][k] for k in ('private_owned','folds','objects','local_owner'))
        new_W=final['header'][10]-fresh['W_spent'];new_P=oldcp['P']-source['header'][12]+final['header'][12]-fresh['P_spent']
        return dict(new_W=new_W,new_P=new_P,old_owner_P=oldcp['P']-source['header'][12],fresh_owner_W=new_W,fresh_owner_P=final['header'][12]-fresh['P_spent'],
            old_new_overlap_reservation=h['reserved_bytes'],new_provider_copies=h['experiment_copy_bytes'],source_preparation_work=h['source_preparation_work'],plan_work=h['experiment_plan_work'])
    assert source['identity']==final['identity']
    assert (source['header'][9],source['header'][11])==(final['header'][9],final['header'][11])
    assert final['header'][10]>=source['header'][10] and final['header'][12]>=source['header'][12]
    assert final['header'][12]-source['header'][12]==one(events,'restore')['work']+sum(x['work'] for x in rows(events,'checkpoint'))
    if request['mode']=='work':
        if request['operation']=='acquire':
            quantum=rows(events,'acquisition_quantum');calls=rows(events,'acquisition');assert len(quantum)==len(calls)
            for q,a in zip(quantum,calls):assert a['W']-q['before_W']==a['work'] and a['P']==q['before_P']
            assert final['header'][10]-source['header'][10]==sum(a['work'] for a in calls)
            assert sum(bool(x['adopted']) for x in rows(events,'acquired_locus'))==sum(x['label'].startswith('gain-') for x in rows(events,'snapshot'))
        elif request['operation']=='prepared':
            calls=rows(events,'prepared_operation');assert calls
            assert final['header'][10]-source['header'][10]==calls[-1]['work']
            if calls[-1]['adopted']:assert final['header'][7]<source['header'][7]
            else:assert final['whole']==source['whole']
        elif request['operation']=='continue_trials':
            continuation_diagnostics(events,source,final,request)
            assert final['header'][10]-source['header'][10]==one(events,'continuation_operation')['work']
        else:assert final['header'][10]-source['header'][10]==one(events,'query')['work']
    if request['mode']=='normal_restore':
        assert source['whole']==final['whole'] and all(source['sections'][i]==final['sections'][i] for i in (1,2,4,5))
        assert source['sections'][3][37*8:]==final['sections'][3][37*8:]
        assert source['header'][10]==final['header'][10] and source['epoch'][6:]==final['epoch'][6:]
    if request['mode']=='work' and request['operation']=='query':
        call=one(events,'query');assert call['attempted'] and call['retained'] and not call['cancelled'] and not call['stale'] and call['error'] in (0,4)
        assert sum(call[k] for k in ('search_work','transfer_work','identity_work','rebase_work','compile_work','inventory_work','verification_work','control_work'))==call['work']
        if call['adopted']:assert final['header'][7]<source['header'][7]
        else:assert source['whole']==final['whole']
    return dict(new_W=final['header'][10]-source['header'][10],new_P=final['header'][12]-source['header'][12])
