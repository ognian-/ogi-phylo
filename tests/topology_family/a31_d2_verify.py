"""Reassemble A31 by checking every disjoint assignment and every cutoff."""
from collections import Counter, defaultdict
from pathlib import Path
import json
import sys

from a23_joint_mixed import check
from a24_d2_verify import packed
from a27_joint_profile import domain
from a29_d2_verify import A27, A28, PUB, prices, records, rows
from a30_d2_verify import Audit, initial, options, triple

A30 = PUB/'A30-B30'


def started(data,b,read):
    if b!=97:
        current,weights = initial(data,b,read)
        for r in rows(A30,'quotes',b):
            key = tuple(int(r[q]) for q in ('fee','group','primary','slack'))
            check(weights[key]==int(r['ways']) and current[key]==int(r['incumbent']),
                  'changed A30 receipt')
            current[key] = int(r['selected'])
        return current,weights
    row,_,axes,_,small = domain(data,b)
    check([a['remove'] for a in axes[:3]]==[[574],[121],[1042]] and
          small=={(0,0):1} and row['target']==15,'wrong 97 price basis')
    old = data/'larch3-A27-B27.vrbzyRru/d2'
    fees = {(int(r['slot']),int(r['choice'])):int(r['extra']) for r in rows(A27,'fees',b)}
    dist = Counter({0:1})
    for j,menu in enumerate(json.loads((old/'choices/97.json').read_text())):
        added = Counter()
        for f,v in dist.items():
            for k,(_,_,ways) in enumerate(menu):
                added[f+fees.get((j,k),0)] += v*ways
        dist = added
    volume = {u:w for (u,i,j,t),w in packed(old/'boost/97-00-0.json').items()}
    weights = {(f,-1,u,u-f-15):v for f,v in dist.items() for u in volume if u>=f+15}
    check(len(weights)==3 and sum(dist.values())==row['factor'],'97 opportunities')
    current = {}
    for key in weights:
        _,_,u,s = key
        current[key] = sum(v for (c,i,j,t),v in packed(old/'boost/97-12-3.json').items()
                           if c==u and t<=s)
    return current,weights


class Leaves:
    def __init__(self,data,out):
        self.data,self.out = data,out
        self.prev = data/'larch3-A30-B30.H0IyfLus/d2'
        audit = Audit(data,self.prev)
        for r in rows(A30,'actions',91):
            if r['kind']!='auxiliary':
                audit.update(r['action'])
        self.entries = audit.leaves
        self.pending = Counter()
        self.seen = set()
        _,_,axes,_,_ = domain(data,91)
        _,a,b = axes[1]['mark']
        full = a|b
        check(not a&b and full==2**77-1 and axes[1]['remove']==[1042],'changed 1042')
        for r in records(out/'d2-obstructions.tsv'):
            x = int(r['trigger'],16)
            check(x&a and x&b and a&~x and b&~x,'missing two-sided witness')
            tests = {int(r['first'],16),int(r['second'],16)}
            for side in (a,b):
                check(side&~x in tests or (side&~x)^full in tests,'uncovered exterior')
        for r in records(out/'d2-matched.tsv'):
            x = int(r['trigger'],16)
            check(r['blocked_sites']=={'MNO':'496','PWT':'496,265'}.get(r['readings'],'-'),
                  'overlapping exclusion sets')
            def same(side,key):
                return side in (int(r[key],16),int(r[key],16)^full)
            check(any((i&x).bit_count()==1 and same(i&~x,'first_exterior') and
                      same(j&x,'second_interior') and same(j&~x,'second_exterior')
                      for i,j in ((a,b),(b,a))),
                  'unmatched color choice')

    def read(self,arm,h):
        tag = arm[1:]
        def load(label):
            if label=='C' and h<3:
                return self.entries.raw[tag].copy()
            for folder in (self.out,self.prev,self.data/'larch3-A29-B29.mhdFDpuN/d2'):
                path = folder/f'charts/91-{label}{tag}-{h}.json'
                if path.exists():
                    return packed(path)
            raise AssertionError('missing reading')
        char = arm[0]
        if char in 'BLSXFIOT':
            a,b,c = {'B':'ACB','L':'JKL','S':'QRS','X':'UVX','F':'DEF','I':'GHI','O':'MNO','T':'PWT'}[char]
            hist = load(a)
            for x,sign in ((b,1),(c,-1)):
                for (u,i,j,t),w in load(x).items():
                    if max(i-1,0)+max(j-2,0)+4*max(t-1,0)<=h:
                        hist[u,i+1,j,t+1] += sign*w
        else:
            hist = load(char)
        check(min(hist.values(),default=0)>=0,'negative restoration')
        return +hist

    def update(self,arm,h,floor):
        char,tag = arm[0],arm[1:]
        flag = int(char in 'BLSXFIOTq')
        if arm=='Cxx':
            self.pending = self.read(arm,h)
        else:
            selected = [r for r in self.entries.entries if r['query'][-2:]==tag]
            check(bool(selected),'unknown leaf')
            if char=='C':
                check(tag not in self.seen,'duplicate leaf')
                self.seen.add(tag)
            if char in 'ABCpq':
                original = self.read(arm,h)
            else:
                original = self.read('AB'[flag]+tag,h)
            for r in selected:
                side = r['side']
                yes = 0 if r['required']=='-' else len(r['required'].split(','))
                digit = yes+int(side)*(yes+1)
                exact = self.entries.charge(r,original,h)
                if char in 'pq':
                    exact.clear()
                    for (u,i,j,t),v in original.items():
                        if u>>5!=digit:
                            continue
                        due = max(0,i-2)+max(0,j-2)+max(0,t-2)
                        if not u&16:
                            due += max(2*(i==1),j==1)
                        for g,loss in enumerate(r['lost_pairs'].split(',')):
                            for s in range(due+loss.count('1'),h+1):
                                exact[g,u%16,s,u&16] += v
                    if char=='q':
                        # For each fixed response try both potential scores
                        # of the unobserved 574. Retain the cheaper reading.
                        shifted = Counter()
                        for (u,i,j,t),v in self.read('p'+tag,h).items():
                            if u>>5!=digit:
                                continue
                            due = min(max(i-2,0)+max(k-2,0)+max(t-2,0)+
                                      (0 if u&16 else max(2*(i==1),k==1))
                                      for k in (j,max(1,j-1)))
                            for g,loss in enumerate(r['lost_pairs'].split(',')):
                                for s in range(due+loss.count('1'),h):
                                    shifted[g,u%16,s,u&16] += v
                        for key in exact:
                            if key[2]<h:
                                exact[key] = min(exact[key],shifted[key])
                if char=='C':
                    for (u,i,j,t),v in original.items():
                        if u>>5==digit:
                            self.pending[u%32,i,j,t] -= v
                            check(self.pending[u%32,i,j,t]>=0,'leaf outside released domain')
                    for key,v in exact.items():
                        if key[2]==3:
                            for q in (0,1):
                                self.entries.current[tag,q,side][key] = v
                    continue
                lost = Counter()
                if char in 'JL':
                    for (u,i,j,t),v in self.read(arm,h).items():
                        if u==255:
                            continue
                        if tag=='00':
                            if u<64:
                                continue
                            u &= 63
                        if tag in ('09','11'):
                            if u>>5!=yes+1:
                                continue
                            u -= 32
                        lost[u,i,j,t] += v
                if char in 'QSUXDFGIMOPT' and side=='0':
                    order = 'SXOT' if flag else 'QUMP'
                    labels = char if char in 'DFGI' else order[:order.index(char)+1]
                    for label in labels:
                        j = 2 if label in 'UX' else 1
                        for (u,i,k,t),v in self.read(label+tag,h).items():
                            if u>>5==yes+j:
                                lost[(u&31)+32*yes,i,k,t] += v
                check(not lost-original,'1042 exclusion outside cohort')
                paid = self.entries.charge(r,lost,h)
                book = self.entries.current[tag,flag,side]
                for key in book:
                    g,u,s,t = key
                    if s<=h and u>=floor:
                        # Only the exact boundary leaves this cumulative bin.
                        border = paid[key]-paid[g,u,s-1,t]
                        check(0<=border<=exact[key],'negative obstruction')
                        book[key] = min(book[key],exact[key]-border)
        result = self.entries.sums()
        for (u,i,j,t),v in self.pending.items():
            required = max(i-2,0)+max(j-2,0)+4*max(t-2,0)
            if not u&16:
                required += max(2*(i==1),j==1,2*(t==1))
            if required<=3:
                for g in range(6):
                    result[g,u&15,3] += v
        return result


def verify(data,out,b,baseline):
    read = options(data,b)
    current,weights = started(data,b,read)
    def total():
        return sum(w*current[k] for k,w in weights.items())
    check(total()==baseline,'old upper')
    if b==91:
        audit = Leaves(data,out)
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
        h = int(action['budget'])
        _,arm,_ = name.split('-')
        ledger = quotes.pop(step,{})
        if kind in ('memory','auxiliary'):
            check(not ledger and before==int(action['after'])==int(action['before'])==
                  int(action['proposed']) and not int(action['gain']),'charged failed test')
            continue
        if b==91:
            floor = 10+h if arm[0] in 'pq' else {1:11,2:0,3:13}[h]
            sums = audit.update(arm,h,floor)
        if b==3:
            additional = triple(out,name)
        if b==97:
            hist = packed(out/f'charts/{name}.json')
        price = {}
        trial = 0
        for key,w in weights.items():
            f,g,u,s = key
            if b==91:
                selected = (u>=floor and (s==3 if arm[0]=='C' else
                            s<=h and (g>=3)==(arm[0] in 'BLSXFIOTq')))
            else:
                selected = b==97 or (u>=17 and arm==('h' if g<0 else str(g//2*2)))
            if not selected:
                trial += current[key]*w
                continue
            if b==91:
                value = sums[g,u,s]
            elif b==97:
                value = sum(v for (c,i,j,t),v in hist.items()
                            if c==u and max(0,i-2)+max(0,j-2)+max(0,t-2)<=s)
            else:
                volume,bank = read(g)
                if g not in price:
                    price[g] = prices({**bank,'123':additional})
                value = price[g](u,s,volume[u])
            r = ledger.pop(key)
            check(int(r['ways'])==w and int(r['incumbent'])==current[key] and
                  int(r['proposed'])==value,'changed cell')
            trial += value*w
            current[key] = min(value,current[key])
            check(current[key]==int(r['selected']),'lost tighter cell')
        check(not ledger and int(action['before'])==before and int(action['after'])==total() and
              int(action['proposed'])==trial and int(action['gain'])==before-total(),'parent action')
    if b==91:
        check(len(audit.seen)==30 and not +audit.pending,'uncovered 91 resolutions')
    check(not quotes,'unused receipt')
    return total()


def main(data,out):
    old = list(records(A30/'d2-upper.tsv'))
    prior = {int(r['box']):int(r['best']) for r in old[:-1]}
    fresh = list(records(out/'d2-upper.tsv'))
    check(len(old)==len(fresh)==98 and len(prior)==97,'changed partition')
    result = 0
    for r in fresh[:-1]:
        b = int(r['box'])
        base = prior.pop(b)
        value = verify(data,out,b,base) if b in (3,91,97) else base
        check(base==int(r['A30']) and value==int(r['A31'])==int(r['best'])<=base,'parent bound')
        result += value
    check(not prior and fresh[-1]['box']=='all' and result==int(fresh[-1]['best'])
          ==int(fresh[-1]['A31']) and int(fresh[-1]['A30'])==int(old[-1]['best']),'final upper')
    print('independent d2 all',result)


if __name__=='__main__':
    main(*map(Path,sys.argv[1:]))
