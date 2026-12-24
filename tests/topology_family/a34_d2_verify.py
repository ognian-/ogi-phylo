"""Recompute the A34 branch, conflict and disjoint tariff receipts."""
from collections import Counter, defaultdict
from functools import cache
from pathlib import Path
import json
import sys

from a23_joint_mixed import check
from a24_d2_verify import packed
from a27_joint_profile import domain
from a29_d2_verify import A27, PUB, prices, records, rows
from a30_d2_verify import options
from a33_d2_verify import Audit as Previous, prior as old
from a34_d2 import SECONDARY,problem
from a34_d2_trigger import survey
from a34_d2_conflicts import proof

OLD = PUB/'A33-B33'


def secondary(data,b):
    plan, = rows(A27,'plan',b)
    root = data/'larch3-A27-B27.vrbzyRru/d2'
    folder = root/'boost' if plan['group']=='boost' else root
    volume = {u:w for (u,i,j,t),w in packed(folder/f'{b}-00-0.json').items()}
    bank = {}
    for entry in plan['charts'].split(','):
        axes,h = entry.split('-')
        hist = Counter()
        for (u,i,j,t),v in packed(folder/f'{b}-{entry}.json').items():
            hist[u,t] += v
        bank[axes] = int(h),hist
    return volume,bank


def basis(data,out,b,read):
    if b not in SECONDARY:
        current,weights = old(data,b,read)
        for r in rows(OLD,'quotes',b):
            key = tuple(int(r[q]) for q in ('fee','group','primary','slack'))
            check(weights[key]==int(r['ways']) and current[key]==int(r['incumbent']),
                  'changed prior receipt')
            current[key] = int(r['selected'])
        return current,weights
    parent,junction,axes,_,small = domain(data,b)
    children = dict(parent['parts'])[junction]
    check([a['remove'] for a in axes]==[[121],[23],[574],[274,469]],
          'changed price sites')
    fees = {(int(r['slot']),int(r['choice'])):int(r['extra']) for r in rows(A27,'fees',b)}
    path = data/f'larch3-A27-B27.vrbzyRru/d2/choices/{b}.json'
    dist = Counter({0:1})
    for j,menu in enumerate(json.loads(path.read_text())):
        added = Counter()
        for f,v in dist.items():
            for k,(_,_,ways) in enumerate(menu):
                added[f+fees.get((j,k),0)] += v*ways
        dist = added
    check(sum(dist.values())==parent['factor'],'changed secondary factor')
    volume,bank = read(-1)
    price = prices(bank)
    weights = Counter()
    current = {}
    for (v,k),w in small.items():
        for f,t in dist.items():
            need = parent['target']+k+f-v
            for u,base in volume.items():
                if u>=need:
                    key = f,-1,u,u-need
                    weights[key] += w*t
                    current[key] = price(u,u-need,base)
    names = json.loads((data/'larch3-A19-B19.eMcgLgLA/d2/names.json').read_text())[str(b)]
    blocks = [sum(x for k,x in enumerate(names['units']) if y>>k&1) for y in children]
    bans = [mask for mask in names['banned'] if sum(x&mask for x in blocks)==mask
            and all((x&mask) in (0,x) for x in blocks)]
    total = sum(v*weights[k] for k,v in current.items())
    for r in rows(out,'targets',b):
        fee,u,s = (int(r[k]) for k in ('fee','primary','slack'))
        key = fee,-1,u,s
        check(current[key]*weights[key]==int(r['weight']) and len(children)==int(r['children'])
              and len(bans)==int(r['bans']),'changed secondary target')
        total -= int(r['weight'])
    check(total==0,'missing target weights')
    return current,weights


class Audit(Previous):
    def __init__(self,data,out,weights):
        last = data/'larch3-A33-B33.E0k2xWC6/d2'
        super().__init__(data,last,weights)
        for action in rows(OLD,'actions',91):
            if action['kind']=='control':
                continue
            name = action['action']
            _,arm,h = name.split('-')
            hist = packed(last/f'charts/{name}.json')
            super().update(int(action['step']),arm,int(h),10+int(h),hist)
        self.priority('A33')
        check(not self.costs,'incomplete A33 replay')
        self.out = out
        self.effects = {r['step']:r for r in records(out/'d2-effects.tsv')}
        for r in records(out/'d2-branches.tsv'):
            key = tuple(int(r[k]) for k in ('reading','primary','slack','side','trigger'))
            step = int(r['step'])
            check(key not in self.costs[step],'duplicate branch')
            self.costs[step][key] = r
        self.priority('A33')
        tags = {r['group'] for r in rows(out,'actions',91)}
        self.surcharge,_ = proof(data,tags,list(records(out/'d2-certificates.tsv')))
        blocked,_ = survey(data,list(records(out/'d2-trigger.tsv')))
        for flag,(unfiltered,filtered) in enumerate((('j','u'),('k','v'))):
            def fields(stem):
                raw = problem(data,out,f'91-{stem}11-1')[2]
                return list(map(int,raw.split()))
            a,b = fields(unfiltered),fields(filtered)
            n = a[3]
            start = 12+n
            check(a[:start]==b[:start] and len(a)==len(b) and n==76,'different trigger basis')
            observed = set()
            for j in range(start,len(a),4):
                if a[j:j+4]==b[j:j+4]:
                    continue
                x = (a[j]<<64)|a[j+1]
                check(a[j:j+3]==b[j:j+3] and b[j+3]==255,'invalid exclusion')
                if x>>55&1:
                    x ^= (1<<55)|(1<<n)
                    x ^= (1<<(n+1))-1
                check(x not in observed,'duplicate exclusion')
                observed.add(x)
            check(observed==blocked[flag],'missing trigger exclusion')

    def update(self,step,arm,h,floor,hist):
        tag = arm[1:]
        flag = int(arm[0] in 'ekv')
        if arm[0] in 'jkuv':
            old_h = 2 if tag=='26' else 1
            bound = self.prior.read('AB'[flag]+tag,old_h)
            observed = Counter()
            for (u,i,j,t,r),v in hist.items():
                if max(i-2,0)+max(j-2,0)+4*max(r-2,0)<=old_h:
                    observed[u,i,j,r] += v
            check(not observed-bound,'four-mark projection exceeds 163')
        bills = self.costs.pop(step,{})
        ordinary = self.book.sums()
        for row in self.book.entries:
            if row['query'][-2:]!=tag:
                continue
            side = int(row['side'])
            need = 0 if row['required']=='-' else len(row['required'].split(','))
            label = need+side*(need+1)
            tested,base = Counter(),Counter()
            for (c,i,j,t,*extra),v in hist.items():
                if c>>5!=label:
                    continue
                due = max(0,i-2)+max(0,j-2)+max(0,t-2)
                if extra:
                    due += 4*max(0,extra[0]-2)
                old = 0 if c&16 else max(2*(i==1),j==1,2*(1 in extra))
                new = self.surcharge[tag,side,int(bool(c&16)),int(t<=2)]
                for g,loss in enumerate(row['lost_pairs'].split(',')):
                    for s in range(h+1):
                        left = s-due-loss.count('1')
                        if left>=old:
                            base[g,c&15,s,c&16] += v
                        if left>=max(old,new):
                            tested[g,c&15,s,c&16] += v
            book = self.book.current[tag,flag,row['side']]
            for k,v in book.items():
                g,u,s,t = k
                if s<=h and u>=floor:
                    if arm[0] in 'uv':
                        if side or not t or s:
                            continue
                        base[k] = v
                    ordinary[g+3*flag,u,s] -= v-min(v,base[k])
                    r = bills.pop((g,u,s,side,t//16))
                    book[k] = min(v,tested[k])
                    check(r['leaf']==tag and int(r['incumbent'])==v and int(r['ordinary'])==base[k]
                          and int(r['proposed'])==tested[k] and int(r['selected'])==book[k],
                          'incorrect leaf charge')
        check(not bills,'missing leaf assignment')
        return self.book.sums(),ordinary


def verify(data,out,b,baseline):
    read = (lambda g:secondary(data,b)) if b in SECONDARY else options(data,b)
    current,weights = basis(data,out,b,read)
    initial = current.copy()
    def total():
        return sum(w*current[k] for k,w in weights.items())
    check(total()==baseline,'old upper')
    if b==91:
        audit = Audit(data,out,weights)
    quotes = defaultdict(dict)
    for r in rows(out,'quotes',b):
        key = tuple(int(r[q]) for q in ('fee','group','primary','slack'))
        index = int(r['step'])
        check(key not in quotes[index],'duplicate receipt')
        quotes[index][key] = r
    for action in rows(out,'actions',b):
        before = total()
        step = int(action['step'])
        name,kind = action['action'],action['kind']
        box,arm,h = name.split('-')
        h = int(h)
        check(b==int(box) and int(action['budget'])==h,'action domain')
        ledger = quotes.pop(step,{})
        if kind in ('memory','control'):
            check(not ledger and before==int(action['after'])==int(action['before'])==
                  int(action['proposed']) and not int(action['gain']),'charged control or refusal')
            continue
        hist = packed(out/f'charts/{name}.json')
        if b==91:
            floor = 10+h
            sums,ordinary = audit.update(step,arm,h,floor,hist)
            ordinary_total = before
        else:
            narrow = arm in ('release','exact','single')
            floor = {3:13 if narrow else 14,5:9 if narrow else 10,
                     14:11,39:11,43:13,16:12,18:13,41:12,89:14}[b]+h
            label = {3:'1236',5:'1245'}.get(b,'1234')
            counts = Counter()
            for k,ways in hist.items():
                multiple = (1,1,1,2 if b in SECONDARY else 1)
                due = sum(w*max(0,t-2) for w,t in zip(multiple,k[1:]))
                check(len(k)==5 and ways>0,'unpriced resolution')
                if due<=h:
                    counts[k[0],due] += ways
        price = {}
        trial = 0
        for cell,w in weights.items():
            f,g,u,s = cell
            selected = ((g>=3)==(arm[0] in 'ekv') and s<=(0 if arm[0] in 'uv' else h) if b==91 else
                        g in (0,1) if arm=='single' else g in (2,3) if narrow else g==-1)
            if u<floor or not selected:
                trial += current[cell]*w
                continue
            if b==91:
                value = sums[g,u,s]
                ordinary_total -= w*max(0,current[cell]-ordinary[g,u,s])
            else:
                volume,bank = read(g)
                if g not in price:
                    price[g] = prices({**bank,label:(h,counts)})
                value = price[g](u,s,volume[u])
            r = ledger.pop(cell)
            check(int(r['ways'])==w and int(r['incumbent'])==current[cell] and
                  int(r['proposed'])==value,'changed cell')
            trial += value*w
            current[cell] = min(value,current[cell])
            check(current[cell]==int(r['selected']),'lost tighter cell')
        check(not ledger and int(action['before'])==before and int(action['after'])==total() and
              int(action['proposed'])==trial and int(action['gain'])==before-total(),'parent action')
        if b==91:
            r = audit.effects.pop(str(step))
            check(r['action']==name and int(r['before'])==before and int(r['certified'])==total()
                  and int(r['ordinary'])==ordinary_total and
                  int(r['conditional_gain'])==ordinary_total-total(),'conditional benefit')
    if b==91:
        audit.priority('A34')
        check(not audit.costs and not audit.effects,'unexamined branch charges')
    check(not quotes,'unused receipt')
    cells = Counter()
    changes = Counter()
    for (f,g,u,s),w in weights.items():
        cells[f,s] += current[f,g,u,s]*w
        changes[f,s] += (initial[f,g,u,s]-current[f,g,u,s])*w
    for r in rows(out,'changed',b):
        k = int(r['fee']),int(r['slack'])
        change = changes.pop(k)
        check(change==int(r['gain']) and cells[k]==int(r['after']) and
              int(r['before'])==cells[k]+change,'changed target')
    for r in rows(out,'residual',b):
        check(cells.pop((int(r['fee']),int(r['slack'])))==int(r['weight']),'wrong residual')
    check(not +cells and not +changes,'missing residual or gain')
    return total()


def main(data,out):
    old = list(records(OLD/'d2-upper.tsv'))
    prior = {int(r['box']):int(r['best']) for r in old[:-1]}
    fresh = list(records(out/'d2-upper.tsv'))
    check(len(old)==len(fresh)==98 and len(prior)==97,'changed partition')
    result = 0
    for r in fresh[:-1]:
        b = int(r['box'])
        base = prior.pop(b)
        value = verify(data,out,b,base) if b in (3,5,91,*SECONDARY) else base
        check(base==int(r['A33']) and value==int(r['best'])==int(r['A34'])<=base,
              'changed parent upper')
        result += value
    row = fresh[-1]
    check(not prior and row['box']=='all' and row['A33']==old[-1]['best'] and
          result==int(row['best'])==int(row['A34']),'incorrect total')
    print('d2 verified',result,flush=True)


if __name__=='__main__':
    main(*map(Path,sys.argv[1:]))
