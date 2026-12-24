"""Reconstruct the exchange leaves and enumerate every disjoint price threshold."""
from collections import Counter, defaultdict
from pathlib import Path
import sys

from a23_joint_mixed import check
from a24_d2_verify import packed
from a29_d2_verify import PUB, prices, records, rows
from a30_d2_verify import options
from a31_d2_verify import Leaves, started
from a33_d2_conflicts import certificate
from a33_d2 import problem

A31,A32 = PUB/'A31-B31',PUB/'A32-B32'


def prior(data,b,read):
    current,weights = started(data,b,read)
    for folder in (A31,A32):
        for r in rows(folder,'quotes',b):
            key = tuple(int(r[q]) for q in ('fee','group','primary','slack'))
            check(weights[key]==int(r['ways']) and current[key]==int(r['incumbent']),
                  'changed prior receipt')
            current[key] = int(r['selected'])
    return current,weights


class Audit:
    def __init__(self,data,out,weights):
        self.out = out
        proofs = list(certificate(data,True))
        observed = [tuple(r.values()) for r in records(out/'d2-certificates.tsv')]
        check([tuple(map(str,r)) for r in proofs]==observed,'conditional conflict certificate')
        self.paid = {s:x for s,x,required,amount,edges,total in proofs if amount==2}
        # Restore the original tip labels by exchanging the outgroup
        # and slot 55 and, if necessary, taking the complementary side.
        expected = {int(x,16) for s,x,*_ in proofs if s not in (22,424)}
        for plain,limited in (('j','u'),('k','v')):
            def raw(letter):
                text = problem(data,out,f'91-{letter}00-1')[2]
                return list(map(int,text.split()))
            a,b = raw(plain),raw(limited)
            n = a[3]
            start = 12+n
            check(n==76 and a[:start]==b[:start] and len(a)==len(b),'changed exclusion base')
            changed = set()
            for j in range(start,len(a),4):
                if a[j:j+4]==b[j:j+4]:
                    continue
                x = (a[j]<<64)|a[j+1]
                check(a[j:j+3]==b[j:j+3] and b[j+3]==255,'invalid exclusion')
                if x>>55&1:
                    x ^= (1<<55)|(1<<n)
                    x ^= (1<<(n+1))-1
                check(x not in changed,'duplicate exclusion')
                changed.add(x)
            check(changed==expected,'unproved exclusion')
        self.weights = Counter()
        for (fee,g,u,s),w in weights.items():
            self.weights[g,u,s] += w
        audit = Leaves(data,data/'larch3-A31-B31.hrSfmI5A/d2')
        for action in rows(A31,'actions',91):
            if action['kind'] in ('memory','auxiliary'):
                continue
            arm = action['action'].split('-')[1]
            h = int(action['budget'])
            floor = 10+h if arm[0] in 'pq' else {1:11,2:0,3:13}[h]
            audit.update(arm,h,floor)
        check(len(audit.seen)==30 and not +audit.pending,'incomplete old leaves')
        self.book = audit.entries
        self.prior = audit
        self.costs = defaultdict(dict)
        for r in records(out/'d2-branches.tsv'):
            key = tuple(int(r[k]) for k in ('reading','primary','slack','side','trigger'))
            step = int(r['step'])
            check(key not in self.costs[step],'duplicate branch')
            self.costs[step][key] = r
        self.priority('A32')

    def priority(self,stage):
        totals = Counter()
        for (leaf,flag,side),book in self.book.current.items():
            for (g,u,s,t),value in book.items():
                totals[leaf,flag,s] += self.weights[g+3*flag,u,s]*value
        for r in records(self.out/'d2-priority.tsv'):
            if r['stage']==stage:
                k = r['leaf'],int(r['ambiguous']),int(r['slack'])
                check(totals.pop(k)==int(r['weight']),'branch priority')
        check(not +totals,'missing leaf')

    def update(self,step,arm,h,floor,hist):
        tag = arm[1:]
        flag = int(arm[0] not in 'ju')
        if arm[0] in 'jkuv':
            # A31 measured the old triple through two on 26 and
            # through one on the remaining exchange leaves.
            old_h = h if tag=='26' else 1
            bound = self.prior.read('AB'[flag]+tag,old_h)
            observed = Counter()
            for (u,i,j,t,r),v in hist.items():
                if max(i-2,0)+max(j-2,0)+4*max(r-2,0)<=old_h:
                    observed[u,i,j,r] += v
            check(not observed-bound,'four-mark projection exceeds 163')
        bills = self.costs.pop(step,{})
        for row in self.book.entries:
            if row['query'][-2:]!=tag:
                continue
            side = int(row['side'])
            need = 0 if row['required']=='-' else len(row['required'].split(','))
            label = need+side*(need+1)
            tested = Counter()
            for (c,i,j,t,*extra),v in hist.items():
                if c>>5!=label:
                    continue
                due = max(0,i-2)+max(0,j-2)+max(0,t-2)
                if extra:
                    due += 4*max(0,extra[0]-2)
                if not c&16:
                    mandatory = row['required'].split(',')
                    paid = extra and (self.paid[424] in mandatory or
                                      (self.paid[22] in mandatory and t<3))
                    due += max(2*(i==1),j==1,2*(1 in extra),2*bool(paid))
                for g,loss in enumerate(row['lost_pairs'].split(',')):
                    for s in range(due+loss.count('1'),h+1):
                        tested[g,c&15,s,c&16] += v
            book = self.book.current[tag,flag,row['side']]
            for k,v in book.items():
                g,u,s,t = k
                if s<=h and u>=floor:
                    if arm[0] in 'uv' and (s or t):
                        continue
                    r = bills.pop((g,u,s,side,t//16))
                    book[k] = min(v,tested[k])
                    check(r['leaf']==tag and int(r['incumbent'])==v and
                          int(r['proposed'])==tested[k] and int(r['selected'])==book[k],
                          'incorrect leaf charge')
        check(not bills,'missing leaf assignment')
        return self.book.sums()


def verify(data,out,b,baseline):
    read = options(data,b)
    current,weights = prior(data,b,read)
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
            sums = audit.update(step,arm,h,floor,hist)
        else:
            floor = (13 if b==3 else 9)+h
            narrow = 0 if arm=='single' else int(arm)
            label = ('1236' if b==3 else '1245') if arm=='single' else '123'
            counts = Counter()
            for k,ways in hist.items():
                due = sum(max(0,v-2) for v in k[1:])
                check(due<=h and ways>0,'unpriced resolution')
                counts[k[0],due] += ways
        price = {}
        trial = 0
        for cell,w in weights.items():
            f,g,u,s = cell
            selected = u>=floor and ((g>=3)==(arm[0] not in 'ju') and s<=(0 if arm[0] in 'uv' else h) if b==91 else g in (narrow,narrow+1))
            if not selected:
                trial += current[cell]*w
                continue
            if b==91:
                value = sums[g,u,s]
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
        audit.priority('A33')
        check(not audit.costs,'unexamined branch charges')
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
    old = list(records(A32/'d2-upper.tsv'))
    prior = {int(r['box']):int(r['best']) for r in old[:-1]}
    fresh = list(records(out/'d2-upper.tsv'))
    check(len(old)==len(fresh)==98 and len(prior)==97,'changed partition')
    result = 0
    for r in fresh[:-1]:
        b = int(r['box'])
        base = prior.pop(b)
        value = verify(data,out,b,base) if b in (3,5,91) else base
        check(base==int(r['A32']) and value==int(r['best'])==int(r['A33'])<=base,
              'changed parent upper')
        result += value
    row = fresh[-1]
    check(not prior and row['box']=='all' and row['A32']==old[-1]['best'] and
          result==int(row['best'])==int(row['A33']),'incorrect total')
    print('d2 verified',result,flush=True)


if __name__=='__main__':
    main(*map(Path,sys.argv[1:]))
