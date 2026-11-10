#!/usr/bin/env python3
"""Root-only authored seven-command and fresh-process CLI original.

No author has imported or executed this program. Complete original observations
and the independent four-state objective are checked in io_cli_oracle.py.
"""
import argparse
import json
from pathlib import Path
import re
import subprocess
import tempfile

from io_cli_oracle import decode, one, rows, score, values

WORK = 4_000_000_000
COMMANDS = frozenset('rs_local_domain_' + name for name in
                     ('begin', 'advance', 'status', 'finish', 'drop', 'checkpoint', 'restore'))
SHARED_NUMERIC = frozenset('''revision leaves sites classes ports partitions contexts
logical_local_entries legacy_donors carrier_handles whole_backings loci moves starts adoptions
next_rng total ua new_contexts changed_parts no_change outside_changed_rows retired_ports
retired_contexts W_limit W_spent P_limit P_spent work copy_bytes domain_current_bytes
domain_peak_bytes controller_current_bytes ready completed retained boundary_published cancelled'''.split())
PERSISTENCE_NUMERIC = frozenset('''persistence_work bytes identity_work value_work epoch_work
rebuild_work persistence_copy_bytes extra_P archive_completed archive_published restored
temporary_created temporary_cleaned archive_cancelled reserved_bytes total_ns'''.split())
LOCUS_NUMERIC = frozenset('''ordinal initial_rng next_rng moves starts new_contexts changed_parts
adopted outside_changed no_change detail_available committed'''.split())
LOCUS_DETAIL = frozenset('''total ua selected_cut starts_attempted starts_finished start_duplicates
endpoint_duplicates requested_workers used_workers'''.split())
ERROR_NAMES = frozenset(('none', 'io', 'malformed', 'overflow', 'resource_limit',
                         'unsupported', 'invalid_graph'))
LIMITS = ('--memory-bytes', str(256 << 20), '--aggregate-bytes', str(2 << 30),
          '--controller-bytes', str(64 << 20), '--score-bytes', str(64 << 20),
          '--output-bytes', str(64 << 20), '--merge-bytes', str(64 << 20),
          '--seed-bytes', str(64 << 20), '--working-bytes', str(64 << 20),
          '--max-node-site-work', str(WORK), '--tile-sites', '4', '--workers', '1')


def quote(path):
    return json.dumps(str(path))


def number(row, *names):
    present = [name for name in names if name in row]
    assert len(present) == 1, (names, row)
    return int(row[present[0]])


def ledger(row):
    return number(row, 'W_spent'), number(row, 'P_spent')


def durable(row):
    names = ('revision', 'loci', 'moves', 'starts', 'adoptions', 'next_rng',
             'total', 'ua', 'new_contexts', 'changed_parts', 'outside_changed_rows', 'no_change')
    return tuple(row[name] for name in names)


def numeric_schema(row, required):
    assert required <= row.keys(), (required - row.keys(), row)
    for name in required:
        value = int(row[name])
        assert 0 <= value < 1 << 64, (name, value, row)


def members_schema(row):
    assert 'members' in row
    members = tuple(map(int, row['members'].split(',')))
    assert members and all(0 <= leaf < 32 for leaf in members)
    assert tuple(sorted(set(members))) == members, row


def response_schemas(output):
    observed = set()
    for tag in COMMANDS:
        for row in rows(output, tag):
            observed.add(tag)
            numeric_schema(row, SHARED_NUMERIC)
            for flag in ('ready', 'completed', 'retained', 'boundary_published', 'cancelled'):
                assert int(row[flag]) in (0, 1)
            if tag in ('rs_local_domain_checkpoint', 'rs_local_domain_restore'):
                numeric_schema(row, PERSISTENCE_NUMERIC)
                for flag in ('archive_completed', 'archive_published', 'restored',
                             'temporary_created', 'temporary_cleaned', 'archive_cancelled'):
                    assert int(row[flag]) in (0, 1)
            else:
                assert row['status'] in ('complete', 'retained_incomplete', 'unavailable')
                assert row['local_authority'] == 'structural_contextual'
                assert row['whole_authority'] in ('current_fresh_verified', 'unavailable')
                assert row['stop_error'] in ERROR_NAMES
                if int(row['ready']):
                    assert row['whole_authority'] == 'current_fresh_verified'
                assert row.get('handle')
                numeric_schema(row, frozenset(('reserved_bytes', 'source_preparation_work',
                                              'total_ns', 'workspace_published')))
    for row in rows(output, 'rs_local_domain_locus'):
        numeric_schema(row, LOCUS_NUMERIC)
        members_schema(row)
        for flag in ('adopted', 'outside_changed', 'no_change', 'detail_available', 'committed'):
            assert int(row[flag]) in (0, 1)
        if int(row['detail_available']):
            numeric_schema(row, LOCUS_DETAIL)
    for row in rows(output, 'rs_local_domain_changed_part'):
        numeric_schema(row, frozenset(('locus', 'part')))
        members_schema(row)
    return observed


class Runner:
    def __init__(self, args, root):
        self.args, self.root, self.children = args, root, 0
        self.commands = set()

    def run(self, label, text, expected=0, extra=()):
        self.children += 1
        folder = self.root / f'{self.children:03d}-{label}'
        folder.mkdir()
        (folder / 'input.larch').write_text(text)
        argv = [str(self.args.larch3), *LIMITS, *extra]
        (folder / 'argv.json').write_text(json.dumps(argv) + '\n')
        with (folder / 'stdout').open('w') as out, (folder / 'stderr').open('w') as err:
            result = subprocess.run(argv, input=text, text=True, stdout=out, stderr=err, timeout=600)
        output, error = (folder / 'stdout').read_text(), (folder / 'stderr').read_text()
        assert result.returncode == expected, (label, result.returncode, output, error)
        if expected == 0:
            assert not error, (label, error)
        self.commands.update(response_schemas(output))
        return output, error


def setup(source, manifest):
    primary = manifest['primary_preorder']
    return (f'load(raw,{quote(source)});rs_fold_input(carrier,raw);drop(raw);'
            'rs_part_bank_begin(bank,carrier,clade("app368-leaf-000",16),partitioned);'
            f'rs_conditional_chart_builder_begin(builder,bank,2,16,"M:{primary}");')


def begin(name='local', loci=2, starts=1, w=WORK, p=WORK, ws=17, ps=23):
    return f'rs_local_domain_begin({name},builder,19,{loci},{starts},{w},{p},{ws},{ps});'


def retire_legacy():
    return 'rs_drop(carrier);rs_conditional_chart_builder_drop(builder);rs_part_bank_retire(bank);'


def empty(output):
    values(one(output, 'objects'), graphs=0, folds=0, has_part_bank=0,
           private_owned_bytes=0, private_reserved_bytes=0)


def positive(runner, root, source, manifest):
    snapshots = []
    for control in range(2):
        saved, point = root / f'prefix-{control}.local', root / f'final-{control}.pb'
        # Two differently authored PATH literal owners in one source exercise
        # exact ownership; the unused constant precedes the selected path.
        wrong = root / f'wrong-owner-{control}.local'
        text = setup(source, manifest) + begin()
        text += 'rs_local_domain_status(local);rs_local_domain_advance(local,1);'
        text += f'const unused={quote(wrong)};const selected={quote(saved)};'
        text += 'rs_local_domain_checkpoint(local,selected);rs_local_domain_status(local);'
        text += retire_legacy() + 'rs_local_domain_drop(local);objects;'
        output, _ = runner.run(f'prefix-control-{control}', text)
        assert saved.is_file() and not wrong.exists()
        status = rows(output, 'rs_local_domain_status')
        assert len(status) == 2
        initial, prefix = status
        w0, p0 = ledger(initial)
        w1, p1 = ledger(prefix)
        assert w0 >= 17 and p0 >= 23 and w1 > w0 and p1 > p0
        checkpoint = one(output, 'rs_local_domain_checkpoint')
        assert number(checkpoint, 'persistence_work') > 0
        empty(output)
        # New process: there are no load/BANK/builder commands or donor paths.
        text = f'const selected={quote(saved)};rs_local_domain_restore(resumed,selected,0);'
        text += 'rs_local_domain_status(resumed);rs_local_domain_advance(resumed,1);'
        text += 'rs_local_domain_finish(winner,resumed);rs_local_domain_status(resumed);'
        text += f'rs_score(winner);rs_checkpoint(winner,{quote(point)});'
        text += 'rs_local_domain_drop(resumed);rs_drop(winner);objects;'
        output, _ = runner.run(f'donor-free-resume-control-{control}', text)
        restore = one(output, 'rs_local_domain_restore')
        values(restore, extra_P=number(restore, 'persistence_work'))
        statuses = rows(output, 'rs_local_domain_status')
        assert len(statuses) == 2 and durable(statuses[0]) == durable(prefix)
        wr, pr = ledger(statuses[0])
        assert wr == w1 and pr == p1 + number(restore, 'persistence_work')
        wf, pf = ledger(statuses[1])
        assert wf >= wr and pf >= pr and wf <= WORK and pf <= WORK
        tree = decode(point.read_bytes(), manifest)
        total, ua = score(tree, manifest)
        values(one(output, 'rs_score'), total=total, ua=ua)
        values(statuses[1], total=total, ua=ua)
        assert number(statuses[1], 'loci') == 2
        empty(output)
        snapshots.append((saved.read_bytes(), point.read_bytes(), durable(statuses[1]), ledger(statuses[1])))
    # Declared independent replay uses its own ledger; neither run borrows work
    # credit or fresh-locus coverage from the other.
    assert snapshots[0] == snapshots[1]


def numeric_and_arity_negatives(runner, source, manifest):
    for label, command in (
            ('loci-zero', begin(loci=0)),
            ('loci-seventeen', begin(loci=17)),
            ('starts-zero', begin(starts=0)),
            ('starts-eleven', begin(starts=11)),
            ('work-ceiling', begin(w=600_000_000_001)),
            ('persistence-ceiling', begin(p=600_000_000_001)),
            ('work-spent', begin(w=1, ws=2)),
            ('persistence-spent', begin(p=1, ps=2))):
        output, error = runner.run(label, 'help;' + setup(source, manifest) + command, 1)
        assert not output and error and 'committed_commands=0;' in error
    # Every authored command is checked for missing/extra arguments. This also
    # guards RESTORE's caller-held debit position and FINISH's OUT,NAME order.
    valid = (
        'rs_local_domain_begin(local,builder,19,2,1,1000,2000,3,4)',
        'rs_local_domain_advance(local,1)', 'rs_local_domain_status(local)',
        'rs_local_domain_finish(out,local)', 'rs_local_domain_drop(local)',
        'rs_local_domain_checkpoint(local,"/tmp/unrun")',
        'rs_local_domain_restore(local,"/tmp/unrun",0)')
    for ordinal, command in enumerate(valid):
        head, args = command.split('(', 1)
        args = args[:-1].split(',')
        for change, altered in (('missing', args[:-1]), ('extra', [*args, '0'])):
            text = 'help;' + head + '(' + ','.join(altered) + ');'
            output, error = runner.run(f'arity-{ordinal}-{change}', text, 1)
            assert not output and 'committed_commands=0;' in error
    for label, command in (
            ('name-string', 'rs_local_domain_status("local");'),
            ('path-object', 'rs_local_domain_checkpoint(local,carrier);'),
            ('restore-order', 'rs_local_domain_restore(local,0,"/tmp/unrun");'),
            ('checkpoint-order', 'rs_local_domain_checkpoint("/tmp/unrun",local);'),
            ('debit-overflow', 'rs_local_domain_restore(local,"/tmp/unrun",18446744073709551615+1);')):
        output, error = runner.run(label, 'help;' + command, 1)
        assert not output and 'committed_commands=0;' in error


def publication_and_name_guards(runner, root, source, manifest):
    occupied = root / 'occupied.local'
    sentinel = b'App368 independent occupied output\x00survives'
    occupied.write_bytes(sentinel)
    text = setup(source, manifest) + begin()
    text += f'rs_local_domain_checkpoint(local,{quote(occupied)});'
    output, error = runner.run('no-replace-checkpoint', text, 1)
    failed = one(output, 'rs_local_domain_checkpoint')
    values(failed, archive_completed=0, archive_published=0)
    if int(failed['temporary_created']):
        values(failed, temporary_cleaned=1)
    assert occupied.read_bytes() == sentinel and error.strip()
    assert rows(output, 'rs_local_domain_begin')
    for label, command in (
            ('existing-fold', begin(name='carrier')),
            ('existing-builder', begin(name='builder')),
            ('existing-bank', begin(name='bank')),
            ('duplicate-local', begin() + begin()),
            ('finish-existing', begin() + 'rs_local_domain_finish(carrier,local);'),
            ('stale-after-drop', begin() + 'rs_local_domain_drop(local);rs_local_domain_status(local);')):
        _, error = runner.run(label, setup(source, manifest) + command, 1)
        assert error.strip()


def failed_restore_debits(runner, root):
    # A single immutable checkpoint is retried in fresh processes. Its bad
    # checksum causes real read/validation work, surfaced even on failure.
    original = (root / 'prefix-0.local').read_bytes()
    assert len(original) > 40
    malformed = root / 'same-malformed-checkpoint.local'
    corrupted = bytearray(original)
    corrupted[24] ^= 0x40
    malformed.write_bytes(corrupted)
    extra = 0
    for attempt in range(2):
        output, error = runner.run(f'failed-restore-prefix-{attempt}',
                                   f'rs_local_domain_restore(absent,{quote(malformed)},{extra});', 1)
        text = output + '\n' + error
        observed = re.findall(r'\bextra_P=(\d+)\b', text)
        assert observed and len(set(observed)) == 1, text
        updated = int(observed[0])
        assert updated > extra, (attempt, extra, updated, text)
        extra = updated
        assert malformed.read_bytes() == corrupted
    return extra


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--larch3', type=Path, required=True)
    parser.add_argument('--fixture', type=Path, required=True)
    args = parser.parse_args()
    root = Path(tempfile.mkdtemp(prefix='ogi-app368-cli-'))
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
        positive(runner, root, source, manifest)
        numeric_and_arity_negatives(runner, source, manifest)
        publication_and_name_guards(runner, root, source, manifest)
        failed_extra = failed_restore_debits(runner, root)
        assert runner.commands == COMMANDS
    except BaseException:
        print('app368_cli_failure_artifacts=' + str(root), flush=True)
        raise
    print(json.dumps(dict(status='PASS', authored_commands=7, children=runner.children,
                          fixture_children=1, fresh_failed_restore_extra_P=failed_extra,
                          observations='complete-original-names-coordinates-masks-reference',
                          objective='independent-executed-four-state', artifacts=str(root))))


if __name__ == '__main__':
    main()
