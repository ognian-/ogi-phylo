#!/usr/bin/env python3
"""Root-only OBSERVER revalidation of one completed paid Science380 attempt.

No adapter, process launch, optimizer, tree scorer or original MAT/ref/ELF read.
This consumes preserved actual execution evidence; it does not rerun science.
"""
import argparse
import collections
import csv
import hashlib
import importlib.util
import json
from pathlib import Path
import resource
import sys
import traceback
sys.dont_write_bytecode=True
HERE=Path(__file__).resolve().parent
ATTEMPT=Path('/home/ogi-agent/github/ogi-phylo-results/campaign348-larch380.hdjt91hh/science380-prepared1')
PREVIOUS=ATTEMPT.parent/'science380-acquire2/result.json'
ORIGINAL_GRANT=ATTEMPT.parent/'science380-prepared1-Root-grant.json'
RELATIVE=(
 'admission.json','failure.json','host-stop-918407.json',
 'stage/input-state.json','stage/request.json','stage/request.tokens',
 'stage/native.stdout','stage/native.stderr','stage/native-measurement.json','stage/restored-check.json',
 'stage/restored.ready','stage/allow-restored','stage/final.ready','stage/allow-final',
 'stage/final.local','stage/final.pb','stage/final-qualification.json','stage/final.sites.tsv','stage/final.weighted.tsv',
 'stage/final-original-observations.measurement.json','stage/final-original-observations.stdout','stage/final-original-observations.stderr',
 'stage/final-independent-fourstate.measurement.json','stage/final-independent-fourstate.stdout','stage/final-independent-fourstate.stderr')


def module(name,path):
    spec=importlib.util.spec_from_file_location(name,path);value=importlib.util.module_from_spec(spec);spec.loader.exec_module(value);return value


def objects(path):
    value=json.loads(Path(path).read_text());assert isinstance(value,dict)
    return value


def receipt_vectors(events,sites,weighted,qualification):
    """Check preserved full vectors/mapping arithmetic; no tree DP is run."""
    p=[x for x in events if x['phase']=='patterns'];assert len(p)==1;p=p[0]
    assert (p['leaves'],p['sites'],len(p['classes']),len(p['site_classes']))==(33039,29903,14966,29903)
    mapping=p['site_classes'];counts=collections.Counter(mapping);assert set(counts)==set(range(14966))
    for i,(representative,weight,reference) in enumerate(p['classes']):
        assert 1<=representative<=29903 and counts[i]==weight>0 and 0<=reference<4 and mapping[representative-1]==i
    with Path(sites).open(newline='') as stream:
        table=csv.DictReader(stream,delimiter='\t')
        assert table.fieldnames==['site','reference','inside_A','inside_C','inside_G','inside_T','total','ua']
        rows=list(table)
    assert len(rows)==29903
    vectors=[];first={};total=ua=0
    for site,row in enumerate(rows,1):
        assert int(row['site'])==site
        ref='ACGT'.index(row['reference']);inside=tuple(int(row[k]) for k in ('inside_A','inside_C','inside_G','inside_T'))
        assert min(inside)>=0
        unit=int(row['total']);edge=int(row['ua'])
        assert unit==min(value+(state!=ref) for state,value in enumerate(inside)) and edge==unit-min(inside) and edge in (0,1)
        cls=mapping[site-1];assert p['classes'][cls][2]==ref
        record=(inside,unit,edge,ref)
        if cls in first:assert record==first[cls]
        else:first[cls]=record
        vectors.append(record);total+=unit;ua+=edge
    with Path(weighted).open(newline='') as stream:
        table=csv.DictReader(stream,delimiter='\t')
        assert table.fieldnames==['class','representative_site','weight','inside_A','inside_C','inside_G','inside_T','unit_total','unit_ua','weighted_total','weighted_ua']
        classes=list(table)
    assert len(classes)==14966
    weighted_total=weighted_ua=0
    for cls,row in enumerate(classes):
        representative,weight,reference=p['classes'][cls];inside,unit,edge,ref=vectors[representative-1]
        assert (int(row['class']),int(row['representative_site']),int(row['weight']))==(cls,representative,weight)
        assert tuple(int(row[k]) for k in ('inside_A','inside_C','inside_G','inside_T'))==inside
        assert (int(row['unit_total']),int(row['unit_ua']))==(unit,edge)
        assert (int(row['weighted_total']),int(row['weighted_ua']))==(unit*weight,edge*weight)
        weighted_total+=unit*weight;weighted_ua+=edge*weight
    assert (total,ua)==(weighted_total,weighted_ua)==(59863,2)
    assert qualification['mapped']==dict(total=total,ua=ua,sites=29903,classes=14966,weighted_scope='actual production class/site mapping; four-state oracle scores every coordinate independently')
    return dict(site_rows=29903,class_rows=14966,actual_weights_sum=sum(counts.values()),TOTAL=total,UA=ua,
        full_preserved_vectors_rechecked=True,tree_DP_or_scoring_rerun=False,scope='preserved site/inside-vector/reference/actual class mapping and unit/weighted arithmetic only')


def verify_execution_receipts(h,c,p,g,events,final):
    artifact=g['artifacts'];qual=h.read(artifact['stage/final-qualification.json']['path'])
    cp=h.verify(artifact['stage/final.local']);pb=h.verify(artifact['stage/final.pb'])
    assert qual['payload']==pb and qual['vector']==h.verify(artifact['stage/final.sites.tsv'])
    assert qual['P_charged_current_native_reload']==c.one(events,'checkpoint')
    outputs={}
    for label,field in (('original-observations','original_observations'),('independent-fourstate','independent_fourstate')):
        measurement=h.read(artifact['stage/final-'+label+'.measurement.json']['path'])
        assert measurement==qual[field] and measurement['exit_code']==0 and not measurement['hard_timeout'] and measurement['process_group_drained']
        assert measurement['wall_seconds']>0 and measurement['user_seconds']>0 and measurement['peak_rss_kib']>0
        assert measurement['stdout']==h.verify(artifact['stage/final-'+label+'.stdout'])
        assert measurement['stderr']==h.verify(artifact['stage/final-'+label+'.stderr']) and measurement['stderr']['bytes']==0
        outputs[label]=objects(measurement['stdout']['path'])
    audit=outputs['original-observations'];score=outputs['independent-fourstate']
    assert audit['status']=='PASS' and len(audit['outputs'])==1
    observed=audit['outputs'][0];assert observed['path']==pb['path'] and observed['exact_sparse_rows_equal']
    assert (observed['leaves'],observed['reference_sites'],observed['implied_leaf_site_masks'])==(33039,29903,987965217)
    assert score==qual['score'] and score['status']=='PASS' and score['method']=='independent_four_state_sankoff_raw_allele_masks'
    assert (score['nodes'],score['edges'],score['leaves'],score['sites'],score['allowed_masks'])==(66078,66077,33039,29903,987965217)
    assert score['input_bytes']==pb['bytes'] and score['full_name_bytes']>0 and len(score['mask_histogram'])==16 and score['mask_histogram'][0]==0 and sum(score['mask_histogram'])==987965217
    assert (score['total'],score['ua'])==tuple(final['header'][7:9])==(59863,2)
    assert score['objective']=='free internal labels, reference fixed above one UA edge counted once'
    assert score['ua_convention']=='reference closure increment over minimum inside score; inside-optimal root preferred in TOTAL ties'
    assert qual['original_observations']['argv'][3:]==[p['original_observation_helper']['path'],p['original_MAT']['path'],p['reference']['path'],pb['path']]
    assert qual['independent_fourstate']['argv']==[p['sankoff366']['path'],pb['path'],qual['vector']['path']]
    assert qual['original_audit']['path']==p['original_MAT']['path'] and qual['original_audit']['records']==44955 and qual['original_audit']['unique_mutation_coordinates_per_record']
    assert qual['candidate_audit']['path']==pb['path'] and qual['candidate_audit']['records']==66077 and qual['candidate_audit']['unique_mutation_coordinates_per_record']
    # These are recorded execution identities, checked as metadata only. No
    # original MAT/ref/helper/scorer executable is opened or executed here.
    assert g['recorded_oracle_closure']==dict(original_MAT=p['original_MAT'],reference=p['reference'],observation_helper=p['original_observation_helper'],four_state_scorer=p['sankoff366'])
    vector=receipt_vectors(events,artifact['stage/final.sites.tsv']['path'],artifact['stage/final.weighted.tsv']['path'],qual)
    return qual,vector


def revalidate(args):
    assert not sys.flags.optimize
    h=module('science380_v5_observer_host',HERE/'run_science380.py');c=module('science380_v5_observer_checker',HERE/'check_science380.py')
    g=h.read(args.grant);assert g['authorized_by']=='Root' and g['scope']=='SCIENCE380_REVALIDATE_PREPARED1_SAME_PAID_ATTEMPT'
    assert g['root']==str(args.root.resolve()) and g['attempt']==str(ATTEMPT)
    assert g['observer_failure_classification']=='unsupported_prepared_start_extent_assertion'
    assert g['same_paid_attempt'] and g['no_native_rerun'] and g['no_new_physical_cost'] and g['reclassify_not_repeat_cost']
    assert g['native_status']==0 and g['native_pid']==918408 and (g['expected_TOTAL'],g['expected_UA'],g['expected_target_members'])==(59863,2,1167)
    out=args.root.resolve();assert out!=ATTEMPT and ATTEMPT not in out.parents and HERE not in out.parents and out!=HERE
    out.mkdir(parents=True,exist_ok=False)
    verified=[]
    try:
        h.manifest();p=h.read(HERE/'pins.json')
        # Recheck the inherited public/CLOSED support and Source-first hash,
        # without following the gate body or any oracle/ELF/producer pointer.
        verified += [h.verify(x) for x in p['public_reads']+p['closed_text_dependencies']+p['public_peer_findings']+[p['v1_original_manifest'],p['v2_original_manifest'],p['v3_original_manifest'],p['source_first']]]
        assert g['v5_manifest']['path']==str(HERE/'SOURCE-MANIFEST.sha256');verified.append(h.verify(g['v5_manifest']))
        assert g['v4_manifest']==p['v4_original_manifest'];verified.append(h.verify(g['v4_manifest']))
        assert set(g['artifacts'])==set(RELATIVE)
        for relative,item in g['artifacts'].items():
            assert item['path']==str(ATTEMPT/relative);verified.append(h.verify(item))
        assert g['original_grant']['path']==str(ORIGINAL_GRANT);verified.append(h.verify(g['original_grant']))
        assert g['previous_result']['path']==str(PREVIOUS);verified.append(h.verify(g['previous_result']))
        verified += [h.verify(g['journal']),h.verify(g['log'])]
        normal=h.read(g['original_grant']['path']);previous=h.read(g['previous_result']['path'])
        assert normal['root']==str(ATTEMPT) and normal['phase']=='work' and normal['request']['mode']=='work' and normal['request']['operation']=='prepared'
        assert normal['original_manifest']==g['v4_manifest'] and normal['previous_stage']==g['previous_result']
        assert previous['status']=='SCIENCE380_PHASE_QUALIFIED' and previous['original_revision']==4 and previous['phase']=='work'
        assert previous['workflow_history'][-1]['request']['operation']=='acquire'
        assert previous['all_native_physical_W']==h.PRIOR_W+previous['campaign_new_physical_W'] and previous['all_native_physical_P']==h.PRIOR_P+previous['campaign_new_physical_P']
        assert normal['domain']==previous['domain'] and normal['source_first']==previous['source_first']==p['source_first']
        assert g['previous_checkpoint']==normal['parent']==previous['final_archive'];verified.append(h.verify(g['previous_checkpoint']))
        # The source CP is opened only under this explicit recovery-grant pin.
        # No other predecessor artifact pointer is followed.
        admission=h.read(g['artifacts']['admission.json']['path']);failure=h.read(g['artifacts']['failure.json']['path']);stop=h.read(g['artifacts']['host-stop-918407.json']['path'])
        assert admission['grant']==failure['grant']==g['original_grant']
        assert normal['prior_physical_once']==previous['prior_physical_once']==admission['prior_physical_once']==dict(W=h.PRIOR_W,P=h.PRIOR_P)
        assert failure['status']=='STOP_PRESERVE_ALL_ACTUAL_NO_RETRY' and failure['error']=='AssertionError()' and not failure['completed_native_results'] and not failure['interrupted_unreturned_costs_are_unknown']
        assert "assert start['member_count']==len(exact_target)" in failure['traceback'] and 'native_call' in failure['traceback']
        assert stop['status']=='HOST_STOP_PRESERVE_ALL_ACTUAL' and stop['signal'] is None and stop['cleanup']['all_descendants_reaped'] and not stop['cleanup']['remaining']
        assert stop['failure_preserved'] and not stop['result_preserved'] and stop['no_retry_reset_refill']
        allowed={x['path']:x for x in g['artifacts'].values()}
        for item in stop['artifacts']:
            assert item['path'] in allowed and item==h.verify(allowed[item['path']])
        expected_original={x['path']:x for x in admission['original']}
        v4dir=Path(g['v4_manifest']['path']).parent
        for line in Path(g['v4_manifest']['path']).read_text().splitlines():
            digest,name=line.split('  ',1);path=v4dir/name
            assert path.name not in ('SOURCE-MANIFEST.sha256',) and h.sha(path)==digest
            assert expected_original[str(path)]==h.pin(path)
        for name in ('adapter380.cpp','transport379.hpp'):assert h.sha(HERE/name)==h.sha(v4dir/name)
        for key in ('adapter','compile_record','link_record'):
            # Recorded pin identity only: do not inspect an ELF/producer body.
            assert normal[key] in admission['pins']
        parser=next(x for x in p['closed_text_dependencies'] if x['path'].endswith('/tests/science368/run_science368.py'))
        assert g['parser_bindings']==dict(framing=parser,values=p['value_decoder'])
        verified += [h.verify(parser),h.verify(p['value_decoder'])]
        old=h.module('science380_revalidation_closed368_parser_only',parser['path'])
        decoder=h.module('science380_revalidation_closed377_values_only',p['value_decoder']['path'])
        # Only pure framed/word/member/canonical/value decoders are invoked.
        # closed_helpers/qualify/run/optimizers and original inputs stay unused.
        source=c.framed(g['previous_checkpoint']['path'],old,decoder)
        final=c.framed(g['artifacts']['stage/final.local']['path'],old,decoder)
        assert final['whole']==Path(g['artifacts']['stage/final.pb']['path']).read_bytes()
        assert source['header']==tuple(previous['results'][-1]['snapshots'][-1]['header'])
        assert len(source['whole'])==previous['final_payload']['bytes'] and hashlib.sha256(source['whole']).hexdigest()==previous['final_payload']['sha256']
        request=h.normalize(normal,source,c);assert request==h.read(g['artifacts']['stage/request.json']['path'])
        h.tokens(normal,source,request,out/'request.tokens.rechecked')
        assert (out/'request.tokens.rechecked').read_bytes()==Path(g['artifacts']['stage/request.tokens']['path']).read_bytes()
        inp=h.read(g['artifacts']['stage/input-state.json']['path'])
        assert inp==dict(source=g['previous_checkpoint'],W=source['header'][10],P=source['header'][12],mode='work',fresh=None)
        events=h.events(g['artifacts']['stage/native.stdout']['path']);measurement=h.read(g['artifacts']['stage/native-measurement.json']['path'])
        assert measurement['status']==0 and measurement['pid']==g['native_pid'] and measurement['process_drained'] and measurement['seconds']>0 and measurement['user_seconds']>0 and measurement['maxrss_kib']>0
        assert Path(g['artifacts']['stage/native.stderr']['path']).stat().st_size==0
        copied=failure['actual'][str(ATTEMPT/'stage')]
        assert copied['events']==events and copied['measurement']==measurement and g['artifacts']['stage/final.local'] in copied['archives']
        restored=c.one(events,'restore');native=c.one(events,'checkpoint');c.native_checkpoint(native,final)
        restored_check=h.read(g['artifacts']['stage/restored-check.json']['path'])
        assert restored_check['native']==restored and restored_check['state']==next(x for x in events if x['phase']=='state' and x['label']=='restored')
        assert restored['completed'] and restored['restored'] and restored['reload_fresh'] and not restored['cancelled'] and restored['extra_P']==restored['work']
        assert (restored['reload_TOTAL'],restored['reload_UA'])==source['header'][7:9]
        assert (restored['W'],restored['P'])==(source['header'][10],source['header'][12]+restored['work'])
        c.admitted_domain(final,normal['domain'],cold=False)
        paid=c.closing(events,source,final,request,normal)
        detail=c.prepared_details(events,source,final,request,normal['domain'],normal['role_caps'][5],g['native_pid'])
        assert detail['actual_target_members']==1167 and detail['changed_domain_target'] and detail['multiple_useful_same_context_quanta']
        assert detail['last']['published'] and detail['last']['adopted'] and final['header'][7]<source['header'][7]
        qualification,vectors=verify_execution_receipts(h,c,p,g,events,final)
        binding=dict(attempt=str(ATTEMPT),original_grant_sha256=g['original_grant']['sha256'],native_pid=g['native_pid'],native_stdout_sha256=g['artifacts']['stage/native.stdout']['sha256'],final_checkpoint_sha256=g['artifacts']['stage/final.local']['sha256'],previous_result_sha256=g['previous_result']['sha256'])
        attempt_id=hashlib.sha256(json.dumps(binding,sort_keys=True,separators=(',',':')).encode()).hexdigest()
        assert g['paid_attempt_id']==attempt_id
        snapshot=dict(label='final',archive=h.pin(g['artifacts']['stage/final.local']['path']),payload=h.pin(g['artifacts']['stage/final.pb']['path']),header=final['header'],qualification=qualification)
        item=dict(directory=str(ATTEMPT/'stage'),measurement=measurement,snapshots=[snapshot],final_archive=snapshot['archive'],final_payload=snapshot['payload'],paid=paid,
            TOTAL=final['header'][7],UA=final['header'][8],input_entries=source['header'][37],final_entries=final['header'][37],input_revision=source['value_header'][1],actual_domain=c.admitted_domain(final,normal['domain'],cold=False),details=detail,
            current_query_verified=bool(final['query'][31] and final['query'][17]==final['value_header'][1]),language_revision=final['value_header'][1],query_result_revision=final['query'][17],providers_zero=True,boundary_gate_complete=bool(c.one(events,'phase_complete')['boundary_gate_complete']))
        result=h.phase_result(normal,request,[item],previous,resource.getrusage(resource.RUSAGE_SELF).ru_maxrss)
        assert result['all_native_physical_W']==previous['all_native_physical_W']+paid['new_W'] and result['all_native_physical_P']==previous['all_native_physical_P']+paid['new_P']
        result['revalidation']=dict(kind='SAME_PAID_V4_NATIVE_ATTEMPT_OBSERVER_ONLY',paid_attempt_id=attempt_id,binding=binding,grant=h.pin(args.grant),inputs=verified,
            original_failure=g['artifacts']['failure.json'],original_native_measurement=g['artifacts']['stage/native-measurement.json'],original_native_revision=4,observer_revision=5,
            native_rerun=False,adapter_or_subprocess_or_scorer_invoked=False,new_native_execution_W=0,new_native_execution_P=0,
            recovered_paid_delta=paid,physical_accounting='original attempt delta joins acquire2 once; revalidation is not another spend and is not additive with another result for this paid_attempt_id',
            preserved_actual_qualifiers_rechecked=True,fresh_scientific_execution_performed=False,vectors=vectors,original_failure_retained=True)
        for relative,item_pin in g['artifacts'].items():h.verify(item_pin)
        h.verify(g['original_grant']);h.verify(g['previous_result']);h.verify(g['previous_checkpoint']);h.verify(g['journal']);h.verify(g['log']);h.manifest()
        h.write(out/'result.json',result)
    except BaseException as exc:
        h.write(out/'HOLD.json',dict(status='HOLD_NO_RECEIPT_INVENTED_NO_RERUN',error=repr(exc),traceback=traceback.format_exc(),grant=h.pin(args.grant),verified_inputs=verified,
            original_attempt_untouched=True,new_native_execution_W=0,new_native_execution_P=0))
        raise


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--root',type=Path,required=True);parser.add_argument('--grant',type=Path,required=True)
    revalidate(parser.parse_args())

if __name__=='__main__':main()
