#!/usr/bin/env python3
"""Independent App350 serial CLI, paired archives, and owned whole witnesses.

Authored from the frozen public packets and pinned CLOSED C317 fixtures only.
ROOT may run this file after the source-first review/install barrier. Importing
this module does not import or execute any scientific fixture/oracle. Ordinary
archive checks establish framing/identity/shape, not forged-history proof.
"""
import argparse
import hashlib
import importlib
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

MIB = 1 << 20
MAX64 = (1 << 64) - 1
WORK = 1000000000
PREFIX_CAP = 1000
LIMITS = ("--memory-bytes", str(64*MIB), "--aggregate-bytes", str(512*MIB),
          "--controller-bytes", str(32*MIB), "--score-bytes", str(16*MIB),
          "--output-bytes", str(16*MIB), "--merge-bytes", str(32*MIB),
          "--seed-bytes", str(16*MIB), "--working-bytes", str(16*MIB),
          "--max-node-site-work", str(WORK), "--tile-sites", "3",
          "--workers", "1", "--storage", "chain")
CALL_PLAN = {"producer_old_control_and_four_boundaries": 1,
             "paired_bank_fresh_restores": 4, "owned_only_reload": 1,
             "hard_prefix_witness_and_root_precedence": 1,
             "frozen_work_hard_stop": 1, "allocation_rejection": 1,
             "seven_finite_archive_rejections": 7,
             "no_replace_rollback": 1, "exact_frozen_budget_rejection": 1,
             "once_commit_all_seven_including_passive": 1,
             "all_seven_declared_grammar_check": 1,
             "late_invalid_statement_atomicity": 1}
EXPECTED_CHILDREN = sum(CALL_PLAN.values())
CONTRACT = None
literal = None


def quote(value):
    return json.dumps(str(value))


def load(path, name):
    return f'load(raw,{quote(path)});rs_fold_input({name},raw);drop(raw);'


def setup(paths, domain):
    # The closed App310 builder: duplicate donor admission must stay a no-op.
    return (load(paths[0], "carrier") + load(paths[1], "donor") +
            f'rs_part_bank_begin(bank,carrier,clade({quote(domain.anchor)},3),partitioned);'
            'rs_part_bank_add(bank,donor);rs_part_bank_add(bank,donor);'
            'rs_drop(carrier);rs_drop(donor);')


def fnv(data):
    result = 14695981039346656037
    for byte in data:
        result = ((result ^ byte) * 1099511628211) & MAX64
    return result


def reseal(data):
    """Repair integrity after one declared structural mutation, not history."""
    value = bytearray(data)
    struct.pack_into('<QQ', value, len(value)-24, len(value)-24, fnv(value[:-24]))
    return bytes(value)


def changed_word(data, offset, value, seal=True):
    result = bytearray(data)
    struct.pack_into('<Q', result, offset, value)
    return reseal(result) if seal else bytes(result)


class Reader:
    def __init__(self, data):
        self.data, self.at = data, 0

    def raw(self, size):
        assert 0 <= size <= len(self.data)-self.at
        result = self.data[self.at:self.at+size]
        self.at += size
        return result

    def word(self):
        return struct.unpack('<Q', self.raw(8))[0]

    def words(self, count):
        assert 0 <= count <= (len(self.data)-self.at)//8
        return tuple(self.word() for _ in range(count))

    def blob(self):
        return self.raw(self.word())

    def done(self):
        assert self.at == len(self.data)


def frame(path, domain, completed):
    """Full declared framing; exact ordered snapshot and active LOCAL cursor.

    Node IDs are inspected in their saved source order and reconstruct the
    declared original topology. No guessed native numbering, pointer identity,
    checksum-only source match, or product-sized prefix frontier is used.
    """
    data = path.read_bytes()
    assert 24 < len(data) <= MIB
    assert data[:8] == b'L3CHART\0'
    assert struct.unpack_from('<QQ', data, 8) == (1, 7)
    assert data[-8:] == b'L3CHEND\0'
    body_bytes, checksum = struct.unpack_from('<QQ', data, len(data)-24)
    assert body_bytes == len(data)-24 and checksum == fnv(data[:body_bytes])
    sections, offsets, at = {}, {}, 24
    for expected in range(1, 8):
        assert at+16 <= body_bytes
        tag, length = struct.unpack_from('<QQ', data, at)
        assert tag == expected and length <= body_bytes-at-16
        offsets[tag] = at+16
        sections[tag] = data[at+16:at+16+length]
        at += 16+length
    assert at == body_bytes

    c = Reader(sections[1])
    config = dict(zip(CONTRACT['wire']['sections'][0]['fields'], c.words(16)))
    config['storage_backend'], config['force_hash_collisions'] = c.words(2)
    c.done()
    assert (config['max_work'], config['band_min'], config['band_max']) == (WORK, *domain.band)
    assert (config['max_prefixes'], config['max_extra_witnesses']) == (PREFIX_CAP, 1)
    assert tuple(config[k] for k in ('domain_limit_bytes', 'query_limit_bytes',
                                    'primary_limit_bytes', 'alternate_limit_bytes')) == (32*MIB, 16*MIB, 16*MIB, 16*MIB)

    c = Reader(sections[2])
    controller = dict(zip(CONTRACT['wire']['sections'][1]['fields'], c.words(8)))
    c.done()
    assert controller['phase'] == 1 and controller['prefixes_completed'] == completed
    assert controller['retained_budget'] in (1, 2)

    c = Reader(sections[3])
    records = {}
    declarations = CONTRACT['wire']['sections'][2]['records']
    assert c.word() == len(declarations) == 7
    for declaration in declarations:
        assert c.word() == declaration['id']
        enums = dict(zip(declaration['enum_prefix'], c.words(len(declaration['enum_prefix']))))
        flags = c.word()
        assert flags < (1 << len(declaration['flags_low_to_high']))
        assert c.word() == len(declaration['u64_fields_in_order'])
        numbers = dict(zip(declaration['u64_fields_in_order'], c.words(len(declaration['u64_fields_in_order']))))
        records[declaration['id']] = dict(enums=enums, flags=flags, numbers=numbers)
    c.done()
    search = records[1]['numbers']
    assert controller['work'] == controller['admission_work']+search['work'] <= config['max_work']
    assert records[3]['numbers']['part_count'] == len(domain.parts)
    assert all(search[k] == 0 for k in ('prefix_trace_rows', 'trace_copy_bytes',
                                      'trace_capacity_bytes', 'trace_charge_bytes'))

    c = Reader(sections[4])
    source_count = c.word()
    assert source_count == 2  # separate carrier0, one actually admitted donor1
    alias_offset = offsets[4]+c.at
    aliases = c.words(source_count)
    assert aliases == (0, 1)
    for ordinal, representative in enumerate(aliases):
        assert representative <= ordinal and aliases[representative] == representative
    leaves, sites, classes = c.words(3)
    names = tuple(name.encode() for name in sorted(domain.masks))
    assert (leaves, sites, classes) == (len(names), 3, len(domain.classes))
    assert c.blob() == literal.whole.wire.IDENTITY
    assert tuple(c.blob() for _ in range(leaves)) == names
    assert c.raw(sites) == bytes(b'ACGT'.index(base) for base in domain.reference)
    site_classes = c.words(sites)
    expected_site_classes = tuple(next(index for index, pattern in enumerate(domain.classes)
                                      if pattern['key'] == (base, tuple(domain.masks[name.decode()][site] for name in names)))
                                  for site, base in enumerate(domain.reference))
    assert site_classes == expected_site_classes
    for pattern in domain.classes:
        representative, weight, reference = c.words(3)
        assert (representative, weight, reference) == (pattern['site']+1, pattern['weight'], b'ACGT'.index(pattern['key'][0]))
        assert c.raw(leaves) == bytes(pattern['key'][1])
    assert sum(pattern['weight'] for pattern in domain.classes) == sites
    source_nodes = []
    for expected in (domain.carrier, domain.donor):
        nodes, root = c.words(2)
        assert nodes == 2*leaves-1 and root < nodes
        built, used_leaves = [], []
        for node in range(nodes):
            logical_leaf, children = c.words(2)
            assert children in (0, 2)
            if children:
                assert logical_leaf == MAX64
                children_ids = c.words(children)
                assert all(child < node for child in children_ids)
                built.append(tuple(built[child] for child in children_ids))
            else:
                assert logical_leaf < leaves
                used_leaves.append(logical_leaf)
                built.append(names[logical_leaf].decode())
        assert sorted(used_leaves) == list(range(leaves)) and built[root] == expected
        source_nodes.append(tuple(built))
    c.done()

    c = Reader(sections[5])
    port_count, partition_count, option_count, hierarchy_count = c.words(4)
    assert port_count == hierarchy_count == len(domain.parts)
    assert max(partition_count, option_count) <= len(sections[5])//8
    ports = tuple(c.words(5) for _ in range(port_count))
    partitions = tuple(c.words(12) for _ in range(partition_count))
    options = tuple(c.words(2) for _ in range(option_count))
    hierarchy = tuple(c.words(4) for _ in range(hierarchy_count))
    c.done()
    for ordinal, (port, wanted, radix) in enumerate(zip(ports, domain.parts, domain.radices)):
        cut, count, begin, size, derivations = port
        assert cut < len(source_nodes[0]) and literal.whole.members(source_nodes[0][cut]) == wanted
        assert count == len(wanted) and begin+size <= partition_count and derivations == radix
        assert hierarchy[ordinal][:3] == (ordinal, domain.selection['parents'][ordinal], domain.selection['depths'][ordinal])
    for partition in partitions:
        left, right, nl, nr, part, local, ll, rl, lo, ro, rank, count = partition
        assert part < port_count and left+nl <= option_count and right+nr <= option_count
        assert local < ports[part][3] and ll > 0 and rl > 0
        assert (nl, nr, count) == (lo, ro, lo*ro) and rank+count <= ports[part][4]
    for representative, node in options:
        assert representative < source_count and aliases[representative] == representative
        assert node < len(source_nodes[representative])

    c = Reader(sections[6])
    frame_count, active, selections = c.words(3)
    assert frame_count == selections == port_count and active < frame_count
    frames = tuple(c.words(4) for _ in range(frame_count))
    selected = tuple(c.words(3) for _ in range(selections))
    c.done()
    next_row = literal.run(domain, PREFIX_CAP, 1)['rows'][completed]
    assert controller['next_depth'] == active+1 == next_row['depth']
    assert controller['next_ordinal'] == frames[active][0] == next_row['ordinal']
    assert frames[0][1:3] == (0, 1)
    for depth, (next_ordinal, rank, available, identity) in enumerate(frames):
        assert next_ordinal <= domain.radices[depth] and available in (0, 1) and identity in (0, 1)
        assert available or rank == 0  # unavailable GLOBAL rank is canonical zero
        if depth <= active:
            assert next_ordinal < domain.radices[depth] if depth == active else next_ordinal > 0
            if depth:
                parent = frames[depth-1]
                expected_rank = parent[1]*domain.radices[depth-1]+parent[0]-1
                expected_available = bool(parent[2]) and expected_rank <= MAX64
                assert available == expected_available and rank == (expected_rank if expected_available else 0)
            assert bool(identity) == (not any(next_row['digits'][:depth]))
            assert (next_ordinal if depth == active else next_ordinal-1) == next_row['digits'][depth]
    for ordinal, coordinate in enumerate(selected):
        assert coordinate in [row['coordinates'] for row in domain.alternatives[ordinal]]

    c = Reader(sections[7])
    role, count = c.words(2)
    assert count == port_count and role == controller['retained_budget']
    incumbent = tuple(c.words(3) for _ in range(count))
    total, ua = c.words(2)
    c.done()
    truth = literal.run(domain, completed, 1)
    assert incumbent == tuple(domain.alternatives[index][digit]['coordinates'] for index, digit in enumerate(truth['selected']))
    assert (total, ua) == (truth['verification']['total'], truth['verification']['ua'])
    assert role == 1+truth['improvements'] % 2
    return dict(raw=data, offsets=offsets, config=config, controller=controller,
                search=search, records=records, frames=frames, active=active,
                aliases=aliases, alias_offset=alias_offset, total=total, ua=ua,
                sha256=hashlib.sha256(data).hexdigest())


class ChartSessionCli(unittest.TestCase):
    children = 0

    def invoke(self, label, program, flags=(), check=False):
        type(self).children += 1
        record = self.root/f'{type(self).children:02d}-{label}'
        record.mkdir()
        script = record/'submission.larch'
        script.write_text(program, encoding='ascii')
        command = [str(OPTIONS.larch3), *LIMITS, *flags,
                   '--script-mode', 'submission', '--script', str(script)]
        if check:
            command.append('--check')
        (record/'argv.json').write_text(json.dumps(command, indent=2)+'\n')
        try:
            actual = subprocess.run(command, input=b'', capture_output=True, timeout=60)
        except subprocess.TimeoutExpired as error:
            (record/'stdout.bin').write_bytes(error.stdout or b'')
            (record/'stderr.bin').write_bytes(error.stderr or b'')
            (record/'timeout.txt').write_text('subprocess.run killed and reaped child\n')
            raise
        (record/'stdout.bin').write_bytes(actual.stdout)
        (record/'stderr.bin').write_bytes(actual.stderr)
        (record/'returncode.txt').write_text(str(actual.returncode)+'\n')
        print(f'chart_session_cli child={type(self).children} label={label} exit={actual.returncode} artifacts={record}', flush=True)
        return subprocess.CompletedProcess(actual.args, actual.returncode,
                                           actual.stdout.decode('utf-8', 'replace'),
                                           actual.stderr.decode('utf-8', 'replace'))

    @staticmethod
    def rows(actual, command):
        rows = []
        for line in actual.stdout.splitlines():
            if not line.startswith(command+' '):
                continue
            pairs = [word.split('=', 1) for word in line.split() if '=' in word]
            assert len(pairs) == len({key for key, _ in pairs}), line
            rows.append(dict(pairs))
        return rows

    def one(self, actual, command):
        rows = self.rows(actual, command)
        self.assertEqual(len(rows), 1, actual.stdout+actual.stderr)
        return rows[0]

    def values(self, row, **expected):
        self.assertEqual({key: row[key] for key in expected}, {key: str(value) for key, value in expected.items()})

    def row_shape(self, row, persistence=False):
        declared = CONTRACT['cli']
        prefix = ['phase', 'status', 'scope', 'trusted_saved_computation'] if persistence else ['phase', 'stop', 'status', 'outcome', 'scope']
        keys = declared['persistence_keys_in_order' if persistence else 'control_keys_in_order']
        self.assertEqual(list(row), prefix+keys)
        self.assertGreater(int(row['session']), 0)
        self.assertGreater(int(row['bank_generation']), 0)
        for key in keys:
            self.assertTrue(row[key].isdigit(), (key, row[key]))
            self.assertLessEqual(int(row[key]), MAX64)

    def empty(self, actual):
        self.assertEqual((actual.returncode, actual.stderr), (0, ''), actual.stdout)
        row = self.rows(actual, 'objects')[-1]
        self.values(row, graphs=0, folds=0, has_part_bank=0, private_owned_bytes=0, private_reserved_bytes=0)
        for drop in self.rows(actual, 'rs_chart_drop'):
            self.row_shape(drop)
            self.values(drop, domain_current_bytes=0, query_current_bytes=0, published=0)

    def rejected(self, actual, command, committed):
        self.assertEqual(actual.returncode, 1, actual.stdout+actual.stderr)
        self.assertEqual(self.rows(actual, command), [])
        self.assertIn(f'committed_commands={committed};', actual.stderr)
        self.assertNotIn('loaded forbidden ', actual.stdout)
        for problem in ('ownership imbalance', 'AddressSanitizer', 'runtime error:'):
            self.assertNotIn(problem, actual.stderr)

    def accounting(self, row):
        self.row_shape(row)
        self.assertEqual(int(row['work']), int(row['admission_work'])+int(row['kernel_work']))
        self.assertEqual(int(row['kernel_work']), sum(int(row[key]) for key in
                         ('initial_work', 'setup_work', 'control_work', 'restore_work', 'bound_work', 'witness_work')))
        self.assertGreater(int(row['admission_work']), 0)
        self.assertLessEqual(int(row['work']), int(row['max_work']))
        self.assertLessEqual(int(row['verification_work']), int(row['initial_work'])+int(row['witness_work']))
        self.assertLessEqual(int(row['domain_peak_bytes']), 32*MIB)
        self.assertLessEqual(int(row['query_peak_bytes']), 16*MIB)
        self.assertGreater(int(row['retained_budget']), 0)
        self.assertIn(row['retained_budget'], ('1', '2'))

    def progress(self, row, domain, count, phase='paused', stop='none', complete=False, max_prefixes=PREFIX_CAP, witnesses=1):
        truth = literal.run(domain, count if not complete else PREFIX_CAP, witnesses)
        self.accounting(row)
        self.values(row, phase=phase, stop=stop, status='complete' if complete else 'incomplete',
                    outcome='complete' if complete else 'retained_incomplete', scope='coherent_finite_chart',
                    retained=1, total=truth['verification']['total'], ua=truth['verification']['ua'],
                    max_prefixes=max_prefixes, max_extra_witnesses=witnesses,
                    prefixes_completed=count, prefix_transactions=count, dp_attempts=count, bounds_completed=count,
                    pruned_prefixes=sum(item['pruned'] for item in truth['rows']),
                    exact_leaves_completed=sum(item['exact'] for item in truth['rows']),
                    identity_skipped=truth['identity_skipped'], improvements=truth['improvements'],
                    witness_attempts=truth['witness_attempts'], whole_scores_completed=truth['witness_attempts'],
                    lower_bound_available=1, lower_bound=truth['lower_bound'], upper_bound=truth['verification']['total'],
                    completed=int(complete), optimal=int(complete), improved=int(truth['improvements'] > 0), cancelled=0,
                    stop_error=0, stop_offset=0, retained_budget=1+truth['improvements'] % 2)
        if count == 0:
            self.values(row, whole_scores_completed=0)
        if not complete:
            next_row = self.truth['rows'][count]
            self.values(row, next_depth=next_row['depth'], next_ordinal=next_row['ordinal'])
        else:
            self.values(row, next_depth=0, selected_derivation_available=1, selected_derivation=self.truth['selected_rank'])
        return truth

    def persistence(self, row, saved, restored):
        self.row_shape(row, True)
        self.values(row, phase='paused', status='incomplete', scope='unfinished_coherent_finite_chart',
                    trusted_saved_computation=1, persistence_completed=1,
                    archive_published=int(not restored), restored=int(restored),
                    cancelled=0,
                    bytes=len(saved['raw']), mapped_bytes=len(saved['raw']) if restored else 0,
                    search_work=saved['controller']['work'], admission_work=saved['controller']['admission_work'],
                    search_max_work=WORK, max_prefixes=PREFIX_CAP, max_extra_witnesses=1,
                    total=saved['total'], ua=saved['ua'], saved_domain_limit_bytes=32*MIB,
                    saved_query_limit_bytes=16*MIB, primary_limit_bytes=16*MIB, alternate_limit_bytes=16*MIB)
        for key in ('advances', 'prefixes_completed', 'next_depth', 'next_ordinal', 'retained_budget'):
            self.assertEqual(int(row[key]), saved['controller'][key])
        self.assertEqual(int(row['work']), sum(int(row[key]) for key in
                         ('io_work', 'identity_work', 'structure_work', 'rebuild_work', 'verification_work')))
        self.assertGreater(int(row['work']), 0)
        self.assertLessEqual(int(row['work']), WORK)
        if restored:
            self.values(row, integrity_checked=1, snapshot_matched=1)
            self.assertGreater(int(row['verification_work']), 0)
        self.assertLessEqual(int(row['io_peak_bytes']), 16*MIB)

    def pure(self, before, after):
        # Named BANK currentness, call timer, and released phase budgets are
        # separate observations; all DFS/search fields must remain exact.
        excluded = {'total_ns', 'bank_current', 'domain_current_bytes', 'domain_peak_bytes',
                    'query_current_bytes', 'query_peak_bytes', 'reserved_bytes', 'published',
                    'result_slot', 'result_generation'}
        self.assertEqual({k: v for k, v in before.items() if k not in excluded},
                         {k: v for k, v in after.items() if k not in excluded})

    def scientific(self, actual, path, tree, total, ua):
        scores = self.rows(actual, 'rs_score')
        self.assertTrue(scores)
        self.values(scores[-1], status='complete', completed=1, total=total, ua=ua, sites=3,
                    classes=len(self.domain.classes), logical_leaves=len(self.domain.masks))
        expected = literal.whole.score(tree, self.domain.masks)
        self.assertEqual((expected['total'], expected['ua']), (total, ua))
        observed_tree, masks = literal.whole.wire.decode(path.read_bytes())
        self.assertEqual((observed_tree, masks), (tree, self.domain.masks))
        self.assertEqual(literal.whole.score(observed_tree, masks), expected)
        rows = self.rows(actual, 'rs_checkpoint')
        row = next(item for item in rows if item['total'] == str(total) and item['ua'] == str(ua))
        self.values(row, status='complete', completed=1, verified=1, published=1,
                    total=total, ua=ua, verified_total=total, verified_ua=ua,
                    observations_compatible=1, compatibility_completed=1,
                    source_score_completed=1, reload_score_completed=1)
        self.assertEqual(list(path.parent.glob(path.name+'.tmp.*')), [])

    @staticmethod
    def finish(path, name='winner'):
        return (f'rs_chart_finish(search,{name});rs_chart_drop(search);rs_score({name});'
                f'rs_checkpoint({name},{quote(path)});rs_drop({name});objects;')

    def test_bounded_serial_campaign(self):
        self.root = ARTIFACTS
        self.domain = domain = literal.words(swapped=True)
        self.truth = truth = literal.run(domain, PREFIX_CAP, 1)
        self.assertEqual(domain.radices, (4, 2, 2, 4, 2, 2))
        self.assertEqual((domain.identity['total'], domain.identity['ua'], domain.initial_lower), (14, 2, 12))
        self.assertEqual((truth['stop'], truth['verification']['total'], truth['verification']['ua'],
                          len(truth['rows']), truth['selected_rank'], truth['selected']),
                         ('exhausted', 13, 1, 22, 51, (0, 1, 1, 0, 1, 1)))
        self.assertTrue(any(item['pruned'] for item in truth['rows']))
        self.assertGreater(sum(domain.scores[row['tree']]['total'] == 13 for row in domain.rows), 1)
        paths = self.root/'carrier.pb', self.root/'donor.pb'
        for path, tree in zip(paths, (domain.carrier, domain.donor)):
            path.write_bytes(literal.whole.wire.encode(tree, domain.masks))
        inputs = {path: path.read_bytes() for path in paths}
        bank = self.root/'paired.bank'
        archives = {n: self.root/f'prefix-{n}.chart' for n in (0, 1, 7, 21)}
        direct_owned, control_owned = self.root/'direct.pb', self.root/'old-onecall.pb'
        begin = 'rs_chart_begin(search,bank,3,6,1000,1);'
        program = setup(paths, domain)+f'rs_part_bank_checkpoint(bank,{quote(bank)});'
        program += ('rs_chart_optimize(control,bank,3,6,1000,1);'
                    f'rs_checkpoint(control,{quote(control_owned)});rs_drop(control);'
                    'const low=1+2;const high=low*2;const hard=100*10;const extra=2-1;'
                    'rs_chart_begin(search,bank,low+0,high+0,hard+0,extra+0);'
                    'rs_chart_status(search);rs_chart_advance(search,0);'
                    f'const saved0={quote(archives[0])};const alias0=saved0;'
                    'rs_chart_checkpoint(search,alias0);rs_chart_status(search);')
        for quota, boundary in ((1, 1), (6, 7), (14, 21)):
            program += f'rs_chart_advance(search,{quota});rs_chart_checkpoint(search,{quote(archives[boundary])});'
        program += ('rs_part_bank_retire(bank);rs_chart_status(search);'
                    'rs_chart_advance(search,1);rs_chart_status(search);'
                    f'rs_chart_advance(search,{MAX64});'+self.finish(direct_owned))
        direct = self.invoke('direct-with-old-control', program)
        self.empty(direct)
        initial = self.one(direct, 'rs_chart_begin')
        self.progress(initial, domain, 0)
        self.values(initial, advances=0, retained_budget=1, bank_current=1, published=0, max_work=WORK)
        statuses = self.rows(direct, 'rs_chart_status')
        self.assertEqual(len(statuses), 4)
        advances = self.rows(direct, 'rs_chart_advance')
        self.assertEqual(len(advances), 6)
        self.pure(initial, statuses[0]);self.pure(statuses[0], advances[0]);self.pure(statuses[0], statuses[1])
        for ordinal, (row, boundary) in enumerate(zip(advances[1:4], (1, 7, 21)), 1):
            self.progress(row, domain, boundary)
            self.values(row, advances=ordinal, published=0)
        self.progress(statuses[2], domain, 21)
        self.values(statuses[2], bank_current=0)
        self.progress(advances[4], domain, 22, phase='complete', stop='exhausted', complete=True)
        self.values(advances[4], advances=4, bank_current=0, published=0, retained_budget=2)
        self.pure(advances[4], statuses[3]);self.pure(advances[4], advances[5])
        final = self.one(direct, 'rs_chart_finish')
        self.progress(final, domain, 22, phase='finished', stop='exhausted', complete=True)
        self.values(final, published=1, bank_current=0)
        self.assertLessEqual(int(final['domain_current_bytes']), 32*MIB)
        self.assertLessEqual(int(final['query_current_bytes']), 16*MIB)
        self.assertGreater(int(final['result_generation']), 0)
        old = self.one(direct, 'rs_chart_optimize')
        self.values(old, total=13, ua=1, completed=1, optimal=1, selected_derivation=51, prefix_transactions=22)
        # The OLD traced stack wrapper remains a closed, independent control;
        # its optional trace charges need not equal the untraced resident core.
        for key in ('prefix_transactions', 'dp_attempts', 'bounds_completed', 'pruned_prefixes',
                    'exact_leaves_completed', 'identity_skipped', 'improvements'):
            self.assertEqual(old[key], final[key], key)
        self.scientific(direct, direct_owned, truth['tree'], 13, 1)
        self.assertEqual(literal.whole.wire.decode(control_owned.read_bytes()), (truth['tree'], domain.masks))
        saved = {n: frame(path, domain, n) for n, path in archives.items()}
        for row, snapshot in zip(self.rows(direct, 'rs_chart_checkpoint'), saved.values()):
            self.persistence(row, snapshot, False)
        self.assertEqual(len(self.rows(direct, 'rs_chart_checkpoint')), 4)
        immutable = {bank: bank.read_bytes(), **{archives[n]: saved[n]['raw'] for n in saved}}

        frozen = ('work', 'admission_work', 'kernel_work', 'initial_work', 'setup_work', 'control_work',
                  'restore_work', 'bound_work', 'witness_work', 'verification_work', 'prefix_transactions',
                  'dp_attempts', 'bounds_completed', 'pruned_prefixes', 'exact_leaves_completed',
                  'identity_skipped', 'witness_attempts', 'whole_scores_completed', 'improvements',
                  'selected_derivation_available', 'selected_derivation', 'max_work', 'max_prefixes',
                  'max_extra_witnesses', 'total', 'ua', 'retained_budget')
        for boundary in (0, 1, 7, 21):
            owned = self.root/f'restored-{boundary}.pb'
            restore = (f'rs_part_bank_restore(bank,{quote(bank)});'
                       f'rs_chart_restore(search,bank,{quote(archives[boundary])});'
                       'rs_chart_status(search);rs_part_bank_retire(bank);'
                       f'rs_chart_advance(search,0);rs_chart_advance(search,{MAX64});'+self.finish(owned))
            actual = self.invoke(f'fresh-restore-{boundary}', restore)
            self.empty(actual)
            self.persistence(self.one(actual, 'rs_chart_restore'), saved[boundary], True)
            status = self.one(actual, 'rs_chart_status')
            self.progress(status, domain, boundary)
            self.assertEqual(int(status['work']), saved[boundary]['controller']['work'])
            zero, drained = self.rows(actual, 'rs_chart_advance')
            self.pure(status, zero)
            self.values(zero, bank_current=0)
            self.progress(drained, domain, 22, phase='complete', stop='exhausted', complete=True)
            result = self.one(actual, 'rs_chart_finish')
            self.progress(result, domain, 22, phase='finished', stop='exhausted', complete=True)
            self.assertEqual({k: result[k] for k in frozen}, {k: final[k] for k in frozen})
            self.values(result, bank_current=0, published=1)
            self.scientific(actual, owned, truth['tree'], 13, 1)
            for path, before in immutable.items():
                self.assertEqual(path.read_bytes(), before)
        fresh = self.invoke('owned-only-fresh-process', load(direct_owned, 'fresh')+'rs_score(fresh);rs_drop(fresh);objects;')
        self.empty(fresh)
        self.values(self.one(fresh, 'rs_score'), total=13, ua=1, classes=2, sites=3, logical_leaves=12)

        # One process checks three hard caps and root-closed precedence, using
        # the same frozen bank and a new empty controller after each drop.
        hard = setup(paths, domain)
        for prefix, witness in ((0, 0), (7, 1), (1000, 0)):
            hard += f'rs_chart_begin(search,bank,3,6,{prefix},{witness});'
            if prefix:
                hard += f'rs_chart_advance(search,{MAX64});'
            else:
                hard += 'rs_chart_advance(search,0);'
            hard += ('rs_chart_status(search);'
                     'rs_chart_finish(search,held);rs_chart_drop(search);rs_score(held);rs_drop(held);')
        hard += ('rs_chart_begin(search,bank,100,100,0,0);'
                 f'rs_chart_advance(search,{MAX64});rs_chart_finish(search,closed);'
                 'rs_chart_drop(search);rs_drop(closed);rs_part_bank_retire(bank);objects;')
        stopped = self.invoke('hard-caps-and-root-precedence', hard)
        self.empty(stopped)
        ended = self.rows(stopped, 'rs_chart_finish')
        self.assertEqual(len(ended), 4)
        for row, stop, prefixes, witnesses in zip(ended, ('prefix_limit', 'prefix_limit', 'witness_limit', 'root_bound'),
                                                (0, 7, 1000, 0), (0, 1, 0, 0)):
            self.accounting(row)
            self.values(row, phase='finished', stop=stop, retained=1, total=14, ua=2,
                        completed=int(stop == 'root_bound'), optimal=int(stop == 'root_bound'),
                        max_prefixes=prefixes, max_extra_witnesses=witnesses,
                        improvements=0, retained_budget=1, published=1, next_depth=0)
        self.values(ended[0], prefixes_completed=0, prefix_transactions=0)
        self.values(ended[1], prefixes_completed=7, prefix_transactions=7)
        denied_truth = literal.run(domain, PREFIX_CAP, 0)
        self.values(ended[2], prefix_transactions=len(denied_truth['rows']), prefixes_completed=len(denied_truth['rows'])-1,
                    witness_attempts=0, whole_scores_completed=0)
        root_begin = self.rows(stopped, 'rs_chart_begin')[-1]
        self.values(root_begin, phase='complete', stop='root_bound', completed=1, optimal=1, prefixes_completed=0)
        self.pure(root_begin, self.rows(stopped, 'rs_chart_advance')[-1])

        # One declared relative boundary: no probing/refuelling loop. The cap
        # is the validated uninterrupted total minus one, so identity exists
        # but the whole deterministic search cannot finish within this cap.
        cap = int(final['work'])-1
        self.assertGreater(cap, int(initial['work']))
        work = self.invoke('frozen-work-hard-stop', setup(paths, domain)+begin+
                           f'rs_chart_advance(search,{MAX64});rs_part_bank_retire(bank);'+self.finish(self.root/'work-stop.pb'),
                           ('--max-node-site-work', str(cap)))
        self.empty(work)
        work_finish = self.one(work, 'rs_chart_finish')
        self.accounting(work_finish)
        self.values(work_finish, phase='finished', stop='resource_limit', status='incomplete',
                    outcome='retained_incomplete', retained=1, completed=0, optimal=0,
                    published=1, max_work=cap, next_depth=0)
        # Completed prefix transactions can precede final exhaustion administration.
        self.assertLessEqual(int(work_finish['prefixes_completed']), len(truth['rows']))
        self.assertIn((work_finish['total'], work_finish['ua']), (('14', '2'), ('13', '1')))

        forbidden = self.root/'forbidden.pb'
        suffix = f'load(forbidden,{quote(paths[0])});'
        # This is an ordinary pre-identity allocation rejection, not a hard
        # WORK stop with a returned incumbent. Record the actual old prefix.
        budget_start = setup(paths, domain)
        budget = self.invoke('allocation-before-output', budget_start+begin+
                             f'rs_chart_finish(search,missing);rs_checkpoint(missing,{quote(forbidden)});'+suffix,
                             ('--output-bytes', '1'))
        self.assertEqual(budget.returncode, 1, budget.stdout+budget.stderr)
        self.assertEqual(self.rows(budget, 'rs_chart_begin'), [])
        self.assertEqual(self.rows(budget, 'rs_chart_finish'), [])
        self.assertFalse(forbidden.exists())
        self.assertNotIn('loaded forbidden ', budget.stdout)
        self.assertNotIn('ownership imbalance', budget.stderr)
        (self.root/'allocation-prefix.json').write_text(json.dumps(dict(
            bank_begun=bool(self.rows(budget, 'rs_part_bank_begin')),
            adds_committed=len(self.rows(budget, 'rs_part_bank_add')), chart_published=False), indent=2)+'\n')

        raw = saved[7]['raw']
        active_next = saved[7]['offsets'][6]+24+32*saved[7]['active']
        variants = {
            'version': changed_word(raw, 8, 2),
            'count': changed_word(raw, 16, 6),
            'out-of-order-TLV': changed_word(raw, 24, 2),
            'active-local-cursor-MAX64': changed_word(raw, active_next, MAX64),
            'false-logical-source-alias': changed_word(raw, saved[7]['alias_offset']+8, 0),
            'trailing': raw+b'\0',
            # Change a valid tile_classes3 to2 without repairing its hash.
            'integrity': raw[:56]+bytes((raw[56]^1,))+raw[57:]}
        for label, payload in variants.items():
            bad = self.root/f'bad-{label}.chart'
            bad.write_bytes(payload)
            actual = self.invoke('reject-'+label, f'rs_part_bank_restore(bank,{quote(bank)});'
                                 f'rs_chart_restore(search,bank,{quote(bad)});'+suffix)
            self.rejected(actual, 'rs_chart_restore', 1)
            self.assertEqual(bad.read_bytes(), payload)
            for path, before in immutable.items():
                self.assertEqual(path.read_bytes(), before)
            self.assertEqual(list(self.root.glob('*.tmp.*')), [])
        no_replace = self.invoke('checkpoint-no-replace', f'rs_part_bank_restore(bank,{quote(bank)});'
                                 f'rs_chart_restore(search,bank,{quote(archives[7])});'
                                 f'rs_chart_checkpoint(search,{quote(archives[7])});'+suffix)
        self.rejected(no_replace, 'rs_chart_checkpoint', 2)
        self.assertEqual(archives[7].read_bytes(), immutable[archives[7]])
        self.assertEqual(list(self.root.glob('*.tmp.*')), [])
        frozen_budget = self.invoke('restore-exact-four-budget-limits', f'rs_part_bank_restore(bank,{quote(bank)});'
                                   f'rs_chart_restore(search,bank,{quote(archives[7])});'+suffix,
                                   ('--output-bytes', str(16*MIB+1)))
        self.rejected(frozen_budget, 'rs_chart_restore', 1)

        # Constants are compile-time declarations, not committed runtime
        # commands. All seven new commands, status, and advance0 count once.
        count_save = self.root/'once-commit.chart'
        counted = (f'rs_part_bank_restore(bank,{quote(bank)});'
                   'const lo=1+2;const hi=lo+3;const quota=2-2;const hard=500+500;'
                   f'const path={quote(count_save)};const alias=path;'
                   'rs_chart_begin(search,bank,lo,hi,hard,1);'
                   'rs_chart_status(search);rs_chart_advance(search,quota);'
                   'rs_chart_checkpoint(search,alias);rs_chart_drop(search);'
                   'rs_chart_restore(search,bank,alias);rs_chart_finish(search,early);'
                   'rs_chart_drop(search);rs_part_bank_retire(bank);rs_score(early);rs_drop(early);objects;'
                   'rs_chart_status(search);'+suffix)
        counted_result = self.invoke('all-seven-once-commit', counted)
        self.assertEqual(counted_result.returncode, 1, counted_result.stdout+counted_result.stderr)
        self.assertIn('committed_commands=13;', counted_result.stderr)
        self.assertEqual(len(self.rows(counted_result, 'rs_chart_status')), 1)
        self.values(self.one(counted_result, 'rs_chart_finish'), phase='finished', status='incomplete',
                    completed=0, optimal=0, total=14, ua=2, published=1)
        self.values(self.rows(counted_result, 'objects')[-1], graphs=0, folds=0,
                    private_owned_bytes=0, private_reserved_bytes=0)
        self.assertNotIn('loaded forbidden ', counted_result.stdout)
        for command in CONTRACT['cli']['grammar_forms']:
            self.assertTrue(self.rows(counted_result, command), command)

        # A long submission crosses the old reader packet boundary. Every new
        # grammar form uses authored name/numeric/path families and constants.
        valid = ('const lo=1+2;const hi=lo*2;const max=100*10;const zero=1-1;const p="archive.chart";'
                 'rs_chart_begin(search,bank,lo,hi,max,1);rs_chart_advance(search,zero);'
                 'rs_chart_status(search);rs_chart_checkpoint(search,p);rs_chart_finish(search,out);'
                 'rs_chart_drop(search);'+' '*5000+'rs_chart_restore(search,bank,p);')
        checked = self.invoke('all-seven-authored-grammar', valid, check=True)
        self.assertEqual((checked.returncode, checked.stdout, checked.stderr), (0, '', ''))
        late_invalid = self.invoke('late-invalid-full-submission-atomicity',
                                   'help;'+valid+'rs_chart_restore(search,bank,1);'+suffix)
        self.assertEqual((late_invalid.returncode, late_invalid.stdout), (1, ''), late_invalid.stderr)
        self.assertIn('committed_commands=0;', late_invalid.stderr)

        for path, before in {**inputs, **immutable}.items():
            self.assertEqual(path.read_bytes(), before)
        self.assertEqual(list(self.root.glob('*.tmp.*')), [])
        self.assertEqual(type(self).children, EXPECTED_CHILDREN)
        print(json.dumps(dict(case='chart-session-cli', children=type(self).children,
                              call_plan=CALL_PLAN, source_first=True, finite_words=256,
                              identity=[14, 2], complete=[13, 1], prefixes=22, selected_rank=51,
                              saved_boundaries=[0, 1, 7, 21], artifacts=str(self.root)), sort_keys=True), flush=True)


def check_closed_fixture_pins(directory, schema):
    # Pin the four literal-oracle modules actually imported below. The other
    # recorded fixtures describe the historical source-first inventory; edits
    # to unrelated tests are not prerequisites for this scientific oracle.
    required = {'tests/rs_chart_optimize_oracle.py', 'tests/rs_chart_prefix_oracle.py',
                'tests/rs_chart_oracle.py', 'tests/rs_scaffold_oracle.py'}
    checked = set()
    root = directory.parent
    for relative, size, wanted in schema['old_fixture_pins']:
        if relative not in required:
            continue
        data = (root/relative).read_bytes()
        if len(data) != size or hashlib.sha256(data).hexdigest() != wanted:
            raise ValueError('closed C317 fixture changed: '+relative)
        checked.add(relative)
    if checked != required:
        raise ValueError('closed C317 literal-oracle pins are incomplete')


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--larch3', type=Path, required=True)
    parser.add_argument('--closed-helpers', type=Path, default=Path(__file__).resolve().parent)
    parser.add_argument('--artifacts', type=Path)
    OPTIONS, remaining = parser.parse_known_args()
    CONTRACT = json.loads(Path(__file__).with_name('rs_chart_session_public_contract.json').read_text())
    check_closed_fixture_pins(OPTIONS.closed_helpers, CONTRACT)
    sys.path.insert(0, str(OPTIONS.closed_helpers))
    literal = importlib.import_module('rs_chart_optimize_oracle')
    ARTIFACTS = OPTIONS.artifacts or Path(tempfile.mkdtemp(prefix='ogi-chart-session-cli-'))
    ARTIFACTS.mkdir(parents=True, exist_ok=True)
    print('chart_session_cli retained_artifacts='+str(ARTIFACTS), flush=True)
    unittest.main(argv=[sys.argv[0], *remaining])
