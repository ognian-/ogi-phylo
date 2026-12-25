"""Price every licensed direct and mixed case on both branches."""
from collections import Counter,defaultdict
from pathlib import Path
from statistics import median
import sys
from unittest.mock import patch
from b20_distance_report import check,emit,one,records
from b27_distance_report import controls
from b28_distance_domains import domains,tiny_domains
from b28_distance_report import mixed,numbers
from b28_distance_witness import donors,observations
from b29_distance_report import table
from b30_distance_report import direct
from b31_distance_report import active
from b34_distance_profiles import receipts,port_types,ambiguity_pairs
from b35_distance_benchmark import synthetic,benchmark
from b35_distance_report import components
from b36_distance import ANCHORS,HERE,PICKS,PREV,OBS
import b35_distance_report as old

PUB = HERE.parents[1]/'publication/A35-B35'


def steps(out,picks=PICKS,anchors=ANCHORS):
    menu = table(out/'U-candidates.tsv')
    result = []
    for label,order in [('duo',picks[:2]+anchors),('batch',picks+anchors)]:
        before = None
        for j,(i,r) in enumerate(zip(order,active(out/label),strict=True)):
            c = menu[i]
            check(r['state']==i and all(r[k]==c[k] for k in ('tips','image','mask'))
                  and (before is None or before==r['before'])
                  and r['active_new']-r['active_old']==r['added']==r['after']-r['before']>0
                  and r['active_new']*c['inside']==r['active_old']*c['full'],'wrong splice')
            before = r['after']
            if label=='batch' and j<2:
                check(all(v==r[k] for k,v in result[j].items() if k!='branch'),'different prefix')
            else:
                result.append(dict(branch=label,**r))
    return result


def gather(out,rows,methods):
    result = []
    totals = defaultdict(Counter)
    confirmed = {(r['step'],r['method']):r for r in methods}
    for r in rows:
        path = out/r['branch']/str(r['state'])
        slot = set()
        for v in records(path/'gather.clock'):
            q = numbers(v,'method')
            s = q['slot'],q['round']
            method = v['method']
            z = confirmed[r['step'],method]
            check(s not in slot and (q['open'],q['survived'],q['profiles'],q['joins'],q['prices'])==
                  (r['open_trials'],r['remaining'],int(z['input_profiles']),int(z['joins']),int(z['prices']))
                  and min(q['wall_ns'],q['hz'])>0 and q['cpu_ticks']>=0,'open sweep')
            slot.add(s)
            for k in (r['step'],'all'):
                totals[k,method]['wall',q['round']] += q['wall_ns']
                totals[k,method]['cpu',q['round']] += q['cpu_ticks']*10**9//q['hz']
        check(len(slot)==16,'rotation')
    for (j,m),bins in totals.items():
        for measure in ('wall','cpu'):
            values = [bins[measure,h] for h in range(4)]
            result.append(dict(step=j,method=m,measure=measure,minimum=min(values),
                               median_ns=round(median(values)),maximum=max(values)))
    return result


def proofs(out,root,steps,src=None,anchors=ANCHORS,previous=(1810,10142,38233)):
    if src is None:
        src = root/PREV/'distance'
    tips = observations(root/OBS)
    result = defaultdict(list)
    by_ports=defaultdict(Counter)
    for j,r in enumerate(steps):
        directory = out/r['branch']
        i = r['state']
        key = dict(step=j,branch=r['branch'],state=i)
        a,b = [directory/f'{i}-{tag}.tsv' for tag in ('old','new')]
        path = directory/str(i)
        gate = one(path/'gate.tsv')
        result['gates'].append(dict(step=j,branch=r['branch'],**gate))
        check(gate['state']==i and gate['trees']==r['active_new'] and gate['added']==r['added']
              and 0<=gate['miss']<=gate['original_exposed'], 'incorrect original gate')
        if i not in anchors:
            proof=direct(path)
            if proof['outside_products']:
                check(gate['original_exposed']==proof['outside0'] and gate['miss']==proof['miss0'],
                      'different original floor')
            result['literal'].append(dict(**key,**proof))
        else:
            check(gate['eligible']==1 and gate['minimal_floor']==629 and not gate['miss']
                  and not gate['missing'],'unlicensed anchor')
            layers,trials,proof = mixed(path,gate,[])
            previous_path = src/'batch'/str(previous[anchors.index(i)])
            prior = previous_path if j<5 else out/'duo'/str(i)
            compared = components(path,prior,proof,trials)
            result['proof'].append(dict(**key,**proof))
            for k,rows in (('frontier',layers),('mixed',trials),('retained',compared)):
                result[k].extend(dict(**key,**v) for v in rows)
            check(layers[0]['rules']==r['exterior'],'exterior charge changed')
            if j>=7:
                earlier=one(prior/'optional.tsv')
                check(all(proof[t]==earlier[t] for t in ('new_profiles','inside_products','depth')),
                      'different interior after the right batch')
        check(proof['tips']==r['tips'] and proof['before']==r['active_old'] and proof['after']==r['active_new'],
              'unpriced active slice')
        rows=donors(path,r['mask'],a,b,tips,proof)
        result['domains'].extend(dict(step=j,**item) for item in domains(str(i),a,r['mask'],tips,rows))
        result['donors'].extend(dict(**key,**{k:v for k,v in item.items() if not k.endswith('_tree')})
                                for item in rows)
        result['stages'].append(dict(**key,**{t:r[t] for t in ('image','tips','before','active_old',
              'active_new','after','added','exterior','donor_rules')},mask=f"{r['mask']:x}"))
        receipt,work,arities,witnesses = receipts(j,r['branch'],i,path,proof)
        result['conflicts'].append(receipt)
        result['work'].append(dict(**key,**work))
        for n,q in arities.items():
            by_ports[n].update(q)
        result['witnesses'].extend(witnesses)
    result['arity']=[dict(ports=n,**q) for n,q in sorted(by_ports.items())]
    check(len(result['literal'])==4 and len(result['proof'])==6 and result['domains']
          and any(',' in r['domains'] for r in result['donors']), 'missing proof steps')
    check(all(sum(q[k] for q in result['arity'])==sum(q[k] for q in result['conflicts'])
              for k in ('classes','cases','prices','full_prices')), 'wrong arity totals')
    result['port-types']=port_types(result['witnesses'])
    result['ambiguous']=[ambiguity_pairs(v) for v in result['witnesses'] if v['joint']]
    for name in ('cases','prices'):
        check(sum(v[name] for v in result['port-types'])==
              sum(v['partial_'+name]+v['full_'+name] for v in result['conflicts']),
              'missing joint test profile')
    result['domain-checks']=tiny_domains()
    result.update(synthetic(out))
    result.update(benchmark(out,steps,result['conflicts']))
    with patch.object(old,'ANCHORS',anchors):
        result['repeated']=old.repeated(out,steps)
    result['gather']=gather(out,result['proof']+result['literal'],result['methods'])
    result['sankoff']=controls(out,[])
    product=one(out/'product-control.tsv')
    check(product['clean']==product['clean_pairs']==2 and product['changed']==product['common_pairs']==3
          and product['changed_pairs']==5 and product['shared_products']>0
          and product['trees']==product['self_pairs']==steps[0]['before'],'ambiguity control')
    result['product-control']=[product]
    return result


def write(dest,results):
    dest.mkdir(exist_ok=True,parents=True)
    for name,rows in results.items():
        check(rows and all(v.keys()==rows[0].keys() for v in rows),'empty or inconsistent '+name)
        emit(dest/f'd10-distance-{name}.tsv',rows)


if __name__=='__main__':
    out,data,dest = map(Path,sys.argv[1:])
    write(dest,proofs(out,data,steps(out)))
