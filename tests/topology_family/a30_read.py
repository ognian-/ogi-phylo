"""Reconcile signed receipts, shared resource caps and per-route observations."""
from dataclasses import dataclass

from a19_repack import check, records
from a24_volume import Factors
from a29_measure import SIGNED
from a30_data import ADDR
from a30_leaves import CAP as LEAF_CAP, LEAF, bids, plan
from a30_measure import CAP, MENUS, METHOD, STATUS, TERM, WORK
from a30_price import STAMP


@dataclass(frozen=True)
class Result:
    value: int | None
    work: tuple
    status: str


def costs(rows):
    return tuple(sum(r.work[i] for r in rows) for i in range(4))


def minimum(bound,rows):
    return min([bound]+[r.value for r in rows if r.value is not None])


def aligned(row,labels,wanted):
    check(tuple(row[k] for k in labels.split())==tuple(map(str,wanted)),'wrong ticket address')


class Reader:
    def __init__(self,out,prefix,addr,with_fits=True):
        def read(name,desc):
            return iter(records(out/(prefix+name+'.tsv'),(addr+' '+desc).split()))
        self.addr = addr
        self.ticket = addr+' '+METHOD
        self.fits = read('fit-times',STAMP) if with_fits else iter(())
        self.trials = read('trials',METHOD+' '+STATUS)
        self.times = read('times',METHOD+' '+STAMP)
        self.terms = read('terms',METHOD+' '+TERM)

    def finish(self):
        for stream in (self.fits,self.trials,self.times,self.terms):
            check(next(stream,None) is None,'unaccounted receipt')

    def fit(self,adr):
        line = next(self.fits)
        aligned(line,self.addr,adr)
        ns = int(line['cpu_ns'])
        check(ns>0,'unrecorded fit')
        return Result(None,(0,0,0,ns),'fit')

    def read(self,adr,menu,method,poly,mass,cap):
        ticket = *adr,menu,method
        run,time = next(self.trials),next(self.times)
        aligned(run,self.ticket,ticket)
        aligned(time,self.ticket,ticket)
        spent = tuple(int(run[k]) for k in WORK)
        elapsed = int(time['cpu_ns'])
        status = run['status']
        done = int(run['done'])
        check(status in ('ok',*WORK) and int(run['terms'])==len(poly) and 0<=done<=len(poly)
              and (done==len(poly))==(status=='ok'),'incomplete trial')
        check(elapsed>=0 and all(0<=a<=b for a,b in zip(spent,cap,strict=True)),
              'trial over budget')
        if status=='products':
            check(spent[0]==cap[0],'early product stop')
        value = 0
        charges = [0]*3
        for i,(z,m,u,v) in enumerate(poly[:done],1):
            t = next(self.terms)
            aligned(t,self.ticket,ticket)
            hits = int(t['value'])
            check(int(t['index'])==i and int(t['sign'])==z and hits>=0 and
                  (m is None or hits<=m),'wrong signed term')
            if method=='audit':
                check(hits==m,'invalid signed audit mass')
            for j,k in enumerate(WORK):
                check(int(t[k])>=0,'negative work')
                charges[j] += int(t[k])
            value += z*hits
        check(all(a<=b for a,b in zip(charges,spent,strict=True)),'unpaid prefix work')
        if status=='ok':
            check(tuple(charges)==spent and value==int(run['tail']) and value>=0 and
                  (mass is None or value<=mass),'invalid signed total or work')
        else:
            check(run['tail']=='-' and method!='audit','refused trial has a bound')
            value = None
        return Result(value,(*spent,elapsed),status)


def primary(root,panel):
    reader = Reader(root,'',ADDR)
    fitting,calls,audits = {},{},{}
    for i,g in enumerate(panel.groups):
        adr = g.address
        fitting[adr] = reader.fit(adr)
        audits[adr] = reader.read(adr,'mass','audit',g.poly,g.mass,SIGNED)
        check(audits[adr].value==g.mass,'wrong signed mass')
        for j,menu in enumerate(MENUS):
            row = {}
            for arm in (('common','direct') if (i+j)%2==0 else ('direct','common')):
                if arm=='direct':
                    row[arm] = reader.read(adr,menu,arm,g.poly,g.mass,CAP)
                else:
                    outer = [(1,None,g.need,frozenset())]
                    r = row[arm] = reader.read(adr,menu,arm,outer,None,CAP)
                    if r.value:
                        remaining = tuple(a-b for a,b in zip(CAP,r.work[:3],strict=True))
                        row['refine'] = reader.read(adr,menu,'refine',g.poly,g.mass,remaining)
            direct,common = row['direct'].value,row['common'].value
            if direct is not None and common is not None:
                check(direct<=common,'common region is not an upper bound')
            if 'refine' in row and row['refine'].value is not None:
                check(row['refine'].value==direct,'different readings of the same predicate')
            calls[adr,menu] = row
        for arm in ('common','direct'):
            marginal = calls[adr,'single'][arm].value
            for menu in MENUS[1:]:
                v = calls[adr,menu][arm].value
                if marginal is not None and v is not None:
                    check(v<=marginal,'joint reading exceeds marginal')
    reader.finish()
    return fitting,calls,audits


def leaves(root,panel):
    reader = Reader(root,'leaf-',LEAF)
    result = {}
    for adr,u,v in plan(panel,bids(root)):
        fit = reader.fit(adr)
        outer = Factors(297,u,frozenset()).total
        a = reader.read(adr,'piece','common',[(1,None,u,frozenset())],outer,LEAF_CAP)
        trials = [a]
        if a.value!=0:
            b = reader.read(adr,'piece','direct',[(1,None,u,v)],outer,LEAF_CAP)
            if a.value is not None and b.value is not None:
                check(b.value<=a.value,'joint piece exceeds common')
            trials.append(b)
        check(adr not in result,'duplicate piece')
        result[adr] = fit,trials,minimum(outer,trials)
    reader.finish()
    return result
