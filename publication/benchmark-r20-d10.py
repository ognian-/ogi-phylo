#!/usr/bin/env python3
"""Read d10 continuations and isolated independent replays. No solver required."""
import csv
import hashlib
import json
import shlex
import statistics
import sys
from collections import defaultdict
from functools import lru_cache
from pathlib import Path

if not __debug__ or len(sys.argv) != 4:
    sys.exit("usage: python3 benchmark-r20-d10.py R19_ROOT D10_ROOT NEW_REPORT")
r19, root, report = (Path(arg).resolve() for arg in sys.argv[1:])
r18 = r19.parent / 'larch3-r18.5ojYkZo9'
frozen = r19 / 'final/install/bin/larch3'
prior_checker = r18 / 'final/install/bin/larch3'
seed = r19 / 'cold/d10/solution'
tables = {'': [], '-stages': [], '-growth': [], '-widths': [], '-banks': []}


@lru_cache(maxsize=None)
def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def read(path):
    return json.loads(path.read_bytes())


def check_hashes(path):
    files = []
    for line in path.read_text().splitlines():
        hashed, name = line.split('  ', 1)
        p = path.parent / name
        assert digest(p) == hashed, p
        files.append(p)
    return files


def option(tokens, flag):
    assert tokens.count(flag) == 1, (flag, tokens)
    return tokens[tokens.index(flag) + 1]


def fields(obj, names):
    return {k: obj.get(k, '-') for k in names.split()}


assert digest(frozen) == '21415e4d94072777ca9c51514c73a587b22a203ca97eee1f9ad70d48091a9c55'
assert digest(prior_checker) == '113594911cfcdafce71f9d44bb09d56e720c271e1a14e65ee3d30e7acd36173a'
for producer, fingerprint in {
        'leaf': 'eb580b43bfbe495ea59a1a614bf1425d9e9e13a67160bcd902ad00c1fd77c161',
        'connect': 'a87510fed2aa35a30bab8a7b9f60799dae3b0635abe926da1126fbd6082d3c08',
        'joint': 'a8f3970a7df8763285a5bc53777127de7817126f9e497967cf29031dae3d50b0',
        'jp128': 'f5d33040b65dedf4f58aa619e47eccd92a8703be0707c0acaf871bd35b88ee98',
        'drops': '10544c6c484ab8f11c6a980b8ddda055253b4c23b6bcdbc057117a3b4367c994',
        'public': '42b3f4143efad756fa3769546d636a437cc2ec02f4543753e74c1db73bd3e58a'}.items():
    assert digest(root / producer) == fingerprint
for filename in ('source.pb', 'proof.txt', 'discovery.bin'):
    assert digest(root/'pivot/run'/filename) == digest(root/'compact/run'/filename)
assert digest(seed / 'certificate/discovery.bin') == '92a30a1de0a87d1b8906e900c544fc034fcaffafba162788127468d726f50d3b'
assert digest(seed / 'step-9/discovery.bin') == '3c76a8f558a11da242a66fdd195cd950e1ef8158133f84d61a0ff5f6148ac0be'
assert digest(seed / 'certificate/proof.txt') == '0cbe6d5e868f5642e830df29e434f4f95a2f5210894a4760a43f17bdfeab55f9'
assert digest(seed / 'step-9/proof.txt') == 'eb20722d6b0af20f40705e6e141cf92d65b5bf1d474530dd22a8374e7998066d'
ident = read(seed / 'certificate/RESULT.json')


def closure(start, cuts):
    rows = set(start)
    for i in sorted(cuts, reverse=True):
        if i in rows:
            rows.update(cuts[i])
    return rows


def receipt(path):
    """Return one-based physical supports. Retain the verified weight ordinals."""
    counts, labels, cuts, terms = {}, defaultdict(list), {}, {}
    root, leaves = set(), set()
    with path.open() as stream:
        for line in stream:
            tag, _, body = line.partition(' S ')
            if tag not in ('topology_certify', 'topology_certify_weight_row',
                           'topology_certify_weight_site', 'topology_certify_hybrid'):
                continue
            row = dict(t.split('=', 1) for t in body.split())
            if tag == 'topology_certify':
                assert all(row[k] == str(ident[k]) for k in ('observations_sha256', 'reference_sha256',
                                                             'actual_ua', 'upper_bound'))
            elif tag.endswith('_weight_row'):
                if (row['kind'] == '0' and 2 <= int(row['count']) <= 32 and
                        int(row['numerator']) > 0 and not int(row['numerator']) % int(row['denominator'])):
                    counts[int(row['ordinal'])] = int(row['count'])
            elif tag.endswith('_weight_site'):
                if row['numerator'] == row['denominator']:
                    labels[int(row['row'])].append(int(row['site']))
            else:
                i = int(row['ordinal'])
                pairs = [tuple(map(int, t.split(':'))) for t in row.get('terms', '').split(',') if t]
                if row['kind'] in ('r', 't'):
                    terms[i] = {j for pair in pairs for j in pair}
                    assert len(terms[i]) == (2 if row['kind'] == 'r' else 3)
                    if int(row['n']):
                        root.add(i)
                elif row['kind'] == 'g':
                    cuts[i] = {j for j, n in pairs if n}
                elif row['kind'] == 'leaf':
                    leaves.update(j for j, n in pairs if n)
    weights = {i: tuple(sorted(labels[i])) for i, n in counts.items() if len(labels[i]) == n}
    active = closure(leaves, cuts) & terms.keys() if leaves else root
    return weights, {weights[j] for i in active for j in terms[i]}


turns = r19.parent / 'atg-turns.jvVVmx1v'
proof627 = turns / 'triples/pass6/proof.txt'
proof628 = turns / 'branch/issued/proof.txt'
assert digest(proof627) == '9668b094b4a9034f816336e839de656f6247a3b6a4e11da1d41ed1882bfa8b8a'
assert digest(proof628) == 'fc14d65830abcbb2324a06fee8f8142d13f43badbfe1d51edec99747db164ad5'
direct, leaves = receipt(proof627)[1], receipt(proof628)[1]
assert len(direct) == 96 and len(leaves) == 1620


@lru_cache(maxsize=3)
def checkpoint(folder):
    """Measure saved root interactions, including dependencies of rounded rows."""
    data = (folder / 'discovery.bin').read_bytes()
    assert sys.byteorder == 'little' and data[:8] in (b'L3DISC01', b'L3DISC02')
    assert hashlib.sha256(data[:-32]).digest() == data[-32:]
    d = memoryview(data)[:len(data)//8*8].cast('Q')
    base, np, nc, ns = d[17], d[25], d[27], d[29]
    weights, _ = receipt(folder / 'proof.txt')
    support = {i: sites for i, sites in weights.items() if i < base}
    interactions, cuts = {}, {}
    pos = 37
    for i in range(np):
        kind, index, n = d[pos:pos+3]
        pos += 3
        terms = d[pos:pos+2*n]
        pos += 2*n
        if kind in (5, 6, 7):
            sites = tuple(terms[::2])
            assert 2 <= n <= 32 and sites == tuple(sorted(set(sites))) and all(t == 1 for t in terms[1::2])
            support[base+i] = sites
        elif kind in (8, 9):
            operands = tuple(sorted(support[j] for j in set(terms)))
            assert len(operands) == (2 if kind == 8 else 3)
            interactions[i] = (operands, index)
    for i in range(nc):
        n = d[pos+1]
        pos += 2
        cuts[np+i] = set(d[pos:pos+2*n:2])
        pos += 2*n
    selected = closure(d[pos:pos+3*ns:3], cuts)
    return set(support.values()), [interactions[i] for i in selected if i in interactions]


def summarize_bank(arm, previous, current, restored):
    prior = checkpoint(previous)[0]
    supports, paid = checkpoint(current)
    uses = [site_set for row, rank in paid for site_set in row]
    pairs = [row for row, rank in paid if len(row) == 2]
    assert not restored or prior <= supports
    return dict(arm=arm, supports=len(supports), added=len(supports-prior), absent=len(prior-supports),
        pairs=len(pairs), higher_rank=sum(len(row)==2 and rank>1 for row,rank in paid),
        pairs_using_new=sum(bool(set(row)-prior) for row in pairs),
        pairs_both_new=sum(not set(row)&prior for row in pairs), triples=len(paid)-len(pairs),
        uses=len(uses), median_width=statistics.median(map(len, uses)), distinct=len(set(uses)),
        paid_new=len(set(uses)-prior), paid_27_30=sum(27<=len(t)<=30 for t in uses),
        paid_32=sum(len(t)==32 for t in uses), bank_627=len(supports&direct), bank_628=len(supports&leaves),
        paid_627=len(set(uses)&direct), paid_628=len(set(uses)&leaves))


def prefix(trial, stage):
    run = read(r19 / trial / 'd10/solution/RUN.json')
    if stage == 15:
        return run['work'], run['verify_work'], run['elapsed_ns']
    tail = [a for a in run['campaign'] if a['stage'] > stage]
    return (run['work'] - sum(a['work'] for a in tail),
            run['verify_work'] - sum(a['verify_work'] for a in tail),
            run['campaign'][stage]['end_ns'])


def inspect(path):
    tail = path in ('ordinary', 'edited', 'leaf-tail')
    public = path.startswith('pivot-public')
    seconds_limit = 3900 if public else 3000
    work_limit = (1040 if public else 360) * 10**9
    start = 15 if tail else 9
    parent = seed / ('certificate' if tail else 'step-9')
    prior, checked, wall = map(max, zip(prefix('cold', start), prefix('repeat', start)))
    budget = work_limit - prior if public else 42_000_000_000 if tail else 190_000_000_000
    initial = read(parent / 'RESULT.json')['lower_bound']
    assert prior + budget <= work_limit
    spent = verify = elapsed = replay = 0
    peak_n, peak_d = 0, 1
    crossing = '-'
    arms = [path[:-len('-follow')], path] if path.endswith('-follow') else [path]
    if path in ('pivot-fixed', 'pivot-heavy'):
        arms = ['pivot', 'pivot-follow', path]
    if public:
        extra = ['pivot-public', 'pivot-public2']
        arms = ['pivot', 'pivot-follow'] + extra[:extra.index(path)+1]
    for i, arm in enumerate(arms):
        out = root / arm
        old = arm in ('ordinary', 'edited', 'baseline')
        builder = {'contact': 'connect', 'pivot': 'joint', 'compact': 'jp128',
                   'deletions': 'drops'}.get(path.split('-')[0], 'leaf')
        if arm == 'pivot-follow':
            builder = 'jp128'
        if i >= 2:
            builder = 'public'
        producer = frozen if old else root / builder
        checker = prior_checker if old else frozen
        edited = arm != 'ordinary'
        wide = arm.startswith(('wide', 'contact', 'pivot', 'compact', 'deletions'))
        leaf = arm == 'leaf-tail' or (i >= 2 and read(parent / 'RESULT.json')['proof_version'] == 6)
        expected = [producer, checker, parent / 'source.pb', parent / 'proof.txt', parent / 'discovery.bin']
        assert check_hashes(out / 'inputs.sha256') == expected
        check_hashes(out / 'outputs.sha256')
        assert (out / 'status').read_text().strip() in ('0', '3')
        command = shlex.split((out / 'command').read_text())
        replay_command = shlex.split((out / 'replay-command').read_text())
        assert Path(command[command.index('certify') - 1]) == producer
        assert Path(replay_command[replay_command.index('verify') - 1]) == checker
        assert Path(option(command, '--resume')) == parent
        assert Path(option(command, '--out')) == out / 'run'
        assert Path(option(replay_command, '--certificate')) == out / 'replay'
        cap = int(option(command, '--work'))
        seconds = int(option(command, '--seconds'))
        load = min(80_000_000_000, read(parent/'RESULT.json')['discovery']['restore_work'])
        expected_cap = 190_000_000_000 - spent if i == 1 else min(max(160_000_000_000, 4*load), budget - spent)
        expected_seconds = 3900 if public and i >= 2 else 3000
        assert cap == (expected_cap if i else (42 if tail else 64) * 10**9)
        assert seconds == ((expected_seconds*10**9 - wall - elapsed)//10**9 if i else 1400 if tail else 1100)
        assert cap <= budget - spent and seconds * 10**9 <= seconds_limit * 10**9 - wall - elapsed
        heavy = arm == 'pivot-heavy' or i >= 3
        assert option(command, '--restore-percent') == ('75' if heavy else '50')
        assert option(command, '--branch-percent') == '0'
        assert option(command, '--pilot-rounds') == ('64' if tail or i else '32')
        assert all(t in command for t in ('--operands', '--stagger-widths', '--refresh-challengers'))
        for flag, enabled in [('--edited-partners', edited), ('--bundle-slots', edited),
                              ('--leaf-operands', leaf), ('--wide-edits', wide)]:
            assert (flag in command) == enabled
        if edited:
            assert option(command, '--bundle-slots') == '384'
            if tail:
                assert option(command, '--mutation-cursor') == '64'
        verify_cap = (100 if i >= 2 else 115) * 10**9
        assert verify_cap + checked + verify <= 120_000_000_000
        assert option(command, '--verify-work') == str(verify_cap) and option(command, '--memory-mib') == '8192'
        result = read(out / 'result.json')
        assert (out / 'result.json').read_bytes() == (out / 'run/RESULT.json').read_bytes()
        audit = read(out / 'replayed.json')
        assert result['verified'] and audit['status'] == 'verified'
        assert result['prior_proof_sha256'] == digest(parent / 'proof.txt')
        assert result['starter_lower'] == read(parent / 'RESULT.json')['lower_bound']
        for k in ('verified', 'proof_sha256', 'proof_version', 'lower_bound', 'upper_bound',
                  'observations_sha256', 'reference_sha256', 'actual_ua', 'gap', 'source_sha256'):
            assert result[k] == audit[k], (arm, k)
        for k in ('observations_sha256', 'reference_sha256', 'actual_ua', 'upper_bound', 'source_sha256'):
            assert result[k] == ident[k]
        for name, field in [('source.pb', 'source_sha256'), ('proof.txt', 'proof_sha256')]:
            assert digest(out / 'run' / name) == digest(out / 'replay' / name) == result[field]
        assert result['work'] <= cap and result['verify_work'] <= verify_cap
        assert max(result['peak_bytes'], audit['peak_bytes']) <= 8192*2**20
        d = result['discovery']
        w = d['widths']
        assert w['bundle_slots'] == (384 if edited else 0)
        assert w['bundle_peak'] <= w['bundle_slots'] and w['bundle_paid'] <= w['bundle_kept']
        assert w['peak_n'] * w['opening_d'] >= w['opening_n'] * w['peak_d']
        assert w['peak_n'] * d['last_pack_d'] >= d['last_pack_n'] * w['peak_d']
        if w['peak_n'] * peak_d > peak_n * w['peak_d']:
            peak_n, peak_d = w['peak_n'], w['peak_d']
        if arm == 'leaf-tail':
            assert w['leaf_rows'] == 178 and w['leaf_supports'] == 179 and w['leaf_parents'] > 0
        if wide:
            assert w['wide_probes'] >= w['wide_offers'] >= w['wide_kept'] > 0
        spent += result['work']
        verify += result['verify_work']
        elapsed += result['elapsed_ns']
        replay += audit['verify_work']
        if crossing == '-' and result['lower_bound'] > initial:
            crossing = spent
        if arm != path:
            parent = out / 'run'
            continue
        key = dict(arm=arm)
        tables['-banks'].append(summarize_bank(arm, parent, out/'run', d['restored']))
        parent = out / 'run'
        tables['-stages'].append(dict(key, **fields(result, 'starter_lower lower_bound proof_version work verify_work peak_bytes elapsed_ns'),
            cap=cap, seconds=seconds, cumulative_work=spent, replay_work=audit['verify_work'],
            **fields(d, 'start_pass passes snapshot_pass limited restored restore_percent restore_limit restore_limited '
                        'restore_work restore_ns startup_work state_rows state_work solves pivots'),
            **fields(w, 'opening_n opening_d peak_n peak_d'), **fields(d, 'last_pack_n last_pack_d'),
            producer_sha256=digest(producer), proof_sha256=result['proof_sha256'], bank_sha256=digest(parent/'discovery.bin')))
        tables['-growth'].append(dict(key, mutation_work=w['work'],
            **fields(d, 'pair_probes triple_probes pairs triples survivor_hits guard_points'),
            **fields(d['operands'], 'parents mutations near_kept edited_pairs challengers neighbors repaired survivor_wedges integer_kept'),
            **fields(w, 'bundle_slots bundle_rounds bundle_overfull bundle_paid_peak bundle_peak checked_all offered_all kept_all '
                        'partner_seeds partner_checks partner_kept partner_prefixes partner_charts partner_raises '
                        'leaf_rows leaf_supports leaf_kept leaf_parents wide_probes wide_offers wide_kept '
                        'refresh_calls refresh_limits refresh_work refresh_before refresh_after refresh_repairs refresh_triples')))
        for width in range(27, 33):
            tables['-widths'].append(dict(key, width=width, **{k:w[k][width-27] for k in ('checked','offered','kept')}))
    assert spent <= budget and prior + spent <= work_limit and checked + verify <= 120_000_000_000
    tables[''].append(dict(path=path, stage=start, initial=initial, lower=result['lower_bound'], upper=result['upper_bound'],
        peak_n=peak_n, peak_d=peak_d, first_receipt_work=crossing, producer_work=spent, verify_work=verify,
        replay_work=replay, elapsed_ns=elapsed, with_prefix_work=prior+spent, with_prefix_verify=checked+verify,
        with_prefix_ns=wall+elapsed, seconds_limit=seconds_limit, work_limit=work_limit,
        within_wall=int(wall+elapsed<=seconds_limit*10**9), shortfall=max(0,628-result['lower_bound'])))


for path in ('ordinary', 'edited', 'leaf-tail', 'baseline', 'wide', 'contact', 'pivot', 'compact', 'deletions',
             'wide-follow', 'contact-follow', 'pivot-follow', 'pivot-fixed', 'pivot-heavy',
             'pivot-public', 'pivot-public2'):
    inspect(path)
report.mkdir()
for suffix, records in tables.items():
    filename = report / ('R20-d10' + suffix + '.tsv')
    with filename.open('w') as stream:
        writer = csv.DictWriter(stream, fieldnames=records[0], delimiter='\t', lineterminator='\n')
        writer.writeheader()
        writer.writerows(records)
    print(filename, len(records))
