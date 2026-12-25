"""Acquire T35 local continuations. Seal archive forecasts at the same parents."""
from pathlib import Path
from time import perf_counter_ns,process_time_ns
from unittest.mock import patch

from a15_founder import check
from a15_founder_native import digest as file_hash
from t26_acquire import TOOL,BINARY
from t28_founders import HERE,manifest,seal
from t29_live_open import save
from t31_live_open import before
from t34_grants import seeds
from t34_sets import FILES as SETS
from t35_founders import T34,cohort,PUBLIC
from t35_prefix import attest,evidence
from t35_rule import SCOPES,plan,rank,name,prediction
from t35_signal import Signal,rematches
import t33_grants as parent
import t34_grants as prior

SOURCES = ('t35_grants.py','t35_prefix.py','t35_signal.py','t34_sets.py',*prior.SOURCES)
FIRST = ('t35-triggers.tsv','t35-first.tsv','t35-votes.tsv','rights.tsv','banks.tsv')
SECOND = ('t35-screens.tsv','t35-seconds.tsv','first-states.tsv','t35-early.tsv')
THIRD = ('t35-thirds.tsv','t35-seeds.tsv','t35-repeat-draws.tsv','second-states.tsv','t35-late.tsv')
TIMES = 't35-clock.tsv'
PUBLIC_ROWS = tuple(n for n in (*FIRST,*SECOND,*THIRD) if n.startswith('t35-'))
LOCKS = parent.LOCKS


def historical(root):
    check(file_hash(root/BINARY)==TOOL,'changed binary')
    old = root/T34
    pub = PUBLIC.parent/'A34-B34'
    tag = 't34-archive.sha256'
    check((old/tag).read_bytes()==(pub/tag).read_bytes(),'changed T34 archive')
    prior.verify(root,old)
    check((old/tag).read_text()==manifest(old,[*('live/'+k for k in LOCKS),
          'analysis/sources.sha256','analysis/tables.sha256']),'T34 receipt mismatch')
    check(manifest(old/'sets',SETS)==manifest(pub,SETS),'T34 additions changed')
    return manifest(root,[BINARY,T34+'/'+tag,*(T34+'/sets/'+x for x in SETS)])


def files(folder):
    for pattern in ('donors.tsv','native/*.in','native/*.tsv','donor/*/start.pb',
                    'donor/*/offer/witness.pb'):
        yield from folder.glob(pattern)


def physical(folder):
    jobs = [p.relative_to(folder) for scope in SCOPES for p in files(folder/name(scope))]
    return manifest(folder,['states.tsv','menus.tsv','third.sha256',*jobs])


def verify(root,out):
    base = out/'live'
    attest(root,out)
    values = (evidence(out),historical(root),manifest(HERE,SOURCES),manifest(base,(*LOCKS[:3],*FIRST)),
              manifest(base,('first.sha256',*SECOND)),manifest(base,('second.sha256',*THIRD)),
              physical(base))
    for k,data in zip(LOCKS,values,strict=True):
        check((base/k).read_text()==data,'changed T35 lock '+k)


def initial(root,out,scope):
    _,g,l = scope
    with cohort():
        return before(root,out/'founders/live',g,l)


class Anchor(parent.Anchor):
    """Reuse paid repairs, diagnoses and native instruments from T33 and T34."""
    def __init__(self,root,out,scope):
        with patch.object(parent,'initial',initial):
            super().__init__(root,out,scope)
        _,g,l = scope
        self.parent = self.trigger['parent'] = f'T35/{g}/lane{l}/2'

    def record(self,*args,**kwargs):
        row = super().record(*args,**kwargs)
        tag = row['state']
        row['state'] = 'T35/'+tag.removeprefix('T33/')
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

    def forecasts(self,signal,picks=None):
        for trial in self.first:
            if picks is None:
                prior,state,_ = self.second[trial,1]
            else:
                prior,state,_ = self.third[trial,picks[trial]]
            yield from signal.forecasts(prior,self.menu(state),self.bank)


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
    signal = Signal(root)
    anchors = [Anchor(root,out,key) for key in SCOPES]
    offers,votes,rights,banks = [],[],[],[]
    for x in anchors:
        x.prepare(offers,votes,rights,banks)
    triggers = [x.trigger for x in anchors]
    check(len(triggers)==20 and len(offers)==80,'incomplete panel')
    for f,rows in zip(FIRST,(triggers,offers,votes,rights,banks),strict=True):
        save(folder/f,rows)
    seal(folder/LOCKS[3],manifest(folder,(*LOCKS[:3],*FIRST)))
    print('T35 first draws sealed',file_hash(folder/LOCKS[3]),flush=True)
    tick('freeze')
    ledger,screens,draws,early = [],[],[],[]
    for x in anchors:
        x.repair(ledger,screens,draws)
        early.extend(x.forecasts(signal))
        print('T35 repaired',name(x.scope),len(x.memo),flush=True)
    for f,rows in zip(SECOND,(screens,draws,ledger,early),strict=True):
        save(folder/f,rows)
    seal(folder/LOCKS[4],manifest(folder,('first.sha256',*SECOND)))
    print('T35 votes and early forecasts sealed',file_hash(folder/LOCKS[4]),flush=True)
    tick('repair')
    draws,late = [],[]
    picks = {v['trial']:v['tolerance'] for v in screens}
    for x in anchors:
        x.buy(ledger,draws)
        late.extend(x.forecasts(signal,picks))
        print('T35 purchased',name(x.scope),len(x.memo),flush=True)
    plans = seeds(ledger)
    pairs = rematches(root,ledger,plans)
    for f,rows in zip(THIRD,(draws,plans,pairs,ledger,late),strict=True):
        save(folder/f,rows)
    seal(folder/LOCKS[5],manifest(folder,('second.sha256',*THIRD)))
    print('T35 thirds and late forecasts sealed',file_hash(folder/LOCKS[5]),flush=True)
    tick('purchase')
    menus = []
    for x in anchors:
        x.finish(ledger,menus)
        print('T35 third grants',name(x.scope),len(x.memo),len(x.charts),flush=True)
    save(folder/'states.tsv',ledger)
    save(folder/'menus.tsv',menus)
    seal(folder/LOCKS[6],physical(folder))
    tick('complete')
    save(folder/TIMES,clocks)
    verify(root,out)
    print('T35 raw',len(ledger),file_hash(folder/'raw.sha256'),flush=True)


if __name__=='__main__':
    import sys
    acquire(Path(sys.argv[2]).resolve(),Path(sys.argv[1]).resolve())
