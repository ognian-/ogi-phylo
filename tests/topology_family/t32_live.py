"""T32 real grants with direct continuations from a frozen paid repair."""
from argparse import ArgumentParser
from collections import Counter, defaultdict
from pathlib import Path
from random import Random
from tempfile import TemporaryDirectory
from time import perf_counter_ns, process_time_ns

from a15_founder import check, table
from a15_founder_native import digest as file_hash, read
from t19_replan import literal_tree
from t20_menu import encode
from t22_replay import receipts
from t24_predict import distribution
from t25_install import DONORS
from t25_replay import donor
from t26_acquire import TOOL, BINARY
from t28_founders import manifest, seal
from t28_live_open import EMPTY
from t28_live_run import ExperimentRun, State, COST, units
from t29_live_open import save
from t32_plan import opening, draw_cost, freeze, LANES, HERE, T31, PLAN, CLOCK
from u30_payments import digest

SOURCES = ('t32_protocol.txt t32_live.sh t32_live.py t32_plan.py t31_forecast_power.py '
           't31_live_open.py t31_founders.py t30_live_open.py t30_forecast.py '
           't30_forecast_neutral.py t28_live_open.py t28_live_run.py t24_predict.py '
           't21_live.py t21_acquire.py t20_live.py t19_replan.py t19_native.py '
           'a15_founder.py u30_payments.py').split()
INPUTS = ('temporal/t31-founder-probes.sha256 live/t31-forecast-offers.tsv '
          'live/t31-live-actions.tsv live/power/t31-forecast-pressure.tsv '
          'exchange/triggers.tsv exchange/states.tsv exchange/rights.tsv '
          'exchange/menus.tsv live/prospective.sha256').split()
DRAWS = 't32-second.tsv'
PREFIX = 't32-first.tsv'
LEDGER = 't32-states.tsv'
TIMES = 't32-physical-clock.tsv'
RAW = [LEDGER, 't32-rights.tsv', 'menus.tsv', 't32-work.tsv']


def pins(root):
    check(file_hash(root/BINARY)==TOOL, 'changed native engine')
    return manifest(root, [BINARY, *(T31+'/'+x for x in INPUTS)])


def prospective(out):
    return manifest(out,['protocol.sha256','inputs.sha256',*PLAN])


def setup(root,out):
    out.mkdir(parents=True,exist_ok=True)
    check(not any(out.iterdir()), 'expected empty output')
    seal(out/'protocol.sha256',manifest(HERE,SOURCES))
    seal(out/'inputs.sha256',pins(root))
    freeze(root,out,True)
    check(not any(out.glob('lane-*')), 'premature physical evidence')
    seal(out/'prospective.sha256',prospective(out))
    print('T32 frozen first choices',file_hash(out/'prospective.sha256'),flush=True)


def outputs(out):
    files = [*RAW,'second.sha256','prospective.sha256',DRAWS,PREFIX]
    for g,b in LANES:
        folder = out/f'lane-{g}-{b}'
        for pattern in ('donors.tsv','native/*','donor/*/start.pb','donor/*/offer/witness.pb'):
            files.extend(p.relative_to(out) for p in folder.glob(pattern))
    return manifest(out,files)


class Panel(ExperimentRun):
    """Reuse T28's native chart and donor transactions at each old trigger."""

    def __init__(self,root,out,g,b):
        self.tool = root/BINARY
        self.group,self.lane = g,b
        self.folder = out/f'lane-{g}-{b}'
        self.folder.mkdir()
        self.memo,self.charts,self.cases,self.donors,self.repairs = {},{},{},[],[]
        self.samples = defaultdict(set)
        self.audit = False
        self.e,base,self.bank,self.pending,job,s,pair,trigger = opening(root,g,b)
        self.flags = s.flags
        self.prior = {r:1<<i for i,r in enumerate(sorted(self.pending))}
        self.s = s
        self.parent,self.bank_key = trigger['trigger'],trigger['bank']
        self.original = State(base,0,int(job['price']),int(job['count']),job['key'],Counter())
        self.tables,self.menus,self.queues = {},{},{}
        self.entries = {}

    def record(self,trial,offer,stage,state,before=None,grant=EMPTY,index=0):
        label = f'T32/{trial}/{offer}/{stage}/{index}'
        menu = self.menu(state)
        if menu not in self.menus:
            code = encode(menu)
            self.menus[menu] = digest(code),code
        grammar = self.menus[menu][0]
        parent = self.parent if before is None else before['state']
        prev = self.pending if before is None else self.entries[parent]
        inherited = self.entries[label] = prev-grant
        owned = self.unpack(state.held)
        check(not owned & state.base and inherited <= state.base and
              len(inherited)+len(owned)<=16 and state.held.bit_count()<=5,
              'invalid held state')
        due = sum(self.prior[r] for r in inherited)
        paid = digest(encode(owned), encode(inherited))
        version = digest(grammar, paid, self.bank_key)
        optional = (int(before['held'],16)^state.held) if grant else 0
        src,score,rank,donor,price = state.details
        return dict(group=self.group,lane=self.lane,trigger=self.parent,trial=trial,offer=offer,
                    stage=stage,ordinal=index,state=label,parent=parent,grammar=grammar,
                    held=format(state.held,'x'),inherited=format(due,'x'),payment=paid,
                    version=version,bank=self.bank_key,pending=len(inherited)+len(owned),
                    room=min(5-len(owned),16-len(owned)-len(inherited)),key=state.key,
                    price=state.score,count=state.count,buy=format(state.bought,'x'),
                    released=format(optional,'x'),prior_released=len(prev&grant),
                    fresh=state.fresh,source=src,source_price=score,rank=rank,
                    donor=donor,donor_price=price,**{k:state.bill[k] for k in COST},
                    grammar_work=units(state.bill))

    def sampler(self, state, rank=None, token=None):
        menu = self.menu(state)
        if menu not in self.tables:
            self.tables[menu] = distribution(self.e,menu)
        p,n,build,fee = self.tables[menu]
        check((p,n)==(state.score,state.count),'wrong sampling context')
        if rank is None:
            rank = Random(token).randrange(n)
        t = build(rank)
        check(literal_tree(t)<=menu and self.e.score(t)==p,'unsupported draw')
        self.remember(t)
        return t, rank, draw_cost(self.e,fee)

    def prepare(self,vote,offer,records,draws):
        token,name = vote['trial'],offer['offer']
        base = self.original
        a = self.record(token,name,'base',base)
        mask = int(offer['mask'],16)
        p,n,key,work = self.chart(base.base | self.unpack(mask))
        check((p,n)==self.s.value(mask),'wrong installation')
        start = State(base.base,mask,p,n,key,Counter(quote=int(vote['quotes']),charts=work),bought=mask)
        b = self.record(token,name,'install',start,a)
        source = self.sampler(start,int(offer['rank']))
        check(source[0].key.hex()==offer['source'] and source[2]==int(offer['draw']),
              'first sample drift')
        one,grant = self.advance(start,source)
        c = self.record(token,name,'grant1',one,b,grant)
        paid = self.quote(one,name,5,0)
        d = self.record(token,name,'repair',paid,c)
        records.extend([a,b,c,d])
        for i in range(1,int(vote['seconds'])+1):
            seed = f'T32/second/{token}/{name}/{i}'
            draw = self.sampler(paid,token=seed)
            draws.append(dict(trial=token,offer=name,ordinal=i,parent=d['state'],version=d['version'],
                              rank=draw[1],count=paid.count,winner=draw[0].key.hex(),sample=draw[2]))
            self.queues[token,name,i] = d,paid,draw

    def complete(self,records):
        for (trial,arm,i),(row,paid,draw) in self.queues.items():
            state,grant = self.advance(paid,draw)
            records.append(self.record(trial,arm,'grant2',state,row,grant,i))
            if i==4 and arm=='b':
                print('T32 second',trial,len(self.memo),flush=True)
        self.e.verify(self.samples)
        table(self.folder/'donors.tsv',DONORS,self.donors)


def acquire(root,out):
    setup(root,out)
    frames = read(out/'t32-decisions.tsv')
    offers = {(r['trial'],r['offer']):r for r in read(out/'t32-offers.tsv')}
    runs = {}
    records,draws,rights,menus,work,clocks = [],[],[],[],[],[]
    for g,b in LANES:
        wall,cpu = perf_counter_ns(),process_time_ns()
        runs[g,b] = run = Panel(root,out,g,b)
        for k,rules in (('optional',run.flags),('inherited',run.prior)):
            for rule,bit in rules.items():
                rights.append(dict(group=g,lane=b,kind=k,bit=format(bit,'x'),production=encode([rule])))
        for v in frames:
            if (int(v['group']),int(v['lane']))!=(g,b):
                continue
            for name in 'ab':
                run.prepare(v,offers[v['trial'],name],records,draws)
        clocks.append(dict(group=g,lane=b,stage='first',wall_ns=perf_counter_ns()-wall,
                           cpu_ns=process_time_ns()-cpu))
        print('T32 first',g,b,len(run.memo),len(run.queues),flush=True)
    check(len(records)==624 and len(draws)==640,'missing anchors or continuations')
    save(out/PREFIX,records)
    save(out/DRAWS,draws)
    seal(out/'second.sha256',manifest(out,['prospective.sha256',PREFIX,DRAWS]))
    print('T32 frozen second draws',file_hash(out/'second.sha256'),flush=True)
    for (g,b),run in runs.items():
        wall,cpu = perf_counter_ns(),process_time_ns()
        run.complete(records)
        clocks.append(dict(group=g,lane=b,stage='second',wall_ns=perf_counter_ns()-wall,
                           cpu_ns=process_time_ns()-cpu))
        for menu,(h,code) in run.menus.items():
            menus.append(dict(group=g,lane=b,grammar=h,names=code))
        logged = read(run.folder/'donors.tsv')
        work.append(dict(group=g,lane=b,first=len(run.repairs),second=len(run.queues),
                         calls=len(run.memo),charts=len(run.charts),menus=len(run.menus),
                         tbr=sum(int(r['tbr']) for r in logged),
                         profile=sum(int(r['profile']) for r in logged),
                         chart=sum(r[-1] for r in run.charts.values())))
    for tag,rows in zip(RAW,[records,rights,menus,work],strict=True):
        save(out/tag,rows)
    save(out/TIMES,clocks)
    seal(out/'observations.sha256',manifest(out,[CLOCK,TIMES]))
    seal(out/'raw.sha256',outputs(out))
    print('T32 committed',len(records),'states',len(draws),'fresh second draws',flush=True)


def verify(root,out):
    expected = manifest(HERE,SOURCES)
    if (out/'registered').exists():
        # The original lane summary indexed positional fields one column
        # early. Preserve and verify that exact launch and all raw bytes.
        # The independent analysis checks this current reader separately.
        check(file_hash(out/'protocol.sha256') ==
              '5581d02ae348061ccc6ba11315cc014b8aecaf9d1d3792eec86a723001a18098'
              and file_hash(out/'raw.sha256') ==
              'b39a74921cae46eedf497e714ff96d9cbbd132ee74bcf14c7317dcccd0c85e94',
              'unexpected historical launch')
        expected = expected.replace(file_hash(HERE/'t32_live.py'),
                                    file_hash(out/'registered/t32_live.py'))
    check(expected==(out/'protocol.sha256').read_text() and
          pins(root)==(out/'inputs.sha256').read_text(),'changed inputs')
    check(prospective(out)==(out/'prospective.sha256').read_text() and
          manifest(out,['prospective.sha256',PREFIX,DRAWS])==(out/'second.sha256').read_text(),
          'changed forecast')
    check((out/'raw.sha256').read_text()==outputs(out),'changed native evidence')
    check((out/'observations.sha256').read_text()==manifest(out,[CLOCK,TIMES]),'local timing drift')


def replay(root,out):
    jobs = calls = 0
    for g,lane in LANES:
        folder = out/f'lane-{g}-{lane}'
        with TemporaryDirectory() as work:
            _,n = receipts(root/BINARY, folder, Path(work))
            jobs += n
        for r in read(folder/'donors.tsv'):
            with TemporaryDirectory() as work:
                source = folder/'donor'/r['source']/'start.pb'
                donor(root/BINARY,source,Path(work)/'fresh',r)
            calls += 1
        print('T32 replay',g,lane,jobs,calls,flush=True)


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('mode',choices=('run','acquire','report','publish','check','audit','native'))
    parser.add_argument('out',type=Path)
    parser.add_argument('root',type=Path)
    args = parser.parse_args()
    root,out = args.root.resolve(),args.out.resolve()
    if args.mode in ('run','acquire'):
        acquire(root,out)
    verify(root,out)
    if args.mode not in ('acquire','native'):
        from t32_report import report
        report(root,out,args.mode)
    if args.mode in ('audit','native'):
        replay(root,out)
