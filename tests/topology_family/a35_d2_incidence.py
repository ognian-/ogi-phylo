"""A35 explicit edge flags on the A34 coupled four-mark exchange chart."""
from functools import cache

from a20_d2_once import setup
from a27_joint_bans import anchor
from a27_joint_edges import compatible
from a28_d2 import check,charges,bans,routed
from a28_d2_exchange import patterns
from a29_d2_exchange import source
from a31_d2 import request
from a34_d2 import problem as prior
from a34_d2_trigger import exclusions


def events(fields):
    start = fields[3]+12
    check(len(fields)==start+fields[4]*4,'wrong event count')
    return {(fields[i]<<64)|fields[i+1]:tuple(fields[i+2:i+4])
            for i in range(start,len(fields),4)}


def orientation(x):
    return routed(x,(76,55,None))


def labeled(rows,labels):
    flags = {orientation(x):512<<i for i,x in enumerate(labels)}
    check(len(labels)==len(flags)<=15 and all(m<512 for m,c in rows.values()),
          'site flags overlap')
    combined = []
    for x in sorted(rows.keys()|flags.keys(),key=lambda x:(x.bit_count(),x)):
        grant,price = rows.get(x,(0,0))
        combined += [x>>64,x&((1<<64)-1),grant|flags.get(x,0),price]
    return combined


@cache
def common(data):
    p,plans = source(data)
    atoms,answers,_ = patterns(p)
    raw = request(data,None,'91-Cxx-3')[0]
    fields = [0,*map(int,raw.split())]
    original = setup(p.baseline)[p.parent]
    check(p.n==76,'unexpected 91 junction')
    base = {orientation(routed(x,original)):v for x,v in events(fields).items()}
    # A35 discards the old count of passed tests. Preserve every
    # edge needed to reconstruct the thirty earlier requests.
    for raw,(need,no,test,pairs) in plans.values():
        additions = {x:32 for x in need}
        additions.update({x:255 for x in no})
        if test:
            additions[test] = 32*(len(need)+1)
        old = {orientation(routed(x,original)):v for x,v in events([0,*map(int,raw.split())]).items()}
        grant = [(x,*v) for x,v in base.items()]
        check([(x,*old[x]) for x in sorted(old,key=lambda z:(z.bit_count(),z))]==
              charges(grant,{orientation(x):v for x,v in additions.items()}),
              'changed event ledger')
    route = {}
    for mask,loss in answers.items():
        cuts = {x for i,x in enumerate(atoms) if mask>>i&1}
        (tag,side), = [(k,int(test in cuts)) for k,(_, (need,no,test,pairs)) in plans.items()
                       if set(need)<=cuts and not cuts.intersection(no)]
        check(plans[tag][1][-1][side]==loss,'missing exchange losses')
        route[mask] = tag,side
    check(len(atoms)==9 and len(route)==256 and len(plans)==30,'changed partition')
    return base,tuple(atoms),route


@cache
def fixed(data,tag,side,trigger):
    p,plans = source(data)
    need,absent,test,pairs = plans[tag][1]
    yes = set(need)
    no = set(absent)|{y for x,y in bans(p)}
    if test:
        (yes if side else no).add(test)
    (yes if trigger else no).add(anchor(p.row,p.parent))
    return frozenset(yes),frozenset(no)


def mandatory(data,tag,side,trigger):
    yes,no = fixed(data,tag,side,trigger)
    return set(yes),set(no)


@cache
def labels(data,arm):
    tag = arm[1:]
    if tag in ('xx','all'):
        return () if tag=='xx' else common(data)[1]
    if arm[0] in 'uv':
        flag = int(arm[0]=='v')
        check(tag=='11','unsupported trigger probe')
        yes,no = mandatory(data,tag,0,1)
        no |= exclusions(data)[0][flag]
        rows = events(list(map(int,prior(data,None,'91-'+arm+'-1')[2].split())))
        edges = sorted(orientation(x) for x in rows)
        result = tuple(x for x in edges if x not in yes|no and
                       all(compatible(x,y) for y in yes))
        check(len(result)==14,'unexpected surviving edge count')
        return result
    # Include the recurring grant events and prefer larger mixed
    # edges among the remainder. The other events retain full payment.
    yes,no = mandatory(data,tag,0,0)
    rows = events(list(map(int,prior(data,None,'91-'+arm+'-1')[2].split())))
    extra = {orientation(x):v for x,v in rows.items()
             if orientation(x) not in yes|no and all(compatible(orientation(x),y) for y in yes)}
    def key(x):
        m,k = extra[x]
        return (-int(bool(m)),-x.bit_count(),-k,x)
    return tuple(sorted(extra,key=key)[:15])


@cache
def chart(data,arm,h):
    tag = arm[1:]
    check(arm[0] in 'jkuv' and (tag in ('xx','all') or h==1),'bad exchange request')
    stem = arm if tag not in ('xx','all') else arm[0]+'00'
    _,_,raw,free,earned,miss = prior(data,None,'91-'+stem+'-1')
    fields = list(map(int,raw.split()))
    plain = list(map(int,free.split()))
    check(not earned and not miss and fields[3]==76 and fields[8]==1 and
          fields[5:8]==[1,1,1] and fields[9]==255,'unexpected joint chart')
    base = common(data)[0] if tag in ('xx','all') else events(fields)
    rows = labeled(base,labels(data,arm))
    floor = 10+h
    fields = fields[:fields[3]+12]+rows
    fields[4] = len(rows)//4
    fields[0] = floor
    for v in (fields,plain):
        v[8] = h
        v[1] = (5376 if h>2 else 2560)<<20
    def line(v):
        return ' '.join(map(str,v))+'\n'
    return 'joint',floor,line(fields),line(plain),(),[]
