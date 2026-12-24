"""Charge conditioned ancestor prices, joint predicates and signed permutations."""
from time import process_time_ns
from collections import Counter

from a19_repack import check, records
from a27_partition import moment
from a28_cut_round import scheme
from a28_reprice import Results
from a28_tail import Budget, Overflow
from a30_data import ADDR
from a30_read import aligned
from a32_boxes import combine, restrict
from a33_signed import signed, Stop

KEY = ADDR+' route'
COUNT = KEY+' kind scale status threshold loss products slots weighted upper'
TIME = KEY+' kind scale cpu_ns'
LABELS = ('old','joint','signed','signed_joint')


def evaluate(group,u,v,f,price,scale,precise):
    try:
        _,h,w,d = scheme(f,price,scale,Budget())
    except Overflow:
        return 'round','-','-','-','-','-',f.total
    if precise:
        try:
            a,(c,i) = signed(297,group.poly,u,v,w)
            b,(j,k) = signed(297,group.poly,u,v,w,True)
            check(a==b>=0,'disputed signed weight')
        except Stop:
            return 'limited',h,d,'-','-','-',f.total
        products,slots = c+j,i+k
    else:
        a = moment(f,w)
        products = slots = 0
    return 'ok',h,d,products,slots,format(a,'x'),min(f.total,a>>h)


class Readings:
    def __init__(self,root,mode):
        self.mode = mode
        path,stamp = root/'weighted.tsv',root/'weighted-times.tsv'
        self.stats = {k:Counter() for k in LABELS}
        if mode=='ledger':
            self.prior = iter(records(path,COUNT.split()))
        else:
            self.card = Results(path,COUNT,mode=='check')
        if mode in ('fit','measure'):
            self.stamp = Results(stamp,TIME,False)
        else:
            self.old = iter(records(stamp,TIME.split()))

    def query(self,group,path,u,v,f,cert,previous):
        old = restrict(previous,u,v)
        joint = combine(old,cert)
        answers = []
        for label,price,scales in (('old',old,(4,8,16,24)),('joint',joint,(4,8,16,24)),
                                   ('signed',cert,(8,24)),('signed_joint',joint,(8,))):
            upper = f.total
            for scale in scales:
                tag = *group.address,path,label,scale
                if self.mode=='ledger':
                    r = next(self.prior)
                    aligned(r,KEY+' kind scale',tag)
                    status = r['status']
                    if status=='ok':
                        h,d,m = int(r['threshold']),int(r['loss']),int(r['weighted'],16)
                        check(min(h,d,m)>=0 and min(int(r[k]) for k in ('products','slots'))>=0,
                              'invalid signed reading')
                        value = min(f.total,m>>h)
                        self.stats[label].update(products=int(r['products']),slots=int(r['slots']))
                    else:
                        check(status in ('limited','round') and
                              all(r[k]=='-' for k in ('products','slots','weighted')),
                              'invalid signed refusal')
                        value = f.total
                    check(value==int(r['upper']),'wrong weighted threshold')
                    self.stats[label].update(calls=1,refused=int(status!='ok'))
                else:
                    start = process_time_ns()
                    trial = evaluate(group,u,v,f,price,scale,label.startswith('signed'))
                    elapsed = process_time_ns()-start
                    self.card.add((*tag,*trial))
                    value = trial[-1]
                if self.mode in ('fit','measure'):
                    self.stamp.add((*tag,elapsed))
                else:
                    t = next(self.old)
                    aligned(t,KEY+' kind scale',tag)
                    check(int(t['cpu_ns'])>0,'unpaid weighted test')
                    self.stats[label]['cpu_ns'] += int(t['cpu_ns'])
                upper = min(upper,value)
            answers.append(upper)
        return answers

    def finish(self):
        if self.mode=='ledger':
            check(next(self.prior,None) is None,'unread weights')
        else:
            self.card.finish()
        if self.mode in ('fit','measure'):
            self.stamp.finish()
        else:
            check(next(self.old,None) is None,'unread weighted timings')
