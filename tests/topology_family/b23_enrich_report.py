"""Cross-check physical offers, permission omissions, two chart replays and pins."""
import csv
import json
from collections import Counter, defaultdict
from pathlib import Path
import sys
from a15_founder import Experiment
from b17_rectangles import digest
from b18_rectangles import table
from signals import measurements


def write(x, file, fields, rows):
    with (x / file).open("w") as stream:
        writer=csv.writer(stream, delimiter="\t", lineterminator="\n")
        writer.writerow(fields.split())
        writer.writerows(rows)


def counts(x, prefix, old):
    mass={}
    for row in table(x/(prefix+"counts.tsv")):
        name=row["arm"]
        n=int(row["count"])
        assert n>=old and n-old==int(row["gain"]) and name not in mass
        mass[name]=n
    return mass


def pairing(x, mass):
    f=table(x/"forecast.tsv")[0]
    assert sum(int(r["draws"]) for r in table(x/"prices.tsv"))==20000000
    assert sum(int(r["draws"]) for r in table(x/"prices.tsv") if int(r["missing"]))==int(f["draws"])
    arms=defaultdict(list)
    with (x/"selected.tsv").open() as proposals, (x/"individual.tsv").open() as outcomes:
        p=csv.DictReader(proposals, delimiter="\t")
        q=csv.DictReader(outcomes, delimiter="\t")
        for r,t in zip(p,q,strict=True):
            tag=r["arm"]
            assert tag==t["arm"] and r["i"]==t["i"] and int(r["i"])==len(arms[tag])
            solo,context=int(t["solo"]),int(t["context"])
            assert 0<=solo<=context<=mass[tag]-mass["old"]
            if int(r["cost"])==629:
                assert solo>0
            arms[tag].append((int(r["middle"],16),int(r["lo_probe"]),int(r["hi_probe"]),
                              int(r["cost"]),int(r["exposure"]),solo,context))
    for arm in "CWFA":
        assert len(arms[arm])==int(f["matched"])
    assert len(arms["D"])==len(arms["H"])==int(f["rescue"])
    assert len(arms["I"])==int(f["negative"])
    assert len(arms["X"])==int(f["crossable"])
    assert sum(r[3]>629 for r in arms["F"])==int(f["blind_up"])
    assert sum(r[3]>629 for r in arms["H"])==len(arms["H"])
    for d,h in zip(arms["D"],arms["H"],strict=True):
        assert d[0]==h[0] and d[2]==h[1]==h[2] and d[1]!=d[2]
    stats=Counter()
    for c,w,b,a in zip(*(arms[key] for key in "CWFA"),strict=True):
        assert c[0]==w[0]==b[0]==a[0] and c[1]!=c[2] and w[1]==w[2] and b[1]!=b[2]
        assert b[4]>=c[4] and a[4]==max(c[4],w[4])
        assert a[:6] in (c[:6],w[:6])
        assert (b[3]==629)==(b[:6]==c[:6])
        pick="C" if a[:6]==c[:6] else "W"
        best="tie" if c[5]==w[5] else "C" if c[5]>w[5] else "W"
        stats[pick,best]+=1
    write(x,"prediction.tsv","pick C_best W_best tie",[[k,stats[k,"C"],stats[k,"W"],stats[k,"tie"]] for k in "CW"])
    assert sum(n for (k,_),n in stats.items() if k=="C")==int(f["switch_to_cross"])
    assert sum(max(c[5],w[5]) for c,w in zip(arms["C"],arms["W"]))<=mass["O"]-mass["old"]
    for row in table(x/"activation.tsv"):
        k=row["arm"]
        samples=arms[k]
        one=sum(t[5] for t in samples)
        assert one==int(row["alone"])
        assert len(samples)==int(row["purchases"])
        assert sum(t[5]>0 for t in samples)==int(row["active_alone"])
        assert sum(t[6]>0 for t in samples)==int(row["active_pooled"])
        assert one+int(row["multiple"])==int(row["pooled"])==mass[k]-mass["old"]
    ranked=table(x/"ranked.tsv")
    for r in ranked[:2]:
        assert int(r["slots"])==2*len(arms["C"]) and int(r["two"])==len(arms["C"])
    assert ranked[-1]["arm"]=="E" and int(ranked[-1]["slots"])==3200000
    orphans=table(x/"orphans.tsv")
    assert len(orphans)==int(f["no_whole"])
    assert 0<sum(int(r["isolated"]) for r in orphans)<=mass["Z"]-mass["old"]


def check_factor(x):
    p=table(x/"forecast.tsv")[0]
    r=table(x/"factor.tsv")[0]
    for before,after in (("multiple","groups"),("products","products"),("undrawn","undrawn"),
                         ("compatible","neutral"),("crossable","choices")):
        assert p[before]==r[after]
    mixed=table(x/"mixed-sites.tsv")
    assert sum(int(t["blocks"])*int(t["mixed_sites"]) for t in mixed)==int(r["residual_terms"])
    assert sum(int(t["blocks"]) for t in mixed)==int(r["classes"])
    assert sum(int(t["unseen"]) for t in mixed)==int(r["undrawn"])
    assert sum(int(t["anchor_price_errors"]) for t in mixed)==int(r["anchor_price_errors"])
    rows=table(x/"reciprocal.tsv")
    assert sum(int(t["pairs"]) for t in rows)==int(r["undrawn"])
    assert sum(int(t["both_up"]) for t in rows)==int(p["both_up"])
    assert sum(int(t["compatible"]) for t in rows)==int(p["compatible"])
    last=0
    for mode in ("states","spans"):
        terms=[t for t in table(x/"domain-mixing.tsv") if t["scope"]==mode]
        assert sum(int(t["groups"]) for t in terms)==int(r["groups"])
        assert sum(int(t["products"]) for t in terms)==int(r["products"])
        assert sum(int(t["unseen"]) for t in terms)==int(r["undrawn"])
        challenging=sum(int(t["unseen"]) for t in terms if int(t["mixed_sites"])>0)
        assert challenging>=last
        last=challenging


def check_sites(x, root, e):
    examples=table(x/"mixed-examples.tsv")
    # Check that the bounded example ledger covers every residual term
    # in this acquisition before identifying its source coordinate.
    for r in table(x/"domain-mixing.tsv"):
        if int(r["mixed_sites"]):
            assert int(r["mixed_sites"])==1
            assert sum(t["scope"]==r["scope"] for t in examples)==int(r["groups"])
    obs=root/"larch3-A19-B19.eMcgLgLA/enrichment/obs.txt"
    n,width,*sequences=obs.read_text().split()
    assert len(sequences)==int(n)+1 and all(len(s)==int(width) for s in sequences)
    coordinates=[]
    for k in sorted({int(t["column"]) for t in examples}):
        column=bytes(int(row[k],16) for row in sequences)
        i,=[j for j,c in enumerate(e.columns,1) if c==column]
        coordinates.append([k,i,len(e.columns),*(column.count(mask) for mask in (1,2,4,8))])
    write(x,"coordinates.tsv","active_zero_based source_one_based width A C G T",coordinates)


def check_bins(x, prefix, mass, arms, old, target):
    rows=table(x/(prefix+"bins.tsv"))
    assert set(r["menu"] for r in rows)==set(arms)
    output=[]
    for r in rows:
        k=r["menu"]
        left,right=arms[k]
        both=target if k=="expanded" else k
        base,shared,a,b,joint=[int(r[t]) for t in ("base","shared_growth","left","right","joint")]
        assert base==old and min(shared,a,b,joint)>=0
        assert old+shared+a==mass[left] and old+shared+b==mass[right]
        assert old+shared+a+b+joint==mass[both]
        output.append([k,left,right,mass[both]-mass[right],mass[both]-mass[left]])
    write(x,prefix+"marginal.tsv","menu left right add_left add_right",output)


def check_wave(x):
    inventory=table(x/"inventory.tsv")[0]
    assert int(inventory["inputs"])==42
    assert int(inventory["paid"])==int(inventory["accepted"])+int(inventory["dormant"])
    assert int(inventory["paid"])==int(table(x/"full/batches.tsv")[0]["splits"])
    menus=table(x/"wave/menu-inputs.tsv")
    assert len(menus)==7
    assert int(menus[0]["added"])==int(inventory["accepted"])
    assert int(menus[1]["added"])==int(inventory["dormant"])
    batches={r["arm"]:r for r in table(x/"wave-selection.tsv")}
    for a,b in (("S","V"),("J","K")):
        for field in ("one","two","slots"):
            assert int(batches[a][field])==int(batches[b][field])>0
    assert int(batches["M"]["slots"])==1000000
    for i,k in enumerate("SVJKM",2):
        r=batches[k]
        if k=="J":
            assert int(r["novel"])==int(r["one"])+int(r["two"])
        if k in "SK":
            assert not int(r["novel"])
        assert int(r["slots"])==int(r["one"])+2*int(r["two"])==int(menus[i]["links"])


def chart(x, e, name, old, new, product, meters):
    values=list(map(int,(x/product).read_text().split()))
    assert values[15:18]==[old,0,new-old]
    result=json.loads((x/name/"RESULT.json").read_bytes())
    batch=table(x/name/"batches.tsv")[0]
    assert int(batch["best"])==result["score"]==629 and result["complete"] and not result["global_coverage"]
    assert new==int(batch["optimum"])==int(result["named_count"])
    sample=x/name/"restricted.pb"
    assert result["witness_sha256"]==digest(sample)
    assert measurements(sample,e.ranks,e.identity,e.columns)[0]==629
    for op in ("produce","verify"):
        m=json.loads((x/f"{name}.{op}.json").read_bytes())
        assert m["complete"]
        meters.append([name,op,new,batch["splits"],batch["joins"],batch["live_states"],
                       batch["live_rules"],m["work"],m["peak_bytes"],m["elapsed_ns"]])


def main(x, root):
    b=root/"larch3-A22-B22.UlN4aieW/enrichment/full"
    old=int(table(b/"batches.tsv")[0]["optimum"])
    mass=counts(x,"",old)
    assert mass["old"]==old
    pairing(x,mass)
    families={k:tuple(k) for k in ("CW","CF","DH","LR","CR","WR","AR")}
    families.update({k+"RE":(k,"RE") for k in "CWA"})
    families.update({"CR-versus-WR":("CR","WR"),"CRE-versus-WRE":("CRE","WRE"),
                     "crossed-and-whole":("crossed","whole"),"expanded":("controls","E")})
    check_bins(x,"",mass,families,old,"full")
    check_factor(x)
    first=mass["full"]
    check_wave(x)
    wave=counts(x,"wave-",first)
    assert wave["first"]==first
    check_bins(x,"wave-",wave,{"SV":("S","V"),"JK":("J","K"),"controls":("SV","JK"),
                               "expanded":("controls","M")},first,"wave")
    e=Experiment(root)
    check_sites(x,root,e)
    meters=[]
    chart(x,e,"full",old,first,"product.tsv",meters)
    chart(x,e,"wave",first,wave["wave"],"wave-product.tsv",meters)
    write(x,"meters.tsv","chart op count splits joins states products work bytes elapsed_ns",meters)
    files=[f.name for f in x.glob("*.tsv") if f.name not in ("meters.tsv","pins.tsv")]
    files+=["protocol.txt","lock.sha256","holdout.sha256","wave.txt","wave.sha256","adaptive.sha256"]
    for folder in ("full","wave"):
        files.extend(folder+"/"+f for f in ("batches.tsv","menu-inputs.tsv","restricted.pb","restricted.tsv"))
    files.extend("literal/"+p.name for p in (x/"literal").glob("*.pb"))
    write(x,"pins.tsv","file sha256",[(name,digest(x/name)) for name in sorted(files)])
    print("B23 ratios",first/old,wave["wave"]/first,wave["wave"]/old)


if __name__=="__main__":
    if not __debug__:
        sys.exit("assertions required")
    main(*map(Path,sys.argv[1:]))
