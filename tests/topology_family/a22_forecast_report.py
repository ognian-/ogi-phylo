"""A22 exact d10 grades, capacity and address accounting."""
from collections import Counter
from fractions import Fraction
from pathlib import Path
import sys
from a19_repack import check, records, table
from a19_repack_branch import ledger
from a19_repack_rows import CAP
from a21_forecast_oracle import FIELDS
from a21_forecast import CONTROL, key
from a22_forecast_grade import ARMS, CASES, PROBES
from a22_forecast_reuse import Library, join
from a22_forecast_sparse import sparsify


def test_reuse():
    lib = Library(None,{})
    a,b = (1,2,3),(1,3,7)
    lib.duals["s"] = ({"numerator":str(CAP+3),"denominator":"1"},{a:2,b:3})
    check(lib.find({a}) is None, "zero margin")
    check(lib.certify({b},lib.find({b}))==(True,{b},2,1,1),"lost debit")
    lib.duals.clear()
    lib.points = {"l":{a:2,b:-1},"r":{a:-4,b:2}}
    offers = {a,b}
    result = lib.find(offers)
    check(result==("segment","l","r",Fraction(1,3)) and not lib.certify(offers,result)[0],
          "touching faces")
    lib.points["r"][b] += 1
    check(join(*lib.points.values(),offers) is None,"separated faces")
    try:
        lib.certify(offers,result)
    except AssertionError:
        pass
    else:
        raise AssertionError("incorrect interpolation accepted")


def report(run):
    test_reuse()
    wave = ledger(run.parent/"proof",12)
    parent = lambda r:int(r["parent"])
    strict = lambda r:r["strict"]=="1"
    panel = {parent(r):r for r in records(run/"panel.tsv")}
    early = {parent(r):r for r in records(run/"parent-pairs.tsv",CONTROL.split())}
    controls = {parent(r):r for r in records(run/"control.tsv",CONTROL.split())}
    addresses = {n:key(r) for n,r in controls.items()}
    active = {n for n in controls if not strict(controls[n])}
    prior = {n for n in early if strict(early[n])}
    check(len(panel)==96 and early.keys()==panel.keys() and
          controls.keys()=={n for n in panel if panel[n]["chosen"]!="-"} and
          not active & prior,"inconsistent cohorts")
    for n,r in panel.items():
        check(key(r)==key(early[n]) and (n not in controls or
              (addresses[n]==(*key(r)[:2],r["chosen"]) and wave[addresses[n]][2]==int(r["mass"]))),
              "wrong lineage")
    arms = (*ARMS,*PROBES,"union")
    cases = {(parent(r),r["method"]):r for r in records(run/"cases.tsv",CASES.split())}
    check(cases.keys()=={(n,m) for n in active for m in arms} and
          all(key(r)==addresses[n] for (n,m),r in cases.items()),"missing menu")
    won = {m:{n for n in active if strict(cases[n,m])} for m in arms}
    sparsify(run,active,won)
    stripped = lambda ns:{addresses[n] for n in ns}
    load = lambda name:{key(r) for r in records(run/name,"box piece path".split())}
    inherits = load("ancestor-excluded.tsv")
    pairs = stripped(set(controls)-active)
    excluded = load("excluded.tsv")
    check(inherits<=wave.keys() and excluded==pairs|stripped(won["union"]) and
          sum(int(panel[n]["children"]) for n in prior)==len(inherits),"incorrect exclusion ledger")
    mass = lambda keys:sum(wave[k][2] for k in keys)
    rows = []
    for m in arms:
        current = [cases[n,m] for n in active]
        totals = tuple(sum(int(r[x]) for r in current)
                       for x in ("offered","shared","dead","pair","violated"))
        reference = []
        for other in ("parent-direct","child-direct","mix4"):
            reference.extend([len(won[m]-won[other]),len(won[other]-won[m])])
        rows.append((m,len(current),*totals,len(won[m]),len({addresses[n][0] for n in won[m]}),
                     *reference,mass(stripped(won[m])),mass(stripped(active-won[m]))))
    table(run/"d10-forecast-grades.tsv",
          "arm eligible offered shared dead binary violated strict boxes vs_parent lost_parent "
          "vs_child lost_child vs_mix4 lost_mix4 excluded_mass eligible_retained_mass",rows)
    delta = [("wave12",set()),("representative-pairs",pairs),("ancestor-pairs",inherits),
             ("all-pairs",pairs|inherits)]
    delta.extend((m,pairs|inherits|stripped(won[m])) for m in arms)
    left = []
    for m,removed in delta:
        remaining = wave.keys()-removed
        left.append((m,len(removed),len(remaining),max((wave[k][3] for k in remaining),default=0),
                     mass(removed),mass(remaining)))
    table(run/"d10-forecast-retained.tsv","arm excluded retained max_cells excluded_mass mass",left)
    work = []
    for section in ("parent-pairs","control","menu"):
        models = list(records(run/f"{section}-prices.tsv",FIELDS.split()))
        counts = Counter(r["type"] for r in cases.values()) if section=="menu" else {"solve":len(models)}
        check(counts["solve"]==len(models),"work mismatch")
        totals = tuple(sum(int(r[f]) for r in models) for f in ("rounds","pivots","comparisons","new_edges"))
        work.append((section,sum(counts.values()),len(models),*totals,
                     *(counts.get(t,0) for t in ("support","point","floors","segment"))))
    table(run/"d10-forecast-work.tsv",
          "stage decisions models solves pivots comparisons new_edges support point floors segment",work)
    details = []
    for n in sorted(active):
        r = cases[n,"mix4"]
        needed = n in won["mix4"]-won["kept4"]-won["fill28"]
        details.append((n,*addresses[n],*(int(n in won[m]) for m in arms),
                        int(needed),r["paid"],r["margin"],r["scale"]))
    table(run/"d10-forecast-comparison.tsv","parent box piece path "+" ".join(arms)+
          " both_needed mix4_paid margin scale", details)
    groups = {"absent":panel.keys()-controls.keys(),"ancestor":prior,"representative":controls.keys()-active,
              "eligible":active,"both":won["mix4"]-won["kept4"]-won["fill28"],
              "new":won["mix4"]-won["parent-direct"]-won["child-direct"],
              "union_only":won["union"]-set.union(*(won[m] for m in ARMS))}
    for label,group in groups.items():
        print(label,len(group),sorted(group))
    print("inherited",len(inherits),"overlap",len(inherits & pairs),"excluded",len(excluded))


if __name__=="__main__":
    report(Path(sys.argv[1]))
