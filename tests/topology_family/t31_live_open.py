"""Freeze T31 prices, randomized order, samples and choices before physical grants."""
from pathlib import Path
from unittest.mock import patch

from a15_founder import check
from t20_menu import encode
from t29_live_open import save
from t31_forecast import LANES, REPLICATES, METHODS, openings, order, screen, decisions
import t30_live_open as previous
import t31_founders as founders

HERE = Path(__file__).resolve().parent
TABLES = HERE.parents[1] / 'publication/A31-B31'
GROUPS = founders.GROUPS
FILES = ('t31-live-groups.tsv','t31-forecast-offers.tsv','t31-forecast-choices.tsv',
         't31-forecast-signatures.tsv')
TIMES = 't31-forecast-measured.tsv'


def before(root, live, g, lane):
    with patch.object(previous,'founders',founders):
        return previous.before(root,live,g,lane)


def freeze(root, live, dest):
    frames, offers, selected, signatures, times = [], [], [], [], []
    for g in range(GROUPS):
        for lane in range(LANES):
            e, menu, bank, held, job, ancestry = before(root,live,g,lane)
            surface, pair = openings(e,menu,bank)
            grammar = sum(int(job[k]) for k in ('chart','quotes','screen','probe'))
            frames.append(dict(group=g, lane=lane, start=founders.START+4*g, score=job['price'],
                               count=job['count'], pending=len(held), extras=len(surface.flags),
                               supported=len(surface.useful), offers=len(pair), quote=surface.tariff(),
                               base_tbr=job['tbr'], base_profile=job['profile'], base_grammar=grammar,
                               key=job['key'], ancestry=ancestry))
            for rep in range(REPLICATES):
                rows, by, timer = screen(e,g,lane,rep,menu,surface,pair)
                common = dict(group=g,lane=lane,replicate=rep,
                              stream='shared' if rep < 2 else 'independent',
                              reversed=order(g,lane,rep))
                dw,dc,fw,fc,pw,pc = timer
                times.append(dict(**common,wall_ns=dw,cpu_ns=dc,full_wall=fw,full_cpu=fc,
                                  paired_wall=pw,paired_cpu=pc))
                signatures.append(dict(**common,offers=len(pair),**by))
                for i,q in enumerate(rows):
                    mask = pair[0 if q['origin']=='low' else 1]
                    p,n = surface.value(mask)
                    q.update(name='ab'[i],mask=format(mask,'x'),price=p,count=n,size=mask.bit_count(),
                             rights=encode(surface.decode(mask)) or '-')
                vote = {r['method']:r for r in decisions(g,lane,rep,rows,by)}
                check(vote['veto']['selected'] == vote['full']['selected'], 'inconsistent veto')
                selected.extend(vote.values())
                for q in rows:
                    offers.append(dict(**common,**q,selected=int(vote['veto']['selected']==q['name'])))
            print('T31 frozen',g,lane,len(pair),flush=True)
    for name, items in zip(FILES,(frames,offers,selected,signatures),strict=True):
        save(dest / name,items)
    if live == dest:
        save(dest / TIMES,times)
