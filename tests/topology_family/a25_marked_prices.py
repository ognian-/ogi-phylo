"""Reproject each surviving soft hierarchy and charge simultaneous conflicts."""
from collections import Counter
from itertools import combinations
from a15_marked_oracle import f
from a25_marked import Panel,check,filename,parser,table


def bits(x):
    while x:
        y = x & -x
        yield y
        x -= y


def crossing(messages,active):
    # For each potentially informative character take the forced child
    # bipartition. A conflict requires four distinct forced children.
    groups = []
    red = blue = bothred = bothblue = 0
    for a,b in messages:
        bothred |= red&a
        bothblue |= blue&b
        red |= a
        blue |= b
    for u in bits(active & bothred & bothblue):
        x = sum(1<<j for j,(a,b) in enumerate(messages) if a&u)
        y = sum(1<<j for j,(a,b) in enumerate(messages) if b&u)
        groups.append((u,x,y))
    for (u,x,y),(v,a,b) in combinations(groups,2):
        if x&a and x&b and y&a and y&b:
            yield u|v


def resolve(n,forces,edges,chosen):
    cuts,credits = [],0
    for i,(side,sites) in enumerate(edges.items()):
        if not sites or chosen>>i&1:
            cuts.append(side)
            credits |= sites
    root = (1<<n)-1
    cuts.append(root)
    pending = {}
    parts = {}
    mass = 1
    once = twice = 0
    over = []
    messages = []
    for side in cuts:
        children = [x for x in pending if x&side]
        check(all(x&side==x for x in children),'incompatible cuts')
        direct = list(bits(side-sum(children)))
        parts[side] = tuple(children+direct)
        check(len(parts[side])>=2,'unary junction')
        mass *= f(len(parts[side]))
        ports = [pending.pop(x) for x in children]+[forces[x.bit_length()-1] for x in direct]
        if side==root: ports.append(forces[n])
        if len(ports)>=4: messages.append(ports)
        red = blue = 0
        for a,b in ports:
            red |= a
            blue |= b
        step = red & blue
        if twice & step: over.append(twice & step)
        twice |= once & step
        once |= step
        pending[side] = (red & ~blue,blue & ~red)
    check(not twice & credits,'charged clade with two-step cost')
    clashes = sorted({e for ports in messages for e in crossing(ports,twice)})
    return parts,mass,credits,twice,over,clashes


def pay(credits,k,over,offers):
    return [(credits.bit_count()-k-g-(credits&u).bit_count()-sum((v&~u).bit_count() for v in over),u)
            for g,u in offers]


def matching(clashes,paid):
    count = 0
    for e in clashes:
        if e & paid: continue
        paid |= e
        count += 1
    return count


def covers(out,ref):
    lines = (out/'witness'/filename(ref)).read_text().splitlines()
    if lines==['fallback']: return None,()
    _,minimal,priced,n = map(int,lines[0].split())
    rows = [(int(x)<<64|int(y),int(d)) for x,y,d in (line.split() for line in lines[1:])]
    check(len(rows)==n and len(dict(rows))==n and minimal>=priced>=n,'incomplete receipt')
    return (minimal,priced,n),rows


def price(panel,out):
    ledger,summary,targets = [],[],[]
    for ref in panel.order:
        stats,rows = covers(out,ref)
        bins = [Counter(),Counter()]
        if rows:
            n,k,forces,edges,offers,query,ids,bans = panel.menu(ref)
            for x,d in rows:
                _,mass,credits,twice,over,clashes = resolve(n,forces,edges,x)
                quotes = pay(credits,k,over,offers)
                check(min(a for a,u in quotes)==d>=0,'wrong soft demand')
                joint = min(a-matching(clashes,u) for a,u in quotes)
                bins[0][d] += mass
                if joint>=0: bins[1][joint] += mass
                if ref[0] in (3,34):
                    targets.append((*ref,hex(x),credits.bit_count(),d,len(clashes),joint,mass))
        upper = [0]*3
        for r in panel.aliases[ref]:
            values = [panel.prior[r]]
            for hist in bins:
                v = values[-1]
                if stats and not rows: v = 0
                if rows:
                    v = min(v,panel.ways[r]*sum(copies*mass for j,copies in enumerate(panel.copies[r])
                            for d,mass in hist.items() if d>=panel.meta[r]+j-k))
                values.append(v)
            ledger.append((*r,*ref,*values))
            upper = [a+b for a,b in zip(upper,values)]
        summary.append((*ref,len(panel.aliases[ref]),*(stats or ('-','-','-')),*upper))
        print(*ref,len(rows),*(f'{x:.5e}' for x in upper),flush=True)
    table(out/'d6-rows.tsv','box class source_box source_class prior separate joint',sorted(ledger))
    table(out/'d6-menus.tsv','box class aliases minimal priced soft prior separate joint',summary)
    table(out/'d6-target.tsv','box class cuts credit slack clashes joint_slack volume',targets)
    totals = [sum(r[j] for r in ledger) for j in range(4,7)]
    table(out/'d6-total.tsv','menus completed classes improved zero prior separate joint',
          [(len(summary),sum(r[3]!='-' for r in summary),len(ledger),sum(r[-1]<r[4] for r in ledger),
            sum(r[-1]==0 for r in ledger),*totals)])
    print(totals)


if __name__=='__main__':
    a = parser().parse_args()
    price(Panel(a.data),a.out)
