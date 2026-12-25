"""Price each disjoint incidence class before comparing whole credit cells."""
from collections import Counter

from a24_d2_verify import packed
from a29_d2 import check,score
from a33_d2_report import Branches as Previous
from a35_d2 import records
from a35_d2_incidence import common,labels
from a35_d2_proofs import Proofs


def payment(marks):
    return score(marks)+3*max(0,marks[3]-2)


def flag_of(arm):
    return int(arm[0] in 'ekv')


def plain(hist):
    result = Counter()
    for (c,i,j,t,r),v in hist.items():
        result[c&511,i,j,t,r] += v
    return result


class Branches(Previous):
    def __init__(self,ledger):
        super().__init__(ledger)
        self.old = ledger.data/'larch3-A34-B34.5CDG4dw9/d2'
        self.older = ledger.data/'larch3-A33-B33.E0k2xWC6/d2'
        for folder in (self.older,self.old):
            arms = {r['step']:r['action'].split('-')[1] for r in records(folder/'d2-actions.tsv')
                    if r['box']=='91'}
            for row in records(folder/'d2-branches.tsv'):
                arm = arms[row['step']]
                key = tuple(int(row[x]) for x in ('reading','primary','slack','side','trigger'))
                cells = self.walk.current[row['leaf'],flag_of(arm)]
                check(arm[1:]==row['leaf'] and cells[key]==int(row['incumbent']),
                      'lost prior branch')
                cells[key] = int(row['selected'])
        ledger.log['priority'].clear()
        self.priorities('A34')
        self.rows = {}
        self.proofs = Proofs(ledger.data)
        self.four = set()
        self.grades = {}

    def projections(self,arm,h,floor,hist,free):
        # Reconstruct the prior native tag for every earlier leaf
        # measurement from the full nine-edge mask. This includes
        # coefficients which did not satisfy every required edge.
        _,atoms,routes = common(self.ledger.data)
        colors = {mask:{x for i,x in enumerate(atoms) if mask>>i&1} for mask in routes}
        for tag,(_, (yes,no,test,pairs)) in self.walk.plans.items():
            for old,limit in ((self.old,2),(self.older,1)):
                name = f'91-{arm[0]}{tag}-{limit}'
                if not (old/f'charts/{name}.json').exists():
                    continue
                bins = packed(old/f'charts/{name}.json')
                expected,observed = Counter(),Counter()
                for k,v in bins.items():
                    if k[0]%16>=floor and payment(k[1:])<=h:
                        expected[k] = v
                for (u,i,j,t,r),v in hist.items():
                    if (u&15)<10+limit or payment((i,j,t,r))>limit:
                        continue
                    present = colors[u>>9]
                    if present.intersection(no):
                        continue
                    charge = len(present.intersection(yes))+(len(yes)+1)*(test in present)
                    c = (u&511)+32*charge
                    check(c<255,'unrepresentable earlier tag')
                    observed[c,i,j,t,r] += v
                check(observed==expected,'incidence projection disagrees with '+name)
                prior = packed(old/f'charts/{name}-free.json')
                check({k:v for k,v in free.items() if payment(k[1:])<=limit}==
                      {k:v for k,v in prior.items() if payment(k[1:])<=h},'joint free overlap')
                self.ledger.log['projection'].append((arm,h,name,len(expected),sum(expected.values())))

    def prepare(self,step,arm,h,floor,hist,free):
        data = self.ledger.data
        tag = arm[1:]
        # Different grades have different minimum credits.
        # Compare the rectangle common to both observations.
        for old,lower in self.grades.get(arm,[]):
            path = self.ledger.out/'charts'/f'91-{arm}-{old}'
            def common_grade(rows,threshold):
                return {k:v for k,v in rows.items() if k[0]%16>=threshold and
                        payment(k[1:])<=min(old,h)}
            prior = packed(path.with_suffix('.json'))
            control = packed(path.with_name(path.name+'-free.json'))
            expected = common_grade(prior,max(lower,floor))
            check(common_grade(hist,max(lower,floor))==expected and
                  common_grade(free,0)==common_grade(control,0),'overlapping grade changed')
            self.ledger.log['projection'].append((arm,h,path.name,len(expected),sum(expected.values())))
        self.grades.setdefault(arm,[]).append((h,floor))
        readings = labels(data,arm)
        for i,x in enumerate(readings):
            self.ledger.log['labels'].append((step,arm,i,hex(x)))
        if tag=='all':
            parent = self.ledger.out/f'charts/91-{arm[0]}xx-{h}'
            check(plain(hist)==packed(parent.with_suffix('.json')) and
                  free==packed(parent.with_name(parent.name+'-free.json')),'incomplete partition')
            self.projections(arm,h,floor,hist,free)
        elif tag!='xx':
            folder = self.old if arm[0] in 'uv' else self.older
            parent = folder/f'charts/91-{arm}-{h}'
            if parent.with_suffix('.json').exists():
                check(plain(hist)==packed(parent.with_suffix('.json')) and
                      free==packed(parent.with_name(parent.name+'-free.json')),'flag changed old chart')
        active = 0 if arm[0] in 'uv' else h
        pairs = self.proofs.pairs_for(arm) if arm[0] in 'uv' else ()
        rows = self.rows[step] = []
        for (u,i,j,t,r),v in hist.items():
            c,mask = u&511,u>>9
            marks = i,j,t,r
            pay = payment(marks)
            check(v>0 and min(marks)>=1 and floor<=c%16 and c<255 and pay<=h and
                  mask>>len(readings)==0,'unexpected exchange bin')
            trigger = c//16%2
            if tag=='xx':
                rows.append(('xx',0,trigger,c%16,pay,i,j,r,0,(),v))
                continue
            if tag=='all':
                leaf,side = common(data)[2][mask]
                check(c<32,'incidence chart still has a decision label')
            else:
                leaf = tag
                need,no,test,losses = self.walk.plans[tag][1]
                side,k = divmod(c//32,len(need)+1)
                if k!=len(need) or side>=len(losses):
                    continue
            if arm[0] in 'uv' and (side or not trigger):
                continue
            if pay>active:
                continue
            proof = self.proofs.request(arm,leaf,side,trigger,mask,marks)
            matches = tuple(z for x,a,b,z in pairs if x&mask==x)
            rows.append((leaf,side,trigger,c%16,pay,i,j,r,proof,matches,v))

    def apply(self,step,arm,h,floor):
        flag = flag_of(arm)
        tag = arm[1:]
        active = 0 if arm[0] in 'uv' else h
        basic,paired,certified = Counter(),Counter(),Counter()
        for leaf,side,trigger,u,price,i,j,r,z,matches,v in self.rows[step]:
            losses = [(0,0)]*3 if leaf=='xx' else self.walk.plans[leaf][1][3][side]
            old = 0 if trigger else 2 if 1 in (i,r) else int(j==1)
            blocked = any(self.proofs.charges[q] for q in matches)
            debit = max(old,self.proofs.charges.get(z,0))
            for g,(x,y) in enumerate(losses):
                for s in range(price+x+y+old,active+1):
                    k = leaf,g,u,s,side,trigger
                    basic[k] += v
                    if not blocked:
                        paired[k] += v
                        if s>=price+x+y+debit:
                            certified[k] += v
        if tag=='xx':
            total = Counter()
            for (_,g,u,s,_,_),v in basic.items():
                total[g+3*flag,u,s] += v
            return total,Counter(),Counter()
        # Each slack-four branch is introduced once, by a complete
        # partition. A prior whole-cell cap remains in the outer ledger.
        new = active==4 and flag not in self.four
        if new:
            check(tag=='all','partial introduction of slack four')
            self.four.add(flag)
        ordinary,after_pairs = Counter(),Counter()
        for (leaf,reading),book in sorted(self.walk.current.items()):
            if reading!=flag or tag not in ('all',leaf):
                continue
            if new:
                sides = range(len(self.walk.plans[leaf][1][3]))
                for f,g,u,s in self.ledger.current[91]:
                    if (g>=3)==flag and s==4:
                        check(u>=floor,'slack four below credit threshold')
                        for side in sides:
                            for t in (0,1):
                                book[g%3,u,4,side,t] = basic[leaf,g%3,u,4,side,t]
            for k,inc in sorted(book.items()):
                g,u,s,side,t = k
                if s>active or u<floor or arm[0] in 'uv' and (side or not t):
                    continue
                a,b,c = (rows[(leaf,*k)] for rows in (basic,paired,certified))
                selected = book[k] = min(inc,c)
                ordinary[g+3*flag,u,s] += min(inc,a)-selected
                after_pairs[g+3*flag,u,s] += min(inc,b)-selected
                prior = '-' if new and s==4 else inc
                self.ledger.log['branches'].append((step,leaf,*k,prior,a,b,c,selected))
        return self.walk.aggregate(),ordinary,after_pairs
