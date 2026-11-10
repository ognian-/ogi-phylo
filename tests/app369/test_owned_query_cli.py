#!/usr/bin/env python3
"""Root-only original five-argument query command and archive closure."""
import argparse
import json
from pathlib import Path
import subprocess
import tempfile

from io_completed_oracle import decode, one, rows, score, values

WORK = 4_000_000_000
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
ROLES = 'controller domain observations context local_owner scratch primary alternate'.split()
BUDGET_SUFFIXES = ('limit_bytes', 'current_bytes', 'peak_bytes', 'scratch_peak_bytes',
                   'allocations', 'tracked_copy_bytes')
LIMITS = ('--memory-bytes', str(256 << 20), '--aggregate-bytes', str(2 << 30),
          '--controller-bytes', str(64 << 20), '--score-bytes', str(64 << 20),
          '--output-bytes', str(64 << 20), '--merge-bytes', str(64 << 20),
          '--seed-bytes', str(64 << 20), '--working-bytes', str(64 << 20),
          '--max-node-site-work', str(WORK), '--tile-sites', '4', '--workers', '1')


def quote(path):
    return json.dumps(str(path))


def number(row, name):
    value = int(row[name])
    assert 0 <= value < 1 << 64, (name, row)
    return value


def epoch(row):
    return tuple(row[key] for key in ('loci', 'moves', 'starts', 'adoptions',
                                     'next_rng', 'new_contexts', 'changed_parts',
                                     'outside_changed_rows', 'no_change'))


def summaries(output):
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


def durable_query(row):
    return tuple(row[key] for key in [*SUMMARY_NUMERIC, 'last_outcome', 'last_stop'])


def query_row(output, before=None, after=None, expected=None):
    row = one(output, 'rs_local_domain_query')
    assert row['outcome'] in ('complete', 'retained_incomplete', 'unavailable'), row
    if expected:
        assert row['outcome'] == expected, row
    for key in QUERY_NUMERIC:
        number(row, key)
    values(row, secondary_funding_role='context', secondary_reservation_additive=0)
    for role in [*ROLES, 'secondary']:
        for suffix in BUDGET_SUFFIXES:
            number(row, role + '_' + suffix)
        assert number(row, role + '_current_bytes') <= number(row, role + '_peak_bytes') <= number(row, role + '_limit_bytes')
        assert number(row, role + '_scratch_peak_bytes') <= number(row, role + '_peak_bytes')
    if before is not None:
        phase_sum = sum(number(row, 'query_' + phase + '_work') for phase in
                        ('search', 'transfer', 'identity', 'rebase', 'compile',
                         'inventory', 'verification', 'control'))
        assert number(row, 'query_work') == phase_sum == number(after, 'W_spent') - number(before, 'W_spent')
        assert number(row, 'query_work') <= WORK and number(after, 'W_spent') <= number(after, 'W_limit')
        assert number(after, 'P_spent') <= number(after, 'P_limit')
        assert number(after, 'P_spent') == number(before, 'P_spent')
        values(row, query_attempted=1, query_finished=1, secondary_drained=1,
               secondary_current_bytes=0, query_cancelled=0, query_stale=0, query_retained=1)
        assert number(row, 'reserved_bytes') >= sum(number(row, role + '_limit_bytes') for role in ROLES)
        assert number(row, 'secondary_limit_bytes') == min(number(row, role + '_limit_bytes') for role in ('context', 'primary', 'alternate'))
        gates = rows(output, 'rs_local_domain_query_gate')
        assert len(gates) == 4 and {gate['gate'] for gate in gates} == {'source', 'winner', 'round', 'final'}
        gates = {gate['gate']: gate for gate in gates}
        for gate in gates.values():
            for key in ('work', 'total', 'ua', 'classes', 'sites', 'logical_leaves', 'completed'):
                number(gate, key)
        values(gates['source'], completed=1, total=before['total'], ua=before['ua'])
        assert number(gates['winner'], 'work') <= number(row, 'query_transfer_work')
        assert sum(number(gates[gate], 'work') for gate in ('source', 'round', 'final')) <= number(row, 'query_verification_work')
        last = summaries(output)[-1]
        values(last, last_before_W=before['W_spent'], last_after_W=after['W_spent'],
               last_work=row['query_work'], last_loci=before['loci'], last_verified=1,
               last_cancelled=0)
        assert number(last, 'last_search_completed') == number(last, 'last_optimal')
        assert (row['outcome'] == 'complete') == bool(number(last, 'last_search_completed'))
        assert number(row, 'query_adopted') == number(row, 'query_published') == number(last, 'last_adopted')
        if number(row, 'query_adopted'):
            assert number(after, 'total') < number(before, 'total')
            for gate in ('winner', 'round', 'final'):
                values(gates[gate], completed=1)
    return row


def setup(source, manifest):
    text = (f'load(raw,{quote(source)});rs_fold_input(carrier,raw);drop(raw);'
            'rs_part_bank_begin(bank,carrier,clade("app368-leaf-000",16),partitioned);')
    for ordinal in range(1, 4):
        donor = source.parent / f'donor-{ordinal}.pb'
        text += (f'load(raw,{quote(donor)});rs_fold_input(incoming,raw);drop(raw);'
                 'rs_part_bank_add_chart(bank,incoming,16,16);rs_drop(incoming);')
    return (text + f'rs_conditional_chart_builder_begin(builder,bank,2,16,"M:{manifest["primary_preorder"]}");'
            f'rs_local_domain_begin(local,builder,29,2,1,{WORK},{WORK},17,23);')


def retire_inputs():
    return 'rs_drop(carrier);rs_conditional_chart_builder_drop(builder);rs_part_bank_retire(bank);'


class Runner:
    def __init__(self, args, root):
        self.args, self.root, self.children = args, root, 0

    def run(self, label, text, expected=0):
        self.children += 1
        folder = self.root / f'{self.children:02d}-{label}'
        folder.mkdir()
        (folder / 'input.larch').write_text(text)
        argv = [str(self.args.larch3), *LIMITS]
        (folder / 'argv.json').write_text(json.dumps(argv) + '\n')
        with (folder / 'stdout').open('w') as out, (folder / 'stderr').open('w') as err:
            result = subprocess.run(argv, input=text, text=True, stdout=out, stderr=err, timeout=600)
        output, error = (folder / 'stdout').read_text(), (folder / 'stderr').read_text()
        assert result.returncode == expected, (label, result.returncode, output, error)
        if expected == 0:
            assert not error, (label, error)
        return output, error


def empty(output):
    values(one(output, 'objects'), graphs=0, folds=0, has_part_bank=0,
           private_owned_bytes=0, private_reserved_bytes=0)


def positive(runner, root, source, manifest):
    initial, completed, native = (root / name for name in
                                  ('initial.local', 'queried.local', 'winner.pb'))
    text = setup(source, manifest)
    text += f'rs_local_domain_checkpoint(local,{quote(initial)});rs_local_domain_status(local);'
    text += retire_inputs() + 'rs_local_domain_drop(local);objects;'
    output, _ = runner.run('acquire-and-save', text)
    before = one(output, 'rs_local_domain_status')
    revision = number(before, 'revision')
    assert revision > 0 and number(before, 'loci') == 0
    values(before, total=manifest['seed_total'], ua=manifest['seed_ua'])
    assert manifest['known_better_total'] < manifest['seed_total']
    values(summaries(output)[-1], query_attempts=0, query_work=0, last_present=0)
    empty(output)

    # All four numeric arguments are authored expressions. The queried owner
    # comes only from a file; no producer-process native basis can survive.
    text = f'rs_local_domain_restore(resumed,{quote(initial)},0);rs_local_domain_status(resumed);'
    text += (f'const revision={revision};const budget={WORK};'
             'rs_local_domain_query(resumed,revision+0,budget-0,100000+0,8-0);'
             'rs_local_domain_status(resumed);')
    text += f'rs_local_domain_checkpoint(resumed,{quote(completed)});'
    text += 'rs_local_domain_finish(alias,resumed);rs_local_domain_drop(resumed);rs_score(alias);'
    text += f'rs_checkpoint(alias,{quote(native)});rs_drop(alias);objects;'
    output, _ = runner.run('fresh-query-and-owned-alias', text)
    status = rows(output, 'rs_local_domain_status')
    assert len(status) == 2
    restored, after = status
    assert epoch(restored) == epoch(before) == epoch(after)
    assert number(restored, 'W_spent') == number(before, 'W_spent')
    assert number(after, 'W_spent') > number(restored, 'W_spent')
    assert number(after, 'P_spent') == number(restored, 'P_spent')
    query = query_row(output, restored, after, 'complete')
    values(query, query_prefix_limit=100000, query_extra_witness_limit=8)
    assert number(query, 'loci') == 0 and number(query, 'next_rng') == number(before, 'next_rng')
    tree = decode(native.read_bytes(), manifest)
    total, ua = score(tree, manifest)
    values(one(output, 'rs_score'), total=total, ua=ua)
    values(after, total=total, ua=ua)
    # Donor1 changes only the represented primary16; its unchanged outside
    # makes known_better_total a complete-language witness bound.
    assert total <= manifest['known_better_total']
    if number(after, 'revision') != number(restored, 'revision'):
        assert total < number(restored, 'total')
    else:
        values(after, total=restored['total'], ua=restored['ua'])
    empty(output)
    completed_summary = summaries(output)[-1]

    # A distinct fresh restore starts from the same strict-gap grammar but
    # allows no prefix advances. The outer transaction may finish while its
    # finite search remains incomplete. This process has its own W/P ledger.
    text = f'rs_local_domain_restore(bounded,{quote(initial)},0);rs_local_domain_status(bounded);'
    text += f'rs_local_domain_query(bounded,{revision},{WORK},0,0);rs_local_domain_status(bounded);'
    text += 'rs_local_domain_drop(bounded);objects;'
    incomplete_output, _ = runner.run('honest-root-only-incomplete', text)
    bounded = rows(incomplete_output, 'rs_local_domain_status')
    assert len(bounded) == 2 and epoch(bounded[0]) == epoch(bounded[1]) == epoch(before)
    incomplete = query_row(incomplete_output, bounded[0], bounded[1], 'retained_incomplete')
    values(incomplete, query_prefix_limit=0, query_extra_witness_limit=0)
    values(summaries(incomplete_output)[-1], last_search_completed=0, last_optimal=0)
    assert number(bounded[1], 'P_spent') == number(bounded[0], 'P_spent')
    empty(incomplete_output)

    # A second process restores the completed diagnostic and performs the
    # permitted zero-prefix/zero-extra route with a new expected revision.
    next_revision = number(after, 'revision')
    text = f'rs_local_domain_restore(again,{quote(completed)},0);rs_local_domain_status(again);'
    text += f'rs_local_domain_query(again,{next_revision},{WORK},0,0);rs_local_domain_status(again);'
    text += 'rs_local_domain_drop(again);objects;'
    output, _ = runner.run('v2-query-diagnostic-and-root-only', text)
    status = rows(output, 'rs_local_domain_status')
    assert len(status) == 2 and epoch(status[0]) == epoch(status[1]) == epoch(after)
    assert number(status[0], 'W_spent') == number(after, 'W_spent')
    assert number(status[1], 'P_spent') == number(status[0], 'P_spent')
    assert durable_query(summaries(output)[0]) == durable_query(completed_summary)
    query_row(output, status[0], status[1])
    empty(output)
    return initial, completed, next_revision


def negatives(runner, root, initial, revision):
    command = 'rs_local_domain_query(local,1,1000,0,0)'
    head, arguments = command[:-1].split('(')
    arguments = arguments.split(',')
    for label, args in (('missing', arguments[:-1]), ('extra', [*arguments, '0'])):
        output, error = runner.run('query-arity-' + label,
                                   'help;' + head + '(' + ','.join(args) + ');', 1)
        assert not output and 'committed_commands=0;' in error
    for label, expr in (
            ('zero-revision', 'local,0,1000,0,0'),
            ('zero-work', 'local,1,0,0,0'),
            ('excess-work', 'local,1,600000000001,0,0'),
            ('overflow-prefix', 'local,1,1000,18446744073709551615+1,0')):
        output, error = runner.run(label, 'help;rs_local_domain_query(' + expr + ');', 1)
        assert not output and 'committed_commands=0;' in error
    # Refused revision is a runtime guard, after an actual restore. It must
    # report unavailable even though the preceding owner remains retained.
    text = f'rs_local_domain_restore(local,{quote(initial)},0);'
    text += f'rs_local_domain_query(local,{revision + 123},{WORK},0,0);'
    output, error = runner.run('wrong-expected-revision', text, 1)
    denied = query_row(output, expected='unavailable')
    assert error.strip()
    values(denied, query_attempted=0, query_work=0)
    assert number(denied, 'retained') == 1
    occupied = root / 'occupied.local'
    sentinel = b'App369 occupied checkpoint survives\x00'
    occupied.write_bytes(sentinel)
    text = f'rs_local_domain_restore(local,{quote(initial)},0);'
    text += f'rs_local_domain_checkpoint(local,{quote(occupied)});'
    output, error = runner.run('query-owner-no-replace', text, 1)
    values(one(output, 'rs_local_domain_checkpoint'), archive_published=0, archive_completed=0)
    assert error.strip() and occupied.read_bytes() == sentinel


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--larch3', type=Path, required=True)
    parser.add_argument('--fixture', type=Path, required=True)
    args = parser.parse_args()
    root = Path(tempfile.mkdtemp(prefix='ogi-app369-cli-'))
    runner = Runner(args, root)
    try:
        inputs = root / 'inputs'
        inputs.mkdir()
        with (root / 'fixture.stdout').open('w') as out, (root / 'fixture.stderr').open('w') as err:
            result = subprocess.run([str(args.fixture), '--emit', str(inputs)], stdout=out, stderr=err, timeout=120)
        assert result.returncode == 0
        manifest = json.loads((inputs / 'io-fixture.json').read_text())
        source = inputs / 'source.pb'
        assert decode(source.read_bytes(), manifest) == manifest['tree']
        initial, completed, revision = positive(runner, root, source, manifest)
        negatives(runner, root, initial, revision)
        assert initial.is_file() and completed.is_file()
    except BaseException:
        print('app369_cli_failure_artifacts=' + str(root), flush=True)
        raise
    print(json.dumps(dict(status='PASS', authored_query_arguments=5,
                          children=runner.children, fixture_children=1,
                          objective='independent-executed-four-state',
                          no_new_locus_credit=True, artifacts=str(root))))


if __name__ == '__main__':
    main()
