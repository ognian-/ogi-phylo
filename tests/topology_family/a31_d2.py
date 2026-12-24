"""Measure A31 d2 charts. Preserve each old primary credit and leaf label."""
from collections import Counter
from copy import deepcopy
from functools import cache
from pathlib import Path
import json
import sys

from a15_d2_report import table
from a21_joint_profiles import local
from a21_joint_run import marked_tips
from a22_d2 import encode
from a24_d2 import PALETTE, text
from a25_joint_profile import simplify
from a27_joint_profile import domain, transferred, pair
from a27_joint_report import cases
from a28_d2 import PUB, check, records, charges, routed
from a29_d2 import solve
from a30_d2_exchange import request as exchange, source
import a27_joint_chain as chain


def request(data,out,name):
    box,arm,h = name.split('-')
    h = int(h)
    if box=='91':
        if arm[0] in 'pq':
            return direct(data,arm,h)
        if arm[0] in EXTRA:
            return matched(data,arm)
        if arm[0]=='C':
            p,plans = source(data)
            if arm[1:]=='xx':
                labels,grants,w,bonus,marks = chain.request(data,p.drops,p.swaps,True)
                check(not any(bonus),'unexpected credit change')
                events = [(x,m,16 if k==32 else 255 if k==64 else k) for x,m,k in grants]
                raw = text(labels,events,w,1,255,mib=2750)
            else:
                fields = plans[arm[1:]][0].split()
                check(fields[7]=='2','wrong released reading')
                fields[7] = '1'
                raw = ' '.join(fields)+'\n'
                labels = list(map(int,fields[10:11+p.n]))
            free,bonus,missing = text(labels,[],(1,1,4),1,192),(),[11]
        else:
            raw,free,bonus,missing = exchange(data,arm,1)
        def raise_limit(source):
            words = source.split()
            check(words[4:8]==['1','1','4','1'],'unexpected exchange prices')
            words[7] = str(h)
            return ' '.join(words)+'\n'
        return raise_limit(raw),raise_limit(free),bonus,missing
    if box=='97':
        return read97(data,arm,h)
    raise ValueError(name)


def tail_request(data,out,name,floor):
    if name.startswith('3-'):
        import a30_d2
        return a30_d2.tail_request(data,out,name,floor)
    raw,free,bonus,missing = request(data,out,name)
    a,b = raw.split(),free.split()
    check(a[8] in ('255','32'),'unrecognized tag')
    a[0] = b[0] = str(6656<<20)
    b[8] = a[8]
    return (f'{(128 if name.startswith("91-") and name[3].isupper() else 0)+floor} '+' '.join(a)+'\n','0 '+' '.join(b)+'\n',bonus,missing)


@cache
def read97(data,arm,h):
    row,parent,g,used,minor = domain(data,97)
    children = dict(row['parts'])[parent]
    n = len(children)
    drop,jobs = next((d,j) for k,d,j,f in cases(data/'larch3-A27-B27.vrbzyRru/d2') if k==97)
    check(n==86 and minor=={(0,0):1} and [x['remove'] for x in g]==[
        [574],[121],[1042],[771,783,898]],'unexpected 97 marks')
    base = transferred(row,g,parent,drop,())
    marks = pair(g,'12')+[deepcopy(g[2])]
    marks[0]['mark'][1:] = marks[0]['mark'][1:][::-1]
    marked_tips(base,marks)
    junction,bonus = simplify(base,marks)
    check(bonus==(0,1,0),'unexpected old primary credit')
    junction = (n,60,junction[2])
    grants = encode(junction,None)[1]
    names = json.loads((data/'larch3-A19-B19.eMcgLgLA/d2/names.json').read_text())['97']
    slots = [sum(t for j,t in enumerate(names['units']) if y>>j&1) for y in children]
    cuts = [sum(1<<j for j,v in enumerate(slots) if x&v) for x in names['banned']
            if sum(v for v in slots if x&v)==x]
    flags = {routed(y,junction):32 for y in cuts}
    check(len(flags)==18,'lost named ban in 97')
    check(arm in ('base','pair','loose','anchor','exact'),'unknown observation in 97')
    labels = [tuple(local(*m['mark'][1:],j) for m in marks) for j in range(n+1)]
    check([(j,x) for j,x in enumerate(labels) if x not in PALETTE]==[
        (11,(3,2,1)),(60,(1,2,1))],'unexpected exception')
    if arm in ('pair','base'):
        labels = [(a,b,2) for a,b,c in labels]
    if arm=='loose':
        labels[60] = (3,2,3)
    if arm in ('loose','anchor'):
        labels[11] = (3,2,3)
    alphabet = PALETTE+((3,2,1),(1,2,3),(1,3,3),(1,2,1))
    colors = [alphabet.index(x) for x in labels]
    colors[n],colors[60] = colors[60],colors[n]
    events = charges(grants,flags if arm!='base' else {})
    relaxed = {'loose':[11,60],'anchor':[11]}
    return (text(colors,events,(1,1,1),h,32,mib=6656),
            text(colors,[],(1,1,1),h,32,mib=6656),bonus,relaxed.get(arm,[]))


@cache
def witness(data,site_id):
    from a28_d2_exchange import clauses
    p,_ = source(data)
    site = p.axes[1]
    check('23' in p.jobs and site['remove']==[1042] and 1042 not in p.used and
          all(1042 not in pair for pair in p.swaps),'unreserved mark')
    marked_tips(p.row,[site])
    _,left,right = site['mark']
    candidates = []
    for s,m,cuts in p.baseline['probes']:
        if s!=site_id:
            continue
        for t in cuts:
            check(sum(v for v in p.children if t&v)==t,'partial grant')
            x = sum(1<<j for j,v in enumerate(p.children) if t&v)
            if x&left and x&right and left&~x and right&~x:
                candidates.append(x)
    x, = candidates
    (pendant,a,_),(inside,b,_) = sorted(clauses(p.n,x,left,right),
                                        key=lambda r:r[0].bit_count())
    check(pendant.bit_count()==1 and all(1<y.bit_count()<p.n for y in (a,inside,b)),
          'changed matching condition')
    return x,a,inside,b


# Each three-letter reading uses the 221, 333 and 323 labels in order.
# Additional exclusions make the later tests disjoint from earlier failures.
EXTRA = {char:(name,j,site,blocked) for name,site,blocked in (
    ('QRS',496,()),('UVX',496,()),('DEF',424,()),('GHI',265,()),
    ('MNO',265,(496,)),('PWT',424,(496,265))) for j,char in enumerate(name)}


def matched(data,arm):
    from a20_d2_once import setup
    p,plans = source(data)
    char,tag = arm[0],arm[1:]
    name,offset,site,blocked = EXTRA[char]
    mode = name=='UVX'
    raw,(yes,no,test,pairs) = plans[tag]
    if offset!=1:
        raw = exchange(data,('A' if offset==0 else 'B')+tag,1)[0]
    fields = list(map(int,raw.split()))
    labels = fields[10:p.n+11]
    events = {}
    for j in range(p.n+11,len(fields),4):
        hi,lo,c,v = fields[j:j+4]
        events[hi<<64|lo] = c,v
    x,a,i,b = witness(data,site)
    # Pin side zero. In QRS neither exterior split is present. In UVX
    # only the second exterior is present and the matching interior is absent.
    required = [x,b] if mode else [x]
    absent = ([a,i] if mode else [a,b])+[witness(data,q)[0] for q in blocked]
    check(len(required)+len(yes)<=6 and not set(required+absent)&set(yes+no+[test]),
          'occupied matched trigger')
    junction = setup(p.baseline)[p.parent]
    for v in required:
        z = routed(v,junction)
        c,k = events.get(z,(0,0))
        check(k<16,'occupied matched flag')
        events[z] = c,k+32
    for v in absent+([test] if test else []):
        z = routed(v,junction)
        events[z] = events.get(z,(0,0))[0],255
    additions = [(x,*events[x]) for x in sorted(events,key=lambda x:(x.bit_count(),x))]
    return (text(labels,additions,(1,1,4),1,255,mib=2750),
            text(labels,[],(1,1,4),1,192),(),[11])


def direct(data,arm,h):
    from a20_d2_once import setup
    p,plans = source(data)
    original = setup(p.baseline)[p.parent]
    rotated = p.n,55,original[2]
    base = plans[arm[1:]][0] if arm[0]=='q' else exchange(data,'A'+arm[1:],1)[0]
    fields = list(map(int,base.split()))
    labels = fields[10:p.n+11]
    pivot = original[1]
    labels[p.n],labels[pivot] = labels[pivot],labels[p.n]
    axis = p.axes[1]
    check('23' in p.jobs and axis['remove']==[1042] and 1042 not in p.used and
          all(1042 not in pair for pair in p.swaps),'unreserved mark')
    marked_tips(p.row,[axis])
    # The released slot 11 keeps the first two old observations free.
    # Its 1042 observation is also released on that reading.
    colors = [PALETTE[k] for k in labels]
    changed = {}
    for j,(a,b,c) in enumerate(colors):
        expected = tuple(local(*p.axes[k]['mark'][1:][::-1 if k==3 else 1],j)
                         for k in (3,0,2))
        if j==11:
            check(expected==(2,3,1),'changed ambiguous reading')
            expected = (3,3,3) if arm[0]=='q' else (2,2,1)
        check((a,b,c)==expected,'changed original observation')
        d = local(*axis['mark'][1:],j)
        if c!=d and not (arm[0]=='q' and j==11):
            colors[j] = a,b,d
            changed[j] = colors[j]
    check(changed=={14:(1,2,1),55:(1,1,1)},'different exceptional 1042 tips')
    alphabet = PALETTE+((3,2,1),(1,2,3),(1,3,3),(1,2,1),(1,1,1))
    labels = [alphabet.index(x) for x in colors]
    labels[p.n],labels[55] = labels[55],labels[p.n]
    events = []
    for k in range(p.n+11,len(fields),4):
        hi,lo,c,v = fields[k:k+4]
        y = routed(routed(hi<<64|lo,original),rotated)
        check(routed(routed(y,rotated),original)==hi<<64|lo,'failed reroot')
        events.append((y,c,v))
    events.sort(key=lambda t:(t[0].bit_count(),t[0]))
    return (text(labels,events,(1,1,1),h,255,mib=2750),
            text(labels,[],(1,1,1),h,255),(),[11] if arm[0]=='q' else [])


def problem(data,out,r):
    name = r['query']
    floor,prefix = int(r['floor']),int(r['prefix'])
    if r['engine']=='native':
        check(floor==prefix==0 and name.startswith('91-') and name.endswith('-2'),
              'unexpected native dimensions')
        return request(data,out,name)
    check(r['engine'] in ('tail','reroot') and
          (r['engine']=='tail')==name.startswith(('97-','91-p','91-q')) and 0<=floor<32 and 0<=prefix<=3,
          'unexpected tail dimensions')
    if name.startswith('3-'):
        return tail_request(data,out,name,floor+32*prefix+128)
    check(not prefix,'unrecognized bonus')
    return tail_request(data,out,name,floor)


def acquire(data,out,build,tail):
    work = []
    for r in records(PUB/'A31-B31/d2-plan.tsv'):
        name = r['query']
        tool = tail if r['engine']!='native' else build/'test_topology_family_joint_chain'
        raw,free,earned,_ = problem(data,out,r)
        work.append(solve(tool,raw,earned,out/f'charts/{name}.json'))
        if work[-1][1]=='ok':
            work.append(solve(tool,free,(),out/f'charts/{name}-free.json'))
    table(out/'d2-cost.tsv','query status work bytes nanoseconds',work)


if __name__=='__main__':
    acquire(*map(Path,sys.argv[1:]))
