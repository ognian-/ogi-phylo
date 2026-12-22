"""Exhaustive five-tip controls and negative tests of both T18 locks."""
from argparse import ArgumentParser
from collections import Counter
from functools import lru_cache
from itertools import product
from pathlib import Path
from random import Random
from tempfile import TemporaryDirectory
from types import SimpleNamespace
import shutil

from a13_response_junction import Fitch
from a15_founder import check
from t17_retention import solve
from t18_grade import simultaneous
from t18_lock import lock
from t18_policy import decode, encode, price, usage, viable
from t18_reserve import bind, minimum


@lru_cache(maxsize=None)
def families(m):
    if not m & (m-1):
        return [frozenset()]
    ans = []
    a = (m-1) & m
    while a:
        b = m ^ a
        if a < b:
            for x, y in product(families(a), families(b)):
                ans.append(x | y | {(m, (a, b))})
        a = (a-1) & m
    return ans


def cost(t, columns):
    # Independent conditional Sankoff vectors including the reference.
    answer = 0
    for c in columns:
        vectors = {1 << i: [int(x != v) for x in range(4)] for i, v in enumerate(c[1:])}
        for m, (a, b) in sorted(t):
            row = [x+y for x, y in zip(vectors[a], vectors[b], strict=True)]
            vectors[m] = [min(v, min(row)+1) for v in row]
        answer += vectors[m][c[0]]
    return answer


def exhaustive():
    gen = Random(35000)
    trees = families(31)
    check(len(trees) == len(set(trees)) == 105, "binary enumeration")
    strict = 0
    for _ in range(32):
        cols = [[gen.randrange(4) for _ in range(6)] for i in range(12)]
        f = Fitch([[1 << v for v in c] for c in cols])
        e = SimpleNamespace(n=5, full=31, fitch=f,
                            tips={m: SimpleNamespace(profile=p) for m, p in f.leaves.items() if m})
        labels = {t: cost(t, cols) for t in trees}
        active = gen.choice(trees)
        bank = frozenset.union(*gen.sample(trees, 12))-active
        eligible = {t: s for t, s in labels.items() if t <= active | bank}
        for size in range(5):
            best, used, stored, _ = minimum(e, active, bank, size)
            literal = min((v, len(t-active)) for t, v in eligible.items() if len(t-active) <= size)
            check(literal == (best, used) and len(stored) == used, "Pareto error")
            strict += best < labels[active]
        menus = [viable(e, active | frozenset(gen.sample(sorted(bank), i))) for i in range(len(bank)+1)]
        _, totals = simultaneous(e, menus)
        for ledger, actual in zip(menus, totals, strict=True):
            oracle = min(v for t, v in eligible.items() if t <= ledger)
            winners = [t for t, v in eligible.items() if v == oracle and t <= ledger]
            check(actual[:2] == (oracle, len(winners)) and price(e, ledger) == actual, "leaked rights")
            counts, _ = usage(solve(e, ledger))
            check(counts == Counter(r for t in winners for r in t), "wrong multiplicities")
            check(decode(e, encode(e, ledger)) == ledger, "archive did not round-trip")
    check(strict > 0, "missing strict case")
    print("32 tasks, 105 literal trees each, 160 budget controls,", strict, "strict")


def controls(work):
    for study, verify in (("walk", lock), ("reserve", bind)):
        base = work/study
        verify(base)
        with TemporaryDirectory() as name:
            folder = Path(name)
            for f in ("lock.tsv", "choices.tsv", "prefix.tsv", "inputs.tsv", "bids.tsv"):
                if (base/f).is_file():
                    shutil.copyfile(base/f, folder/f)
            verify(folder)
            for f in ("choices.tsv", "prefix.tsv"):
                data = folder/f
                original = data.read_bytes()
                data.write_bytes(original[:-2]+b"!\n")
                try:
                    verify(folder)
                except AssertionError:
                    pass
                else:
                    raise AssertionError("alteration accepted")
                data.write_bytes(original)
    print("Both locks reject altered decisions and observations")


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    cli.add_argument("work", type=Path)
    opt = cli.parse_args()
    exhaustive()
    controls(opt.work)
