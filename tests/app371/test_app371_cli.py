#!/usr/bin/env python3
"""Independent App371 public compact-query CLI original; Root executes it."""
import argparse
import json
from pathlib import Path
import subprocess
import sys
import tempfile

PLANNED_CLI_CHILDREN = 3
OLD_COMPACT_KEYS = '''requested plan_ready responses_ready classes fixed_roots transfer_paths fixed_nodes
unary_nodes live_nodes live_arcs compile_work prepare_work selection_work evaluation_work
fixed_node_class_cells basis_node_class_cells live_node_class_cells encoding_work application_work
encodes applications response_reads cache_payload_bytes cache_capacity_bytes cache_charge_bytes
geometry_capacity_bytes preparation_scratch_peak_bytes live_plane_capacity_bytes copy_bytes'''.split()
REUSE_KEYS = '''reuse_dependency_arcs reuse_cached_operations reuse_classes reuse_capacity_bytes
reuse_charge_bytes reuse_dirty_operations reuse_dirty_arcs reuse_reads reuse_writes reuse_miss_tiles
reuse_committed_tiles reuse_requested reuse_ready reuse_fallback reuse_withdrawn'''.split()
COMPACT_KEYS = OLD_COMPACT_KEYS + REUSE_KEYS


def compact_row(output, query, old, one, classes):
    row = one(output, 'rs_local_domain_query_compact')
    # Keep the complete old ordered row prefix and require exactly the public
    # appended reuse fields. Their order is not declared by the public struct.
    assert list(row)[:len(OLD_COMPACT_KEYS)] == OLD_COMPACT_KEYS, row
    assert len(row) == len(COMPACT_KEYS) and set(row) == set(COMPACT_KEYS), row
    for key in COMPACT_KEYS:
        old.number(row, key)
    for key in ('requested', 'plan_ready', 'responses_ready'):
        assert old.number(row, key) in (0, 1), (key, row)
    assert old.number(row, 'responses_ready') <= old.number(row, 'plan_ready') <= old.number(row, 'requested')
    if old.number(row, 'plan_ready'):
        assert old.number(row, 'classes') == classes
    lines = output.splitlines()
    report = next(line for line in lines if line.startswith('rs_local_domain_query_compact '))
    operation = next(line for line in lines if line.startswith('rs_local_domain_query '))
    assert report.split()[1] == operation.split()[1]
    assert len(report.split()) == 2 + len(COMPACT_KEYS)
    # These component counters are observations within the same charged query.
    # Encoding/application may be nested: do not add them again to outer WORK.
    for key in ('compile_work', 'prepare_work', 'selection_work', 'evaluation_work',
                'encoding_work', 'application_work'):
        assert old.number(row, key) <= old.number(query, 'query_work'), (key, row, query)
    if old.number(row, 'responses_ready') or old.number(row, 'cache_capacity_bytes'):
        assert old.number(row, 'cache_payload_bytes') <= old.number(row, 'cache_capacity_bytes')
    for key in ('cache_capacity_bytes', 'cache_charge_bytes', 'geometry_capacity_bytes',
                'preparation_scratch_peak_bytes', 'live_plane_capacity_bytes'):
        assert old.number(row, key) <= old.number(query, 'reserved_bytes'), (key, row, query)
    for key in ('reuse_requested', 'reuse_ready', 'reuse_fallback', 'reuse_withdrawn'):
        assert old.number(row, key) in (0, 1), (key, row)
    assert old.number(row, 'reuse_ready') <= old.number(row, 'reuse_requested')
    if old.number(row, 'reuse_ready'):
        values = {key: old.number(row, key) for key in
                  ('plan_ready', 'responses_ready', 'reuse_fallback', 'reuse_withdrawn')}
        assert values == dict(plan_ready=1, responses_ready=1, reuse_fallback=0,
                              reuse_withdrawn=0), row
        assert old.number(row, 'reuse_classes') == classes
    if old.number(row, 'reuse_fallback'):
        assert old.number(row, 'reuse_requested') and not old.number(row, 'reuse_ready'), row
    if old.number(row, 'reuse_withdrawn'):
        assert not any(old.number(row, key) for key in
                       ('reuse_ready', 'plan_ready', 'responses_ready')), row
    assert old.number(row, 'reuse_capacity_bytes') <= 64 << 20, row
    assert old.number(row, 'reuse_capacity_bytes') <= old.number(row, 'reuse_charge_bytes'), row
    for key in ('reuse_capacity_bytes', 'reuse_charge_bytes'):
        assert old.number(row, key) <= old.number(query, 'reserved_bytes'), (key, row, query)
    # Reuse is optional. These old three scientific calls promise no hit count,
    # speedup, machine-copy formula, or nonzero cache on a root-closed query.
    # Capacity is recorded at live preparation, not provider occupancy on return.
    # No equality with any query *_current_bytes field is meaningful here.
    print('App371 compact_observation=' + json.dumps(row, sort_keys=True), flush=True)
    return row


class Runner:
    def __init__(self, args, root, limits):
        self.args, self.root, self.limits = args, root, limits
        self.entered = self.returned = self.verified = 0
        self.last_label = None

    def run(self, label, text):
        folder = self.root / f'{self.entered + 1:02d}-{label}'
        folder.mkdir()
        (folder / 'input.larch').write_text(text, encoding='ascii')
        argv = [str(self.args.larch3), *self.limits]
        (folder / 'argv.json').write_text(json.dumps(argv) + '\n')
        self.entered += 1
        self.last_label = label
        print(f'App371 cli_enter={self.entered} role={label}', flush=True)
        with (folder / 'stdout').open('w') as out, (folder / 'stderr').open('w') as err:
            result = subprocess.run(argv, input=text, text=True, stdout=out, stderr=err, timeout=300)
        self.returned += 1
        output, error = (folder / 'stdout').read_text(), (folder / 'stderr').read_text()
        assert result.returncode == 0 and not error, (label, result.returncode, output, error)
        return output

    def confirm(self, label):
        assert label == self.last_label and self.verified + 1 == self.returned == self.entered
        self.verified += 1
        print(f'App371 cli_verified={self.verified} role={label}', flush=True)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--larch3', type=Path, required=True)
    parser.add_argument('--fixture', type=Path, required=True)
    parser.add_argument('--completed-cli-dir', type=Path, required=True)
    parser.add_argument('--oracle-dir', type=Path, required=True)
    args = parser.parse_args()
    # Only Root running this original imports the completed App370/369 support.
    # The author has not imported, executed or AST-parsed any of these modules.
    sys.path.insert(0, str(args.completed_cli_dir.resolve()))
    import test_app370_cli as old
    sys.path.insert(0, str(args.oracle_dir.resolve()))
    from io_completed_oracle import decode, one, rows, score, values

    root = Path(tempfile.mkdtemp(prefix='ogi-app371-cli-'))
    runner = Runner(args, root, old.LIMITS)
    fixture_entered = fixture_returned = fixture_verified = 0
    status = 'FAILED_PREFIX'
    try:
        inputs = root / 'inputs'
        inputs.mkdir()
        argv = [str(args.fixture), '--emit', str(inputs)]
        (root / 'fixture.argv.json').write_text(json.dumps(argv) + '\n')
        fixture_entered = 1
        print('App371 fixture_enter=1', flush=True)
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

        initial, queried, owned, reloaded = (root / name for name in
                                           ('initial.local', 'queried.local', 'owned.pb', 'restored.pb'))
        text = old.setup(source, manifest)
        text += f'rs_local_domain_checkpoint(local,{old.quote(initial)});rs_local_domain_status(local);'
        text += ('rs_drop(carrier);rs_conditional_chart_builder_drop(builder);'
                 'rs_part_bank_retire(bank);rs_local_domain_drop(local);objects;')
        output = runner.run('save-original-owner', text)
        before = one(output, 'rs_local_domain_status')
        values(before, total=788, ua=0, loci=0)
        revision = old.number(before, 'revision')
        assert revision > 0
        values(old.summary_rows(output, rows)[-1], query_attempts=0, query_work=0, last_present=0)
        old.empty(output, one, values)
        runner.confirm('save-original-owner')

        text = f'rs_local_domain_restore(live,{old.quote(initial)},0);rs_local_domain_status(live);'
        text += (f'const revision={revision};const budget={old.WORK};'
                 'rs_local_domain_query(live,revision+0,budget-0,100000+0,8-0);rs_local_domain_status(live);')
        text += f'rs_local_domain_checkpoint(live,{old.quote(queried)});'
        text += 'rs_local_domain_finish(point,live);rs_local_domain_drop(live);rs_score(point);'
        text += f'rs_checkpoint(point,{old.quote(owned)});rs_drop(point);objects;'
        output = runner.run('fresh-owner-complete-compact-query', text)
        states = rows(output, 'rs_local_domain_status')
        assert len(states) == 2
        restored, after = states
        assert old.epoch(restored) == old.epoch(before) and restored['W_spent'] == before['W_spent']
        query, completed_summary, _ = old.query_checks(
            output, restored, after, one, rows, values, classes, 'complete')
        values(query, query_prefix_limit=100000, query_extra_witness_limit=8)
        compact = compact_row(output, query, old, one, classes)
        values(compact, requested=1, plan_ready=1, responses_ready=1, classes=4)
        assert old.number(after, 'W_spent') > old.number(restored, 'W_spent')
        first_tree = decode(owned.read_bytes(), manifest)
        first_score = score(first_tree, manifest)
        values(one(output, 'rs_score'), total=first_score[0], ua=first_score[1])
        values(after, total=first_score[0], ua=first_score[1])
        assert first_score[0] <= 591 and first_score[1] <= first_score[0]
        if old.number(after, 'revision') != old.number(restored, 'revision'):
            assert first_score[0] < old.number(restored, 'total')
        else:
            values(after, total=restored['total'], ua=restored['ua'])
        old.empty(output, one, values)
        runner.confirm('fresh-owner-complete-compact-query')

        next_revision = old.number(after, 'revision')
        text = f'rs_local_domain_restore(again,{old.quote(queried)},0);rs_local_domain_status(again);'
        text += f'rs_local_domain_query(again,{next_revision},{old.WORK},0,0);rs_local_domain_status(again);'
        text += 'rs_local_domain_finish(point,again);rs_local_domain_drop(again);rs_score(point);'
        text += f'rs_checkpoint(point,{old.quote(reloaded)});rs_drop(point);objects;'
        output = runner.run('restored-v2-fresh-query', text)
        states = rows(output, 'rs_local_domain_status')
        assert len(states) == 2 and old.epoch(states[0]) == old.epoch(after)
        assert states[0]['W_spent'] == after['W_spent']
        assert old.durable_summary(old.summary_rows(output, rows)[0]) == old.durable_summary(completed_summary)
        query, _, _ = old.query_checks(output, states[0], states[1], one, rows, values, classes)
        values(query, query_prefix_limit=0, query_extra_witness_limit=0, query_adopted=0)
        compact_row(output, query, old, one, classes)
        # A root-closed current call can omit compact preparation. Restored
        # historical summaries and ready flags are not a live response cache.
        second_score = score(decode(reloaded.read_bytes(), manifest), manifest)
        assert second_score == first_score
        values(one(output, 'rs_score'), total=second_score[0], ua=second_score[1])
        values(states[1], total=second_score[0], ua=second_score[1])
        old.empty(output, one, values)
        runner.confirm('restored-v2-fresh-query')

        assert runner.entered == runner.returned == runner.verified == PLANNED_CLI_CHILDREN
        assert fixture_entered == fixture_returned == fixture_verified == 1
        assert initial.is_file() and queried.is_file() and owned.is_file() and reloaded.is_file()
        status = 'PASS'
    except BaseException:
        print('app371_cli_failure_artifacts=' + str(root), flush=True)
        raise
    finally:
        print(json.dumps(dict(case='app371-compact-cli', status=status,
                              cli_entered=runner.entered, cli_returned=runner.returned,
                              cli_verified=runner.verified, planned_cli_children=PLANNED_CLI_CHILDREN,
                              fixture_entered=fixture_entered, fixture_returned=fixture_returned,
                              fixture_verified=fixture_verified, planned_fixture_children=1,
                              count_scope='actual subprocess entries, returns and fully checked children; no internal compact-step census',
                              exact_compact_counts_required=False, pruning_gain_required=False,
                              no_new_locus_credit=True, artifacts=str(root)), sort_keys=True), flush=True)


if __name__ == '__main__':
    main()
