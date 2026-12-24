"""Rejoin the two schedules after every decision for matched prefix comparisons."""
from collections import Counter

from a19_repack import check, records
from a31_report import owner
from a32_join import MAIN
from a32_queue import ARMS, ACTIONS, CARDS

TRACE = 'arm decisions fits fit_ns tail_ns moment_ns used_upper post_upper'


def replay(root,study,limits):
    quotes = {}
    for q in records(root/'nodes.tsv',CARDS.split()):
        k = owner(q),q['route']
        check(k not in quotes,'repeated quote')
        quotes[k] = (None if q['tail']=='-' else int(q['tail']),int(q['moment']))
    for arm in ARMS:
        online = arm=='online'
        rows,active,children = {},{},{}
        paid = set()
        bill = Counter()

        def apply(k,bound):
            if k not in quotes:
                return bound,bound
            a,t = k
            ticket = *a,0,t
            check(ticket not in paid,'repeated branch')
            paid.add(ticket)
            cost = study.tickets.charges[ticket]
            bill.update({c:v for c,v in zip(('fit','tail','moment'),cost[:3],strict=True)})
            raw,moment = quotes[k]
            if raw is not None:
                bound = min(bound,raw)
            return (min(bound,moment) if online else bound),min(bound,moment)

        for a,z in study.base.items():
            if z:
                k = a,'r'
                active[k],rows[k] = apply(k,z)

        def score(totals):
            tally = Counter()
            values = dict(totals)
            for k in sorted(children,key=lambda x:-len(x[1])):
                values[k] = min(values[k],sum(values[t] for t in children[k]))
            for a,z in study.base.items():
                if z:
                    tally[a[0]] += values[a,'r']
            return sum(min(limits[n],tally[n]) for n in MAIN)

        def receipt(step):
            return arm,step,len(paid),bill['fit'],bill['tail'],bill['moment'],score(active),score(rows)

        yield receipt(0)
        for t in records(root/'actions.tsv',ACTIONS.split()):
            if t['arm']!=arm:
                continue
            a,path = owner(t),t['route']
            k = a,path
            check(active[k]==int(t['prior']) and k not in children,'missing queue parent')
            children[k] = []
            for digit,name in enumerate(('first','second')):
                if t[name]=='-':
                    continue
                q = a,path+str(digit)
                active[q],rows[q] = apply(q,int(t[name]))
                check(active[q]==int(t[name]),'new price changes recorded branch')
                children[k].append(q)
            result = receipt(len(children))
            check(int(t['total'])==result[-2],'changed live total')
            yield result
        check(paid==study.used[arm],'incomplete schedule')
        joint = study.arms[arm][1]
        check(score(rows)==sum(min(limits[n],sum(v for a,v in joint.items() if a[0]==n)) for n in MAIN),
              'late moments changed')
