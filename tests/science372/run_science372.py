#!/usr/bin/env python3
"""Root-only new moderate experiment, owned fresh continuation and literal replay.

Native code selects geometry, initializes, optimizes, retains and verifies.
This host schedules/evidences; completed independent helpers audit all masks
and actually execute the separate four-state scorer. No optimizer lives here.
"""
import argparse
import hashlib
import importlib.machinery
import importlib.util
import json
import os
from pathlib import Path
import signal
import sys
import time
import subprocess

sys.dont_write_bytecode=True
HERE=Path(__file__).resolve().parent
E=Path('/home/ogi-agent/github/ogi-phylo-results/campaign340-larch372.6r00f150')
INPUT=Path('/home/ogi-agent/github/ogi-phylo-results/campaign339-larch371.3ff3uxnz/science371-run1/science1/restore/final.pb')
PB_SHA='076524e88621a18692aa8ee9a31b913a89ae836d8d1a43b475c5128f4380b5db'
GATE_SHA='0e5bad2de1c309be539746813b56653ced8e1aa57fe9771e631ce719487158a0'
WIRE_SHA='d26949b39cb1976f1a1eb41d032b8c43191176bffa48a63a3ec5725a642781d6'
ATTEMPT_GATE_SHA='162419a534f6510eafa6051298c2f1ea6eb0101d8e3578bb1cb7e69727e2c0e3'
LIMIT=600000000000
ROLES=('controller','domain','observations','context','local_owner','scratch','primary','alternate')
# Public rs_local_attempt_metrics only; no producer internals or expected search
# counts. Enum codes are the declaration order in the pinned public headers.
ATTEMPT_PHASES=('none','source_verification','round_admission','selection_index','selection','member_binding','protection',
    'context','preparation','seed_binding','search','model_copy','endpoint_binding','projection','merge','materialization',
    'winner_verification','rebase','compile','round_verification','epoch_copy','epoch_append','inventory','final_verification','reporting','committed')
ATTEMPT_SEARCH_STOPS=('none','sweep_limit','trial_limit','key_limit','donor_limit','resource_limit','cancelled','invalid')
ATTEMPT_OUTCOMES=('unavailable','retained_incomplete','complete')
ERROR_CODES=('none','io','malformed','overflow','resource_limit','unsupported','invalid_graph')
ATTEMPT_FLAGS=('present','phase_completed','selected','context_entered','context_complete','preparation_entered',
    'preparation_complete','profile_complete','search_entered','search_returned','search_retained','committed','cancelled')
ATTEMPT_FIELDS=('attempt_phase','search_outcome','search_stop','source_error','search_error','failure_code',
    'locus_ordinal','input_revision','work_before_spent','work_after_spent','source_work','context_work','preparation_work','search_work',
    'member_count','local_nodes','classes','active_classes','invariant_classes','starts_attempted','starts_finished','start_duplicates',
    'sweeps_attempted','sweeps_completed','moves_scored','local_endpoints','selected_endpoints')+ATTEMPT_FLAGS


def read(path):return json.loads(Path(path).read_text())
def write(path,value):
    with Path(path).open('x') as stream:json.dump(value,stream,indent=2);stream.write('\n')
def sha(path):
    digest=hashlib.sha256()
    with Path(path).open('rb') as stream:
        for chunk in iter(lambda:stream.read(1<<20),b''):digest.update(chunk)
    return digest.hexdigest()
def rows(path):return [json.loads(line) for line in Path(path).read_text().splitlines() if line.startswith('{')]
def one(events,phase):
    selected=[r for r in events if r['phase']==phase];assert len(selected)==1,(phase,len(selected));return selected[0]

def completed(path,expected,name):
    assert sha(path)==expected
    loader=importlib.machinery.SourceFileLoader(name,str(path));spec=importlib.util.spec_from_loader(name,loader)
    module=importlib.util.module_from_spec(spec);loader.exec_module(module);return module

def values_payload(data,old,W):
    """Same completed23-cell/bank reader; only declared new band is different.

    Canonical member/context/annotation math is reused without alteration.
    """
    stream=old.Words(data);h=stream.record(23)
    assert h[0]==1 and h[2:5]==(33039,29903,14966) and h[6:8]==(101,300)
    assert 0<h[8]<=W and h[9:11]==(1000000,64)
    assert 0<h[11]<=64 and 0<h[12]<=64 and 0<h[13]<=100000
    widths=(2,10,8,4,4,4,1)
    assert sum(n*w for n,w in zip(h[16:23],widths))*8==len(data)-23*8
    banks=[[stream.record(width) for _ in range(count)] for count,width in zip(h[16:23],widths)]
    protected,ports_,parts,contexts,nodes,outside,members=banks;members=[m[0] for m in members]
    ports=[]
    for row in ports_:
        partitions=[]
        for part in old.slice_range(parts,row[2:4]):
            sides=[]
            for pair in (part[4:6],part[6:8]):
                sides.append([old.slice_range(nodes,c[:2]) for c in old.slice_range(contexts,pair)])
            partitions.append(dict(members=[old.slice_range(members,part[:2]),old.slice_range(members,part[2:4])],contexts=sides))
        assert row[9] in (0,1)
        ports.append(dict(members=old.slice_range(members,row[:2]),parent=row[4],depth=row[5],marker=row[6],role='O' if row[9] else 'M',partitions=partitions))
    stream.end();raw=dict(ports=ports,outside=outside)
    metadata=dict(primary=old.exact_members(old.slice_range(members,h[14:16])),protected=tuple(old.exact_members(old.slice_range(members,p)) for p in protected))
    return old.canonical(raw),raw,h,metadata

def archive(path,old,grant,output=None):
    data=Path(path).read_bytes();stream=old.framed(data,b'L3LOCA2\0',b'L3LOCE2\0');stream.take(8)
    wire=stream.record(47);assert wire[:3]==(2,1,5) and wire[4:7]==(33039,29903,14966)
    lengths=wire[31:36];assert all(lengths) and sum(lengths)==len(stream.data)-stream.at and lengths[-1]==296
    sections=[stream.take(n) for n in lengths];stream.end()
    # Explicit public v2 insertion map; full raw wire is retained, no cost cell
    # or counter is rewritten. The semantic header matches completed observers.
    h=wire[:35]+wire[36:];W,P=grant['W_limit'],grant['P_limit']
    assert h[3] in (0,1,2) and h[9]==W and h[11]==P and h[10]<=W and h[12]<=P and all(h[14:27])
    assert 0<h[13]<=LIMIT and h[27] in (0,1) and 0<h[28]<=100000 and 0<h[29]<=200000 and 0<h[30]<=1<<30
    assert 0<h[45]<=h[44]<=1<<30
    assert tuple(h[14:22])==tuple(grant['role_caps']) and h[25]==h[19]
    language,raw,vh,metadata=values_payload(sections[2],old,W)
    ep=old.Words(sections[3]);eh=ep.record(37)
    assert eh[:2]==(2,33039) and eh[2:6]==h[9:13] and eh[6]==grant['seed']
    assert eh[11:25]==(16,1,1,101,300,2,10,3,16,128,16,100000,358801,12672320)
    assert 1<=eh[25]<=64 and eh[26]==1 and eh[27:30]==(W,1000000,64) and eh[35:37]==(1,8)
    assert eh[30]<=16 and eh[31]<=4800
    durable=[ep.record(11) for _ in range(eh[30])]
    assert all(r[9] in (0,1) and r[10] in (0,1) for r in durable)
    history=ep.record(eh[31]);members=ep.record(eh[32]);changed=ep.record(eh[33])
    keys=[old.exact_members(old.slice_range(members,ep.record(2))) for _ in range(eh[34])]
    roles=ep.record(eh[34]);ep.end();assert all(r in (0,1) for r in roles)
    selected=[old.exact_members(old.slice_range(history,r[:2])) for r in durable]
    assert all(101<=len(k)<=300 for k in selected) and len(set(selected))==len(selected)
    assert eh[8:11]==(sum(r[6] for r in durable),sum(r[7] for r in durable),sum(r[9] for r in durable))
    assert all(r[4]==(durable[i-1][5] if i else eh[6]) for i,r in enumerate(durable))
    assert eh[7]==(durable[-1][5] if durable else eh[6])
    assert eh[8]<=12672320 and eh[9]<=10*len(durable)
    current_keys=[p[0] for p in language['ports']];assert current_keys==[(k,'M') for k in keys] and not any(roles)
    changes=[tuple(keys[i] for i in old.slice_range(changed,r[2:4])) for r in durable]
    qp=old.Words(sections[4]);query=qp.record(37);qp.end();assert query==(1,)+(0,)*36
    if output is not None:
        with Path(output).open('xb') as target:target.write(sections[0])
    return dict(version=2,wire_header=wire,header=h,language=language,raw=raw,value_header=vh,metadata=metadata,
        whole=sections[0],identity=sections[1],epoch=eh,durable_rows=durable,epoch_tail=sections[3][37*8:],selected=selected,
        changed_members=changes,query_cells=query,sections=sections)

def minima(previous,current):
    assert all(a<=b for a,b in zip(current['header'][13:31],previous['header'][13:31]))
    assert current['header'][44]<=previous['header'][44] and current['header'][45]<=previous['header'][45]
    assert current['epoch'][11:30]==previous['epoch'][11:30] and current['epoch'][35:37]==previous['epoch'][35:37]

def preserved(previous,current):
    for key in ('whole','identity','language','raw','value_header','metadata','query_cells','durable_rows','selected','changed_members','epoch_tail'):
        assert previous[key]==current[key],('restore changed',key)
    assert all(previous['epoch'][i]==current['epoch'][i] for i in range(37) if i!=5)
    assert current['header'][10]==previous['header'][10] and current['header'][12]>=previous['header'][12]
    assert current['wire_header'][14:22]==previous['wire_header'][14:22]
    minima(previous,current)

def initial_geometry(events,snapshot,base,old,held):
    geometry=one(events,'geometry');ports=[r for r in events if r['phase']=='plan_port'];frozen=one(events,'frozen')
    primary=old.exact_members(geometry['primary_members'])
    assert 101<=len(primary)<33039 and len(primary)==geometry['primary_leaves'] and geometry['primary']!=geometry['root']
    assert snapshot['metadata']['primary']==primary
    chosen=[old.exact_members(r['members']) for r in ports]
    assert [r['ordinal'] for r in ports]==list(range(len(ports))) and chosen
    union=set()
    for row,members in zip(ports,chosen):
        assert row['mandatory']==1 and row['leaves']==len(members) and 101<=len(members)<=300
        assert set(members)<=set(primary) and not union.intersection(members);union.update(members)
    assert tuple(frozen['members'])==tuple(i for i in range(33039) if i not in union)
    declared=[primary]+[k for k in chosen if k!=primary]
    assert set(snapshot['metadata']['protected'])==set(declared) and len(snapshot['metadata']['protected'])==len(declared)
    assert [p[0] for p in snapshot['language']['ports']]==[(k,'M') for k in chosen]
    binding=base.bind_whole(snapshot,old,held)
    # Native selection is independently checked using topology alone. This
    # observer performs no allele lookup, score, optimizer or alternative search.
    tree=old.pb_tree(held,snapshot['whole']);members={};todo=[(tree,False)]
    while todo:
        node,closed=todo.pop()
        if node[0]=='leaf':members[id(node)]={node[1]}
        elif closed:members[id(node)]=members[id(node[1])]|members[id(node[2])]
        else:todo.extend(((node,True),(node[2],False),(node[1],False)))
    children=tree[1:];anchor=children[0] if len(members[id(children[0])])>=len(members[id(children[1])]) else children[1]
    assert primary==tuple(sorted(members[id(anchor)]));expected=[];todo=[anchor]
    while todo:
        node=todo.pop();count=len(members[id(node)])
        if count<101:continue
        if count<=300:expected.append(tuple(sorted(members[id(node)])))
        else:todo.extend((node[2],node[1]))
    assert chosen==expected
    digest=lambda members:hashlib.sha256(json.dumps(members,separators=(',',':')).encode()).hexdigest()
    return dict(binding=binding,PRIMARY_node=geometry['primary'],PRIMARY_preorder=geometry['primary_preorder'],PRIMARY_leaves=len(primary),
        PRIMARY_members_sha256=digest(primary),PLAN=[dict(cut=r['cut'],preorder=r['preorder'],leaves=len(k),members_sha256=digest(k)) for r,k in zip(ports,chosen)],
        frozen=len(frozen['members']),full_member_evidence='native stdout geometry/PLAN/frozen rows + native checkpoint metadata; full tuples compared before hashing',
        selection='native maximal disjoint current clades; topology-only independent observer')

def prepared_input(source,prepared,domain,directory,old,held,remaining):
    """Exact named biological point at the existing pre-RNG admission gate.

    Completed field/tree/mask readers supply decoding. A shared exact-value
    map compares unordered binary composition using FULL name bytes; node IDs,
    sibling serialization order and ancestral metadata confer no authority.
    This is an observation comparison, never a score or optimizer.
    """
    assert sha(source)==PB_SHA
    source_bytes=Path(source).read_bytes();prepared_bytes=Path(prepared).read_bytes()
    source_tree=old.pb_tree(held,source_bytes);prepared_tree=old.pb_tree(held,prepared_bytes)
    def names_and_reference(data):
        fields=list(held.fields(data));names=[]
        for tag,wire,value in fields:
            if tag==2:
                names.extend(v for field,w,v in held.fields(value) if field==2)
        names=tuple(sorted(names));assert len(names)==len(set(names))==33039
        references=[v for tag,wire,v in fields if tag==4]
        assert len(references)==1 and len(references[0])==29903
        return names,references[0]
    source_names,source_reference=names_and_reference(source_bytes)
    prepared_names,prepared_reference=names_and_reference(prepared_bytes)
    assert source_names==prepared_names and source_reference==prepared_reference
    values={}
    def exact_root(tree,names):
        labels={};pending=[(tree,False)]
        while pending:
            node,closing=pending.pop()
            if node[0]=='leaf':key=('leaf',names[node[1]])
            elif closing:
                pair=sorted((labels[id(node[1])],labels[id(node[2])]))
                key=('binary',pair[0],pair[1])
            else:
                assert node[0]=='binary';pending.extend(((node,True),(node[2],False),(node[1],False)));continue
            if key not in values:values[key]=len(values)
            labels[id(node)]=values[key]
        return labels[id(tree)]
    assert exact_root(source_tree,source_names)==exact_root(prepared_tree,prepared_names)
    assert set(domain['site_class'])==set(range(1,29904))
    assert sum(info['weight'] for info in domain['weights'].values())==29903
    for site,klass in domain['site_class'].items():
        assert source_reference[site-1]==b'ACGT'[domain['weights'][klass]['reference']]
    # Reuse the completed inherited-mask reader on BOTH points against the
    # immutable original reference/MAT. Its unique-site precondition is freshly
    # audited; sparse equality proves every reference-filled coordinate too.
    audits=[held.audit_observation_helper_domain(held.MAT,usher=True)]
    audits.extend(held.audit_observation_helper_domain(path) for path in (source,prepared))
    reports,measurement=held.run(directory,'prepared-input-observations',
        [sys.executable,'-I','-B',held.OLD_OBS,held.MAT,held.REF,source,prepared],remaining())
    assert len(reports)==1 and reports[0]['status']=='PASS'
    outputs=reports[0]['outputs'];assert [r['path'] for r in outputs]==[str(source),str(prepared)]
    for row in outputs:
        assert row['exact_sparse_rows_equal'] and (row['leaves'],row['reference_sites'],row['implied_leaf_site_masks'])==(33039,29903,987965217)
    return dict(method='exact rooted unordered binary composition by full name bytes + completed inherited original-mask/reference reader',
        input_payload=held.pin(source),prepared_payload=held.pin(prepared),exact_named_rooted_binary_topology=True,
        exact_original_names_reference_coordinates_masks=True,weighted_sites=29903,weighted_patterns=len(domain['weights']),
        native_weight_scope='complete coordinate multiplicities and original fixed reference; no replacement weights',
        observation_reader=measurement,reader_domain_audits=audits,no_score_or_new_experimental_phase=True)

def locus_check(events,previous,current,old):
    minima(previous,current)
    call=[r for r in events if r['phase']=='advance'][-1]
    assert current['header'][10]-previous['header'][10]==call['reported_work']
    assert call['P']==previous['header'][12] and call['before_W']==previous['header'][10]
    assert call['before_P']==previous['header'][12] and call['before_loci']==len(previous['durable_rows'])
    assert current['metadata']==previous['metadata'] and current['identity']==previous['identity']
    assert current['epoch'][30]-previous['epoch'][30] in (0,1)
    assert current['durable_rows'][:len(previous['durable_rows'])]==previous['durable_rows']
    if current['epoch'][30]==previous['epoch'][30]:
        assert current['whole']==previous['whole'] and current['language']==previous['language'];return None
    ordinal=current['epoch'][30];row=[r for r in events if r['phase']=='locus' and r['ordinal']==ordinal];assert len(row)==1;row=row[0]
    assert row['committed'] and row['detail_available'] and 101<=row['member_count']==row['selected_count']==len(row['members'])<=300
    assert current['selected'][-1]==old.exact_members(row['members']) and row['initial_rng']==previous['epoch'][7] and row['next_rng']==current['epoch'][7]
    assert current['durable_rows'][-1][4:9]==(row['initial_rng'],row['next_rng'],row['moves'],row['starts'],row['new_contexts'])
    L=len(current['selected'][-1]);N=2*L-1;remaining_trials=12672320-previous['epoch'][8]
    assert remaining_trials>=0
    trial_bound=min(30*N*N,remaining_trials)
    assert 0<=current['durable_rows'][-1][6]<=trial_bound
    assert current['header'][7:9]==(row['TOTAL'],row['UA'])
    assert bool(row['adopted'])==(current['header'][7]<previous['header'][7])
    if not row['adopted']:assert current['whole']==previous['whole']
    old.ordered_survivors(previous['language'],previous['language'],current['language'],bool(row['adopted']))
    changed=[r for r in events if r['phase']=='changed_part' and r['locus']==ordinal]
    assert [r['part'] for r in changed]==list(range(row['changed_parts']))
    assert tuple(old.exact_members(r['members']) for r in changed)==current['changed_members'][-1]
    distinct=old.contexts(current['language'])-old.contexts(previous['language'])
    if row['patterns_prepared']:assert row['pattern_classes']==row['active_classes']+row['invariant_classes']==14966
    assert row['starts_finished']<=row['starts_attempted']<=10 and row['sweeps_completed']<=row['sweeps_attempted']<=30
    starts=[r for r in events if r['phase']=='start' and r['locus']==ordinal]
    assert len(starts)==row['starts_attempted'] and [r['ordinal'] for r in starts]==list(range(len(starts)))
    for i,start in enumerate(starts):
        assert start['perturbations']<=(0 if i==0 else 16) and start['sweeps']<=3
        if start['start_duplicate']:assert 0<=start['duplicate_of']<i
        if i and start['completed'] and starts[i-1]['completed']:assert start['initial_rng']==starts[i-1]['next_rng']
    assert row['batch_max_cuts']<=8 and row['batch_completed']<=row['batch_started']
    if row['submitted']:assert row['joined'] and row['drained'] and 1<=row['workers_used']<=row['workers_requested']<=64
    return dict(row=row,starts=starts,actual_leaf_trial_bound=dict(leaves=L,nodes=N,configured_starts_sweeps_bound=30*N*N,previous_committed_moves=previous['epoch'][8],remaining_global_trials=remaining_trials,admitted_scored_moves=trial_bound),
        independent_new_exact_contexts=len(distinct),genuine_initial_attempts=sum(bool(s['attempted']) and not s['start_duplicate'] for s in starts),
        genuine_completed_starts=sum(bool(s['completed']) and not s['start_duplicate'] for s in starts),
        actual_perturbation_edits=sum(s['perturbations'] for s in starts),accepted_descent_edits=row['strict_steps'])

def attempt_checks(events):
    """Validate availability and accounting, never predict internal performance.

    All raw counters remain literal. In particular, unavailable preparation or
    search fields do not become measured zeros, and search retention is not a
    committed locus. Component W is observed inside the native ledger, never
    added to it; no disjoint-component sum equation is assumed.
    """
    records=[r for r in events if r['phase']=='attempt']
    for row in records:
        assert set(row)==set(ATTEMPT_FIELDS)|{'phase','origin','label','call'}
        assert all(type(row[k]) is int and 0<=row[k]<(1<<64) for k in ATTEMPT_FIELDS)
        assert all(row[k] in (0,1) for k in ATTEMPT_FLAGS)
        assert row['attempt_phase']<len(ATTEMPT_PHASES) and row['search_outcome']<len(ATTEMPT_OUTCOMES) and row['search_stop']<len(ATTEMPT_SEARCH_STOPS)
        assert all(row[k]<len(ERROR_CODES) for k in ('source_error','search_error','failure_code'))
        assert row['work_before_spent']<=row['work_after_spent']
        delta=row['work_after_spent']-row['work_before_spent']
        assert all(row[k]<=delta for k in ('source_work','context_work','preparation_work','search_work'))
        assert row['starts_finished']<=row['starts_attempted'] and row['start_duplicates']<=row['starts_attempted']
        assert row['sweeps_completed']<=row['sweeps_attempted'] and row['selected_endpoints']<=row['local_endpoints']
        if row['profile_complete']:assert row['classes']==row['active_classes']+row['invariant_classes']
        if not row['present']:assert not any(row[k] for k in ATTEMPT_FIELDS)
        if row['origin']=='inspect' and row['label'] in ('initialized','restored','prepared'):
            assert row['call']==0 and not row['present']
    initial_label='initialized' if any(r['phase']=='initialize' for r in events) else 'restored'
    for label in (initial_label,'prepared'):
        initial=[r for r in records if r['origin']=='inspect' and r['label']==label]
        assert len(initial)==1 and not initial[0]['present']
    for state in (r for r in events if r['phase']=='state'):
        passive=[r for r in records if r['origin']=='inspect' and r['label']==state['label']]
        assert len(passive)==1 and passive[0]['work_after_spent']<=state['W']
    advances=[r for r in events if r['phase']=='advance'];reports=[]
    assert [r['call'] for r in advances]==list(range(1,len(advances)+1))
    assert len([r for r in records if r['origin']=='advance_return'])==len(advances)
    assert len([r for r in records if r['label']=='after_advance'])==len(advances)
    for call in advances:
        returned=[r for r in records if r['origin']=='advance_return' and r['call']==call['call']]
        inspected=[r for r in records if r['origin']=='inspect' and r['label']=='after_advance' and r['call']==call['call']]
        assert len(returned)==len(inspected)==1
        raw={k:returned[0][k] for k in ATTEMPT_FIELDS}
        assert raw=={k:inspected[0][k] for k in ATTEMPT_FIELDS}
        if raw['present']:
            assert call['before_W']<=raw['work_before_spent']<=raw['work_after_spent']<=call['W']
            assert bool(raw['committed'])==(call['loci']>call['before_loci'])
        else:assert call['loci']==call['before_loci']
        reports.append(dict(call=call['call'],raw=raw,outer_advance=call,passive_inspect_equal=True,
            attempt_phase_name=ATTEMPT_PHASES[raw['attempt_phase']],search_outcome_name=ATTEMPT_OUTCOMES[raw['search_outcome']],
            search_stop_name=ATTEMPT_SEARCH_STOPS[raw['search_stop']],source_error_name=ERROR_CODES[raw['source_error']],
            search_error_name=ERROR_CODES[raw['search_error']],outer_failure_name=ERROR_CODES[raw['failure_code']],
            availability=dict(present=bool(raw['present']),selected_member_count=bool(raw['selected']),
                context_complete=bool(raw['context_complete']),preparation_complete=bool(raw['preparation_complete']),
                complete_profile_partition=bool(raw['profile_complete']),search_entered=bool(raw['search_entered']),
                search_returned=bool(raw['search_returned'])),
            unavailable_zero_is_not_known_zero=True,search_retention_is_not_commit=True,component_work_is_not_additional_debit=True))
    return reports

def ledger(events,previous,grant):
    starting=any(r['phase']=='admission' for r in events)
    if starting:
        admission=one(events,'admission');P=0
        entered=[r for r in events if r['phase']=='input_phase']
        entries=[r for r in events if r['phase']=='input_enter'];assert len(entries)==len(entered)
        assert [r['operation'] for r in entered]==['open','load_native','finalize_graph','initialize_checkpoint','fresh_score']
        for entry,row in zip(entries,entered):
            assert entry['operation']==row['operation'] and entry['charged_P']==1 and entry['P']==P+1
            assert row['okay'] and row['entered_P']==1 and row['inner_work']>=0
            P+=1+row['inner_work'];assert row['P']==P
        cost=one(events,'input_cost_final');assert cost['input_P']==P==admission['initial_P']
        clade=one(events,'native_clade');assert clade['finalized'] and clade['work']<=clade['limit']==grant['native_clade_limit']
        assert cost['geometry_W']==admission['initial_W'] and admission['old_checkpoint_imported']==admission['old_language_union']==0
        initialized=one(events,'initialize');assert initialized['okay'] and initialized['P']==P
        W=initialized['W'];assert W==admission['initial_W']+initialized['reported_work']<=grant['W_limit']
    else:
        W,P=previous['header'][10],previous['header'][12]
        restored=one(events,'restore');assert restored['restored'] and restored['completed'] and restored['extra_P']==restored['work']
        P+=restored['work'];assert (restored['W'],restored['P'])==(W,P)
    for row in events:
        if row['phase']=='advance':
            assert (row['before_W'],row['before_P'])==(W,P)
            W+=row['reported_work'];assert (row['W'],row['P'])==(W,P)
        elif row['phase']=='checkpoint':
            assert row['completed'] and row['published'] and row['source_fresh'] and row['reload_fresh']
            assert row['source_work']+row['reload_work']<=row['work']
            P+=row['work'];assert (row['W'],row['P'])==(W,P)
    assert W<=grant['W_limit'] and P<=grant['P_limit']
    final=[r for r in events if r['phase']=='state' and r['label']=='final'];assert len(final)==1
    assert (final[0]['W'],final[0]['P'])==(W,P)
    for row in events:
        if row['phase'] in ('budget','destroyed_budget'):
            assert row['limit']==grant['role_caps'][ROLES.index(row['role'])]
            assert 0<=row['scratch']<=row['current']<=row['peak']<=row['limit'] and row['scratch_peak']<=row['peak']
            if row['phase']=='destroyed_budget':assert not row['current']
        if row['phase']=='provider' and (row['role'].startswith('cp_') or row['role'].startswith('restore_')):assert not row['current']
        if row['phase']=='persistence_components' and row['operation']=='checkpoint':assert row['source_reused']==0
    assert one(events,'destroyed')['providers_zero']==1
    return dict(W=W,P=P,initial_input_P=(admission['initial_P'] if starting else 0),initial_geometry_W=(admission['initial_W'] if starting else 0),attempts=attempt_checks(events))

def prefix_rows(path):
    text=Path(path).read_text() if Path(path).exists() else ''
    lines=text.splitlines()
    if text and not text.endswith('\n'):lines=lines[:-1]
    return [json.loads(line) for line in lines if line.startswith('{')]

def measured_call(base,old,held,adapter,mode,source,directory,count,grant,previous,side,forward,remaining):
    """Reuse completed wait4 runner and its separate host admission checker.

    At a native wait boundary no optimization runs while full original-mask
    and separate four-state qualification executes. It is a measured oracle
    scope, never disguised as native W/P or uncharged native verification.
    """
    started=time.monotonic();source_pin=held.pin(source);checker=os.fork()
    if checker==0:
        def interrupt(signum,frame):raise RuntimeError('native stopped before boundary gate')
        signal.signal(signal.SIGTERM,interrupt);status=1;checks=[];qualified=[]
        label='prepared'
        try:
            while not (directory/(label+'.ready')).exists():remaining();time.sleep(.1)
            events=prefix_rows(directory/'native.stdout')
            if mode=='start':
                admission=one(events,'admission');initialized=one(events,'initialize')
                assert initialized['okay'] and initialized['P']==admission['initial_P']<=grant['P_limit']
                assert initialized['W']==admission['initial_W']+initialized['reported_work']<=grant['W_limit']
            prepared_file='prepared.local' if count else 'final.local'
            prepared=archive(directory/prepared_file,old,grant,directory/'prepared.pb')
            domain=base.metadata(events,held);assert one(events,'policy')==grant['policy']
            attempt_checks(events)
            if mode=='start':
                assert prepared['epoch'][30]==0 and prepared['epoch'][7]==grant['seed']
                assert prepared['header'][7:9]==(59883,2)
                input_binding=prepared_input(INPUT,directory/'prepared.pb',domain,directory,old,held,remaining)
                binding=initial_geometry(events,prepared,base,old,held)
            else:preserved(previous,prepared);binding=base.bind_whole(prepared,old,held);input_binding=None
            if side=='science2':assert held.same_bytes(directory/prepared_file,forward/prepared_file)
            write(directory/'prepared-gate.json',dict(status='NATIVE_CURRENT_MODERATE_POLICY_FULL_ORDERED_STATE_BOUND',binding=binding,input_binding=input_binding,
                W=prepared['header'][10],P=prepared['header'][12],loci=prepared['epoch'][30],normal_extra_P=0))
            remaining();(directory/'allow-prepared').touch(exist_ok=False);prior=prepared;attempt=1
            while count and attempt<=count:
                label=f'boundary-{attempt:03d}'
                while not (directory/(label+'.ready')).exists():
                    current_events=prefix_rows(directory/'native.stdout')
                    if any(r['phase']=='phase_complete' for r in current_events):break
                    remaining();time.sleep(.1)
                if not (directory/(label+'.ready')).exists():break
                events=prefix_rows(directory/'native.stdout');snapshot=[r for r in events if r['phase']=='snapshot'][-1]
                file=directory/snapshot['file'];current=archive(file,old,grant,directory/(label+'.pb'))
                attempts=attempt_checks(events);observed=locus_check(events,prior,current,old);binding=base.bind_whole(current,old,held)
                native=[r for r in events if r['phase']=='checkpoint'][-1]
                assert (native['source_TOTAL'],native['source_UA'])==current['header'][7:9]==(native['reload_TOTAL'],native['reload_UA'])
                if side=='science2':assert held.same_bytes(file,forward/snapshot['file'])
                gain=current['header'][7]<prior['header'][7]
                if gain and side=='science1':
                    report=old.qualify(held,directory/(label+'.pb'),directory,label+'-gain',current['header'][7:9],domain,remaining,native)
                    qualified.append(report)
                checks.append(dict(file=snapshot['file'],loci=current['epoch'][30],W=current['header'][10],P=current['header'][12],gain=gain,
                    observed=observed,attempt_diagnostics=attempts[-1],binding=binding,whole_sha256=hashlib.sha256(current['whole']).hexdigest()))
                write(directory/(label+'-gate.json'),dict(status='CURRENT_NATIVE_BOUNDARY_CHECKED',qualification=(qualified[-1] if gain and side=='science1' else None),observed=observed))
                remaining();(directory/('allow-'+label)).touch(exist_ok=False);prior=current;attempt+=1
            write(directory/'checker-result.json',dict(status='PASS',boundaries=checks,qualifications=qualified))
            status=0
        except BaseException as exc:
            (directory/('refuse-'+label)).touch(exist_ok=False)
            write(directory/'checker-failure.json',dict(error=repr(exc),last_gate=label,actual_checks=checks,actual_qualifications=qualified,no_retry=True))
        finally:
            write(directory/'checker-exit.json',dict(status=status,seconds=time.monotonic()-started));os._exit(status)
    argv=[adapter,mode,source,directory,grant['W_limit'],grant['P_limit'],grant['seed'],count,grant['native_clade_limit'],*grant['role_caps']]
    error=None;result=None
    try:result=held.run(directory,'native',argv,remaining())
    except BaseException as exc:error=exc
    finally:
        if error is not None:
            try:os.kill(checker,signal.SIGTERM)
            except ProcessLookupError:pass
        _,status,usage=os.wait4(checker,0)
        write(directory/'checker.measurement.json',dict(exit_code=os.waitstatus_to_exitcode(status),wall_seconds=time.monotonic()-started,
            user_seconds=usage.ru_utime,system_seconds=usage.ru_stime,peak_rss_kib=usage.ru_maxrss,process_drained=True,
            scope='host structural gates and separately executed original-mask/four-state qualifiers'))
    if error is not None:raise error
    assert os.waitstatus_to_exitcode(status)==0
    assert held.pin(source)==source_pin
    return (*result,read(directory/'checker-result.json'))

def failure(directory,source,exc,calibration=False):
    events=[]
    path=directory/'native.stdout'
    if path.exists():
        for line in path.read_text().splitlines():
            if line.startswith('{'):
                try:events.append(json.loads(line))
                except json.JSONDecodeError:pass
    known=[r for r in events if r.get('phase') in ('input_enter','input_phase','input_cancelled','input_metrics','native_clade','input_cost_final','admission','initialize','advance','attempt','uncommitted_attempt','state','checkpoint','persistence_components','restore')]
    write(directory/'failure.json',dict(status='STOP_PRESERVE_ACTUAL_PREFIX_NO_RETRY_OR_REFILL',error=repr(exc),source=str(source),last_reported_costs=known,
        unknown_unreported_prefix=not any(r.get('phase')=='destroyed' for r in events),native_frozen_ELF_source_raw_preserved=True,
        last_available_checkpoints=[p.name for p in directory.glob('*.local')],qualified_progress_credit=False,
        calibration_only=calibration,campaign_credit=False,scientific_retention_qualification=False,control_completed=False))

def calibration_only(root,args,grant,base,old,held,input_pins,remaining,started):
    """One explicitly granted fresh start child; diagnostic measurement only."""
    directory=root/'calibration'/'start';directory.mkdir(parents=True,exist_ok=False)
    try:
        events,measurement,checked=measured_call(base,old,held,args.adapter,'start',INPUT,directory,1,grant,None,'calibration',None,remaining)
        actual=ledger(events,None,grant);current=archive(directory/'final.local',old,grant,directory/'final.pb')
        assert (current['header'][10],current['header'][12])==(actual['W'],actual['P'])
        complete=one(events,'phase_complete');assert complete['requested_loci']==1
        assert not complete['query_calls'] and not complete['old_history_credit']
        assert len([r for r in events if r['phase']=='advance'])==len(actual['attempts'])==1
        assert len(checked['boundaries'])==1 and not checked['qualifications']
        binding=base.bind_whole(current,old,held);domain=base.metadata(events,held)
        native=[r for r in events if r['phase']=='checkpoint'][-1]
        # Always execute the completed original-mask and separate four-state
        # qualifier on this final payload, even if it equals the prepared PB.
        qualification=old.qualify(held,directory/'final.pb',directory,'calibration-final-full-domain',current['header'][7:9],domain,remaining,native)
        assert held.pin(directory/'final.pb')==qualification['payload']
        assert all(held.pin(pin['path'])==pin for pin in input_pins);remaining()
        held.write(root/'result.json',dict(status='CALIBRATION_ONLY_FINAL_PAYLOAD_CHECKED',calibration_only=True,
            campaign_credit=False,scientific_retention_qualification=False,control_completed=False,
            matched_control_claim=False,fresh_process_restore_claim=False,useful_moderate_retention=False,
            experiment_native_children=1,native_schedule=[['start',1]],requested_loci=1,new_experiment=True,
            TOTAL=current['header'][7],UA=current['header'][8],W=actual['W'],P=actual['P'],loci=current['epoch'][30],
            RNG=current['epoch'][7],values=current['header'][35],bounded_stop=complete['bounded_stop'],
            ledger=actual,attempt_diagnostics=actual['attempts'],measurement=measurement,checker_measurement=read(directory/'checker.measurement.json'),
            current_whole_binding=binding,checker=checked,final_payload=held.pin(directory/'final.pb'),
            final_checkpoint=held.pin(directory/'final.local'),native_stdout=held.pin(directory/'native.stdout'),
            native_stderr=held.pin(directory/'native.stderr'),final_payload_check=qualification,
            final_payload_check_actually_executed=True,same_window_payload_alias=False,
            old_checkpoint_imported=False,old_language_union_claim=False,old_history_credit=False,
            query_credit=0,control_credit=0,starts_complete_assumed=False,sweeps_complete_assumed=False,
            elapsed_seconds=time.monotonic()-started,shared_window_seconds=grant['window_seconds']))
    except BaseException as exc:failure(directory,INPUT,exc,calibration=True);raise

def committed(expected):
    repo=Path(subprocess.check_output(['git','-C',str(HERE),'rev-parse','--show-toplevel'],text=True).strip())
    assert subprocess.check_output(['git','-C',str(repo),'rev-parse','HEAD'],text=True).strip()==expected
    paths=[HERE/name for name in ('adapter372.cpp','run_science372.py','README.md','helper-pins.json','proposed-CMake.cmake')]
    for path in paths:assert subprocess.check_output(['git','-C',str(repo),'cat-file','blob',expected+':'+path.relative_to(repo).as_posix()])==path.read_bytes()
    return dict(commit=expected,files=[str(p) for p in paths])

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--root',type=Path,required=True);parser.add_argument('--adapter',type=Path,required=True)
    parser.add_argument('--grant',type=Path,required=True);parser.add_argument('--originals-commit',required=True)
    parser.add_argument('--closed371',type=Path,required=True);parser.add_argument('--closed369',type=Path,required=True)
    parser.add_argument('--compile-record',type=Path,required=True);parser.add_argument('--link-record',type=Path,required=True)
    parser.add_argument('--calibration-only',action='store_true',help='Requires Root calibration_only=true grant; one fresh start child requesting one locus, diagnostic credit only')
    args=parser.parse_args();started=time.monotonic();grant=read(args.grant);root=args.root.resolve();pins=read(HERE/'helper-pins.json')
    assert not sys.flags.optimize and grant['authorized_by']=='Root' and grant['scope']=='NEW_MODERATE_EXPERIMENT_PREFIX_FRESH_CONTINUATION_AND_LITERAL_REPLAY'
    assert grant['root']==str(root) and grant['originals_commit']==args.originals_commit
    assert type(grant.get('calibration_only',False)) is bool and args.calibration_only==grant.get('calibration_only',False)
    assert grant['native_builds_and_checkpoint_drained'] and grant['exclusive_native_reservation']
    assert 0<grant['window_seconds']<=3600 and 0<grant['W_limit']<=LIMIT and 0<grant['P_limit']<=LIMIT
    assert 0<grant['native_clade_limit']<=LIMIT and 0<=grant['seed']<(1<<64)
    assert len(grant['role_caps'])==8 and all(0<c<=48<<30 for c in grant['role_caps'])
    assert sum(grant['role_caps'])+75*(1<<28)<=48<<30
    assert 1<=grant['prefix_A']<=16 and 1<=grant['prefix_B']<=16 and grant['prefix_A']+grant['prefix_B']<=16
    if args.calibration_only:assert grant['prefix_A']==1
    assert args.adapter.is_absolute() and str(args.adapter)==grant['frozen_adapter_path'] and sha(args.adapter)==grant['adapter_sha256']
    assert sha(E/'all-four-source-first.json')==GATE_SHA and sha(E/'App372-public-wire-contract.txt')==WIRE_SHA
    attempt_gate=E/'App-attempt-source-first.json';attempt_header=HERE.parents[1]/'include/ogi_phylo/rs_local_contributors.hpp'
    assert sha(attempt_gate)==ATTEMPT_GATE_SHA==pins['attempt_diagnostics']['source_first_sha256']
    assert sha(attempt_header)==pins['public_headers']['rs_local_contributors.hpp']
    assert sha(HERE.parent/'science371/adapter371.cpp')==pins['completed_native_formatters']['sha256']
    assert sha(HERE.parent/'science371/helper-pins.json')==pins['completed_science371_helper_pins_sha256']
    assert sha(args.closed369)==pins['completed_closed369_host_sha256']
    assert sha(INPUT)==PB_SHA;originals=committed(args.originals_commit)
    base=completed(args.closed371,pins['science371_host_sha256'],'completed_science371')
    closed,old,held=base.helpers(args.closed369)
    root.mkdir(parents=True,exist_ok=False)
    input_pins=[held.pin(p) for p in (INPUT,args.grant,args.adapter,args.closed371,args.closed369,args.compile_record,args.link_record,E/'all-four-source-first.json',E/'App372-public-wire-contract.txt',attempt_gate,attempt_header)]
    held.write(root/'admission.json',dict(grant=grant,originals=originals,pins=input_pins,new_experiment=True,
        old_history='C339 local CP c53e1eaa; W572710195322/P403090739059/RNG5453499955178905265/loci16/values577 immutable history only',old_checkpoint_imported=False,old_language_union_claim=False,calibration_only=args.calibration_only))
    def remaining():
        result=grant['window_seconds']-(time.monotonic()-started)
        assert result>0,'shared reservation expired; preserve actual prefix and stop'
        return result
    if args.calibration_only:
        calibration_only(root,args,grant,base,old,held,input_pins,remaining,started);return
    forwards={};forward_plan=[];qualifications=[];observed=[];final_qualification=None;final_binding=None
    for side in ('science1','science2'):
        previous=None;source=INPUT;plans=[('start',grant['prefix_A'])] if side=='science1' else list(forward_plan)
        index=0
        while index<len(plans):
            mode,count=plans[index];directory=root/side/mode;directory.mkdir(parents=True,exist_ok=False)
            before=previous;forward=forwards.get(mode)
            try:
                events,measurement,checked=measured_call(base,old,held,args.adapter,mode,source,directory,count,grant,before,side,forward,remaining)
                actual=ledger(events,before,grant);current=archive(directory/'final.local',old,grant,directory/'final.pb')
                assert (current['header'][10],current['header'][12])==(actual['W'],actual['P'])
                binding=base.bind_whole(current,old,held);domain=base.metadata(events,held);complete=one(events,'phase_complete')
                assert not complete['query_calls'] and not complete['old_history_credit']
                if side=='science1':
                    forwards[mode]=directory;forward_plan.append((mode,count));qualifications.extend(checked['qualifications']);observed.extend(c['observed'] for c in checked['boundaries'] if c['observed'] is not None)
                    if mode=='start':plans.append(('restore',0) if complete['bounded_stop'] else ('continue',grant['prefix_B']))
                    elif mode=='continue':plans.append(('restore',0))
                else:
                    expected=rows(forward/'native.stdout');assert events==expected
                    assert held.same_bytes(directory/'final.local',forward/'final.local') and held.same_bytes(directory/'final.pb',forward/'final.pb')
                if mode=='restore' and side=='science1':
                    digest=sha(directory/'final.pb');matching=[q for q in qualifications if q['payload']['sha256']==digest]
                    native=[r for r in events if r['phase']=='checkpoint'][-1]
                    if matching:
                        final_qualification=matching[-1]
                        assert held.pin(final_qualification['payload']['path'])==final_qualification['payload']
                        assert held.same_bytes(directory/'final.pb',final_qualification['payload']['path'])
                    else:
                        final_qualification=old.qualify(held,directory/'final.pb',directory,'final-full-domain',current['header'][7:9],domain,remaining,native)
                        qualifications.append(final_qualification)
                    final_binding=dict(final_payload=held.pin(directory/'final.pb'),qualified_payload=final_qualification['payload'],same_window_byte_identical_alias=bool(matching),native_fresh_source_reload=native)
                held.write(directory/'result.json',dict(status='MODERATE_NATIVE_BOUNDARY_CHECKED',measurement=measurement,ledger=actual,
                    completed_loci=current['epoch'][30],bounded_stop=complete['bounded_stop'],current_whole_binding=binding,
                    checker=checked,control_credit=0,query_credit=0))
                previous=current;source=directory/'final.local';remaining();index+=1
            except BaseException as exc:failure(directory,source,exc);raise
    assert all(held.pin(p['path'])==p for p in input_pins);remaining()
    final=archive(root/'science1/restore/final.local',old,grant)
    initial=archive(root/'science1/start/prepared.local',old,grant)
    retained=old.contexts(final['language'])-old.contexts(initial['language'])
    useful=bool(retained) and any(x['row']['member_count']>100 and x['row']['new_contexts']>0 and x['independent_new_exact_contexts']>0 and x['row']['selected_endpoints']>0 and x['row']['patterns_prepared'] for x in observed)
    held.write(root/'result.json',dict(status='MODERATE_PILOT_FULL_DOMAIN_QUALIFIED' if useful else 'QUALIFIED_FRONTIER_NO_MODERATE_RETENTION_CREDIT',
        TOTAL=final['header'][7],UA=final['header'][8],W=final['header'][10],P=final['header'][12],loci=final['epoch'][30],RNG=final['epoch'][7],values=final['header'][35],
        native_schedule=forward_plan,CONTROL_same_schedule=True,CONTROL_credit=0,new_experiment=True,old577_union_claim=False,
        useful_moderate_retention=useful,currently_retained_new_exact_contexts=len(retained),retained_parts=len({v[0] for v in retained}),actual_loci=observed,final_qualification=final_qualification,final_qualification_binding=final_binding,
        actual_independent_payload_qualifications=len(qualifications),initial_TOTAL=59883,initial_UA=2,target=59699,gap=max(0,final['header'][7]-59699),
        acquisition_gain=59883-final['header'][7],old_historical_W=572710195322,old_historical_P=403090739059,
        forced_gain=False,global_optimum_claim=False,starts_complete_assumed=False,sweeps_complete_assumed=False,
        elapsed_seconds=time.monotonic()-started,shared_window_seconds=grant['window_seconds'],campaign_credit=False))

if __name__=='__main__':main()
