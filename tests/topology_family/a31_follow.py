"""One exploratory continuation by dyadic coverage of the DFS stack."""
from argparse import ArgumentParser
from fractions import Fraction
from pathlib import Path

from a28_reprice import key
from a31_audit import audit
from a31_frontier import NEXT, imports, run as branch


def selection(walks):
    # This heuristic assigns half of the unit interval to each child,
    # regardless of how many site allocations or topologies it covers.
    choices = [(sum(Fraction(1, 1<<(len(t)-1)) for t in walks[n].pending), n)
               for n in NEXT if walks[n].pending and len(walks[n].visits) == 1
               and walks[n].last['point'] == '0']
    return (min(choices)[1],) if choices else ()


def run(root, data, fit):
    old, _ = imports(data)
    keys = {int(r['rank']):key(r) for r in old}
    visits = audit(root, data, keys, NEXT, 'extension')
    rank = selection(visits)
    branch(root, data, fit, rank, 'follow')
    audit(root, data, keys, rank, 'follow', visits)


if __name__ == '__main__':
    cli = ArgumentParser(description=__doc__)
    cli.add_argument('out', type=Path)
    cli.add_argument('data', type=Path)
    cli.add_argument('--fit', action='store_true')
    a = cli.parse_args()
    run(a.out, a.data, a.fit)
