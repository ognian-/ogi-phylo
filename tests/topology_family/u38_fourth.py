"""Retrospective U38 transfer check on the U31–U38 physical windows.

The trigger is the last paid descent, before a label or a chart is available.
Use a fresh full fan from the best unexpanded seed, or continue the strict
path itself. Charge an interrupted chart even if its answer is discarded.
"""
import argparse
from hashlib import sha256
from pathlib import Path
import tempfile

from campaign import table
from optimal import check
from u29_region import encode
from u30_oracle import decode
from u30_run import rows
from u31_spr import regrafts
from u31_windows import Local
from u32_check import move_set
from u32_inputs import A31
from u32_support import signature, support
from u33_inputs import A32
from u34_walk import attempt, eligible
from u35_check import inspect, prefix
from u36_build import build
from u36_walk import policy, solve
from u37_walk import continuation
from u38_frame import PREVIOUS


ROOT = Path(__file__).resolve().parents[2]
PUB = ROOT / 'publication'
ARCHIVES = (A31, A32, *PREVIOUS, 'larch3-A38-B38.XgXx0aFq')
HEADER = ('campaign group region boundary start n width eligible depth gate quota prefix scans improved '
          'last_drop initial entry optimum count support chart first_seed first_price first_fee first_cap '
          'strict_seed strict_fee strict_cap four_fee four_cap first_chart strict_chart four_chart '
          'stage_spent retry base always after_drop strict four after_refusal')


def pin(path, manifest, name):
    key, = [v[:64] for v in manifest.read_text().splitlines() if v[66:] == name]
    check(sha256(path.read_bytes()).hexdigest() == key, f'changed {path}')


def offer(r, seed, paid, entry):
    trees = regrafts(seed)
    check(trees == move_set(seed), 'different physical fan')
    new = trees - paid.keys()
    return len(new)*r.size, min([entry] + [r.price(t) for t in new])


def compare(n, group, row, tools, known, literal):
    r = Local(row)
    paid, fee, champion, _, scans = attempt(r, 'PR-cover', None)
    ledger, seed, trail = prefix(r)
    check(ledger == paid and seed == champion and len(paid)*r.size == fee
          and [z[4] for z in trail] == [z[4] for z in scans], 'prefix disagreement')
    entry = paid[champion]
    path, depth, route = policy(r, 'select', entry)
    improved = sum(s[-1] for s in scans)
    trigger = improved == 3
    drop = scans[-1][5] - scans[-1][10] if scans else 0
    check(trigger == (len(scans) == 3 and drop > 0), 'third descent')
    label = f'U{n}'
    seen = {decode(s[4], r.all) for s in scans}

    def priority(t):
        draw = sha256(f'{label}/follow/{r.name}/{encode(t)}'.encode()).digest()
        return paid[t], draw, t

    first = min(paid.keys() - seen, key=priority)
    cost, cap = offer(r, first, paid, entry)
    strict = decode(scans[-1][9], r.all) if trigger else None
    if strict:
        check(paid[strict] == entry and strict not in seen, 'invalid fourth seed')
        direct, value = offer(r, strict, paid, entry)
    else:
        direct, value = 0, entry
    full = paid.copy()
    top, charge, logs = continuation(label, r, 4, full, champion, scans)
    check(logs and not logs[0][7] and (logs[0][2], logs[0][8], logs[0][10]) ==
          (encode(first), cost, cap), 'different first fan')
    check(charge == (len(full) - len(paid))*r.size <= 4*r.quota and
          paid[first] >= entry >= cap >= full[top], 'overdraft')

    # Every route gets its own bill. No answer from a previous chart is free.
    budget = 216*r.quota-fee
    charts = []

    def chart(limit, allowance):
        meta, spent, lines = solve(tools, r, path, depth, limit, allowance)
        if lines:
            charts.append((meta['price']+r.offset, meta['count'], tuple(lines)))
        return spent, bool(lines)

    def complete(limit, debit):
        bill, ok = chart(limit, budget-debit)
        check(ok, f'chart incomplete at {label} {r.name} {limit}')
        return bill

    base = complete(entry, 0)
    one = complete(cap, cost)
    fourth = complete(value, direct) if trigger else base
    four = complete(full[top], charge)
    stage, ok = chart(entry, min(budget, 12*r.quota))
    if ok:
        check(stage == base, 'different bill for completed first chart')
        retry = stage
    else:
        repeated = complete(cap, stage+cost)
        check(repeated == one, 'different restart bill')
        retry = stage+cost+repeated

    # Grade only after all purchases have been made.
    pub = PUB / f'A{n}-B{n}'
    names = pub / (f'verified-{group}.tsv' if n >= 36 else f'u{n}-verification.tsv')
    truth, = [v for v in rows(names) if v.get('group', group) == group and v['region'] == r.name]
    score, count = int(truth['optimum']), int(truth['count'])
    stamps = set()
    for price, total, lines in charts:
        check((price, total) == (score, count), 'optimum or count')
        if literal:
            stamp = inspect(r, lines, None, score, count, known)
            check(known['sha256'] == truth.get('digest', truth.get('sha256')), 'physical names')
        else:
            stamp = signature(*support(lines, str(len(lines)), r.all+1))
        stamps.add(stamp)
    stamp, = stamps
    if n >= 36:
        select, = [v for v in rows(pub / f'u{n}-runs.tsv')
                   if (v['arm'], v['group'], v['region']) == ('select', group, r.name)]
        check(route == '-' and select['signature'] == stamp and
              [int(select[k]) for k in ('depth', 'prefix', 'entry', 'spent')] ==
              [depth, fee, entry, fee+base], 'different Select transaction')

    boundary = '\t'.join(row[k] for k in ('n', 'width', 'offset', 'above', 'tips'))
    totals = (base, cost+one, cost+one if trigger else base, direct+fourth, charge+four, retry)
    check(max(totals) <= budget, 'overall budget')
    return (n, group, r.name, sha256(boundary.encode()).hexdigest(), row['start'], r.size, r.width,
            int(eligible(r)), depth, int(route == 'follow'), r.quota, fee, len(scans), improved,
            drop, r.score, entry, score, count, stamp, base, encode(first), paid[first], cost, cap,
            encode(strict) if trigger else '-', direct, value, charge, full[top], one, fourth, four,
            stage, int(not ok), *(v+fee for v in totals))


def run(data, tools, dest, literal):
    records = []
    for n, folder in enumerate(ARCHIVES, 31):
        pub = PUB / f'A{n}-B{n}'
        prefix_dir = 'unified/' if n >= 36 else ''
        manifest = pub / ('receipts.sha256' if n >= 36 else f'u{n}-receipts.sha256')
        for group in (('real',) if n == 31 else ('real', 'donor')):
            source = data / folder / 'unified' / group / 'inputs.tsv'
            pin(source, manifest, prefix_dir + group + '/inputs.tsv')
            name = f'verified-{group}.tsv' if n >= 36 else f'u{n}-verification.tsv'
            pin(pub / name, pub / 'tables.sha256', name)
            if n >= 36:
                name = f'u{n}-runs.tsv'
                pin(pub / name, pub / 'tables.sha256', name)
            inputs = rows(source)
            check(len(inputs) == (20 if (n, group) == (32, 'donor') else 24), 'wrong frame')
            for i, row in enumerate(inputs):
                if not i % 2:
                    known = {'graphs': set()}
                else:
                    check(all(row[k] == inputs[i-1][k] for k in ('n', 'width', 'offset', 'above', 'tips')),
                          'changed paired boundary')
                records.append(compare(n, group, row, tools, known, literal))
            print(f'U{n} {group} matched {len(inputs)} starts', flush=True)
    check(len(records) == 356 and all(len(r) == len(HEADER.split()) for r in records), 'incomplete replay')
    table(dest, HEADER, records)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('data', type=Path, help='root of archived results')
    parser.add_argument('--literal', action='store_true', help='also enumerate and reprice every name')
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as tmp:
        work = Path(tmp)
        build(work/'walk', args.data, work)
        out = work/'replay.tsv'
        run(args.data, work/'walk', out, args.literal)
        check(out.read_bytes() == (PUB/'U38-fourth.tsv').read_bytes(), 'different fourth fan ledger')
        print('Matched all 356 physical starts and six purchase rules')


if __name__ == '__main__':
    main()
