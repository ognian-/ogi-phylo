"""Three successive blind grants. Freeze the entire panel before each grant."""
from collections import Counter,defaultdict
from pathlib import Path
from time import perf_counter_ns,process_time_ns

from a15_founder import check,table
from a15_founder_native import digest as file_hash,read
from t19_replan import literal_tree
from t20_menu import encode
from t24_predict import exposed,distribution
from t25_install import DONORS
from t26_acquire import TOOL,BINARY
from t28_founders import HERE,manifest,seal
from t28_live_open import EMPTY,words
from t28_live_run import ExperimentRun,State,COST,units
from t29_live_open import save
from t30_forecast import openings
from t30_forecast_neutral import contrast
from t31_live_open import before
from t32_plan import T31,draw_cost
from t33_founders import T32,cohort
from t33_prefix import attest,evidence
from t33_rule import SCOPES,plan,rank,name,decide
from u30_payments import digest,room

SOURCES = ('t33_grants.py','t33_prefix.py','t29_live_open.py','t30_forecast_neutral.py',
           'u30_payments.py','t20_menu.py','t30_founder_states.py','t31_founder_report.py')
FIRST = ('t33-triggers.tsv','t33-first.tsv','t33-votes.tsv','rights.tsv','banks.tsv')
SECOND = ('t33-screens.tsv','t33-seconds.tsv','first-states.tsv')
THIRD = ('t33-thirds.tsv','second-states.tsv')
STATES = 'states.tsv'
MENU = 'menus.tsv'
TIMES = 't33-clock.tsv'
PUBLIC = tuple(n for n in (*FIRST,*SECOND,*THIRD) if n.startswith('t33-'))
LOCKS = ('founders.sha256','inputs.sha256','source.sha256','first.sha256','second.sha256',
         'third.sha256','raw.sha256')


def historical(root):
    check(file_hash(root/BINARY)==TOOL,'changed binary')
    names = [BINARY,T32+'/t32-first.tsv',T32+'/t32-second.tsv',
             T31+'/temporal/founder-release/t31-founder-states.tsv',T31+'/exchange/triggers.tsv',
             T31+'/live/t31-live-actions.tsv']
    names += [p.relative_to(root) for p in (root/T31/'temporal').glob('*-*/*.tsv')]
    return manifest(root,names)


def physical(folder):
    files = [STATES,MENU,'third.sha256']
    for scope in SCOPES:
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
        check((base/k).read_text()==data,'changed T33 lock '+k)


def initial(root,out,scope):
    panel,g,l = scope
    if panel=='fixed':
        return before(root,root/T31/'live',g,l)
    with cohort():
        return before(root,out/'founders/live',g,l)


class Anchor(ExperimentRun):
    """Reuse the T28 one-pass donor and paid quotation implementation."""
    def __init__(self,root,out,scope):
        self.scope = scope
        self.tool = root/BINARY
        panel,g,l = scope
        self.group = g
        self.folder = out/'live'/name(scope)
        self.audit = False
        self.memo,self.charts,self.cases,self.donors,self.repairs = {},{},{},[],[]
        self.samples = defaultdict(set)
        self.e,base,self.bank,self.pending,job,ancestry = initial(root,out,scope)
        self.original = State(base,0,int(job['price']),int(job['count']),job['key'],Counter())
        self.s,self.pair = openings(self.e,base,self.bank)
        self.flags = self.s.flags
        self.pre = {r:1<<i for i,r in enumerate(sorted(self.pending))}
        self.tables,self.owned,self.menus = {},{},{}
        self.first,self.second,self.third = {},{},{}
        self.bank_id = digest(encode(self.bank))
        self.parent = f"{'T31' if panel=='fixed' else 'T33'}/{g}/lane{l}/2"
        self.header = dict(panel=panel,group=g,lane=l)
        self.trigger = dict(**self.header,parent=self.parent,grammar=digest(encode(base)),
                            due=digest(encode(self.pending)),bank=self.bank_id,winner=job['key'],
                            price=job['price'],count=job['count'],offers=len(self.pair),
                            pending=len(self.pending),optional=len(self.flags),ancestry=ancestry,
                            **{k:job[k] for k in ('profile','tbr','screen','quotes','chart','probe')})

    def record(self,trial,stage,state,previous=None,grant=EMPTY,ordinal=0):
        label = f'T33/{trial}/{stage}/{ordinal}'
        menu = self.menu(state)
        if menu not in self.menus:
            code = encode(menu)
            self.menus[menu] = digest(code),code
        grammar = self.menus[menu][0]
        parent = self.parent if previous is None else previous['state']
        old = self.pending if previous is None else self.owned[parent]
        prior = self.owned[label] = old-grant
        paid = self.unpack(state.held)
        check(prior<=state.base and not paid&state.base and room(paid,prior)>=0,'invalid obligations')
        payment = digest(encode(paid),encode(prior))
        version = digest(grammar,payment,self.bank_id)
        released = int(previous['held'],16)^state.held if grant else 0
        src,score,j,donor,post = state.details
        return dict(**self.header,trial=trial,stage=stage,ordinal=ordinal,state=label,parent=parent,
                    version=version,grammar=grammar,bank=self.bank_id,payment=payment,
                    held=format(state.held,'x'),inherited=format(sum(self.pre[x] for x in prior),'x'),
                    pending=len(paid)+len(prior),room=room(paid,prior),price=state.score,
                    count=state.count,winner=state.key,buy=format(state.bought,'x'),
                    released=format(released,'x'),old_released=len(old&grant),fresh=state.fresh,
                    source=src,source_price=score,rank=j,donor=donor,after=post,
                    **{k:state.bill[k] for k in COST},grammar_work=units(state.bill))

    def sample(self,state,token,stage,ordinal=0):
        menu = self.menu(state)
        if menu not in self.tables:
            self.tables[menu] = distribution(self.e,menu)
        v,n,pick,fee = self.tables[menu]
        j = rank(token,stage,n,ordinal)
        tree = pick(j)
        check((v,n)==(state.score,state.count) and literal_tree(tree)<=menu and
              self.e.score(tree)==v,'wrong draw support')
        self.remember(tree)
        return tree,j,draw_cost(self.e,fee)

    def prepare(self,offers,votes,rights,banks):
        banks.append(dict(**self.header,bank=self.bank_id,productions=encode(self.bank)))
        for kind,index in (('optional',self.flags),('inherited',self.pre)):
            for rule,bit in index.items():
                rights.append(dict(**self.header,kind=kind,bit=format(bit,'x'),
                                   production=encode([rule])))
        inputs,rows = [],[]
        for trial,side,mask in plan(self.scope,self.pair):
            p,n = self.s.value(mask)
            state = State(self.original.base,mask,p,n,'-',Counter(),bought=mask)
            draw = tree,j,fee = self.sample(state,trial,'first')
            menu = self.menu(state)
            _,strict,neutral,_,bill = exposed(self.e,tree,p,menu,set())
            item = dict(**self.header,trial=trial,origin=side,buy=format(mask,'x'),price=p,count=n,
                        rank=j,source=tree.key.hex(),quote=self.s.tariff(),sample=fee,
                        used=(mask&self.marks(literal_tree(tree))).bit_count(),
                        test=3*words(self.e)*mask.bit_count(),strict=strict,neutral=neutral,full=bill)
            offers.append(item)
            rows.append(item)
            inputs.append((tree,menu))
            self.first[trial] = state,draw
        for i in (0,2):
            a,b = rows[i:i+2]
            switch = len(self.pair)==2 and b['used']>a['used']
            diff = a['neutral']-b['neutral']
            veto = switch and diff>=2
            fee = 0
            if switch:
                check_pair = contrast(self.e,inputs[i:i+2])
                check(check_pair['delta']==diff,'bad veto')
                fee = check_pair['fee']
            probes = sum(r['sample']+r['test'] for r in (a,b))+1 if len(self.pair)==2 else 0
            votes.append(dict(**self.header,a=a['trial'],b=b['trial'],paired=int(len(self.pair)==2),
                              release=b['trial'] if switch else a['trial'],veto=int(veto),
                              decision=b['trial'] if switch and not veto else a['trial'],
                              screen=probes,extra=fee))

    def repair(self,ledger,screens,draws):
        self.folder.mkdir()
        for trial,(choice,draw) in self.first.items():
            a = self.record(trial,'trigger',self.original)
            p,n,key,fee = self.chart(self.menu(choice))
            check((p,n)==(choice.score,choice.count),'wrong installation')
            start = State(choice.base,choice.held,p,n,key,Counter(quote=self.s.tariff(),charts=fee),
                          bought=choice.held)
            b = self.record(trial,'install',start,a)
            one,grant = self.advance(start,draw)
            c = self.record(trial,'grant1',one,b,grant)
            fixed = self.quote(one,trial,5,0)
            d = self.record(trial,'repair',fixed,c)
            ledger.extend((a,b,c,d))
            samples = [self.sample(fixed,trial,'second',i) for i in range(1,5)]
            held = self.unpack(fixed.held)|self.owned[d['state']]
            vote = decide(self.e,self.menu(fixed),held,samples)
            screens.append(dict(**self.header,trial=trial,parent=d['state'],version=d['version'],**vote))
            for i,sample in enumerate(samples,1):
                t,j,cost = sample
                draws.append(dict(trial=trial,parent=d['state'],ordinal=i,rank=j,count=fixed.count,
                                  source=t.key.hex(),draw=cost))
                self.second[trial,i] = d,fixed,sample

    def buy(self,ledger,draws):
        for (trial,i),(prior,fixed,sample) in self.second.items():
            two,grant = self.advance(fixed,sample)
            a = self.record(trial,'grant2',two,prior,grant,i)
            purchased = self.quote(two,trial,5,0)
            b = self.record(trial,'purchase',purchased,a,ordinal=i)
            ledger.extend((a,b))
            draw = t,j,fee = self.sample(purchased,trial,'third')
            draws.append(dict(trial=trial,parent=b['state'],ordinal=i,version=b['version'],
                              mask=b['buy'],room=a['room'],price=purchased.score,count=purchased.count,
                              rank=j,source=t.key.hex(),draw=fee))
            self.third[trial,i] = b,purchased,draw

    def finish(self,ledger,menus):
        for (trial,i),(row,bought,draw) in self.third.items():
            last,grant = self.advance(bought,draw)
            ledger.append(self.record(trial,'grant3',last,row,grant,i))
        self.e.verify(self.samples)
        table(self.folder/'donors.tsv',DONORS,self.donors)
        for h,code in self.menus.values():
            menus.append(dict(**self.header,grammar=h,names=code))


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
    check(len(triggers)==23 and len(offers)==92,'incomplete panel')
    for f,rows in zip(FIRST,(triggers,offers,votes,rights,banks),strict=True):
        save(folder/f,rows)
    seal(folder/LOCKS[3],manifest(folder,(*LOCKS[:3],*FIRST)))
    print('T33 first draws sealed',file_hash(folder/LOCKS[3]),flush=True)
    tick('freeze')
    ledger,screens,draws = [],[],[]
    for x in anchors:
        x.repair(ledger,screens,draws)
        print('T33 repaired',name(x.scope),len(x.memo),flush=True)
    for f,rows in zip(SECOND,(screens,draws,ledger),strict=True):
        save(folder/f,rows)
    seal(folder/LOCKS[4],manifest(folder,('first.sha256',*SECOND)))
    print('T33 four-way votes sealed',file_hash(folder/LOCKS[4]),flush=True)
    tick('repair')
    draws = []
    for x in anchors:
        x.buy(ledger,draws)
        print('T33 purchased',name(x.scope),len(x.memo),flush=True)
    for f,rows in zip(THIRD,(draws,ledger),strict=True):
        save(folder/f,rows)
    seal(folder/LOCKS[5],manifest(folder,('second.sha256',*THIRD)))
    print('T33 third draws sealed',file_hash(folder/LOCKS[5]),flush=True)
    tick('purchase')
    menus = []
    for x in anchors:
        x.finish(ledger,menus)
        print('T33 third grants',name(x.scope),len(x.memo),len(x.charts),flush=True)
    save(folder/STATES,ledger)
    save(folder/MENU,menus)
    seal(folder/LOCKS[6],physical(folder))
    tick('complete')
    save(folder/TIMES,clocks)
    verify(root,out)
    print('T33 raw',len(ledger),file_hash(folder/'raw.sha256'),flush=True)


if __name__=='__main__':
    import sys
    acquire(Path(sys.argv[2]).resolve(),Path(sys.argv[1]).resolve())
