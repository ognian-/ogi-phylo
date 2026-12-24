"""Exploratory release control after T28. No new donor calls or fitted coefficients."""
from argparse import ArgumentParser
from collections import Counter
from fractions import Fraction
from pathlib import Path
from random import Random
from shutil import copyfile
from tempfile import TemporaryDirectory

from a15_founder import check, table
from a15_founder_native import read
from t18_policy import price
from t19_replan import literal_tree
from t24_predict import distribution
from t25_response_acquire import checkpins
from t27_depth import curve
from t28_founders import manifest
from t28_live import TABLES, verify
from t28_live_open import Surface, flags_for, load, submasks, words
from t28_live_report import data, value

FILES = ['t28-live-' + stem + '.tsv' for stem in ('release', 'release-policy', 'five')]
FIELDS = ('group name masses price_by_release count_by_release expected_released '
          'expected_price expected_count chance_strict sampled_released sampled_price sampled_count '
          'quote rank_cost unchanged actual_released fresh repaired_price repaired_count '
          'final_price final_count')
REPORT = ('group method offers chosen ties reached expected_hits score count accurate_scores '
          'accurate_pairs work fits_cap')
FIVE = ('group price4 count4 price5 count5 rights mask curve_products')
METHODS = ('first', 'released', 'average', 'draw')


def seq(items):
    return ','.join(map(str, items))


def evaluate(root, live, g):
    """Use only the two-probe prefix, the frozen purchase list and the published RNG seed."""
    e, menu, bank, purchases = load(root, live, g)
    flags = flags_for(menu, bank)
    initial = Surface(e, menu, bank, flags)
    cert, _, terms = curve(e, menu, bank)
    optimum = []
    for cap in (4, 5):
        x = initial.fix(cap=cap)
        p, n = initial.value(x)
        check(min(v[0] for k, v in cert.items() if k <= cap) == p, 'size frontier')
        check(price(e, menu | initial.decode(x))[:2] == (p, n), 'direct five')
        optimum.extend((p, n))
    direct = [g, *optimum, x.bit_count(), format(x, 'x'), terms]
    rows = {}
    for name, rights in purchases.items():
        mask = initial.mask(rights)
        p, n = initial.value(mask)
        mass = Counter()
        for bitset in submasks(mask):
            q, v = initial.hist.get(bitset, (None, 0))
            if q == p:
                mass[bitset.bit_count()] += v
        check(mass.total() == n and len(rights) == 4, 'release measure')
        # After a pure release, X remains in the grammar. The only effect
        # on an additive refill is the number of unoccupied slots.
        installed = menu | rights
        extra = Surface(e, installed, bank, flags)
        best = []
        for k in range(5):
            x = extra.fix(cap=1+k)
            target = extra.value(x)
            check(price(e, installed | extra.decode(x))[:2] == target, 'refill witness')
            best.append(target)

        def mean(h):
            return Fraction(sum(mass[k]*h(k) for k in range(5)), n)

        q, v, build, tariff = distribution(e, installed)
        check((q, v) == (p, n), 'draw population')
        t = build(Random(f'T28/live/{g}/1').randrange(n))
        used = len(literal_tree(t) & rights)
        tariff += e.n*len(e.columns) + (2*e.n-1)*words(e)
        rows[name] = dict(masses=seq(mass[k] for k in range(5)),
                          price_by_release=seq(a for a, _ in best),
                          count_by_release=seq(b for _, b in best),
                          expected_released=mean(lambda k: k),
                          expected_price=mean(lambda k: best[k][0]),
                          expected_count=mean(lambda k: best[k][1]),
                          chance_strict=mean(lambda k: int(best[k][0] < p)),
                          sampled_released=used, sampled_price=best[used][0],
                          sampled_count=best[used][1], quote=extra.tariff(),
                          rank_cost=tariff, source=t.key.hex(), best=best)
    return rows, direct


def score(method, r):
    if method == 'released':
        return r['expected_released']
    if method == 'average':
        return -r['expected_price'], r['expected_count']
    if method == 'draw':
        return -r['sampled_price'], r['sampled_count']
    return -int(r['name'][1:])


def run(root, live, dest):
    # No continuation data is consumed by evaluate. This design was chosen
    # after seeing the primary T28 results, so every comparison is retrospective.
    cases = [evaluate(root, live, g) for g in range(10)]
    actions = {(int(r['group']), r['offer'], r['stage']): r for r in data(live, 'actions')
               if r['arm'] == 'append'}
    statements, reports = [], []
    for g, (rows, _) in enumerate(cases):
        for name, r in rows.items():
            first, repair, end = [actions[g, name, stage] for stage in ('grant1', 'repair', 'grant2')]
            check(first['source'] == r.pop('source'), 'wrong predicted source')
            k = 4-int(first['held'], 16).bit_count()
            unchanged = first['source'] == first['donor']
            if unchanged:
                check(k == r['sampled_released'] and first['fresh'] == '0', 'unchanged release')
            optima = r.pop('best')
            if first['fresh'] == '0':
                check(optima[k] == (int(repair['price']), int(repair['count'])), 'release identity')
            r.update(group=g, name=name, unchanged=int(unchanged), actual_released=k, fresh=first['fresh'],
                     repaired_price=repair['price'], repaired_count=repair['count'],
                     final_price=end['price'], final_count=end['count'])
            statements.append([r[k] for k in FIELDS.split()])
        results = {name: value(actions[g, name, 'grant2']) for name in rows}
        best = max(results.values())
        exact = [(int(r['sampled_price']) == int(r['repaired_price']),
                  int(r['sampled_count']) == int(r['repaired_count'])) for r in rows.values()]
        for method in METHODS:
            top = max(score(method, r) for r in rows.values())
            ties = [k for k, r in rows.items() if score(method, r) == top]
            name = ties[0]
            extra = 0 if method == 'first' else 16*len(rows)
            if method in ('average', 'draw'):
                extra += sum(r['quote'] for r in rows.values())
            if method == 'draw':
                extra += sum(r['rank_cost'] for r in rows.values())
            end = actions[g, name, 'grant2']
            fits = int(int(end['grammar'])+extra <= 64000000 and
                       int(end['tbr']) <= 4000000 and int(end['profile']) <= 3000000)
            reports.append([g, method, len(rows), name, len(ties), int(results[name] == best),
                            Fraction(sum(results[k] == best for k in ties), len(ties)),
                            end['price'], end['count'], sum(a for a,b in exact),
                            sum(a and b for a,b in exact), extra, fits])
    for name, head, rows in zip(FILES, (FIELDS, REPORT, FIVE),
                                (statements, reports, [r for _,r in cases]), strict=True):
        table(dest / name, head, rows)


if __name__ == '__main__':
    cli = ArgumentParser(description=__doc__)
    cli.add_argument('live', type=Path)
    cli.add_argument('root', type=Path)
    switches = cli.add_mutually_exclusive_group()
    for mode in ('check', 'publish', 'audit'):
        switches.add_argument('--' + mode, action='store_true')
    a = cli.parse_args()
    live, root = a.live.resolve(), a.root.resolve()
    verify(root, live)
    archive = live / 'release'
    lock = archive / 'tables.sha256'
    receipt = TABLES / 't28-live-release.sha256'
    checkpins(live, live / 'raw.sha256')
    if not (a.check or a.publish or a.audit):
        archive.mkdir()
        run(root, live, archive)
        lock.write_text(manifest(archive, FILES))
    checkpins(archive, lock)
    if a.audit:
        with TemporaryDirectory() as tmp:
            run(root, live, Path(tmp))
            checkpins(Path(tmp), lock)
    if a.publish:
        for name in FILES:
            copyfile(archive / name, TABLES / name)
        copyfile(lock, receipt)
    if a.check or a.publish:
        check(lock.read_bytes() == receipt.read_bytes(), 'release control pin drift')
        checkpins(TABLES, receipt)
    print('T28 release control', len(read(archive / FILES[0])), 'matched offers')
