"""Retrospective T34 inventory of productive grants. No policy receives extra rights."""
from argparse import ArgumentParser
from collections import Counter
from pathlib import Path
from tempfile import TemporaryDirectory
from types import SimpleNamespace

from a15_founder import Experiment,check
from a15_founder_native import digest as sha,read
from t18_policy import price
from t20_menu import encode,decode
from t29_live_open import save
from t34_founders import PUBLIC,T33
from u30_payments import digest

FILES = ('t34-sets.tsv','t34-sets-events.tsv','t34-sets-coverage.tsv')


class Queries:
    """Count vector joins through the exterior edge. Charge repeats in full."""
    def __init__(self,root):
        e = Experiment(root)
        self.e = SimpleNamespace(tips=e.tips,full=e.full,fitch=self)
        self.leaves,self.evaluate = e.fitch.leaves,e.fitch.join
        self.memo = {}
        self.visits = 0

    def join(self,x,y):
        self.visits += 1
        return self.evaluate(x,y)

    def __call__(self,menu):
        if menu not in self.memo:
            self.visits = 0
            p,n,inside = price(self.e,menu)
            check(self.visits>inside,'missing exterior')
            self.memo[menu] = p,n,self.visits
        return self.memo[menu]


def pins(path):
    return {f:h for h,f in (s.split('  ',1) for s in path.read_text().splitlines())}


def load(where,tag,states,menus,banks):
    folder = where/'live'
    top = pins(PUBLIC.parent/f'A{tag}-B{tag}'/f't{tag}-archive.sha256')
    for lock,names in [('first',('banks.tsv',)),('raw',('menus.tsv','states.tsv'))]:
        if tag==34 and lock=='raw':
            names = (*names,'regression.tsv')
        f = lock+'.sha256'
        check(sha(folder/f)==top['live/'+f],'changed seal '+f)
        expected = pins(folder/f)
        check(all(sha(folder/n)==expected[n] for n in names),'changed set source')
    for dest,name,field in [(menus,'menus','names'),(banks,'banks','productions')]:
        for r in read(folder/(name+'.tsv')):
            label = r['grammar' if name=='menus' else 'bank']
            x = decode(r[field])
            check(digest(encode(x))==label and dest.setdefault(label,x)==x,'bad menu')
    rows = read(folder/'states.tsv')
    if tag==34:
        rows.extend(read(folder/'regression.tsv'))
    for r in rows:
        key = r['state']
        check(key.startswith(f'T{tag}/') and key not in states,'aliased visit')
        states[key] = r


def inventory(out,root,dest):
    states,menus,banks = {},{},{}
    load(root/T33,33,states,menus,banks)
    load(out,34,states,menus,banks)
    count = Queries(root)
    additions = {}
    totals = Counter()
    for k,r in states.items():
        if not r['stage'].startswith('grant'):
            continue
        a = states[r['parent']]
        old,last = menus[a['grammar']],menus[r['grammar']]
        gain = int(a['price'])-int(r['price'])
        fresh = last-old
        check(old<=last and len(fresh)==int(r['fresh']) and
              a['bank']==r['bank'] and int(r['source_price'])==int(a['price']),
              'illegal physical edge')
        panel = ('prior' if k.startswith('T33/') else
                 'new' if r['panel'] in ('fresh','reserve') else r['panel'])
        totals[panel] += 1
        if not fresh:
            check(not gain and r['count']==a['count'],'unexplained gain')
            continue
        check(gain>=0,'lost incumbent')
        additions[k] = panel,fresh
    check(totals==dict(prior=828,new=720,repeat=216,regression=64),'missing edge')
    prior = {d for tag,d in additions.values() if tag=='prior'}
    seen = {d for _,d in additions.values()}
    names = {d:digest(encode(d)) for d in seen}
    history = frozenset.union(*prior)
    events,summary,proposals = [],[],[]
    for key,(panel,d) in additions.items():
        r = states[key]
        a = states[r['parent']]
        old,full,bank = menus[a['grammar']],menus[r['grammar']],banks[r['bank']]
        p,n,work = count(old)
        q,m,fee = count(full)
        check((p,n,q,m)==tuple(int(t[k]) for t in (a,r) for k in ('price','count')),'bad price')
        required = mass = 0
        for i,k in enumerate(sorted(d)):
            val,size,extra = count(full-{k})
            check(q<=val<=p and (val!=q or size<=m),'nonmonotone deletion')
            required |= (val!=q)<<i
            mass |= ((val,size)!=(q,m))<<i
            work += extra
        price_old,size_old,last_fee = count(old|history)
        events.append(dict(panel=panel,state=key,parent=a['state'],stage=r['stage'],entry=names[d],
            new=len(d),bank=len(d&bank),from_prior=len(d&history),price=p,after=q,winners=m,
            donor_price=r['after'],required=required.bit_count(),required_mask=format(required,'x'),
            changed=mass.bit_count(),changed_mask=format(mass,'x'),prior_price=price_old,
            prior_count=size_old,joins=work+fee+last_fee))
    for d,key in sorted(names.items(),key=lambda z:z[1]):
        records = [r for r in events if r['entry']==key]
        summary.append(dict(entry=key,n=len(d),from_prior=len(d&history),
            **{p:sum(r['panel']==p for r in records) for p in totals},
            improved=sum(r['price']>r['after'] for r in records),
            physical=sum(int(r['donor_price'])==r['after'] for r in records),
            all_required=sum(r['required']==len(d) for r in records),
            outside=sum(r['bank']==0 for r in records),productions=encode(d)))
    for k,r in states.items():
        if not k.startswith('T34/') or r['panel'] not in ('fresh','reserve') or (
                r['stage']!='trigger' or not r['trial'].endswith('-0')):
            continue
        menu,bank = menus[r['grammar']],banks[r['bank']]
        p,n,work = count(menu)
        check((p,n)==(int(r['price']),int(r['count'])),'wrong baseline')
        for d,key in sorted(names.items(),key=lambda z:z[1])+[(history,'prior-union')]:
            q,m,fee = count(menu|d)
            proposals.append(dict(group=r['group'],lane=r['lane'],source=r['parent'],entry=key,
                       from_prior=int(d<=history),absent=len(d-menu),outside=len(d-menu-bank),
                       price=p,count=n,proposed=q,winners=m,joins=work+fee))
    check(len(proposals)==20*(len(seen)+1),'missing counterfactual')
    for f,data in zip(FILES,(summary,events,proposals),strict=True):
        save(dest/f,data)
    print('T34 retrospective',dict(totals),len(events),'changed',len(seen),'sets',
          len(count.memo),'distinct priced menus')


if __name__=='__main__':
    cli = ArgumentParser(description=__doc__)
    cli.add_argument('--check',action='store_true')
    cli.add_argument('out',type=Path)
    cli.add_argument('root',type=Path)
    args = cli.parse_args()
    base = args.out/'sets'
    with TemporaryDirectory() as work:
        dest = Path(work) if args.check else base
        dest.mkdir(exist_ok=True)
        inventory(args.out,args.root,dest)
        if args.check:
            check(all((dest/f).read_bytes()==(base/f).read_bytes()==(PUBLIC/f).read_bytes()
                      for f in FILES),'changed inventory')
