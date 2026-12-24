"""Blind T34 acquisitions, conditional T33 re-draws and staged source seals."""
from collections import Counter
from pathlib import Path
from time import perf_counter_ns,process_time_ns
from unittest.mock import patch

from a15_founder import check
from a15_founder_native import digest as file_hash,read
from t20_menu import decode,encode
from t24_predict import distribution
from t26_acquire import TOOL,BINARY
from t28_founders import HERE,manifest,seal
from t28_live_run import State,COST
from t29_live_open import save
from t31_live_open import before
from t32_plan import draw_cost
from t33_founders import cohort as previous
from t34_founders import T33,cohort,PUBLIC
from t34_prefix import attest,evidence
from t34_rule import SCOPES,REPEATS,plan,rank,name,prediction,choices,regression
from u30_payments import digest,masks
import t33_grants as parent

SOURCES = ('t34_grants.py','t34_prefix.py',*parent.SOURCES)
FIRST = ('t34-triggers.tsv','t34-first.tsv','t34-votes.tsv','rights.tsv','banks.tsv')
SECOND = ('t34-screens.tsv','t34-seconds.tsv','first-states.tsv')
THIRD = ('t34-thirds.tsv','t34-seeds.tsv','t34-regression-draws.tsv','second-states.tsv')
TIMES = 't34-clock.tsv'
PUBLIC_ROWS = tuple(n for n in (*FIRST,*SECOND,*THIRD) if n.startswith('t34-'))
LOCKS = parent.LOCKS
EXAMPLE = 'fresh-2-0-1'
SPECIAL = ('regression',2,0)


def historical(root):
    check(file_hash(root/BINARY)==TOOL,'changed binary')
    old = root/T33
    seal_name = 't33-archive.sha256'
    check((old/seal_name).read_bytes()==(PUBLIC.parent/'A33-B33'/seal_name).read_bytes(),
          'T33 archive mismatch')
    parent.verify(root,old)
    check((old/'analysis/tables.sha256').read_text()==manifest(old/'analysis',
          [line.split('  ',1)[1] for line in (old/'analysis/tables.sha256').read_text().splitlines()]),
          'T33 reports changed')
    check((old/seal_name).read_text()==manifest(old,[*('live/'+k for k in LOCKS),
          'analysis/sources.sha256','analysis/tables.sha256']),'T33 receipt mismatch')
    varied = {('repeat',int(z['group']),int(z['lane'])) for z in read(old/'analysis/t33-anchors.tsv')
              if z['panel']!='fixed' and z['second_price_varies']=='1'}
    check(set(REPEATS)==varied,'transfer panel drift')
    return manifest(root,[BINARY,T33+'/'+seal_name])


def physical(folder):
    files = ['states.tsv','menus.tsv','regression.tsv','third.sha256']
    for scope in [*SCOPES,SPECIAL]:
        path = folder/name(scope)
        for mask in ('donors.tsv','native/*.in','native/*.tsv','donor/*/start.pb',
                     'donor/*/offer/witness.pb'):
            files.extend(p.relative_to(folder) for p in path.glob(mask))
    return manifest(folder,files)


def verify(root,out):
    base = out/'live'
    attest(root,out)
    values = (evidence(out),historical(root),manifest(HERE,SOURCES),manifest(base,(*LOCKS[:3],*FIRST)),
              manifest(base,('first.sha256',*SECOND)),manifest(base,('second.sha256',*THIRD)),
              physical(base))
    for k,data in zip(LOCKS,values,strict=True):
        check((base/k).read_text()==data,'changed T34 lock '+k)


def initial(root,out,scope):
    panel,g,l = scope
    if panel in ('repeat','regression'):
        with previous():
            return before(root,root/T33/'founders/live',g,l)
    with cohort():
        return before(root,out/'founders/live',g,l)


class Anchor(parent.Anchor):
    """Use the T33 purchase and native grant implementation with new draws."""
    def __init__(self,root,out,scope):
        with patch.object(parent,'initial',initial):
            super().__init__(root,out,scope)
        panel,g,l = scope
        cohort_id = 'T33' if panel in ('repeat','regression') else 'T34'
        self.parent = self.trigger['parent'] = f'{cohort_id}/{g}/lane{l}/2'

    def record(self,*args,**kwargs):
        row = super().record(*args,**kwargs)
        tag = row['state']
        row['state'] = 'T34/'+tag.removeprefix('T33/')
        self.owned[row['state']] = self.owned.pop(tag)
        return row

    def prepare(self,*args):
        with patch.multiple(parent,rank=rank,plan=plan):
            super().prepare(*args)

    def repair(self,*args):
        def vote(e,menu,held,draws):
            return prediction(e,menu,held,held&self.flags.keys(),draws)
        with patch.multiple(parent,rank=rank,decide=vote):
            super().repair(*args)

    def buy(self,*args):
        with patch.object(parent,'rank',rank):
            super().buy(*args)

    def redraw(self,root):
        """Keep the original two versions and obligations from T33."""
        folder = root/T33/'live'
        self.folder.mkdir()
        old = {int(r['ordinal']):r for r in read(folder/'states.tsv')
               if r['trial']==EXAMPLE and r['stage']=='purchase'}
        menus = {z['grammar']:decode(z['names']) for z in read(folder/'menus.tsv')
                 if (z['panel'],z['group'],z['lane'])==('fresh','2','0')}
        result = []
        for i in (2,3):
            r = old[i]
            menu = menus[r['grammar']]
            held = self.unpack(int(r['held'],16))
            self.owned[r['state']] = due = masks(self.pre,r['inherited'])
            check(digest(encode(held),encode(due))==r['payment'] and self.bank_id==r['bank'],
                  'wrong regression obligation')
            costs = Counter({k:int(r[k]) for k in COST})
            bought = State(menu-held,int(r['held'],16),int(r['price']),int(r['count']),r['winner'],costs)
            value,n,pick,fee = distribution(self.e,menu)
            check((value,n)==(bought.score,bought.count),'wrong regression population')
            for j in range(32):
                trial = f'regression-{j}'
                k = regression(j,n)
                draw = tree,_,cost = pick(k),k,draw_cost(self.e,fee)
                self.third[trial,i] = r,bought,draw
                result.append(dict(trial=trial,parent=r['state'],ordinal=i,version=r['version'],
                              mask=r['buy'],price=value,count=n,rank=k,source=self.remember(tree),draw=cost))
        return result


def seeds(events):
    branches = {}
    for z in events:
        if z['stage']=='grant2':
            branches.setdefault(z['trial'],{})['grant2',int(z['ordinal'])] = z
    records = []
    for trial,b in branches.items():
        for k in range(1,5):
            best,tight = choices(b,range(1,k+1),'duo')
            first,broad = choices(b,range(1,k+1),'any')
            check(best==first,'proxy changed champion')
            def row(i):
                return b['grant2',i]['state'] if i else '-'
            records.append(dict(trial=trial,attempts=k,champion=row(best),roomier=row(tight),
                                any=row(broad)))
    return records


def acquire(root,out):
    attest(root,out)
    folder = out/'live'
    folder.mkdir()
    seal(folder/LOCKS[0],evidence(out))
    seal(folder/LOCKS[1],historical(root))
    seal(folder/LOCKS[2],manifest(HERE,SOURCES))
    clocks = []
    def tick(tag):
        nonlocal wall,cpu
        clocks.append(dict(stage=tag,wall_ns=perf_counter_ns()-wall,cpu_ns=process_time_ns()-cpu))
        wall,cpu = perf_counter_ns(),process_time_ns()
    wall,cpu = perf_counter_ns(),process_time_ns()
    anchors = [Anchor(root,out,key) for key in SCOPES]
    offers,votes,rights,banks = [],[],[],[]
    for x in anchors:
        x.prepare(offers,votes,rights,banks)
    triggers = [x.trigger for x in anchors]
    check(len(triggers)==26 and len(offers)==104,'incomplete panel')
    for f,rows in zip(FIRST,(triggers,offers,votes,rights,banks),strict=True):
        save(folder/f,rows)
    seal(folder/LOCKS[3],manifest(folder,(*LOCKS[:3],*FIRST)))
    print('T34 first draws sealed',file_hash(folder/LOCKS[3]),flush=True)
    tick('freeze')
    ledger,screens,draws = [],[],[]
    for x in anchors:
        x.repair(ledger,screens,draws)
        print('T34 repaired',name(x.scope),len(x.memo),flush=True)
    for f,rows in zip(SECOND,(screens,draws,ledger),strict=True):
        save(folder/f,rows)
    seal(folder/LOCKS[4],manifest(folder,('first.sha256',*SECOND)))
    print('T34 four-way votes sealed',file_hash(folder/LOCKS[4]),flush=True)
    tick('repair')
    draws = []
    for x in anchors:
        x.buy(ledger,draws)
        print('T34 purchased',name(x.scope),len(x.memo),flush=True)
    fixed = Anchor(root,out,SPECIAL)
    for f,rows in zip(THIRD,(draws,seeds(ledger),fixed.redraw(root),ledger),strict=True):
        save(folder/f,rows)
    seal(folder/LOCKS[5],manifest(folder,('second.sha256',*THIRD)))
    print('T34 third draws sealed',file_hash(folder/LOCKS[5]),flush=True)
    tick('purchase')
    menus,reruns = [],[]
    for x in [*anchors,fixed]:
        x.finish(reruns if x is fixed else ledger,menus)
        print('T34 third grants',name(x.scope),len(x.memo),len(x.charts),flush=True)
    save(folder/'states.tsv',ledger)
    save(folder/'regression.tsv',reruns)
    save(folder/'menus.tsv',menus)
    seal(folder/LOCKS[6],physical(folder))
    tick('complete')
    save(folder/TIMES,clocks)
    verify(root,out)
    print('T34 raw',len(ledger),len(reruns),file_hash(folder/'raw.sha256'),flush=True)


if __name__=='__main__':
    import sys
    acquire(Path(sys.argv[2]).resolve(),Path(sys.argv[1]).resolve())
