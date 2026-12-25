"""Reconcile A35 populations, joins, fixed domain addresses and paid walk limits."""
from collections import Counter
from decimal import Decimal
from math import comb
import sys
from optimal import check
from a25_records import PUB,rows,one

PREV,NOW = PUB/'A34-B34',PUB/'A35-B35'


def programs():
    fixtures=rows(NOW,"s35-positive-fixtures")
    check(len(fixtures)==len({r["id"] for r in fixtures})==2137,"fixture denominator")
    for r,z in zip(fixtures,rows(PREV,"s34-fixtures"),strict=True):
        check((r["id"],r["n"],r["score"],r["names"],r["digest"])==
              (z["id"],z["n"],z["optimum"],z["count"],z["digest"]),"changed character language")
    cases=rows(NOW,"s35-positive-large")
    check(len(cases)==54 and max(int(z["n"]) for z in cases)==1024,"wide coverage")
    for r in cases:
        check(len(r["count"])==int(r["digits"]) and int(r["probes"])>0,"wide count")
    for z in rows(NOW,"s35-positive-junctions"):
        check(z["physical"]==(z["names"] if int(z["degree"])<=6 else "0"),"wrong junction population")
    classified=Counter()
    for source in ("physical","grammar"):
        for z in rows(NOW,"s35-separator-"+source):
            check(sum(int(z[k]) for k in ("none","one","two","all"))==int(z["candidates"]),
                  "lost rule tests")
            classified.update({k:int(z[k]) for k in ("candidates","all")})
    check(classified==Counter(candidates=353587,all=266503),"support count")
    for event,n in (("arbitrary",6),("arbitrary_fixed",7)):
        z=one(NOW,"s35-separator-boundary",event=event)
        check(int(z["tips"])==n and min(int(z[k]) for k in ("xy","xz","yz"))>0,
              "wrong separator boundary")
    check(len(rows(NOW,"s35-separator-large"))==48,"large supports")


def walks():
    truth={z["region"]:z for z in rows(NOW,"u35-verification")}
    trials=rows(NOW,"u35-runs")
    check(len(truth)==84 and len(trials)==len({(z["region"],z["arm"]) for z in trials})==636,"walk coverage")
    for key,label in truth.items():
        subset=[z for z in trials if z["region"]==key]
        check(len(subset)==int(label["runs"]) and sum(int(z["complete"]) for z in subset)==int(label["complete"])
              and sum(int(z["proven"]) for z in subset)==int(label["proven"]),"verification coverage")
        for z in subset:
            check(z["group"]==label["group"] and int(z["floor"])<=int(label["optimum"])<=int(z["score"])
                  and int(z["spent"])<=216*int(z["quota"]) and int(z["extra"])<=18*int(z["quota"]),
                  "unpaid transaction")
            if z["proven"]=="1":
                check(z["score"]==label["optimum"],"unsupported price")
            check(int(z["count"])==int(z["complete"])*int(label["count"]),"unsupported mass")
    old={z["source"] for j in (32,33,34) for z in rows(PUB/f"A{j}-B{j}",f"u{j}-conditions")}
    donors=[z["source"] for z in rows(NOW,"u35-conditions")]
    check(len(donors)==len(set(donors))==12 and not set(donors)&old,"donor overlap")
    nine={(z["group"],z["region"]) for z in trials if z["depth"]=="9"}
    projections=rows(NOW,"u35-ninth")
    for group,key in nine:
        masks={int(v["mask"]) for v in projections if v["group"]==group and v["region"]==key}
        check(len(masks)==comb(13,9) and all(0<m<8192 and m.bit_count()==9 for m in masks),"ninth rows")
    check(len(nine)==3 and len(projections)==3*comb(13,9),"projection population")
    small=rows(NOW,"u35-census")
    check(len(small)==72,"missing small tests")
    for event in ("seed","budget","certify","clade","rule","synergy"):
        tests=[z for z in small if z["test"]==event]
        successes={(z["n"],z["width"]) for z in tests if int(z["failures"])}
        examples={(z["n"],z["width"]) for z in rows(NOW,"u35-first") if z["test"]==event}
        check(len(tests)==12 and examples==successes and examples,"first cases")
        for z in tests:
            n,w=int(z["n"]),int(z["width"])
            check(comb((1<<n)-n-2+w-1,w)==int(z["alignments"]) and
                  int(z["alignments"])*int(z["starts"])==int(z["cases"]),"incorrect box")
    check(len(rows(NOW,"u35-time-history"))==8 and len(rows(NOW,"u35-minima"))==8,"payment histories")
    chronology=rows(NOW,"u35-time-box")
    check(len(chronology)==12 and sum(int(z["offers"]) for z in chronology)==548833622160 and
          sum(int(z["successful"]) for z in chronology)==92697610620,"temporal census")
    for z in rows(NOW,"u35-time-census"):
        r=one(NOW,"u35-time-box",n=z["n"],width=z["width"])
        check(all(r[k]==v for k,v in z.items()),"literal offer counts")
    spr=rows(NOW,"u35-spr")
    check(len(spr)==24 and [(z["n"],z["width"],z["unique"]) for z in spr if int(z["trapped"])]
          ==[("6","5","1440")],"SPR barrier")
    filtered=rows(NOW,"u35-filter-controls")
    totals=Counter(z["arm"] for z in filtered if z["after"]=="1")
    check(len(filtered)==252 and totals==Counter(select=83,follow=84,restart=84),"filter census")
    for z in filtered:
        rows_built,queries,offered,excluded,inserts,columns,lookups,steps=(
            int(z[k]) for k in "rows probes offered excluded inserts columns lookups steps".split())
        check(4*queries<=offered<=64*queries and 0<=excluded<=offered and
              rows_built<=inserts<=64*rows_built and queries<=columns<=16*queries and
              columns<=lookups<=4*columns and columns<=steps<=16*columns,"invalid filter work")
    check(sum(int(z["names"]) for z in rows(NOW,"u35-band"))==2107,"plateau coverage")


def payments():
    pairs=rows(NOW,"u35-refill")
    offers={z["state"]:z for z in rows(NOW,"u35-quotes")}
    changes=Counter()
    seen=set()
    for z in pairs:
        for side in ("left","right"):
            key=f'T35/{z["trial"]}/grant3/{z[side]}'
            seen.add(key)
            check(all(offers[key][k]==z[side+"_"+v] for k,v in
                      zip(("mask","need","score","count"),("mask","need","price","count"),strict=True)),
                  "unmatched post-grant quote")
        check(z["left_price"]==z["right_price"] and
              int(z["left_need"])<=int(z["lower"])<=int(z["higher"]) and
              int(z["right_need"])<=int(z["higher"]),"price or capacity changed")
        ratio=Decimal(z["right_count"])/Decimal(z["left_count"])
        changes[z["lower"]!=z["higher"],ratio]+=1
    check(seen==offers.keys() and len(seen)==86 and
          changes=={(False,1):24,(True,1):1,(True,Decimal("1.5")):1,(True,2):31},
          "changed paired count evidence")


def upper(name,columns,previous,prior,current,n):
    def indexed(src):
        out = {}
        for r in rows(src,name):
            if r['box']=='all':
                continue
            k = tuple(int(r[f]) for f in columns)
            check(k not in out,'repeated counting class')
            out[k] = r
        return out
    old,new = indexed(PREV),indexed(NOW)
    check(old.keys()==new.keys() and len(old)==n,'wrong population')
    for k,r in new.items():
        check(int(old[k][previous])==int(r[prior])>=int(r[current])>=0,'wrong class budget')
    return sum(int(r[prior]) for r in new.values()),sum(int(r[current]) for r in new.values())


def compare():
    old = rows(PREV,'scores')
    check(old==rows(NOW,'scores') and [r['case'] for r in old]==[f'd{i}' for i in range(1,11)],
          'changed score baseline')
    scores = {}
    for r in old:
        lo,hi = int(r['lower']),int(r['tree'])
        check(hi-lo==int(r['gap'])>=0,'wrong score interval')
        scores[r['case']] = lo,hi
    check((scores['d2'],scores['d6'],scores['d10'])==((493,493),(853,853),(628,629)),
          'wrong counting scope')
    d2 = upper('d2-upper',['box'],'best','A34','best',97)
    check(d2==tuple(int(one(d,'d2-upper',box='all')['best']) for d in (PREV,NOW)),'d2 total')
    yield 'd2',493,'optimal_upper',*d2
    d6 = upper('d6-ledgers',['box','class'],'joint','previous','joint',552)
    check(d6==tuple(int(one(d,'d6-final')['joint']) for d in (PREV,NOW)),'d6 total')
    yield 'd6',853,'optimal_upper',*d6

    start = int(one(PREV,'frontier',case='d10',population='candidate_upper')['current'])
    trace = rows(NOW,'d10-stages')
    baseline = int(trace[0]['target_total'])
    levels = [int(x['effective']) for x in trace]
    check(levels[0]==start and levels==sorted(levels,reverse=True) and levels[-1]>0,
          'changed or nonmonotone global upper')
    check(all(int(x['effective'])-int(x['target_total'])==start-baseline for x in trace),
          'outside parents changed')
    yield 'd10',628,'candidate_upper',start,levels[-1]

    anchor = int(one(PREV,'b34-enrich-result',phase='direct',score='629')['total'])
    new = one(NOW,'b35-enrich-result',phase='direct',score='629')
    check(anchor==int(new['common']) and int(new['lost'])==0 and
          anchor+int(new['new'])==int(new['total']),'named winner overlap')
    yield 'd10',629,'constructed_lower',anchor,int(new['total'])

    two = [int(one(src,'d10-distance-coverage',score='629',strict_at_radius_two='0')['trees'])
           for src in (PREV,NOW)]
    coverage = one(NOW,'d10-distance-coverage')
    check(two[-1]==anchor and two[0]==int(coverage['previous']) and
          two[0]+int(coverage['additional'])==anchor,'two-NNI anchor')
    yield 'd10',629,'safe_starts_2',*two
    u = one(NOW,'d10-distance-union',score='629',strict_at_radius_three='0')
    before,after = int(u['previous']),int(u['trees'])
    check(0<int(u['old_replaced'])<before and
          int(u['final'])-int(u['old_replaced'])==int(u['additional']),'overlapping graft gains')
    check(int(one(PREV,'d10-distance-union')['trees'])==before and
          before+int(u['additional'])==after==int(u['common_B33'])+int(u['new_since_B33'])
          and int(u['common_B33'])<=two[0] and after+int(u['uncertified_at_three'])==anchor,'RF union')
    yield 'd10',629,'safe_starts_3',before,after


def addresses(root,src):
    """Match every parent and surviving signed term across successive proof and walk ledgers."""
    def indexed(folder):
        panel = rows(folder,'limits')
        out = {(r['rank'],r['box'],r['piece'],r['path']):int(r['effective']) for r in panel}
        check(len(out)==len(panel)==2092,'wrong global denominator')
        return out

    def physical(folder,keep):
        output = [tuple(r[f] for f in ('rank','box','piece','parent','path','arithmetic'))
                  for r in rows(folder,'domains') if r['rank'] in keep]
        check(len(output)==len(set(output)) and {r[0] for r in output}==keep,'lost signed domain')
        return sorted(output)

    old = root/'larch3-A34-B34.5CDG4dw9/proof'
    folder,prefix = src,'d10-'
    previous, current = indexed(old), indexed(folder)
    check(previous.keys()==current.keys(),'replaced signed parent')
    for r in rows(folder,'limits'):
        key = tuple(r[k] for k in ('rank','box','piece','path'))
        check(previous[key]==int(r['incoming'])>=current[key]>=0,'invalid incoming limit')
    surviving = {k[0] for k,v in current.items() if v}
    check(physical(old,surviving)==physical(folder,surviving),'changed domain address')
    steps = rows(NOW,prefix+'stages')
    check(steps==rows(folder,prefix+'stages') and sum(previous.values())==int(steps[0]['effective'])
          and sum(current.values())==int(steps[-1]['effective']),'unreconciled parent limits')



def run():
    programs()
    walks()
    payments()
    report = ['case\tscore\tpopulation\tprevious\tcurrent\tfactor']
    for case,score,kind,before,after in compare():
        a,b = (before,after) if kind.endswith('_upper') else (after,before)
        check(a>=b>0,'nonpositive count or regression')
        report.append('\t'.join(map(str,(case,score,kind,before,after,format(Decimal(a)/b,'.8f')))))
    data = ('\n'.join(report)+'\n').encode()
    if len(sys.argv)==4 and sys.argv[1]=='--check':
        from pathlib import Path
        addresses(Path(sys.argv[2]),Path(sys.argv[3]))
        check((NOW/'frontier.tsv').read_bytes()==data,'changed population ledger')
    else:
        check(not sys.argv[1:],'expected --check RESULTS_ROOT PROOF or no argument')
        sys.stdout.buffer.write(data)


if __name__=='__main__':
    run()
