"""Synchronize receiver ledgers across independently numbered raw grammars.

Compare full named clade, original profile and price, and changed profile.
Verify every orientation witness against the raw productions. For each
previously unseen receiver with an old source, count all matching old
rotations. This distinguishes new structural rights from new eligibility
of old rights under an altered exterior envelope.
"""
import argparse
from collections import Counter, defaultdict
from itertools import combinations
from pathlib import Path

from b20_distance_report import check, emit, records


class Chart:
    def __init__(self, path, observations):
        header, *tips = observations.read_text().splitlines()
        n, self.width = map(int, header.split())
        check(n+1 == len(tips), 'wrong tip count')
        one = int('1'*self.width, 16)
        self.bits = one
        self.tips = [int(s[::-1], 16) for s in tips]
        # The two main passes already checked all child joins and exact
        # inside counts. Reconstruct the profile independently via just
        # the first product of each state, with one Python integer per
        # character vector and no word-boundary padding.
        self.states, self.offsets = [], []
        self.stream = path.open('rb')
        line = self.stream.readline()
        check(line.startswith(b'state\tmask\t'), 'bad header')
        cursor = len(line)
        for line in self.stream:
            i, clade, _, parts = line.split(b'\t', 3)
            m = int(clade, 16)
            check(int(i) == len(self.states), 'bad state order')
            self.offsets.append(cursor+len(line)-len(parts))
            cursor += len(line)
            if parts == b'-\n':
                self.states.append((m, self.tips[m.bit_length()], 0))
            else:
                x, y = map(int, parts.partition(b',')[0].split(b'/'))
                a, b = self.states[x], self.states[y]
                check(a[0] | b[0] == m and not a[0] & b[0], 'bad first production')
                self.states.append(self.fitch(a, b))

    def fitch(self, a, b):
        x, y = a[1], b[1]
        both = x & y
        missed = ~(both | both >> 1 | both >> 2 | both >> 3) & self.bits
        mask = both | ((x | y) & (15*missed))
        return a[0] | b[0], mask, a[2] + b[2] + missed.bit_count()

    def parts(self, i):
        self.stream.seek(self.offsets[i])
        raw = self.stream.readline()
        if raw == b'-\n':
            return []
        return [tuple(map(int, pair.split(b'/'))) for pair in raw.split(b',')]

    def ledger(self, rows):
        result = {}
        parents = defaultdict(list)
        for index, row in enumerate(rows):
            p, x, y, z = [int(row[k]) for k in ('state','x','y','z')]
            a, b, c = self.states[x], self.states[y], self.states[z]
            original = self.states[p]
            check(self.fitch(self.fitch(a, b), c) == original, 'bad tripod')
            m, altered, cost = self.fitch(self.fitch(a, c), b)
            check((m, cost) == (original[0], original[2]), 'wrong receiver cost')
            diff = []
            for k in range(self.width):
                u, v = (original[1] >> (4*k)) & 15, (altered >> (4*k)) & 15
                if u != v:
                    diff.append(f'{k}={u}-{v}')
            check(','.join(diff) == row['changed'], 'receiver mask mismatch')
            key = original, altered
            check(key not in result, 'duplicate receiver')
            result[key] = (index, int(row['count']), int(row['old']), int(row['loose']))
            parents[p].append((x, y, z))
        for p, requests in parents.items():
            peers = defaultdict(list)
            for x, y in self.parts(p):
                peers[y].append(x)
                peers[x].append(y)
            for x, y, z in requests:
                want = tuple(sorted((x, y)))
                check(any(want in self.parts(other) for other in peers[z]), 'receiver unavailable')
        return result

    def original_offers(self, index, targets):
        # The old panel may have had a local rotation even though its
        # previous envelope gave no possible strict gain. This direct
        # enumeration does not consult the old or new exterior scores.
        result = Counter()
        for x, y in self.parts(index):
            for parent, peer in ((x, y), (y, x)):
                c = self.states[peer]
                for i, j in self.parts(parent):
                    a, b = self.states[i], self.states[j]
                    for lhs, rhs in ((a, b), (b, a)):
                        new = self.fitch(self.fitch(lhs, c), rhs)
                        if new[1] in targets:
                            result[new[1]] += 1
        return result


def compare(args):
    wave = Chart(args.out/'wave/raw.tsv', args.obs)
    wave_rows = records(args.out/'wave/groups.tsv')
    current = wave.ledger(wave_rows)
    wave.stream.close()
    del wave
    prior = Chart(args.out/'AB/raw.tsv', args.obs)
    old_rows = records(args.prior/'groups.tsv')
    old = prior.ledger(old_rows)
    check(old.keys() <= current.keys(), 'previously exposed receiver disappeared')
    novel = current.keys() - old.keys()
    demand = defaultdict(set)
    for p, v in novel:
        demand[p].add(v)
    seen = {p:i for i, p in enumerate(prior.states) if p in demand}
    availability = {p:prior.original_offers(index, demand[p]) for p, index in seen.items()}
    prior.stream.close()
    matches, tally = [], defaultdict(Counter)
    for key, (index, size, base, loose) in current.items():
        p, v = key
        prev, count, b, l = old.get(key, (-1, 0, None, None))
        check(base >= 0 > loose and 0 <= count <= size, 'invalid bounds or multiplicity')
        if prev >= 0:
            check(b >= base and l >= loose, 'stronger bound in a larger grammar')
            tag = 'retained'
            old_count = count
        elif p not in seen:
            tag = 'new_state'
            old_count = 0
        else:
            old_count = availability[p][v]
            tag = 'exterior' if old_count else 'new_right'
        check(old_count <= size, 'old multiplicity exceeds new')
        matches.append(dict(group=index, previous_group=prev, reason=tag,
                            old_available=old_count, new_available=size,
                            old_base=b, old_loose=l, new_base=base, new_loose=loose))
        r = tally[tag]
        r['groups'] += 1
        r['available_AB'] += old_count
        r['new_rotations'] += size-old_count
        r['oriented_wave'] += size
        r['base_drop'] += int(b is not None and b > base)
        r['loose_drop'] += int(l is not None and l > loose)
    emit(args.out/'receivers.tsv', matches)
    columns = ('groups', 'available_AB', 'new_rotations', 'oriented_wave', 'base_drop', 'loose_drop')
    emit(args.out/'delta.tsv', [dict(reason=tag, **{c:tally[tag][c] for c in columns})
                                for tag in ('retained', 'exterior', 'new_right', 'new_state')])
    # This intentionally coarser view is a diagnostic only. It drops
    # unaffected masks, prices and names, never used for exclusion.
    before = {r['changed'] for r in old_rows}
    compact = []
    for tag, rows in [('AB',old_rows), ('wave',wave_rows)]:
        edits = {r['changed'] for r in rows}
        check(before <= edits, 'missing edit form')
        compact.append(dict(panel=tag, groups=len(rows), states=len({r['state'] for r in rows}),
                            touched=len({e.partition('=')[0] for s in edits for e in s.split(',')}),
                            forms=len(edits), new_forms=len(edits-before),
                            new_groups=sum(r['changed'] not in before for r in rows),
                            new_orientations=sum(int(r['count']) for r in rows if r['changed'] not in before),
                            one_site=sum(int(r['count']) for r in rows if ',' not in r['changed']),
                            at_least_630=sum(int(r['count']) for r in rows if int(r['old'])>=1),
                            at_least_631=sum(int(r['count']) for r in rows if int(r['old'])>=2)))
    emit(args.out/'edits.tsv', compact)
    sets = [frozenset(s.split(',')) for s in before]
    atoms = set.union(*map(set, sets))
    sites = {a.partition('=')[0] for a in atoms}
    pairs = {frozenset(p) for s in sets for p in combinations(s, 2)}

    def novelty(raw):
        if raw in before:
            return 'exact'
        s = frozenset(raw.split(','))
        if any(a.partition('=')[0] not in sites for a in s):
            return 'new_site'
        if not s <= atoms:
            return 'new_edit'
        if any(frozenset(p) not in pairs for p in combinations(s, 2)):
            return 'new_pair'
        if any(s < previous for previous in sets):
            return 'subset'
        return 'higher'

    novelty_table = []
    for level in ('exact', 'subset', 'higher', 'new_pair', 'new_edit', 'new_site'):
        selected = [(r, m) for r, m in zip(wave_rows, matches) if novelty(r['changed']) == level]
        novelty_table.append(dict(level=level, forms=len({r['changed'] for r, _ in selected}),
                                  groups=len(selected),
                                  new_groups=sum(m['reason'] != 'retained' for _, m in selected),
                                  oriented=sum(int(r['count']) for r, _ in selected)))
    emit(args.out/'novelty.tsv', novelty_table)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('obs', 'prior', 'out'):
        parser.add_argument(name, type=Path)
    compare(parser.parse_args())
