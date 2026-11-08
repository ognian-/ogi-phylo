#!/usr/bin/env python3
"""App363 source-blind optional-worker CLI original. Root alone executes.

The completed C330 fixture emits inert PBs. Completed C326/C330 Python helpers
supply tuple SPR geometry, ordinary full-tree four-state scoring, splitmix
sampling and PB transport. New tests below exercise the authored fifth-capture
seam, default serial compatibility and all five complete worker routes. No
current producer body, private numerical row or expected-result packet is read.
"""
import argparse
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

MAX = (1 << 64) - 1
COMMANDS = ('rs_locus_spr', 'rs_locus_search', 'rs_locus_round',
            'rs_locus_round_protected', 'rs_locus_trajectory')
AA = frozenset(range(9))
A = frozenset(range(6))
BA = frozenset(range(9, 16))
PRIMARY = frozenset((22, 23))
OPTIONAL = frozenset((0, 1))


def fields(line):
    words = [word.split('=', 1) for word in line.split() if '=' in word]
    assert len(words) == len(dict(words)), line
    return dict(words)


def members(tree):
    return frozenset(n for _, n in h.nodes(tree) if isinstance(n, int))


def locate(tree, wanted):
    found = [path for path, node in h.nodes(tree) if members(node) == wanted]
    assert len(found) == 1, (wanted, found)
    return found[0]


def plan(tree, protected=False):
    roster = [('M', AA), ('M', A), ('M', BA)]
    if protected:
        roster.append(('O', OPTIONAL))
    return ','.join(kind + ':' + str(next(i for i, (_, node) in enumerate(h.nodes(tree))
                                        if members(node) == mark)) for kind, mark in roster)


def setup(inputs, protected=False):
    return (h.load(inputs / 'source-0.pb', 'carrier') +
            'rs_part_bank_begin(bank,carrier,clade("descent358-leaf-022",2),partitioned);' +
            h.load(inputs / 'outside-0.pb', 'outside') +
            'rs_part_bank_add_chart(bank,outside,32,32);rs_drop(outside);' +
            'rs_conditional_chart_builder_begin(builder,bank,2,9,' +
            h.quote(plan(c.literal(), protected)) + ');')


def query(command, worker=None, bad=None):
    # Constants make every occupied capture carry an evaluated expression.
    # SPR additionally carries the quoted anchor, the fifth-capture exception
    # from the public addendum. Trajectory uses only the generic four slots.
    if command == 'rs_locus_spr':
        form = 'rs_locus_spr(out,carrier,"descent358-leaf-000",leaves,slot,trials)'
    elif command == 'rs_locus_trajectory':
        form = 'rs_locus_trajectory(out,builder,seed,loci,starts)'
    else:
        form = command + '(out,carrier,builder,clade("descent358-leaf-000",leaves),slot,seed,starts)'
    if bad == 'missing':
        form = form[:-1] + ',)'
    elif bad == 'extra':
        form = form[:-1] + ',2,4)'
    elif bad == 'required':
        form = form.rsplit(',', 1)[0] + ')'
    elif worker is not None:
        form = form[:-1] + ',' + worker + ')'
    return form + ';'


CONSTANTS = ('const leaves=3*3;const slot=2-2;const trials=17*4;'
             'const seed=3-1;const starts=1+1;const loci=1+1;const lanes=1+1;')


class Local:
    """Literal full-tree candidate oracle, including serial keys/RNG/ties."""
    def __init__(self, tree, protected=False, seed=2, starts=2):
        self.source = tree
        self.seed = self.best_score = h.score(tree, False)
        self.best = tree
        self.donors = []
        self.keys = set()
        self.records = []
        self.moves = self.sweeps = self.steps = self.plateaus = 0
        self.start_duplicates = self.endpoint_duplicates = 0
        self.best_donor = MAX
        path = locate(tree, A)
        original = h.at(tree, path)
        marks = (AA, A, BA, PRIMARY, OPTIONAL) if protected else ()
        rng = h.Random(seed)
        seen = {}

        def domain(local):
            raw = h.pairs(local)
            admitted = []
            for pair in raw:
                candidate = h.replace(tree, path, pair[2])
                roster = {members(node) for _, node in h.nodes(candidate)}
                if all(mark in roster for mark in marks):
                    admitted.append(pair)
            return admitted

        self.raw = len(h.pairs(original))
        self.eligible = len(domain(original))
        if protected:
            assert 0 < self.eligible < self.raw
        for ordinal in range(starts):
            local = original
            initial = rng.state
            draws = rng.draws
            if ordinal:
                legal = domain(local)
                local = legal[rng.ordinal(len(legal))][2]
            attempted = rng.state
            self.keys.add(local)
            duplicate = seen.get(local, MAX)
            row = dict(ordinal=ordinal, duplicate_of=duplicate,
                       initial_rng_state=initial, attempted_rng_state=attempted,
                       next_rng_state=attempted, rng_draws=rng.draws-draws,
                       perturbations=int(ordinal > 0), sweeps=0, moves_scored=0,
                       strict_steps=0, donor=MAX, attempted=1,
                       start_duplicate=int(duplicate != MAX), endpoint_duplicate=0,
                       verified=1, completed=1, plateau=1, no_eligible=0, stop='none')
            if duplicate != MAX:
                local = h.at(self.endpoints[duplicate], path)
                row['endpoint_duplicate'] = 1
                self.start_duplicates += 1
            else:
                seen[local] = ordinal
                for _ in range(3):
                    current = h.score(h.replace(tree, path, local), False)
                    chosen, minimum = local, current
                    legal = domain(local)
                    row['sweeps'] += 1
                    row['moves_scored'] += len(legal)
                    for _, _, candidate, _ in legal:
                        score = h.score(h.replace(tree, path, candidate), False)
                        if score[0] < minimum[0]:
                            chosen, minimum = candidate, score
                    if chosen == local:
                        self.plateaus += 1
                        break
                    local = chosen
                    self.keys.add(local)
                    row['strict_steps'] += 1
                else:
                    raise AssertionError('literal local search requires more than three sweeps')
            whole = h.replace(tree, path, local)
            if ordinal == 0:
                self.endpoints = []
            self.endpoints.append(whole)
            if local == original:
                row['endpoint_duplicate'] = 1
            elif whole in self.donors:
                row['endpoint_duplicate'] = 1
                row['donor'] = self.donors.index(whole)
            else:
                row['donor'] = len(self.donors)
                self.donors.append(whole)
            value = h.score(whole, False)
            row.update(contextual_total=value[0], total=value[0], ua=value[1])
            self.records.append(row)
            self.moves += row['moves_scored']
            self.sweeps += row['sweeps']
            self.steps += row['strict_steps']
            self.endpoint_duplicates += row['endpoint_duplicate']
            if value[0] < self.best_score[0]:
                self.best, self.best_score = whole, value
                self.best_donor = row['donor']
        self.rng = rng.state
        self.draws = rng.draws


class Runner:
    def __init__(self, args, root):
        self.args, self.root, self.count = args, root, 0

    def run(self, label, program, expected=0, storage='chain', process_workers=1):
        self.count += 1
        directory = self.root / ('%03d-' % self.count + label)
        directory.mkdir()
        (directory / 'input.larch').write_text(program)
        argv = [str(self.args.larch3), *h.LIMITS, '--storage', storage,
                '--workers', str(process_workers)]
        (directory / 'argv.json').write_text(json.dumps(argv) + '\n')
        with (directory / 'stdout').open('w') as out, (directory / 'stderr').open('w') as err:
            result = subprocess.run(argv, input=program, text=True,
                                    stdout=out, stderr=err, timeout=360)
        output = (directory / 'stdout').read_text(errors='replace')
        errors = (directory / 'stderr').read_text(errors='replace')
        assert result.returncode == expected, (label, result.returncode, output, errors)
        if expected == 0:
            assert not errors, (label, errors)
        return output, errors


def normalized(row):
    return {key: value for key, value in row.items() if not key.endswith('_ns')}


def execution(output, command, requested, work):
    rows = [fields(line) for line in output.splitlines()
            if line.startswith(command + '_') and 'workers_requested=' in line
            and 'planning_work=' in line and 'kernel_work=' in line]
    if requested == 1:
        # The public serial contract leaves all new execution observations empty.
        assert not rows or all(not int(row['workers_requested']) and
                               not int(row['submitted']) for row in rows), rows
        return
    assert rows, (command, requested, output)
    assert sum(int(row['submitted']) for row in rows) > 0, rows
    for row in rows:
        h.values(row, workers_requested=requested, attempted=1, prepared=1,
                 cancelled=0, joined=1, drained=1)
        assert 1 < int(row['workers_used']) <= requested
        assert int(row['submitted']) == int(row['succeeded']) and not int(row['failed'])
        assert int(row['parallel_tiles']) > 0 and int(row['joins']) == int(row['drains']) > 0
        assert 0 < int(row['runtime_stack_bytes']) <= int(row['runtime_control_bytes'])
        assert 0 < int(row['planning_work']) + int(row['kernel_work']) + int(row['reduction_work']) <= work


def check_route(runner, root, inputs, command, worker):
    name = command.removeprefix('rs_locus_')
    label = name + '-' + ('omitted' if worker is None else str(worker))
    directory = root / label
    directory.mkdir()
    point, alias, bank = (directory / name for name in ('point.pb', 'alias.pb', 'state.bank'))
    protected = command == 'rs_locus_round_protected'
    program = setup(inputs, protected) + 'rs_part_bank_carrier(old_alias,bank);' + CONSTANTS
    worker_expression = 'lanes' if worker == 2 else None if worker is None else str(worker)
    program += query(command, worker_expression)
    program += ('rs_score(out);rs_checkpoint(out,' + h.quote(point) + ');' +
                'rs_checkpoint(old_alias,' + h.quote(alias) + ');' +
                'rs_part_bank_checkpoint(bank,' + h.quote(bank) + ');' +
                'rs_drop(carrier);rs_drop(out);rs_drop(old_alias);' +
                'rs_conditional_chart_builder_drop(builder);rs_part_bank_retire(bank);objects;')
    output, _ = runner.run(label, program, storage='cdra' if worker == 4 else 'chain',
                           process_workers=1)
    row = h.one(output, command)
    h.values(row, published=1, cancelled=0)
    actual = h.decode(point.read_bytes(), False)
    assert h.decode(alias.read_bytes(), False) == c.literal()
    value = h.score(actual, False)
    h.values(row, total=value[0], ua=value[1])
    h.values(h.one(output, 'rs_score'), total=value[0], ua=value[1])
    assert 0 < int(row['work']) <= int(row['max_work'])
    if command == 'rs_locus_spr':
        path = locate(c.literal(), A)
        candidates = [c.literal()] + [h.replace(c.literal(), path, pair[2])
                                      for pair in h.pairs(h.at(c.literal(), path))]
        best = min(h.score(tree, False)[0] for tree in candidates)
        assert actual in candidates and value[0] == best
        h.values(row, status='complete', completed=1, moves_scored=68, max_trials=68,
                 anchor_leaves=9, slot=0, part_leaves=6)
        # One admission/control unit precedes the disjoint named phases in
        # the completed serial sweep contract; final verification is separate
        # from emission. This remains exact accounting, including workers1.
        phases = {key: int(row[key]) for key in
                  ('seed_work', 'search_work', 'emit_work', 'verification_work')}
        assert int(row['sweep_work']) == 1 + sum(phases.values()), (
            command, worker, 'sweep WORK', int(row['sweep_work']),
            'admission WORK', 1, phases)
    elif command == 'rs_locus_trajectory':
        truth = c.trajectory(c.literal(), False, 2, starts=2, loci=2)
        assert actual == truth['best']
        h.values(row, status='retained_incomplete', stop='locus_limit',
                 requested_prefix_completed=1, loci_committed=2, loci_completed=2,
                 next_rng_state=truth['rng'])
        # Trajectory take/consume charges enter exactly one outer phase.
        phases = {key: int(row[key]) for key in
                  ('seed_work', 'index_work', 'selector_work', 'locus_work',
                   'final_work', 'publication_work')}
        assert int(row['work']) == sum(phases.values()), (
            command, worker, 'trajectory WORK', int(row['work']), phases)
    else:
        truth = Local(c.literal(), protected)
        assert actual == truth.best
        h.values(row, status='complete', completed=1, stop='none', next_rng_state=truth.rng,
                 rng_draws=truth.draws, moves_scored=truth.moves, keys=len(truth.keys),
                 donors=len(truth.donors), best_donor=truth.best_donor,
                 starts_attempted=2, starts_finished=2, strict_steps=truth.steps,
                 start_duplicates=truth.start_duplicates, endpoint_duplicates=truth.endpoint_duplicates)
        starts = h.rows(output, command + '_start')
        assert len(starts) == 2
        for observed, expected in zip(starts, truth.records):
            h.values(observed, **expected)
        # Multistart phase scopes already include their control charges.
        phases = {key: int(row[key]) for key in
                  ('seed_work', 'start_work', 'sweep_work', 'key_work', 'publication_work')}
        assert int(row['local_work']) == sum(phases.values()), (
            command, worker, 'local WORK', int(row['local_work']), phases)
        if protected:
            h.values(row, protection_enabled=1, protection_bound=1,
                     protection_initial_raw_moves=truth.raw,
                     protection_initial_eligible_moves=truth.eligible)
    execution(output, command, worker or 1, int(row['work']))
    h.values(h.one(output, 'objects'), graphs=0, folds=0, has_part_bank=0,
             private_owned_bytes=0, private_reserved_bytes=0)
    # BANK frames carry the actual serialized source roster, so equality below
    # checks donor ordering/publication as well as the selected whole endpoint.
    saved = wire.decode(bank.read_bytes())
    assert saved['frames'] and h.decode(saved['frames'][0][3], False) == (
        actual if command in ('rs_locus_round', 'rs_locus_round_protected', 'rs_locus_trajectory') else c.literal())
    return dict(row=normalized(row), point=point.read_bytes(), bank=bank.read_bytes(),
                starts=[normalized(row) for row in h.rows(output, command + '_start')])


def negatives(runner, root, inputs):
    failures = 0
    for command in COMMANDS:
        malformed = [('zero', '0', None), ('over64', '65', None),
                     ('over32', '4294967296', None),
                     ('wrap-one', '4294967297', None), ('wrap-four', '4294967300', None),
                     ('u64max', str(MAX), None),
                     ('overflow', str(MAX + 1), None), ('missing-worker', None, 'missing'),
                     ('missing-required', None, 'required'), ('extra', None, 'extra')]
        for label, worker, syntax in malformed:
            forbidden = root / (command + '-' + label + '.pb')
            program = ('help;' + setup(inputs, command == 'rs_locus_round_protected') + CONSTANTS +
                       query(command, worker, syntax) +
                       'rs_checkpoint(out,' + h.quote(forbidden) + ');')
            output, error = runner.run(command + '-' + label, program, expected=1)
            assert not output and not forbidden.exists(), (command, label, output, error)
            assert 'committed_commands=0;' in error, (command, label, error)
            failures += 1
    return failures


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--larch3', type=Path, required=True)
    parser.add_argument('--fixture', type=Path, required=True)
    parser.add_argument('--helpers', type=Path, required=True)
    parser.add_argument('--app362-helpers', type=Path, required=True)
    args = parser.parse_args()
    sys.path.insert(0, str(args.helpers))
    sys.path.insert(0, str(args.app362_helpers))
    global h, c, wire
    import test_larch3_rs_locus_search_cli as h
    import test_app362_trajectory_cli as c
    import rs_part_bank_v2_oracle as wire
    from rs_scaffold_oracle import _fields
    h.FIELDS = _fields
    c.h = h
    root = Path(tempfile.mkdtemp(prefix='ogi-app363-cli-'))
    runner = Runner(args, root)
    try:
        inputs = root / 'inputs'
        inputs.mkdir()
        with (root / 'fixture.stdout').open('w') as out, (root / 'fixture.stderr').open('w') as err:
            made = subprocess.run([str(args.fixture), '--emit', str(inputs)],
                                  stdout=out, stderr=err, timeout=120)
        assert made.returncode == 0, root
        assert h.decode((inputs / 'source-0.pb').read_bytes(), False) == c.literal()
        for command in COMMANDS:
            results = [check_route(runner, root, inputs, command, workers)
                       for workers in (None, 1, 2, 4)]
            assert results[0] == results[1], (command, 'omitted workers changed the serial route')
            for result in results[2:]:
                assert result['point'] == results[0]['point'], (command, 'endpoint bytes')
                assert result['bank'] == results[0]['bank'], (command, 'BANK donor bytes')
                assert result['starts'] == results[0]['starts'], (command, 'ordered start/RNG rows')
        denied = negatives(runner, root, inputs)
    except BaseException:
        print('app363_cli_failure_artifacts=' + str(root), file=sys.stderr, flush=True)
        raise
    else:
        shutil.rmtree(root)
    print(json.dumps(dict(status='PASS', cli_children=runner.count, fixture_children=1,
                          commands=5, complete_routes=20, rejected_worker_or_capture_forms=denied,
                          omitted_equals_explicit_one=True, exact_worker_endpoint_and_bank_bytes=True)))


if __name__ == '__main__':
    main()
