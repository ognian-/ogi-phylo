"""Refit or replay the two licensed prices at each surviving d10 A27 address."""
from argparse import ArgumentParser
import csv
from multiprocessing import get_context
from pathlib import Path
from tempfile import TemporaryDirectory
from time import monotonic
from a19_repack import check, pin
from a19_repack_rows import terms, parse_terms
from a27_modes_base import current
from a27_events import coupling
from a27_soft import Layers, strengthen

A27 = 'larch3-A27-B27.vrbzyRru'
FILES = {
    'proof/limits.tsv':'c58a913e7a0101adceb7aafc4c2482aef9bba911a9dfa0da06be3f30a98badd9',
    'moment/d10-targets.tsv':'1e5edacfe3bfbfd00a182798cef07030f6c6179924f304b778b2283344c0b295',
    'moment/d10-block-events.tsv':'64635229c10f9af22a7d16397fe802d0d6f313adb7aec6bea0df516e6a1cb549',
    'moment/d10-soft.tsv':'4bf2fca3ef374e39a45f929d6b23d2af9f756cf6f33c64036655348a5d9f0d19',
}
ADDR = 'position rank box piece path'
PRICES = ADDR+' bank licensed events raised triggers rows pivots weights'
FEES = ADDR+' bank floor fee'
BANKS = ('block','soft')


def read(path):
    with path.open() as stream:
        return list(csv.DictReader(stream,delimiter='\t'))


def key(r):
    return int(r['box']),int(r['piece']),r['path']


class Results:
    """On replay fail on differing bytes, address order or file length."""
    def __init__(self,path,header,replay):
        self.replay = replay
        self.stream = path.open('rb' if replay else 'wb')
        self.add(header.split())

    def add(self,fields):
        line = ('\t'.join(map(str,fields))+'\n').encode()
        if self.replay:
            check(self.stream.readline()==line,'mismatch in '+self.stream.name)
        else:
            self.stream.write(line)
            self.stream.flush()

    def finish(self):
        if self.replay:
            check(not self.stream.read(1),'extra row in '+self.stream.name)
        self.stream.close()


def panel(data):
    src = data/A27
    for name,digest in FILES.items():
        pin(src/name,digest)
    rows = read(src/'proof/limits.tsv')
    old = {key(r):int(r['effective']) for r in rows if int(r['effective'])>0}
    check(len(rows)==3205 and len(old)==2092,'wrong A27 population')
    hit = {key(r) for name in FILES if name.startswith('moment/') for r in read(src/name)}
    order = sorted(old,key=lambda k:(-old[k],k))
    first = [k for k in order[:96] if k not in hit]
    check(len(first)==73,'changed early panel')
    skip = set(first)
    return [(k,old[k]) for k in first+[k for k in order if k not in skip]]


def prepare(data):
    global s, model
    with TemporaryDirectory() as d:
        s = current(Path(d),data)
        for f in ('cohort.tsv','history.tsv'):
            check((Path(d)/f).read_bytes()==(data/A27/'moment/residual'/f).read_bytes(),
                  'changed signed history')
    model = Layers(297,{i:s.b.proof.cols[i-1] for i in s.b.copies})
    ranks = {k:n for n,k in enumerate(s.keys,1)}
    return [(z,ranks[k],*k) for z,(k,_) in enumerate(panel(data),1)]


def acquire(job):
    address,saved = job
    s.setup(address[1])
    check(s.k==address[2:],'address mismatch')
    if saved is None:
        p,events = coupling(s)
    else:
        from a28_tight import verify_rows
        p,events = verify_rows(s)
    bids,coeffs = [],[]
    for j,bank in enumerate(BANKS):
        raised,triggers = strengthen(p,model,s.b,s.panel[s.k][0][0]) if j else (0,0)
        if saved is None:
            weights,pivots = p.propose()
        else:
            weights,pivots = parse_terms(saved[j]['weights']),int(saved[j]['pivots'])
        floor,fee = p.prove(weights)
        bids.append((*address,bank,len(s.active),events,raised,triggers,len(p.rows),pivots,terms(weights)))
        coeffs.append((*address,bank,floor,terms(fee)))
    return bids,coeffs


def run(root,data,workers,replay):
    start = monotonic()
    order = prepare(data)
    saved = None
    if replay:
        from a28_tight import install
        install(s.b)
        saved = read(root/'d10-prices.tsv')
        check(len(saved)==2*len(order),'wrong proposal count')
    bids = Results(root/'d10-prices.tsv',PRICES,replay)
    coeffs = Results(root/'d10-coefficients.tsv',FEES,replay)
    jobs = [(address,None if saved is None else saved[2*i:2*i+2]) for i,address in enumerate(order)]
    with get_context('fork').Pool(workers) as pool:
        for batch in (jobs[:73],jobs[73:]):
            for prices,fees in pool.imap(acquire,batch):
                for price,fee in zip(prices,fees,strict=True):
                    bids.add(price)
                    coeffs.add(fee)
                n = prices[0][0]
                if n in (1,5,20,73,2092) or n%100==0:
                    print(f'{n}/2092 price pairs in {monotonic()-start:.1f}s',flush=True)
    bids.finish()
    coeffs.finish()


if __name__=='__main__':
    p = ArgumentParser(description=__doc__)
    p.add_argument('out',type=Path)
    p.add_argument('data',type=Path)
    p.add_argument('--workers',type=int,default=5)
    p.add_argument('--check',action='store_true')
    a = p.parse_args()
    run(a.out,a.data,a.workers,a.check)
