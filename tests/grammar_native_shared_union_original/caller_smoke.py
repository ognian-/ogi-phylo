#!/usr/bin/env python3
"""Public-contract controls: shared Base preparation and same-ID root union."""
import argparse
import importlib.util
import hashlib
from pathlib import Path
import shutil
import tempfile

old = Path(__file__).resolve().parents[1] / 'grammar_native_productive_original' / 'caller_smoke.py'
spec = importlib.util.spec_from_file_location('qualified_productive_smoke', old)
p = importlib.util.module_from_spec(spec)
spec.loader.exec_module(p)
require, one, records, run, read_report = p.require, p.one, p.records, p.run, p.read_report
MAX = p.MAX


def retirement(rows):
    base = one(rows, 'baseline_witness')
    require(base.get('total') == 5 and base.get('whole_verified') is True and base.get('original_observations_verified') is True, 'independent old whole5', base)
    end = one(rows, 'retirement')
    require(end.get('execute_succeeded') is True and end.get('all_owned_roles_retired') is True, 'all owners retired', end)
    budgets = records(rows, 'budget')
    require(len(budgets) == len(p.ROLES) and {r.get('role') for r in budgets} == p.ROLES, 'same21 roles', budgets)
    for r in budgets:
        p.uints(r, 'current_bytes', 'peak_bytes', 'limit_bytes', 'copy_bytes')
        require(r['current_bytes'] == 0 and r['peak_bytes'] <= r['limit_bytes'], 'finite retired storage', r)


def exact_numeric(rows, groups):
    di, fi, vi = p.qualified.phases(rows, {}, True, True, 1)
    requests, candidates, seeds = p.qualified.directed_checks(rows, di, fi, vi, False, groups, groups[(1, 0)], 1)
    require(seeds and {r['root'] for r in seeds.values()} == {2, 3} and all(r['complete'] and r['exact'] and not r['unknown'] and r['current_before'] == r['exact_value'] == 5 for r in seeds.values()), 'both complete old attached root prices5', seeds)
    require(requests and set(candidates) == set(requests), 'entire finite regenerated pair pool classified', requests, candidates)
    cats = {(r['stage'], r['round']): r for r in records(rows, 'directed_catalogue')}
    require(set(cats) == {('roots', 0), ('donors', 0)} and all(r['complete'] and not r['unknown'] and not r['family_truncated'] and not r['request_truncated'] for r in cats.values()) and cats[('roots', 0)]['roots'] == len(seeds) and cats[('donors', 0)]['requests'] == len(requests), 'complete finite seed/donor catalogues', cats)
    numeric = {('seed',) + k for k in seeds} | {('scan',) + k for k, r in candidates.items() if r['decision'] == 'changed'}
    require(set(fi) == set(vi) == numeric, 'complete full function and H for every seed/changed pair', fi, vi, numeric)
    positions = {id(r): i for i, r in enumerate(rows)}
    for k in numeric:
        require(k in di and di[k]['complete'] and fi[k]['complete'] and not fi[k]['unknown'] and vi[k]['complete'] and vi[k]['exact'] and not vi[k]['unknown'] and positions[id(di[k])] < positions[id(fi[k])] < positions[id(vi[k])], 'description -> complete correlated function -> exact whole H', k)
    priced = []
    for k, c in candidates.items():
        require(c['current_before'] == 5 and not c['used_key_skip'] and not c['unknown'], 'unchanged Base numeric scope', c)
        if c['decision'] == 'changed':
            require(c['complete'] and c['exact'] and vi[('scan',) + k]['exact_value'] == c['exact_value'] and c['exact_value'] in (4, 5), 'complete finite union exact price', c)
            priced.append(c['exact_value'])
        else:
            require(c['decision'] in ('represented', 'unsupported') and not c['complete'] and not c['exact'] and c['exact_value'] == MAX and ('scan',) + k not in fi, 'known structural skip not priced as flat', c)
    require(priced and min(priced) == 4, 'minimum observed whole Q4', priced)


def screen(common, probes, mode, count, groups, expected):
    policy = one(common, 'port_selection_policy')
    require(policy.get('preparation') == mode and policy.get('root_union') in ('local', 'refuse'), 'captured policies', policy)
    require(policy.get('aggregate_attempt_cap') == (35 if mode == 'shared' else 34) * count + 290, 'captured attempt formula including rebind', policy)
    summary = one(common, 'productive_screen_summary')
    require(len(probes) == summary['matched_ports'] == count and not summary.get('global_closure_claim'), 'bounded matched prefix', summary)
    results = []
    for i, rows in enumerate(probes):
        r = one(rows, 'productive_port_probe');results.append(r)
        require((r['parent'], r['clade']) == ((23, 0) if i == 0 else (1, 0)), 'larger barren region first', r)
        p.uints(r, 'work', 'attempts', 'states', 'products', 'choices', 'exact_Q')
        require(r.get('source_constructed') is False and r['attempts'] <= 325, 'bounded Source-free probe', r)
        for row in rows:
            require(row['kind'] not in p.SCREEN_FORBIDDEN and not row['kind'].startswith('response_novelty'), 'no candidate/cold/root/publication/novelty in screen', row)
            if 'source_constructed' in row:
                require(row['source_constructed'] is False, 'screen creates no Source', row)
            if row['kind'] in ('prefilter_description', 'directed_request', 'directed_seed_value'):
                p.cover(row, groups, (r['parent'], r['clade']))
        bank = records(rows, 'arm_profile_bank_final')
        require(len(bank) == int(r['promoted']), 'promotion counts before numeric init', bank, r)
        if not r['promoted']:
            require(not any(row['kind'] in p.NUMERIC for row in rows), 'cheap negative creates no numeric state', rows)
        for b in bank:
            require(not b['trial'] and not b['pending'], 'no numeric lease at retirement', b)
            require(rows.index(b) < rows.index(r), 'bank snapshot before probe result', b, r)
            for k in ('states', 'products', 'choices'):
                require(b[k] == r[k], 'no counter refunds', b, r)
        if i == 0:
            require(not r['promoted'] and not r['structural_changed'] and r['prefix_complete'] and not r['unknown'] and r['exact_Q'] == MAX, 'known bounded barren', r)
        bindings = records(rows, 'screen_preparation_binding')
        for b in bindings:
            p.uints(b, 'port_index', 'parent', 'clade', 'generation', 'revision_before', 'revision_after', 'work', 'work_delta', 'attempts', 'rebind_attempts', 'rebind_work', 'rebind_successes', 'copy_bytes')
            p.bools(b, 'complete', 'numeric_owners_retired', 'source_constructed')
            require(all(b[k] == r[k] for k in ('port_index', 'parent', 'clade')) and b.get('mode') == mode and not b['source_constructed'], 'typed binding joins actual probe frame', b, r)
        require(bindings and bindings[0].get('phase') == ('initialize' if i == 0 or mode == 'per-port' else 'rebind'), 'init once or explicit Base rebind', bindings)
        if i and mode == 'shared':
            bind = bindings[0]
            require(bind['complete'] and bind['numeric_owners_retired'] and bind['revision_after'] > bind['revision_before'], 'fresh atomic binding after numeric teardown', bind)
        require(bindings[-1].get('phase') == 'discard' and bindings[-1]['numeric_owners_retired'], 'explicit trial revocation after numeric teardown', bindings)
        if bank:
            require(rows.index(bank[0]) < rows.index(bindings[-1]) < rows.index(r), 'bank-final -> discard -> result', rows)
        cats = [x for x in rows if x['kind'] in ('prefilter_catalogue', 'directed_catalogue')]
        descriptions = records(rows, 'trial_description') + records(rows, 'prefilter_description')
        require(len(cats) + len(descriptions) + int(i > 0 and mode == 'shared') <= r['attempts'], 'observed preparation calls and rebind stay charged', r)
        prep_work = sum(x['work_delta'] for x in bindings) + sum(x['work'] for x in cats + descriptions)
        bank_work = bank[0]['work'] if bank and bank[0]['available'] else 0
        functions = records(rows, 'trial_function');values = records(rows, 'trial_value');outside = records(rows, 'screen_outside')
        require(len(outside) == int(r['promoted']), 'promotion charged before outside initialization', outside, r)
        for x in functions + values + outside + cats + descriptions:
            p.uints(x, 'work')
        lower = prep_work + sum(x['work'] for x in values + outside) + max(bank_work, sum(x['work'] for x in functions))
        require(lower <= r['work'], 'disjoint observed work lower bound cannot disappear', lower, r)
        if cats:
            require(rows.index(bindings[0]) < min(rows.index(x) for x in cats) and all(x['preparation_generation'] == bindings[0]['generation'] for x in cats), 'binding precedes actual generation-framed catalogues', bindings, cats)
    for key in p.COUNTERS:
        require(summary[key] == sum(r[key] for r in results), 'per-probe deltas sum to lifetime aggregate', key, summary, results)
    require(summary['attempts'] <= policy['aggregate_attempt_cap'] and sum(r['work'] for r in results) <= policy['screen_work'], 'one shared screen budget', summary)
    final = records(common, 'screen_preparation_final')
    if mode == 'shared':
        require(len(final) == 1, 'one shared final snapshot', final);f = final[0]
        p.uints(f, 'generation', 'work', 'initialization_work', 'attempts', 'rebind_attempts', 'rebind_work', 'rebind_successes', 'initialize_calls')
        require(f['initialize_calls'] == 1 and f['rebind_attempts'] == f['rebind_successes'] == count - 1 and f['attempts'] == summary['attempts']
                and f['adoptions'] == 0 and not f['pending'] and not f['trial'] and f['work'] <= sum(r['work'] for r in results), 'single Base lifetime charged once', f, results)
        binds = [b for rows in probes for b in records(rows, 'screen_preparation_binding')]
        require({b['generation'] for b in binds} == {f['generation']}, 'stable immutable Base owner generation', binds)
        require(all(a['work'] <= b['work'] and a['attempts'] <= b['attempts'] for a, b in zip(binds, binds[1:])), 'cumulative monotone snapshots', binds)
        require(sum(b['work_delta'] for b in binds) <= f['work'], 'binding deltas charged once, no snapshot re-debit', binds, f)
    else:
        require(not final, 'per-port owners retain legacy scope', final)
    if expected == 'positive':
        require(summary['selected'] and not summary['incomplete'] and summary['promoted_ports'] == 1 and summary['unknown_ports'] == 0, 'complete positive screen', summary)
        require(results[-1]['exact_value_available'] and results[-1]['exact_Q'] == 4, 'exact complete full-root union H4', results[-1])
        p.selected(common, 1, 2, 6, 4)
        exact_numeric(probes[-1], groups)
    elif expected == 'cap':
        require(not summary['selected'] and summary['incomplete'] and summary['promoted_ports'] == 1 and results[-1]['unknown'] and not results[-1]['exact_value_available'], 'capped numeric init unknown', summary, results)
    else:
        require(not summary['selected'] and not summary['unknown_ports'], 'known finite none', summary)
    return final[0] if final else None


def arm(rows):
    begin = one(rows, 'arm_begin')
    require((begin.get('baseline'), begin.get('source_nodes'), begin.get('source_edges')) == (5, 25, 36), 'fresh selected Base owner', begin)
    s = one(rows, 'arm_summary')
    require(s['complete'] and not s['capped'] and not s['deadline'] and s['initial_value'] == 5 and s['retained_value'] == 4
            and s['strict_adoptions'] == s['adoptions'] == 1 and s['exploratory_adoptions'] == 0
            and s['publication_verified'] and s['retained_root_exact'] and s['staged_chart_matches_retained'], 'strict same-ID admission and verified retained output', s)
    choice = one(rows, 'admission_choice');commit = one(rows, 'admission_commit')
    di, fi, vi = p.qualified.phases(rows, {}, True, True, 8)
    key = ('refresh', choice['round'], choice['raw_recipe'])
    require(key in di and key in fi and key in vi and di[key]['decision'] == 'changed' and di[key]['root_action'] == 'family_union'
            and di[key]['connector0_reused'] and di[key]['connector0_enlarged'] and vi[key]['exact_value'] == 4, 'fresh full enlarged function/H before builds', di.get(key), vi.get(key))
    patches = [r for r in records(rows, 'patch') if r.get('phase') in ('prepared', 'cold')]
    require(len(patches) == 2 and {r['phase'] for r in patches} == {'prepared', 'cold'}, 'actual prepared and cold union', patches)
    for r in patches:
        require(all(r.get(k) is True for k in ('complete', 'changed', 'single_port', 'prefix_preserved', 'observations_preserved', 'canonical_keys_unique'))
                and r.get('root_action') == 'family_union' and r.get('connector0_reused') and r.get('connector0_enlarged') and r.get('root') == 2, 'same-ID actual whole-family enlargement', r)
    preview = one(rows, 'preview_actual_comparison');comparison = one(rows, 'admission_comparison')
    require(all(preview.get(k) is True for k in ('complete', 'equal', 'h_verified_by_full_function_equality')) and preview['rows'] > 0, 'full-vector preview equality transfers exact H', preview)
    require(comparison['repair_exact'] and comparison['equal'] and comparison['joined_exact'] == comparison['predicted_union'] == comparison['repaired_root'] == 4
            and not comparison['source_adopted'] and commit['source_adopted'] and commit['current_best'] == 4 and commit['nodes'] == 25, 'private exact root before external Source adoption', comparison, commit)
    positions = {id(r): i for i, r in enumerate(rows)}
    require(positions[id(vi[key])] < min(positions[id(r)] for r in patches) and max(positions[id(r)] for r in patches) < positions[id(preview)] < positions[id(comparison)] < positions[id(commit)], 'refresh -> actual builds -> equality -> private repair -> commit')
    require(len(records(rows, 'patch_comparison')) == 2 and all(r['complete'] and r['observations_preserved'] and r['productions_preserved'] for r in records(rows, 'patch_comparison')), 'bidirectional full Source comparison')
    prof = one(rows, 'profile_comparison');require(prof['complete'] and prof['equal'], 'actual/cold full function equality', prof)
    bank = one(rows, 'arm_profile_bank_final');require(bank['adoptions'] == 1 and not bank['pending'] and not bank['trial'], 'adopted bank retains no lease', bank)


def invoke(args, directory, fixture, mode, name, union='local', count=2, outside=100000000):
    case = directory / name;case.mkdir();report = case / 'report.jsonl';prefix = case / 'owned'
    command = [str(args.caller.resolve()), str(fixture / 'SOURCE.pb'), str(fixture / 'WITNESS.pb'), str(report), '--output-prefix', str(prefix),
               '--producer', 'four', '--generation', 'directed', '--admission', 'demand', '--expected-score', '5', '--min-leaves', '6', '--max-leaves', '7',
               '--bank', '1', '--geometry-limit', '256', '--screen-ports', '1', '--port-selection', 'productive', '--port-probes', str(count),
               '--preparation', mode, '--root-union', union, '--outside-work', str(outside)]
    run(command, 'caller', case, args.timeout_seconds);rows = read_report(report);retirement(rows)
    return rows, prefix, case


def main():
    ap = argparse.ArgumentParser(description=__doc__);ap.add_argument('--caller', required=True, type=Path);ap.add_argument('--exporter', required=True, type=Path);ap.add_argument('--timeout-seconds', type=int, default=60);args = ap.parse_args()
    require(1 <= args.timeout_seconds <= 180, 'finite timeout');directory = Path(tempfile.mkdtemp(prefix='grammar-native-shared-union-smoke-'))
    try:
        fixture = directory / 'fixture';run([str(args.exporter.resolve()), str(fixture)], 'export', directory, args.timeout_seconds)
        exported = read_report(directory / 'export.stdout');e = one(exported, 'fixture_export');groups = p.qualified.group_map(exported)
        require(e['source_parses'] == 4 and e['source_optimum'] == e['witness_score'] == 5 and e['union_parses'] == 11 and e['union_optimum'] == 4, 'independent finite full-product fixture', e)
        checks = [];finals = [];digests = []
        for mode in ('per-port', 'shared'):
            rows, prefix, case = invoke(args, directory, fixture, mode, mode);common, probes, arms = p.split(rows)
            finals.append(screen(common, probes, mode, 2, groups, 'positive'));require(set(arms) == {p.DIRECTED}, 'one fresh demand arm', arms)
            arm(arms[p.DIRECTED]);s = one(common, 'summary');require(s['qualified'] and s['complete'], 'complete positive publication', s)
            family = Path(str(prefix) + '.' + p.DIRECTED + '.family.pb');context = Path(str(prefix) + '.' + p.DIRECTED + '.context.pb')
            run([str(args.exporter.resolve()), '--check', str(fixture / 'SOURCE.pb'), str(family), str(context), '4'], 'owned-check', case, args.timeout_seconds)
            check = one(read_report(case / 'owned-check.stdout'), 'owned_check');checks.append(check)
            digests.append(tuple(hashlib.sha256(x.read_bytes()).hexdigest() for x in (family, context)))
            require(all(check.get(k) is True for k in ('complete', 'observations_preserved', 'old_span_preserved', 'context_source_member')) and check['source_optimum'] == check['context_optimum'] == check['assigned_total'] == 4, 'independent owned scalar score, span and membership', check)
            witness = one(arms[p.DIRECTED], 'context_witness');require(witness['total'] == check['assigned_total'] and witness['actual_ua'] == check['actual_ua'], 'actual UA equals publication claim', witness, check)
        require(checks[0] == checks[1] and digests[0] == digests[1], 'same exact owned output bytes with shared preparation', checks, digests)
        for name, union, count, outside, expected, stop in [('refuse', 'refuse', 2, 100000000, 'none', 'no_qualifying_port'), ('probes1', 'local', 1, 100000000, 'none', 'no_qualifying_port'), ('outside1', 'local', 2, 1, 'cap', 'screen_cap')]:
            rows, prefix, case = invoke(args, directory, fixture, 'shared', name, union, count, outside);common, probes, arms = p.split(rows)
            screen(common, probes, 'shared', count, groups, expected);p.no_outputs(common, arms, prefix, stop)
    except Exception:
        print('shared-union smoke failure artifacts retained:', directory, flush=True);raise
    shutil.rmtree(directory);print('shared-union caller smoke passed: Base rebind parity, same-ID5-to4, refuse and cap controls');return 0

if __name__ == '__main__':
    raise SystemExit(main())
