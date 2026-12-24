"""Price every active group before integer search, applying moments immediately."""
from argparse import ArgumentParser
from pathlib import Path
from types import SimpleNamespace
from time import process_time_ns

from a19_repack import check, records, masks
from a24_volume import Factors
from a28_reprice import Results
from a28_cut_round import scheme
from a28_tail import Budget
from a30_data import ADDR
from a30_read import aligned
from a31_groups import minimum
from a32_moment import Pay
from a33_groups import panel, initial_bank
from a33_signed import signed, Stop

GROUP = ADDR+' terms visits regions mass incoming required forbidden'
CAP = ADDR+' incoming tail relaxed signed best'
COUNTS = ADDR+' scale threshold loss status products slots weighted upper'
TIME = ADDR+' cpu_ns'
SCALE = 8


class Measure(Pay):
    def rounded(self,key,name,need,cert):
        self.actual = cert
        return super().rounded(key,name,need,cert)


def evaluate(g,cert,upper):
    f = Factors(297,g.need,frozenset())
    _,h,w,d = scheme(f,cert,SCALE,Budget())
    try:
        mass,(p1,s1) = signed(297,g.poly,g.need,g.ban,w)
        other,(p2,s2) = signed(297,g.poly,g.need,g.ban,w,True)
        check(mass==other>=g.mass,'disputed signed moment')
        return SCALE,h,d,'ok',p1+p2,s1+s2,mass,min(upper,mass>>h)
    except Stop:
        return SCALE,h,d,'refused','-','-','-',upper


def run(root,data,mode):
    p = panel(data)
    walks = {n:SimpleNamespace(bank=initial_bank(data,n)) for n in p.ranks}
    tickets = Measure(root,data,p,walks,'common-',mode)
    checking = mode in ('check','ledger')
    sheet = Results(root/'groups.tsv',GROUP,checking)
    cap = Results(root/'d10-common.tsv',CAP,checking)
    path,stamp = root/'signed.tsv',root/'signed-times.tsv'
    if mode=='ledger':
        old = iter(records(path,COUNTS.split()))
        times = iter(records(stamp,TIME.split()))
    else:
        measures = Results(path,COUNTS,checking)
        if not checking:
            times = Results(stamp,TIME,False)
    settled = {}
    for g in p.groups:
        a = g.address
        first = p.initial[a]
        sheet.add((*a,len(g.poly),g.visits,g.pieces,g.mass,first,masks(g.need),masks(g.ban)))
        if not first:
            settled[a] = 0
            cap.add((*a,0,'-','-','-',0))
            continue
        key = *a,0,'r'
        tail,loose,fees = tickets.request(key,'root',g.need,g.ban)
        one = minimum(first,tail)
        raw = min(one,loose)
        if mode=='ledger':
            r = next(old)
            t = next(times)
            aligned(r,ADDR+' scale',(*a,SCALE))
            aligned(t,ADDR,a)
            check(int(t['cpu_ns'])>0 and min(int(r[k]) for k in ('threshold','loss'))>=0,
                  'bad signed charge')
            if r['status']=='ok':
                check(int(r['weighted'])>=g.mass and min(int(r[k]) for k in ('products','slots'))>=0,
                      'bad weighted sum')
                value = min(raw,int(r['weighted'])>>int(r['threshold']))
            else:
                check(r['status']=='refused' and all(r[k]=='-' for k in ('products','slots','weighted')),
                      'invalid refusal')
                value = raw
            check(int(r['upper'])==value,'bad signed reading')
        else:
            start = process_time_ns()
            values = evaluate(g,tickets.actual,raw)
            measures.add((*a,*values))
            if not checking:
                times.add((*a,process_time_ns()-start))
            value = values[-1]
        settled[a] = value
        cap.add((*a,first,one,raw,value,value))
    if mode=='ledger':
        check(next(old,None) is None and next(times,None) is None,'unread signed costs')
    else:
        measures.finish()
        if not checking:
            times.finish()
    tickets.finish()
    sheet.finish()
    cap.finish()
    return settled,tickets


if __name__=='__main__':
    cli = ArgumentParser(description=__doc__)
    cli.add_argument('out',type=Path)
    cli.add_argument('data',type=Path)
    cli.add_argument('mode',choices=('fit','check','measure','ledger'))
    a = cli.parse_args()
    amounts,_ = run(a.out,a.data,a.mode)
    p = panel(a.data)
    from a29_report import fmt
    for n in p.ranks:
        print(n,fmt(p.limits[n]),fmt(sum(v for k,v in amounts.items() if k[0]==n)))
