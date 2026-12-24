"""License three complementary display prices inside each selected signed group."""
from argparse import ArgumentParser
from pathlib import Path
from tempfile import TemporaryDirectory
from time import process_time_ns, monotonic_ns

from a19_repack import check, records, masks
from a19_repack_rows import terms, parse_terms
from a27_entropy import Price
from a27_events import coupling
from a27_modes_base import current
from a27_soft import Layers, strengthen
from a28_reprice import Results
from a28_tight import install, verify_rows
from a29_price import strengthen_pairs, audit_rows
from a30_data import Panel, ADDR

BANKS = ('base','outside','tilt')
FEE = 'bank displays pairs gains rows pivots used active floor fee weights'
GROUP = ADDR+' members decisions leaves mass required forbidden'
STAMP = 'cpu_ns wall_ns'


class Fits:
    def __init__(self,panel,data,out,name,address,replay):
        self.panel = panel
        self.replay = replay
        with TemporaryDirectory() as tmp:
            self.s = current(Path(tmp),data)
        install(self.s.b)
        self.model = Layers(297,{i:self.s.b.proof.cols[i-1] for i in self.s.b.copies})
        path = out/(name+'prices.tsv')
        columns = address+' '+FEE
        self.prior = iter(records(path,columns.split())) if replay else None
        self.fees = Results(path,columns,replay)
        if not replay:
            self.times = Results(out/(name+'fit-times.tsv'),address+' '+STAMP,False)

    def issue(self,address,need,ban,*,light=False):
        s,panel = self.s,self.panel
        n = address[0]
        parent = panel.keys[n]
        outer = s.panel[parent]
        check(outer[0][0]<=need and outer[0][1]<=ban and not need&ban,'foreign subdomain')
        start,wall = process_time_ns(),monotonic_ns()
        marks = set(Price(s.b,panel.parents[n]).bits)
        s.panel[parent] = ((need,ban,*outer[0][2:]),*outer[1:])
        s.setup(n)
        check(s.k==parent,'wrong address')
        q,_ = (verify_rows if self.replay else coupling)(s)
        check(q.bits.keys()<=marks,'new physical display')
        strengthen(q,self.model,s.b,need)
        tested,extra = (0,{}) if light else strengthen_pairs(q,s.b,need,self.model)
        default = q.objective.copy()
        licensed = []
        for bank in (BANKS[:1] if light else BANKS):
            if self.replay:
                row = next(self.prior)
                weights,pivots = parse_terms(row['weights']),int(row['pivots'])
            else:
                for ordinal,x in enumerate(sorted(q.bits)):
                    # The outside bid encourages marks missed by the first
                    # proposal. Tilt breaks ties even on identical supports.
                    # Neither objective enters the proof.
                    j = q.bits[x]
                    coefficient = 1
                    if bank=='outside' and x not in licensed[0][1]:
                        coefficient = 3
                    if bank=='tilt':
                        coefficient = (1,4,8,2,1,3,7)[(ordinal+n)%7]
                    q.objective[j] = default[j]*coefficient
                weights,pivots = q.propose()
            cert = q.prove(weights)
            paid = audit_rows(q,s.b,need,extra,weights)
            self.fees.add((*address,bank,len(q.bits),tested,len(extra),len(q.rows),pivots,
                           len(weights),paid,cert[0],terms(cert[1]),terms(weights)))
            licensed.append(cert)
        s.panel[parent] = outer
        elapsed = process_time_ns()-start,monotonic_ns()-wall
        if not self.replay:
            self.times.add((*address,*elapsed))
        print(*address,'licensed',*(len(v) for t,v in licensed),'cpu',round(elapsed[0]/1e9,2),flush=True)

        return tuple(licensed)

    def finish(self):
        if self.replay:
            check(next(self.prior,None) is None,'unapplied price')
        else:
            self.times.finish()
        self.fees.finish()


def run(root,data,replay):
    panel = Panel(data)
    fits = Fits(panel,data,root,'',ADDR,replay)
    sheet = Results(root/'groups.tsv',GROUP,replay)
    for g in panel.groups:
        sheet.add((*g.address,','.join(map(str,g.members)),g.visits,g.pieces,
                   g.mass,masks(g.need),masks(g.ban)))
        fits.issue(g.address,g.need,g.ban)
    sheet.finish()
    fits.finish()


if __name__=='__main__':
    cli = ArgumentParser(description=__doc__)
    cli.add_argument('out',type=Path)
    cli.add_argument('data',type=Path)
    cli.add_argument('--check',action='store_true')
    a = cli.parse_args()
    run(a.out,a.data,a.check)
