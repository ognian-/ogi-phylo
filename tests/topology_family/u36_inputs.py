"""Fresh U boundaries. Only use the pre-grant source and its parent."""
from copy import copy
from hashlib import sha256
from pathlib import Path
from random import Random
import sys

from campaign import table
from optimal import check
from u29_region import PUB, encode
from u30_run import rows
from u30_window import Source
from u31_windows import HEAD, real, shuffle
from u32_inputs import A30, boundary, synthetic, windows as previous
from u35_inputs import GROUPS, STATE, GRANT, A33, A34

A35 = "larch3-A35-B35.uaa3dHT0"


class Frame:
    def __init__(self,data,previous_campaigns=(A33,A34,A35)):
        self.data,self.prev = data,previous_campaigns
        self.n = 33+len(self.prev)
        self.label = f'U{self.n}'
        self.plan = Path(__file__).with_name(f'u{self.n}_protocol.txt')

    def pair(self,base,name,n,panel,used):
        w = min(base.candidates(n),key=lambda v:(v.span in used,v.lower,v.span))
        w.name,w.panel,w.fresh = name,panel,int(w.span not in used)
        used.add(w.span)
        w.compact()
        check(w.full(w.start)==w.score,'wrong natural score')
        yield w
        other = copy(w)
        other.name,other.panel = name+'-shuffled',panel+'-shuffled'
        other.start = shuffle(n,f'{self.label}/{name}/start')
        other.score = other.price(other.start)
        check(other.full(other.start)==other.score,'wrong physical shuffle')
        yield other

    def windows(self):
        past = rows(PUB/'A29-B29/u29-windows.tsv')+rows(self.data/A30/'unified/walk/inputs.tsv')
        prior = {w.name:w.span for w in real(self.data) if w.panel=='natural'}
        spans = [{z['region']:int(z['spans'],16) for z in rows(self.data/id/'unified/real/inputs.tsv')}
                 for id in self.prev]
        for w in previous(self.data):
            if w.panel!='real':
                continue
            case,start = w.name.split('-')
            used = {sum(int(m,16) for m in r['blocks'].split(',')) for r in past
                    if (r['case'],r['start'])==(case,start)}
            used.update((w.span,prior[w.name],*(s[w.name] for s in spans)))
            check(len(used)>=9,'missing span history')
            yield from self.pair(w.base,w.name,12,'real',used)

    def donors(self,receipts):
        old = self.data/self.prev[-1]/'temporal/live'
        frozen = sorted(rows(old/'t35-seconds.tsv'),key=lambda z:int(z['ordinal']))
        states = rows(old/'states.tsv')
        repairs = {z['state']:z for z in states if z['stage']=='repair'}
        grants = {(z['parent'],z['ordinal']):z for z in states if z['stage']=='grant2'}
        seen = {z['source'] for j in range(32,self.n)
                for z in rows(PUB/f'A{j}-B{j}/u{j}-conditions.tsv')}
        used = set()
        for turn in range(16):
            for gg in range(10):
                for ll in range(2):
                    g,l = str(gg),str(ll)
                    panel = 'fresh' if gg<8 else 'reserve'
                    folder = old/f'{panel}-{g}-{l}'
                    for z in frozen:
                        state = repairs[z['parent']]
                        src = z['source']
                        if (state['panel'],state['group'],state['lane'])!=(panel,g,l) or src in seen:
                            continue
                        seen.add(src)
                        grant = grants[z['parent'],z['ordinal']]
                        donor, = (r for r in rows(folder/'donors.tsv') if r['source']==src)
                        base = Source(folder/'donor'/src/'start.pb',int(state['price']))
                        check(grant['source']==src and grant['rank']==z['rank'] and
                              z['trial']==state['trial'] and z['count']==state['count'] and
                              grant['source_price']==state['price']==donor['price'] and
                              base.pin==donor['start_pb'],'donor receipt')
                        name = f'donor-{g}-{l}'+(f'-{turn}' if turn else '')
                        receipts.append((name,g,l,z['trial'],z['ordinal'],src,z['rank'],base.pin,
                                         *(state[k] for k in STATE.split())))
                        yield from self.pair(base,name,11,'donor',used)
                        if len(receipts)==12:
                            return
                        break
        check(False,'not enough new donors')

    def fresh(self):
        for n in (10,11,12):
            for width,k in ((8,2),(12,3),(16,4),(20,4)):
                for j in range(3):
                    name = f'new-{n}-{width}-{j}'
                    token = self.label+'/'+name
                    rng = Random(token)
                    a,*tips = [''.join(rng.choice('ACGT'[:k]) for _ in range(width)) for _ in range(n+1)]
                    yield synthetic(name,'random',a,tips,encode(shuffle(n,token+'/start')))

    def verify(self,folder):
        content = (folder/'registered.txt').read_bytes()
        check(self.plan.read_bytes()==content and sha256(content).hexdigest()==
              (folder/'protocol.sha256').read_text().split()[0],'protocol drift')

    def prepare(self,dest):
        dest.mkdir()
        (dest/'registered.txt').write_bytes(self.plan.read_bytes())
        lock = sha256(self.plan.read_bytes()).hexdigest()
        (dest/'protocol.sha256').write_text(lock+'  registered.txt\n')
        self.verify(dest)
        receipts = []
        for g,stream,n in zip(GROUPS,(map(boundary,self.windows()),
                    map(boundary,self.donors(receipts)),self.fresh()),(24,24,36),strict=True):
            folder = dest/g
            folder.mkdir()
            table(folder/'inputs.tsv',HEAD,stream)
            check(len(rows(folder/'inputs.tsv'))==n,'input panel')
            print(g,n,flush=True)
        table(dest/f'u{self.n}-conditions.tsv',GRANT,receipts)


if __name__=='__main__':
    Frame(Path(sys.argv[1])).prepare(Path(sys.argv[2]))
