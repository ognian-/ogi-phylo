"""ORIGINAL public307-word observer. Root alone imports/executes.

Closed C345 exact structural decoders and four-state qualifiers are reused;
this file constructs no topology/start and computes no phylogenetic objective.
"""
from pathlib import Path
MASK=(1<<64)-1
W0,P0=1063501578648,676194071265
LIMIT=1950000000000
OLD_CAP,MAX_CAP=12672320,50689280
AGG=('attempts','finished','failures','discards','adoptions','work','candidates_scored','seed_evaluations',
     'starts_started','starts_completed','accepted_nni','accepted_spr','retained')
LAST=('ordinal','input_revision','result_revision','part','before_work','after_work','work','before_total','before_ua',
      'after_total','after_ua','starts','starts_started','starts_completed','candidates_scored','seed_evaluations',
      'accepted_nni','accepted_spr','retained','new_contexts','retired_ports','retired_contexts','max_neighborhoods',
      'max_spr_escapes','retain_limit','published','adopted','cancelled','discarded','error_code')
TERMINAL=('declaration','seed_identity','generator_seed','generator_depth','generator_next_rng','generator_draws',
          'generator_edits','members','key_words','total','ua','seed_kind','stop')
PHASES=('preparation_work','search_work','staging_work','verification_work','control_work')

def rows(events,phase): return [row for row in events if row['phase']==phase]
def one(events,phase):
    found=rows(events,phase); assert len(found)==1,(phase,len(found)); return found[0]


def extract(path,old,output):
    """Minimal public framing before any new307 semantic diagnostic.

    Every actual CP can receive its independent whole qualification even if
    a later observer refuses a new history/bank interpretation.
    """
    stream=old.framed(Path(path).read_bytes(),b'L3LOCA3\0',b'L3LOCE3\0'); stream.take(8); wire=stream.record(48)
    assert wire[0]==3 and wire[1] in (2,3) and wire[2]==6 and wire[4:7]==(33039,29903,14966)
    lengths=wire[31:37]; assert all(lengths) and sum(lengths)==len(stream.data)-stream.at
    sections=[stream.take(size) for size in lengths]; stream.end()
    with Path(output).open('xb') as target: target.write(sections[0])
    return dict(header=wire[:35]+wire[37:],whole=sections[0])


def prepared(cells,continued):
    assert len(cells)==67
    a=dict(zip(AGG,cells[:13])); last=dict(zip(LAST,cells[13:43])); declared=tuple(tuple(cells[i:i+3]) for i in range(43,67,3))
    assert a['attempts']==a['finished']+a['failures']+a['discards'] and a['adoptions']<=a['finished']
    assert a['starts_completed']<=a['starts_started']<=8*a['attempts'] and a['seed_evaluations']<=a['starts_started']
    assert a['retained']<=16*a['attempts'] and last['ordinal']==a['attempts']
    if a['attempts']:
        assert 1<=last['starts']<=8 and last['starts_completed']<=last['starts_started']<=last['starts']
        assert last['before_work']+last['work']==last['after_work'] and last['work']<=a['work']
        assert 1<=last['max_neighborhoods']<=512 and last['max_spr_escapes']<=128 and 1<=last['retain_limit']<=16
        assert last['retained']<=last['retain_limit'] and last['seed_evaluations']<=last['starts_started']
    else: assert not any(cells)
    assert all(last[key] in (0,1) for key in ('published','adopted','cancelled','discarded'))
    assert not (last['published'] and (last['discarded'] or last['cancelled'])) and not (last['discarded'] and last['cancelled'])
    assert not last['adopted'] or last['published']
    for i,(kind,seed,depth) in enumerate(declared):
        assert kind in ((0,4,5,6) if continued else (0,4,5))
        if kind in (0,6): assert seed==depth==0
        if kind==4: assert depth==0
        if kind==5: assert 1<=depth<=64
        if i>=last['starts']: assert (kind,seed,depth)==(0,0,0)
    for key in AGG[6:]: assert last[key]<=a[key]
    if last['adopted']: assert last['after_total']<last['before_total'] and last['result_revision']>last['input_revision']
    elif a['attempts']: assert (last['after_total'],last['after_ua'])==(last['before_total'],last['before_ua'])
    return dict(summary=a,last=last,declared=declared,logical_fixed=cells)


def query_record(snapshot):
    """CLOSED369 scalar laws, with actual zero acquired loci in this lineage."""
    q=snapshot['query_cells']; h=snapshot['header']; revision=snapshot['value_header'][1]
    assert q[0]==1 and q[1] in (0,1) and all(q[i] in (0,1) for i in range(31,37))
    if not q[1]: assert q==(1,)+(0,)*36; return
    assert all(q[2:8]) and q[10]>0 and q[11]+q[12]==q[10] and q[13]<=q[11] and q[15]==q[10]
    assert q[18]==snapshot['epoch'][30]==0 and 0<q[16]<=q[17]<=revision
    assert q[21]>0 and q[19]+q[21]==q[20]<=h[10]
    assert q[21]<=q[14]<=q[20] and q[14]-q[21]<=q[19]
    assert q[23]<=q[22] and q[25]<=q[24] and q[27]<=q[26]
    if q[17]==revision: assert q[24:26]==h[7:9]
    if q[32]: assert q[31]
    if q[35]:
        assert q[13]>0 and q[31] and not q[36] and q[26]<q[22] and q[17]>q[16]
        assert q[24:26]==q[26:28]
    else: assert q[16]==q[17] and q[22:24]==q[24:26]


def archive(path,old,closed377,closed375,grant,output=None):
    data=Path(path).read_bytes(); stream=old.framed(data,b'L3LOCA3\0',b'L3LOCE3\0'); stream.take(8); wire=stream.record(48)
    assert wire[0]==3 and wire[1] in (2,3) and wire[2]==6 and wire[4:7]==(33039,29903,14966)
    lengths=wire[31:37]; assert all(lengths) and sum(lengths)==len(stream.data)-stream.at
    sections=[stream.take(size) for size in lengths]; stream.end(); h=wire[:35]+wire[37:]
    assert h[9]==h[11]==LIMIT and W0<=h[10]<=LIMIT and P0<=h[12]<=LIMIT
    assert tuple(h[14:22])==tuple(grant['role_caps']) and h[25]==h[19]
    assert h[13]>0 and h[13]<=600000000000 and all(h[14:27])
    assert 66077<=h[28]<=100000 and 66076<=h[29]<=200000 and 0<h[30]<=1<<30
    assert 0<h[45]<=h[44]<=1<<30
    language,raw,vh,metadata=closed377.values_payload(sections[2],old,LIMIT)
    ep=old.Words(sections[3]); epoch=ep.record(37); continued=wire[1]==3
    assert epoch[:2]==((4 if continued else 3),33039) and epoch[35]==(3 if continued else 2)
    assert epoch[2:6]==h[9:13] and epoch[6:8]==(377037001,377037001) and epoch[8:11]==(0,0,0)
    assert epoch[11]==1 and epoch[12:17]==(1,1,301,1300,2) and epoch[22]==100000 and epoch[23]==6754801
    assert epoch[25:27]==(1,1) and 0<epoch[27]<=600000000000 and epoch[28:30]==(14966,64)
    assert epoch[30:32]==(0,0) and epoch[33]==0 and epoch[34]==2 and 1<=epoch[36]<=8
    members=ep.record(epoch[32]); ep.record(epoch[33])
    keys=tuple(old.exact_members(old.slice_range(members,ep.record(2))) for _ in range(epoch[34])); roles=ep.record(epoch[34]); ep.end()
    assert roles==(0,0) and [port[0] for port in language['ports']]==[(key,'M') for key in keys]
    assert len(keys[0])==505 and len(keys[1])==292 and set(keys[1])<set(keys[0])
    assert metadata['primary']==keys[0] and set(metadata['protected'])==set(keys)
    qp=old.Words(sections[4]); query=qp.record(37); qp.end(); assert query[0]==1
    r=old.Words(sections[5]); base=r.record(84); extension=r.record(17)
    assert base[0] in (2,3,4) and (base[0]==4)==continued and base[1]==1
    assert not any(base[3:18]) and not any(base[26:84]) and not any(extension)
    one_shot_policy=base[18:26]; assert one_shot_policy[0] in (0,1)
    if not one_shot_policy[0]: assert not any(one_shot_policy)
    else:
        bound,work,classes,tile,neighborhoods,spr,trials,retain=one_shot_policy
        assert 0<work<=600000000000 and 0<classes<=epoch[28] and 1<=tile<=64
        assert 1<=neighborhoods<=64 and spr<=3 and 1<=trials<=OLD_CAP and 1<=retain<=2
    pp=prepared(r.record(67) if base[0]>=3 else (0,)*67,continued)
    assert base[2]==pp['summary']['candidates_scored']+pp['summary']['seed_evaluations']
    admission=(0,)*9; prefixes=(0,0,0,0); refs=((0,0),)*8; bank_header=(0,)*6; descriptors=((0,)*13,)*8
    if continued:
        admission=r.record(9); prefixes=r.record(4); refs=tuple(r.record(2) for _ in range(8)); bank_header=r.record(6); descriptors=tuple(r.record(13) for _ in range(8))
        present,revision,qordinal,joint,oldcap,newcap,before_w,after_w,work=admission
        assert present==1 and oldcap==joint==OLD_CAP and oldcap<newcap<=MAX_CAP and epoch[24]==newcap
        assert work==13 and before_w+13==after_w<=h[10] and 0<revision<=vh[1] and 0<qordinal<=query[10]
        if qordinal==query[15]: assert revision==query[17] and query[31]
        assert prefixes[0]==0 and prefixes[3] in (0,1) and prefixes[2]<=prefixes[1]
        for i,(attempt,index) in enumerate(refs):
            if pp['declared'][i][0]==6: assert attempt>0 and index<8
            else: assert (attempt,index)==(0,0)
    else: assert epoch[24]<=OLD_CAP
    # All five one-shot banks are empty on this prepared-only lineage.
    # Their extents are already zero in the literal LAST block above.
    attempt,input_revision,result_revision,part,count,policy=bank_header
    assert count<=8 and policy in (0,1) and attempt<=pp['summary']['attempts']
    terminals=[]
    if attempt: assert input_revision>0 and input_revision<=result_revision<=vh[1] and part<len(keys)
    else: assert not any(bank_header)
    for i,desc in enumerate(descriptors):
        if i>=count: assert not any(desc); continue
        item=dict(zip(TERMINAL,desc)); assert item['declaration']<8 and item['seed_kind'] in (0,4,5,6) and item['stop']<=10
        assert item['members']==len(keys[part]) and item['key_words']==2*(2*item['members']-1) and item['ua']<=item['total']
        logical=old.exact_members(r.record(item['members'])); words=r.record(item['key_words'])
        assert logical==keys[part]
        identity=closed375.key_identity(words,logical)  # Historical structure only: current protection binds at restart.
        if item['seed_kind'] in (0,6): assert not any(item[key] for key in ('generator_seed','generator_depth','generator_next_rng','generator_draws','generator_edits'))
        if item['seed_kind']==4: assert item['generator_depth']==item['generator_edits']==0
        if item['seed_kind']==5: assert 1<=item['generator_depth']<=64 and item['generator_edits']<=item['generator_depth']
        if item['seed_kind'] in (4,5): assert item['generator_next_rng']==(item['generator_seed']+0x9e3779b97f4a7c15*item['generator_draws'])&MASK
        terminals.append(dict(descriptor=item,members=logical,words=words,canonical_identity=identity))
    r.end(); assert len({item['descriptor']['declaration'] for item in terminals})==count
    ceiling=epoch[24] if continued else min(OLD_CAP,epoch[24])
    # Below-usage saved local policy remains a legitimate read-only archive.
    assert base[2]<=(admission[5] if continued else OLD_CAP)
    result=dict(version=3,wire_header=wire,header=h,sections=sections,whole=sections[0],identity=sections[1],language=language,raw=raw,value_header=vh,metadata=metadata,
        epoch=epoch,epoch_tail=sections[3][37*8:],initial_members=keys,durable_rows=[],selected=(),changed_members=(),query_cells=query,
        joint_trials=base[2],prepared_trial_ceiling=ceiling,admission=admission,spr_prefixes=prefixes,terminal_refs=refs,one_shot_policy=one_shot_policy,
        terminal_bank=dict(header=bank_header,attempt=attempt,part=part,count=count,spr_policy=policy,terminals=terminals),
        refinement=dict(wire_version=base[0],logical_fixed=base[1:]+extension,acquisition_trials=base[2],summary=dict(candidates_scored=0,seed_evaluations=0),prepared=pp))
    assert pp['last']['after_work']<=h[10]
    query_record(result)
    if pp['last']['result_revision']==vh[1]: assert (pp['last']['after_total'],pp['last']['after_ua'])==h[7:9]
    if output is not None:
        with Path(output).open('xb') as out: out.write(sections[0])
    return result


def preserved(before,after,old,mode,adopted=False):
    assert before['one_shot_policy']==after['one_shot_policy'],'held one-shot policy changed'
    for key in ('identity','metadata','epoch_tail','initial_members','durable_rows','selected','changed_members'):
        assert before[key]==after[key],('held identity/acquisition changed',key)
    assert before['epoch'][:2]==after['epoch'][:2] if mode!='grant' else after['epoch'][:2]==(4,33039)
    if mode=='grant':
        assert before['wire_header'][1]==2 and after['wire_header'][1]==3 and before['epoch'][24]<after['epoch'][24]
        assert before['epoch'][6:24]==after['epoch'][6:24] and before['epoch'][25:35]==after['epoch'][25:35]
        assert after['epoch'][35]==3 and before['epoch'][36]==after['epoch'][36]
    else: assert before['epoch'][6:]==after['epoch'][6:]
    assert before['header'][9]==after['header'][9] and before['header'][11]==after['header'][11]
    assert all(a<=b for a,b in zip(after['header'][13:31],before['header'][13:31]))
    old.ordered_survivors(before['language'],before['language'],after['language'],adopted)
    assert old.contexts(before['language'])<=old.contexts(after['language'])
    if not adopted: assert before['whole']==after['whole'] and before['header'][7:9]==after['header'][7:9]
    if mode in ('query','restore','grant'):
        assert before['refinement']['prepared']==after['refinement']['prepared']
        assert before['terminal_bank']==after['terminal_bank']
        assert before['spr_prefixes']==after['spr_prefixes']
        assert before['terminal_refs']==after['terminal_refs']
    if mode!='query': assert before['query_cells']==after['query_cells']
    if mode!='grant': assert before['admission']==after['admission']
    if mode in ('restore','grant') or (mode=='query' and not adopted):
        for key in ('language','raw','value_header'): assert before[key]==after[key]
    if mode=='restore': assert before['header'][10]==after['header'][10]


def validate_grant(events,before,after,request,index):
    announced=[row for row in rows(events,'continuation_request') if row['operation_index']==index]; assert len(announced)==1; announced=announced[0]
    call=[row for row in rows(events,'continuation_operation') if row['operation_index']==index]; assert len(call)==1; call=call[0]
    assert announced['expected_query']==request['expected_query']==before['query_cells'][15]
    assert before['query_cells'][31] and before['query_cells'][17]==before['value_header'][1]
    assert announced['expected_joint']==request['J']==before['joint_trials']==before['epoch'][24]
    assert announced['expected_old_ceiling']==request['old_cap']==before['epoch'][24]
    assert announced['new_joint_ceiling']==request['new_cap'] and announced['operation_work']==request['work']
    assert call['okay'] and call['attempted'] and call['published'] and not call['stale'] and not call['error']
    assert call['work']==13 and (call['before_W'],call['before_P'])==(before['header'][10],announced['before_P'])
    assert call['W']==call['before_W']+13 and call['P']==call['before_P']
    expected=(1,before['value_header'][1],request['expected_query'],request['J'],request['old_cap'],request['new_cap'],call['before_W'],call['W'],13)
    assert after['admission']==expected and after['header'][10]==call['W'] and after['joint_trials']==before['joint_trials']
    return dict(call=call,admission=expected,new_work=13,finite_target=request['new_cap'])


def validate_prepared(events,before,after,request,index,basis,closed375,prior_summary=None):
    pick=lambda phase:[row for row in rows(events,phase) if row.get('session')==index]
    prior=prior_summary or dict(before['refinement']['prepared']['summary'],spr_improving_prefixes=before['spr_prefixes'][1])
    announced=pick('prepared_request'); assert len(announced)==1; announced=announced[0]
    assert announced['target']==request['target'] and announced['session_work']==request['work']
    assert announced['spr_policy']==request['spr_policy'] and announced['publish']==(request['close']=='publish')
    for key,native in (('neighborhoods','neighborhoods'),('spr','spr'),('retain','retain'),('publish_work','publish_work')): assert announced[native]==request[key]
    assert announced['starts']==len(request['starts']) and announced['advances']==len(request['advances'])
    bindings=rows(events,'target_binding'); targets=rows(events,'target'); assert len(bindings)==len(targets)
    where=[i for i,row in enumerate(bindings) if row['operation_index']==index]; assert len(where)==1
    target=targets[where[0]]; assert tuple(target['members'])==before['initial_members'][request['target']] and target['role']==0 and target['current_part']==announced['part']
    admission=pick('prepared_admission'); assert len(admission)==1; admission=admission[0]
    used=prior['candidates_scored']+prior['seed_evaluations']
    assert admission['joint_observed_from_old_and_prepared']==used and not admission['trial_refill'] and not admission['acquisition_history_trials']
    assert admission['saved_local_trial_ceiling']==before['epoch'][24] and admission['remaining_trials']==max(0,before['epoch'][24]-used)
    operations=pick('prepared_operation'); assert operations and operations[0]['operation']=='begin' and operations[-1]['operation']==request['close']
    counters=('work',*PHASES,'copy_bytes','candidates_scored','seed_evaluations','accepted_nni','accepted_spr','spr_improving_prefixes','starts_started','starts_completed','node_class_cells','edge_class_cells','tiles')
    previous=dict.fromkeys(counters,0); start_previous=[{} for _ in request['starts']]
    for ordinal,op in enumerate(operations):
        assert op['op']==ordinal and op['spr_policy']==request['spr_policy'] and not op['cancelled'] and not op['stale'] and op['error'] in (0,4)
        assert op['W']-op['before_W']==op['work']-previous['work'] and op['P']==op['before_P']
        assert sum(op[key] for key in PHASES)<=op['work']<=request['work']
        for key in counters: assert op[key]>=previous[key]; previous[key]=op[key]
        if op['active_classes'] or op['invariant_classes']: assert op['active_classes']+op['invariant_classes']==14966
        starts=[row for row in pick('prepared_start') if row['op']==ordinal]; assert [row['index'] for row in starts]==list(range(len(request['starts'])))
        for i,start in enumerate(starts):
            for key in ('candidates_scored','seed_evaluations','nni_attempted','nni_completed','spr_attempted','spr_completed','spr_improving_prefixes','accepted_nni','accepted_spr','generator_draws','generator_edits'):
                assert start[key]>=start_previous[i].get(key,0)
                start_previous[i][key]=start[key]
    closing=operations[-1]; live=[row for row in pick('prepared_start') if row['op']==closing['op']]
    aggregate=[row for row in pick('prepared_summary') if row['origin']=='closed-inspect']; last=[row for row in pick('prepared_last') if row['origin']=='closed-inspect']
    assert len(aggregate)==len(last)==1; aggregate,last=aggregate[0],last[0]
    assert last['declared']==request['starts']+[[0,0,0,0,0]]*(8-len(request['starts']))
    assert last['input_revision']==basis['revision']==announced['basis_revision'] and (last['before_total'],last['before_ua'])==(basis['TOTAL'],basis['UA'])
    assert last['part']==request['target']  # Original epoch key, not an assumed current coordinate.
    assert last['work']==closing['work'] and last['after_work']==closing['W']==last['before_work']+last['work'] and last['before_work']==operations[0]['before_W']
    assert bool(last['published'])==(request['close']=='publish') and bool(last['discarded'])==(request['close']=='discard')
    assert last['spr_policy']==request['spr_policy'] and last['spr_improving_prefixes']==closing['spr_improving_prefixes']
    delta=dict(attempts=1,finished=last['published'],failures=0,discards=last['discarded'],adoptions=last['adopted'],work=last['work'])
    delta.update({key:last[key] for key in AGG[6:]}); delta['spr_improving_prefixes']=last['spr_improving_prefixes']
    summary={key:aggregate[key] for key in (*AGG,'spr_improving_prefixes')}
    for key in summary: assert summary[key]==prior.get(key,0)+delta[key],('prepared history charged more than once',key)
    for key in ('candidates_scored','seed_evaluations','accepted_nni','accepted_spr','spr_improving_prefixes'):
        assert sum(start[key] for start in live)==closing[key]==last[key]
    restarts=[]
    for i,start in enumerate(live):
        kind,seed,depth,attempt,bank_index=request['starts'][i]
        assert start['declared_kind']==kind and (start['terminal_attempt'],start['terminal_index'])==(attempt,bank_index)
        assert start['nni_completed']<=start['nni_attempted'] and start['spr_completed']<=start['spr_attempted']
        assert start['accepted_nni']<=start['nni_completed'] and start['accepted_spr']<=start['spr_completed']+start['spr_improving_prefixes']
        assert start['seed_evaluations']<=1 and start['selected_endpoints']<=2
        if request['spr_policy']==0: assert not start['spr_improving_prefixes']
        if kind==6:
            bank=before['terminal_bank']; assert attempt==bank['attempt'] and bank_index<bank['count'] and bank['part']==request['target']
            assert not any(start[key] for key in ('generator_seed','generator_depth','generator_next_rng','generator_draws','generator_edits','constructions'))
            if start['seed_evaluations']:
                assert start['seed_ready'] and start['seed_kind']==6 and start['seed_evaluations']==1
                terminal=bank['terminals'][bank_index]
                assert tuple(terminal['members'])==before['initial_members'][request['target']]==tuple(target['members'])
                required=[key for key in before['metadata']['protected'] if set(key)<=set(bank['terminals'][bank_index]['members'])]
                closed375.key_identity(bank['terminals'][bank_index]['words'],bank['terminals'][bank_index]['members'],required)
                restarts.append(dict(index=i,attempt=attempt,terminal_index=bank_index,source_structural_identity=terminal['canonical_identity'],source_descriptor=terminal['descriptor'],fresh_seed_TOTAL=start['seed_total'],fresh_seed_UA=start['seed_ua'],seed_trials=1,generator_replay=False))
        elif start['seed_ready']:
            assert (start['seed_kind'],start['generator_seed'],start['generator_depth'])==(kind,seed,depth)
    visited=pick('prepared_advance_request'); skipped=pick('prepared_advance_skipped'); seen=[]; terminal=[]
    for row in visited:
        declared=request['advances'][row['row']]; assert all(row[key]==declared[key] for key in ('start','neighborhoods','work')); seen.append(row['row'])
        actual=[r for r in pick('prepared_start') if r['op']==row['op'] and r['index']==row['start']]; assert len(actual)==1
        if actual[0]['stop'] in (6,7,8): terminal.append((row,actual[0]))
    for row in skipped: assert row['completed'] or row['starts_completed']>row['start']; seen.append(row['row'])
    assert len(seen)==len(set(seen)) and sorted(seen)==list(range(len(seen)))
    stops=pick('prepared_schedule_stop'); assert len(stops)==len(terminal)<=1
    if stops:
        event=stops[0]; advance,witness=terminal[0]; assert advance==visited[-1]
        for key in ('session','op','row','start'): assert event[key]==advance[key]
        assert event['stop']==witness['stop'] and event['next_unexecuted_row']==len(seen) and event['unexecuted_tail']==len(request['advances'])-len(seen)
    bound=pick('prepared_schedule_bound'); assert len(bound)==1; bound=bound[0]
    assert bound['visited_rows']==len(seen) and bound['unexecuted_tail']==len(request['advances'])-len(seen) and not bound['plateau_inferred_from_bound']
    if len(seen)<len(request['advances']): assert terminal
    closed=pick('prepared_closed'); assert len(closed)==1 and not any(closed[0][key] for key in ('open','live_work','live_starts','live_node_class_cells','live_edge_class_cells'))
    following=[row for row in rows(events,'state') if row['label']=='after_prepared_session' and events.index(row)>events.index(closing)]; assert following; following=following[0]
    assert (following['W'],following['P'])==(closing['W'],closing['P'])
    if request['close']=='discard':
        for key in ('revision','TOTAL','UA','values','retired_ports','retired_contexts','loci','RNG'): assert following[key]==basis[key]
        bank_rows=[row for row in pick('terminal_bank') if row['origin']=='closed-inspect']; assert len(bank_rows)==1; bank=bank_rows[0]
        assert (bank['terminal_attempt'],bank['terminal_part'],bank['terminal_count'])==(before['terminal_bank']['attempt'],before['terminal_bank']['part'],before['terminal_bank']['count'])
    captured=False
    if after is not None:
        assert after['refinement']['prepared']['summary']=={key:summary[key] for key in AGG}
        assert all(after['refinement']['prepared']['last'][key]==last[key] for key in LAST)
        assert after['refinement']['prepared']['declared']==tuple(tuple(row[:3]) for row in last['declared'])
        assert after['terminal_refs']==tuple(tuple(row[3:]) for row in last['declared'])
        assert after['spr_prefixes'][1:]==(summary['spr_improving_prefixes'],last['spr_improving_prefixes'],last['spr_policy'])
        assert after['value_header'][1]==last['result_revision'] and after['header'][7:9]==(last['after_total'],last['after_ua'])
        captured=bool(last['published'] and after['terminal_bank']['attempt']==last['ordinal'] and after['terminal_bank']['count']>0)
    return dict(summary=summary,last=last,starts=live,operations=operations,after_state=following,adopted=bool(last['adopted']),new_bank_captured=captured,restarts=restarts,
        improving_cut_prefixes=last['spr_improving_prefixes'],full_SPR_neighborhoods=sum(row['spr_completed'] for row in live),finite_bound=bound,live_exact_key_claim=False)
