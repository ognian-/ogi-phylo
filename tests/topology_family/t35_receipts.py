"""Reconstruct the T35 extended histories from physical and transfer receipts."""
from collections import Counter,defaultdict
from random import Random

from a15_founder import Experiment,check
from a15_founder_native import read
from t19_replan import literal_tree
from t20_menu import encode,decode
from t24_predict import distribution
from t28_live_run import COST
from t29_live_open import save
from t33_audit import eq
from t34_audit import Receipts,grant_row,permissions
from t34_cache import Quotes
from t34_sets import Queries
from t35_founders import T34
from t35_rule import EXAMPLES,ARCHIVE
from t35_signal import inventory
from u30_payments import digest,masks

FILES = ('t35-access.tsv','t35-repeats.tsv','t35-extended-jobs.tsv','t35-deltas.tsv',
         't35-extended-quotes.tsv','singletons.tsv','deletions.tsv','t35-sets.tsv')


def check_signal(e,solve,item,r,prior,menu,bank,i):
    words = (e.n+63)//64
    p,n,k = int(prior['price']),int(prior['count']),int(prior['room'])
    absent = sorted(name for name in item.addition if name not in menu)
    a = len([x for x in absent if x in bank])
    physical = literal_tree(item.tree)
    subset = all(x in menu for x in physical)
    eq(r,trial=prior['trial'],parent=prior['state'],version=prior['version'],entry=item.entry,
       ordinal=i,event=item.event,source=item.tree.key.hex(),price=p,count=n,room=k,
       missing=len(absent),outside=len(absent)-a,available=a if k else 0,
       legal=int(k>=len(absent)==a),present=int(subset),winner=int(subset and e.score(item.tree)==p),
       gate=3*words*(len(item.addition)+len(absent)+e.n-1)+3+int(subset)*e.n*len(e.columns))
    # Permission results are verified before the hypothetical extended queries.
    singles = []
    fee = 2*max(0,len(absent)-1)
    for x in absent:
        q,m,work = solve(menu|{x})
        fee += 3*words*(len(menu)+1)+work*len(e.columns)
        singles.append(dict(parent=prior['state'],entry=item.entry,name=encode([x]),
                            bank=int(x in bank),fits=int(k>0),p=q,n=m,joins=work))
    q,m = min([(z['p'],-z['n']) for z in singles],default=(p,-n))
    full = menu|item.addition
    y,z,j = solve(full)
    eq(r,single_price=q,single_count=-m,single_fee=fee,full_price=y,full_count=z,
       full_fee=j*len(e.columns)+len(full)*3*words)
    return singles


def repeats(root,folder):
    historical = read(root/T34/'live/t34-screens.tsv')
    picks = {v['trial']:(int(v['tolerance']),int(v['wide'])) for v in historical}
    targets = [('prior',t,8,picks[t]) for t in EXAMPLES]
    for r in read(folder/'t35-seeds.tsv'):
        if r['attempts']=='4' and r['roomier']!='-' and len(targets)<6:
            targets.append(('new',r['trial'],4,(int(r['champion'][-1]),int(r['roomier'][-1]))))
    expected = []
    for mode,t,runs,slots in targets:
        prefix = 'T34' if mode=='prior' else 'T35'
        for j in range(runs):
            for side,i in enumerate(slots):
                expected.append((mode,t,j,side,f'{prefix}/{t}/purchase/{i}'))
    rows = read(folder/'t35-repeat-draws.tsv')
    result = {}
    for r,(mode,t,j,side,x) in zip(rows,expected,strict=True):
        eq(r,panel=mode,trial=t,j=j,side=side,parent=x)
        result[f'repeat-{mode}-{t}-{j}',side] = r
    return result


def changes(solve,library,events,states,menus,banks):
    examples,deletions = [],[]
    local = defaultdict(list)
    stock = {item.addition:k for k,item in library.items()}
    for r in events:
        if r['source']=='-':
            continue
        prev = states[r['parent']]
        old,now = (menus[z['grammar']] for z in (prev,r))
        diff = now-old
        p,n,q,m = (int(z[k]) for z in (prev,r) for k in ('price','count'))
        check(len(diff)==int(r['fresh']) and old<=now and p>=q and
              (p!=q or n<=m) and (diff or (p,n)==(q,m)),'lost grant')
        if diff and r['stage'] not in ('early','late'):
            local[diff].append(r)
        needed = mass = fees = 0
        for x in sorted(diff):
            v,h,work = solve(now-{x})
            check(q<=v<=p and (q!=v or h<=m),'bad deletion')
            needed += v!=q
            mass += (v,h)!=(q,m)
            fees += work
            deletions.append(dict(state=r['state'],name=encode([x]),price=v,count=h,joins=work))
        hit = [k for k,item in library.items() if item.addition<=now and not item.addition<=old]
        examples.append(dict(state=r['state'],parent=prev['state'],stage=r['stage'],
                new=len(diff),before=p,mass_before=n,price=q,count=m,room=r['room'],donor=r['after'],
                bank=len(diff&banks[r['bank']]),physical_set=digest(encode(diff)) if diff else '-',
                template=stock.get(diff,'-'),completed=','.join(hit) or '-',
                required=needed,changed=mass,deletion_work=fees))
    prior = frozenset.union(*stock)
    sets = []
    for diff,records in local.items():
        usage = Counter(r['stage'] for r in records)
        sets.append(dict(entry=digest(encode(diff)),first=records[0]['state'],
                    n=len(diff),prior=int(diff in stock),seen_names=len(diff&prior),
                    **{k:usage[k] for k in ('grant1','grant2','grant3','return','repeat')},
                    productions=encode(diff)))
    return examples,deletions,sets


def reader(root,out,dest,jobs):
    e,solve = Experiment(root),Queries(root)
    folder,ext = out/'live',out/'extension'
    items = inventory(root)
    local,extra = read(folder/'states.tsv'),read(ext/'states.tsv')
    states,menus,banks,flags = {},{}, {},defaultdict(lambda:defaultdict(dict))
    for src,cohort in ((folder,'T35'),(root/T34/'live','T34')):
        for r in read(src/'states.tsv'):
            if cohort=='T35' or (r['trial'] in EXAMPLES and r['stage']=='purchase'):
                states[r['state']] = r
        for r in read(src/'rights.tsv'):
            k = cohort,r['panel'],r['group'],r['lane']
            rule, = decode(r['production'])
            flags[k][r['kind']][rule] = int(r['bit'],16)
        for r in read(src/'banks.tsv'):
            banks[r['bank']] = decode(r['productions'])
    for src in (folder,ext,root/T34/'live'):
        for r in read(src/'menus.tsv'):
            check(digest(r['names'])==r['grammar'],'invalid menu code')
            menus[r['grammar']] = decode(r['names'])
    votes = {r['trial']:r for r in read(folder/'t35-screens.tsv')}
    signals,singles = {},[]
    expected = []
    for stage in ('early','late'):
        rows = read(folder/f't35-{stage}.tsv')
        check(len(rows)==320,'wrong access panel')
        for j,(trial,v) in enumerate(votes.items()):
            prefix = f'T35/{trial}/'
            parent = prefix+('repair/0' if stage=='early' else 'purchase/'+v['tolerance'])
            prev = states[parent]
            order = list(ARCHIVE)
            Random('T35/archive/'+trial).shuffle(order)
            proposals = rows[j*4:j*4+4]
            for i,(r,key) in enumerate(zip(proposals,order,strict=True),1):
                singles.extend(check_signal(e,solve,items[key],r,prev,menus[prev['grammar']],
                                              banks[prev['bank']],i))
                signals[stage,trial,i] = r
                expected.append((stage,trial,i,parent))
                if stage=='early':
                    expected.append(('refill',trial,i,f'{prefix}early/{i}'))
            for mode in ('blind','single','full'):
                rank = lambda v:(int(v[mode+'_price']),-int(v[mode+'_count']))
                choice = proposals[0] if mode=='blind' else min(proposals,key=rank)
                check([r for r in proposals if r[mode]=='1']==[choice],'wrong selection')
    rematch = repeats(root,folder)
    check(read(ext/'purchased.tsv')==extra[:len(expected)],'changed archive purchases')
    roster = read(ext/'t35-returns.tsv')
    expected.extend(('return',t,i,f'T35/{t}/refill/{i}') for t in votes for i in range(1,5))
    expected.extend(('repeat',t,i,s['parent']) for (t,i),s in rematch.items())
    check(len(expected)==len(extra)==1280+len(rematch) and len(roster)==320+len(rematch),
          'wrong transfer panel')
    draws = iter(roster)
    receipt = Receipts(e,jobs)
    counts,curves,pools = Counter(),{},{}
    transfer,controls = [],[]
    for r,(stage,trial,i,parent) in zip(extra,expected,strict=True):
        prev = states[parent]
        prefix = 'T34' if parent.startswith('T34/') else 'T35'
        ks = (prefix,prev['panel'],prev['group'],prev['lane'])
        eq(r,trial=trial,ordinal=i,state=f'T35/{trial}/{stage}/{i}',stage=stage,parent=parent,
           panel=prev['panel'],group=prev['group'],lane=prev['lane'])
        old,menu = menus[prev['grammar']],menus[r['grammar']]
        alphabet = flags[ks]
        opt = alphabet['optional']
        paid,owed,_ = permissions(prev,prev,alphabet,old)
        held,due,buy = permissions(r,prev,alphabet,menu)
        bill = Counter({k:int(prev[k]) for k in COST})
        counts[stage] += 1
        if stage=='refill':
            check(not old&buy and menu==old|buy and paid|buy==held and owed==due,
                  'illegal archive purchase')
            if ks not in curves:
                curves[ks] = Quotes(e,banks[prev['bank']],opt)
            bill['quote'] += curves[ks].quote(prev,old,paid,owed,buy,(int(r['price']),int(r['count'])))
            counts['purchase_active'] += bool(buy)
            eq(r,source='-',released=0,old_released=0,fresh=0)
        elif stage in ('early','late'):
            s = signals[stage,trial,i]
            item = items[s['entry']]
            d,grant = receipt.inputs[r['source']]
            receipt.sources.add(r['source'])
            check(d==item.donor and grant==item.grant and menu==old|grant and
                  not buy and held==paid-grant and due==owed-grant and
                  masks(opt,r['released'])==paid&grant,'legacy permissions leaked')
            eq(r,rank='-',source=s['source'],source_price=d['price'],after=d['after'],
               donor=d['key'],fresh=len(grant-old),old_released=len(grant&owed))
            bill.update(tbr=int(d['tbr']),profile=int(d['profile']),
                        sample=len(literal_tree(item.tree))*3*((e.n+63)//64))
            counts['optional'] += len(paid&grant)
            counts['inherited'] += len(owed&grant)
            transfer.append(dict(stage=stage,state=r['state'],trial=trial,ordinal=i,entry=s['entry'],
                template=s['missing'],other=len(grant-old-item.addition),released=len(grant&paid),
                inherited=len(grant&owed),new=r['fresh'],old_price=s['price'],old_count=s['count'],
                old_room=s['room'],price=r['price'],count=r['count'],room=r['room'],
                exact_score=int(s['full_price']==r['price']),
                exact_mass=int((s['full_price'],s['full_count'])==(r['price'],r['count']))))
        else:
            if old not in pools:
                pools[old] = distribution(e,old)
            p,n,pick,work = pools[old]
            eq(prev,price=p,count=n)
            if stage=='return':
                token = f'T35/{trial}/third/0'
            else:
                rep = rematch[trial,i]
                token = "T35/repeat/{}-{}/{}".format(rep['panel'],rep['trial'],rep['j'])
            j = Random(token).randrange(n)
            tree = pick(j)
            fee = work+e.n*len(e.columns)+(2*e.n-1)*((e.n+63)//64)
            eq(next(draws),parent=parent,trial=trial,stage=stage,ordinal=i,version=prev['version'],
               price=p,count=n,rank=j,draw=fee,source=tree.key.hex())
            bill,_,_ = grant_row(e,r,receipt,(prev,old,paid,owed,bill),(menu,held,due,buy),
                                 tree,j,fee,set(),counts,opt)
            if stage=='repeat':
                eq(rep,parent=parent,rank=j,version=prev['version'],price=p,count=n)
                controls.append(dict(**rep,state=r['state'],source=r['source'],price_after=r['price'],
                     count_after=r['count'],room_after=r['room'],tbr=r['tbr'],profile=r['profile'],
                     work=r['grammar_work']))
        receipt.install(r,menu,bill,stage!='refill' or bool(buy))
        eq(r,**{k:bill[k] for k in COST},grammar_work=sum(bill[k] for k in COST[2:]))
        check(r['state'] not in states,'aliased visit')
        states[r['state']] = r
    counts['grant3'] = sum(counts[k] for k in ('early','late','repeat','return'))
    stats = receipt.close(('extended','-','-'),len(extra),counts)
    quotes = [r for s in curves.values() for r in s.rows]
    changeset,deleted,sets = changes(solve,items,local+extra,states,menus,banks)
    check(len(transfer)==640 and len(quotes)==320 and len(changeset)==1680+len(rematch),
          'unmatched controls')
    for f,rows in zip(FILES,(transfer,controls,[stats],changeset,quotes,singles,deleted,sets),strict=True):
        save(dest/f,rows)
    print('T35 verified',len(extra),'extended visits,',len(singles),'singletons,',len(deleted),
          'deletions',flush=True)
