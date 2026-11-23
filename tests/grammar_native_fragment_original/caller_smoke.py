#!/usr/bin/env python3
"""Public-contract integration with independent literal proposal prices."""
import argparse
import importlib.util
from pathlib import Path
import shutil
import tempfile
spec = importlib.util.spec_from_file_location('qualified_shared_union', Path(__file__).resolve().parents[1] / 'grammar_native_shared_union_original' / 'caller_smoke.py')
q = importlib.util.module_from_spec(spec);spec.loader.exec_module(q);p = q.p
require, one, records, run, read_report = p.require, p.one, p.records, p.run, p.read_report
MAX = p.MAX


def key(op, ds, form=0):
    ds = [tuple(x) for x in ds]
    if op == 'join':return ('join', *sorted(ds))
    require(form in (0, 1, 2) and len(ds) == 3, 'fragment form', ds, form)
    inner, outer = (((0, 1), 2), ((0, 2), 1), ((1, 2), 0))[form]
    return ('fragment', *sorted((ds[inner[0]], ds[inner[1]])), ds[outer])


def request(r, groups, region, op):
    require(r.get('producer') == 'donor_' + op, 'explicit request kind', r)
    n = 2 if op == 'join' else 3
    p.uints(r, 'parent', 'clade', 'root', 'topology', *[f'donor{i}_{k}' for i in range(n) for k in ('parent', 'clade')])
    require((r['parent'], r['clade']) == (1, 0) and r['root'] in (2, 7), 'actual full R8 port/anchor', r)
    ds = [(r[f'donor{i}_parent'], r[f'donor{i}_clade']) for i in range(n)];bits = 0
    for d in ds:
        require(d in groups and groups[d] and not bits & groups[d], 'actual disjoint complete family', r, d);bits |= groups[d]
    require(bits == region and (n == 3 or 'donor2_parent' not in r), 'full cover and coordinate arity', r)
    return key(op, ds, r['topology'])


def phases(rows, groups, region, model, seeds, patterns, op):
    identities = {('seed', r['round'], r['raw_recipe']): r for r in records(rows, 'directed_seed_value')}
    for r in records(rows, 'directed_request'):
        for stage in ('scan', 'refresh'):identities[(stage, r['round'], r['raw_recipe'])] = r
    indexes = []
    for tag in ('trial_description', 'trial_function', 'trial_value'):
        d = {}
        for r in records(rows, tag):
            p.uints(r, 'round', 'raw_recipe', 'work', 'ns');k = (r.get('stage'), r['round'], r['raw_recipe'])
            require(k[0] in ('seed', 'scan', 'refresh') and k[1] == 0 and k not in d and (tag == 'trial_value' or r.get('source_constructed') is False), 'unique Source-free stage/round/raw', r);d[k] = r
        indexes.append(d)
    di, fi, vi = indexes;require(set(fi) == set(vi) and set(fi) <= set(di), 'phase joins', di, fi, vi);pos = {id(r): i for i, r in enumerate(rows)}
    for k, d in di.items():
        require(d['decision'] in ('changed', 'represented', 'unsupported', 'unavailable'), 'structural classification', d)
        if d['complete'] and (d['decision'] == 'changed' or k[0] == 'seed'):require(k in fi, 'every complete changed/seed priced', d)
        if k not in fi:continue
        f, v = fi[k], vi[k];actual = 'join' if k[0] == 'seed' else op
        require(f['complete'] and not f['unknown'] and f['rows'] > 0 and f['patterns'] == patterns and v['complete'] and v['exact'] and not v['unknown']
                and v['attained_upper_available'] and v['attained_upper'] == v['exact_value'] and v['queries'] > 0 and v['winning_regional_row'] != MAX and v['winning_outside_row'] != MAX
                and pos[id(d)] < pos[id(f)] < pos[id(v)] and v['exact_value'] == model[request(identities[k], groups, region, actual)], 'complete full-function then independent exact through-H', k, d, f, v)
    ss = records(rows, 'directed_seed_value');require(len(ss) == 2 and {r['root'] for r in ss} == {2, 7}, 'all attached roots', ss)
    for r in ss:
        k = ('seed', r['round'], r['raw_recipe']);request(r, groups, region, 'join')
        require(k in vi and r['complete'] and r['exact'] and not r['unknown'] and r['represented'] and r['existing_root_invariant_ok'] and r['current_before'] == 2 and r['exact_value'] == seeds[r['root']] == vi[k]['exact_value'], 'full-R binary seed value', r)
    beam = records(rows, 'directed_seed_choice');require([(r['exact_value'], r['root']) for r in beam] == sorted((v, n) for n, v in seeds.items()) and all(r['identity_anchor'] == 7 and r['seed_prefix_complete'] and not r['global_seed_claim'] for r in beam), 'complete observed best-Q seed beam', beam)
    req = {(r['round'], r['raw_recipe']): r for r in records(rows, 'directed_request')};cs = {(r['round'], r['raw_recipe']): r for r in records(rows, 'directed_candidate')}
    require(len(req) == len(records(rows, 'directed_request')) and len(cs) == len(records(rows, 'directed_candidate')), 'no duplicate generated/candidate round/raw rows')
    require(req and set(req) == set(cs) and [k[1] for k in req] == list(range(len(req))), 'entire finite generated pool classified', req, cs);priced = []
    def leaf_key(k):
        values = [groups[x] for x in k[1:]]
        return (k[0], *sorted(values)) if k[0] == 'join' else (k[0], *sorted(values[:2]), values[2])
    expected = {leaf_key(k) for k in model if k[0] == op}
    observed = {leaf_key(request(r, groups, region, op)) for r in req.values()}
    require(len(set(groups.values())) == 20 and observed == expected and len(req) == len(expected) == (12 if op == 'fragment' else 3), 'complete deduplicated literal cover/form universe', observed, expected)
    for k, r in req.items():
        expected = model[request(r, groups, region, op)];c = cs[k]
        require(r['root'] == 7 and c['current_before'] == 2 and not c['used_key_skip'] and not c['unknown'], 'actual best anchor/unchanged Current', r, c)
        if c['decision'] == 'changed':
            phase = ('scan',) + k
            require(c['complete'] and c['exact'] and phase in vi and c['exact_value'] == vi[phase]['exact_value'] == expected and c['completion_margin'] == str(1 - expected) and c['strict_eligible'] is (expected < 2), 'independent changed price/margin', r, c);priced.append((expected, k[1]))
        else:require(c['decision'] in ('represented', 'unsupported') and not c['complete'] and not c['exact'] and c['exact_value'] == MAX and c['completion_margin'] == '' and not c['strict_eligible'] and ('scan',) + k not in fi, 'known unpriced structural skip', c)
    require(priced and min(v for v, _ in priced) == (1 if op == 'fragment' else 2), 'finite winning through-price', priced)
    cats = records(rows, 'directed_catalogue');require(len(cats) == 2 and {r['stage'] for r in cats} == {'roots', 'donors'}, 'one roots/donors scan', cats)
    for r in cats:
        p.uints(r, 'fragment_triples', 'fingerprint_matches', 'exact_cover_checks', 'requests', 'families', 'pairs');require(r['complete'] and not r['unknown'] and not r['pair_truncated'] and not r['family_truncated'] and not r['request_truncated'], 'tiny finite scan completed', r)
        if r['stage'] != 'donors':continue
        require(r['requests'] == len(req) and r['donor_operator'] == op and r['families'] == 20, 'actual native request count/operator', r)
        if op == 'fragment':
            require(r['requests'] % 3 == 0 and r['requests'] <= 255 and r['fragment_triples'] == r['requests'] // 3 == 4, 'complete triple batches', r)
            for off in range(0, len(req), 3):
                batch = [req[(0, off + i)] for i in range(3)]
                require([x['topology'] for x in batch] == [0, 1, 2] and len({tuple(x[f'donor{i}_{k}'] for i in range(3) for k in ('parent', 'clade')) for x in batch}) == 1, 'three forms of same exact triple', batch)
    return di, fi, vi, req, min(priced)


def invoke(args, directory, fixture, name, op, order):
    case = directory / name;case.mkdir();report = case / 'report.jsonl';prefix = case / 'owned'
    argv = [str(args.caller.resolve()), str(fixture / 'SOURCE.pb'), str(fixture / 'WITNESS.pb'), str(report), '--output-prefix', str(prefix), '--producer', 'four', '--generation', 'directed', '--admission', 'demand', '--expected-score', '2', '--min-leaves', '8', '--max-leaves', '8', '--bank', '1', '--screen-ports', '1', '--port-selection', 'productive', '--port-probes', '1', '--preparation', 'shared', '--root-union', 'local', '--outside-work', '1' if name == 'outside1' else '100000000']
    if name != 'legacy':argv += ['--donor-operator', op, '--donor-catalogue', order]
    run(argv, 'caller', case, args.timeout_seconds);rows = read_report(report)
    require(one(rows, 'baseline_witness')['total'] == 2, 'verified input2');end = one(rows, 'retirement');require(end['execute_succeeded'] and end['all_owned_roles_retired'], 'retired owners', end)
    bs = records(rows, 'budget');require(len(bs) == len(p.ROLES) and {r['role'] for r in bs} == p.ROLES and all(r['current_bytes'] == 0 and r['peak_bytes'] <= r['limit_bytes'] for r in bs), 'same21 bounded retired roles', bs)
    return rows, prefix, case


def main():
    ap = argparse.ArgumentParser(description=__doc__);ap.add_argument('--caller', required=True, type=Path);ap.add_argument('--exporter', required=True, type=Path);ap.add_argument('--timeout-seconds', type=int, default=90);args = ap.parse_args();require(1 <= args.timeout_seconds <= 180, 'finite timeout');directory = Path(tempfile.mkdtemp(prefix='grammar-native-fragment-smoke-'))
    try:
        fixture = directory / 'fixture';run([str(args.exporter.resolve()), str(fixture)], 'export', directory, args.timeout_seconds);exported = read_report(directory / 'export.stdout');e = one(exported, 'fixture_export')
        require(e['source_nodes'] == 25 and e['source_edges'] == 32 and e['source_optimum'] == 2 and e['fragment_optimum'] == 1, 'independent finite fixture', e)
        groups = p.qualified.group_map(exported);region = 0
        for bits in groups.values():region |= bits
        model = {}
        for tag, op in (('donor_price', 'join'), ('fragment_price', 'fragment')):
            for r in records(exported, tag):
                k = key(op, r['donors'], r.get('topology', 0));require(k not in model, 'unique literal proposal model', r);model[k] = r['exact_value']
        seeds = {r['root']: r['exact_value'] for r in records(exported, 'seed_price')};require(seeds == {2: 3, 7: 2}, 'old literal roots3/2', seeds)
        for name, op, order in (('legacy', 'join', 'balanced'), ('diverse', 'join', 'diverse'), ('fragment', 'fragment', 'diverse'), ('outside1', 'fragment', 'diverse')):
            rows, prefix, case = invoke(args, directory, fixture, name, op, order);common, probes, arms = p.split(rows)
            for tag in (('reuse_policy', 'port_selection_policy') if name == 'outside1' else ('reuse_policy', 'port_selection_policy', 'generation_policy')):
                policy = one(common, tag);require(policy['donor_operator'] == op and policy['donor_catalogue'] == order, 'captured default/opt-in policy', policy)
                if tag != 'reuse_policy':require(policy['donor_request_cap'] == (255 if op == 'fragment' else 256) and policy['fragment_pair_cap'] == (32640 if op == 'fragment' else 0) and policy['fragment_forms_per_triple'] == (3 if op == 'fragment' else 0), 'explicit form versus pair bounds', policy)
            require(len(probes) == 1, 'one proper R8 port', probes);probe = probes[0];r = one(probe, 'productive_port_probe');require((r['parent'], r['clade']) == (1, 0) and r['promoted'] and not r['source_constructed'], 'supported cheap promotion', r)
            for row in probe:
                require(row['kind'] not in p.SCREEN_FORBIDDEN and not row['kind'].startswith('response_novelty'), 'no actual/cold/root/publication/novelty in screen', row)
                if 'source_constructed' in row:require(row['source_constructed'] is False, 'Source-free screen', row)
                if row['kind'] == 'prefilter_description':request(row, groups, region, op)
            final = one(common, 'screen_preparation_final');require(final['initialize_calls'] == 1 and final['rebind_attempts'] == final['rebind_successes'] == 0 and final['adoptions'] == 0 and not final['pending'] and not final['trial'] and final['attempts'] == r['attempts'], 'shared immutable Base lifetime', final, r)
            summary = one(common, 'productive_screen_summary')
            bank = one(probe, 'arm_profile_bank_final');require(not bank['pending'] and not bank['trial'] and bank['adoptions'] == 0, 'screen numerical owner has no adoption lease', bank)
            for field in ('states', 'products', 'choices'):require(bank[field] == r[field], 'captured bank lifetime counters', field, bank, r)
            for field in ('states', 'products', 'choices'):require(r[field] <= one(common, 'port_selection_policy')['aggregate_' + ('state' if field == 'states' else 'product' if field == 'products' else 'choice') + '_cap'], 'finite numeric aggregate cap', field, r)
            bindings = records(probe, 'screen_preparation_binding');require([x['phase'] for x in bindings] == ['initialize', 'discard'], 'one initialize then explicit discard', bindings)
            for x in bindings:
                p.uints(x, 'port_index', 'parent', 'clade', 'generation', 'work', 'work_delta', 'attempts', 'copy_bytes')
                require((x['port_index'], x['parent'], x['clade']) == (r['port_index'], 1, 0) and x['generation'] == final['generation'] and x['numeric_owners_retired'] and not x['source_constructed'], 'actual binding frame/retirement', x)
            require(probe.index(bank) < probe.index(bindings[-1]) < probe.index(r), 'bank snapshot -> discard -> result')
            cats = [x for x in probe if x['kind'] in ('prefilter_catalogue', 'directed_catalogue')]
            desc = records(probe, 'prefilter_description') + records(probe, 'trial_description')
            for x in cats:require(x['donor_operator'] == op and x['donor_catalogue'] == order and x['preparation_generation'] == final['generation'], 'same policy and owner across cheap/numeric', x)
            require(len(cats) + len(desc) <= r['attempts'] <= 325, 'observed calls share finite preparation attempts', r)
            outside = records(probe, 'screen_outside');require(len(outside) == 1, 'promotion consumed before outside initialization')
            lower = sum(x['work_delta'] for x in bindings) + sum(x['work'] for x in cats + desc + outside + records(probe, 'trial_value')) + max(bank['work'] if bank['available'] else 0, sum(x['work'] for x in records(probe, 'trial_function')))
            require(lower <= r['work'] <= one(common, 'port_selection_policy')['screen_work'] and final['work'] <= r['work'], 'disjoint paid WORK including refused prefixes', lower, r)
            for field in p.COUNTERS:require(summary[field] == r[field], 'nonrefunded aggregate delta', field)
            if name == 'outside1':
                require(r['unknown'] and not r['exact_value_available'] and r['exact_Q'] == MAX and summary['incomplete'], 'capped outside unknown', r, summary);p.no_outputs(common, arms, prefix, 'screen_cap');continue
            wanted = 1 if op == 'fragment' else 2
            require(r['prefix_complete'] and not r['unknown'] and r['exact_value_available'] and r['exact_Q'] == wanted, 'complete observed Q', r);phases(probe, groups, region, model, seeds, e['patterns'], op)
            require(set(arms) == {p.DIRECTED} and one(common, 'summary')['complete'], 'fresh selected arm', arms);arm = arms[p.DIRECTED];di, fi, vi, req, best = phases(arm, groups, region, model, seeds, e['patterns'], op)
            a = one(arm, 'arm_summary');require(a['complete'] and not a['capped'] and not a['deadline'] and a['initial_value'] == 2 and a['retained_value'] == wanted and a['adoptions'] == 1 and a['strict_adoptions'] == int(op == 'fragment') and a['exploratory_adoptions'] == int(op == 'join') and a['retained_root_exact'] and a['staged_chart_matches_retained'] and a['publication_verified'], 'actual strict/exploratory retained outcome', a)
            require(a['descriptions'] == len(di) and a['complete_trials'] == len(fi) and a['unknown_trials'] == 0 and a['prepared_build_calls'] == a['cold_build_calls'] == a['prepared_clone_outputs'] == a['cold_clone_outputs'] == 1, 'observed arm counters/clones', a)
            choice = one(arm, 'admission_choice');commit = one(arm, 'admission_commit');k = ('refresh', choice['round'], choice['raw_recipe']);anchor = req[(0, choice['raw_recipe'])]['root'];require((choice['ranked_exact_value'], choice['raw_recipe']) == best and vi[k]['exact_value'] == wanted and choice['refresh_required'], 'fresh Current best-Q revalidation', choice, best)
            builds = [x for x in records(arm, 'patch') if x.get('phase') in ('prepared', 'cold')];require(len(builds) == 2 and {x['phase'] for x in builds} == {'prepared', 'cold'}, 'actual/cold builds', builds)
            for b in builds:
                require(all(b.get(x) is True for x in ('complete', 'changed', 'single_port', 'prefix_preserved', 'observations_preserved', 'canonical_keys_unique')) and b['connector_count'] == (2 if op == 'fragment' else 1), 'checked structure', b)
                if op == 'fragment':require(b['added_nodes'] == 2 and b['added_edges'] == 5 and b['root_action'] == 'created' and all(b[f'connector{i}_anchor'] == b[f'connector{i}_origin'] == anchor and not b[f'connector{i}_enlarged'] for i in range(2)), 'two real Root origins, no fragment union', b)
            preview = one(arm, 'preview_actual_comparison');repair = one(arm, 'admission_comparison');require(preview['complete'] and preview['equal'] and preview['patterns'] == e['patterns'] and preview['h_verified_by_full_function_equality'] and not preview['actual_h_requeried'], 'complete function equality transfers H', preview)
            require(repair['repair_exact'] and repair['equal'] and repair['joined_exact'] == repair['predicted_union'] == repair['repaired_root'] == wanted and not repair['source_adopted'] and commit['source_adopted'] and commit['current_best'] == wanted, 'exact private root before Source commit', repair, commit)
            pos = {id(x): i for i, x in enumerate(arm)};require(pos[id(vi[k])] < min(pos[id(x)] for x in builds) and max(pos[id(x)] for x in builds) < pos[id(preview)] < pos[id(repair)] < pos[id(commit)], 'refresh -> builds -> equality -> repair -> commit')
            comparisons = records(arm, 'patch_comparison');require(len(comparisons) == 2 and {x['direction'] for x in comparisons} == {0, 1} and all(x['complete'] and x['observations_preserved'] and x['productions_preserved'] for x in comparisons), 'bidirectional Source parity');profile = one(arm, 'profile_comparison');require(profile['complete'] and profile['equal'], 'actual/cold full profiles')
            snapshot = one(arm, 'arm_profile_bank_final');require(snapshot['available'] and snapshot['initialized'] and snapshot['adoptions'] == 1 and snapshot['states'] > 0 and snapshot['products'] > 0 and snapshot['choices'] > 0 and snapshot['trial_attempts'] >= len(fi) and not snapshot['pending'] and not snapshot['trial'] and snapshot['trial_work'] <= snapshot['work'] and snapshot['trial_states'] <= snapshot['states'] and snapshot['trial_products'] <= snapshot['products'], 'one nonrefilling adopted bank lifetime', snapshot)
            family = Path(str(prefix) + '.' + p.DIRECTED + '.family.pb');context = Path(str(prefix) + '.' + p.DIRECTED + '.context.pb');run([str(args.exporter.resolve()), '--check', str(fixture / 'SOURCE.pb'), str(family), str(context), str(wanted), op, str(anchor)], 'owned', case, args.timeout_seconds)
            check = one(read_report(case / 'owned.stdout'), 'owned_check');w = one(arm, 'context_witness');require(check['complete'] and check['observations_preserved'] and check['old_span_preserved'] and check['context_source_member'] and check['source_optimum'] == check['context_optimum'] == check['assigned_total'] == w['total'] == wanted and check['actual_ua'] == w['actual_ua'], 'independent owned score/UA/payload/span/member', check, w)
            if op == 'fragment':require(check['new_proper_clade'], 'new missing proper clade materialized', check)
    except Exception:
        print('fragment caller artifacts retained:', directory, flush=True);raise
    shutil.rmtree(directory);print('fragment caller passed: donor2/newfragment1, complete through-prices, proper clade, caps and retirement');return 0

if __name__ == '__main__':raise SystemExit(main())
