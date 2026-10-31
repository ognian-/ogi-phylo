"""Independent full original-site bounds for each fixed A/B and C domain."""
import rs_part_bank_triple_oracle as literal

def prediction(declared,observations):
    full=literal.prediction(declared,observations);C=declared['axes'][2];dc=C['derivations']
    S=declared['axes'][0]['derivations']*declared['axes'][1]['derivations']
    reference,masks=observations
    per_site=tuple(tuple(literal.pair.score(tree,reference[site:site+1],tuple(row[site:site+1] for row in masks))[0]
                        for site in range(len(reference))) for tree in declared['trees'])
    counts=dict(scored=0,covered=0,bounds=0,pruned=0,left=0,right=0,gains=0);locals=[]
    for prefix in range(S):
        upper,ua=full['values'][prefix*dc];selected=0
        local=dict(scored=1,covered=0,bounds=0,pruned=0,left=0,right=0,gains=0)
        for p,row in enumerate(C['rows']):
            if p==0 and row['left_options']==row['right_options']==1:continue
            for left in range(row['left_options']):
                choices=tuple(row['derivation_offset']+left*row['right_options']+right for right in range(row['right_options']))
                bound=sum(min(per_site[prefix*dc+c][site] for c in choices) for site in range(len(reference)))
                local['bounds']+=1;local['left']+=1
                if bound>=upper:
                    local['pruned']+=1;local['covered']+=sum(c!=0 for c in choices);continue
                for c in choices:
                    if c==0:continue
                    local['scored']+=1;local['right']+=1
                    total,current_ua=full['values'][prefix*dc+c]
                    if total<upper:upper,ua,selected=total,current_ua,c;local['gains']+=1
        assert local['scored']+local['covered']==dc
        locals.append(dict(total=upper,ua=ua,selected=selected,counts=local))
        for key,value in local.items():counts[key]+=value
    best,gains=full['values'][0][0],0
    for local in locals:
        if local['total']<best:best=local['total'];gains+=1
    assert counts['scored']+counts['covered']==declared['derivations']
    return dict(full,counts=counts,locals=locals,global_gains=gains)

def fields(test,row,declared,observations,mode):
    expected=prediction(declared,observations);S=declared['axes'][0]['derivations']*declared['axes'][1]['derivations'];counts=expected['counts']
    classes=len(set(zip(observations[0],*observations[1])));whole=119*classes
    wanted=dict(status='complete',scope='disjoint_three_anchor_product',domain='retained_contributor_cartesian_product',
        search='conditioned_c_bnb',topology_mode=mode,total=str(expected['value'][0]),ua=str(expected['value'][1]),
        verified_total=str(expected['value'][0]),verified_ua=str(expected['value'][1]),identity_total=str(expected['values'][0][0]),
        identity_ua=str(expected['values'][0][1]),baseline_total=str(expected['values'][0][0]),derivations=str(declared['derivations']),
        selected_derivation=str(expected['selected']),candidates_scored=str(counts['scored']),identity_verifications='1',
        incumbents_verified=str(expected['global_gains']),temporary_restorations=str(counts['gains']),
        materialized_nodes=str(27*(S+counts['gains'])),materialized_clade_members=str(71*(S+counts['gains'])),
        classes=str(classes),sites=str(len(observations[0])),logical_leaves='14',identity_nodes='27',identity_classes=str(classes),
        verification_nodes='27',verification_classes=str(classes),prepared='1',completed='1',optimal='1',verified='1',published='1',
        verification_completed='1',seed_verified='1',selected_identity=str(int(expected['selected']==0)),
        improved=str(int(expected['value'][0]<expected['values'][0][0])),identity_work=str(whole),verification_work=str(whole),
        query_current_bytes='0',working_current_bytes='0')
    for label,family,choice in zip('abc',declared['axes'],expected['choices']):
        part,left,right=family['coordinates'][choice];geometry=family['rows'][part]
        wanted.update({f'{label}_derivations':str(family['derivations']),f'{label}_partition_count':str(len(family['rows'])),
                       f'{label}_selected_derivation':str(choice),f'{label}_selected_partition':str(part),
                       f'{label}_left_choice':str(left),f'{label}_right_choice':str(right)})
        wanted.update({f'{label}_selected_{key}':str(geometry[key]) for key in ('left_leaves','right_leaves','left_options','right_options')})
    c=dict(prefixes_started=S,prefixes_completed=S,ab_materializations=S-1,original_ab_reuses=1,working_restorations=S-1,
        ab_verification_work=(S-1)*whole,c_rebuilds=S-1,c_preparation_seed_work=0,c_preparation_seed_verifications=0,
        c_search_identity_verifications=S,c_search_identity_work=S*whole,c_incumbents_verified=counts['gains'],
        c_incumbent_score_work=counts['gains']*whole,c_incumbent_node_class_cells=counts['gains']*27*classes,
        c_selections_completed=S,c_selections_verified=S,c_context_inside_reuses=S-1,c_context_reused_forms=7*(S-1),
        c_context_evaluated_forms=21*(S-1),c_context_reused_classes=classes*(S-1),bounds=counts['bounds'],
        pruned_prefixes=counts['pruned'],covered_derivations=counts['covered'],left_branches=counts['left'],right_branches=counts['right'])
    wanted.update({'conditioned_'+key:str(value) for key,value in c.items()})
    test.assertEqual({key:row[key] for key in wanted},wanted)
    test.assertEqual(int(row['work']),sum(int(row[key]) for key in ('selector_work','preparation_work','optimization_work')))
    phases=('identity_work','conditioned_prefix_control_work','conditioned_ab_work','conditioned_c_selector_work',
            'conditioned_c_preparation_work','conditioned_c_correspondence_work','conditioned_c_search_work','final_work')
    test.assertEqual(int(row['optimization_work']),sum(int(row[key]) for key in phases))
    test.assertEqual(row['candidate_work'],row['conditioned_c_search_work'])
    test.assertLessEqual(int(row['work']),int(row['max_work']))
    test.assertEqual(row['working_peak_bytes']=='0',S==1)
    for subset,total in (('c_context_binding_work','c_context_work'),('c_context_work','c_preparation_work'),
                         ('ab_verification_work','ab_work'),('c_incumbent_score_work','c_incumbent_work'),('c_incumbent_work','c_search_work')):
        test.assertLessEqual(int(row['conditioned_'+subset]),int(row['conditioned_'+total]))
    test.assertGreater(int(row['conditioned_c_selector_work']),0)
    test.assertTrue(all(not key.startswith(('conditioned_right_cache_','conditioned_left_cache_','conditioned_bound_')) for key in row))
    return expected
