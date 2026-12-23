"""Diagnostic using only the sending tree and its positive NNI alternatives."""
from collections import Counter,defaultdict

from a15_founder import check,table,parse
from a15_founder_native import read
from t18_small import families,cost
from t19_replan import literal_tree
from t20_menu import encode
from t21_menu import uncode
from t25_response_acquire import Physical,PINS
from t25_response_features import response
from t24_predict import triples
from t26_response_core import units
from t26_response_labels import load,directory,PANELS


def source_features(e,entry):
    source=e.read(parse(entry['clades']))
    check(source.key.hex()==entry['key'],'source drift')
    bill=Counter()
    choices=response(e,source,frozenset(),bill)
    strict=sorted([(gain,act) for gain,d,act in choices.values() if gain>0],
                  key=lambda p:(-p[0],p[1]))
    start=e.work.copy()
    views=[literal_tree(e.move(source,act)) for _,act in strict[:2]]
    bill['joins']+=(e.work-start)['join']
    bill['scans']+=bill['op']+len(views)*(2*e.n-1)
    # Exact reach of the local move family, independent of any ranking.
    alternatives=defaultdict(list)
    for p,c,s in triples(source):
        lost=frozenset(((p.mask,(p.left.mask,p.right.mask)),(c.mask,(c.left.mask,c.right.mask))))
        for x,y in ((c.left,c.right),(c.right,c.left)):
            k=x.mask|s.mask
            added=frozenset(((k,tuple(sorted((x.mask,s.mask)))),
                             (p.mask,tuple(sorted((k,y.mask))))))
            gain=choices[c.mask,k,p.mask][0]
            for r in lost:alternatives[r].append((lost,added,gain))
    return literal_tree(source),views,units(e,bill),alternatives


def panel_rows(root,archive,panel,distance):
    transfer=panel.startswith('new-')
    name=panel.split('-')[-1]
    if name=='d7':
        PINS[name]='4e77fbec019e801306ee8898da8e7259ba3a6c9ab77b7cef52c7a8ce950b347f'
    e=Physical(root,name)
    sub=archive/'followup'/name if transfer else directory(archive,panel)
    prefix=load(sub/'prefix.json')
    if transfer:
        folder=sub.parent
        labels={(int(r['group']),int(r['offer']),int(r['pair']),int(r['h'])):r
                for r in read(folder/'labels.tsv') if r['panel']==name}
        forecast={(int(r['group']),int(r['offer']),int(r['pair']),int(r['h'])):r
                  for r in read(folder/'forecast.tsv') if r['panel']==name}
    else:
        labels=load(sub/'labels.json')
    all_rows=defaultdict(list)
    work=0
    reach=defaultdict(Counter)
    for i,group in enumerate(prefix):
        g=group['g']
        if panel=='d10':
            entry,=[r for r in read(archive.parent/'temporal'/f'open-{g}'/'runs.tsv')
                    if r['method']=='shortcut' and r['wave']=='1']
        else: entry=read(sub/'sources.tsv')[i]
        source,views,costs,alternatives=source_features(e,entry)
        if transfer:
            granted=[literal_tree(e.read(parse(r['clades']))) for r in read(sub/'donors.tsv')
                     if int(r['group'])==g]
        else:
            granted=[uncode(t['donor']) for t in labels[g]]
        check(len(granted)==2,'missing displacement')
        work+=costs
        for h in (1,2):
            rows={}
            if not transfer:donors=[uncode(t['donor']) for t in labels[g][:h]]
            for j,item in enumerate(group['items']):
                for k,p in enumerate(item['pairs']):
                    if p['gap'] is not None:continue
                    pair=uncode(p['pair'])
                    known=int(not pair&source)
                    guess=int(any(not pair&u for u in views[:h])) if views else known
                    if transfer:
                        r=labels[g,j,k,h]
                        whole=int(r['whole'])
                        y=int(r['recovered'])
                        f=forecast[g,j,k,h]
                        check((known,guess)==(int(f['source']),int(f['nni'])),'forecast drift')
                    else:
                        y=int(labels[g][h-1]['items'][j]['pairs'][k][0] is not None)
                        whole=int(any(not pair&u for u in donors))
                    record=(y,whole,known,guess)
                    check(rows.setdefault(p['pair'],record)==record,
                          'cannot collapse contradictory labels')
            all_rows[h].append(list(rows.values()))
            ledger=reach[h]
            delta=len({m for m,x in source}-{m for m,x in granted[h-1]})
            ledger['changes']+=delta
            ledger['max']=max(delta,ledger['max'])
            ledger['one']+=delta==1
            for key,(y,whole,known,pred) in rows.items():
                ledger['positive']+=y
                ledger['eligible']+=1
                pair=uncode(key)
                current=pair&source
                if not current:
                    ledger['source']+=1
                    continue
                gains=[v for removed,added,v in alternatives[min(current)]
                       if current<=removed and not added&pair]
                for field,exists in (('improving',any(v>0 for v in gains)),
                                     ('nonnegative',any(v>=0 for v in gains)),('any',bool(gains))):
                    ledger[field]+=exists*y
                    ledger[field+'_all']+=exists
        # Counts are relative to the original source at both horizons.
    for h,c in reach.items():
        distance.append([panel,h,len(prefix),*[c[k] for k in ('one','changes','max','positive',
                         'source','improving','nonnegative','any','eligible','improving_all',
                         'nonnegative_all','any_all')]])
    for h,by_group in all_rows.items():
        for j,model in enumerate(('source','nni'),2):
            valid=[batch for batch in by_group if batch]
            truth=sum(y for batch in valid for y,w,s,v in batch)
            hits=sum(w for batch in valid for y,w,s,v in batch)
            counts=Counter((r[0],r[j]) for batch in valid for r in batch)
            perfect=sum(all(r[0]==r[j] for r in batch) for batch in valid)
            yield [panel,'prospective' if transfer else 'retrospective',h,model,len(valid),
                   sum(any(r[0] for r in batch) for batch in valid),perfect,counts.total(),
                   truth,hits,counts[1,1],counts[0,1],counts[1,0],counts[0,0],work]


def witness():
    """A physical grant can contain a forbidden split and nevertheless enable recovery."""
    pool=families(31)
    def take(*masks):
        t,=[t for t in pool if {m for m,_ in t}=={31,*masks}]
        return t
    # A,B,C,D,E are bits 1,2,4,8,16. Only A carries a mutation.
    a=take(3,12,15)
    b=take(3,7,24)
    donor=take(5,7,15)
    pair=frozenset(((31,(15,16)),(7,(3,4))))
    check(all(len(t&pair)==1 for t in (a,b,donor)),'bad example')
    check(not any(t<=((a|b)-pair) for t in pool),'initially feasible')
    restored=[t for t in pool if t<=((a|b|donor)-pair)]
    check(restored==[take(5,7,24)],'wrong reconstruction')
    cols=[[0,1,0,0,0,0]]
    return [[name,encode(t),encode(t&pair) or '-',cost(t,cols)] for name,t in
            (('A',a),('B',b),('donor',donor),('recombined',restored[0]))]


def omission(root,archive,dest):
    distance=[]
    rows=[r for p in (*PANELS,'new-d7','new-d10') for r in panel_rows(root,archive,p,distance)]
    table(dest/'t26-response-distance.tsv','panel h histories single_clade total_lost_clades '
          'maximum positive source_free improving nonnegative legal eligible improving_all '
          'nonnegative_all legal_all',distance)
    table(dest/'t26-response-omission.tsv','panel status h model histories positive_histories '
          'perfect_histories distinct_group_pairs positives whole tp fp fn tn probe_work',rows)
    table(dest/'t26-response-counterexample.tsv','role productions banned score',witness())
