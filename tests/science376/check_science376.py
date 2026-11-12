"""ORIGINAL public-data definitions; Root alone imports/executes this file.

Closed Science375 validates the unchanged one-shot prefix and exact old LAST
banks. This reader adds only the documented 67-cell completed prepared history.
No topology constructor, move selector, objective scorer or numerical cache.
"""
import struct
from pathlib import Path

W_LIMIT,P_LIMIT,W0,P0=560000000000,600000000000,334510732842,488351837113
ACQUIRED,TRIALS,RNG=1802004,12672320,5232703935550177304
MASK=(1<<64)-1
AGG=('attempts','finished','failures','discards','adoptions','work','candidates_scored','seed_evaluations',
     'starts_started','starts_completed','accepted_nni','accepted_spr','retained')
LAST=('ordinal','input_revision','result_revision','part','before_work','after_work','work',
      'before_total','before_ua','after_total','after_ua','starts','starts_started','starts_completed',
      'candidates_scored','seed_evaluations','accepted_nni','accepted_spr','retained','new_contexts',
      'retired_ports','retired_contexts','max_neighborhoods','max_spr_escapes','retain_limit',
      'published','adopted','cancelled','discarded','error_code')
PHASES=('preparation_work','search_work','staging_work','verification_work','control_work')
ACTUAL_COUNTERS=('work',*PHASES,'copy_bytes','starts_started','starts_completed','candidates_scored',
                 'seed_evaluations','accepted_nni','accepted_spr','node_class_cells','edge_class_cells','tiles')
START_COUNTERS=('candidates_scored','seed_evaluations','accepted_nni','accepted_spr','nni_attempted',
                'nni_completed','spr_attempted','spr_completed','generator_draws','generator_edits',
                'constructions','duplicate_starts')
STATE_INVENTORY=('revision','TOTAL','UA','values','retired_ports','retired_contexts',
                 'loci','RNG','moves','starts','adoptions','ready','retained')
NUMERICAL=('seed_total','seed_ua','endpoint_total','endpoint_ua','nni_attempted','nni_completed',
           'spr_attempted','spr_completed','candidates_scored','accepted_nni','accepted_spr','stop',
           'outcome','error_code','seed_kind','finished','nni_plateau','spr_plateau','seed_ready','prefix_ready',
           'prefix_completed','member_count','seed_key_words','endpoint_key_words','generator_seed',
           'generator_next_rng','generator_depth','generator_draws','generator_edits','constructions',
           'duplicate_starts','seed_evaluations','required_groups','structural_retention')


def prepared(cells,snapshot):
    if not cells: return dict(logical_fixed=(0,)*67,summary=dict.fromkeys(AGG,0),last=dict.fromkeys(LAST,0),declared=((0,0,0),)*8)
    assert len(cells)==67
    a=dict(zip(AGG,cells[:13])); r=dict(zip(LAST,cells[13:43])); declarations=tuple(tuple(cells[i:i+3]) for i in range(43,67,3))
    assert a['attempts']==a['finished']+a['failures']+a['discards'] and a['adoptions']<=a['finished']
    assert a['work']>=96*a['attempts'] and a['starts_completed']<=a['starts_started']<=8*a['attempts']
    assert a['seed_evaluations']<=a['starts_started'] and a['retained']<=16*a['attempts']
    assert r['ordinal']==a['attempts'] and r['before_work']+r['work']==r['after_work']<=snapshot['header'][10]
    assert 96<=r['work']<=a['work'] and a['work']-r['work']<=r['before_work']
    assert 1<=r['starts']<=8 and r['starts_completed']<=r['starts_started']<=r['starts']
    assert r['seed_evaluations']<=r['starts_started'] and r['retained']<=r['retain_limit']<=16
    assert 1<=r['max_neighborhoods']<=512 and r['max_spr_escapes']<=128
    assert all(r[k] in (0,1) for k in ('published','adopted','cancelled','discarded')) and r['error_code']<=6
    assert not (r['published'] and (r['cancelled'] or r['discarded'])) and not (r['cancelled'] and r['discarded'])
    assert not r['adopted'] or r['published']
    assert r['part']<79 or (r['part']==MASK and not r['starts_started'])
    for i,(kind,seed,depth) in enumerate(declarations):
        assert kind in (0,4,5)
        if kind==0: assert seed==depth==0
        if kind==4: assert depth==0
        if kind==5: assert 1<=depth<=64
        if i>=r['starts']: assert (kind,seed,depth)==(0,0,0)
    if r['adopted']:
        assert r['after_total']<r['before_total'] and r['result_revision']>r['input_revision']
    else: assert (r['after_total'],r['after_ua'])==(r['before_total'],r['before_ua'])
    assert r['before_ua']<=r['before_total'] and r['after_ua']<=r['after_total']
    if r['result_revision']==snapshot['value_header'][1]: assert (r['after_total'],r['after_ua'])==snapshot['header'][7:9]
    for key in ('candidates_scored','seed_evaluations','starts_started','starts_completed','accepted_nni','accepted_spr','retained'):
        assert r[key]<=a[key]
    assert a['finished']>=r['published'] and a['discards']>=r['discarded'] and a['adoptions']>=r['adopted']
    failed=1-r['published']-r['discarded']; assert failed in (0,1) and a['failures']>=failed
    assert a['attempts']-1==(a['finished']-r['published'])+(a['failures']-failed)+(a['discards']-r['discarded'])
    assert a['work']-r['work']>=96*(a['attempts']-1)
    assert a['starts_completed']-r['starts_completed']<=a['starts_started']-r['starts_started']<=8*(a['attempts']-1)
    assert a['retained']-r['retained']<=16*(a['attempts']-1)
    return dict(logical_fixed=tuple(cells),summary=a,last=r,declared=declarations)


def refinement(data,snapshot,old,prior373,closed375):
    stream=old.Words(data); h=stream.record(84); version=h[0]; assert version in (1,2,3)
    extension=stream.record(17) if version>=2 else (h[26],)+(0,)*16
    p=prepared(stream.record(67) if version==3 else (),snapshot)
    banks=data[stream.at:]
    # Compatibility view for the CLOSED v1/v2 validator: remove only the new
    # fixed block and project the now-inclusive acquisition-trial scalar back
    # to the separately checked immutable acquisition component. No bytes are
    # written, no topology is changed and no scientific receipt is fabricated.
    old_h=(2 if version>=2 else 1,h[1],ACQUIRED,*h[3:])
    view=struct.pack('<'+'Q'*len(old_h),*old_h)
    if version>=2: view+=struct.pack('<17Q',*extension)
    history=closed375.refinement(view+banks,snapshot,old,prior373)
    assert h[2]==ACQUIRED+p['summary']['candidates_scored']+p['summary']['seed_evaluations']
    assert h[2]+history['summary']['candidates_scored']+history['summary']['seed_evaluations']<=TRIALS
    history.update(wire_version=version,logical_fixed=h[1:]+extension,acquisition_trials=h[2],prepared=p)
    return history


def archive(path,old,legacy,prior373,grant,closed375,output=None):
    data=Path(path).read_bytes(); stream=old.framed(data,b'L3LOCA3\0',b'L3LOCE3\0'); stream.take(8); wire=stream.record(48)
    assert wire[:3]==(3,1,6) and wire[4:7]==(33039,29903,14966)
    lengths=wire[31:37]; assert all(lengths) and sum(lengths)==len(stream.data)-stream.at
    sections=[stream.take(n) for n in lengths]; stream.end(); h=wire[:35]+wire[37:]
    assert h[9]==W_LIMIT and h[11]==P_LIMIT and W0<=h[10]<=W_LIMIT and P0<=h[12]<=P_LIMIT
    assert h[3] in (0,1,2) and tuple(h[14:22])==tuple(grant['role_caps']) and h[25]==h[19]
    assert all(h[13:27]) and 0<h[13]<=P_LIMIT and h[27] in (0,1)
    assert 0<h[28]<=100000 and 0<h[29]<=200000 and 0<h[30]<=1<<30 and 0<h[45]<=h[44]<=1<<30
    language,raw,vh,metadata=legacy.values_payload(sections[2],old,W_LIMIT)
    ep=old.Words(sections[3]); eh=ep.record(37)
    assert eh[:2]==(2,33039) and eh[2:6]==h[9:13] and eh[6:8]==(19,RNG)
    assert eh[11:24]==(16,1,1,101,300,2,10,3,16,128,16,100000,358801) and 0<eh[24]<=TRIALS
    assert 1<=eh[25]<=64 and eh[26:30]==(1,60000000000,1000000,64) and eh[35:37]==(1,8)
    assert eh[30]==1 and eh[31]<=4800
    durable=[ep.record(11) for _ in range(eh[30])]; history=ep.record(eh[31]); members=ep.record(eh[32]); changed=ep.record(eh[33])
    keys=[old.exact_members(old.slice_range(members,ep.record(2))) for _ in range(eh[34])]; roles=ep.record(eh[34]); ep.end()
    assert len(keys)==79 and not any(roles) and [p[0] for p in language['ports']]==[(k,'M') for k in keys]
    assert eh[8:11]==(sum(r[6] for r in durable),sum(r[7] for r in durable),sum(r[9] for r in durable))
    assert durable[0][4]==eh[6] and durable[-1][5]==RNG and all(r[9] in (0,1) and r[10] in (0,1) for r in durable)
    qp=old.Words(sections[4]); query=qp.record(37); qp.end(); assert query[0]==1
    result=dict(version=3,wire_header=wire,header=h,sections=sections,language=language,raw=raw,value_header=vh,metadata=metadata,
                whole=sections[0],identity=sections[1],epoch=eh,epoch_tail=sections[3][37*8:],durable_rows=durable,
                initial_members=tuple(keys),query_cells=query,selected=tuple(old.exact_members(old.slice_range(history,r[:2])) for r in durable),
                changed_members=tuple(tuple(keys[i] for i in old.slice_range(changed,r[2:4])) for r in durable))
    result['refinement']=refinement(sections[5],result,old,prior373,closed375)
    r=result['refinement']; result['prepared_trial_ceiling']=min(TRIALS,eh[24])
    result['joint_trials']=r['acquisition_trials']+r['summary']['candidates_scored']+r['summary']['seed_evaluations']
    assert result['joint_trials']<=result['prepared_trial_ceiling']
    if output is not None:
        with Path(output).open('xb') as target: target.write(sections[0])
    return result


def same_old(a,b):
    for key in ('members','seed_word','endpoint_word','seed_key','endpoint_key'):
        assert a['refinement'][key]==b['refinement'][key],('old LAST changed',key)
    x,y=a['refinement']['logical_fixed'],b['refinement']['logical_fixed']
    assert x[:1]+x[2:]==y[:1]+y[2:],'old prefix changed beyond inclusive acquisition trials'


def preserved(initial,previous,current,old,s,mode,adopted=False):
    for key in ('identity','metadata','durable_rows','selected','changed_members','epoch_tail','initial_members'):
        assert current[key]==previous[key],('acquisition/observation change',key)
    assert current['epoch'][:2]==previous['epoch'][:2] and current['epoch'][6:]==previous['epoch'][6:]
    s.minima(previous,current); same_old(previous,current)
    old.ordered_survivors(initial['language'],previous['language'],current['language'],adopted)
    assert old.contexts(previous['language'])<=old.contexts(current['language'])
    if mode!='prepared': assert current['refinement']['prepared']==previous['refinement']['prepared']
    if mode!='query': assert current['query_cells']==previous['query_cells']
    if not adopted: assert current['whole']==previous['whole'] and current['header'][7:9]==previous['header'][7:9]
    if mode=='restore' or (mode=='query' and not adopted):
        for key in ('language','raw','value_header'): assert current[key]==previous[key]
    if mode=='restore': assert current['header'][10]==previous['header'][10]


def rows(events,phase,session=None,op=None,origin=None):
    return [r for r in events if r['phase']==phase and (session is None or r.get('session')==session)
            and (op is None or r.get('op')==op) and (origin is None or r.get('origin')==origin)]


def single(events,phase,session=None,op=None,origin=None):
    found=rows(events,phase,session,op,origin); assert len(found)==1,(phase,session,op,origin,len(found)); return found[0]


def validate_prepared(events,before,current,step,s):
    prior=before['refinement']['prepared']['summary']; running=dict(prior); sessions=[]
    requests=rows(events,'prepared_request'); assert len(requests)==len(step['sessions'])
    targets=rows(events,'target'); assert len(targets)==len(requests)
    baseline=s.one([r for r in rows(events,'state') if r['label']=='prepared'],'state')
    after_states=[r for r in rows(events,'state') if r['label']=='after_prepared_session']
    assert len(after_states)==len(requests)
    boundary=s.one([r for r in rows(events,'state') if r['label']=='boundary-001'],'state')
    for i,request in enumerate(step['sessions']):
        advertised=requests[i]
        admission=single(events,'prepared_admission',i)
        used=ACQUIRED+before['refinement']['summary']['candidates_scored']+before['refinement']['summary']['seed_evaluations']+running['candidates_scored']+running['seed_evaluations']
        assert admission['saved_local_trial_ceiling']==before['epoch'][24]
        assert admission['effective_trial_ceiling']==before['prepared_trial_ceiling']
        assert admission['joint_actual_trials']==used and admission['remaining_trials']==before['prepared_trial_ceiling']-used>0
        for native,key in (('session_work','work'),('neighborhoods','neighborhoods'),('spr','spr'),('retain','retain'),('starts','starts'),('publish_work','publish_work')):
            expected=len(request[key]) if key=='starts' else request[key]; assert advertised[native]==expected
        assert advertised['publish']==(request['close']=='publish') and advertised['part']==request['part']
        assert advertised['advances']==len(request['advances'])
        assert targets[i]['members']==request['members'] and targets[i]['current_part']==request['part'] and targets[i]['role']==0
        operations=rows(events,'prepared_operation',i); assert operations and operations[0]['operation']=='begin'
        assert operations[-1]['operation']==request['close']
        advance_rows=rows(events,'prepared_advance_request',i); skipped=rows(events,'prepared_advance_skipped',i)
        assert len(advance_rows)==sum(op['operation']=='advance' for op in operations)
        seen=[]
        for row in advance_rows:
            assert 0<=row['row']<len(request['advances']); declared=request['advances'][row['row']]
            assert all(row[key]==declared[key] for key in ('start','neighborhoods','work')); seen.append(row['row'])
        for row in skipped:
            assert 0<=row['row']<len(request['advances']) and row['start']==request['advances'][row['row']]['start']
            assert row['completed'] or row['starts_completed']>row['start']; seen.append(row['row'])
        assert len(seen)==len(set(seen)) and sorted(seen)==list(range(len(seen)))
        resource_witnesses=[]
        for row in advance_rows:
            records=[r for r in rows(events,'prepared_start',i,row['op']) if r['index']==row['start']]
            assert len(records)==1; record=records[0]
            if record['stop'] in (6,7,8): resource_witnesses.append((row,record))
        schedule_stops=rows(events,'prepared_schedule_stop',i)
        assert len(schedule_stops)==len(resource_witnesses)<=1,'schedule must stop at the first actual terminal resource record'
        if schedule_stops:
            stopped=schedule_stops[0]; advanced,witness=resource_witnesses[0]
            assert advanced==advance_rows[-1]
            for key in ('session','op','row','start'): assert stopped[key]==advanced[key]
            assert stopped['stop']==witness['stop'] in (6,7,8)
            advance_op=single(events,'prepared_operation',i,advanced['op'])
            assert stopped['error']==advance_op['error']
            assert stopped['next_unexecuted_row']==advanced['row']+1==len(seen)
            assert stopped['unexecuted_tail']==len(request['advances'])-len(seen)
        if len(seen)<len(request['advances']):
            assert schedule_stops,'unexecuted schedule tail requires an actual public per-start trial/work/key terminal witness; an error code alone is insufficient'
        previous_work=0; prior_counters=dict.fromkeys(ACTUAL_COUNTERS,0)
        prior_starts=[dict.fromkeys(START_COUNTERS,0) for _ in request['starts']]
        for ordinal,op in enumerate(operations):
            assert op['op']==ordinal and op['work']>=previous_work
            assert op['W']-op['before_W']==op['work']-previous_work and op['P']==op['before_P']
            assert sum(op[k] for k in PHASES)<=op['work']<=request['work']
            assert op['starts']==len(request['starts']) and op['retained']<=request['retain'] and not op['cancelled'] and not op['stale']
            for key in ACTUAL_COUNTERS:
                assert op[key]>=prior_counters[key],('session actual counter decreased',i,ordinal,key)
                prior_counters[key]=op[key]
            op_starts=rows(events,'prepared_start',i,op['op'])
            assert [r['index'] for r in op_starts]==list(range(len(request['starts'])))
            for j,record in enumerate(op_starts):
                for key in START_COUNTERS:
                    assert record[key]>=prior_starts[j][key],('per-start actual counter decreased',i,j,ordinal,key)
                    prior_starts[j][key]=record[key]
            assert op['error'] in (0,4); previous_work=op['work']
        closing=operations[-1]; assert not closing['open']
        aggregate=single(events,'prepared_summary',i,origin='closed-inspect'); last=single(events,'prepared_last',i,origin='closed-inspect')
        returned_a=single(events,'prepared_summary',i,closing['op'],'returned'); returned_r=single(events,'prepared_last',i,closing['op'],'returned')
        for key in AGG: assert aggregate[key]==returned_a[key]
        for key in LAST: assert last[key]==returned_r[key]
        assert last['declared']==returned_r['declared']
        assert last['part']==request['initial_part'] and last['starts']==len(request['starts'])
        assert last['input_revision']==advertised['basis_revision']==before['value_header'][1]
        assert (last['before_total'],last['before_ua'])==before['header'][7:9]
        if request['close']=='discard':
            assert last['result_revision']==last['input_revision'] and not any(last[key] for key in ('adopted','new_contexts','retired_ports','retired_contexts'))
        assert last['work']==closing['work'] and last['after_work']-last['before_work']==last['work']
        assert last['before_work']==operations[0]['before_W'] and last['after_work']==closing['W']
        assert last['declared']==request['starts']+[[0,0,0]]*(8-len(request['starts']))
        assert last['max_neighborhoods']<=request['neighborhoods'] and last['max_spr_escapes']<=request['spr'] and last['retain_limit']<=request['retain']
        assert bool(last['published'])==(request['close']=='publish') and bool(last['discarded'])==(request['close']=='discard')
        delta=dict(attempts=1,finished=last['published'],failures=0,discards=last['discarded'],adoptions=last['adopted'],work=last['work'])
        for key in AGG[6:]: delta[key]=last[key]
        for key in AGG: assert aggregate[key]==running[key]+delta[key],('prepared history not once-only',key)
        running={key:aggregate[key] for key in AGG}
        closed=single(events,'prepared_closed',i); assert not any(closed[k] for k in ('open','live_work','live_starts','live_node_class_cells','live_edge_class_cells'))
        assert closed['usable'] and closed['close_error'] in (0,4)
        live=rows(events,'prepared_start',i,closing['op']); assert len(live)==len(request['starts'])
        for key in ('candidates_scored','seed_evaluations','accepted_nni','accepted_spr'):
            assert sum(record[key] for record in live)==closing[key]==last[key],('per-start/session closing counter mismatch',i,key)
        for j,record in enumerate(live):
            assert record['index']==j
            kind,seed,depth=request['starts'][j]
            if record['seed_ready'] or record['constructions']:
                assert record['seed_kind']==kind and record['generator_seed']==seed and record['generator_depth']==depth
            if kind in (4,5) and record['constructions']:
                assert record['generator_next_rng']==(seed+0x9e3779b97f4a7c15*record['generator_draws'])&MASK
            assert record['nni_completed']<=record['nni_attempted'] and record['spr_completed']<=record['spr_attempted']
            assert record['accepted_nni']+record['accepted_spr']<=record['nni_completed']+record['spr_completed']
            assert record['seed_evaluations']<=1
            if kind==4: assert not record['generator_edits']
            if kind==5: assert record['generator_edits']<=depth
        after=after_states[i]
        assert after['W']==closing['W']==last['after_work'] and after['P']==closing['P']
        assert events.index(closing)<events.index(after)
        if i+1<len(requests): assert events.index(after)<events.index(requests[i+1])
        if request['close']=='discard':
            for key in STATE_INVENTORY: assert after[key]==baseline[key],('discard changed current carrier/language/acquisition inventory',i,key)
        else:
            for key in STATE_INVENTORY: assert after[key]==boundary[key],('published state differs from checkpoint boundary',i,key)
            assert after['revision']==current['value_header'][1]
            assert (after['TOTAL'],after['UA'])==current['header'][7:9]
            assert (after['values'],after['retired_ports'],after['retired_contexts'])==(current['header'][35],current['header'][40],current['header'][41])
        sessions.append(dict(request=request,last={key:last[key] for key in LAST},operations=operations,starts=live,
                             executed_advance_rows=advance_rows,skipped_advance_rows=skipped,
                             terminal_resource_schedule_stops=schedule_stops,
                             unexecuted_declared_advance_rows=len(request['advances'])-len(seen)))
    now=current['refinement']['prepared']; assert now['summary']==running and current['refinement']['wire_version']==3
    for key in LAST: assert now['last'][key]==sessions[-1]['last'][key]
    assert now['declared']==tuple(map(tuple,step['sessions'][-1]['starts']+[[0,0,0]]*(8-len(step['sessions'][-1]['starts']))))
    assert now['summary']['work']-prior['work']==current['header'][10]-before['header'][10]
    assert current['refinement']['acquisition_trials']-before['refinement']['acquisition_trials']==sum(
        now['summary'][key]-prior[key] for key in ('candidates_scored','seed_evaluations'))
    probes=rows(events,'open_fences')
    assert [f['session'] for f in probes]==[i for i,request in enumerate(step['sessions']) if request['fences']]
    for f in probes:
        assert f['scope']=='open_owner_refusal_observation_with_WORK1' and not f['fence_order_proven']
        assert all(f[key] for key in ('query_error','refine_error','acquire_error','checkpoint_error'))
        assert not any(f[key] for key in ('checkpoint_okay','query_work','refine_work','acquire_work','checkpoint_work','checkpoint_file'))
        assert f['before_W']==f['after_W'] and f['before_P']==f['after_P']
    return dict(sessions=sessions,adopted=bool(sessions[-1]['last']['adopted']),pilot=pilot_comparison(sessions) if step.get('pilot') else None,
                live_exact_keys_publicly_observable=False,exact_live_key_diversity_credit=0,open_owner_fence_order_proven=False)


def pilot_comparison(sessions):
    assert 3<=len(sessions)<=5
    warm=sessions[-1]; cold=sessions[:-1]; assert len(warm['request']['starts'])==len(cold)
    comparisons=[]
    for i,item in enumerate(cold):
        assert item['request']['close']=='discard' and item['request']['starts']==[warm['request']['starts'][i]]
        assert item['request']['members']==warm['request']['members']
        a,b=item['starts'][0],warm['starts'][i]
        same_policy=all(item['last'][key]==warm['last'][key] for key in ('max_neighborhoods','max_spr_escapes','retain_limit'))
        usable=all(r['finished'] and r['seed_evaluations']==1 and r['seed_ready'] and r['prefix_ready'] and r['stop'] in (1,2,3,4,5) and not r['duplicate_starts'] for r in (a,b))
        differences={key:[a[key],b[key]] for key in NUMERICAL if a[key]!=b[key]}
        if same_policy and usable: assert not differences,('cold/warm complete public numerical mismatch',i,differences)
        comparisons.append(dict(start=i,complete_resource_free_comparable=bool(same_policy and usable),same_effective_bounds=same_policy,
                                public_numerical_equal=not differences,differences=differences,
                                cold_stop=a['stop'],warm_stop=b['stop'],exact_key_equality_available=False))
    cold_cost={key:sum(x['operations'][-1][key] for x in cold) for key in ('work',*PHASES,'copy_bytes','candidates_scored','seed_evaluations','node_class_cells','edge_class_cells')}
    warm_cost={key:warm['operations'][-1][key] for key in cold_cost}
    return dict(kind='same_owner_cold_discard_vs_warm_declared_starts',same_carrier_members_protection=True,
                comparisons=comparisons,cold_session_totals=cold_cost,warm_session_totals=warm_cost,
                numerical_scope='all14966_weighted_patterns; public counters and scores only',
                staging_and_verification_only_in_warm_publication=True,preparation_once_warm=True,
                old_acquisition_SPR_policy_comparison=False,exact_live_key_diversity_credit=0,timing_win_claim=False)


def validate_failed_begin(events,parent,prepared_boundary,failed,request,g,s,process_complete=False):
    """The actually observed first Science376 failure, never a success path.

    This narrow recovery classifier validates saved public values and actual
    prefixes. It neither repairs a producer nor authorizes another attempt.
    """
    assert parent['header'][7:13]==(59879,2,W_LIMIT,W0,P_LIMIT,P0)
    assert (failed['header'][10],failed['header'][12])==(344321061272,514646420908)
    assert request['mode']=='prepared' and request['pilot'] and request['sessions']
    first=request['sessions'][0]
    assert first['initial_part']==first['part']==37 and len(first['members'])==103
    assert first['starts']==[[0,0,0]]
    assert tuple(first['members'])==parent['initial_members'][37]
    for item in (prepared_boundary,failed):
        for key in ('whole','identity','language','raw','value_header','metadata','durable_rows','selected',
                    'changed_members','epoch_tail','initial_members','query_cells'):
            assert item[key]==parent[key],('failed begin changed committed source',key)
        same_old(parent,item)
        assert item['epoch'][:2]==parent['epoch'][:2] and item['epoch'][6:]==parent['epoch'][6:]
        s.minima(parent,item)
        assert item['header'][35:42]==parent['header'][35:42]
        assert item['refinement']['acquisition_trials']==parent['refinement']['acquisition_trials']
        assert item['joint_trials']==4369362 and item['header'][7:9]==(59879,2)
        assert item['value_header'][1]==25 and item['header'][35]==188
    before=prepared_boundary['refinement']['prepared']; after=failed['refinement']['prepared']
    assert before['summary']==parent['refinement']['prepared']['summary']==dict.fromkeys(AGG,0)
    expected=dict.fromkeys(AGG,0); expected.update(attempts=1,failures=1,work=9810328430)
    assert after['summary']==expected and failed['refinement']['wire_version']==3
    last=after['last']
    assert (last['ordinal'],last['input_revision'],last['result_revision'],last['part'])==(1,25,25,37)
    assert (last['before_work'],last['after_work'],last['work'])==(W0,344321061272,9810328430)
    assert (last['before_total'],last['before_ua'],last['after_total'],last['after_ua'])==(59879,2,59879,2)
    assert last['starts']==1 and last['error_code']==6
    for key in ('starts_started','starts_completed','candidates_scored','seed_evaluations','accepted_nni','accepted_spr',
                'retained','new_contexts','retired_ports','retired_contexts','published','adopted','cancelled','discarded'):
        assert not last[key]
    assert (last['max_neighborhoods'],last['max_spr_escapes'],last['retain_limit'])==(
        first['neighborhoods'],first['spr'],first['retain'])
    assert after['declared']==((0,0,0),)*8
    operation=single(events,'prepared_operation')
    assert (operation['operation'],operation['session'],operation['op'],operation['outcome'],operation['error'])==('begin',0,0,0,6)
    assert operation['attempted'] and not any(operation[key] for key in ('open','completed','published','adopted','cancelled','stale'))
    assert operation['work']==9810328430 and sum(operation[key] for key in PHASES)==operation['work']
    assert (operation['preparation_work'],operation['verification_work'],operation['control_work'])==(5360278030,4450050304,96)
    for key in ('search_work','staging_work','starts_started','starts_completed','candidates_scored','seed_evaluations',
                'accepted_nni','accepted_spr','retained','node_class_cells','edge_class_cells','tiles'):
        assert not operation[key]
    assert operation['starts']==1 and operation['active_classes']+operation['invariant_classes']==14966
    assert len(rows(events,'prepared_request'))==len(rows(events,'prepared_admission'))==len(rows(events,'target'))==1
    advertised=single(events,'prepared_request'); target=single(events,'target'); admission=single(events,'prepared_admission')
    assert advertised['session']==0 and advertised['part']==37 and advertised['basis_revision']==25
    for native,key in (('session_work','work'),('neighborhoods','neighborhoods'),('spr','spr'),('retain','retain'),('publish_work','publish_work')):
        assert advertised[native]==first[key]
    assert advertised['starts']==1 and advertised['advances']==len(first['advances']) and advertised['publish']==(first['close']=='publish')
    assert target['members']==first['members'] and target['current_part']==37 and target['leaves']==103 and target['role']==0
    assert admission['saved_local_trial_ceiling']==parent['epoch'][24]
    assert admission['effective_trial_ceiling']==parent['prepared_trial_ceiling'] and admission['joint_actual_trials']==4369362
    assert admission['remaining_trials']==parent['prepared_trial_ceiling']-4369362
    for phase in ('prepared_advance_request','prepared_advance_skipped','prepared_schedule_stop','open_fences','query','retirement','phase_complete'):
        assert not rows(events,phase),('failed prefix unexpectedly ran a later phase',phase)
    assert not [r for r in rows(events,'state') if r['label']=='after_prepared_session']
    for origin in ('returned','closed-inspect'):
        a=single(events,'prepared_summary',0,origin=origin); r=single(events,'prepared_last',0,origin=origin)
        assert {key:a[key] for key in AGG}==after['summary']
        assert {key:r[key] for key in LAST}==last and tuple(map(tuple,r['declared']))==after['declared']
    closed=single(events,'prepared_closed')
    assert not any(closed[key] for key in ('open','live_work','live_starts','live_node_class_cells','live_edge_class_cells','usable','close_error'))
    live=single(events,'prepared_start')
    assert not any(live[key] for key in (*START_COUNTERS,'seed_ready','prefix_ready','seed_key_words','endpoint_key_words'))
    w,p=W0,P0; restore_count=checkpoint_count=0
    baseline=s.one([r for r in rows(events,'state') if r['label']=='prepared'],'state')
    for row in events:
        phase=row['phase']
        if phase=='restore':
            restore_count+=1
            assert row['completed'] and row['restored'] and not row['cancelled'] and row['extra_P']==row['work']
            assert row['reload_fresh'] and 0<row['reload_work']<=row['work']
            assert (row['reload_TOTAL'],row['reload_UA'])==(59879,2)
            assert (row['leaves'],row['sites'],row['classes'])==(33039,29903,14966); p+=row['work']
            assert (row['W'],row['P'])==(w,p)
        elif phase=='checkpoint':
            checkpoint_count+=1
            assert row['completed'] and row['published'] and not row['cancelled'] and row['source_fresh'] and row['reload_fresh']
            assert (row['source_TOTAL'],row['source_UA'])==(row['reload_TOTAL'],row['reload_UA'])==(59879,2)
            assert row['source_work']+row['reload_work']<=row['work']; p+=row['work']
            assert (row['W'],row['P'])==(w,p)
        elif phase=='prepared_operation':
            assert (row['before_W'],row['before_P'])==(w,p); w+=row['work']; assert (row['W'],row['P'])==(w,p)
        elif phase=='state':
            assert (row['W'],row['P'])==(w,p)
            for key in STATE_INVENTORY: assert row[key]==baseline[key],('failed state changed current inventory',key)
        elif phase=='source_policy': assert not row['source_score_reused']
        elif phase=='provider': assert not row['current']
        elif phase in ('budget','destroyed_budget'):
            assert row['limit']==g['role_caps'][s.ROLES.index(row['role'])]
            assert 0<=row['current']<=row['peak']<=row['limit']
            if phase=='destroyed_budget': assert not row['current']
    assert restore_count==1 and checkpoint_count==2 and (w,p)==(failed['header'][10],failed['header'][12])
    if process_complete:
        destroyed=single(events,'destroyed'); assert destroyed['result']==1 and destroyed['providers_zero']
        assert len(rows(events,'destroyed_budget'))==8
    else: assert not rows(events,'destroyed')
    return dict(status='ADMITTED_BEGIN_INVALID_GRAPH_BEFORE_SEARCH_SAVED_CP_HOST_REFUSED',native_success=False,
                expected_native_exit=1,begin_error=6,attempted=True,completed=False,published=False,adopted=False,
                starts_started=0,candidates_scored=0,seed_evaluations=0,prepared_summary=after['summary'],
                W=w,P=p,new_W=w-W0,new_P=p-P0,whole_gain=0,discovery_credit=0,
                owned_finish_receipt=False,process_drained=process_complete,
                unknown_unreported_work=False if process_complete else None)
