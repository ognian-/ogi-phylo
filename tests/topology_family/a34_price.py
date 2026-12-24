"""Price every active group after short integer passes, applying moments immediately."""
from time import process_time_ns, monotonic_ns
from types import SimpleNamespace

from a19_repack import check, records, masks
from a19_repack_rows import terms, parse_terms
from a27_events import coupling
from a27_soft import strengthen
from a28_cut_display import Proposer
from a28_reprice import Results
from a28_tight import verify_rows
from a30_data import ADDR
from a30_read import aligned
from a31_groups import minimum
from a33_price import Measure, CAP, GROUP, COUNTS, TIME, SCALE, evaluate
from a34_display import translate
from a34_projection import licensed
from a34_frontier import RANKS, GROW


class Quotes:
    """Acquire a new price or replay it from an independently constructed LP."""
    def __init__(self,writer):
        self.writer = writer

    def post(self,address,need,ban,rows):
        writer = self.writer
        s = writer.s
        n = address[0]
        parent = writer.panel.keys[n]
        outer = s.panel[parent]
        check(outer[0][0]<=need and outer[0][1]<=ban and not need&ban,'foreign subdomain')
        start,wall = process_time_ns(),monotonic_ns()
        s.panel[parent] = ((need,ban,*outer[0][2:]),*outer[1:])
        try:
            s.setup(n)
            check(s.k==parent,'wrong parent')
            q,_ = (verify_rows if writer.replay else coupling)(s)
            strengthen(q,writer.model,s.b,need)
            index = {i:j for j,i in enumerate(s.b.copies)}
            first = len(q.rows)
            for cut in rows:
                q.rows.append(translate(q,index,need,cut))
            if writer.replay:
                saved = next(writer.prior)
                pivots,weights = int(saved['pivots']),parse_terms(saved['weights'])
            else:
                obj = q.objective+[0]*(len(q.bounds)-len(q.objective))
                solver = Proposer(q,obj)
                _,pivots,weights = solver.solve(q.bounds)
            cert = q.prove(weights)
            extra = sum(k>=first for k in weights)
            writer.fees.add((*address,'local',len(q.bits),0,len(rows),len(q.rows),pivots,
                             len(weights),extra,cert[0],terms(cert[1]),terms(weights)))
            if not writer.replay:
                writer.times.add((*address,process_time_ns()-start,monotonic_ns()-wall))
            return cert
        finally:
            s.panel[parent] = outer

    def finish(self):
        self.writer.finish()


def transferable(root,colour=True):
    # Rows using the distinct charged tuple count hold independently of
    # all signs. Other rows, especially display floors, stay local.
    rows = [(tuple(parse_terms(r['row']).items()),int(r['bound'])) for name in RANKS
            for r in records(root/name/'grown.tsv',GROW.split())]
    if colour:
        rows.extend(licensed(root))
    return rows


def book(root,data,p,states,prefix,mode):
    extra = transferable(root,prefix=='live-')
    walks = {n:SimpleNamespace(bank=list(dict.fromkeys([*states[n].bank,*extra]))) for n in p.ranks}
    tickets = Measure(root,data,p,walks,prefix,mode)
    if mode!='ledger':
        tickets.fits = Quotes(tickets.fits)
    return tickets


def common(root,data,mode,p,states):
    tickets = book(root,data,p,states,'common-',mode)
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
        first = p.initial[a] if states[a[0]].pending else 0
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
