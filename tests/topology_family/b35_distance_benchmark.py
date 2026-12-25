"""Independent checks for the four cold mixed-price passes."""
from collections import Counter, defaultdict
from itertools import combinations_with_replacement
from statistics import median

from b20_distance_report import check, records
from b28_distance_report import numbers
from b34_distance_profiles import classes, evaluate, costs, ambiguity_pairs
from b34_distance_controls import verify as check_controls, rows as controls

METHODS=('ambiguous','direct','strict','memo')
ROWS=('letters','binary','general','resolved')


def decision(j,uses,n,base,columns,q):
    floor=base+len(columns)+q['extra']
    greedy=paired=0
    stage='letters'
    budget=Counter()
    if floor<629:
        greedy=floor+q['greedy']
        stage='binary'
        budget['probes']=q['probes']
        if greedy<629:
            raw=','.join(f'{v:x}'[::-1] for v in columns)
            result=ambiguity_pairs(dict(step=0,profile=j,type_id=0,cases=uses,prices=0,ports=n,
                                  columns=raw,site=floor,joint=base+q['partial'],best=base+q['best']))
            paired=result['bound']
            stage='general' if paired>=629 else 'resolved'
            for k,t in [('masks','subsets'),('splits','splits'),('column_pairs','column_pairs'),
                        ('split_pairs','split_pairs'),('edges','conflicts')]:
                budget[k]=result[t]
    value=base+q['best'] if stage=='resolved' else max(floor,greedy,paired)
    check(629<=value<=base+q['best'],'incorrect local price')
    return dict(profile=j,uses=uses,stage=stage,floor=floor,greedy=greedy,paired=paired,value=value,
                subsets=q['subsets'],**{k:budget[k] for k in ('probes','masks','splits','column_pairs',
                                                            'split_pairs','edges')})


def match(path,expected):
    check(records(path)==[{k:str(v) for k,v in r.items()} for r in expected],
          f'changed decisions at {path}')


def support_check(n):
    # For each possible partially specified binary column, mark the
    # actual one-change resolutions. Verify every pair by intersection.
    eligible=[]
    variable=0
    for z in range(3**n):
        values=[]
        for _ in range(n):
            values.append(1+z%3)
            z//=3
        if not (1 in values and 2 in values):
            continue
        variable+=1
        word=sum(x<<(4*i) for i,x in enumerate(values))
        q,_,_,trivial=costs(n,word)
        check(min(q)==1,'binary optimum')
        if trivial:
            continue
        winners=sum(1<<j for j,v in enumerate(q) if v==1)
        options=[]
        for mask in range(1,1<<(n-1)):
            a=b=3
            for i,v in enumerate(values):
                if mask>>i & 1:
                    a&=v
                else:
                    b&=v
            if a and b:
                options.append(mask)
        check(options and winners,'missing edge')
        eligible.append((options,winners))
    pairs=edges=tests=0
    for (a,x),(b,y) in combinations_with_replacement(eligible,2):
        pairs+=1
        blocked=True
        for p in a:
            for q in b:
                tests+=1
                if not p&q or not p&~q or not q&~p:
                    blocked=False
                    break
            if not blocked:
                break
        check(blocked==(not x&y),'different pairwise support')
        edges+=blocked
    return dict(ports=n,patterns=3**n,variable=variable,relevant=len(eligible),
                pairs=pairs,conflicts=edges,split_pairs=tests)


def synthetic(out):
    prior=check_controls(out)
    rows=[]
    for s in controls():
        n=s['outer']+s['inner']
        sites=tuple(int(x,16) for x in s['patterns'].split(','))
        q=evaluate(n,sites)
        rows.append(decision(s['profile'],1,n,s['base'],sites,q))
    match(out/'control-rules.tsv',rows)
    check({r['stage'] for r in rows}==set(ROWS)
          and (out/'control-damaged.log').read_text()=='B35 mixed proof: wrong control minimum\n',
          'missing control or wrong rejection')
    tiny=[support_check(n) for n in range(3,7)]
    match(out/'support-tests.tsv',tiny)
    return {'port-controls':prior,'rule-controls':rows,'support-tests':tiny}


def replay(path,row,summary):
    data=classes(path)
    decisions=[]
    by_method={k:Counter() for k in METHODS}
    work=Counter()
    columns=sites=0
    for q in data:
        weight=q['cases']
        v=decision(q['profile'],weight,q['ports'],q['base'],q['patterns'],q)
        decisions.append(v)
        columns+=q['sites']
        sites+=q['sites']*weight
        for k in ('subsets','probes','masks','splits','column_pairs','split_pairs','edges'):
            work[k]+=v[k]
        exact=q['base']+q['best']
        for k,t in by_method.items():
            covered=(k=='ambiguous' and v['stage']!='resolved' or
                     k=='strict' and v['stage'] in ('letters','binary'))
            t['score_sum']+=weight*(v['value'] if covered else exact)
            t[v['stage'] if covered else 'resolved']+=weight
            if not covered:
                t['exact_calls']+=weight if k=='direct' else 1
    match(path/'rules.tsv',decisions)
    methods=[]
    profiles=set()
    count=summary['cases']
    for method,s in zip(METHODS,records(path/'methods.tsv'),strict=True):
        t=numbers(s,'method')
        expect=by_method[method]
        profiles.add(t['input_profiles'])
        check(method==s['method'] and t['trials']==count
              and all(t[k]==expect[k] for k in (*ROWS,'score_sum','exact_calls'))
              and t['classes']==(len(data) if method!='direct' else 0)
              and t['columns']==(columns if method!='direct' else 0)
              and t['sites']==(sites if method!='direct' else 0)
              and 0<=t['exact_calls']<=t['prices']<=105*t['exact_calls']
              and t['prices']<=t['joins'] and (t['keys']>0)==(t['exact_calls']>0)
              and (t['joins']>0)==(t['exact_calls']>0)
              and (method!='direct' or t['prices']==summary['prices'])
              and (count==0 and t['input_profiles']==0 or 0<t['input_profiles']<=count*6),
              'timed pass disagrees with direct reference')
        methods.append(dict(**row,**s))
    check(len(profiles)==1,'different input dictionaries')
    charges=dict(**row,**{k:work[k] for k in ('subsets','probes','masks','splits','column_pairs',
                                             'split_pairs','edges')})
    timed=[]
    rounds=records(path/'timing.clock')
    check(len(rounds)==32,'incomplete rotation')
    repeats=min(16,1+9999//count) if count else 0
    for j,s in enumerate(rounds):
        v=numbers(s,'method')
        rnd,slot=divmod(j,4)
        method=METHODS[(rnd+(0,1,3,2)[slot])%4]
        check((rnd,slot,method,repeats)==(v['round'],v['slot'],s['method'],v['repeats'])
              and v['ticks_per_second']>0 and v['cpu_ticks']>=0
              and (v['wall_ns']>0 if repeats else v['wall_ns']==v['cpu_ticks']==0),
              'invalid clock record')
        timed.append(dict(**row,method=method,**v))
    return methods,charges,timed


def benchmark(out,steps,conflicts):
    result=defaultdict(list)
    for j,(s,q) in enumerate(zip(steps,conflicts,strict=True)):
        key=dict(step=j,branch=s['branch'],state=s['state'])
        path=out/s['branch']/str(s['state'])
        methods,work,timing=replay(path,key,q)
        result['methods'].extend(methods)
        result['rule-work'].append(work)
        result['timing'].extend(timing)
    elapsed=defaultdict(Counter)
    count=Counter()
    for r in result['timing']:
        method=r['method']
        keys=[(r['step'],method),(None,method)]
        for k in keys:
            count[k]+=1
            if r['repeats']:
                elapsed[k]['cpu',r['round']]+=10**9*r['cpu_ticks']/r['ticks_per_second']/r['repeats']
                elapsed[k]['wall',r['round']]+=r['wall_ns']/r['repeats']
    for j in [*range(len(steps)),None]:
        for method in METHODS:
            key=j,method
            check(count[key]==8*(1 if j is not None else len(steps)),'unbalanced rotation')
            for channel in ('wall','cpu'):
                times=[elapsed[key][channel,k] for k in range(8)]
                stats={}
                for other in ('direct','memo','strict'):
                    baseline=[elapsed[j,other][channel,k] for k in range(8)]
                    stats['faster_than_'+other]=sum(a<b for a,b in zip(times,baseline))
                    ratios=[b/a for a,b in zip(times,baseline) if a and b]
                    stats[other+'_over_method']=f'{median(ratios):.6f}' if len(ratios)==8 else '-'
                result['timing-summary'].append(dict(step='all' if j is None else j,method=method,
                    channel=channel,minimum_ns=round(min(times)),median_ns=round(median(times)),
                    maximum_ns=round(max(times)),**stats))
    return result
