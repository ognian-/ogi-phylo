"""ORIGINAL LARGE public-archive and runtime observers; Root alone executes.

Derived from CLOSED Science372/375/376 observers. No optimizer, host start,
numerical plane, objective scorer or producer implementation is present.
"""
from pathlib import Path

W0,P0=471889541592,598583853067
MAXIMUM,OPIMUM=2000000000000,600000000000
MASK=(1<<64)-1
AGG=('attempts','finished','failures','discards','adoptions','work','candidates_scored','seed_evaluations',
     'starts_started','starts_completed','accepted_nni','accepted_spr','retained')
LAST=('ordinal','input_revision','result_revision','part','before_work','after_work','work',
      'before_total','before_ua','after_total','after_ua','starts','starts_started','starts_completed',
      'candidates_scored','seed_evaluations','accepted_nni','accepted_spr','retained','new_contexts',
      'retired_ports','retired_contexts','max_neighborhoods','max_spr_escapes','retain_limit',
      'published','adopted','cancelled','discarded','error_code')
PHASES=('preparation_work','search_work','staging_work','verification_work','control_work')
COUNTERS=('work',*PHASES,'copy_bytes','starts_started','starts_completed','candidates_scored',
          'seed_evaluations','accepted_nni','accepted_spr','node_class_cells','edge_class_cells','tiles')
START_COUNTERS=('candidates_scored','seed_evaluations','accepted_nni','accepted_spr','nni_attempted',
                'nni_completed','spr_attempted','spr_completed','generator_draws','generator_edits',
                'constructions','duplicate_starts')


def rows(events,phase): return [row for row in events if row['phase']==phase]
def one(events,phase):
    result=rows(events,phase); assert len(result)==1,(phase,len(result)); return result[0]


def values_payload(data,old,W):
    """CLOSED372 exact grammar decoder, with explicit LARGE chart band."""
    stream=old.Words(data); h=stream.record(23)
    assert h[0]==1 and h[2:5]==(33039,29903,14966) and h[6:8]==(101,1300)
    assert 0<h[8]<=min(W,OPIMUM) and h[9:11]==(14966,64)
    assert 0<h[11]<=64 and 0<h[12]<=64 and 0<h[13]<=100000
    widths=(2,10,8,4,4,4,1)
    assert sum(n*w for n,w in zip(h[16:23],widths))*8==len(data)-23*8
    banks=[[stream.record(width) for _ in range(count)] for count,width in zip(h[16:23],widths)]
    protected,ports_,parts,contexts,nodes,outside,members=banks; members=[m[0] for m in members]
    ports=[]
    for row in ports_:
        partitions=[]
        for part in old.slice_range(parts,row[2:4]):
            sides=[[old.slice_range(nodes,c[:2]) for c in old.slice_range(contexts,pair)] for pair in (part[4:6],part[6:8])]
            partitions.append(dict(members=[old.slice_range(members,part[:2]),old.slice_range(members,part[2:4])],contexts=sides))
        assert row[9] in (0,1)
        ports.append(dict(members=old.slice_range(members,row[:2]),parent=row[4],depth=row[5],marker=row[6],role='O' if row[9] else 'M',partitions=partitions))
    stream.end(); raw=dict(ports=ports,outside=outside)
    metadata=dict(primary=old.exact_members(old.slice_range(members,h[14:16])),protected=tuple(old.exact_members(old.slice_range(members,p)) for p in protected))
    return old.canonical(raw),raw,h,metadata


def refinement(data,snapshot,old,closed376):
    stream=old.Words(data); h=stream.record(84); extension=stream.record(17)
    assert h[0] in (2,3)
    # New owner has no fork attribution and no old one-shot attempts. The
    # existing one-shot LAST banks are empty, while its immutable policy may
    # contain the new owner's saved defaults. Inclusive trial base carries
    # ONLY actual new prepared candidate+seed evaluations.
    # Public RS-LOCAL-ARCHIVE-V3 cell2 is trials_known. Fresh LARGE
    # construction has known zero acquisition trials; completed prepared
    # candidates/seeds make the inclusive base nonzero without a fork.
    assert h[1]==1 and not any(h[3:19])
    assert not any(h[26:84]) and not any(extension)
    prepared=closed376.prepared(stream.record(67) if h[0]==3 else (),snapshot); stream.end()
    assert h[2]==prepared['summary']['candidates_scored']+prepared['summary']['seed_evaluations']
    return dict(wire_version=h[0],logical_fixed=h[1:]+extension,acquisition_trials=h[2],
                summary=dict(candidates_scored=0,seed_evaluations=0),prepared=prepared)


def archive(path,old,g,closed376,output=None):
    data=Path(path).read_bytes(); stream=old.framed(data,b'L3LOCA3\0',b'L3LOCE3\0'); stream.take(8); wire=stream.record(48)
    assert wire[:3]==(3,2,6) and wire[4:7]==(33039,29903,14966)
    lengths=wire[31:37]; assert all(lengths) and sum(lengths)==len(stream.data)-stream.at
    sections=[stream.take(n) for n in lengths]; stream.end(); h=wire[:35]+wire[37:]
    assert h[9]==g['W_limit'] and h[11]==g['P_limit'] and W0<=h[10]<=h[9]<=MAXIMUM and P0<=h[12]<=h[11]<=MAXIMUM
    assert h[3] in (0,1,2) and tuple(h[14:22])==tuple(g['role_caps']) and h[25]==h[19]
    assert all(h[13:27]) and h[13]<=OPIMUM and h[27] in (0,1)
    assert 66077<=h[28]<=100000 and 66076<=h[29]<=200000 and 0<h[30]<=1<<30
    assert 0<h[45]<=h[44]<=1<<30
    language,raw,vh,metadata=values_payload(sections[2],old,g['W_limit'])
    # The exact epoch-v3 layout is a public contract, pinned in closed-pins.
    ep=old.Words(sections[3]); eh=ep.record(37)
    assert eh[:2]==(3,33039) and eh[2:6]==h[9:13]
    assert eh[6:8]==(g['acquisition_seed'],g['acquisition_seed'])
    assert not any(eh[8:11]) and eh[11]==g['max_loci']
    assert eh[12:17]==(1,1,301,1300,2)
    assert 1<=eh[17]<=16 and 1<=eh[18]<=512 and eh[19]<=64
    assert eh[20]>0 and eh[21]>0 and 2599<=eh[22]<=100000 and 6754801<=eh[23] and eh[24]>0
    assert eh[26]==1 and eh[27:30]==(g['request']['kernel_work'],14966,64)
    assert eh[30:32]==(0,0) and eh[33]==0 and eh[34]==2 and eh[35]==2 and 1<=eh[36]<=8
    assert eh[25]==1 and eh[24]>0
    members=ep.record(eh[32]); changed=ep.record(eh[33])
    keys=[old.exact_members(old.slice_range(members,ep.record(2))) for _ in range(eh[34])]
    roles=ep.record(eh[34]); ep.end(); assert roles==(0,0) and not changed
    assert [p[0] for p in language['ports']]==[(k,'M') for k in keys]
    assert 301<=len(keys[0])<=600 and 151<=len(keys[1])<=300 and set(keys[1])<set(keys[0])
    qp=old.Words(sections[4]); query=qp.record(37); qp.end(); assert query[0]==1
    result=dict(version=3,wire_header=wire,header=h,sections=sections,language=language,raw=raw,value_header=vh,metadata=metadata,
                whole=sections[0],identity=sections[1],epoch=eh,epoch_tail=sections[3][37*8:],durable_rows=[],
                initial_members=tuple(keys),query_cells=query,selected=(),changed_members=())
    result['refinement']=refinement(sections[5],result,old,closed376)
    result['joint_trials']=result['refinement']['acquisition_trials']
    result['prepared_trial_ceiling']=eh[24]; assert result['joint_trials']<=eh[24]
    if output is not None:
        with Path(output).open('xb') as target: target.write(sections[0])
    return result


def hierarchy(events,payload,old,held):
    """Independent traversal audits the actual native-selected proper clades."""
    tree=old.pb_tree(held,payload); sets={}; todo=[(tree,False)]
    while todo:
        node,closing=todo.pop()
        if node[0]=='leaf': group=frozenset((node[1],))
        elif closing: group=sets[id(node[1])]|sets[id(node[2])]
        else: todo.extend(((node,True),(node[2],False),(node[1],False))); continue
        sets[id(node)]=group
    def descend(node,maximum):
        while len(sets[id(node)])>maximum:
            assert node[0]!='leaf'; a,b=node[1],node[2]
            node=a if len(sets[id(a)])>=len(sets[id(b)]) else b
        return node
    parent=descend(tree,600); nested=descend(parent,300)
    expected=[tuple(sorted(sets[id(parent)])),tuple(sorted(sets[id(nested)]))]
    assert 301<=len(expected[0])<=600 and 151<=len(expected[1])<=300 and set(expected[1])<set(expected[0])
    ports=rows(events,'plan_port'); assert len(ports)==2
    assert [tuple(row['members']) for row in ports]==expected and all(row['mandatory'] for row in ports)
    return tuple(expected)


def preserved(previous,current,old,mode,adopted=False):
    for key in ('identity','metadata','epoch_tail','initial_members','durable_rows','selected','changed_members'):
        assert current[key]==previous[key],('immutable new-domain acquisition/identity changed',key)
    assert current['epoch'][:2]==previous['epoch'][:2] and current['epoch'][6:]==previous['epoch'][6:]
    assert current['header'][9]==previous['header'][9] and current['header'][11]==previous['header'][11]
    assert all(a<=b for a,b in zip(current['header'][13:31],previous['header'][13:31]))
    old.ordered_survivors(previous['language'],previous['language'],current['language'],adopted)
    assert old.contexts(previous['language'])<=old.contexts(current['language'])
    if mode!='prepared': assert current['sections'][5]==previous['sections'][5]
    if mode!='query': assert current['query_cells']==previous['query_cells']
    if not adopted: assert current['whole']==previous['whole'] and current['header'][7:9]==previous['header'][7:9]
    if mode=='restore' or (mode=='query' and not adopted):
        for key in ('language','raw','value_header'): assert current[key]==previous[key]
    if mode=='restore': assert current['header'][10]==previous['header'][10]


def prepared(events,before,current,request,session,initial,s,prior_summary=None,basis_state=None):
    select=lambda phase:[row for row in rows(events,phase) if row.get('session')==session]
    prior=prior_summary if prior_summary is not None else (before['refinement']['prepared']['summary'] if before is not None else dict.fromkeys(AGG,0))
    admission=select('prepared_admission'); assert len(admission)==1; admission=admission[0]
    used=prior['candidates_scored']+prior['seed_evaluations']
    assert admission['joint_actual_trials']==used and admission['remaining_trials']==admission['effective_trial_ceiling']-used>0
    assert admission['saved_local_trial_ceiling']==admission['effective_trial_ceiling']
    assert not admission['acquisition_history_trials'] and not admission['carried_prefix_trial_credit']
    if current is not None: assert admission['effective_trial_ceiling']==current['epoch'][24]
    operations=select('prepared_operation'); assert operations and operations[0]['operation']=='begin'
    assert operations[-1]['operation']==request['close'] and not operations[-1]['open']
    advertised=select('prepared_request'); assert len(advertised)==1; advertised=advertised[0]
    assert advertised['session_work']==request['work'] and advertised['neighborhoods']==request['neighborhoods']
    assert advertised['spr']==request['spr'] and advertised['retain']==request['retain'] and advertised['starts']==len(request['starts'])
    assert advertised['publish']==(request['close']=='publish') and advertised['advances']==len(request['advances'])
    bindings=rows(events,'target_binding'); targets=rows(events,'target')
    assert len(bindings)==len(targets)
    positions=[i for i,row in enumerate(bindings) if row['operation_index']==session]; assert len(positions)==1
    target=targets[positions[0]]
    assert tuple(target['members'])==tuple(initial[request['target']]) and target['role']==0
    assert advertised['part']==target['current_part']
    last_work=0; counters=dict.fromkeys(COUNTERS,0); starts=[dict.fromkeys(START_COUNTERS,0) for _ in request['starts']]
    for ordinal,op in enumerate(operations):
        assert op['op']==ordinal and op['work']>=last_work
        assert op['W']-op['before_W']==op['work']-last_work and op['P']==op['before_P']
        assert sum(op[k] for k in PHASES)<=op['work']<=request['work']
        assert op['starts']==len(starts) and op['retained']<=request['retain'] and not op['cancelled'] and not op['stale']
        assert op['error'] in (0,4)
        for key in COUNTERS: assert op[key]>=counters[key]; counters[key]=op[key]
        records=[r for r in select('prepared_start') if r['op']==op['op']]
        assert [r['index'] for r in records]==list(range(len(starts)))
        for i,record in enumerate(records):
            for key in START_COUNTERS: assert record[key]>=starts[i][key]; starts[i][key]=record[key]
        last_work=op['work']
    closing=operations[-1]; live=[r for r in select('prepared_start') if r['op']==closing['op']]
    last=[row for row in select('prepared_last') if row['origin']=='closed-inspect']; assert len(last)==1; last=last[0]
    aggregate=[row for row in select('prepared_summary') if row['origin']=='closed-inspect']; assert len(aggregate)==1; aggregate=aggregate[0]
    returned=[r for r in select('prepared_last') if r['origin']=='returned' and r['op']==closing['op']]; assert len(returned)==1
    assert all(last[key]==returned[0][key] for key in LAST) and last['declared']==returned[0]['declared']
    assert last['part']==advertised['part'] and last['input_revision']==advertised['basis_revision']
    assert last['starts']==len(starts) and last['declared']==request['starts']+[[0,0,0]]*(8-len(starts))
    assert last['max_neighborhoods']<=request['neighborhoods'] and last['max_spr_escapes']<=request['spr'] and last['retain_limit']<=request['retain']
    assert last['before_work']==operations[0]['before_W'] and last['after_work']==closing['W'] and last['work']==closing['work']
    assert last['before_work']+last['work']==last['after_work']
    assert bool(last['published'])==(request['close']=='publish') and bool(last['discarded'])==(request['close']=='discard')
    for key in ('candidates_scored','seed_evaluations','accepted_nni','accepted_spr'):
        assert sum(r[key] for r in live)==closing[key]==last[key]
    delta=dict(attempts=1,finished=last['published'],failures=0,discards=last['discarded'],adoptions=last['adopted'],work=last['work'])
    delta.update({key:last[key] for key in AGG[6:]})
    for key in AGG: assert aggregate[key]==prior[key]+delta[key],('once-only history',key)
    if current is not None:
        assert current['refinement']['prepared']['summary']=={key:aggregate[key] for key in AGG}
        assert all(current['refinement']['prepared']['last'][key]==last[key] for key in LAST)
        assert current['refinement']['prepared']['declared']==tuple(map(tuple,last['declared']))
        assert current['value_header'][1]==last['result_revision'] and current['header'][7:9]==(last['after_total'],last['after_ua'])
    if before is not None:
        assert before['value_header'][1]==last['input_revision'] and before['header'][7:9]==(last['before_total'],last['before_ua'])
    if basis_state is not None:
        assert basis_state['revision']==last['input_revision'] and (basis_state['TOTAL'],basis_state['UA'])==(last['before_total'],last['before_ua'])
    if last['adopted']: assert last['after_total']<last['before_total']
    else: assert (last['before_total'],last['before_ua'])==(last['after_total'],last['after_ua'])
    executed=select('prepared_advance_request'); skipped=select('prepared_advance_skipped')
    seen=[]; resource=[]
    for row in executed:
        assert 0<=row['row']<len(request['advances'])
        assert all(row[k]==request['advances'][row['row']][k] for k in ('start','neighborhoods','work')); seen.append(row['row'])
        record=[r for r in select('prepared_start') if r['op']==row['op'] and r['index']==row['start']]; assert len(record)==1
        if record[0]['stop'] in (6,7,8): resource.append((row,record[0]))
    for row in skipped:
        assert 0<=row['row']<len(request['advances']) and row['start']==request['advances'][row['row']]['start']
        assert row['completed'] or row['starts_completed']>row['start']; seen.append(row['row'])
    assert len(seen)==len(set(seen)) and sorted(seen)==list(range(len(seen)))
    stops=select('prepared_schedule_stop'); assert len(stops)==len(resource)<=1
    if stops:
        stop=stops[0]; row,record=resource[0]; assert row==executed[-1]
        for key in ('session','op','row','start'): assert stop[key]==row[key]
        advanced=[operation for operation in operations if operation['op']==row['op']]; assert len(advanced)==1
        assert stop['error']==advanced[0]['error']
        assert stop['stop']==record['stop'] and stop['next_unexecuted_row']==row['row']+1==len(seen)
        assert stop['unexecuted_tail']==len(request['advances'])-len(seen)
    if len(seen)<len(request['advances']): assert resource,'partial schedule without actual terminal resource witness'
    if not resource:
        assert all(r['finished'] or r['duplicate_starts'] for r in live),'finite schedule ended on a productive unfinished start'
    for i,record in enumerate(live):
        kind,seed,depth=request['starts'][i]
        if record['seed_ready'] or record['constructions']:
            assert (record['seed_kind'],record['generator_seed'],record['generator_depth'])==(kind,seed,depth)
        if kind in (4,5) and record['constructions']: assert record['generator_next_rng']==(seed+0x9e3779b97f4a7c15*record['generator_draws'])&MASK
        assert record['nni_completed']<=record['nni_attempted'] and record['spr_completed']<=record['spr_attempted']
        assert record['accepted_nni']+record['accepted_spr']<=record['nni_completed']+record['spr_completed']
        assert record['seed_evaluations']<=1 and record['selected_endpoints']<=2
    closed=select('prepared_closed'); assert len(closed)==1
    assert not any(closed[0][k] for k in ('open','live_work','live_starts','live_node_class_cells','live_edge_class_cells'))
    after=[r for r in rows(events,'state') if r.get('label')=='after_prepared_session' and events.index(closing)<events.index(r)]
    assert after; after=after[0]
    assert (after['W'],after['P'])==(closing['W'],closing['P']) and after['revision']==last['result_revision']
    assert (after['TOTAL'],after['UA'])==(last['after_total'],last['after_ua'])
    if request['close']=='discard':
        assert not any(last[k] for k in ('adopted','new_contexts','retired_ports','retired_contexts'))
        assert last['input_revision']==last['result_revision']
        assert basis_state is not None
        for key in ('revision','TOTAL','UA','values','retired_ports','retired_contexts','loci','RNG','moves','starts','adoptions','ready','retained'):
            assert after[key]==basis_state[key],('discard changed current inventory',key)
    return dict(last={key:last[key] for key in LAST},summary={key:aggregate[key] for key in AGG},after_state=after,
                starts=live,operations=operations,adopted=bool(last['adopted']),
                declared_advance_rows=len(request['advances']),executed_advance_rows=len(executed),unexecuted_tail=len(request['advances'])-len(seen),
                actual_terminal_resource_stops=stops,exact_live_key_diversity_credit=0)


def validate_large_query(events,before,current,step,base,closed,s374):
    """CLOSED375 query checks, with acquisition-locus metadata bound to LARGE.

    Public rs_local_query_record::loci is a count, not a known-input flag.
    This experiment has no acquisition call. Its literal epoch row count and
    public before/after states establish zero, independently of prepared work.
    No saved header, event, summary or metadata is rewritten for this adapter.
    """
    call,search=s374.one(events,'query'),s374.one(events,'search'); q=current['query_cells']; prior=before['query_cells']
    closed.query_record(current)
    loci=before['epoch'][30]; assert loci==current['epoch'][30]==0
    states=rows(events,'state'); assert states and all(row['loci']==loci for row in states)
    assert q[1] and 0<q[2]<=step['work'] and q[3:10]==(14966,64,64,64,100000,step['prefixes'],64)
    if prior[1]: assert q[2]<=prior[2]
    assert q[10]==prior[10]+1 and q[11]==prior[11]+call['finished'] and q[12]==prior[12]+(not call['finished'])
    assert q[13]==prior[13]+call['adopted'] and q[14]==prior[14]+call['work']
    assert q[15:22]==(q[10],before['value_header'][1],current['value_header'][1],loci,before['header'][10],current['header'][10],call['work'])
    assert q[22:26]==before['header'][7:9]+current['header'][7:9]
    assert q[29]==call['outcome'] and q[30]==search['stop'] and q[33]==search['completed'] and q[34]==search['optimal']
    assert q[35]==call['adopted']==call['published'] and q[36]==call['cancelled'] and q[32]==search['selected_derivation_available']
    if q[32]: assert q[28]==search['selected_derivation']
    if q[31]: assert q[26]==search['upper_bound']
    assert s374.summary(events,'returned')==s374.summary(events,'inspect')==list(q[10:])
    before_roles={r['role']:r for r in events if r['phase']=='budget_before_query'}
    after_roles={r['role']:r for r in events if r['phase']=='budget_after_query'}
    compact=s374.one(events,'compact'); base.validate_compact(compact,call,after_roles,14966)
    assert all(compact[k] in (0,1) for k in s374.REUSE_FLAGS)
    assert all(isinstance(compact[k],int) and 0<=compact[k]<=MASK for k in s374.REUSE)
    secondary=s374.one(events,'secondary'); assert secondary['current']==0
    assert sum(after_roles[k]['copy_bytes']-before_roles[k]['copy_bytes'] for k in s374.ROLES)+secondary['copy_bytes']==call['copy_bytes']
    return dict(call=call,search=search,compact=compact,pruning=s374.one(events,'pruning'),last_bound=s374.one(events,'last_bound'),actual_acquisition_loci=loci)
