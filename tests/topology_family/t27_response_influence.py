"""Exact derivatives of packet shares under coordinatewise winner tilts."""
from collections import Counter
from math import sqrt

from a15_founder import check
from t21_menu import uncode
from t26_response_core import conditional,units

AXES=('split','state','clade','outside')


def counts(e,menu,bill):
    p,n,_,arcs=conditional(e,menu,(),bill,True)
    inner=Counter({(m,v.profile):1 for m,v in e.tips.items()})
    for m,z,a,x,b,y in reversed(arcs):
        inner[m,z]+=inner[a,x]*inner[b,y]
    roots=[key for key in inner if key[0]==e.full]
    check(sum(inner[v] for v in roots)==n,'losing profile leaked')
    outer=Counter({key:1 for key in roots})
    split=Counter()
    state=Counter()
    clade=Counter()
    for m,z,a,x,b,y in arcs:
        count=outer[m,z]*inner[a,x]*inner[b,y]
        split[m,(a,b)]+=count
        state[m,z]+=count
        clade[m]+=count
        outer[a,x]+=outer[m,z]*inner[b,y]
        outer[b,y]+=outer[m,z]*inner[a,x]
    check(sum(split.values())==sum(state.values())==sum(clade.values())==n*(len(e.tips)-1),
          'marginal conservation')
    bill['mask_products']+=5*len(arcs)
    bill['scans']+=3*len(arcs)
    return p,n,dict(split=split,state=state,clade=clade)


def amplitudes(base,full,rights,bill):
    p,b,k=base
    q,n,v=full
    check(q<=p,'price monotonicity')
    excluded={m for m,x in rights}
    result={}
    for axis in AXES:
        index='split' if axis=='outside' else axis
        # For a tied price, all b background winners still occur. Their
        # intersection with a coordinate has count k[index][coordinate].
        # d/dt Pr(extra) at log-weight zero has common denominator n^2.
        if p==q:
            differences=[b*a-n*k[index][x] for x,a in v[index].items()
                         if axis!='outside' or x[0] not in excluded]
        else:differences=[]
        bill['scans']+=len(v[index])
        bill['mask_products']+=3*len(differences)
        result[axis]=sqrt(sum(d*d for d in differences)/n**4)
    return result


def extras(e,base,menu,root,full,rights,source,prior,losses,bill):
    from t18_policy import price
    p,b,k=root
    q,n,v=full
    check(p==q,'diagnostic requires tied price')
    # No future labels are used to select the deletion witness.
    effects={x:b*u-n*k['split'][x] for x,u in v['split'].items()}
    def norm(scope):
        return sqrt(sum(z*z for x,z in effects.items() if x in scope)/n**4)
    seen={m for m,x in rights}
    outside=[x for x in effects if x[0] not in seen and v['split'][x]<n]
    worst=max(outside,key=lambda x:(abs(effects[x])/(n-v['split'][x]),x),default=None)
    bill['scans']+=5*len(effects)
    bill['mask_products']+=4*len(effects)
    out=dict(anchored=norm(source),recent=norm(source-prior),leverage=0.)
    if worst is not None and effects[worst]:
        # A nonmandatory rule leaves at least one minimum. Validate the
        # exact finite deletion response by a separate scalar DP.
        count=n-v['split'][worst]
        neg=b-k['split'][worst]
        a,c,w=price(e,menu-{worst})
        check((q,count)==(a,c),'offer deletion drift')
        bill['verify']+=1
        if neg:
            a,c,w=price(e,base-{worst})
            check((q,neg)==(a,c),'base deletion drift')
            bill['verify']+=1
        check(n*(count-neg)-count*(n-b)==-effects[worst],'derivative drift')
        out['leverage']=abs(effects[worst])/(n*count)
    # Keep only nonzero coordinates. A positive incidence alone does
    # not imply a nonzero response.
    nonzero={x:z/n**2 for x,z in effects.items() if z and x in source}
    return out,[norm(a) for a in losses],nonzero


def dictionary(histories):
    """Empirical donor loss, shrunk by one prior observation."""
    seen=Counter()
    missing=[Counter(),Counter()]
    def names(r):
        m,(a,b)=r
        return ('all',('size',m.bit_count()),('clade',m),('rule',r))
    for src,losses in histories:
        for x in src:
            seen.update(names(x))
            for h in range(2):
                if x in losses[h]:missing[h].update(names(x))
    def predict(values,h):
        k=missing[h]
        rate=k['all']/seen['all']
        norms=Counter()
        for x,v in values.items():
            for j in names(x)[1:]:
                norms[j[0]]+=v**2*((k[j]+rate)/(seen[j]+1))
        return {'old_'+key:sqrt(norms[key]) for key in ('rule','clade','size')}
    return predict


def step_change(e,base,rights,lost):
    """Recompute at step +1 for explaining the *next* increment only."""
    bill=Counter()
    q,b,k=counts(e,base,bill)
    out=[]
    for r in rights:
        p,n,v=counts(e,base|r,bill)
        check(p==q,'strict midstream improvement')
        out.append(sum((b*v['split'][x]-n*k['split'][x])**2 for x in lost)>0)
    return out


def measure(e,g,tree,donor,losses,sequence,predict):
    bill=Counter()
    base=uncode(g['base'])|uncode(g['active'])
    root=counts(e,base,bill)
    check(list(root[:2])==list(g['source']),'price drift')
    labels=[]
    for p in g['items']:
        r=uncode(p['packet'])
        full=counts(e,base|r,bill)
        check(list(full[:2])==list(p['source'][:2]),'winner drift')
        pre=amplitudes(root,full,r,bill)
        more,post,coords=extras(e,base,base|r,root,full,r,tree,donor,losses,bill)
        forecast=[predict(coords,h) if predict else {} for h in range(2)]
        labels.append(dict(pre=pre|more,post=post,forecast=forecast,
                           width=len(coords),lost=[len(set(coords)&c) for c in losses]))
    from t19_replan import literal_tree
    rights=[uncode(i['packet']) for i in g['items']]
    next_base=uncode(g['base'])|literal_tree(sequence[1]['donor'])
    prior=literal_tree(sequence[1]['tree'])
    future=literal_tree(sequence[2]['donor'])
    next_hit=step_change(e,next_base,rights,prior-future)
    for x,y in zip(labels,next_hit,strict=True):
        x['next']=int(y)
    return dict(rows=labels,work=units(e,bill),verified=bill['verify'])


def panels(archive):
    from t27_response_frame import load
    from t27_response_labels import PANELS,paths
    old=load(archive/'train.json')
    for key,i in [('T26',0),('T26b',10)]:
        yield key,[x for x,t in old[i:i+10]],[[dict(actual=y) for y in t] for x,t in old[i:i+10]]
    for key in PANELS:
        src,_=paths(archive,key)
        yield key,load(src/'prefix.json'),load(src/'labels.json')


def derive(root,archive,dest):
    from t19_replan import literal_tree
    from t25_response_acquire import Physical
    from t27_response_frame import t26_live,save,OLD
    from t27_response_labels import PANELS,paths
    e=Physical(root,'d10')
    result={}
    old=[]
    for panel,frames,labels in panels(archive):
        past=panel.startswith('T26')
        if past:
            folder=root/OLD/('temporal' if panel=='T26' else 'confirmation')
            t26_live.START=46101 if panel=='T26' else 48101
        else:
            src,folder=paths(archive,panel)
            t26_live.START=PANELS[panel]
        cases=[]
        for g in frames:
            seq=t26_live.timeline(e,folder,g['g'])
            tree=literal_tree(seq[0]['tree'])
            check(seq[0]['tree'].key.hex()==g['tree'],'wrong granted source')
            donor=literal_tree(seq[0]['donor'])
            first=tree-literal_tree(seq[1]['donor'])
            losses=[first,first|(tree-literal_tree(seq[2]['donor']))]
            if past:old.append((tree,losses))
            cases.append(measure(e,g,tree,donor,losses,seq,None if past else dictionary(old)))
        result[panel]=cases
        print('T27 derivative check',panel,sum(c['verified'] for c in cases),flush=True)
    save(dest/'sensitivity.json',result)


def summarize(archive,dest):
    from a15_founder import table
    from t27_response_frame import load
    from t27_response_report import fraction,risk
    rows=[]
    hits=[]
    records=load(archive/'sensitivity.json')
    for panel,frames,outcomes in panels(archive):
        work=sum(c['work'] for c in records[panel])
        verified=sum(c['verified'] for c in records[panel])
        for h in (1,2):
            events=[]
            for g,d,series in zip(frames,records[panel],outcomes,strict=True):
                batch=[]
                future=series[h-1]['actual']['values']
                for j,(x,influence,y) in enumerate(zip(g['items'],d['rows'],future,strict=True)):
                    changed=int(fraction(x['source'])!=fraction(y))
                    batch.append((changed,dict(influence['pre'],**influence['forecast'][h-1],
                                              observed_loss=influence['post'][h-1])))
                    touch=influence['lost'][h-1]
                    previous=x['source'] if h==1 else series[0]['actual']['values'][j]
                    inc=int(fraction(previous)!=fraction(y))
                    alarm=int(bool(touch)) if h==1 else influence['next']
                    if changed or touch or inc or alarm:
                        hits.append([panel,h,g['g'],j,influence['width'],touch,changed,alarm,inc])
                if batch:events.append(batch)
            for name in events[0][0][1]:
                scores=risk(events,name)[:-1]
                allrows=[(z,m[name]>0) for batch in events for z,m in batch]
                rows.append([panel,h,name,*scores,sum(u for z,u in allrows),
                             sum(z*u for z,u in allrows),work,verified])
    table(dest/'t27-response-influence.tsv','panel h axis n changed positive_groups informative '
          'pairs concordance macro top nonzero detected work checked',rows)
    table(dest/'t27-response-contacts.tsv','panel h group packet nonzero touched changed '
          'step_contact step_change',hits)
