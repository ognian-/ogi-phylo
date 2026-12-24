"""Retain the stronger integer moment upper on scalar tail refusals."""
from argparse import ArgumentParser
from pathlib import Path
from time import process_time_ns

from a19_repack import check, parse, records
from a19_repack_rows import parse_terms
from a24_volume import Factors
from a27_partition import moment
from a28_cut_round import scheme
from a28_reprice import Results
from a28_tail import Budget
from a30_read import aligned
from a31_price import KEY

RECEIPT = KEY+' scale threshold loss upper'
STAMPS = KEY+' cpu_ns'
SCALES = (2, 4, 8)


def alternatives(root, mode):
    path = root/'moments.tsv'
    stamps = root/'moment-times.tsv'
    if mode == 'ledger':
        old = iter(records(path, RECEIPT.split()))
        times = iter(records(stamps, STAMPS.split()))
    else:
        sheet = Results(path, RECEIPT, mode == 'check')
        if mode == 'measure':
            clock = Results(stamps, STAMPS, False)
    updates = {}
    ns = 0
    for prefix in ('common-', 'node-'):
        prices = records(root/(prefix+'prices.tsv'))
        domains = records(root/(prefix+'rights.tsv'))
        trials = (r for r in records(root/(prefix+'trials.tsv')) if r['method'] == 'single')
        for p, d, tr in zip(prices, domains, trials, strict=True):
            ticket = tuple(p[k] for k in KEY.split())
            aligned(d, KEY, ticket)
            aligned(tr, KEY, ticket)
            if tr['status'] == 'ok':
                continue
            start = process_time_ns()
            if mode != 'ledger':
                f = Factors(297, parse(d['required']), frozenset())
                cert = int(p['floor']), parse_terms(p['fee'])
            bounds = []
            for scale in SCALES:
                if mode == 'ledger':
                    row = next(old)
                    aligned(row, KEY+' scale', (*ticket, scale))
                    upper = int(row['upper'])
                    check(upper >= 0, 'negative fallback')
                else:
                    _, h, w, loss = scheme(f, cert, scale, Budget())
                    upper = min(f.total, moment(f, w) >> h)
                    sheet.add((*ticket, scale, h, loss, upper))
                bounds.append(upper)
            if mode == 'measure':
                clock.add((*ticket, process_time_ns()-start))
            if mode == 'ledger':
                stamp = next(times)
                aligned(stamp, KEY, ticket)
                check(int(stamp['cpu_ns']) > 0, 'unpaid moment')
                ns += int(stamp['cpu_ns'])
            n, b, i, parent, path, g, cell, route = ticket
            key = (int(n), int(b), int(i), parent, path, int(g)), ('r' if route == 'g' else route)
            check(cell == '0' and key not in updates, 'duplicate fallback')
            updates[key] = min(bounds)
    if mode == 'ledger':
        check(next(old, None) is None and next(times, None) is None, 'unused moment')
    else:
        sheet.finish()
        if mode == 'measure':
            clock.finish()
    return updates, ns


if __name__ == '__main__':
    cli = ArgumentParser(description=__doc__)
    cli.add_argument('out', type=Path)
    cli.add_argument('mode', choices=('measure', 'check', 'ledger'))
    a = cli.parse_args()
    updates, ns = alternatives(a.out, a.mode)
    print('fallback domains', len(updates), 'readings', len(updates)*len(SCALES))
