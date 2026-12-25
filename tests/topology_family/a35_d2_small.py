"""Small independent named-tree comparisons for A35."""
from functools import cache
from pathlib import Path
from types import SimpleNamespace
import json
import sys

from a19_d2_small import all_trees,literal
from a29_d2 import check,score
from a35_d2_proofs import force
from a24_d2 import PALETTE,text
from a33_d2_small import PAIR,eight,named,forced
from a34_d2_small import COLORS,Controls as Prior,identity


def implications():
    # Reduce the ambiguous 574 tip to slot 2. Compare closures on
    # every resolution with exact single-change and mixed statuses.
    choices = {3,6,7,24,31,96,60,15,12}
    marks = [(25,226),(38,217),(77,178),(83,172)]
    sites = [[574],[1042],[163,771,783,898],[1179]]
    p = SimpleNamespace(n=7,axes=[{'remove':s,'mark':[0,*m]} for s,m in zip(sites,marks)])
    @cache
    def allowed(yes,flag,code):
        first,other = [force(p,yes,choices-yes,flag,code,audit,slot=2) for audit in (0,1)]
        check(first==other,'different forcing order')
        return first
    total=forced_count=ambiguous=0
    for inner in all_trees(127,set()):
        cuts = set()
        fixed = literal((inner,7),25,230,cuts)[0]
        scores = tuple(literal((inner,7),a,b,cuts)[0] for a,b in marks)
        yes = frozenset(choices&cuts)
        ambiguous += scores[0]<fixed
        for flag,first in enumerate((fixed,scores[0])):
            code = tuple(min(v,3) for v in (first,*scores[1:]))
            cases = allowed(yes,flag,code)
            check(any(set(h)<=cuts and cuts.isdisjoint(a) for h,a in cases),
                  'forcing removed an observed tree')
            forced_count += all(len(h)>len(yes) for h,a in cases)
            total += 1
    check(total==20790 and forced_count and ambiguous,'weak closure panel')
    print('closure',total,'nontrivial',forced_count,'ambiguous improvements',ambiguous)


class Controls(Prior):
    def four(self):
        events = [(3,1,0),(6,0,2),(24,0,1),(96,0,2),(7,1,0),(15,0,32)]
        for labels in ([0,1,2,3,15,15,15,4],[15,2,15,0,3,4,0,1],
                       [4,2,0,4,0,1,2,15],[0,15,1,15,4,15,2,3],
                       [0,1,2,3,0,2,3,4]):
            hist = eight(labels,COLORS,events)
            self.panel('four',labels,events,hist,[(h,f,m) for h in (1,2)
                       for f,m in ((0,0),(3,14),(4,15))])
        for axis in range(4):
            labels = [axis,axis+1]*4
            pairs = [(3,0,1),(12,0,1),(48,0,1),(7,1,0)]
            hist = eight(labels,COLORS,pairs)
            check(any(k[axis+1]==4 for k in hist),'missing fourth change')
            self.panel('four',labels,pairs,hist,[(2,0,0),(2,3,15)])
        for labels in ([15]*3+[0,0,1,2,3,4,4,4],[15,0,0,1,1,2,2,3,3,4,4]):
            hist = named(labels,COLORS)
            check(any(score(k[1:])==2 and max(k[1:])==4 for k in hist),
                  'missing fourth change on exceptional panel')
            self.panel('four',labels,[],hist,[(2,0,0)])
        self.reject([0,1,2,3,4,9,15,0],'invalid ambiguity')
        self.reject([0,1,2,3,4,15,15,15,15],'invalid ambiguity')
        self.reject([0]*20+[1,2,3,4,15,15,15],'pure lane may overflow')

    def joint(self):
        palette = {k:v+(v[2],) for k,v in PAIR.items()}
        palette.update({15:(1,2,1,2),33:(1,1,1,2)})
        # Nested flags, incompatible flags, repeated real grants,
        # one high bit, the trigger and a saturated ban.
        events = [(3,1,0),(6,0,32),(24,0,2),(96,0,16),(7,1,0),(15,0,255)]
        flags = [512,1024,1<<23,2048,4096,0]
        marked = [(x,m|f,c) for (x,m,c),f in zip(events,flags)]
        priced = [(x,m,c+f) for (x,m,c),f in zip(events,flags)]
        for labels in ([0,1,2,3,10,3,15,33],[0,1,2,3,3,3,15,33],
                       [2,3,2,3,3,2,15,33]):
            hist = eight(labels,palette,priced)
            check(any(k[0]&(1<<23) for k in hist),'unexercised high flag')
            for h,f in ((1,0),(1,2),(4,0),(4,1)):
                raw = f'{f} '+text(labels,marked,(1,1,1),h,255,mib=512)
                expected = {k:v for k,v in hist.items() if k[0]&511<255 and k[0]%16>=f
                            and score(k[1:])+3*max(k[4]-2,0)<=h}
                self.compare('joint',raw,expected)
        check(any(k[4]==3 and score(k[1:])==1 for k in hist),'unexercised weighted third')
        for axis,(one,two) in enumerate(((1,2),(0,1))):
            labels = [one]*5+[two]*6+[33]
            hist = named(labels,palette)
            check(any(k[axis+1]==6 and score(k[1:])==4 for k in hist),'missing sixth change')
            self.panel('joint',labels,[],hist,[(4,0,0)])
        raw = '0 '+text([0,1,2,3,10,3,15,33],[(80,0,1)],(1,1,1),4,255,mib=512)
        self.compare('joint',raw,None)

    def tail(self):
        for labels in ([0,3,0,3,0,3,9,3],[1,2,3,0,0,8,2,0]):
            events = [(3,1,0),(6,0,32),(12,0,1),(48,0,1),(7,1,0)]
            hist = eight(labels,PALETTE,events)
            self.panel('tail',labels,events,hist,[(4,0,0),(5,0,0),(5,4,2)])
        for j,counts in enumerate(((2,5,5,2),(7,5,1,1),(1,1,5,7))):
            labels = [k for k,v in enumerate(counts) for _ in range(v)]
            hist = named(labels,PALETTE)
            check(any(k[j+1]==7 and score(k[1:])==5 for k in hist),'missing seventh change')
            self.panel('tail',labels,[],hist,[(5,0,0)])
        labels = [8,2,0,3,2,8,1,2]
        events = [(3,1,0),(6,0,32),(12,0,1),(48,0,1),(7,1,0)]
        hist = eight(labels,PALETTE,events)
        for floor in (0,1):
            raw = f'{128+floor} '+text(labels,events,(1,1,1),3,32,mib=512)
            selected = {k:v for k,v in hist.items()if floor<=k[0]<32 and score(k[1:])<=3}
            self.compare('credit',raw,selected)

    def run(self):
        self.four()
        self.joint()
        self.tail()
        identity()
        forced()
        implications()
        check(len(self.memo)==len(self.seen)==69,'incomplete control set')
        if self.tools:
            self.path.write_text(json.dumps(self.memo,sort_keys=True)+'\n')


if __name__=='__main__':
    Controls(Path(sys.argv[1]),Path(sys.argv[2]) if len(sys.argv)>2 else None).run()
