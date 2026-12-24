"""Reconstruct the A30 ledger from archived named cells and raw histograms.

The tariff check enumerates threshold combinations. The exchange check
reconstructs the exact bin that leaves each cumulative charge limit.
"""
from collections import Counter, defaultdict
from functools import cache
from pathlib import Path
import sys

from a23_joint_mixed import check
from a24_d2_verify import packed
from a27_joint_menu import fees
from a27_joint_profile import domain
from a29_d2_verify import A27, A28, Leaves, PUB, prices, records, rows, terminals

A29 = PUB/'A29-B29'


def options(data,b):
    caps = {s.split('-')[0]:int(s.split('-')[1]) for s in rows(A27,'plan',b)[0]['charts'].split(',')}
    charts = {(int(r['group']),r['axes']):r['source'] for r in rows(A28,'charts',b)}
    @cache
    def read(g):
        def path(key):
            if b!=91 and g>=0:
                filename = charts[g,'ban' if key=='12' else key]
                return data/f'larch3-A28-B28.6yV6R34x/d2/charts/{filename}.json'
            folder = 'exchange' if b==91 else 'boost'
            return data/f'larch3-A27-B27.vrbzyRru/d2/{folder}/{b}-{key}-{caps.get(key,0)}.json'
        volume = {u:w for (u,i,j,t),w in packed(path('00')).items()}
        bank = {}
        for key,h in caps.items():
            values = Counter()
            for (u,i,j,t),v in packed(path(key)).items():
                if u in volume:
                    values[u,t] += v
            bank[key] = h,values
        return volume,bank
    return read


def initial(data,b,read):
    row,_,_,_,small = domain(data,b)
    dist = terminals(data/'larch3-A27-B27.vrbzyRru/d2',b)
    weights = Counter()
    for (f,g),n in dist.items():
        volume,_ = read(g)
        for (v,k),w in small.items():
            need = row['target']+f+k-v
            for u in volume:
                if u>=need:
                    weights[f,g,u,u-need] += w*n
    current = {}
    for r in rows(A29,'quotes',b):
        key = tuple(int(r[q]) for q in ('fee','group','primary','slack'))
        check(key in weights and weights[key]==int(r['ways']),'wrong A29 weight')
        current[key] = int(r['selected'])
    check(current.keys()==weights.keys(),'incomplete A29 support')
    return current,weights


def triple(out,name):
    box,arm,h = name.split('-')
    counts = Counter()
    for (u,i,j,t),v in packed(out/f'charts/{name}.json').items():
        pay = max(i-2,0)+max(j-2,0)+max(t-2,0)
        if u<32 and pay<=int(h):
            for lost in range({'':1,'m':3,'n':4}[arm[1:]]):
                counts[u+lost,pay] += v
    return int(h),counts


class Audit:
    def __init__(self,data,out):
        self.base = data/'larch3-A29-B29.mhdFDpuN/d2'
        self.out = out
        self.leaves = Leaves(data,self.base,None)
        for row in rows(A29,'actions',91):
            if row['kind']!='cached':
                self.leaves.update(row['action'])
        _,parent,axes,_,_ = domain(data,91)
        mark, = [a for a in axes if a['remove']==[1042]]
        _,a,b = mark['mark']
        full = a|b
        check(not a&b and full==2**77-1,'incomplete projection')
        for r in records(out/'d2-obstructions.tsv'):
            x = int(r['trigger'],16)
            check(x&a and x&b and a&~x and b&~x,'missing two-sided witness')
            # Enumerate both colors facing the attachment. The other
            # color on the exterior must be precisely a displayed edge.
            tests = {int(r['first'],16),int(r['second'],16)}
            for outside in (a&~x,b&~x):
                check(outside in tests or outside^full in tests,'uncovered split')

    def update(self,name):
        _,arm,h = name.split('-')
        if arm[0] in 'AB':
            self.leaves.out = self.out/'charts'
            self.leaves.update(name)
            return self.leaves.sums()
        tag,flag = arm[1:],int(arm[0]=='L')
        def read(root,char):
            return packed(root/f'charts/91-{char}{tag}-{h}.json')
        raw = read(self.out,'J')
        previous = self.out if tag=='09' else self.base
        prior = read(previous,'A')
        if flag:
            for book,x,y in ((raw,read(self.out,'K'),read(self.out,'L')),
                             (prior,self.leaves.raw[tag],read(previous,'B'))):
                for hist,sign in ((x,1),(y,-1)):
                    for (u,i,j,t),w in hist.items():
                        if max(i-1,0)+max(j-2,0)+4*max(t-1,0)<=int(h):
                            book[u,i+1,j,t+1] += sign*w
        # The augmented histogram discards every tree showing an exterior
        # witness. Only tag 00 requires a separately displayed trigger.
        lost = Counter()
        for (u,i,j,t),w in raw.items():
            if u<255 and (tag!='00' or u>>6):
                if tag in ('09','11'):
                    extra = {'09':2,'11':3}[tag]
                    if u//32!=extra:
                        continue
                    u = (extra-1)*32 + u%32
                lost[u&63 if tag=='00' else u,i,j,t] += w
        check(not lost-prior and min(lost.values(),default=0)>=0,'invalid obstruction')
        for r in self.leaves.entries:
            if r['query'][-2:]!=tag:
                continue
            old = self.leaves.current[tag,flag,r['side']]
            original = self.leaves.charge(r,prior,int(h))
            excluded = self.leaves.charge(r,lost,int(h))
            for key in old:
                g,u,s,t = key
                if s<=int(h):
                    boundary = excluded[key]-excluded[g,u,s-1,t]
                    check(0<=boundary<=original[key],'invalid charge boundary')
                    old[key] = min(old[key],original[key]-boundary)
        return self.leaves.sums()


def verify(data,out,b,baseline):
    read = options(data,b)
    current,weights = initial(data,b,read)
    def total():
        return sum(w*current[k] for k,w in weights.items())
    check(total()==baseline,'old upper')
    if b==91:
        audit = Audit(data,out)
    quotes = defaultdict(dict)
    for r in rows(out,'quotes',b):
        key = tuple(int(r[q]) for q in ('fee','group','primary','slack'))
        index = int(r['step'])
        check(key not in quotes[index],'duplicate receipt')
        quotes[index][key] = r
    plan = {r['query']:r for r in records(PUB/'A30-B30/d2-plan.tsv')}
    for action in rows(out,'actions',b):
        before = total()
        step = int(action['step'])
        name,kind = action['action'],action['kind']
        h = int(action['budget'])
        _,arm,_ = name.split('-')
        ledger = quotes.pop(step,{})
        if kind in ('memory','auxiliary'):
            check(not ledger and before==int(action['after'])==int(action['before'])==
                  int(action['proposed']) and not int(action['gain']),'charged failed test')
            continue
        if b==91:
            sums = audit.update(name)
        else:
            additional = triple(out,name)
            r = plan[name]
            floor = 0
            if r['engine']!='native':
                potential = 3 if b==3 and arm[0]=='0' else 2
                check(int(r['prefix']) in (0,potential),'unknown earned prefix')
                floor = int(r['floor'])+potential
        price = {}
        trial = 0
        for key,w in weights.items():
            f,g,u,s = key
            if b==91:
                selected = s<=h and (g>=3)==(arm[0] in 'BL')
            else:
                selected = u>=floor and arm[0]==('h' if g<0 else str(g//2*2))
            if not selected:
                trial += current[key]*w
                continue
            if b==91:
                value = sums[g,u,s]
            else:
                volume,bank = read(g)
                if g not in price:
                    extra = {'125' if b==5 else '123':additional}
                    price[g] = prices({**bank,**extra})
                value = price[g](u,s,volume[u])
            r = ledger.pop(key)
            check([int(r[q]) for q in ('ways','incumbent','proposed','selected')]==
                  [w,current[key],value,min(current[key],value)],'incorrect integer tariff')
            trial += value*w
            current[key] = min(value,current[key])
        check(not ledger and [before,trial,total(),before-total()]==
              [int(action[q]) for q in ('before','proposed','after','gain')],'action totals')
    check(not quotes,'unknown receipt')
    cells = Counter()
    for (f,g,u,s),w in weights.items():
        cells[f,s] += w*current[f,g,u,s]
    check(+cells=={(int(r['fee']),int(r['slack'])):int(r['weight'])
                   for r in rows(out,'residual',b)},'residual weights')
    print('independent d2',b,total(),flush=True)
    return total()


def priority97(data,old):
    # This inherited A27 parent has only three nonnegative slack cells.
    row,part,axes,used,small = domain(data,97)
    check([a['remove'] for a in axes[:3]]==[[574],[121],[1042]] and
          all(v==k for v,k in small),'changed 97 projections')
    menu = fees(data,data/'larch3-A27-B27.vrbzyRru/d2',97,[])
    weights = Counter()
    for r in rows(A27,'receipts',97):
        u,s = int(r['primary']),int(r['slack'])
        f = u-s-row['target']
        weights[f,u,s] += menu[f]*sum(small.values())*int(r['count'])
    first = weights[0,15,0]
    check(sum(weights.values())==old and first*100000>99998*old,'changed 97 priority')
    print('97 fraction at fee zero, primary 15, slack zero',first/old)


def main(data,out):
    old = list(records(A29/'d2-upper.tsv'))
    prior = {int(r['box']):int(r['best']) for r in old[:-1]}
    fresh = list(records(out/'d2-upper.tsv'))
    check(len(old)==len(fresh)==98 and len(prior)==97,'changed partition')
    priority97(data,prior[97])
    result = 0
    for r in fresh[:-1]:
        b = int(r['box'])
        base = prior.pop(b)
        value = verify(data,out,b,base) if b in (5,3,91) else base
        check(base==int(r['A29']) and value==int(r['A30'])==int(r['best'])<=base,'parent bound')
        result += value
    check(not prior and fresh[-1]['box']=='all' and result==int(fresh[-1]['best'])
          ==int(fresh[-1]['A30']) and int(fresh[-1]['A29'])==int(old[-1]['best']),'final upper')
    print('independent d2 all',result)


if __name__=='__main__':
    main(*map(Path,sys.argv[1:]))
