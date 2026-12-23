"""Named-port checks and the box 125 two-design decision regression."""
from collections import defaultdict
from hashlib import file_digest,sha256
from fractions import Fraction
import csv
import json
from a15_stem_witness import inputs,constraints,hierarchy
from a24_marked_panel import load
from a25_marked import ROOT,parser,check,read,table
from a25_marked_prices import bits

PINS = {
 'pack.json':'b914c2800dea95eb0696158bde837069e0b3dc5d5a81c65813827a1e3cc59c41',
 'replay/39-sites.json':'11aebfb15c1491999bf941251cdecf7dc82a53d908e66b1631de5d7eb651442c',
 'replay/41-sites.json':'fdc8202ceff353afb87f857ea066a187dec46fb5d70c2b7dcda1907d2b9ebb07',
 'replay/41-joint.json':'1a3846740f5fafa3896c34982c490efe2219a9b55c6bd52a5e99555d6b0e15e3',
}


def interior(box,n,cut):
    return tuple({s for s in g if s&cut==s} for g in constraints(box,n))


def joined(x,y):
    return tuple(a&b or a|b for a,b in zip(x,y,strict=True))


def states(tree,cut,obs,sites,need,ban):
    check(len(tree)==cut.bit_count()-1 and cut in tree and need<=tree and not tree & ban,'invalid interior')
    values = {t:tuple(obs[i-1][t.bit_length()] for i in sites) for t in bits(cut)}
    active = set(values)
    for side in sorted(tree):
        left,right = [t for t in active if t&side==t]
        check(not left&right and (left|right)==side,'binary hierarchy')
        values[side] = joined(values[left],values[right])
        active.difference_update((left,right))
        active.add(side)
    check(active=={cut},'missing root')
    return values


def tariffs(out,panels,controls):
    """Price all recorded design pairs directly and retain tied rows."""
    rows = []
    total = 0
    for kind,p in panels.items():
        check([i for i,t in enumerate(p['states']) if len(t)>1]==[16],'variable panel')
        def choices(g,strict):
            indices = [p['sites'].index(x) for x in g]
            for state in p['states'][16]:
                profile = [state if i==16 else t[0] for i,t in enumerate(p['states'])]
                yield tuple(sum(any(z[i]==m if strict else z[i]&m for i in indices) for z in profile)
                            for m in (1,2,4,8))
        for g,h,strict,n,axes in controls[kind]:
            vectors = list(zip(choices(g,strict),choices(h,strict),strict=True))
            check(len(set(vectors))==n,'design pair support')
            # Record all nondominated indices. Equal coefficients keep
            # all ties. At zero fees a dominated vector can also tie.
            frontier = [j for j,(a,b) in enumerate(vectors) if not any(
                (c,d)!=(a,b) and all(x<=y for x,y in zip(c+d,a+b,strict=True)) for c,d in vectors)]
            count = positive = 0
            for axis,_,points in axes:
                for t,lo,hi,gap,left,right in points:
                    rates = [1]*4
                    rates[axis] = Fraction(t)
                    def value(v):return sum(x*y for x,y in zip(rates,v,strict=True))
                    costs = [(value(a),value(b)) for a,b in vectors]
                    differences = [a-b for a,b in costs]
                    check(min(differences)==Fraction(lo)==differences[left[16]] and
                          max(differences)==Fraction(hi)==differences[right[16]],'fee direction')
                    best = min(a+b for a,b in costs)
                    delta = best-min(a for a,b in costs)-min(b for a,b in costs)
                    check(delta==Fraction(gap) and best==min(sum(costs[j]) for j in frontier),
                          'changed tariff control')
                    count += 1
                    positive += int(delta>0)
            total += count
            rows.append((kind,int(strict),','.join(map(str,g)),','.join(map(str,h)),n,
                         ','.join(map(str,frontier)),count,positive))
    check(total==150,'missing tariff record')
    table(out/'d6-tariffs.tsv','panel strict G H unique nondominated tested positive',rows)


def palette(data,out,n,obs,boxes,cut):
    folder = data/'larch3-strassen-xxxviii-xli.uNjCte8P'
    def frozen(name):
        raw = (folder/name).read_bytes()
        check(sha256(raw).hexdigest()==PINS[name],'changed '+name)
        return json.loads(raw)
    panels = frozen('replay/39-sites.json')
    spec = panels['palette']
    tariffs(out,panels,frozen('replay/41-sites.json'))
    joint = frozen('replay/41-joint.json')
    pack = frozen('pack.json')
    sites = spec['sites']
    child = joint['children'][16]
    need,ban = interior(boxes[125],n,cut)
    ports = hierarchy(n,sorted(need|{(1<<n)-1}))
    check(joint['children']==ports[cut] and pack['H']==ports[child] and len(joint['probes'])==178,
          'changed compulsory ports')
    check([i for i,t in enumerate(spec['states']) if len(t)>1]==[16],'unexpected variable child')
    designs = [g for g,*_ in spec['charges']]
    check(designs==[[166,735,1626,1665,2196],[166,735,1626,1665,2256]],'design mismatch')

    def test(x,label,strict):return x==label if strict else bool(x&label)
    fees = 1,16,2,1
    rows = []
    use = {}
    for strict in (False,True):
        records = []
        for j,v in enumerate(spec['states'][16]):
            assignment = [v if i==16 else z[0] for i,z in enumerate(spec['states'])]
            def vector(g):
                return tuple(sum(any(test(z[sites.index(s)],m,strict) for s in g)
                                 for z in assignment) for m in (1,2,4,8))
            a,b = map(vector,designs)
            diff = tuple(x-y for x,y in zip(a,b,strict=True))
            bit = not any(test(v[sites.index(s)],2,strict) for s in (1626,1665))
            check(diff in ({(-15,1,0,0)} if bit else {(-14,0,0,0),(-15,0,0,0)}),'decision bit')
            def cost(z):return sum(x*y for x,y in zip(fees,z,strict=True))
            use[strict,j] = bit
            records.append((a,b,cost(a),cost(b)))
        # Retain exact coefficient ties separately in the printed table.
        frontier = set()
        for a,b,*_ in records:
            if not any((c,d)!=(a,b) and all(x<=y for x,y in zip(c+d,a+b,strict=True))
                       for c,d,*_ in records):
                frontier.add((a,b))
        check(len(frontier)==(1 if strict else 2),'changed simultaneous tariff face')
        for j,(a,b,x,y) in enumerate(records):
            rows.append((int(strict),j,int(use[strict,j]),*a,*b,x,y,int((a,b) in frontier)))
        low = min(x for a,b,x,y in records)+min(y for a,b,x,y in records)
        joint_cost = min(x+y for a,b,x,y in records)
        check(joint_cost-low==int(not strict),'joint tariff gap')
    table(out/'d6-bit.tsv','strict profile bit G1 G2 G4 G8 H1 H2 H4 H8 G H frontier',rows)

    # Rebuild packed trees from tip observations. No fitted design labels.
    seen = [set(),set()]
    outcomes = defaultdict(int)
    transcripts = set()
    directory = data/'larch3-A14-B14.nva7PCJK/replay/palette'
    pins = dict(t.split()[::-1] for t in (ROOT/'publication/benchmark-a14-b14.sha256').read_text().splitlines())
    for name in ('regional.tsv','regional-inputs.tsv','regional-rules.tsv','regions.tsv'):
        with (directory/name).open('rb') as f:
            check(file_digest(f,'sha256').hexdigest()==pins['palette/'+name],'changed palette region')
    targets,rules = regions(directory,{125})
    retained = {port:[regional(port,rules,*choice) for choice in choices]
                for port,choices in targets[125].items()}
    for left,right,w in pack['pairs']:
        check(sorted(left+right+[w,3,4,29])==list(range(30)),'bad partition')
        for flip in (0,1):
            H = pack['H']
            variable = set()
            def merge(x,y):
                check(not x&y,'repeated tip')
                variable.add(x|y)
                return x|y
            def comb(indices):
                x = H[indices[0]]
                for i in indices[1:]:x = merge(x,H[i])
                return x
            l,r = comb(left),comb(right)
            u = merge(H[3],merge(H[4],l))
            v = merge(H[w],merge(H[29],r)) if flip else merge(H[29],merge(H[w],r))
            check(u|v==child and len(variable)==28 and not variable&seen[flip],'broken packing')
            seen[flip].update(variable)
            tree = set(pack['base'])|variable
            check(all({x for x in tree if x&t==x} in kept for t,kept in retained.items()),
                  'unavailable palette subtree')
            transcripts.add(tuple(int(t in tree) for t in joint['probes']))
            vals = states(tree,cut,obs,sites,need,ban)
            indices = [spec['states'][i].index(list(vals[t])) for i,t in enumerate(joint['children'])]
            j = indices[16]
            check(use[False,j]==(not flip),'decision witness')
            outcomes[flip,j]+=1
    check(len(transcripts)==1 and sum(outcomes.values())==348,'packed transcript')
    table(out/'d6-packed.tsv','flip profile bit named',[(f,j,int(use[False,j]),z)
                                                       for (f,j),z in sorted(outcomes.items())])


def regions(folder,boxes):
    choices = defaultdict(list)
    for r in read(folder,'regional.tsv'):
        if r['status']=='keep':choices[r['entry']].append((int(r['chart']),int(r['node'])))
    calls = iter(read(folder,'regional-inputs.tsv'))
    wanted = {}
    for row in read(folder,'regions.tsv'):
        b = int(row['box'])
        for m in row['regions'].split(','):
            entry = next(calls)['entry']
            if b in boxes:wanted.setdefault(b,{})[int(m,16)] = choices[entry]
    charts = {i for v in wanted.values() for opts in v.values() for i,k in opts}
    rules = {}
    with (folder/'regional-rules.tsv').open() as f:
        for row in csv.DictReader(f,delimiter='\t'):
            i = int(row['chart'])
            if i not in charts: continue
            s = row['splits'].partition(',')[0]
            rules[i,int(row['node'])] = int(row['mask'],16) if s=='-' else tuple(map(int,s.split('/')))
    return wanted,rules


def regional(port,rules,chart,node):
    leaves = list(bits(port))
    local = set()
    def build(k):
        x = rules[chart,k]
        if isinstance(x,int):return leaves[x.bit_length()-1]
        l,r = map(build,x)
        check(not l&r,'overlap in regional rule')
        local.add(l|r)
        return l|r
    check(build(node)==port,'wrong regional mask')
    return local


def expand(data,out,n,obs,boxes,cut):
    targets,rules = regions(data/'larch3-A20-B20.Y4qyDlQF/d6/reroot',{3,6,34,35})
    panel = data/'larch3-A24-B24.zSsgzIxi/d6/panel'
    records = []
    for row in read(out,'d6-physical.tsv'):
        ref,c = int(row['box']),int(row['class'])
        _,columns,_ = load(panel,ref,c)
        sites = int(row['i']),int(row['j'])
        for b in (ref,6 if ref==3 else 35):
            need,ban = interior(boxes[b],n,cut)
            local = set()
            for port,options in targets[b].items():
                local.update(regional(port,rules,*options[0]))
            ports = list(targets[b])
            occupied = sum(ports)
            for x in sorted(need):
                if x.bit_count()==2 and not x&occupied:
                    local.add(x)
                    ports.append(x)
                    occupied |= x
            ports.extend(bits(cut^occupied))
            name = lambda t:sum(ports[i.bit_length()-1] for i in bits(t))
            top = {name(int(z,16)) for z in row['clades'].split(',')}
            tree = local|top
            values = states(tree,cut,obs,sites,need,ban)
            check(all(values[t][j]&~columns[s][i]==0 for i,t in enumerate(ports)
                      for j,s in enumerate(sites)),'named state absent from pooled port')
            score = [0,0]
            current = set(ports)
            for side in sorted(top):
                x,y = [t for t in current if t&side==t]
                current.difference_update((x,y))
                current.add(side)
                for j in (0,1):score[j]+=int(not values[x][j]&values[y][j])
            for j,i in enumerate(sites):
                score[j] += int(not values[cut][j]&columns[i][-1])
            check(score==[int(row["score_i"]),int(row["score_j"])],"changed score under named expansion")
            records.append((b,c,*sites,row['score_i'],row['score_j'],*score,','.join(format(t,'x') for t in sorted(tree))))
            print(b,c,*score,row['score_i'],row['score_j'],flush=True)
    table(out/'d6-named.tsv','box class i j port_i port_j actual_i actual_j clades',records)


if __name__=='__main__':
    a = parser().parse_args()
    n,obs,boxes,_,cut = inputs(a.data/'larch3-r21.e5SIe8JE',a.data/'larch3-A13-B13.Qmik1IPg/run/all')
    palette(a.data,a.out,n,obs,boxes,cut)
    expand(a.data,a.out,n,obs,boxes,cut)
