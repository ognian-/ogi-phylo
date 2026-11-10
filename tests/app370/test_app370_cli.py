#!/usr/bin/env python3
"""Independent App370 public CLI original. Root alone executes this client."""
import argparse
import json
from pathlib import Path
import subprocess
import sys
import tempfile

WORK = 4_000_000_000
PLANNED_CLI_CHILDREN = 4
QUERY_NUMERIC = '''stop_error_offset query_attempted query_finished query_adopted query_retained
query_published query_cancelled query_stale query_work query_copy_bytes query_prefix_limit
query_extra_witness_limit query_search_work query_transfer_work query_identity_work query_rebase_work
query_compile_work query_inventory_work query_verification_work query_control_work query_retired_ports
query_retired_contexts secondary_drained handle reserved_bytes total_ns'''.split()
SUMMARY_NUMERIC = '''query_attempts query_finished query_failures query_adoptions query_work
last_present last_ordinal last_input_revision last_result_revision last_loci last_before_W last_after_W
last_work last_before_total last_before_ua last_after_total last_after_ua last_candidate_total
last_candidate_ua last_rank_available last_rank last_rank_revision last_verified last_search_completed
last_optimal last_adopted last_cancelled'''.split()
PRUNING_NUMERIC = '''requested baseline_ready baseline_fallback baseline_capacity_bytes
baseline_charge_bytes baseline_copy_bytes baseline_classes baseline_capture_work baseline_lookup_work
baseline_lookups prefix_dp_attempts full_prefix_bounds partial_sufficient_prunes pruned_prefixes
exact_leaves provisional_gains bound_tiles bound_class_visits bound_node_class_cells last_bound_valid
last_bound_exact last_bound_sufficient last_bound_classes last_bound_lower last_prefix_present
last_prefix_bound_exact'''.split()
PRUNING_FLAGS = '''requested baseline_ready baseline_fallback last_bound_valid last_bound_exact
last_bound_sufficient last_prefix_present last_prefix_bound_exact'''.split()
ROLES = 'controller domain observations context local_owner scratch primary alternate'.split()
BUDGET_SUFFIXES = ('limit_bytes', 'current_bytes', 'peak_bytes', 'scratch_peak_bytes',
                   'allocations', 'tracked_copy_bytes')
LIMITS = ('--memory-bytes', str(256 << 20), '--aggregate-bytes', str(2 << 30),
          '--controller-bytes', str(64 << 20), '--score-bytes', str(64 << 20),
          '--output-bytes', str(64 << 20), '--merge-bytes', str(64 << 20),
          '--seed-bytes', str(64 << 20), '--working-bytes', str(64 << 20),
          '--max-node-site-work', str(WORK), '--tile-sites', '1', '--workers', '1')


def quote(path):
    return json.dumps(str(path))


def number(row, key):
    value = int(row[key])
    assert 0 <= value < 1 << 64, (key, row)
    return value


def epoch(row):
    return tuple(row[key] for key in ('loci', 'moves', 'starts', 'adoptions', 'next_rng',
                                     'new_contexts', 'changed_parts', 'outside_changed_rows',
                                     'no_change'))


def summary_rows(output, rows):
    result = rows(output, 'rs_local_domain_query_summary')
    assert result, output
    for row in result:
        for key in SUMMARY_NUMERIC:
            number(row, key)
        assert row['last_outcome'] in ('complete', 'retained_incomplete', 'unavailable')
        assert number(row, 'last_present') == (number(row, 'query_attempts') != 0)
        for key in ('last_verified', 'last_rank_available', 'last_search_completed',
                    'last_optimal', 'last_adopted', 'last_cancelled'):
            assert number(row, key) in (0, 1)
        if number(row, 'last_present'):
            assert number(row, 'last_rank_revision') == number(row, 'last_input_revision')
    return result


def durable_summary(row):
    return tuple(row[key] for key in [*SUMMARY_NUMERIC, 'last_outcome', 'last_stop'])


def empty(output, one, values):
    values(one(output, 'objects'), graphs=0, folds=0, has_part_bank=0,
           private_owned_bytes=0, private_reserved_bytes=0)


def query_checks(output, before, after, one, rows, values, classes, expected=None):
    query = one(output, 'rs_local_domain_query')
    assert query['outcome'] in ('complete', 'retained_incomplete'), query
    if expected is not None:
        assert query['outcome'] == expected, query
    for key in QUERY_NUMERIC:
        number(query, key)
    values(query, secondary_funding_role='context', secondary_reservation_additive=0,
           query_attempted=1, query_finished=1, secondary_drained=1,
           secondary_current_bytes=0, query_cancelled=0, query_stale=0, query_retained=1)
    for role in [*ROLES, 'secondary']:
        for suffix in BUDGET_SUFFIXES:
            number(query, role + '_' + suffix)
        assert (number(query, role + '_current_bytes') <= number(query, role + '_peak_bytes')
                <= number(query, role + '_limit_bytes'))
        assert number(query, role + '_scratch_peak_bytes') <= number(query, role + '_peak_bytes')
    assert number(query, 'reserved_bytes') >= sum(number(query, role + '_limit_bytes') for role in ROLES)
    assert number(query, 'secondary_limit_bytes') == min(
        number(query, role + '_limit_bytes') for role in ('context', 'primary', 'alternate'))
    work = sum(number(query, 'query_' + phase + '_work') for phase in
               ('search', 'transfer', 'identity', 'rebase', 'compile', 'inventory',
                'verification', 'control'))
    assert work == number(query, 'query_work') == number(after, 'W_spent') - number(before, 'W_spent')
    assert work <= WORK and number(after, 'W_spent') <= number(after, 'W_limit')
    assert number(after, 'P_spent') == number(before, 'P_spent') <= number(after, 'P_limit')
    assert epoch(before) == epoch(after)
    gates = rows(output, 'rs_local_domain_query_gate')
    assert len(gates) == 4 and {row['gate'] for row in gates} == {'source', 'winner', 'round', 'final'}
    gate_by_name = {row['gate']: row for row in gates}
    for gate in gates:
        for key in ('work', 'total', 'ua', 'classes', 'sites', 'logical_leaves', 'completed'):
            number(gate, key)
    values(gate_by_name['source'], completed=1, total=before['total'], ua=before['ua'])
    assert number(gate_by_name['winner'], 'work') <= number(query, 'query_transfer_work')
    assert sum(number(gate_by_name[key], 'work') for key in ('source', 'round', 'final')) <= number(query, 'query_verification_work')
    last = summary_rows(output, rows)[-1]
    values(last, last_before_W=before['W_spent'], last_after_W=after['W_spent'],
           last_work=query['query_work'], last_loci=before['loci'], last_verified=1,
           last_cancelled=0)
    assert number(last, 'last_search_completed') == number(last, 'last_optimal')
    assert (query['outcome'] == 'complete') == bool(number(last, 'last_search_completed'))
    assert number(query, 'query_adopted') == number(query, 'query_published') == number(last, 'last_adopted')
    if number(query, 'query_adopted'):
        assert number(after, 'total') < number(before, 'total')
        for name in ('winner', 'round', 'final'):
            values(gate_by_name[name], completed=1)

    pruning = one(output, 'rs_local_domain_query_pruning')
    assert set(pruning) == set(PRUNING_NUMERIC), pruning
    lines = output.splitlines()
    query_line = next(line for line in lines if line.startswith('rs_local_domain_query '))
    pruning_line = next(line for line in lines if line.startswith('rs_local_domain_query_pruning '))
    assert pruning_line.split()[1] == query_line.split()[1]
    assert lines.index(pruning_line) < min(
        index for index, line in enumerate(lines)
        if line.startswith('rs_local_domain_query_gate '))
    for key in PRUNING_NUMERIC:
        number(pruning, key)
    for key in PRUNING_FLAGS:
        assert number(pruning, key) in (0, 1), (key, pruning)
    if not number(pruning, 'last_bound_valid'):
        values(pruning, last_bound_lower=0)
    if number(pruning, 'baseline_ready'):
        values(pruning, requested=1, baseline_classes=classes)
    # These are nested observations. The exact outer WORK equality above does
    # not add their capture or lookup values a second time.
    assert number(pruning, 'baseline_capture_work') <= number(query, 'query_work')
    assert number(pruning, 'baseline_lookup_work') <= number(query, 'query_work')
    assert number(pruning, 'full_prefix_bounds') <= number(pruning, 'prefix_dp_attempts')
    assert number(pruning, 'partial_sufficient_prunes') <= number(pruning, 'pruned_prefixes')
    # Latest-attempt metrics and the committed last_prefix are distinct. Do not
    # infer equality between last_bound_exact and last_prefix_bound_exact.
    print('App370 pruning_observation=' + json.dumps(pruning, sort_keys=True), flush=True)
    return query, last, pruning


class Runner:
    def __init__(self, args, root):
        self.args, self.root = args, root
        self.entered = self.returned = self.verified = 0
        self.last_label = None

    def run(self, label, text):
        directory = self.root / f'{self.entered + 1:02d}-{label}'
        directory.mkdir()
        (directory / 'input.larch').write_text(text, encoding='ascii')
        argv = [str(self.args.larch3), *LIMITS]
        (directory / 'argv.json').write_text(json.dumps(argv) + '\n')
        self.entered += 1
        self.last_label = label
        print(f'App370 cli_enter={self.entered} role={label}', flush=True)
        with (directory / 'stdout').open('w') as out, (directory / 'stderr').open('w') as err:
            result = subprocess.run(argv, input=text, text=True, stdout=out, stderr=err, timeout=300)
        self.returned += 1
        output, error = (directory / 'stdout').read_text(), (directory / 'stderr').read_text()
        assert result.returncode == 0 and not error, (label, result.returncode, output, error)
        return output

    def confirm(self, label):
        assert label == self.last_label and self.verified + 1 == self.returned == self.entered
        self.verified += 1
        print(f'App370 cli_verified={self.verified} role={label}', flush=True)


def setup(source, manifest):
    text = (f'load(raw,{quote(source)});rs_fold_input(carrier,raw);drop(raw);'
            'rs_part_bank_begin(bank,carrier,clade("app368-leaf-000",16),partitioned);')
    for ordinal in range(1, 4):
        text += (f'load(raw,{quote(source.parent / ("donor-" + str(ordinal) + ".pb"))});'
                 'rs_fold_input(incoming,raw);drop(raw);'
                 'rs_part_bank_add_chart(bank,incoming,16,16);rs_drop(incoming);')
    return (text + f'rs_conditional_chart_builder_begin(builder,bank,2,16,"M:{manifest["primary_preorder"]}");'
            f'rs_local_domain_begin(local,builder,29,2,1,{WORK},{WORK},17,23);')


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--larch3', type=Path, required=True)
    parser.add_argument('--fixture', type=Path, required=True)
    parser.add_argument('--oracle-dir', type=Path, required=True)
    args = parser.parse_args()
    # Completed public fixture/oracle only; Root performs this import at run
    # time. The original author neither imports nor executes this module.
    sys.path.insert(0, str(args.oracle_dir.resolve()))
    from io_completed_oracle import decode, one, rows, score, values

    root = Path(tempfile.mkdtemp(prefix='ogi-app370-cli-'))
    runner = Runner(args, root)
    fixture_entered = fixture_returned = fixture_verified = 0
    status = 'FAILED_PREFIX'
    try:
        inputs = root / 'inputs'
        inputs.mkdir()
        argv = [str(args.fixture), '--emit', str(inputs)]
        (root / 'fixture.argv.json').write_text(json.dumps(argv) + '\n')
        fixture_entered = 1
        print('App370 fixture_enter=1', flush=True)
        with (root / 'fixture.stdout').open('w') as out, (root / 'fixture.stderr').open('w') as err:
            result = subprocess.run(argv, stdout=out, stderr=err, timeout=120)
        fixture_returned = 1
        assert result.returncode == 0 and not (root / 'fixture.stderr').read_text()
        manifest = json.loads((inputs / 'io-fixture.json').read_text())
        source = inputs / 'source.pb'
        assert decode(source.read_bytes(), manifest) == manifest['tree']
        assert score(manifest['tree'], manifest) == (788, 0)
        assert (manifest['seed_total'], manifest['seed_ua']) == (788, 0)
        assert (manifest['known_better_total'], manifest['known_better_ua']) == (591, 0)
        assert len(manifest['reference']) == 197
        classes = len({(letter, tuple(row[site] for row in manifest['masks']))
                       for site, letter in enumerate(manifest['reference'])})
        assert classes == 4
        fixture_verified = 1

        initial, queried, first_pb, second_pb = (root / name for name in
                                               ('initial.local', 'queried.local', 'queried.pb', 'restored.pb'))
        text = setup(source, manifest)
        text += f'rs_local_domain_checkpoint(local,{quote(initial)});rs_local_domain_status(local);'
        text += ('rs_drop(carrier);rs_conditional_chart_builder_drop(builder);'
                 'rs_part_bank_retire(bank);rs_local_domain_drop(local);objects;')
        output = runner.run('save-independent-seed', text)
        before = one(output, 'rs_local_domain_status')
        values(before, total=788, ua=0, loci=0)
        revision = number(before, 'revision')
        assert revision > 0
        values(summary_rows(output, rows)[-1], query_attempts=0, query_work=0, last_present=0)
        empty(output, one, values)
        runner.confirm('save-independent-seed')

        text = f'rs_local_domain_restore(live,{quote(initial)},0);rs_local_domain_status(live);'
        text += (f'const revision={revision};const budget={WORK};'
                 'rs_local_domain_query(live,revision+0,budget-0,100000+0,8-0);rs_local_domain_status(live);')
        text += f'rs_local_domain_checkpoint(live,{quote(queried)});'
        text += 'rs_local_domain_finish(point,live);rs_local_domain_drop(live);rs_score(point);'
        text += f'rs_checkpoint(point,{quote(first_pb)});rs_drop(point);objects;'
        output = runner.run('fresh-restored-complete-query', text)
        states = rows(output, 'rs_local_domain_status')
        assert len(states) == 2
        restored, after = states
        assert epoch(restored) == epoch(before) and restored['W_spent'] == before['W_spent']
        query, completed_summary, pruning = query_checks(output, restored, after, one, rows, values, classes, 'complete')
        values(query, query_prefix_limit=100000, query_extra_witness_limit=8)
        values(pruning, requested=1, baseline_ready=1, baseline_fallback=0, baseline_classes=4)
        assert number(after, 'W_spent') > number(restored, 'W_spent')
        first_tree = decode(first_pb.read_bytes(), manifest)
        first_score = score(first_tree, manifest)
        values(one(output, 'rs_score'), total=first_score[0], ua=first_score[1])
        values(after, total=first_score[0], ua=first_score[1])
        assert first_score[0] <= 591 and first_score[1] <= first_score[0]
        if number(after, 'revision') != number(restored, 'revision'):
            assert first_score[0] < number(restored, 'total')
        else:
            values(after, total=restored['total'], ua=restored['ua'])
        empty(output, one, values)
        runner.confirm('fresh-restored-complete-query')

        text = f'rs_local_domain_restore(limited,{quote(initial)},0);rs_local_domain_status(limited);'
        text += f'rs_local_domain_query(limited,{revision},{WORK},0,0);rs_local_domain_status(limited);'
        text += 'rs_local_domain_drop(limited);objects;'
        output = runner.run('initial-root-only-incomplete', text)
        states = rows(output, 'rs_local_domain_status')
        assert len(states) == 2 and epoch(states[0]) == epoch(before)
        query, last, pruning = query_checks(output, states[0], states[1], one, rows, values, classes, 'retained_incomplete')
        values(query, query_prefix_limit=0, query_extra_witness_limit=0)
        values(last, last_search_completed=0, last_optimal=0)
        empty(output, one, values)
        runner.confirm('initial-root-only-incomplete')

        next_revision = number(after, 'revision')
        text = f'rs_local_domain_restore(again,{quote(queried)},0);rs_local_domain_status(again);'
        text += f'rs_local_domain_query(again,{next_revision},{WORK},0,0);rs_local_domain_status(again);'
        text += 'rs_local_domain_finish(point,again);rs_local_domain_drop(again);rs_score(point);'
        text += f'rs_checkpoint(point,{quote(second_pb)});rs_drop(point);objects;'
        output = runner.run('v2-restored-fresh-query', text)
        states = rows(output, 'rs_local_domain_status')
        assert len(states) == 2 and epoch(states[0]) == epoch(after)
        assert states[0]['W_spent'] == after['W_spent']
        assert durable_summary(summary_rows(output, rows)[0]) == durable_summary(completed_summary)
        query, last, pruning = query_checks(output, states[0], states[1], one, rows, values, classes)
        values(query, query_prefix_limit=0, query_extra_witness_limit=0, query_adopted=0)
        # A root-closed route may not capture a pruning baseline at all. The
        # row remains an observation of this new call, not restored authority.
        second_score = score(decode(second_pb.read_bytes(), manifest), manifest)
        assert second_score == first_score
        values(one(output, 'rs_score'), total=second_score[0], ua=second_score[1])
        values(states[1], total=second_score[0], ua=second_score[1])
        empty(output, one, values)
        runner.confirm('v2-restored-fresh-query')

        assert runner.entered == runner.returned == runner.verified == PLANNED_CLI_CHILDREN
        assert fixture_entered == fixture_returned == fixture_verified == 1
        assert initial.is_file() and queried.is_file()
        status = 'PASS'
    except BaseException:
        print('app370_cli_failure_artifacts=' + str(root), flush=True)
        raise
    finally:
        print(json.dumps(dict(case='app370-pruning-cli', status=status,
                              cli_entered=runner.entered, cli_returned=runner.returned,
                              cli_verified=runner.verified, planned_cli_children=PLANNED_CLI_CHILDREN,
                              fixture_entered=fixture_entered, fixture_returned=fixture_returned,
                              fixture_verified=fixture_verified, planned_fixture_children=1,
                              count_scope='actual subprocess entries, returns and fully checked children; no per-tile call census',
                              pruning_gain_required=False, no_new_locus_credit=True,
                              artifacts=str(root)), sort_keys=True), flush=True)


if __name__ == '__main__':
    main()
