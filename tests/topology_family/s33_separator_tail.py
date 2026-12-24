"""One-component counts, simultaneous omission probabilities and a memory boundary."""
from argparse import ArgumentParser
from decimal import Decimal,localcontext
from math import comb,prod
from pathlib import Path

from optimal import check
from s31_census import save
from s32_separator_cases import Case,data
from s33_separator_oracle import D,anatomy,prepare,preprocess
from s33_separator_panel import encode
from s33_separator_run import execute,parse,table


def hidden(degrees):
    # Fixed UA side. All markers are missing, with one bag on
    # either side of every internal marker. Subtract adjacent ties.
    q=degrees[0]
    neutral=D[q+1]*prod(D[d] for d in degrees[1:])
    neutral*=prod(D[d] for d in degrees)
    return neutral*((2*q-1)*(2*q+1)+sum(4*d*(d-1) for d in degrees[1:]))


def expected(degree):
    """Polynomial coefficients ordered by the number of displayed arms."""
    d=degree
    mass=D[d+2]*D[d+1]
    result=[mass]
    for h in range(d,0,-1):
        a=h*(4*h+1)*(4*h-1)
        b=(2*h+1)*(2*h-1)*(2*d+2*h+1)
        check(a<=b,"displayed tail not dominated")
        mass,remainder=divmod(mass*a,(d-h+1)*b)
        check(not remainder,"fractional coefficient")
        result.append(mass)
    return result


def proportion(a,b):
    with localcontext() as ctx:
        ctx.prec=12
        return f"{Decimal(a)/Decimal(b):.10E}"


def growth(out):
    stats={r["case"]:r for r in table(out/"s33-separator-growth.tsv")}
    for row in table(out/"s33-separator-counts.tsv"):
        name=row["case"]
        if not (name.startswith(("crown-","offset-","binary-","long-")) or name in ("star","ports-8")):
            continue
        entry=stats[name]
        total=int(row["trees"])
        minimum=int(row["all_weak_absent"])
        d=int(entry["bags"])-1
        prepare(2*d+2)
        # Reconstruct degrees from containment of the sorted edge masks.
        degrees=[0]*(d+1)
        seen=[(1<<int(entry["tips"]))-1]
        shown=0
        with (out/"records"/f"{name}-free.tsv").open() as f:
            next(f)
            for i in range(1,d+1):
                tag,m,w,h,_=next(f).split()
                check(tag=="support" and w=="1","strong edge")
                mask=int(m,16)
                parent=i-1
                while mask&seen[parent]!=mask:
                    parent-=1
                seen.append(mask)
                degrees[parent]+=1
                degrees[i]+=1
                shown+=int(h)
        check(hidden(degrees)==minimum,"one-component formula")
        counts=()
        if degrees[0]==d:
            counts=expected(d)
            check(sum(counts)==total and counts[0]==minimum and counts[-1]==int(row["separated"])
                  and sum(k*x for k,x in enumerate(counts))==shown,"star law")
        yield (name,d,proportion(minimum,total),proportion(shown,total),
               *(proportion(counts[k],total) if counts else "-" for k in (1,2,3)))


def requirement(d):
    return 6*d+2*comb(d+4,4)+comb(d+3,3)+comb(d+2,3)


def weighted_fan(d):
    # d regular arms would have the inclusive vector (3,3,1,1,8).
    # Replace one labeled arm by (15,9,3,3,42), preserving its own derivative.
    # u,v displayed with fixed color, m moving, h hidden, r remote pivot.
    prepare(4*d+3)
    total=ordinary=special=0
    for r in (0,1):
        for h in range(d+1-r):
            for m in range(1 if r else d+1-h):
                fixed=d-r-h-m
                value=comb(d,r)*comb(d-r,h)*comb(d-r-h,m)*8**r*3**fixed
                if m:
                    value*=-D[m]
                for u in range(fixed+1):
                    v=fixed-u
                    subtotal=value*comb(fixed,u)*D[2+h+u]*D[1+h+v]
                    yes=20*u+12*v+12*m
                    weight=yes+12*h+21*r
                    total+=subtotal*weight
                    special+=subtotal*yes
                    ordinary+=subtotal*(weight*(fixed+m)-yes)
    check(total%(4*d)==special%(4*d)==ordinary%(4*d*(d-1))==0,"fractional root derivative")
    return total//(4*d),special//(4*d),ordinary//(4*d*(d-1))


def boundary(out,tool):
    for d in (4,8,16,32,61,62):
        z=Case(f"limit-{d}",data([0]*d,extras=[(i,x) for i in range(1,d+1) for x in "AC"]+[(1,"A")]))
        path=out/"inputs"/(z.name+".txt")
        path.write_text(encode(z))
        shape=anatomy(z.rows,z.signal)
        total,special,ordinary=weighted_fan(d)
        support={m:(special if m.bit_count()==5 else ordinary) for m in shape[1]}
        cells=requirement(d)
        if cells<=1500000:
            qs=[0,total//2,total-1]
            raw=execute(tool,path,*[v for q in qs for v in ("--tree",str(q))])
            (out/"records"/f"{z.name}-free.tsv").write_bytes(raw)
            used,terms,*_=parse(raw,shape,total,support,qs,preprocess(z.rows),"free")
            check(cells==used,"different coefficient growth")
            state="indexed"
        else:
            state=execute(tool,path,expect="cell limit")
            terms="-"
            check(requirement(d-1)<=1500000,"not the frontier")
        yield z.name,d,len(z.rows)-1,shape[-1],cells,terms,state,total,special,ordinary


if __name__=="__main__":
    cli=ArgumentParser(description=__doc__)
    cli.add_argument("out",type=Path)
    cli.add_argument("tool",type=Path)
    args=cli.parse_args()
    save(args.out/"s33-separator-tail.tsv","case weak p_none_displayed mean_displayed "
         "star_p_one star_p_two star_p_three",growth(args.out))
    save(args.out/"s33-separator-boundary.tsv","case degree tips score required_cells "
         "ranges status arithmetic_total special_support regular_support",boundary(args.out,args.tool))
