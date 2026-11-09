#!/usr/bin/env python3
"""Root-only tiny native-wire fixtures and literal exhaustive assignment oracle.

Author did not execute this file or its checker. Run after source review/commit:
  python3 -I -B checker_selftest366.py --checker /ABS/sankoff366 --output /NEW/DIR
All fixtures, raw outputs and vectors are retained, including failures. Expected
values come from enumerating all4^3 internal assignments on an authored quartet,
never from a project helper, observed checker output, or a production scorer.
"""
import argparse
import collections
import itertools
import json
from pathlib import Path
import subprocess


def vint(value):
    assert 0 <= value < 1 << 64
    out = bytearray()
    while value >= 128:
        out.append((value & 127) | 128)
        value >>= 7
    out.append(value)
    return bytes(out)


def scalar(field, value):
    return vint(field << 3) + vint(value)


def message(field, value):
    return vint((field << 3) | 2) + vint(len(value)) + value


IDS = (71, 99, 3, 62, 801, 17, 5, 488)
EDGES = ((0, 1), (1, 2), (1, 3), (2, 4), (2, 5), (3, 6), (3, 7))
NAMES = {n: ("same-prefix-independent-logical-leaf-'" + str(n) + "-" * 129).encode()
         for n in range(4, 8)}


def mutation(site, mask, packed=True):
    alleles = [state for state in range(4) if mask & (1 << state)]
    raw = scalar(1, site) + scalar(2, 0)
    return raw + (message(3, b''.join(vint(a) for a in alleles)) if packed else
                  b''.join(scalar(3, a) for a in alleles))


def fixture(malformed=None):
    #60sites cover every15mask under all4references, repeated past one64tile.
    #A second copy makes120sites and exercises the final partial tile too.
    columns = [(reference, mask) for reference in range(4) for mask in range(1, 16)] * 2
    reference = bytes(b'ACGT'[ref] for ref, _ in columns)
    targets = [[mask, ((mask << 1) | (mask >> 3)) & 15, 15, 1 << ((ref + 2) % 4)]
               for ref, mask in columns]
    changes = {edge: [] for edge in EDGES}
    changes[(0, 1)] = [(site + 1, 3) for site in range(len(columns)) if site % 11 == 0]
    changes[(1, 2)] = [(site + 1, 12) for site in range(len(columns)) if site % 13 == 0]
    changes[(1, 3)] = [(site + 1, 15) for site in range(len(columns)) if site % 17 == 0]
    inherited = {0: [1 << ref for ref, _ in columns]}
    for parent, child in EDGES:
        inherited[child] = inherited[parent].copy()
        for site, mask in changes[(parent, child)]:
            inherited[child][site - 1] = mask
        if child in NAMES:
            for site, want in enumerate(targets, 1):
                mask = want[child - 4]
                if inherited[child][site - 1] != mask:
                    #Repeated writes on one edge are intentionally last-wins.
                    if site % 19 == 0:
                        changes[(parent, child)].append((site, 15))
                    changes[(parent, child)].append((site, mask))
    if malformed == 'empty_alleles':
        changes[(2, 4)].append((1, 0))
    if malformed == 'coordinate':
        changes[(2, 4)].append((len(columns) + 1, 1))
    output = bytearray()
    for ordinal, (parent, child) in enumerate(reversed(EDGES)):
        if malformed == 'repeated_parent' and child == 7:
            child = 6
        if malformed == 'no_single_UA' and parent == 1 and child == 3:
            parent = 0
        record = scalar(1, ordinal) + scalar(2, IDS[parent]) + scalar(3, ordinal) + scalar(4, IDS[child])
        #Changes still use the authored edge, including negative wire fixtures.
        original = list(reversed(EDGES))[ordinal]
        record += b''.join(message(5, mutation(site, mask, (site + ordinal) % 2 == 0))
                           for site, mask in changes[original])
        output += message(1, record)
    for node in (7, 2, 0, 5, 1, 6, 4, 3):
        record = scalar(1, IDS[node])
        if node in NAMES:
            text = NAMES[4] if malformed == 'duplicate_name' and node == 5 else NAMES[node]
            record += message(2, text)
        output += message(2, record)
    output += message(3, b'independent-reference-identity')
    if malformed == 'reference':
        reference = b'N' + reference[1:]
    output += message(4, reference)
    #Unknown ordinary wire fields must be skipped, never reinterpreted.
    output += scalar(11, 271) + message(12, b'ignored') + vint((13 << 3) | 5) + b'abcd'
    output += vint((14 << 3) | 1) + b'abcdefgh'
    if malformed == 'truncated':
        output = output[:-1]
    return bytes(output), columns, targets


def exhaustive(columns, targets):
    rows = []
    histogram = collections.Counter()
    for site, ((reference, _), masks) in enumerate(zip(columns, targets), 1):
        conditioned = [10**6] * 4
        for root, left, right in itertools.product(range(4), repeat=3):
            cost = (root != left) + (root != right)
            cost += sum(not (mask & (1 << state))
                        for mask, state in zip(masks, (left, left, right, right)))
            conditioned[root] = min(conditioned[root], cost)
        inside = min(conditioned)
        closed = min(cost + (state != reference) for state, cost in enumerate(conditioned))
        rows.append((site, chr(b'ACGT'[reference]), *conditioned, closed, closed - inside))
        histogram.update(masks)
    return rows, [histogram[i] for i in range(16)]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--checker', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=False)
    raw, columns, masks = fixture()
    expected, histogram = exhaustive(columns, masks)
    # TOTAL-optimal labels need not be unique: a reference root can tie an
    # inside-optimal nonreference root. Held UA is the inside-closure increment,
    # so these explicit literal assignment tables must report1, not0.
    ties = [row for row in expected
            if row[2+b'ACGT'.index(row[1].encode())] == min(row[2:6])+1]
    assert ties and all(row[-1] == 1 for row in ties)
    (args.output / 'literal-expected.json').write_text(json.dumps(dict(rows=expected, histogram=histogram), indent=2) + '\n')
    cases = [None, 'empty_alleles', 'coordinate', 'repeated_parent', 'no_single_UA',
             'duplicate_name', 'reference', 'truncated']
    results = []
    for failure in cases:
        label = failure or 'all15masks_all4references_inherited'
        payload = args.output / (label + '.pb')
        payload.write_bytes(raw if failure is None else fixture(failure)[0])
        vector = args.output / (label + '.tsv')
        command = [str(args.checker.resolve()), str(payload.resolve()), str(vector.resolve())]
        process = subprocess.run(command, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE,
                                 stderr=subprocess.PIPE, timeout=60, check=False)
        (args.output / (label + '.stdout')).write_bytes(process.stdout)
        (args.output / (label + '.stderr')).write_bytes(process.stderr)
        result = dict(case=label, argv=command, exit_code=process.returncode)
        results.append(result)
        if failure:
            assert process.returncode != 0, (failure, 'malformed input was accepted')
            continue
        assert process.returncode == 0, process.stderr.decode(errors='replace')
        report = json.loads(process.stdout)
        assert report['status'] == 'PASS' and report['method'] == 'independent_four_state_sankoff_raw_allele_masks'
        assert report['leaves'] == 4 and report['sites'] == len(columns) and report['allowed_masks'] == 4 * len(columns)
        assert report['total'] == sum(row[-2] for row in expected)
        assert report['ua'] == sum(row[-1] for row in expected)
        assert report['mask_histogram'] == histogram
        assert report['full_name_bytes'] == sum(map(len, NAMES.values()))
        actual = []
        for line in vector.read_text().splitlines()[1:]:
            values = line.split('\t')
            actual.append((int(values[0]), values[1], *map(int, values[2:])))
        assert actual == expected, 'complete per-site four-state vectors differ'
        #Exclusive output creation must refuse and preserve the prior vector.
        before = vector.read_bytes()
        duplicate = subprocess.run(command, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE,
                                   stderr=subprocess.PIPE, timeout=60, check=False)
        (args.output / 'exclusive-refusal.stdout').write_bytes(duplicate.stdout)
        (args.output / 'exclusive-refusal.stderr').write_bytes(duplicate.stderr)
        assert duplicate.returncode != 0 and vector.read_bytes() == before
        result['complete_vector_matches_literal_4pow3_oracle'] = True
    result = dict(status='PASS', actually_executed=True, explicit_inside_closure_total_tie_sites=[r[0] for r in ties],
        scope='all15allowed masks/all4references, inherited/repeated writes, packed/unpacked alleles, full vectors and malformed/exclusive refusal',
        cases=results)
    (args.output / 'result.json').write_text(json.dumps(result, indent=2) + '\n')
    print(json.dumps(dict(status='PASS', cases=len(results), complete_vector_matches_literal_4pow3_oracle=True)))


if __name__ == '__main__':
    main()
