"""Reprice every frozen receiver against the same physical increment stream."""
from collections import Counter
import json
from pathlib import Path
import sys

from a15_founder import check,parse,table
from a15_founder_native import digest,read
from t18_policy import price
from t19_replan import literal_tree
from t21_menu import uncode
from t25_response_acquire import Physical,writepins,checkpins
from t26_response_core import HERE,outcomes,save
from t26_live import timeline

PANELS=('d10','d2','d5','d6')


def directory(base,panel):
    return base if panel=='d10' else base/panel


def load(path):
    return json.loads(path.read_text())


def lock(folder):
    checkpins(folder,folder/'forecast.sha256')
    checkpins(HERE,folder/'code.sha256')
    if (folder/'replica.sha256').exists():
        checkpins(folder,folder/'inputs.sha256')
        checkpins(HERE,folder/'replica.sha256')


def integer(s):
    return None if s=='inf' else int(s)


def control(archive):
    """Match the B26 independently frozen two-offer forecast by exact split list."""
    folder=archive.parent/'packets'/'frozen'
    checkpins(folder,folder/'freeze.sha256')
    checkpins(archive.parent/'temporal',archive/'inputs.sha256')
    prefix=load(archive/'prefix.json')
    receivers=read(folder/'receivers.tsv')
    check(len(receivers)==sum(len(g['items']) for g in prefix),'packet count')
    for r in receivers:
        a=prefix[int(r['group'])]['items'][int(r['packet'])]
        check((int(r['price']),int(r['count']),r['rights'])==(a['score'],a['count'],a['rights']),
              'packet disagreement')
    lookup={(int(r['group']),int(r['packet']),r['ban']):r
            for r in read(folder/'predictions.tsv') if r['width']=='2'}
    predictions=[]
    for group in prefix:
        for j,item in enumerate(group['items']):
            for k,p in enumerate(item['pairs']):
                q=lookup[group['g'],j,p['pair']]
                check(integer(q['gap'])==p['gap'] and int(q['n'])==p['volume'],'opening ban')
                predictions.append([group['g'],j,k,q['gap1'],q['gap2']])
    return predictions


def source(e,folder,group,primary):
    g=group['g']
    if primary:
        temporal=folder.parent/'temporal'
        path=timeline(e,temporal,g)
        check([x['wave'] for x in path[:3]]==[1,2,3],'short continuation')
        check(path[0]['menu']==uncode(group['base'])|uncode(group['items'][0]['rights']),
              'opening receiver drift')
        grants=[literal_tree(r['donor']) for r in path[1:3]]
        fees=[(int(r['row']['profile'])-int(path[0]['row']['profile']),
               int(r['row']['tbr'])-int(path[0]['row']['tbr'])) for r in path[1:3]]
        bill,=[r for r in read(temporal/f'open-{g}'/'screens.tsv') if r['method']=='shortcut']
        construction=int(bill['full'])
        native=[(r['price'],r['count']) for r in path[1:3]]
        return grants,fees,construction,native
    entry=read(folder/'sources.tsv')[g]
    check(int(entry['group'])==g,'wrong replica source')
    tree=e.read(parse(entry['clades']))
    check(tree.key.hex()==entry['key'] and e.score(tree)==int(entry['opening']),'replica opening')
    grants=[]
    fees=[]
    p=w=0
    pair=[r for r in read(folder/'donors.tsv') if int(r['group'])==g]
    check([int(r['step']) for r in pair]==[1,2],'replica waves')
    for r in pair:
        donor=e.read(parse(r['clades']))
        check(tree.key.hex()==r['source'] and donor.key.hex()==r['donor'] and
              e.score(donor)==int(r['price']),'replica continuation')
        tree=donor
        grants.append(literal_tree(tree))
        p+=int(r['profile'])
        w+=int(r['tbr'])
        fees.append((p,w))
    return grants,fees,int(entry['sample_work']),None


def profile_costs(folder,group,fees,construction,labels):
    bill=group['bill']
    ledger=[]
    recost=0
    for h,r in enumerate(labels,1):
        recost+=r['bill']['units']
        q=[bill.get('price_'+x,0) for x in ('packet','pair','bank','temporal')]
        check(sum(q)==bill['units'],'lost screen work')
        ledger.append([group['g'],h,len(group['items']),construction,*q,bill['units'],
                       bill['charts'],bill['avoid'],bill['joins'],bill['mask_products'],
                       bill['block_words'],bill['scans'],*fees[h-1],recost])
    return ledger


def collect(root,archive,panel,dest):
    folder=directory(archive,panel)
    lock(folder)
    e=Physical(root,panel)
    prefix=load(folder/'prefix.json')
    data=[]
    bills=[]
    for group in prefix:
        grants,fees,construction,native=source(e,folder,group,panel=='d10')
        result=outcomes(e,group,grants)
        if native is not None:
            check([(r['items'][0]['score'],r['items'][0]['count']) for r in result]==native,
                  'physical selected receiver mismatch')
        data.append(result)
        bills.extend(profile_costs(folder,group,fees,construction,result))
    save(dest/'labels.json',data)
    table(dest/'charges.tsv','group h menus construction packet pair bank temporal all '
          'charts avoid joins mask_products block_words scans profile tbr evaluation',bills)
    names=['labels.json','charges.tsv']
    if panel=='d10':
        table(dest/'stress.tsv','group offer pair gap1 gap2',control(archive))
        names.append('stress.tsv')
    else:
        if dest!=folder: (dest/'donors.tsv').write_bytes((folder/'donors.tsv').read_bytes())
        names.append('donors.tsv')
    (dest/'labels.sha256').write_text(writepins(dest,names))
    print('priced',panel,len(data),'groups',flush=True)


def reprice(e,menu):
    alive=set(e.tips)
    for m,(a,b) in sorted(menu):
        if a in alive and b in alive: alive.add(m)
    return price(e,menu)[:2] if e.full in alive else (None,0)


def independent(root,archive,panel):
    """Independent scalar inside DP on every recorded base, offer and deletion."""
    folder=directory(archive,panel)
    e=Physical(root,panel)
    groups=load(folder/'prefix.json')
    labels=load(folder/'labels.json')
    n=0
    for row,targets in zip(groups,labels,strict=True):
        base=uncode(row['base'])
        for h,score in enumerate([row,*targets]):
            if h: base=base|uncode(score['donor'])
            check(reprice(e,base)==(score['score'],score['count']),'background')
            n+=1
            for item,record in zip(row['items'],score['items'],strict=True):
                menu=base|uncode(item['rights'])
                value,count=reprice(e,menu)
                check((value,count)==(record['score'],record['count']),'menu')
                n+=1
                for p,label in zip(item['pairs'],record['pairs'],strict=True):
                    pair=uncode(p['pair'])
                    q,c=reprice(e,menu-pair)
                    g=q-value if q is not None else None
                    target=tuple(label) if h else (p['gap'],p['volume'])
                    check((g,c)==target,'counterfactual')
                    n+=1
                    if h==0:
                        for x in pair:
                            check(reprice(e,menu-{x})[0]==value,'nonminimal blocker')
                            n+=1
    print('verified',panel,n,'scalar repricings',flush=True)


if __name__=='__main__':
    root,archive=map(lambda p:Path(p).resolve(),sys.argv[1:3])
    for panel in PANELS:collect(root,archive,panel,directory(archive,panel))
