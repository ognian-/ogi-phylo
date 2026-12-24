"""Charge one more site in box 91 only on witnesses with a certified obstruction."""
from collections import Counter
from functools import cache

from a20_d2_once import setup
from a21_joint_run import marked_tips
from a24_d2 import text
from a24_d2_verify import packed
from a28_d2 import PUB, check, records, routed
from a29_d2_exchange import Responses, leaves, request as old_request, restore, source


# Resolve only side zero on these paths. Its prior boundary may have
# been measured either in A29 or earlier in this walk.
SIDE_ZERO = {'09','11'}


def outside(n,x,a,b):
    """If the displayed edge x is mixed on both sides, cost two forces
    a pure exterior split. Return the two possible non-pendant splits.
    """
    full = (1<<(n+1))-1
    check(a|b==full and not a&b and not x>>n,'incomplete binary site')
    check(a&x and b&x,'unmixed trigger')
    result = []
    for side in (a,b):
        y = side & ~x
        if y>>n:
            y ^= full
        check(1<y.bit_count()<n,'missing exterior clade')
        result.append(y)
    return tuple(result)


@cache
def certificate(data,tag):
    p,plans = source(data)
    raw,(yes,no,test,pairs) = plans[tag]
    axis = p.axes[1]
    check('23' in p.jobs and axis['remove']==[1042] and 1042 not in p.used and
          all(1042 not in pair for pair in p.swaps),'unreserved mark')
    marked_tips(p.row,[axis])
    _,a,b = axis['mark']
    if tag=='00' or tag in SIDE_ZERO:
        if tag=='00':
            check(not yes and len(pairs)==2,'insufficient flag space')
        sites = {265,496} if tag=='00' else {496}
        cuts = [x for s,m,c in p.baseline['probes'] if s in sites for x in c]
        check(len(cuts)==len(sites),'changed mixed triggers')
        triggers = []
        for x in cuts:
            check(sum(y for y in p.children if x&y)==x,'partial mixed trigger')
            triggers.append(sum(1<<j for j,y in enumerate(p.children) if x&y))
    else:
        check(0x5000 in yes,'different required cut')
        triggers = [0x5000]
    return {x:outside(p.n,x,a,b) for x in sorted(triggers)}


def request(data,arm,h):
    if arm[0] in 'AB':
        return old_request(data,arm,h)
    p,plans = source(data)
    tag = arm[1:]
    check(arm[0] in 'JKL' and h==1,'unknown obstruction query')
    if arm[0]=='K':
        raw = plans[tag][0]
    else:
        raw = old_request(data,('A' if arm[0]=='J' else 'B')+tag,h)[0]
    fields = list(map(int,raw.split()))
    check(fields[4:7]==[1,1,4] and fields[8]==255,'changed trigger radix')
    labels = fields[10:p.n+11]
    events = {}
    for j in range(p.n+11,len(fields),4):
        hi,lo,c,v = fields[j:j+4]
        events[hi<<64|lo] = c,v
    check(len(events)==fields[3],'duplicate original event')
    options = certificate(data,tag)
    junction = setup(p.baseline)[p.parent]
    for x,choices in options.items():
        # The old alphabet in 00 has 16 credits, the trigger and one
        # binary leaf flag. Two further 64s fit below the 255 sentinel.
        if tag=='00':
            z = routed(x,junction)
            c,v = events[z]
            check(v<16,'occupied trigger')
            events[z] = c,v+64
        elif tag in SIDE_ZERO:
            yes,no,test,pairs = plans[tag][1]
            check(x not in yes+no+[test] and len(yes)<=3,'occupied trigger')
            z = routed(x,junction)
            c,v = events[z]
            check(v<16,'occupied trigger')
            events[z] = c,v+32
            if test:
                z = routed(test,junction)
                events[z] = events[z][0],255
        for y in choices:
            z = routed(y,junction)
            events[z] = events.get(z,(0,0))[0],255
    additions = [(x,*events[x]) for x in sorted(events,key=lambda x:(x.bit_count(),x))]
    return (text(labels,additions,(1,1,4),h,255,mib=2750),
            text(labels,[],(1,1,4),h,192),(),[11])


class Obstructions:
    def __init__(self,data,out):
        self.data,self.out = data,out
        self.base = data/'larch3-A29-B29.mhdFDpuN/d2'
        self.responses = Responses(data)
        for r in records(PUB/'A29-B29/d2-plan.tsv'):
            if r['query'].startswith('91-'):
                _,arm,h = r['query'].split('-')
                self.responses.update(self.base,arm,int(h))

    def apply(self,arm,h):
        if arm[0] in 'AB':
            return self.responses.update(self.out,arm,h)
        tag = arm[1:]
        spec = self.responses.plans[tag][1]
        def read(root,char,suffix=''):
            return packed(root/f'charts/91-{char}{tag}-{h}{suffix}.json')
        def check_free(hist,free):
            actual = Counter()
            for (_,i,j,t),v in hist.items():
                actual[0,i,j,t] += v
            check(actual==free,'91 free margin')
        check_free(read(self.out,arm[0]),read(self.out,arm[0],'-free'))
        if arm[0]=='K':
            return None
        ambiguous = int(arm[0]=='L')
        previous = self.out if tag=='09' else self.base
        prior = read(previous,'A')
        hist = read(self.out,'J')
        if ambiguous:
            prior = restore(prior,read(previous,'B'),self.responses.old[tag],h)
            hist = restore(hist,read(self.out,'L'),read(self.out,'K'),h)
            check_free(hist,restore(*(read(self.out,x,'-free') for x in 'JLK'),h))
        failed = Counter()
        for (c,i,j,t),v in hist.items():
            if c==255 or (tag=='00' and c<64):
                continue
            if tag in SIDE_ZERO:
                if c//32!=len(spec[0])+1:
                    continue
                c -= 32
            failed[c%64 if tag=='00' else c,i,j,t] += v
        check(not failed-prior,'obstruction outside old histogram')
        # Award a single extra payment, regardless of how many tests fired.
        fresh = leaves(prior-failed,spec,h)
        for (g,u,s,side,trigger),v in leaves(failed,spec,h).items():
            if s<h:
                fresh[g,u,s+1,side,trigger] += v
        old = self.responses.current[tag,ambiguous]
        for key in old:
            if key[2]<=h:
                old[key] = min(old[key],fresh[key])
        aggregate = Counter()
        for (_,flag),book in self.responses.current.items():
            for (g,u,s,side,trigger),v in book.items():
                aggregate[g+3*flag,u,s] += v
        return aggregate
