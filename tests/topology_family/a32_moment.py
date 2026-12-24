"""Price a domain once. Charge a separate integer exponential bound at each scale."""
from time import process_time_ns

from a19_repack import check, records
from a24_volume import Factors
from a27_partition import moment
from a28_cut_round import scheme
from a28_reprice import Results
from a28_tail import Budget
from a30_read import aligned
from a31_price import Tickets, KEY
from a31_refine import TAIL

SCALES = (2,4,8,12,16,24,32)
MOMENT = KEY+' scale threshold loss upper'
STAMPS = KEY+' cpu_ns'


def bound(factors, cert, scale):
    _,h,w,loss = scheme(factors,cert,scale,Budget())
    z = moment(factors,w)
    return h,loss,min(factors.total,z>>h)


class Pay(Tickets):
    """The queue fully charges each arm for every quotation it would request."""
    def __init__(self,root,data,panel,walks,prefix,mode):
        super().__init__(root,data,panel,walks,prefix,mode)
        path,times = (root/(prefix+name+'.tsv') for name in ('moments','moment-times'))
        if mode=='ledger':
            self.moments = iter(records(path,MOMENT.split()))
            self.mtimes = iter(records(times,STAMPS.split()))
        else:
            self.moments = Results(path,MOMENT,mode=='check')
            if mode in ('fit','measure'):
                self.mtimes = Results(times,STAMPS,False)
        self.memo = {}
        self.charges = {}

    def rounded(self,key,name,need,cert):
        self.raw = cert
        return super().rounded(key,name,need,cert)

    def loss(self,key,u):
        start = process_time_ns()
        f = Factors(297,u,frozenset())
        best = f.total
        for scale in SCALES:
            if self.mode=='ledger':
                card = next(self.moments)
                aligned(card,KEY+' scale',(*key,scale))
                upper = int(card['upper'])
                check(0<=upper<=f.total and min(int(card[k]) for k in ('threshold','loss'))>=0,
                      'bad moment ticket')
            else:
                h,d,upper = bound(f,self.raw,scale)
                self.moments.add((*key,scale,h,d,upper))
            best = min(best,upper)
        elapsed = process_time_ns()-start
        if self.mode in ('fit','measure'):
            self.mtimes.add((*key,elapsed))
        if self.mode=='ledger':
            stamp = next(self.mtimes)
            aligned(stamp,KEY,key)
            elapsed = int(stamp['cpu_ns'])
            check(elapsed>0,'unpaid moments')
        return best,elapsed

    def request(self,key,label,u,v):
        if key in self.memo:
            old,answer = self.memo[key]
            check(old==(label,u,v),'changed reused price domain')
            return answer
        price = self.post(key,label,u,v)
        upper,elapsed = self.loss(key,u)
        raw = self.issue(key,label,'single',u,(price,),TAIL)
        if self.mode=='ledger':
            charge,read = self.work[-2:]
            self.charges[key] = (charge[-1],read[-1],elapsed,*read[-4:-1],
                                 int(raw is None),self.licences[-1][2][-1])
        answer = raw,upper,price[1]
        self.memo[key] = (label,u,v),answer
        return answer

    def finish(self):
        super().finish()
        if self.mode=='ledger':
            check(next(self.moments,None) is None and next(self.mtimes,None) is None,
                  'unused moment')
        else:
            self.moments.finish()
            if self.mode in ('fit','measure'):
                self.mtimes.finish()
