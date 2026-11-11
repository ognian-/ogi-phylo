"""Independent public-data checker definitions. Root alone may import/execute.

No optimizer or objective scorer. Generated public keys are decoded solely for
legal observation/member/required-clade and exact topology-diversity auditing.
"""
import hashlib
import json
from pathlib import Path

W_LIMIT,P_LIMIT,W0,P0 = 560000000000,600000000000,101965575568,172831905247
ACQUIRED,BASE_CANDIDATES,TRIALS,RNG = 1802004,162486,12672320,5232703935550177304
GEN_AGG = ('generator_attempts','constructions','duplicate_starts','generator_draws','generator_edits','seed_evaluations')
GEN_LAST = ('generator_seed','generator_next_rng','generator_depth','generator_draws','generator_edits',
            'constructions','duplicate_starts','seed_evaluations','required_groups','structural_retention')
INC,MASK = 0x9e3779b97f4a7c15,(1<<64)-1


def digest(value): return hashlib.sha256(json.dumps(value,separators=(',',':')).encode()).hexdigest()


def key_identity(words, members, required=()):
    """Read one complete binary key and canonicalize sibling order for equality.

    This only audits an already emitted native topology; it never proposes a
    topology, picks a seed or evaluates its objective. Full canonical tokens,
    rather than their digest alone, decide cross-call equality.
    """
    assert len(words) == 2*(2*len(members)-1)
    pending,leaves = 1,[]
    for kind,value in zip(words[::2],words[1::2]):
        assert pending; pending -= 1
        if kind == 1: assert value == 0; pending += 2
        else: assert kind == 0 and 0 <= value < 33039; leaves.append(value)
    assert not pending and tuple(sorted(leaves)) == tuple(members) and len(set(leaves)) == len(leaves)
    stack,clades = [],set()
    for kind,value in reversed(tuple(zip(words[::2],words[1::2]))):
        if kind == 0:
            tree=(0,value); leafset=frozenset((value,))
        else:
            assert len(stack) >= 2
            left,a=stack.pop(); right,b=stack.pop(); assert not a&b
            tree=(1,*sorted((left,right))); leafset=a|b
        clades.add(leafset); stack.append((tree,leafset))
    assert len(stack) == 1 and stack[0][1] == frozenset(members)
    assert all(frozenset(group) in clades for group in required)
    tokens,todo = [],[stack[0][0]]
    while todo:
        tree=todo.pop(); tokens.extend((tree[0],tree[1] if tree[0] == 0 else 0))
        if tree[0] == 1: todo.extend((tree[2],tree[1]))
    return tuple(tokens)


def refinement(data,snapshot,old,prior373):
    stream=old.Words(data); h=stream.record(84); version=h[0]; assert version in (1,2)
    extension=stream.record(17) if version == 2 else (h[26],)+(0,)*16
    assert h[1:4] == (1,ACQUIRED,1)
    assert h[4:16] == (20806092,8919793680537413719,60000000000,54875951213,P_LIMIT,67666195449,4,RNG,1,161,0,500000000000)
    assert 18 <= h[16] <= P_LIMIT-67666195449 and h[17] == ACQUIRED
    assert h[18] == 1; policy=h[19:26]
    assert 0 < policy[0] <= 59999526579 and 14966 <= policy[1] <= 1000000 and policy[2] == 64
    assert 1 <= policy[3] <= 64 and policy[4] <= 3 and 1 <= policy[5] <= 10870316 and policy[6] == 2
    summary=dict(zip(prior373.AGG,h[26:40])); summary.update(zip(GEN_AGG,extension[1:7]))
    last=dict(zip(prior373.LAST,h[40:84])); last.update(zip(GEN_LAST,extension[7:17]))
    legacy=extension[0]; assert legacy <= summary['attempts']
    assert summary['finished']+summary['failures'] == summary['attempts'] and summary['adoptions'] <= summary['finished']
    assert summary['work'] >= legacy*58+(summary['attempts']-legacy)*74
    assert summary['generator_attempts'] <= summary['attempts']-legacy
    assert summary['duplicate_starts'] <= summary['constructions'] <= summary['generator_attempts']
    assert summary['seed_evaluations'] <= summary['constructions']
    assert ACQUIRED+summary['candidates_scored']+summary['seed_evaluations'] <= TRIALS
    assert summary['nni_completed'] <= summary['nni_attempted'] and summary['spr_completed'] <= summary['spr_attempted']
    assert summary['accepted_steps'] <= summary['nni_completed']+summary['spr_completed']
    members=stream.record(last['member_count']); seed=tuple(stream.record(4) for _ in range(last['choice_count']))
    endpoint=tuple(stream.record(4) for _ in range(last['endpoint_choice_count']))
    seed_key,endpoint_key=stream.record(last['seed_key_words']),stream.record(last['endpoint_key_words']); stream.end()
    assert last['ordinal'] == summary['attempts'] and last['work']+last['before_work'] == last['after_work'] <= snapshot['header'][10]
    assert (58 if last['ordinal'] <= legacy else 74) <= last['work'] <= policy[0]
    assert summary['work']-last['work'] <= last['before_work']
    assert last['seed_kind'] <= 5 and last['stop'] <= 10 and last['outcome'] <= 2 and last['error_code'] <= 6
    assert all(last[k] in (0,1) for k in prior373.LAST[31:39]) and last['structural_retention'] in (0,1)
    assert last['nni_attempted']+last['spr_attempted'] <= 64 and last['spr_attempted'] <= 3
    for prefix in ('nni','spr'):
        assert last[prefix+'_completed'] <= last[prefix+'_attempted'] <= summary[prefix+'_attempted']
    assert last['candidates_scored'] <= summary['candidates_scored']
    generated=last['seed_kind'] in (4,5)
    assert bool(last['structural_retention']) == generated
    if generated:
        assert last['constructions'] in (0,1) and last['duplicate_starts'] <= last['constructions'] and last['seed_evaluations'] <= last['constructions']
        assert last['generator_next_rng'] == (last['generator_seed']+INC*last['generator_draws'])&MASK
        if last['seed_kind'] == 4: assert last['generator_depth'] == last['generator_edits'] == 0
        else: assert 1 <= last['generator_depth'] <= 64 and last['generator_edits'] <= last['generator_depth']
        for key in GEN_AGG[1:]: assert last[key] <= summary[key]
    else: assert not any(last[k] for k in GEN_LAST)
    for word in (seed,endpoint):
        assert len({v[0] for v in word}) == len(word) <= 79
        assert all(p < 79 and q < 100000 and a < 64 and b < 64 for p,q,a,b in word)
    required=[]; seed_canonical=None
    if last['seed_ready']:
        assert 101 <= len(members) <= 300 and members == old.exact_members(members) and seed
        required=[group for group in snapshot['metadata']['protected'] if set(group) <= set(members)]
        seed_canonical=key_identity(seed_key,members,required)
        if generated: assert last['constructions'] == last['seed_evaluations'] == 1
    else: assert not (members or seed or endpoint or seed_key or endpoint_key)
    if last['prefix_ready']: key_identity(endpoint_key,members,required)
    else: assert not endpoint_key
    if last['finished']:
        assert last['seed_ready'] and last['prefix_ready'] and endpoint and not last['cancelled'] and not last['error_code']
        assert 1 <= last['selected_endpoints'] <= 2
        assert (last['outcome'] == 1 and last['stop'] in (1,2,3)) or (last['outcome'] == 2 and last['stop'] in (4,5,6,7,8))
    else: assert not endpoint and not last['adopted']
    if last['adopted']:
        assert last['finished'] and last['after_total'] == last['endpoint_total'] < last['before_total']
        assert last['result_revision'] > last['input_revision']
    else: assert last['after_total'] == last['before_total']
    for total,ua in (('before_total','before_ua'),('seed_total','seed_ua'),('endpoint_total','endpoint_ua'),('after_total','after_ua')):
        assert last[ua] <= last[total]
    binding=None
    if last['result_revision'] == snapshot['value_header'][1]:
        assert (last['after_total'],last['after_ua']) == snapshot['header'][7:9]
        if last['finished']: binding=prior373.rebound_endpoint(snapshot,last,endpoint,endpoint_key,members)
    return dict(wire_version=version,legacy_attempts=legacy,logical_fixed=h[1:]+extension,policy=policy,summary=summary,last=last,
                members=members,seed_word=seed,endpoint_word=endpoint,seed_key=seed_key,endpoint_key=endpoint_key,
                canonical_seed=seed_canonical,current_endpoint_binding=binding)


def archive(path,old,legacy,prior373,grant,output=None):
    data=path.read_bytes(); stream=old.framed(data,b'L3LOCA3\0',b'L3LOCE3\0'); stream.take(8); wire=stream.record(48)
    assert wire[:3] == (3,1,6) and wire[4:7] == (33039,29903,14966)
    lengths=wire[31:37]; assert all(lengths) and sum(lengths) == len(stream.data)-stream.at
    sections=[stream.take(n) for n in lengths]; stream.end(); h=wire[:35]+wire[37:]
    assert h[9] == W_LIMIT and h[11] == P_LIMIT and W0 <= h[10] <= W_LIMIT and P0 <= h[12] <= P_LIMIT
    assert h[3] in (0,1,2) and tuple(h[14:22]) == tuple(grant['role_caps']) and h[25] == h[19]
    assert all(h[13:27]) and 0 < h[13] <= P_LIMIT and h[27] in (0,1)
    assert 0 < h[28] <= 100000 and 0 < h[29] <= 200000 and 0 < h[30] <= 1<<30 and 0 < h[45] <= h[44] <= 1<<30
    language,raw,vh,metadata=legacy.values_payload(sections[2],old,W_LIMIT)
    ep=old.Words(sections[3]); eh=ep.record(37)
    assert eh[:2] == (2,33039) and eh[2:6] == h[9:13] and eh[6:8] == (19,RNG)
    assert eh[11:25] == (16,1,1,101,300,2,10,3,16,128,16,100000,358801,12672320)
    assert 1 <= eh[25] <= 64 and eh[26:30] == (1,60000000000,1000000,64) and eh[35:37] == (1,8)
    assert eh[30] == 1 and eh[31] <= 4800
    durable=[ep.record(11) for _ in range(eh[30])]; history=ep.record(eh[31]); members=ep.record(eh[32]); changed=ep.record(eh[33])
    keys=[old.exact_members(old.slice_range(members,ep.record(2))) for _ in range(eh[34])]; roles=ep.record(eh[34]); ep.end()
    assert len(keys) == 79 and not any(roles) and [p[0] for p in language['ports']] == [(k,'M') for k in keys]
    assert eh[8:11] == (sum(r[6] for r in durable),sum(r[7] for r in durable),sum(r[9] for r in durable))
    assert durable[0][4] == eh[6] and durable[-1][5] == RNG and all(r[9] in (0,1) and r[10] in (0,1) for r in durable)
    qp=old.Words(sections[4]); query=qp.record(37); qp.end(); assert query[0] == 1
    result=dict(version=3,wire_header=wire,header=h,sections=sections,language=language,raw=raw,value_header=vh,metadata=metadata,
                whole=sections[0],identity=sections[1],epoch=eh,epoch_tail=sections[3][37*8:],durable_rows=durable,
                initial_members=tuple(keys),query_cells=query,
                selected=tuple(old.exact_members(old.slice_range(history,r[:2])) for r in durable),
                changed_members=tuple(tuple(keys[i] for i in old.slice_range(changed,r[2:4])) for r in durable))
    result['refinement']=refinement(sections[5],result,old,prior373)
    if output is not None:
        with output.open('xb') as target: target.write(sections[0])
    return result


def same_refinement(a,b):
    for key in ('logical_fixed','members','seed_word','endpoint_word','seed_key','endpoint_key'):
        assert a['refinement'][key] == b['refinement'][key], ('refinement history changed',key)


def preserved(initial,previous,current,old,s374,mode,adopted=False):
    for key in ('identity','metadata','durable_rows','selected','changed_members','epoch_tail','initial_members'):
        assert current[key] == previous[key], ('literal acquisition/observation change',key)
    assert current['epoch'][:2] == previous['epoch'][:2] and current['epoch'][6:] == previous['epoch'][6:]
    s374.minima(previous,current); old.ordered_survivors(initial['language'],previous['language'],current['language'],adopted)
    assert old.contexts(previous['language']) <= old.contexts(current['language'])
    if mode != 'refine': same_refinement(previous,current)
    if mode != 'query': assert current['query_cells'] == previous['query_cells']
    if not adopted: assert current['whole'] == previous['whole'] and current['header'][7:9] == previous['header'][7:9]
    if mode == 'restore' or (mode == 'query' and not adopted):
        for key in ('language','raw','value_header'): assert current[key] == previous[key]
    if mode == 'restore': assert current['header'][10] == previous['header'][10]


def target_part(snapshot,members):
    matches=[i for i,p in enumerate(snapshot['language']['ports']) if p[0] == (tuple(members),'M')]
    assert len(matches) == 1; return matches[0]


def tagged(events,phase,origin,s374):
    return s374.one([r for r in events if r.get('origin') == origin],phase)


def basis_part_key(snapshot,members,old,held):
    """Extract one already existing PB clade; no host construction/search."""
    tree=old.pb_tree(held,snapshot['whole']); wanted=old.member_bits(members); bits={}; found=[]; todo=[(tree,False)]
    while todo:
        node,closing=todo.pop()
        if node[0] == 'leaf': value=1<<node[1]
        elif closing: value=bits[id(node[1])]|bits[id(node[2])]
        else: todo.extend(((node,True),(node[2],False),(node[1],False))); continue
        bits[id(node)]=value
        if value == wanted: found.append(node)
    assert len(found) == 1
    words,todo=[],[found[0]]
    while todo:
        node=todo.pop()
        if node[0] == 'leaf': words.extend((0,node[1]))
        else: words.extend((1,0)); todo.extend((node[2],node[1]))
    return key_identity(words,members)


def represented_seed(snapshot,members,words):
    """Recognize one fixed public key in the retained structural grammar.

    This is membership auditing only: no candidate enumeration, objective,
    allele/state row or host-produced start is involved.
    """
    stack=[]
    for kind,value in reversed(tuple(zip(words[::2],words[1::2]))):
        if kind == 0: stack.append(('leaf',value))
        else:
            left,right=stack.pop(),stack.pop(); stack.append(('binary',left,right))
    assert len(stack) == 1
    ports=snapshot['language']['ports']; by_key={row[0]:i for i,row in enumerate(ports)}; memo={}
    def annotation(a,t):
        if a[0] == 'reference': return port(by_key[a[1]],t)
        if a[0] == 'leaf': return a == t
        assert a[0] == 'binary'
        return t[0] == 'binary' and ((annotation(a[1],t[1]) and annotation(a[2],t[2])) or
                                     (annotation(a[1],t[2]) and annotation(a[2],t[1])))
    def port(p,t):
        key=(p,t)
        if key in memo: return memo[key]
        memo[key]=False
        if t[0] == 'binary':
            for geometry,sides in ports[p][3]:
                for left,right in ((t[1],t[2]),(t[2],t[1])):
                    if any(annotation(a,left) for a in sides[0]) and any(annotation(a,right) for a in sides[1]):
                        memo[key]=True; return True
        return False
    return port(target_part(snapshot,members),stack[0])


def validate_refine(events,before,current,step,expected_members,old,held,prior373,s374):
    call=s374.one(events,'refinement'); prior=before['refinement']; now=current['refinement']; last=now['last']
    assert now['wire_version'] == 2 and now['legacy_attempts'] == prior['legacy_attempts']
    assert call['requested_kind'] == step['kind'] and call['requested_seed'] == step['seed'] and call['requested_depth'] == step['depth']
    assert call['requested_work'] == step['work'] and call['requested_trials'] == step['trials']
    assert call['requested_neighborhoods'] == step['neighborhoods'] and call['requested_spr'] == step['spr']
    assert call['call_trial_limit'] == min(step['trials'],TRIALS-ACQUIRED-prior['summary']['candidates_scored']-prior['summary']['seed_evaluations'])
    policy=now['policy']; assert 0 < policy[0] <= min(step['work'],prior['policy'][0])
    assert policy[1:3] == (14966,64) and policy[3] <= min(step['neighborhoods'],prior['policy'][3])
    assert policy[4] <= min(step['spr'],prior['policy'][4]) and policy[5] <= min(call['call_trial_limit'],prior['policy'][5]) and policy[6] == 2
    assert call['attempted'] and now['summary']['attempts'] == prior['summary']['attempts']+1
    assert now['summary']['work'] == prior['summary']['work']+call['work']
    assert last['before_work'] == before['header'][10] and last['after_work'] == current['header'][10] and last['work'] == call['work']
    assert (last['before_total'],last['before_ua']) == before['header'][7:9]
    assert last['seed_kind'] == step['kind'] and call['finished'] == last['finished'] and call['adopted'] == last['adopted']
    assert call['published'] == call['finished'] and call['outcome'] == last['outcome'] and call['error'] == last['error_code']
    deltas=dict(attempts=1,finished=last['finished'],failures=1-last['finished'],adoptions=last['adopted'],work=last['work'],
        accepted_steps=last['accepted_nni']+last['accepted_spr'])
    for name in ('nni_attempted','nni_completed','spr_attempted','spr_completed','candidates_scored','new_contexts','retired_ports','retired_contexts'):
        deltas[name]=last[name]
    deltas['generator_attempts']=int(step['kind'] in (4,5))
    for name in GEN_AGG[1:]: deltas[name]=last[name]
    assert set(deltas) == set(prior373.AGG+GEN_AGG)
    for name,delta in deltas.items(): assert now['summary'][name] == prior['summary'][name]+delta, ('not once-only refinement delta',name)
    assert sum(call[k] for k in ('preparation_work','search_work','staging_work','verification_work','control_work')) <= call['work']
    target=s374.one(events,'target'); assert tuple(target['members']) == tuple(expected_members)
    assert target['current_part'] == target_part(before,expected_members) and target['leaves'] == len(expected_members) and target['role'] == 0
    if last['seed_ready']: assert now['members'] == tuple(expected_members)
    if step['kind'] in (4,5):
        assert last['generator_seed'] == step['seed'] and last['generator_depth'] == step['depth'] and last['structural_retention']
        assert now['summary']['generator_attempts'] == prior['summary']['generator_attempts']+1
    for name in prior373.AGG+GEN_AGG:
        returned=tagged(events,'refinement_summary','returned',s374); inspected=tagged(events,'refinement_summary','inspect',s374)
        assert returned[name] == inspected[name] == now['summary'][name]
    for name in prior373.LAST+GEN_LAST:
        returned=tagged(events,'refinement_last','returned',s374); inspected=tagged(events,'refinement_last','inspect',s374)
        assert returned[name] == inspected[name] == last[name]
    observation=None
    if step['kind'] in (4,5):
        basis_key=basis_part_key(before,expected_members,old,held)
        if now['canonical_seed'] is not None: assert bool(last['duplicate_starts']) == (now['canonical_seed'] == basis_key)
        represented=represented_seed(current,expected_members,now['seed_key']) if last['finished'] else None
        observation=dict(initial_part=step['part'],members=list(expected_members),input_revision=before['value_header'][1],
            basis_whole_sha256=hashlib.sha256(before['whole']).hexdigest(),protection=before['metadata']['protected'],
            kind=step['kind'],seed=step['seed'],depth=step['depth'],effective_bounds=policy,work=call['work'],
            constructions=last['constructions'],basis_duplicate=last['duplicate_starts'],seed_evaluations=last['seed_evaluations'],
            draws=last['generator_draws'],actual_NNI_edits=last['generator_edits'],required_groups=last['required_groups'],
            canonical_key=now['canonical_seed'],canonical_sha256=digest(now['canonical_seed']) if now['canonical_seed'] else None,
            basis_canonical_key=basis_key,
            generated_seed_represented=represented,
            complete_exported_key=bool(now['canonical_seed']),adopted=bool(call['adopted']),stop=last['stop'])
        required={tuple(k) for k in before['metadata']['protected'] if len(k)>1 and set(k)<=set(expected_members)}
        required.add(tuple(expected_members))
        observation.update(audited_required_clades=len(required),public_required_keys_alone_force_binary_tree=len(required) == len(expected_members)-1,
            zero_edit_perturbation=bool(step['kind'] == 5 and last['constructions'] and last['generator_edits'] == 0))
    return dict(call=call,last=last,summary=now['summary'],effective_bounds=policy,observation=observation)


def validate_query(events,before,current,step,base,closed,s374):
    call,search=s374.one(events,'query'),s374.one(events,'search'); q=current['query_cells']; prior=before['query_cells']
    closed.query_record(current)
    assert q[1] and 0 < q[2] <= step['work'] and q[3:10] == (14966,64,64,64,100000,step['prefixes'],64)
    if prior[1]: assert q[2] <= prior[2]
    assert q[10] == prior[10]+1 and q[11] == prior[11]+call['finished'] and q[12] == prior[12]+(not call['finished'])
    assert q[13] == prior[13]+call['adopted'] and q[14] == prior[14]+call['work']
    assert q[15:22] == (q[10],before['value_header'][1],current['value_header'][1],1,before['header'][10],current['header'][10],call['work'])
    assert q[22:26] == before['header'][7:9]+current['header'][7:9]
    assert q[29] == call['outcome'] and q[30] == search['stop'] and q[33] == search['completed'] and q[34] == search['optimal']
    assert q[35] == call['adopted'] == call['published'] and q[36] == call['cancelled'] and q[32] == search['selected_derivation_available']
    if q[32]: assert q[28] == search['selected_derivation']
    if q[31]: assert q[26] == search['upper_bound']
    assert s374.summary(events,'returned') == s374.summary(events,'inspect') == list(q[10:])
    before_roles={r['role']:r for r in events if r['phase'] == 'budget_before_query'}
    after_roles={r['role']:r for r in events if r['phase'] == 'budget_after_query'}
    compact=s374.one(events,'compact'); base.validate_compact(compact,call,after_roles,14966)
    assert all(compact[k] in (0,1) for k in s374.REUSE_FLAGS)
    assert all(isinstance(compact[k],int) and 0 <= compact[k] <= MASK for k in s374.REUSE)
    secondary=s374.one(events,'secondary'); assert secondary['current'] == 0
    assert sum(after_roles[k]['copy_bytes']-before_roles[k]['copy_bytes'] for k in s374.ROLES)+secondary['copy_bytes'] == call['copy_bytes']
    return dict(call=call,search=search,compact=compact,pruning=s374.one(events,'pruning'),last_bound=s374.one(events,'last_bound'))


def diversity(observations):
    per_part,per_basis,genuine,known={},{},{},{}
    for row in observations:
        part=str(row['initial_part']); basis_key=tuple(row['basis_canonical_key']); known.setdefault(part,[])
        if basis_key not in known[part]: known[part].append(basis_key)
        if not row['complete_exported_key']: continue
        key=tuple(row['canonical_key'])
        per_part.setdefault(part,[])
        if key not in per_part[part]: per_part[part].append(key)
        if key not in known[part]: genuine.setdefault(part,[]).append(key)
        if key not in known[part]: known[part].append(key)
        basis=part+':'+row['basis_whole_sha256']+':'+digest(row['protection'])
        per_basis.setdefault(basis,[])
        if key not in per_basis[basis]: per_basis[basis].append(key)
    return dict(actual_distinct_generated_topologies=sum(map(len,per_part.values())),
        genuine_distinct_generated_topologies=sum(map(len,genuine.values())),genuine_unique_per_part={k:len(v) for k,v in genuine.items()},
        unique_per_part={k:len(v) for k,v in per_part.items()},unique_per_exact_basis_context={k:len(v) for k,v in per_basis.items()},
        complete_exported_constructions=sum(bool(r['complete_exported_key']) for r in observations),
        native_basis_duplicate_starts=sum(r['basis_duplicate'] for r in observations),
        native_constructions=sum(r['constructions'] for r in observations),
        generated_seeds_observed_represented=sum(r['generated_seed_represented'] is True for r in observations),
        unexported_completed_constructions=sum(bool(r['constructions'] and not r['complete_exported_key']) for r in observations),
        target=8,target_met=sum(map(len,genuine.values())) >= 8,target_is_not_a_completion_gate=True)


def pilot_comparison(observations):
    pilots=[r for r in observations if r.get('pilot')]
    if len(pilots) < 2: return None
    a,b=pilots[:2]
    same_whole=Path(a['basis_payload']['path']).read_bytes() == Path(b['basis_payload']['path']).read_bytes()
    same=(a['members'] == b['members'] and same_whole and
          a['protection'] == b['protection'] and a['effective_bounds'] == b['effective_bounds'])
    return dict(kind='matched_current_context_W_limits_NNI_perturbed16_vs_independent' if same else 'sequential_changed_basis_or_effective_bounds',
        matched=bool(same),first_adopted=a['adopted'],same_members=a['members'] == b['members'],
        same_whole=same_whole,same_protection=a['protection'] == b['protection'],
        same_effective_bounds=a['effective_bounds'] == b['effective_bounds'],old_acquisition_SPR_comparison=False)
