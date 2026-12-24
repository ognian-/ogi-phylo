"""Small independent named-tree controls for all four A33 instruments."""
from collections import Counter
from functools import cache
from itertools import product
from math import comb, prod
from pathlib import Path
import json
import subprocess
import sys

from a19_d2_small import all_trees, literal
from a24_d2 import PALETTE, text
from a29_d2 import check, score

PAIR = dict(enumerate(PALETTE)) | {10:(2,3,1),15:(1,2,1),22:(1,1,1)}
FOUR = [(1,)*k+(2,)*(4-k) for k in range(5)]


def marks(labels,colors):
    return [tuple(sum(1<<j for j,k in enumerate(labels) if colors[k][a]==v)
                  for v in (1,2)) for a in range(len(colors[0]))]


def eight(labels,colors,events):
    axes = marks(labels,colors)
    hist = Counter()
    for inner in all_trees(127,set()):
        cuts = set()
        q = tuple(literal((inner,7),a,b,cuts)[0] for a,b in axes)
        cost = sum(k for x,m,k in events if x in cuts)
        cost += int(any(m and x in cuts for x,m,k in events))
        hist[cost,*q] += 1
    check(sum(hist.values())==10395,'incomplete panel')
    return hist


def identity():
    # A29's shift only holds in the original closed ten-profile palette.
    def failures(left,anchor):
        tests = [marks([0,1,2,3,j,3,left,anchor],PAIR) for j in (10,3,9,8)]
        errors = 0
        for inner in all_trees(127,set()):
            def price(k):
                i,j,t = [literal((inner,7),a,b,set())[0] for a,b in tests[k]]
                return i+(k>=2),j,t+(k>=2)
            errors += Counter([price(0),price(3)])!=Counter([price(1),price(2)])
        return errors
    before,after = failures(1,0),failures(15,22)
    check(before==0 and after>0,'unexercised signed identity')
    print('A29 shift failures in 10395 trees',before,after)


def forced():
    # A mixed edge at 012. Color one occupies 0,3,4. The
    # exterior clade for color two is 5,6,7, hence its stored
    # complement is 0,1,2,3,4. The interior needs 1,2 too.
    counts = Counter()
    for inner in all_trees(127,set()):
        cuts = set()
        q,_,_ = literal((inner,7),25,230,cuts)
        if 7 not in cuts:
            continue
        possible = 24 in cuts or (31 in cuts and 6 in cuts)
        check((q==2)==possible,'wrong exterior certificate')
        counts['mixed'] += 1
        counts['two'] += possible
        counts['false'] += not possible and 31 in cuts
    check(counts['mixed']==315 and counts['two'] and counts['false'],'weak mixed panel')
    print('mixed edge',counts['mixed'],'cost two',counts['two'],
          'unmatched exterior',counts['false'])


def named(labels,colors):
    # Anchor the last tip. At every internal split distinguish one
    # name on the left. Choose the other named tips independently in
    # each color class. No radical series or initial chart is used.
    n = len(labels)
    arity = len(colors[0])
    @cache
    def rooted(counts):
        distinguished = next(j for j,k in enumerate(counts) if k)
        if sum(counts)==1:
            return Counter({(colors[distinguished],(0,)*arity):1})
        values = Counter()
        for left in product(*(range(int(j==distinguished),v+1) for j,v in enumerate(counts))):
            if left==counts:
                continue
            right = tuple(n-k for n,k in zip(counts,left))
            ways = prod(comb(n-int(j==distinguished),k) for j,(n,k) in
                        enumerate(zip(counts,right)))
            for (a,x),u in rooted(left).items():
                for (b,y),v in rooted(right).items():
                    mask = tuple(r&s or r|s for r,s in zip(a,b))
                    costs = tuple(t+w+(not r&s) for r,s,t,w in zip(a,b,x,y))
                    values[mask,costs] += u*v*ways
        return values
    counts = tuple(labels[:-1].count(k) for k in range(max(labels)+1))
    result = Counter()
    for (a,x),v in rooted(counts).items():
        costs = tuple(t+(not r&s) for r,s,t in zip(a,colors[labels[-1]],x))
        result[0,*costs] += v
    rooted.cache_clear()
    check(sum(result.values())==prod(range(1,2*n-4,2)),'incomplete named recurrence')
    return result


class Controls:
    def __init__(self,out,tools):
        self.path = out/'literal.json'
        self.tools = tools
        self.memo = {} if tools else json.loads(self.path.read_text())
        self.seen = set()

    def compare(self,mode,raw,expected):
        key = mode+' '+raw
        check(key not in self.seen,'repeated control')
        self.seen.add(key)
        if self.tools:
            run = subprocess.run([self.tools/mode,'--directional'],input=raw,
                                 text=True,capture_output=True)
            if expected is None:
                self.memo[key] = [run.returncode,run.stderr.splitlines()[-1]]
            else:
                check(run.returncode==0,'native control failed '+run.stderr)
                work = int(run.stderr.split()[0].split('=')[1])
                values = [list(map(int,row.split())) for row in run.stdout.splitlines()[1:]]
                self.memo[key] = [work,sorted(values)]
        work,rows = self.memo[key]
        if expected is None:
            check(work!=0 and 'mixed event interior' in rows,'joined internal tokens')
            return 0
        check(rows==[[*k,v] for k,v in sorted(expected.items())],
              f'wrong {mode} native coefficients')
        return work

    def panel(self,mode,labels,events,hist,grades):
        work = 0
        for h,floor,mask in grades:
            if mode in ('exchange','joint'):
                raw = f'{floor} '+text(labels,events,(1,1,1),h,255,mib=512)
            elif mode=='tail':
                code = 128+32*mask+floor-mask
                raw = f'{code} '+text(labels,events,(1,1,1),h,32,mib=512)
            else:
                raw = text(labels,events,(floor,mask,1),h,32,mib=512)
            def visible(k):
                if score(k[1:])+(3*max(0,k[4]-2) if mode=='joint' else 0)>h:
                    return False
                if mode in ('exchange','joint'):
                    return k[0]<255 and k[0]%16>=floor
                refunded = k[1:1+mask].count(1) if mode=='tail' else sum(
                    x==1 and (mask>>j)&1 for j,x in enumerate(k[1:]))
                return k[0]<32 and k[0]+refunded>=floor
            expected = {k:v for k,v in hist.items() if visible(k)}
            work += self.compare(mode,raw,expected)
        print(mode,len(labels),'tips',sum(hist.values()),'native work',work,flush=True)

    def run(self):
        identity()
        forced()
        events = [(3,1,0),(6,0,32),(24,0,2),(96,0,16),(7,1,0),(15,0,255)]
        for label in (10,3,9):
            labels = [0,1,2,3,label,3,15,22]
            hist = eight(labels,PAIR,events)
            check(any(k[0]>=255 for k in hist) and any(k[0]&16 for k in hist),'inactive grant')
            self.panel('exchange',labels,events,hist,[(h,0,0) for h in range(3)]+[(1,2,0)])
        colors = {k:v+(v[2],) for k,v in PAIR.items()}
        colors.update({15:(1,2,1,2),33:(1,1,1,2)})
        for label in (10,3):
            labels = [0,1,2,3,label,3,15,33]
            hist = eight(labels,colors,events)
            check(any(k[3]!=k[4] and max(k[1:])<=2 for k in hist),'unexercised fourth mark')
            self.panel('joint',labels,events,hist,[(0,0,0),(1,0,0),(1,2,0),(2,0,0),(2,2,0)])
        labels = [0,1,2,3,10,3,15,33]
        nested = [(3,1,0),(12,0,1),(96,0,32),(99,0,16),(111,0,2)]
        hist = eight(labels,colors,nested)
        self.panel('joint',labels,nested,hist,[(2,0,0),(2,2,0)])
        raw = '0 '+text([0,1,2,3,10,3,15,22],[(80,0,1)],(1,1,1),1,255,mib=512)
        self.compare('exchange',raw,None)
        for labels in ([0,3,0,3,0,3,9,3],[1,2,3,0,0,8,2,0]):
            events = [(3,1,0),(6,0,32),(12,0,1),(48,0,1),(7,1,0)]
            hist = eight(labels,PALETTE,events)
            self.panel('tail',labels,events,hist,[(5,0,0),(5,4,2),(5,5,3)])
        for j,counts in enumerate(((2,5,5,2),(7,5,1,1),(1,1,5,7))):
            labels = [k for k,v in enumerate(counts) for _ in range(v)]
            hist = named(labels,PALETTE)
            check(any(k[j+1]==7 and score(k[1:])==5 for k in hist),'missing seventh change')
            self.panel('tail',labels,[],hist,[(5,0,0)])
        for labels in ([0,0,1,2,3,4,4,4],[4,2,0,4,0,1,2,3]):
            events = [(3,1,0),(6,0,2),(24,0,1),(96,0,2),(7,1,0),(15,0,32)]
            hist = eight(labels,FOUR,events)
            self.panel('four',labels,events,hist,
                       [(h,f,m) for h in (0,1) for f,m in ((0,0),(3,14),(4,15))])
        labels = [0,0,1,1,2,2,3,3,4,4,4]
        hist = named(labels,FOUR)
        check(any(k[4]==3 and score(k[1:])==1 for k in hist),'missing fourth-only change')
        self.panel('four',labels,[],hist,[(1,0,0)])
        check(len(self.memo)==len(self.seen)==47,'incomplete control set')
        if self.tools:
            self.path.write_text(json.dumps(self.memo,sort_keys=True)+'\n')


if __name__=='__main__':
    Controls(Path(sys.argv[1]),Path(sys.argv[2]) if len(sys.argv)>2 else None).run()
