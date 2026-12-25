"""Price four frozen additions on each live grammar without editing the ledger."""
from dataclasses import dataclass

from a15_founder import Experiment,check
from a15_founder_native import read
from t19_replan import literal_tree
from t20_menu import encode,decode
from t22_audit import physical
from t24_predict import distribution
from t28_founder_report import verify_donation
from t28_live_open import words
from t34_founders import T33
from t34_sets import Queries
from t35_founders import T34
from t35_rule import ARCHIVE,EXAMPLES,repeated,shuffle,ordered
from u30_payments import digest


@dataclass(frozen=True)
class Archive:
    entry: str
    event: str
    tree: object
    donor: dict
    addition: frozenset
    grant: frozenset


def inventory(root):
    """Match the first occurrence of each digest to a pinned physical donor."""
    e = Experiment(root)
    folder = root/T34/'sets'
    sets = {r['entry']:decode(r['productions']) for r in read(folder/'t34-sets.tsv')}
    check(tuple(sets)==ARCHIVE and all(digest(encode(x))==k for k,x in sets.items()),
          'changed transfer library')
    first = {}
    for r in read(folder/'t34-sets-events.tsv'):
        first.setdefault(r['entry'],r['state'])
    entries = {}
    for base in (T33,T34):
        src = root/base/'live'
        states = {r['state']:r for r in read(src/'states.tsv')}
        menus = {r['grammar']:decode(r['names']) for r in read(src/'menus.tsv')}
        for k,key in first.items():
            if key not in states:
                continue
            r = states[key]
            parent = states[r['parent']]
            old = menus[parent['grammar']]
            p,n,pick,_ = distribution(e,old)
            tree = pick(int(r['rank']))
            check((p,n)==(int(parent['price']),int(parent['count'])) and
                  tree.key.hex()==r['source'] and literal_tree(tree)<=old and e.score(tree)==p,
                  'foreign archived input')
            where = src/'-'.join(r[h] for h in ('panel','group','lane'))
            d, = [v for v in read(where/'donors.tsv') if v['source']==r['source']]
            raw = where/'donor'/d['source']
            verify_donation(raw/'start.pb',raw/'offer',d['start_pb'],d['witness_pb'],
                            d['profile'],d['tbr'],d['price'],d['after'])
            grant = physical(e,d)
            check(k not in entries and d['key']==r['donor'] and old|grant==menus[r['grammar']]
                  and grant-old==sets[k],'changed originating grant')
            entries[k] = Archive(k,key,tree,d,sets[k],grant)
    check(entries.keys()==sets.keys(),'missing source')
    return entries


class Signal:
    def __init__(self,root):
        self.items = inventory(root)
        self.solve = Queries(root)
        self.e = Experiment(root)

    def forecasts(self,parent,menu,bank):
        """Check rights and permissions first. Price only for extended access."""
        e,trial = self.e,parent['trial']
        width = 3*words(e)
        p,n = int(parent['price']),int(parent['count'])
        rows = []
        for i,k in enumerate(shuffle(trial),1):
            item = self.items[k]
            missing = item.addition-menu
            source = literal_tree(item.tree)
            absent = missing-bank
            room = int(parent['room'])
            legal = not absent and len(missing)<=room
            present = source<=menu
            winner = present and e.score(item.tree)==p
            gate = width*(len(item.addition)+len(missing)+len(source))+3
            # A basic unit is one mask word, column join, or scalar comparison.
            gate += present*e.n*len(e.columns)
            variants = []
            for name in sorted(missing):
                x,y,j = self.solve(menu|{name})
                variants.append((x,-y,j))
            if variants:
                sp,sm,_ = min(variants)
                sn = -sm
            else:
                sp,sn = p,n
            fp,fn,joins = self.solve(menu|missing)
            single = sum(j*len(e.columns)+width*(len(menu)+1) for _,_,j in variants)
            single += 2*max(0,len(missing)-1)
            full = joins*len(e.columns)+width*(len(menu)+len(missing))
            rows.append(dict(trial=trial,parent=parent['state'],version=parent['version'],
                ordinal=i,entry=k,event=item.event,source=item.donor['source'],
                price=p,count=n,room=room,missing=len(missing),outside=len(absent),
                available=len(missing-absent)*int(room>0),legal=int(legal),present=int(present),
                winner=int(winner),single_price=sp,single_count=sn,full_price=fp,full_count=fn,
                gate=gate,single_fee=single,full_fee=full))
        for mode in ('blind','single','full'):
            pick, = ordered(rows,mode)
            for r in rows:
                r[mode] = int(r is pick)
        return rows


def rematches(root,states,seeds):
    """The draw is fixed by the exact prior version and the integer rank."""
    folder = root/T34/'live'
    old = read(folder/'states.tsv')
    filters = {r['trial']:r for r in read(folder/'t34-screens.tsv')}
    fresh = [r for r in seeds if r['attempts']==4 and r['roomier']!='-'][:4]
    pairs = [('prior',t,[int(filters[t][k]) for k in ('tolerance','wide')],8) for t in EXAMPLES]
    for r in fresh:
        indices = [int(r[k].split('/')[-1]) for k in ('champion','roomier')]
        pairs.append(('new',r['trial'],indices,4))
    records = []
    for mode,t,indices,runs in pairs:
        choices = {int(r['ordinal']):r for r in (old if mode=='prior' else states)
                   if r['trial']==t and r['stage']=='purchase'}
        check(indices[0]!=indices[1],'unmatched controls')
        tag = mode+'-'+t
        for j in range(runs):
            for side,i in enumerate(indices):
                r = choices[i]
                records.append(dict(panel=mode,trial=t,j=j,side=side,parent=r['state'],
                               price=r['price'],count=r['count'],version=r['version'],
                               rank=repeated(tag,j,int(r['count']))))
    return records
