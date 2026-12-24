"""Reassemble A29 d2 from archived menu rows and histogram coefficients.

The accounting here uses direct fee convolution, enumeration of all allowed
tariffs, and separate signed leaf sums. It does not call the report optimizer.
"""
from collections import Counter, defaultdict
from functools import cache
from itertools import product
from pathlib import Path
import json
import sys

from a23_joint_mixed import check
from a24_d2_verify import packed
from a27_joint_profile import domain
from a27_joint_report import PUB, records

A27,A28 = PUB/'A27-B27',PUB/'A28-B28'


def rows(folder,kind,b):
    return [r for r in records(folder/f'd2-{kind}.tsv') if r['box']==str(b)]


def terminals(old,b):
    costs = {(int(r['slot']),int(r['choice'])):int(r['extra']) for r in rows(A27,'fees',b)}
    choices = json.loads((old/f'choices/{b}.json').read_text())
    width = (int(choices[0][0][1]).bit_length()+3)//4
    dist = Counter({(0,0):1})
    for j,menu in enumerate(choices):
        fresh = Counter()
        for k,(_,packed_mask,w) in enumerate(menu):
            value = int(packed_mask)
            addition = 0
            if b==91 and j==11:
                addition = {2:0,10:3}[value>>(4*(width-574))&15]
            if b==91 and j==49:
                addition = {2:0,8:1,10:2}[value>>(4*(width-424))&15]
            for (f,g),v in dist.items():
                fresh[f+costs.get((j,k),0),g+addition] += v*w
        dist = fresh
    if b==91:
        return dist
    fee = min(f for f,g in dist)
    answer = Counter({(f,-1):v for (f,g),v in dist.items() if f>fee})
    for r in rows(A28,'vectors',b):
        answer[fee,int(r['group'])] += int(r['ways'])
    check(sum(answer.values())==sum(dist.values()),'terminal reweighting')
    return answer


def prices(books):
    # For each denominator, explicitly enumerate the threshold of every
    # chart including threshold zero, then reject overlapping marks.
    options = defaultdict(list)
    for thresholds in product(*(range(h+2) for h,t in books.values())):
        labels = ''.join(k for k,h in zip(books,thresholds) if h)
        if len(set(labels))!=len(labels):
            continue
        for d in (1,2,3):
            s = sum(thresholds)-d
            if s>=0:
                options[s].append((d,thresholds))
    @cache
    def resolve(u,s,volume):
        result = volume
        for d,thresholds in options[s]:
            v = sum(t[u,p]*min(h-p,d)
                    for (_,t),h in zip(books.values(),thresholds) for p in range(h))
            result = min(result,v//d)
        return result
    return resolve


def triple(out,name):
    b,arm,h = name.split('-')
    counts = Counter()
    for path,sign,shift in [(name,1,0)] if arm!='y' else [
            ('3-x-'+h,1,0),('3-2-'+h,1,1),(name,-1,1)]:
        for (u,i,j,t),v in packed(out/f'charts/{path}.json').items():
            pay = max(i-2,0)+max(j-2,0)+max(t+shift-2,0)
            if u<32 and pay<=int(h):
                for omitted in range(3 if arm.endswith('m') else 1):
                    counts[u+omitted,pay] += sign*v
    check(min(counts.values())>=0,'signed cap')
    return int(h),counts


class Leaves:
    def __init__(self,data,out,old):
        self.base = data/'larch3-A28-B28.6yV6R34x/d2/charts'
        self.out = out/'charts'
        self.old = old
        self.entries = list(records(A28/'d2-leaves.tsv'))
        self.raw = {}
        self.current = {}
        for r in self.entries:
            tag = r['query'][-2:]
            if tag not in self.raw:
                self.raw[tag] = packed(self.base/(r['query']+'.json'))
            table = self.charge(r,self.raw[tag],2)
            for flag in (0,1):
                self.current[tag,flag,r['side']] = table.copy()

    @staticmethod
    def charge(r,hist,cap):
        yes = 0 if r['required']=='-' else len(r['required'].split(','))
        digit = yes+int(r['side'])*(yes+1)
        result = Counter()
        for (c,i,j,t),v in hist.items():
            if c>>5!=digit:
                continue
            paid = max(i-2,0)+max(j-2,0)+4*max(t-2,0)
            if not c&16:
                paid += max(2*(i==1),j==1,2*(t==1))
            for g,loss in enumerate(r['lost_pairs'].split(',')):
                for s in range(paid+loss.count('1'),cap+1):
                    result[g,c%16,s,c&16] += v
        return result

    def update(self,name):
        _,arm,h = name.split('-')
        tag,flag = arm[1:],int(arm[0]=='B')
        first = packed(self.out/f'91-A{tag}-{h}.json')
        if flag:
            second = packed(self.out/(name+'.json'))
            for hist,sign in ((self.raw[tag],1),(second,-1)):
                for (u,i,j,t),w in hist.items():
                    first[u,i+1,j,t+1] += sign*w
        for r in self.entries:
            if r['query'][-2:]==tag:
                old = self.current[tag,flag,r['side']]
                trial = self.charge(r,first,int(h))
                for key in old:
                    if key[2]<=int(h):
                        old[key] = min(old[key],trial[key])

    def sums(self):
        counts = Counter()
        for (_,t,_),book in self.current.items():
            for (g,u,s,trigger),v in book.items():
                counts[g+3*t,u,s] += v
        return counts


def verify(data,out,b,baseline):
    old = data/'larch3-A27-B27.vrbzyRru/d2'
    dist = terminals(old,b)
    check(dist=={(int(r['fee']),int(r['group'])):int(r['ways']) for r in rows(out,'classes',b)},
          'fee classes')
    low = min(f for f,g in dist)
    row,_,_,_,small = domain(data,b)
    original = {(int(r['primary']),int(r['slack'])):int(r['count']) for r in rows(A27,'receipts',b)
                if r['arm']==('exchange' if b==91 else 'direct')}
    actual = {(int(r['group']),int(r['primary']),int(r['slack'])):int(r['count'])
              for r in rows(A28,'receipts',b) if r['arm']==('joint' if b==91 else 'banned')}
    charts = {(int(r['group']),r['axes']):r['source'] for r in rows(A28,'charts',b)}
    caps = {s.split('-')[0]:int(s.split('-')[1]) for s in rows(A27,'plan',b)[0]['charts'].split(',')}
    @cache
    def read(g):
        def path(key):
            if b!=91 and g>=0:
                filename = charts[g,'ban' if key=='12' else key]
                return data/f'larch3-A28-B28.6yV6R34x/d2/charts/{filename}.json'
            return old/('exchange' if b==91 else 'boost')/f'{b}-{key}-{caps.get(key,0)}.json'
        volume = {u:w for (u,i,j,t),w in packed(path('00')).items()}
        bank = {}
        for key,h in caps.items():
            values = Counter()
            for (u,i,j,t),v in packed(path(key)).items():
                if u in volume:
                    values[u,t] += v
            bank[key] = h,values
        return volume,bank
    weights = Counter()
    current = {}
    for (f,g),n in dist.items():
        volume,_ = read(g)
        for (v,k),w in small.items():
            need = row['target']+f+k-v
            for u in volume:
                if u>=need:
                    key = f,g,u,u-need
                    weights[key] += w*n
                    current[key] = (actual[g%3 if b==91 else g,u,u-need] if f==low
                                    else original[u,u-need])
    def total():
        return sum(w*current[key] for key,w in weights.items())
    check(total()==baseline,'old upper')
    if b==91:
        leaves = Leaves(data,out,old)
    quotes = defaultdict(dict)
    for r in rows(out,'quotes',b):
        key = tuple(int(r[q]) for q in ('fee','group','primary','slack'))
        quotes[int(r['step'])][key] = r
    for action in rows(out,'actions',b):
        before = total()
        step = int(action['step'])
        name,kind = action['action'],action['kind']
        h = int(action['budget'])
        if kind in ('memory','auxiliary'):
            check(not quotes[step] and before==int(action['after'])==int(action['before'])==
                  int(action['proposed']) and not int(action['gain']),'charged failed test')
            continue
        if b==91:
            if kind=='cached':
                oldbank = Counter()
                for (_,flag,_),cells in leaves.current.items():
                    if not flag:
                        for (g,u,s,trigger),v in cells.items():
                            oldbank[g,u,s] += v
            else:
                leaves.update(name)
                sums = leaves.sums()
        else:
            additional = triple(out,name)
        price = {}
        trial = 0
        for key,w in weights.items():
            f,g,u,s = key
            if b==91:
                selected = kind=='cached' or s<=h and (g>=3)==(kind=='restored')
            else:
                selected = action['group']==('h' if g<0 else str(g//2*2))
            if not selected:
                trial += current[key]*w
                continue
            if b==91 and kind!='cached':
                value = sums[g,u,s]
            else:
                volume,bank = read(g)
                if g not in price:
                    if b==91:
                        exact = Counter({(x,y):oldbank[g%3,x,y]-oldbank[g%3,x,y-1]
                                         for x in volume for y in range(3)})
                        extra = {'413':(2,exact)}
                    else:
                        extra = {'125' if b==5 else '123':additional}
                    price[g] = prices({**bank,**extra})
                value = price[g](u,s,volume[u])
            r = quotes[step].pop(key)
            check([int(r[q]) for q in ('ways','incumbent','proposed','selected')]==
                  [w,current[key],value,min(current[key],value)],'incorrect integer tariff')
            trial += value*w
            current[key] = min(value,current[key])
        check(not quotes[step] and [before,trial,total(),before-total()]==
              [int(action[q]) for q in ('before','proposed','after','gain')],'action totals')
    print('independent d2',b,total(),flush=True)
    return total()


def main(data,out):
    old = list(records(A28/'d2-upper.tsv'))
    prior = {int(r['box']):int(r['best']) for r in old[:-1]}
    fresh = list(records(out/'d2-upper.tsv'))
    check(len(old)==len(fresh)==98 and len(prior)==97,'changed partition')
    result = 0
    for r in fresh[:-1]:
        b = int(r['box'])
        base = prior.pop(b)
        value = verify(data,out,b,base) if b in (5,3,91) else base
        check(base==int(r['A28']) and value==int(r['A29'])==int(r['best'])<=base,'parent bound')
        result += value
    check(not prior and fresh[-1]['box']=='all' and result==int(fresh[-1]['best'])
          ==int(fresh[-1]['A29']) and int(fresh[-1]['A28'])==int(old[-1]['best']),'final upper')
    print('independent d2 all',result)


if __name__=='__main__':
    main(*map(Path,sys.argv[1:]))
