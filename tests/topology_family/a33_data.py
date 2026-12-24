"""Authenticated A32 continuation, ranks in prior order."""
from functools import lru_cache
from pathlib import Path

from a19_repack import check, pin, records
from a28_reprice import key
from a32_join import LIFTS, lift, incoming as older
from a32_terminal import ROW

A32 = 'larch3-A32-B32.KvjqtxmH/proof'
MAIN = (374,499,952,353,1205)
EXTRA = (944,241,1312,1527,1075)
SOURCE = {374:('main','carry'),499:('more',),952:('next',)}
SIX = tuple((i,1) for i in ROW),7
THREE = (((336,1),(471,1),(489,1)),5)


@lru_cache(maxsize=1)
def incoming(data):
    src = data/A32
    manifest = Path(__file__).resolve().parents[2]/'publication/A32-B32/d10-proof.sha256'
    pin(manifest,'99dee3559bf30bfbfc7ec74feddfde5ba5a889b1a63cb85f2f04e7f8396f7df2')
    for line in manifest.read_text().splitlines():
        digest,name = line.split()
        pin(src/name,digest)
    old,_ = older(data)
    limits = list(records(src/'limits.tsv'))
    domains = list(records(src/'domains.tsv'))
    order = sorted(limits,key=lambda r:(-int(r['effective']),key(r)))
    check((len(limits),len(domains))==(2092,1775) and
          tuple(int(r['rank']) for r in order[:10])==MAIN+EXTRA,'wrong A32 priorities')
    for row,prev in zip(limits,old,strict=True):
        check((row['rank'],key(row),row['incoming'])==(prev['rank'],key(prev),prev['effective']),
              'foreign A32 parent')
    return limits,domains


@lru_cache(maxsize=1)
def transferred(data):
    limits,_ = incoming(data)
    keep = {int(r['rank']):key(r) for r in limits if int(r['effective'])}
    src = data/A32
    lifts = {int(r['rank']):r for r in records(src/'d10-transfer.tsv')}
    singles = {int(r['rank']):r for r in records(src/'singletons.tsv')}
    rows = {}
    for n,k in keep.items():
        a,b = lifts[n],singles[n]
        check(key(a)==key(b)==k and b['sites']=='336,471,489' and
              int(b['active'])==int(not int(b['remaining'])),'unlicensed A32 transfer')
        bank = [('six',SIX)]
        if int(b['active']):
            bank.append(('singleton',THREE))
        for g in LIFTS:
            if not int(a[f'free_{g[-1]}']):
                bank.append(('transfer',lift(*g)))
        rows[n] = bank
    return rows
