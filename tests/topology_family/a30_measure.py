"""Issue matched requirements-first and immediate signed d10 tail queries."""
from argparse import ArgumentParser
from pathlib import Path
from time import process_time_ns, monotonic_ns

from a19_repack import check, records
from a19_repack_rows import terms, parse_terms
from a24_volume import Factors
from a28_cut_round import scheme
from a28_reprice import Results
from a28_tail import Budget, Overflow
from a29_condition import condition
from a29_measure import SIGNED
from a29_tail import Meter, count
from a30_data import Panel, ADDR
from a30_price import BANKS, FEE, STAMP

CAP = (3000000,16000000,1000000)
MENUS = ('single','inherited','local')
METHOD = 'menu method'
STATUS = 'terms done status products scans slots tail'
TERM = 'index sign marks forced bans products scans slots value'
READING = 'bank scale threshold loss fee'
WORK = ('products','scans','slots')


def get_fees(out,prefix,addr):
    src = iter(records(out/(prefix+'prices.tsv'),(addr+' '+FEE).split()))
    def load(address):
        licensed = []
        for bank in BANKS:
            row = next(src)
            check(tuple(row[k] for k in (addr+' bank').split())==tuple(map(str,(*address,bank))),
                  'wrong price origin')
            licensed.append((int(row['floor']),parse_terms(row['fee'])))
        return tuple(licensed)
    return src,load


def charged(meter):
    return meter.products,meter.scans,meter.slots


def distinct(prices):
    selected = []
    for p in prices:
        if p not in selected:
            selected.append(p)
    return tuple(selected)


class Queries:
    def __init__(self,out,prefix,addr,replay):
        self.replay = replay
        def writer(name,schema):
            return Results(out/(prefix+name+'.tsv'),addr+' '+schema,replay)
        self.cards = writer('readings',READING)
        self.trials = writer('trials',METHOD+' '+STATUS)
        self.terms = writer('terms',METHOD+' '+TERM)
        if not replay:
            self.times = writer('times',METHOD+' '+STAMP)

    def finish(self):
        for stream in (self.cards,self.trials,self.terms):
            stream.finish()
        if not self.replay:
            self.times.finish()

    def round(self,address,bank,need,cert,scale):
        _,h,fee,loss = scheme(Factors(297,need,frozenset()),cert,scale,Budget())
        self.cards.add((*address,bank,scale,h,loss,terms(fee)))
        return h,fee

    def issue(self,address,menu,method,poly,mass,prices,cap):
        ticket = *address,menu,method
        bill = Meter(*cap)
        total = done = 0
        status = 'ok'
        logs = []
        start,wall = process_time_ns(),monotonic_ns()
        try:
            for i,(z,m,u,v) in enumerate(poly,1):
                before = charged(bill)
                state = (u,v,prices) if method=='audit' else condition(u,v,prices,bill)
                if state is None:
                    value = marks = forced = bans = 0
                else:
                    need,ban,axes = state
                    value = count(297,need,ban,axes,bill)
                    marks = len(set().union(*(w.keys() for t,w in axes)))
                    forced,bans = len(need-u),len(ban)
                if method=='audit':
                    check(value==m,'signed arithmetic changed')
                if m is not None:
                    check(0<=value<=m,'tail out of range')
                work = [a-b for a,b in zip(charged(bill),before,strict=True)]
                logs.append((*ticket,i,z,marks,forced,bans,*work,value))
                total += z*value
                done += 1
            check(0<=total and (mass is None or total<=mass),'invalid signed total')
        except Overflow as refusal:
            check(method!='audit','mass audit refused')
            total,status = None,str(refusal)
        cpu,elapsed = process_time_ns()-start,monotonic_ns()-wall
        for line in logs:
            self.terms.add(line)
        self.trials.add((*ticket,len(poly),done,status,*charged(bill),'-' if total is None else total))
        if not self.replay:
            self.times.add((*ticket,cpu,elapsed))
        print(address[0],*address[5:],menu,method,status,bill.products,
              '-' if total is None else str(total)[:7]+'d'+str(len(str(total))),
              f'{cpu/1e9:.2f}s',flush=True)
        return total,tuple(a-b for a,b in zip(cap,charged(bill),strict=True))

    def pair(self,g,name,prices,first):
        # Both routes own exactly one CAP. The second stage may only use
        # what the common stage leaves. It never consults the direct result.
        outer = [(1,None,g.need,frozenset())]
        values = {}
        for arm in (('common','direct') if first else ('direct','common')):
            if arm=='direct':
                values[arm],_ = self.issue(g.address,name,arm,g.poly,g.mass,prices,CAP)
                continue
            v,rem = self.issue(g.address,name,arm,outer,None,prices,CAP)
            values[arm] = v
            if v:
                values['refine'],_ = self.issue(g.address,name,'refine',g.poly,g.mass,prices,rem)
        direct = values['direct']
        common = values['common']
        if direct is not None and common is not None:
            check(direct<=common,'common relaxation cut a signed hit')
        if values.get('refine') is not None:
            check(values['refine']==direct,'inconsistent capped readings')


def run(out,data,replay):
    panel = Panel(data)
    saved,load = get_fees(out,'',ADDR)
    q = Queries(out,'',ADDR,replay)
    for i,g in enumerate(panel.groups):
        n = g.address[0]
        q.issue(g.address,'mass','audit',g.poly,g.mass,((0,{}),),SIGNED)
        parent = tuple(q.round(g.address,bank,panel.parents[n][0],cert,8)
                       for bank,cert in zip(('block','soft'),panel.certs[n],strict=True))
        local = tuple(q.round(g.address,bank,g.need,cert,8)
                      for bank,cert in zip(BANKS,load(g.address),strict=True))
        for j,(menu,prices) in enumerate(zip(MENUS,(local[:1],parent+local[:1],local),strict=True)):
            q.pair(g,menu,distinct(prices),(i+j)%2==0)
    check(next(saved,None) is None,'unapplied group prices')
    q.finish()


if __name__=='__main__':
    cli = ArgumentParser(description=__doc__)
    cli.add_argument('out',type=Path)
    cli.add_argument('data',type=Path)
    cli.add_argument('--check',action='store_true')
    a = cli.parse_args()
    run(a.out,a.data,a.check)
