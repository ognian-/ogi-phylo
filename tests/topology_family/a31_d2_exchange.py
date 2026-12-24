"""Price whole disjoint leaves of the d2 91 exchange partition at slack three."""
from collections import Counter
from functools import cache

from a24_d2_verify import packed
from a28_d2 import PUB, check, records
from a29_d2 import score
from a29_d2_exchange import leaves, payment, restore
from a30_d2_exchange import Obstructions, SIDE_ZERO, certificate
from a31_d2 import EXTRA, witness

OLD = PUB/'A30-B30'


@cache
def raw(out,arm,h,free=False):
    return packed(out/f'charts/91-{arm}-{h}{"-free" if free else ""}.json')


def visible(hist,h=2,minimum=13):
    return Counter({k:v for k,v in hist.items()
                    if k[0]<255 and k[0]%16>=minimum and payment(*k[1:])<=h})


def margin(hist,free,full=False):
    totals = Counter()
    for (c,i,j,t),v in hist.items():
        totals[0,i,j,t] += v
    check(not totals-free and (not full or totals==free),'incorrect free 91 margin')


def decode(hist,spec):
    yes,no,test,pairs = spec
    by_credit = Counter()
    for (c,i,j,t),v in hist.items():
        side,marks = divmod(c//32,len(yes)+1)
        if c<255 and marks==len(yes) and side<len(pairs):
            by_credit[c%32,i,j,t] += v
    return by_credit


def costs(hist):
    result = Counter()
    for (c,i,j,t),v in hist.items():
        for h in range(payment(i,j,t),4):
            result[c,h] += v
    return result


class Exchange:
    def __init__(self,data,out,weight,log):
        self.data,self.out,self.log = data,out,log
        self.prev = data/'larch3-A30-B30.H0IyfLus/d2'
        walker = Obstructions(data,self.prev)
        for r in records(OLD/'d2-actions.tsv'):
            if r['box']=='91':
                walker.apply(r['action'].split('-')[1],int(r['budget']))
        self.current = walker.responses.current
        self.plans = walker.responses.plans
        self.plans_parent = walker.responses.p
        self.old = walker.responses.old
        self.previous = walker.responses.p.folder
        all_credits = packed(self.previous/'91-00-0.json')
        check(max(k[0] for k in all_credits)==15,'ordinary credit overflow')
        self.pending = None
        self.measured = set()
        self.released = Counter()
        self.weight = weight
        self.priorities('A30',2)

    def priorities(self,stage,h):
        mass = Counter()
        for (tag,flag),book in self.current.items():
            for (g,u,s,side,t),v in book.items():
                if s==h:
                    mass[tag] += v*self.weight.get((0,g+3*flag,u,s),0)
        for tag,v in mass.most_common():
            self.log['priority'].append((stage,h,tag,v))

    def aggregate(self):
        counts = Counter()
        for (_,flag),book in self.current.items():
            for (g,u,s,side,t),v in book.items():
                counts[g+3*flag,u,s] += v
        # The unvisited leaves still have the released slot and no
        # 424/427 lost-credit charge. Replace one whole leaf per visit.
        if self.pending:
            rest = leaves(self.pending,([],[],0,[[(0,0)]*3]),3)
            for (g,u,s,side,t),v in rest.items():
                if s==3:
                    counts[g,u,s] += v
                    counts[g+3,u,s] += v
        return counts

    def direct(self,arm,h,hist):
        # Replace the entire 163 group with the reserved 1042 mark.
        # Neither the old group payment nor its conditional debit is used.
        tag,flag = arm[1:],int(arm[0]=='q')
        minimum = 10+h
        spec = self.plans[tag][1]
        yes,no,test,pairs = spec
        def response(values,relax=0):
            result = Counter()
            for (c,i,j,t),v in values.items():
                check(c<255 and c%16>=minimum and score((i,j,t))<=h,'wrong 1042 tail')
                side,num = divmod(c//32,len(yes)+1)
                if num!=len(yes) or side>=len(pairs):
                    continue
                trigger = c//16%2
                pay = score((i,j-relax,t))
                # Only a measured score one guarantees the conditional debit.
                if not trigger:
                    pay += 2 if i==1 else int(j==1)
                for g,(x,y) in enumerate(pairs[side]):
                    for slack in range(pay+x+y,h+1-relax):
                        result[g,c%16,slack,side,trigger] += v
            return result
        result = response(hist)
        # Replacing 231 by 221 changes only the second score, increasing
        # it by at most one. A fixed chart through h covers the ambiguous
        # population through h-1 if we discount at most one on that mark.
        if flag:
            fixed = response(raw(self.out,'p'+tag,h),1)
        # A required split equal to the old class minus tip 11
        # implies that the old mark always costs at most two.
        if tag=='11':
            _,a,_ = self.plans_parent.axes[2]['mark']
            check((a^(1<<11)) in yes,'unexpected old class')
            old = self.old[tag] if flag else raw(self.data/'larch3-A29-B29.mhdFDpuN/d2','A11',1)
            def projection(values):
                costs = Counter()
                for (u,i,j,t),v in decode(values,spec).items():
                    if score((i,j))<=1:
                        costs[u,i,j] += v
                return costs
            check(not projection(hist)-projection(old),'1042 replacement exceeds shared pair')
        book = self.current[tag,flag]
        for k in book:
            if k[1]>=minimum and k[2]<=h:
                trial = result[k]
                if flag and k[2]<h:
                    trial = min(trial,fixed[k])
                    if book[k]:
                        self.log['transport'].append((tag,h,*k,book[k],result[k],fixed[k],
                                                      min(book[k],trial)))
                book[k] = min(book[k],trial)
        return self.aggregate()

    def observe(self,arm,h):
        char,tag = arm[0],arm[1:]
        hist,free = (raw(self.out,arm,h,k) for k in (False,True))
        floor = {1:11,2:0,3:13}[h]
        margin(hist,free,h==2 and char not in 'pq')
        if char in 'pq':
            floor = 10+h
            if h==2:
                for control in (False,True):
                    old = raw(self.out,arm,1,control)
                    new = free if control else hist
                    check({k:v for k,v in old.items() if control or k[0]%16>=floor}==
                          {k:v for k,v in new.items() if score(k[1:])<=1},
                          'direct 1042 overlap')
            self.log['margins'].append((f'91-{arm}-{h}',floor,len(hist),
                                        sum(hist.values()),sum(free.values())))
            return self.direct(arm,h,hist)
        check(h==2 or visible(hist,h,floor)==hist,'low or banned 91 coefficient')
        self.log['margins'].append((f'91-{arm}-{h}',floor,len(hist),
                                    sum(hist.values()),sum(free.values())))
        # Older acquisitions used the complete tag range. Every common
        # coefficient, including restored flags, must survive the projection.
        for root in (self.prev,self.data/'larch3-A29-B29.mhdFDpuN/d2'):
            old_arm = arm
            if char in 'QRS' and tag in ('09','11'):
                old_arm = 'JKL'['QRS'.index(char)]+tag
            if (root/f'charts/91-{old_arm}-1.json').exists():
                old = raw(root,old_arm,1)
                check(visible(hist,1,floor)==visible(old,1,floor),'prior 91 overlap')
                check(visible(free,1,0)==raw(root,old_arm,1,True),'prior 91 free overlap')
        if h==3 and tag=='26' and char!='C':
            check(visible(hist)==visible(raw(self.out,arm,2)),'inconsistent 91 high-credit tail')
            check({k:v for k,v in free.items() if payment(*k[1:])<=2}
                  ==raw(self.out,arm,2,True),'mismatched 91 free overlap')
        if arm=='Cxx':
            old = Counter()
            for (u,i,j,t),v in packed(self.previous/'91-ban413-2.json').items():
                if u<64:
                    old[u%32+16*(u//32),i,j,t] += v
            check(visible(old)==visible(hist),'changed released triple')
            self.pending = hist.copy()
            return self.aggregate()
        spec = self.plans[tag][1]
        if char=='C':
            check(tag not in self.measured and visible(hist)==visible(self.old[tag]),'91 leaf overlap')
            self.measured.add(tag)
            selected = decode(hist,spec)
            check(not selected-self.pending,'91 partition exceeds parent')
            self.pending.subtract(selected)
            self.pending = +self.pending
            for key,v in leaves(hist,spec,3).items():
                if key[2]==3:
                    for flag in (0,1):
                        self.current[tag,flag][key] = v
                        g,u,s,side,t = key
                        self.released[tag] += v*self.weight.get((0,g+3*flag,u,s),0)
            if len(self.measured)==len(self.plans):
                check(not self.pending,'incomplete released partition')
                for leaf,v in self.released.most_common():
                    self.log['priority'].append(('released',3,leaf,v))
            return self.aggregate()
        if char in 'KRVEHNW':
            return None
        flag = int(char in 'BLSXFIOT')
        def read(x,f=False):
            if h==1 and x in 'ABC':
                if x=='C':
                    values = packed(self.previous/'91-free-2.json') if f else self.old[tag]
                else:
                    root = (self.prev if tag in ('01','09','12') else
                            self.data/'larch3-A29-B29.mhdFDpuN/d2' if tag in
                            ('22','00','11','26','28','17') else self.out)
                    values = raw(root,x+tag,h,f)
                return visible(values,1,0 if f else 11)
            if x=='C' and h==2:
                return packed(self.previous/'91-free-2.json') if f else self.old[tag]
            return raw(self.out,x+tag,h,f)
        def reading(x,y,z):
            if not flag:
                return read(x)
            fixed = restore(read(x),read(y),read(z),h)
            margin(fixed,restore(read(x,True),read(y,True),read(z,True),h),h==2)
            return fixed
        prior = reading('A','B','C')
        check(not costs(prior)-costs(read('C')),'restored tip exceeded prior')
        if char in 'AB':
            fresh = leaves(prior,spec,h)
        elif char in EXTRA:
            name,offset,site,blocked = EXTRA[char]
            menus = ['QSR','UXV','MON','PTW']
            if name in ('DEF','GHI'):
                menus = [name[0]+name[2]+name[1]]
            else:
                menus = menus[:1+next(j for j,v in enumerate(menus) if char in v)]
            if not offset:
                self.log['matched'].append((tag,site,*map(hex,witness(self.data,site)),
                                            name,','.join(map(str,blocked)) or '-'))
            failed = Counter()
            for chars in menus:
                extra = 2 if chars=='UXV' else 1
                for (c,i,j,t),v in reading(*chars).items():
                    if c//32==len(spec[0])+extra:
                        failed[c-32*extra,i,j,t] += v
            check(not failed-prior,'inadmissible matched obstruction')
        else:
            if char=='J':
                for x,(a,b) in certificate(self.data,tag).items():
                    self.log['obstructions'].append((tag,h,hex(x),hex(a),hex(b)))
            failed = Counter()
            for (c,i,j,t),v in reading('J','L','K').items():
                if c>=255 or (tag=='00' and c<64):
                    continue
                if tag in SIDE_ZERO:
                    if c//32!=len(spec[0])+1:
                        continue
                    c -= 32
                failed[c%64 if tag=='00' else c,i,j,t] += v
            check(not failed-prior,'inadmissible 1042 obstruction')
        if char not in 'AB':
            fresh = leaves(prior-failed,spec,h)
            for (g,u,s,side,t),v in leaves(failed,spec,h).items():
                if s<h:
                    fresh[g,u,s+1,side,t] += v
        book = self.current[tag,flag]
        for key in book:
            if key[2]<=h and key[1]>=floor:
                book[key] = min(book[key],fresh[key])
        return self.aggregate()
