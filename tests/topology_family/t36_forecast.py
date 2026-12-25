"""Seal return and purchase quotes before native reissue of the four files."""
from collections import defaultdict
from pathlib import Path
import sys
from a15_founder import Experiment,check
from a15_founder_native import read
from t20_menu import encode,decode
from t28_founders import HERE,manifest,seal
from t28_live_open import Surface,words
from t29_live_open import save
from t33_audit import scope
from t34_sets import Queries
from t35_signal import inventory
from t35_rule import ARCHIVE
from u30_payments import digest,masks,room

CONSTANT = ARCHIVE[3]
METHODS = ('first','constant','immediate','refill','conditional','short','whole','all-refills','no-buy')


def score(row,after=False):
    prefix = 'new_' if after else ''
    p,n,k = (int(row[prefix+z]) for z in ('price','count','room'))
    return (p,-n,-k)


def choose(group,access,mode):
    """No receipt for any live file is available here."""
    check(len(group)==4 and {r['entry'] for r in group}==set(ARCHIVE),'missing forecast')
    frame = [v for v in group if access=='full' or v['entry']!=CONSTANT]
    reads = 4
    if mode=='constant':
        candidate = next((v for v in frame if v['entry']==CONSTANT),None)
        return (int(candidate['ordinal']) if candidate else 0),reads+(int(candidate['gate']) if candidate else 0),0
    if mode=='first':
        return int(frame[0]['ordinal']),reads+int(frame[0]['gate']),0
    if mode in ('whole','all-refills'):
        return 0,reads+sum(int(v['gate']) for v in frame),0
    reads += sum(int(v['fee']) for v in frame)
    pool = frame
    if mode=='conditional':
        reads += len(frame)
    if mode=='short':
        # Two successive minima with the same stable comparison.
        reads += 3*(2*len(frame)-3)
        pool = sorted(frame,key=score)[:2]
    refill = (mode in ('refill','short') or
              (mode=='conditional' and any(int(v['room']) for v in frame)))
    if refill:
        reads += sum(int(v['tariff']) for v in pool)
    reads += 3*(len(pool)-1)
    pick = min(pool,key=lambda v:score(v,refill))
    return int(pick['ordinal']),reads,len(pool) if refill else 0


def forecast(root,source,dest):
    old = source/'live'
    items = inventory(root)
    flags = defaultdict(lambda:defaultdict(dict))
    for z in read(old/'rights.tsv'):
        name, = decode(z['production'])
        flags[scope(z)][z['kind']][name] = int(z['bit'],16)
    banks = {scope(z):decode(z['productions']) for z in read(old/'banks.tsv')}
    menus = {(scope(z),z['grammar']):decode(z['names']) for z in read(old/'menus.tsv')}
    states = {z['state']:z for z in read(old/'states.tsv') if z['stage']=='repair'}
    quotes = []
    calls = {}
    e = Experiment(root)
    solve = Queries(root)
    width = 3*words(e)
    for r in read(old/'t35-early.tsv'):
        oldstate = states[r['parent']]
        key = scope(oldstate)
        menu = menus[key,oldstate['grammar']]
        flag = flags[key]['optional']
        held = masks(flag,oldstate['held'])
        due = masks(flags[key]['inherited'],oldstate['inherited'])
        check(oldstate['version']==r['version']==digest(digest(encode(menu)),digest(encode(held),encode(due)),
              digest(encode(banks[key]))),'wrong receiving version')
        historical = items[r['entry']].grant
        observed = menu|historical
        available = held-historical
        owed = due-historical
        slots = room(available,owed)
        price,count,joins = solve(observed)
        fee = int(r['gate'])+width*(len(historical)+len(held)+len(due)+len(observed))
        fee += joins*len(e.columns)+4
        # Always charge even when a previous computation can be reused.
        token = key,observed,slots
        if token not in calls:
            s = Surface(e,observed,banks[key],flag,slots)
            chosen = s.fix()
            new = s.decode(chosen)
            check(s.value(0)==(price,count) and new<=banks[key]-observed,'not a licensed quote')
            calls[token] = new,s.value(chosen),s.tariff()
        new,(q,n),cost = calls[token]
        check(len(new)<=slots,'overdraft')
        rec = {k:r[k] for k in ('trial','parent','version','ordinal','entry','gate')}
        quotes.append(dict(**rec,price=price,count=count,room=slots,fee=fee,
                      grammar=digest(encode(observed)),payment=digest(encode(available),encode(owed)),
                      new_price=q,new_count=n,new_room=slots-len(new),
                      new_grammar=digest(encode(observed|new)),
                      new_payment=digest(encode(available|new),encode(owed)),
                      buy=format(sum(flag[k] for k in new),'x'),tariff=cost))
    check(len(quotes)==320 and len(states)==80,'incomplete early forecasts')
    decisions = []
    for j in range(0,len(quotes),4):
        group = quotes[j:j+4]
        check(len({z['trial'] for z in group})==1,'wrong shuffled group')
        for access in ('full','remove'):
            for method in METHODS:
                ordinal,bill,n = choose(group,access,method)
                decisions.append(dict(trial=group[0]['trial'],access=access,mode=method,ordinal=ordinal,
                                      bill=bill,quoted=n))
    save(dest/'quotes.tsv',quotes)
    save(dest/'decisions.tsv',decisions)


def receipt(folder,source):
    return manifest(HERE,['t36_forecast.py'])+manifest(source,['live/raw.sha256'])+manifest(
        folder,['quotes.tsv','decisions.tsv'])


def freeze(root,source):
    check(not (source/'extension').exists(),'quotes must precede all archive visits')
    folder = source/'forecast'
    folder.mkdir()
    forecast(root,source,folder)
    seal(folder/'frozen.sha256',receipt(folder,source))
    print('frozen 320 complete returns and refill prices',flush=True)


if __name__=='__main__':
    freeze(*map(Path,sys.argv[1:]))
