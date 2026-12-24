"""Enumerate the exact and released four-mark trees, including exceptional joins."""
from collections import Counter
import json
from pathlib import Path
import subprocess
import sys

from a19_d2_small import all_trees, literal
from a24_d2 import text
from a29_d2 import check, score
from a33_d2_small import Controls as Prior, FOUR, PAIR, eight, forced, marks, named

COLORS = dict(enumerate(FOUR)) | {
    5:(3,2,2,2),9:(3,3,2,2),15:(2,3,2,2),16:(3,1,2,2),
    17:(3,1,3,2),18:(3,1,3,3),19:(2,1,2,2)}


def identity():
    # The A29 identity for a single exception is unsafe when
    # another 2322 profile remains in the other subtree.
    def failures(other):
        tests = [marks([0,1,2,3,j,other,4,0],COLORS) for j in (15,0,9,5)]
        errors = 0
        for inner in all_trees(127,set()):
            def price(k):
                i,j,t,r = [literal((inner,7),a,b,set())[0] for a,b in tests[k]]
                return i+(k>=2),j,t,r
            errors += Counter([price(0),price(3)])!=Counter([price(1),price(2)])
        return errors
    before,after = failures(0),failures(15)
    check(before==0 and after>0,'unexercised signed identity')
    print('single and repeated 2322 shift failures in 10395 trees',before,after)


class Controls(Prior):
    def reject(self,labels,message):
        raw = text(labels,[],(0,0,1),1,32,mib=512)
        key = 'reject '+raw
        check(key not in self.seen,'duplicate rejection')
        self.seen.add(key)
        if self.tools:
            run = subprocess.run([self.tools/'four','--directional'],input=raw,
                                 text=True,capture_output=True)
            self.memo[key] = [run.returncode,run.stderr.splitlines()[-1]]
        status,detail = self.memo[key]
        check(status and message in detail,'incorrect rejection')

    def run(self):
        identity()
        forced()
        events = [(3,1,0),(6,0,2),(24,0,1),(96,0,2),(7,1,0),(15,0,32)]
        for labels in ([0,1,2,3,15,15,15,4],[9,9,9,0,2,1,3,4],
                       [15,2,15,0,3,4,0,1],[4,2,0,4,0,1,2,15]):
            hist = eight(labels,COLORS,events)
            self.panel('four',labels,events,hist,[(h,f,m) for h in (0,1)
                       for f,m in ((0,0),(3,14),(4,15),(2,4))])
        for special in (9,15):
            labels = [special]*3+[0,0,1,2,3,4,4,4]
            hist = named(labels,COLORS)
            check(any(k[-1]==3 and score(k[1:])==1 for k in hist) or
                  any(k[1]==3 and score(k[1:])==1 for k in hist),'unexercised extra grade')
            self.panel('four',labels,[],hist,[(0,0,0),(1,0,0)])
        # Four discordant pairs put a fourth change on one
        # axis and can create four copies of the same interval.
        for axis in range(4):
            labels = [axis,axis+1]*4
            pairs = [(3,0,1),(12,0,1),(48,0,1),(7,1,0)]
            hist = eight(labels,COLORS,pairs)
            check(any(k[axis+1]==4 for k in hist),'missing fourth change')
            self.panel('second',labels,pairs,hist,[(2,0,0),(2,3,15)])
        for labels in ([0,1,2,3,4,0,4,2],[4,2,0,4,0,1,2,3]):
            hist = eight(labels,COLORS,events)
            self.panel('second',labels,events,hist,[(2,0,0),(2,3,14),(2,4,15)])
        self.reject([0,1,2,3,4,9,15,0],'invalid ambiguity')
        self.reject([0,1,2,3,4,15,15,15,15],'invalid ambiguity')
        self.reject([0]*20+[1,2,3,4,9,9,9],'pure lane may overflow')
        events = [(3,1,0),(6,0,32),(24,0,2),(96,0,16),(7,1,0),(15,0,255)]
        joint = {k:v+(v[2],) for k,v in PAIR.items()}
        joint.update({15:(1,2,1,2),33:(1,1,1,2)})
        for mode,colors,anchor in [('exchange',PAIR,22),('joint',joint,33)]:
            for label in (3,10):
                labels = [0,1,2,3,label,3,15,anchor]
                hist = eight(labels,colors,events)
                grades = [(2,0,0),(2,2,0)]
                if mode=='exchange':
                    grades.append((3,0,0))
                self.panel(mode,labels,events,hist,grades)
        # A fifth change on each axis needs at least ten named tips.
        for axis,(one,two) in enumerate(((1,2),(0,1),(3,2))):
            labels = [one]*4+[two]*5+[22]
            hist = named(labels,PAIR)
            check(any(k[axis+1]==5 and score(k[1:])==3 for k in hist),'missing fifth change')
            self.panel('exchange',labels,[],hist,[(3,0,0)])
        check(len(self.memo)==len(self.seen)==66,'incomplete control set')
        if self.tools:
            self.path.write_text(json.dumps(self.memo,sort_keys=True)+'\n')


if __name__=='__main__':
    Controls(Path(sys.argv[1]),Path(sys.argv[2]) if len(sys.argv)>2 else None).run()
