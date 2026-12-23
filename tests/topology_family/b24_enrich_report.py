"""Reconcile the shared price inventory and every named-policy control."""
import csv
import json
from pathlib import Path
import sys
from a15_founder import Experiment
from b17_rectangles import digest
from b18_rectangles import table
from signals import measurements


def write(x,file,fields,rows):
    with (x/file).open("w") as stream:
        writer=csv.writer(stream,delimiter="\t",lineterminator="\n")
        writer.writerow(fields.split())
        writer.writerows(rows)


def integer(r):
    return {k:int(v) for k,v in r.items()}


def validate_pricing(x,root,e):
    inventory=integer(table(x/"inventory.tsv")[0])
    assert inventory["inputs"]==7 and inventory["paid"]==11460115
    assert inventory["accepted"]+inventory["dormant"]==inventory["paid"]
    workspace=integer(table(x/"workspace.tsv")[0])
    eligible=offers=0
    for history in ("fresh","stale"):
        prices=[integer(r) for r in table(x/(history+"-prices.tsv"))]
        assert sum(t["draws"] for t in prices)==8000000
        assert min(t["price"] for t in prices)==629
        offers+=sum(t["draws"] for t in prices if t["fresh"])
        count=sum(t["draws"] for t in prices if t["price"]==629 and t["fresh"])
        assert count==workspace["stale" if history=="stale" else "refreshed"]
        eligible+=count
    assert offers==workspace["offers"] and eligible==workspace["intact_eligible"]
    prices=[integer(r) for r in table(x/"pricing.tsv")]
    mixed=[integer(r) for r in table(x/"mixing.tsv")]
    sites=[integer(r) for r in table(x/"residual.tsv")]
    for summary in prices:
        k=summary["scope"]
        rows=[r for r in mixed if r["scope"]==k]
        markers=[r for r in sites if r["scope"]==k]
        assert sum(r["groups"] for r in rows)==summary["matrices"]
        for field in ("products","unseen","blocks","neutral"):
            assert sum(r[field] for r in rows)==summary[field]
        assert summary["unseen"]+summary["observed"]==summary["products"]
        assert summary["winners"]<=summary["neutral"]<=summary["unseen"]
        assert summary["direct_checks"]>=summary["blocks"]
        assert sum(r["groups"] for r in markers)==sum(r["mixed_sites"]*r["groups"] for r in rows)
        assert sum(r["mixed_sites"]*r["blocks"] for r in rows)==summary["terms"]
    assert sum(r["winners"] for r in prices)==workspace["compatible_crosses"]
    data=(root/"larch3-A19-B19.eMcgLgLA/enrichment/obs.txt").read_text().split()
    n,width=map(int,data[:2])
    columns=[(j,c) for j,c in enumerate(e.columns,1) if len(set(c))>1]
    assert len(columns)==width and n==e.n
    for k,(j,col) in enumerate(columns):
        assert bytes(int(row[k],16) for row in data[2:])==col
    ids=sorted({t["column"] for t in sites}|{26})
    assert columns[26][0]==57
    witnesses=table(x/"exceptions.tsv")
    assert len({r["middle"] for r in witnesses})==len(witnesses)==sum(
        r["groups"] for r in sites if r["scope"]==0 and r["column"]==134)
    assert columns[134][0]==372
    for r in witnesses:
        assert r["complete_unseen_rectangle"]=="1" and r["active_column"]=="134"
        a,b,c,d=(int(r[k]) for k in ("x0","x1","y0","y1"))
        delta=int(not(a&c))+int(not(b&d))-int(not(a&d))-int(not(b&c))
        assert delta==int(r["delta"])!=0
    write(x,"coordinates.tsv","active_zero_based source_one_based A C G T",
          [[k,columns[k][0],*(columns[k][1].count(v) for v in (1,2,4,8))] for k in ids])
    return inventory,workspace


def controls(x,old,new,batch,workspace):
    owner=[integer(t) for t in table(x/"ownership.tsv")]
    assert sum(r["paid"] for r in owner)==workspace["unique"]
    ranks={r["arm"]:r for r in table(x/"selection.tsv")}
    assert "".join(ranks)=="SVLGPCFMXE"
    for j,(k,r) in enumerate(ranks.items()):
        paid=sum(t["paid"] for t in owner if t["policies"]&(1<<j))
        assert paid==int(r["slots"])==int(r["one"])+2*int(r["two"])
        assert int(r["uphill_result"])==0 or k=="F"
    assert sum(int(r["slots"]) for r in ranks.values())==workspace["slots"]
    tails={int(ranks[k]["two"]) for k in "PCFM"}
    assert len(tails)==1 and 0<next(iter(tails))<=8192
    checks=integer(table(x/"checks.tsv")[0])
    assert tails=={checks[k] for k in "CFM"}
    assert all(int(ranks[k]["one"])==0 for k in "PCFM")
    assert len({int(ranks[k]["one"]) for k in "SVLG"})==1
    mass={}
    slots={}
    for r in table(x/"counts.tsv"):
        k=r["arm"]
        assert k not in mass
        mask=int(r["mask"])
        assert r["states"]==batch["live_states"] and r["products"]==batch["live_rules"]
        for key in ("paid","active"):
            assert int(r[key])==sum(t[key] for t in owner if t["policies"]&mask)
        slots[k]=int(r["paid"])
        mass[k]=int(r["count"])
        assert old<=mass[k]<=new and int(r["gain"])==mass[k]-old
    assert len({slots[k] for k in "SVLPCFM"})==1
    assert mass["old"]==old and mass["full"]==new
    for r in table(x/"bins.tsv"):
        a,b,joint,common=map(int,[r["left"],r["right"],r["joint"],r["shared_growth"]])
        assert min(a,b,joint,common)>=0
        assert mass[r["left_name"]]==old+a+common and mass[r["right_name"]]==old+b+common
        assert int(r["add_left"])==joint+a and int(r["add_right"])==joint+b
        key={"extension":"full","P-in-market":"P","C-in-market":"C","M-in-market":"M"}.get(r["menu"],r["menu"])
        assert mass[key]==old+a+b+joint+common
    increments=[]
    for arm in "PCFM":
        gain=mass[arm]-mass["G"]
        solo=mass[arm+"-tail"]-old
        assert gain>=solo
        increments.append([arm,slots[arm]-slots["G"],gain,solo,gain-solo])
    write(x,"marginal.tsv","arm slots add_to_stem alone joint",increments)
    return mass


def ledger(x,root,workspace,batch,meters):
    p=[integer(t) for t in table(x/"pricing.tsv")]
    basis=root/"larch3-A23-B23.7YViPMG3/enrichment/wave/batches.tsv"
    products=int(table(basis)[0]["live_rules"])
    def total(k):
        return sum(t[k] for t in p)
    endpoints=total("lower")+total("upper")
    charged=[
        ("draws",16000000),
        ("draw_fitch_joins",6*16000000),
        ("inside_outside_domain_cells",3*312*products),
        ("physical_endpoints",endpoints),
        ("anchor_joins",endpoints+total("matrices")),
        ("price_blocks",total("blocks")),
        ("correcting_terms",total("terms")),
        ("partner_membership_tests",total("probes")),
        ("exposures",total("exposures")),
        ("direct_price_checks",total("direct_checks")),
        ("neutral_intact_offers",workspace["intact_eligible"]),
        ("compatible_crosses",workspace["compatible_crosses"]),
        ("licensed_union",workspace["unique"]),
        ("native_build",meters[0][-3]),
        ("native_replay",meters[1][-3]),
    ]
    rows=[["common",k,n] for k,n in charged]
    for arm in "SVLPCFM":
        rows.extend([[arm,"states",batch["live_states"]],[arm,"multiply_adds",batch["live_rules"]]])
    write(x,"work.tsv","scope counter value",rows)


def run(x,root):
    e=Experiment(root)
    inventory,workspace=validate_pricing(x,root,e)
    old=int(table(root/"larch3-A23-B23.7YViPMG3/enrichment/wave/batches.tsv")[0]["optimum"])
    result=json.loads((x/"full/RESULT.json").read_bytes())
    batch=table(x/"full/batches.tsv")[0]
    assert result["complete"] and not result["global_coverage"] and result["score"]==int(batch["best"])==629
    new=int(result["named_count"])
    assert new==int(batch["optimum"])>old
    sample=x/"full/restricted.pb"
    assert digest(sample)==result["witness_sha256"]
    assert measurements(sample,e.ranks,e.identity,e.columns)[0]==629
    product=list(map(int,(x/"product.tsv").read_text().split()))
    assert product[15:18]==[old,0,new-old]
    rows=table(x/"full/menu-inputs.tsv")
    assert len(rows)==3
    assert int(rows[0]["added"])==inventory["accepted"]
    assert int(rows[1]["added"])==inventory["dormant"]
    assert int(rows[2]["added"])==int(rows[2]["links"])==workspace["unique"]
    assert int(batch["splits"])==inventory["paid"]+workspace["unique"]
    controls(x,old,new,batch,workspace)
    meters=[]
    for op in ("produce","verify"):
        m=json.loads((x/f"full.{op}.json").read_bytes())
        assert m["complete"]
        meters.append([op,new,batch["splits"],batch["joins"],batch["live_states"],
                       batch["live_rules"],m["work"],m["peak_bytes"],m["elapsed_ns"]])
    write(x,"meters.tsv","op count splits joins states products work bytes elapsed_ns",meters)
    ledger(x,root,workspace,batch,meters)
    files=[f.name for f in x.glob("*.tsv") if f.name not in ("meters.tsv","pins.tsv")]
    files+=["protocol.txt","lock.sha256","holdout.sha256","full/batches.tsv","full/menu-inputs.tsv",
            "full/restricted.tsv","full/restricted.pb"]
    files.extend("literal/"+p.name for p in (x/"literal").glob("*.pb"))
    write(x,"pins.tsv","file sha256",[(name,digest(x/name)) for name in sorted(files)])
    print("B24",new,new/old)


if __name__=="__main__":
    if not __debug__:
        sys.exit("assertions required")
    run(*map(Path,sys.argv[1:]))
