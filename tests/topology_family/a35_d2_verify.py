"""Reconstruct A35 d2 branch charges from A28's literal incidence rows."""
from collections import Counter,defaultdict
from pathlib import Path
import sys

from a24_d2 import PALETTE
from a24_d2_verify import packed
from a27_joint_bans import anchor
from a28_d2 import bans
from a29_d2_verify import PUB,prices,records,rows
from a30_d2_verify import options
from a32_d2_verify import prior as secondary
from a34_d2_verify import Audit as Previous,basis as previous
from a34_d2_trigger import exclusions
from a35_d2 import check,problem
from a35_d2_proofs import Proofs

OLD = PUB/'A34-B34'


def basis(data,out,b,read):
    if b in (52,53):
        current,weights = secondary(data,b,read)
        folder = PUB/'A32-B32'
    else:
        current,weights = previous(data,out,b,read)
        folder = OLD
    for r in rows(folder,'quotes',b):
        key = tuple(int(r[q]) for q in ('fee','group','primary','slack'))
        check(weights[key]==int(r['ways']) and current[key]==int(r['incumbent']),
              'changed prior receipt')
        current[key] = int(r['selected'])
    if b in (52,53):
        targets = {k:v*weights[k] for k,v in current.items() if v*weights[k]}
        for r in rows(out,'targets',b):
            k = int(r['fee']),-1,int(r['primary']),int(r['slack'])
            check(targets.pop(k)==int(r['weight']),'wrong secondary target')
        check(not targets,'missing secondary weight')
    return current,weights


def splits(s):
    return set() if s=='-' else {int(x,16) for x in s.split(',')}


class Audit:
    def __init__(self,data,out,weights):
        last = data/'larch3-A34-B34.5CDG4dw9/d2'
        earlier = Previous(data,last,weights)
        for r in rows(OLD,'actions',91):
            arm = r['action'].split('-')[1]
            h = int(r['budget'])
            hist = packed(last/f"charts/{r['action']}.json")
            earlier.update(int(r['step']),arm,h,10+h,hist)
        earlier.priority('A34')
        check(not earlier.costs,'incomplete A34 replay')
        self.book = {}
        for (leaf,flag,side),book in earlier.book.current.items():
            for (g,u,s,t),v in book.items():
                self.book[leaf,int(side),flag,g,u,s,t//16] = v
        self.entries = {}
        for r in earlier.book.entries:
            tag,side = r['query'][-2:],int(r['side'])
            yes,no = splits(r['required']),splits(r['excluded'])
            digit = len(yes)+(len(yes)+1)*side
            if int(r['test'],16):
                (yes if side else no).add(int(r['test'],16))
            self.entries[tag,side] = yes,no,digit,r['lost_pairs'].split(',')
        self.data,self.out = data,out
        self.weights = earlier.weights
        self.priority('A34')
        self.costs = defaultdict(dict)
        for r in records(out/'d2-branches.tsv'):
            key = (r['leaf'],*(int(r[k]) for k in ('side','reading','primary','slack','trigger')))
            step = int(r['step'])
            check(key not in self.costs[step],'repeated charge')
            self.costs[step][key] = r
        self.effects = {int(r['step']):r for r in records(out/'d2-effects.tsv')}
        self.labels = defaultdict(dict)
        for r in records(out/'d2-labels.tsv'):
            step,bit = int(r['step']),int(r['bit'])
            check(bit not in self.labels[step],'duplicate flag')
            self.labels[step][bit] = int(r['split'],16)
        self.cert = Proofs(data)
        names = []
        for r in records(out/'d2-edges.tsv'):
            cut = int(r['split'],16)
            check(int(r['bit'])==len(names) and cut>(names[-1] if names else 0),
                  'invalid incidence alphabet')
            names.append(cut)
        def decode(code):
            mask = int(code,16)
            check(not mask>>len(names),'unrecorded split')
            return {x for i,x in enumerate(names) if mask>>i&1}
        for r in records(out/'d2-statements.tsv'):
            ident = self.cert.add(int(r['ambiguous']),int(r['trigger']),decode(r['required']),
                                  decode(r['absent']),tuple(map(int,r['scores'])))
            check(ident==int(r['statement']),'repeated statement')
        for r in rows(out,'actions',91):
            arm = r['action'].split('-')[1]
            if arm[0] in 'uv' and r['kind']!='memory':
                self.cert.pairs_for(arm)
        verified = self.cert.solve(list(records(out/'d2-proofs.tsv')))
        for name,table in verified.items():
            expected = [tuple(r.values()) for r in records(out/f'd2-{name}.tsv')]
            check(expected==[tuple(map(str,row)) for row in table],'unverified '+name)
        p = self.cert.p
        self.blocked = exclusions(data)[0]
        self.bans = {y for _,y in bans(p)}
        self.trigger = anchor(p.row,p.parent)
        self.seen = {z for arm in self.cert.pairs for m,x,y,z in self.cert.pairs[arm]}
        self.four = set()

    def priority(self,stage):
        total = Counter()
        for (tag,side,flag,g,u,s,t),v in self.book.items():
            total[tag,flag,s] += v*self.weights[g+3*flag,u,s]
        for r in records(self.out/'d2-priority.tsv'):
            if r['stage']==stage:
                k = r['leaf'],int(r['ambiguous']),int(r['slack'])
                check(total.pop(k)==int(r['weight']),'branch priority')
        check(not +total,'unrecorded priority')

    def check_labels(self,step,name):
        raw = list(map(int,problem(self.data,self.out,name)[2].split()))
        n = raw[3]
        labels = {}
        for i in range(12+n,len(raw),4):
            x = raw[i]<<64|raw[i+1]
            if x>>55&1:
                x ^= (1<<55)|(1<<n)
                x ^= (1<<(n+1))-1
            flag = raw[i+2]>>9
            if flag:
                bit = flag.bit_length()-1
                check(flag==1<<bit and bit not in labels,'ambiguous flag')
                labels[bit] = x
        check(labels==self.labels.pop(step,{}) and set(labels)==set(range(len(labels))),
              'changed edge identification')
        return labels

    def classify(self,arm,c,edges):
        if arm[1:]=='all':
            chosen = [k for k,(yes,no,digit,losses) in self.entries.items()
                      if yes<=edges and not edges&no]
            check(len(chosen)==1,'incidence did not select one leaf')
            return chosen[0]
        for k,(yes,no,digit,losses) in self.entries.items():
            if k[0]==arm[1:] and c//32==digit:
                return k
        return None

    def update(self,step,name,h,floor,hist):
        _,arm,_ = name.split('-')
        leaf = arm[1:]
        flag = int(arm[0] in 'kv')
        filtered = arm[0] in 'uv'
        high = 0 if filtered else h
        labels = self.check_labels(step,name)
        classes = set(labels.values())
        bills = self.costs.pop(step,{})
        ordinary,paired,certified = Counter(),Counter(),Counter()
        for (coded,i,j,t,r),count in hist.items():
            mask,c = divmod(coded,512)
            present = {x for bit,x in labels.items() if mask>>bit&1}
            trigger = c//16%2
            fee = max(i-2,0)+max(j-2,0)+max(t-2,0)+4*max(r-2,0)
            basic = 0 if trigger else max(2*(i==1),int(j==1),2*(r==1))
            if leaf=='xx':
                for g in range(3):
                    for s in range(fee+basic,h+1):
                        ordinary[g+3*flag,c%16,s] += count
                continue
            chosen = self.classify(arm,c,present)
            if chosen is None or fee>high:
                continue
            tag,side = chosen
            if filtered and (side or not trigger):
                continue
            yes,no,digit,losses = self.entries[chosen]
            have = yes|present
            absent = no|self.bans|(classes-present)
            (have if trigger else absent).add(self.trigger)
            if filtered:
                absent |= self.blocked[flag]
            code = tuple(min(x,3) for x in (j,t,r,i))
            key = flag,trigger,tuple(sorted(have)),tuple(sorted(absent)),code
            ref = self.cert.index[key]
            self.seen.add(ref)
            forbidden = any(x in present and y in present and self.cert.charges[z]>0
                            for m,x,y,z in self.cert.pairs.get(arm,()))
            for g,digits in enumerate(losses):
                for s in range(high+1):
                    left = s-fee-digits.count('1')
                    if left<basic:
                        continue
                    k = tag,side,g,c%16,s,trigger
                    ordinary[k] += count
                    if forbidden:
                        continue
                    paired[k] += count
                    if left>=self.cert.charges[ref]:
                        certified[k] += count
        if leaf=='xx':
            check(not bills,'billed coarse observation')
            return [ordinary]*3
        expanded = high==4 and not flag in self.four
        if expanded:
            check(leaf=='all','partial slack-four partition')
            self.four.add(flag)
            for tag,side in self.entries:
                for g,u,s in self.weights:
                    if s==4 and (g>=3)==flag:
                        self.book[tag,side,flag,g%3,u,4,0] = ordinary[tag,side,g%3,u,4,0]
                        self.book[tag,side,flag,g%3,u,4,1] = ordinary[tag,side,g%3,u,4,1]
        totals = [Counter() for q in range(3)]
        for k,inc in self.book.items():
            tag,side,a,g,u,s,t = k
            if flag!=a:
                continue
            if (tag==leaf or leaf=='all') and u>=floor and s<=high and not (filtered and (side or not t)):
                obs = tag,side,g,u,s,t
                proposals = [q[obs] for q in (ordinary,paired,certified)]
                values = [min(inc,x) for x in proposals]
                r = bills.pop(obs)
                check(r['incumbent']==('-' if expanded and s==4 else str(inc)) and
                      [int(r[z]) for z in ('ordinary','paired','proposed')]==proposals and
                      int(r['selected'])==values[-1],'changed charge')
                self.book[k] = values[-1]
            else:
                values = [inc]*3
            for q,v in zip(totals,values):
                q[g+3*flag,u,s] += v
        check(not bills,'unused branch comparison')
        return totals


def pivots(data,out,name):
    b = int(name.split('-')[0])
    fields = list(map(int,problem(data,out,name)[2].split()))
    n = fields[3]
    labels = fields[11:12+n]
    labels[5],labels[n] = labels[n],labels[5]
    check(labels[4]==labels[n]==8,'lost 323 observation')
    edges = []
    for j in range(n+12,len(fields),4):
        x = fields[j]<<64|fields[j+1]
        cut = {n if i==5 else i for i in range(n) if x>>i&1}
        edges.append(cut)
    all_tips = set(range(n+1))
    seen = set()
    for r in rows(out,'pivots',b):
        slot = int(r['slot'])
        exact = r['reading']=='wide'
        sides = [all_tips-x if slot in x else x for x in edges]
        colors = [((3,2,1) if exact and i in (4,n) else PALETTE[t]) for i,t in enumerate(labels)]
        peak = max(min(sum(colors[i][j]==c for i in side) for c in (1,2))
                   for side in sides for j in range(3))
        count = sum({4,n}<=side for side in sides) if exact else 0
        check(count==int(r['joined']) and peak==int(r['peak_minority']),'pivot test')
        seen.add((slot,r['reading']))
    check(seen=={(i,s) for i in all_tips for s in ('wide','loose')},'incomplete pivot panel')


def verify(data,out,b,baseline):
    read = options(data,b)
    current,weights = basis(data,out,b,read)
    previous = current.copy()
    def total():
        return sum(w*current[k] for k,w in weights.items())
    check(total()==baseline,'old upper')
    if b==91:
        audit = Audit(data,out,weights)
    quotes = defaultdict(dict)
    for r in rows(out,'quotes',b):
        key = tuple(int(r[q]) for q in ('fee','group','primary','slack'))
        index = int(r['step'])
        check(key not in quotes[index],'duplicate quote')
        quotes[index][key] = r
    for action in rows(out,'actions',b):
        before = total()
        step = int(action['step'])
        name,kind = action['action'],action['kind']
        box,arm,h = name.split('-')
        h = int(h)
        check(b==int(box) and int(action['budget'])==h,'action domain')
        ledger = quotes.pop(step,{})
        if kind=='memory':
            check(not ledger and before==int(action['after'])==int(action['before'])==
                  int(action['proposed']) and not int(action['gain']),'charged refusal')
            continue
        if kind=='credit':
            pivots(data,out,name)
        hist = packed(out/f'charts/{name}.json')
        if b==91:
            floor = 10+h
            sums = audit.update(step,name,h,floor,hist)
            effects = [before]*3
        else:
            floor = {3:13 if arm=='exact' else 14,5:9 if arm=='0' else 10,52:11,53:12}[b]+h
            symbol = {3:'1236',5:'1245' if arm=='wide' else '125',52:'124',53:'124'}[b]
            counts = Counter()
            for k,ways in hist.items():
                due = sum(max(0,t-2) for t in k[1:])
                check(len(k)==1+len(symbol) and ways>0 and due<=h,'unpriced resolution')
                counts[k[0],due] += ways
        price = {}
        trial = 0
        for cell,w in weights.items():
            f,g,u,s = cell
            selected = ((g>=3)==(arm[0] in 'kv') and s<=(0 if arm[0] in 'uv' else h)
                        if b==91 else g in (0,1) if arm=='0' else
                        g in (2,3) if arm=='exact' else g==-1)
            if u<floor or not selected:
                trial += current[cell]*w
                continue
            if b==91:
                value = sums[-1][g,u,s]
                for idx,summary in enumerate(sums):
                    effects[idx] -= w*max(0,current[cell]-summary[g,u,s])
            else:
                volume,bank = read(g)
                if g not in price:
                    price[g] = prices({**bank,symbol:(h,counts)})
                value = price[g](u,s,volume[u])
            r = ledger.pop(cell)
            check(int(r['ways'])==w and int(r['incumbent'])==current[cell] and
                  int(r['proposed'])==value,'changed proposal')
            trial += value*w
            current[cell] = min(value,current[cell])
            check(current[cell]==int(r['selected']),'lost tighter cell')
        check(not ledger and int(action['before'])==before and int(action['after'])==total() and
              int(action['proposed'])==trial and int(action['gain'])==before-total(),'parent action')
        if b==91:
            r = audit.effects.pop(step)
            check(r['action']==name and int(r['before'])==before and
                  [int(r[k]) for k in ('ordinary','paired','certified')]==effects and
                  effects[-1]==total() and int(r['pair_gain'])==effects[0]-effects[1] and
                  int(r['extra_gain'])==effects[1]-effects[2],'conditional benefit')
    if b==91:
        audit.priority('A35')
        check(not audit.costs and not audit.effects and not audit.labels and
              audit.seen==set(audit.cert.index.values()),'unused incidence evidence')
    check(not quotes,'unused receipt')
    cells,changes = Counter(),Counter()
    for (f,g,u,s),w in weights.items():
        cells[f,s] += current[f,g,u,s]*w
        changes[f,s] += (previous[f,g,u,s]-current[f,g,u,s])*w
    for r in rows(out,'changed',b):
        key = int(r['fee']),int(r['slack'])
        change = changes.pop(key)
        check(change==int(r['gain']) and cells[key]==int(r['after']) and
              int(r['before'])==cells[key]+change,'changed target')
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
        value = verify(data,out,b,base) if b in (3,5,52,53,91) else base
        check(base==int(r['A34']) and value==int(r['best'])==int(r['A35'])<=base,
              'changed parent upper')
        result += value
    row = fresh[-1]
    check(not prior and row['box']=='all' and row['A34']==old[-1]['best'] and
          result==int(row['best'])==int(row['A35']),'incorrect total')
    print('d2 verified',result,flush=True)


if __name__=='__main__':
    main(*map(Path,sys.argv[1:]))
