"""Smallest failure of treating current production ownership as fungible."""
from argparse import ArgumentParser
from itertools import combinations
from pathlib import Path
from campaign import table
from optimal import check
from u29_region import encode, productions
from u35_census import Panel, alignment, text


def rules(rs):
    return ",".join(f"{p}/{l}/{r}" for p,l,r in sorted(rs)) or "-"


def run(out):
    stats = []
    events = []
    histories = []
    for n in (3,4):
        panel = Panel(n)
        trees = panel.full
        req = [set(productions(t)) for t in trees]
        def family(g):
            return [i for i,f in enumerate(req) if f<=g]
        for width in range(1,2 if n==4 else 5):
            masks,prices,_ = panel.inputs(width)
            pairs = eligible = tested = good = 0
            for b in range(len(trees)):
                initial = req[b]
                for x,y in combinations((i for i in range(len(trees)) if i!=b),2):
                    pairs += 1
                    active = initial|req[x]|req[y]
                    pay = (active-initial-req[x],active-initial-req[y])
                    slots = len(pay[0])
                    if not slots or slots!=len(pay[1]):
                        continue
                    eligible += 1
                    names = family(active)
                    for idx,(cols,score) in enumerate(zip(masks,prices,strict=True)):
                        current = min(score[names])
                        winners = [i for i in names if score[i]==current]
                        if current==min(score):
                            continue
                        for witness in winners:
                            held = tuple(p-req[witness] for p in pay)
                            room = tuple(slots-len(p) for p in held)
                            if room[0]==room[1]:
                                continue
                            for q in range(len(trees)):
                                needed = req[q]-active
                                if not min(room)<len(needed)<=max(room):
                                    continue
                                tested += 1
                                new = family(active|needed)
                                best = min(score[new])
                                if current<=best or any(min(score[family(active|(needed-{k}))])<current
                                                       for k in needed):
                                    continue
                                good += 1
                                key = idx,b,x,y,witness,q
                                if events and key>=prior:
                                    continue
                                prior = key
                                bank = (active|needed)-initial
                                events = [(n,width,text(cols),"A"*width,",".join(alignment(n,cols)),
                                           *(encode(trees[i]) for i in (b,x,y,witness,q)),
                                           slots,rules(bank),rules(active),rules(needed),
                                           current,len(winners),best,int(sum(score[new]==best)),min(score))]
                                histories = []
                                for side,(a,z) in enumerate(((x,y),(y,x))):
                                    free = initial|req[a]
                                    check(free|pay[side]==active and pay[side]<=bank,"missing payment")
                                    after = held[side]
                                    allowed = len(needed)<=room[side]
                                    for stage,g,p in (("grant",free,set()),("buy",active,pay[side]),
                                                      ("release",active,after),
                                                      ("offer",active|needed if allowed else active,
                                                       after|needed if allowed else after)):
                                        state = family(g)
                                        value = min(score[state])
                                        check(p<=bank and p<=g and len(p)<=slots,"payment overflow")
                                        histories.append((side,stage,rules(g),rules(p),slots-len(p),
                                                          len(state),value,int(sum(score[state]==value)),
                                                          int(allowed) if stage=="offer" else "-"))
            stats.append((n,width,len(masks),pairs,eligible,tested,good))
    check(events and len(histories)==8 and stats[-1][-1]>0 and not any(s[-1] for s in stats[:-1]),
          "unexpected minimum")
    table(out/"u35-time-census.tsv","n width alignments donor_pairs equal_paid offers successful",stats)
    table(out/"u35-time-example.tsv","n width masks ua tips start x y donor request slots bank active needed "
          "score count after after_count optimum",events)
    table(out/"u35-time-history.tsv","side stage grammar payments room names score winners accepted",histories)


if __name__=="__main__":
    p=ArgumentParser(description=__doc__)
    p.add_argument("folder",type=Path)
    run(p.parse_args().folder)
