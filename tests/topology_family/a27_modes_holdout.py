"""Post-study sensitivity. Omit physical signings previously priced at A25 as well as A26."""
from argparse import ArgumentParser
from collections import Counter,defaultdict
from fractions import Fraction
from pathlib import Path
from a19_repack import check,pin,records,table
from a19_repack_branch import ledger
from a20_separate import UNIT
from a25_modes_base import BASE,A24
from a26_modes_base import A25
from a27_modes_base import A26,COHORT
from a27_modes import DETAIL,FORECAST


def sensitivity(src,data,out):
    pub = Path(__file__).resolve().parents[2]/"publication"/"A27-B27"
    for manifest in ("seal","report"):
        for line in (pub/f"d10-modes-{manifest}.sha256").read_text().splitlines():
            code,name = line.split()
            if name in ("cohort.tsv","forecast.tsv","trajectory.tsv"):
                pin(src/name,code)
    def panel(root,wave,records_path,fields,leaf_hash,base_hash=None):
        pin(root/f"leaves-{wave}.tsv",leaf_hash)
        if base_hash:
            pin(records_path,base_hash)
        entries = ledger(root,wave)
        return {int(t["rank"]):entries[int(t["box"]),int(t["piece"]),t["path"]][:2]
                for t in records(records_path,fields.split()) if int(t.get("primary",1))}
    current = panel(data/A26/"proof"/"refresh",19,src/"cohort.tsv",COHORT,
                    "2f4738b1686a1079c0ce30cb2620e0453003c78abdb232e2b15e9f8ba92e1bc5")
    older = set(panel(data/A24/"proof",16,data/A25/"modes"/"base.tsv",BASE,
                      "7a6c13cc8b935a77dbd7e5d726aa08985296e38aef0bebcf6fb375ad0ac1dffe",
                      "c334957afcf2bf42c2cb8c1dea8e9b7ced1cbac0d560aebff0cec1c8d405378e").values())
    previous = set(panel(data/A25/"proof",17,data/A26/"modes"/"base.tsv",BASE,
                        "7cfe643238cd500ee5da8eeebca0061d246b98e1cdccf12d961c77827b00ba21",
                        "5c8b3728537f672eda32264e4bfc38ee316f1f2b76cbf3a9632141549003aad1").values())
    check(len(set(current.values())-previous)==len(current)==96,"repeated physical signing")
    rows = list(records(src/"forecast.tsv",FORECAST.split()))
    work = list(records(src/"trajectory.tsv",DETAIL.split()))
    summary = []
    for group in ("absent","present"):
        ids = {n for n,k in current.items() if (k in older)==(group=="present")}
        active = {int(r["rank"]) for r in work if r["arm"]=="append"} & ids
        for t in (6,12):
            stats,loss = defaultdict(Counter),defaultdict(Counter)
            for r in rows:
                n,m = int(r["rank"]),r["predictor"]
                if n not in ids or int(r["step"])>t:
                    continue
                stats[m]["at_risk"] += 1
                if int(r["arrivals"]):
                    stats[m][n] += 1
                    stats[m]["events"] += 1
                    loss[m][n] += int(r["regret"])
                    for k in ("top1","top8","regret"):
                        stats[m][k] += int(r[k])
            for m in ("margin","temporal","site"):
                a,b,r = loss[m],loss["margin"],stats[m]
                macro = sum(Fraction(v,r[n]) for n,v in a.items())/UNIT/len(a)
                strict = [sum(int(v["strict"]) for v in work if v["arm"]==arm and
                              int(v["rank"]) in active and int(v["bought"])<=t)
                          for arm in ("append","margin","temporal")]
                summary.append((group,len(ids),len(active),t,m,r["at_risk"],r["events"],r["top1"],r["top8"],
                                f'{r["regret"]/UNIT/r["events"]:.10g}',len(a),f'{float(macro):.10g}',
                                sum(v<b[n] for n,v in a.items()),sum(v>b[n] for n,v in a.items()),*strict))
    table(out/"d10-modes-holdout.tsv","A25 panel active limit predictor at_risk arrivals top1 top8 "
          "mean_regret addresses mean_by_address wins losses append_strict margin_strict temporal_strict",summary)


if __name__=="__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("run",type=Path)
    p.add_argument("data",type=Path)
    p.add_argument("output",type=Path)
    a = p.parse_args()
    sensitivity(a.run,a.data,a.output)
