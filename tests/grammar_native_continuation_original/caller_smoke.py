#!/usr/bin/env python3
"""Current epochs, mixed producers and coherent exterior interaction."""
import argparse
import importlib.util
from pathlib import Path
import shutil
import subprocess
import tempfile

_spec = importlib.util.spec_from_file_location(
    'qualified_port_helpers', Path(__file__).resolve().parents[1] /
    'grammar_native_port_original' / 'caller_smoke.py')
q = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(q)
require, one, read_report, run = q.require, q.one, q.read_report, q.run
MAX = (1 << 64) - 1
ROLES = {'source', 'witness', 'baseline', 'base_chart', 'repair_chart', 'outside',
         'candidate0', 'candidate1', 'query', 'metadata', 'witness_preparation',
         'local_graph', 'local_chart', 'local_scratch', 'raw', 'assigned',
         'verification', 'writer', 'patch_preparation', 'profile_bank',
         'response_novelty'}


def records(rows, kind):
    return [row for row in rows if row['kind'] == kind]


def uints(row, *keys):
    require(all(q.integer(row.get(key)) and row[key] <= MAX for key in keys),
            'uint64 fields', keys, row)


def limit_checks(rows, current, requested=None, optional_fixed=False, columns=1):
    requested = {} if requested is None else requested
    defaults = {'call-work': 200_000_000, 'publication-reserve-work': 200_000_000,
                'selection-work': 1_200_000_000, 'selection-seconds': 10,
                'refresh-work': 400_000_000}
    captured = {key: requested.get(key, value) for key, value in defaults.items()}
    reuse = one(rows, 'reuse_policy')
    fields = {'call-work': 'call_work', 'publication-reserve-work': 'publication_reserve_work',
              'selection-work': 'selection_work', 'refresh-work': 'refresh_work'}
    uints(reuse, *fields.values(), 'selection_soft_ns')
    require(all(reuse[field] == captured[flag] for flag, field in fields.items())
            and reuse['selection_soft_ns'] == captured['selection-seconds'] * 1_000_000_000,
            'requested/default limits captured exactly', reuse, requested)
    explicit = {'selection-work': 'selection_work_explicit',
                'selection-seconds': 'selection_time_explicit', 'refresh-work': 'refresh_work_explicit'}
    require(all(reuse.get(field) is (flag in requested) for flag, field in explicit.items()),
            'omission and explicit phase controls remain distinct', reuse, requested)
    if current:
        policy, summary = one(rows, 'continuation_policy'), one(rows, 'continuation_summary')
        uints(policy, 'call_work', 'publication_reserve', 'selection_work', 'selection_soft_ns',
              'refresh_work', 'work_cap', 'soft_ns')
        require(policy['call_work'] == captured['call-work']
                and policy['publication_reserve'] == captured['publication-reserve-work']
                and policy['selection_work'] == min(policy['work_cap'],
                    captured['selection-work'] if 'selection-work' in requested else policy['work_cap'])
                and policy['refresh_work'] == min(policy['work_cap'],
                    captured['refresh-work'] if 'refresh-work' in requested else policy['work_cap'])
                and policy['selection_soft_ns'] == min(policy['soft_ns'],
                    captured['selection-seconds'] * 1_000_000_000
                    if 'selection-seconds' in requested else policy['soft_ns'])
                and all(policy.get(field) is (flag in requested) for flag, field in explicit.items()),
                'Current effective phase ceilings only narrow outer lifetime limits', policy, reuse)
        uints(summary, 'selection_work_spent', 'refresh_work_spent', 'selection_ns')
        require(summary['selection_work_spent'] <= policy['selection_work']
                and summary['refresh_work_spent'] <= policy['refresh_work']
                and summary['selection_work_spent'] + summary['refresh_work_spent'] <= summary['work'],
                'phase WORK is spent inside the same global ledger', summary, policy)
        for key, total in (('selection_work', 'selection_work_spent'),
                           ('refresh_work', 'refresh_work_spent'), ('selection_ns', 'selection_ns')):
            spent = 0
            for end in records(rows, 'continuation_epoch_end'):
                uints(end, key)
                spent += end[key]
                require(spent <= summary[total], 'epoch intervals never refill phase ceilings', key, end)
        for bootstrap in records(rows, 'continuation_bootstrap'):
            uints(bootstrap, 'ns', 'assignment_ns', 'chart_ns', 'support_ns')
        for kind in ('continuation_geometry', 'continuation_catalogue', 'arm_outside',
                     'continuation_repair', 'continuation_publication'):
            for row in records(rows, kind):
                uints(row, 'ns')
                if kind == 'continuation_publication':
                    uints(row, 'planned_work')
                    if row.get('complete') is True:
                        require(row['planned_work'] == 132 * columns,
                                'whole TREE plan is 4*(17 nodes+16 edges)*original columns', row, columns)
        if summary.get('publication_verified') is True:
            publication = one(rows, 'continuation_publication')
            uints(publication, 'work', 'error')
            require(publication.get('complete') is True and publication['error'] == 0
                    and publication['work'] <= summary['work'],
                    'fresh publication evidence is paid once', publication, summary)
    else:
        policies = records(rows, 'admission_policy')
        require(len(policies) == 1 or (optional_fixed and not policies),
                'fixed represented arm captures its declared limits', policies)
        if policies:
            policy = policies[0]
            uints(policy, 'call_work', 'publication_work_reserve', 'selection_work',
                  'selection_soft_ns', 'refresh_work')
            require(policy['call_work'] == captured['call-work']
                    and policy['publication_work_reserve'] == captured['publication-reserve-work']
                    and policy['selection_work'] == captured['selection-work']
                    and policy['selection_soft_ns'] == captured['selection-seconds'] * 1_000_000_000
                    and policy['refresh_work'] == captured['refresh-work'],
                    'fixed captured phase defaults/overrides stay unchanged', policy)
            for arm in records(rows, 'arm_summary'):
                uints(arm, 'selection_work', 'refresh_work', 'selection_ns')
                require(arm['selection_work'] <= policy['selection_work']
                        and arm['refresh_work'] <= policy['refresh_work'],
                        'fixed phase spend remains within its own ledger', arm, policy)


def entry_values(rows, witness, source, current):
    if current:
        bootstrap, summary = one(rows, 'continuation_bootstrap'), one(rows, 'continuation_summary')
        uints(bootstrap, 'witness_value', 'initial_value', 'bootstrap_span_gain')
        require(bootstrap.get('complete') is True and bootstrap['witness_value'] == witness
                and bootstrap['initial_value'] == source
                and bootstrap['bootstrap_span_gain'] == witness - source,
                'entry geometry W is separate from exact Source V', bootstrap)
        summaries = [summary]
    else:
        summary = one(rows, 'summary')
        uints(summary, 'witness_value', 'source_initial_value', 'bootstrap_span_gain')
        require(summary['witness_value'] == witness and summary['source_initial_value'] == source
                and summary['bootstrap_span_gain'] == witness - source,
                'fixed entry reports preexisting Source-span benefit', summary)
        summaries = records(rows, 'arm_summary')
    for row in summaries:
        uints(row, 'witness_value', 'source_initial_value', 'bootstrap_span_gain', 'new_edit_gain')
        final = row['final_value'] if current else row['retained_value']
        require(row['witness_value'] == witness and row['source_initial_value'] == source
                and row['initial_value'] == source and final <= source
                and row['bootstrap_span_gain'] == witness - source
                and row['new_edit_gain'] == source - final,
                'preexisting span and actual new edit gains have distinct authorities', row)


def literal_cost(tree):
    """Original one-column four-state Sankoff; no chart/profile kernel."""
    if isinstance(tree, str):
        state = 'ACGT'.index(tree)
        return tuple(0 if s == state else 1000000 for s in range(4))
    child_costs = [literal_cost(child) for child in tree]
    return tuple(sum(min(cost[t] + (s != t) for t in range(4))
                     for cost in child_costs) for s in range(4))


def literal_joint_control():
    # G-fixed UA -> hard star(RA,RB,fixed C). Labels below denote separate
    # original taxa even when their observed states coincide.
    old = ((('C', 'C'), 'A'), 'A')
    a = ((('A', 'A'), 'C'), 'C')
    b = (('A', 'A'), ('C', 'C'))
    scores = []
    for ra, rb in ((old, old), (a, old), (old, b), (a, b)):
        costs = literal_cost((ra, rb, 'C'))
        totals = [costs[s] + (s != 2) for s in range(4)]
        best = min(totals)
        require(all(s != 2 for s, value in enumerate(totals) if value == best),
                'every optimal literal witness has actual UA1', totals)
        scores.append(best)
    require(scores == [4, 4, 4, 3], 'neutral edit changes another port exterior', scores)
    return scores


def retired(rows, expected, current=False, bootstrap_cap=False):
    if current:
        bootstraps = records(rows, 'continuation_bootstrap')
        require(len(bootstraps) <= 1, 'one Current bootstrap', bootstraps)
        verified = bool(bootstraps) and bootstraps[0].get('complete') is True
        if not verified:
            require(bootstrap_cap and (not bootstraps or bootstraps[0].get('complete') is False),
                    'Current entry is verified or explicitly incomplete under its cap', bootstraps)
        else:
            bootstrap = bootstraps[0]
            require(bootstrap.get('initial_value') == expected
                    and bootstrap.get('patterns_complete') is True
                    and bootstrap.get('incumbent_support_copied') is True,
                    'verified Current literal baseline and owned support', bootstrap)
    else:
        baseline = one(rows, 'baseline_witness')
        require(baseline.get('total') == expected
                and baseline.get('whole_verified') is True
                and baseline.get('original_observations_verified') is True,
                'independently specified legacy input whole score', baseline)
        verified = True
    end = one(rows, 'retirement')
    require(end.get('execute_succeeded') is True and
            end.get('all_owned_roles_retired') is True, 'retired execution', end)
    budgets = records(rows, 'budget')
    require(len(budgets) == len(ROLES) and
            {row.get('role') for row in budgets} == ROLES,
            'exact21 distinct ownership roles', budgets)
    for row in budgets:
        uints(row, 'limit_bytes', 'current_bytes', 'peak_bytes', 'copy_bytes')
        require(row['current_bytes'] == 0 and
                row['peak_bytes'] <= row['limit_bytes'], 'finite retired owner', row)
    return verified


def operator(row):
    require(row.get('producer') in ('four', 'donor_join', 'donor_fragment'), 'explicit producer', row)
    return {'four': 'four', 'donor_join': 'join', 'donor_fragment': 'fragment'}[row['producer']]


def identity(row):
    keys = ('parent', 'clade', 'root', 'nested_edge', 'variant', 'second_nested_edge', 'topology',
            'donor0_parent', 'donor0_clade', 'donor1_parent', 'donor1_clade', 'donor2_parent', 'donor2_clade')
    return (operator(row), *(row.get(key, MAX) for key in keys))


def owned(args, directory, original, source, tree, total, ua, verb='check'):
    run([str(args.exporter.resolve()), verb, str(original), str(source), str(tree), str(total), str(ua)],
        'owned-check', directory, args.timeout_seconds)
    report = read_report(directory / 'owned-check.stdout')
    row = one(report, 'owned_check')
    require(all(row.get(key) is True for key in ('complete', 'observations_preserved', 'old_payload_preserved',
                'old_span_preserved', 'context_source_member'))
            and row['source_optimum'] == row['context_optimum'] == row['assigned_total'] == total
            and row['stored_total'] == total and row['actual_ua'] == row['stored_ua'] == ua,
            'independent optimum, literal UA and old span', row)
    uints(row, 'source_parses', 'source_nodes', 'source_edges')
    require(row['source_parses'] > 0 and row['source_nodes'] > 0 and row['source_edges'] > 0,
            'nonempty actual owned Source enumeration', row)
    if verb == 'check-entry':
        entry = one(report, 'input_source_check')
        uints(entry, 'source_optimum', 'source_parses')
        require(entry.get('complete') is True and entry.get('source_optimum') == 3
                and entry.get('source_parses') == 4 and entry.get('all_four_parses_preserved') is True,
                'all four input displays survive the lower-Source-entry case', entry)
    return row


def query(args, directory, original, final, begin, request, ordinal, columns):
    keys = ('parent', 'clade', 'root', 'topology', 'nested_edge', 'second_nested_edge',
            'donor0_parent', 'donor0_clade', 'donor1_parent', 'donor1_clade', 'donor2_parent', 'donor2_clade')
    values = [request.get(key, MAX) for key in keys]
    command = [str(args.exporter.resolve()), 'query', str(original), str(final),
               str(begin['current_nodes']), str(begin['current_edges']),
               *map(str, values[:3]), operator(request), *map(str, values[3:])]
    require(len(command) == 19, 'literal query interface', command)
    stem = 'literal-query-' + str(ordinal)
    run(command, stem, directory, args.timeout_seconds)
    result = one(read_report(directory / (stem + '.stdout')), 'literal_query')
    require(result['complete'] is True and result['operator'] == operator(request)
            and result['current_value'] == begin['current_value']
            and result['current_nodes'] == begin['current_nodes']
            and result['current_edges'] == begin['current_edges']
            and result['original_sites'] == columns
            and result['patterns'] == 1 and result['pattern_weight'] == columns
            and result['proper_rows'] == len(result['rows']) == len(result['raw_rows']) > 0,
            'independent original-column Current query', result, begin)
    for key in keys:
        require(result[key] == request.get(key, MAX),
                'query actual request', key, result, request)
    uints(result, 'current_value', 'exact_value', 'proper_rows', 'original_sites',
          'patterns', 'pattern_weight', 'current_nodes', 'current_edges')
    require(result['exact_value'] < MAX, 'complete literal value is available', result)
    for compressed, raw in zip(result['rows'], result['raw_rows']):
        uints(compressed, 'baseline')
        uints(raw, 'baseline')
        require(compressed['baseline'] == raw['baseline'] and len(compressed['masks']) == 1
                and raw['masks'] == compressed['masks'] * columns
                and all(q.integer(mask) and 1 <= mask <= 15 for mask in raw['masks']),
                'complete repeated original-basis response', compressed, raw)
    return result


def epoch_scopes(rows):
    epochs, ports, active, port = [], [], None, None
    for row in rows:
        kind = row['kind']
        if kind == 'continuation_epoch_begin':
            require(active is None and port is None and row['epoch'] == len(epochs), 'serial epoch', row)
            active = [row]
        elif kind == 'continuation_epoch_end':
            require(active is not None and port is None and row['epoch'] == active[0]['epoch'], 'epoch end', row)
            active.append(row); epochs.append(active); active = None
        elif kind == 'continuation_port_begin':
            require(active is not None and port is None and row['epoch'] == active[0]['epoch'], 'actual port epoch', row)
            port = [row]; active.append(row)
        elif kind == 'continuation_port_end':
            require(active is not None and port is not None and all(row[key] == port[0][key]
                    for key in ('epoch', 'probe', 'parent', 'clade', 'root', 'carrier', 'leaves')),
                    'actual port end', row)
            port.append(row); ports.append((active[0], port)); port = None; active.append(row)
        else:
            if active is not None and kind.startswith('continuation_'):
                require(row.get('epoch') == active[0]['epoch'], 'continuation row has exact epoch', row)
            if active is not None: active.append(row)
            if port is not None: port.append(row)
    require(active is None and port is None, 'all frames close')
    return epochs, ports


def complete_prices(args, directory, original, final, ports, columns,
                    refresh_requests=None, ordinal_offset=0):
    """Reprice complete values in their exact Current/port/request scope."""
    cache, compared, mixed, response_truth = {}, 0, False, {}
    for begin, scope in ports:
        requests, seeds = dict(refresh_requests or {}), {}
        counts = dict.fromkeys(('four', 'join', 'fragment'), 0)
        for row in records(scope, 'continuation_request'):
            if row.get('stage') != 'scan':
                continue
            uints(row, 'epoch', 'raw_recipe', 'operator_ordinal', 'parent', 'clade', 'root')
            require(row['epoch'] == begin['epoch'] and row['raw_recipe'] not in requests,
                    'mixed raw IDs belong to this exact pool', row)
            requests[row['raw_recipe']] = row
            counts[operator(row)] += 1
        require(counts['four'] <= 60 and counts['join'] <= 100
                and counts['fragment'] <= 96 and len(requests) <= 256,
                'finite mixed operator quotas', counts)
        mixed |= all(counts.values())
        for row in records(scope, 'directed_seed_value'):
            require(row['raw_recipe'] not in seeds, 'one seed per raw ID', row)
            seeds[row['raw_recipe']] = row
        for position, row in enumerate(scope):
            if row['kind'] != 'trial_value':
                continue
            uints(row, 'round', 'raw_recipe', 'exact_value', 'work', 'queries')
            require(row.get('arm') == 'current_mixed' and row['round'] == begin['epoch']
                    and row.get('stage') in ('seed', 'scan', 'refresh'),
                    'price has exact Current scope', row, begin)
            if row.get('complete') is not True:
                require(row.get('exact') is False and row.get('unknown') is True
                        and row['exact_value'] == MAX, 'unknown is not a price', row)
                continue
            require(row.get('exact') is True and row.get('unknown') is False
                    and row['exact_value'] < MAX, 'complete exact price', row)
            stage, raw = row['stage'], row['raw_recipe']
            earlier = scope[:position]
            matching = lambda tag: [item for item in earlier if item['kind'] == tag
                and item.get('stage') == stage and item.get('raw_recipe') == raw
                and item.get('arm') == 'current_mixed' and item.get('round') == begin['epoch']]
            descriptions, functions = matching('trial_description'), matching('trial_function')
            require(descriptions and functions and descriptions[-1].get('complete') is True
                    and functions[-1].get('complete') is True
                    and functions[-1].get('unknown') is False
                    and descriptions[-1].get('source_constructed') is False
                    and functions[-1].get('source_constructed') is False
                    and earlier.index(descriptions[-1]) < earlier.index(functions[-1]),
                    'descriptor precedes complete function and H', row)
            uints(functions[-1], 'rows', 'patterns')
            # Native may prune dominated rows. Its dictionary count is not an
            # independent raw-parse count; Q and the pattern basis are checked.
            require(functions[-1]['rows'] > 0 and functions[-1]['patterns'] == 1,
                    'nonempty complete Native function on one-pattern basis', functions[-1])
            request = (seeds if stage == 'seed' else requests).get(raw)
            require(request is not None, 'explicit complete request tuple', row)
            if stage == 'seed':
                require(request.get('complete') is True and request.get('exact') is True
                        and request.get('existing_root_invariant_ok') is True
                        and request['exact_value'] == row['exact_value']
                        and row['exact_value'] >= begin['current_value'],
                        'attached seed cannot supply a fictitious strict gain', request)
            key = (begin['epoch'], begin['current_generation'], begin['current_nodes'],
                   begin['current_edges'], identity(request))
            if key not in cache:
                require(final.is_file(), 'complete price needs saved Source prefix', row)
                cache[key] = query(args, directory, original, final, begin, request,
                                   ordinal_offset + len(cache), columns)
            require(row['exact_value'] == cache[key]['exact_value'],
                    'every complete price equals original-column oracle', row, cache[key])
            require(functions[-1]['patterns'] == cache[key]['patterns'],
                    'independent compressed pattern dimension', functions[-1], cache[key])
            if stage in ('scan', 'refresh') and descriptions[-1].get('decision') == 'changed':
                response_key = (begin['epoch'], raw, stage)
                require(response_key not in response_truth, 'unique complete same-frame response oracle', response_key)
                response_truth[response_key] = cache[key]
            compared += 1
    return compared, mixed, response_truth


def publication_order(epoch, request_identity=identity):
    commits = records(epoch, 'continuation_commit')
    require(len(commits) <= 1, 'at most one external commit per epoch', commits)
    if not commits:
        return None
    commit = commits[0]
    uints(commit, 'epoch', 'proposal', 'raw_recipe', 'current_generation', 'before',
          'candidate_value', 'after', 'attained_value', 'parent', 'clade', 'root')
    chosen = [row for row in epoch if row['kind'] == 'continuation_request'
              and row.get('stage') == 'scan' and row.get('raw_recipe') == commit['raw_recipe']]
    require(len(chosen) == 1 and request_identity(chosen[0]) == request_identity(commit),
            'committed tuple is the selected current mixed request', commit, chosen)
    close, repair = one(epoch, 'continuation_frame_close'), one(epoch, 'continuation_repair')
    uints(repair, 'epoch', 'proposal', 'raw_recipe', 'before', 'predicted', 'exact_value', 'work')
    require(all(close.get(flag) is True for flag in
                ('bank_retired', 'outside_retired', 'function_complete', 'support_copied')),
            'complete support copied before numerical retirement', close)
    require(epoch.index(close) < epoch.index(repair) < epoch.index(commit),
            'frame close before exact chart mutation before commit', epoch)
    require(all(repair.get(flag) is True for flag in ('complete', 'optimal', 'equal', 'chart_adopted'))
            and all(commit.get(flag) is True for flag in
                    ('prep_adopted', 'source_committed', 'borrowers_retired')),
            'exact repair and owned external adoption', repair, commit)
    require(repair['proposal'] == commit['proposal'] and repair['raw_recipe'] == commit['raw_recipe']
            and repair['before'] == commit['before']
            and repair['predicted'] == repair['exact_value']
            == commit['after'] == min(commit['before'], commit['candidate_value']),
            'root must equal exact min(V,Q)', repair, commit)
    require(commit['attained_value'] == commit['candidate_value']
            and commit.get('strict') is (commit['candidate_value'] < commit['before'])
            and commit.get('exploratory') is (commit['candidate_value'] >= commit['before']),
            'retained V versus actual attained geometry', commit)
    refresh = [row for row in epoch if row['kind'] == 'trial_value'
               and row.get('stage') == 'refresh' and row.get('complete') is True
               and row.get('raw_recipe') == commit['raw_recipe']]
    require(len(refresh) == 1 and refresh[0]['exact_value'] == commit['candidate_value'],
            'fresh selected price before actual build', refresh, commit)
    scans = [row for row in epoch[:epoch.index(refresh[0])] if row['kind'] == 'trial_value'
             and row.get('stage') == 'scan' and row.get('raw_recipe') == commit['raw_recipe']
             and row.get('complete') is True]
    require(scans and scans[-1]['exact_value'] == refresh[0]['exact_value'],
            'selected exact H is freshly refreshed in the same frame', scans, refresh)
    lo, hi = epoch.index(refresh[0]), epoch.index(close)
    patches = [row for row in epoch if row['kind'] == 'patch'
               and row.get('phase') in ('prepared', 'cold')
               and row.get('recipe') == commit['proposal']]
    require(len(patches) == 2 and {row['phase'] for row in patches} == {'prepared', 'cold'},
            'actual prepared and cold Native builds', patches)
    for patch in patches:
        require(all(patch.get(flag) is True for flag in ('complete', 'changed', 'single_port',
                    'prefix_preserved', 'observations_preserved', 'canonical_keys_unique'))
                and lo < epoch.index(patch) < hi, 'fresh exact-prefix Source build', patch)
    preview = [row for row in epoch if row['kind'] == 'preview_actual_comparison'
               and row.get('proposal') == commit['proposal']]
    profile = [row for row in epoch if row['kind'] == 'profile_comparison'
               and row.get('proposal') == commit['proposal']]
    comparisons = [row for row in epoch if row['kind'] == 'patch_comparison'
                   and row.get('proposal') == commit['proposal']]
    require(len(preview) == len(profile) == 1 and len(comparisons) == 2,
            'preview/actual/cold full equality and both Source directions', epoch)
    require(preview[0].get('h_verified_by_full_function_equality') is True
            and preview[0].get('actual_h_requeried') is False
            and preview[0].get('raw_recipe') == commit['raw_recipe'],
            'H transfers through full function equality', preview)
    for row in preview + profile:
        require(row.get('complete') is True and row.get('equal') is True
                and lo < epoch.index(row) < hi, 'complete comparison before frame retirement', row)
    for row in comparisons:
        uints(row, 'direction')
        require(row.get('complete') is True and row.get('observations_preserved') is True
                and row.get('productions_preserved') is True and lo < epoch.index(row) < hi,
                'both directions preserve actual Source', row)
    require({row['direction'] for row in comparisons} == {0, 1},
            'both distinct Source comparison directions', comparisons)
    return commit


def check_epochs(rows, policy, summary):
    epochs, ports = epoch_scopes(rows)
    require(summary['epochs'] == len(epochs), 'actual epoch census', summary)
    commits, previous_begin, previous_end, previous_commit, previous_geometry = [], None, None, None, None
    for epoch in epochs:
        begin, end = epoch[0], epoch[-1]
        uints(begin, 'epoch', 'current_generation', 'current_nodes', 'current_edges',
              'current_value', 'attained_value', 'work_before', 'work_ceiling',
              'probe_share', 'promotions_remaining')
        uints(end, 'epoch', 'work', 'global_work', 'attempts', 'promotions', 'commits')
        require(begin.get('fresh_frame') is True
                and begin['work_before'] <= begin['work_ceiling'] <= policy['work_cap']
                and end['global_work'] == begin['work_before'] + end['work']
                and end['global_work'] <= policy['work_cap'],
                'fresh frame spends an epoch delta in the same WORK ledger', begin, end)
        previous_promotions = 0 if previous_end is None else previous_end['promotions']
        require(begin['promotions_remaining'] == policy['promotion_cap'] - previous_promotions,
                'numeric opportunities shrink globally', begin)
        matched_before = sum(row.get('matched') is True
                             for row in rows[:rows.index(begin)] if row['kind'] == 'port_match')
        remaining = policy['probe_cap'] - matched_before
        opportunities = begin['promotions_remaining']
        require(remaining >= 0 and opportunities > 0
                and begin['probe_share'] == (remaining + opportunities - 1) // opportunities,
                'probe shares use remaining global probes/opportunities', begin)
        if previous_end is not None:
            require(begin['work_before'] >= previous_end['global_work']
                    and all(end[key] >= previous_end[key] for key in ('attempts', 'promotions', 'commits')),
                    'every opportunity shares cumulative budgets without refill/refund', begin, end)
            if previous_commit is None:
                require(all(begin[key] == previous_begin[key] for key in
                            ('current_generation', 'current_nodes', 'current_edges',
                             'current_value', 'attained_value')),
                        'uncommitted opportunity retains the same Current state', previous_begin, begin)
        else:
            require(begin['current_value'] == summary['initial_value']
                    and begin['attained_value'] == summary['witness_value'],
                    'first Current frame separates Source V from input witness W', begin, summary)
        if previous_commit is not None:
            require(begin['current_generation'] == previous_commit['current_generation']
                    and begin['current_value'] == previous_commit['after']
                    and begin['attained_value'] == previous_commit['attained_value']
                    and begin['current_nodes'] == previous_geometry['nodes']
                    and begin['current_edges'] == previous_geometry['edges'],
                    'fresh frame binds actual committed Current/geometry/V/attained TREE',
                    begin, previous_commit, previous_geometry)
        commit = publication_order(epoch)
        require(end.get('committed') is bool(commit), 'actual epoch commit', end, commit)
        if commit:
            geometry = one(epoch, 'admission_commit')
            uints(geometry, 'proposal', 'raw_recipe', 'current_best', 'nodes', 'edges')
            require(geometry.get('arm') == 'current_mixed'
                    and geometry['proposal'] == commit['proposal']
                    and geometry['raw_recipe'] == commit['raw_recipe']
                    and geometry['current_best'] == commit['after']
                    and geometry.get('source_adopted') is True,
                    'committed geometry receipt binds this epoch and actual selected proposal', geometry, commit)
            require(commit['before'] == begin['current_value']
                    and commit['current_generation'] != begin['current_generation']
                    and end.get('chart_reset') is False
                    and end.get('old_source_retired') is bool(commits),
                    'first entry stays caller-borrowed; later owned Current retires', begin, end, commit)
            commits.append(commit)
        else:
            geometry = None
            require(end.get('old_source_retired') is False,
                    'uncommitted epoch does not claim Current retirement', end)
        if end.get('chart_reset') is True:
            require(not commit and any(row.get('chart_adopted') is True
                    for row in records(epoch, 'continuation_repair')),
                    'chart reset only for an adopted unpublished prefix', end)
        previous_begin, previous_end, previous_commit, previous_geometry = begin, end, commit, geometry
    for _, port in ports:
        begin, end = port[0], port[-1]
        uints(begin, 'work', 'attempts', 'probe', 'epoch', 'parent', 'clade')
        uints(end, 'work', 'attempts')
        require(begin['work'] == begin['attempts'] == 0
                and end['work'] <= policy['work_cap'] and end['attempts'] <= policy['attempt_cap'],
                'port interval deltas are not new allowances', begin, end)
    probe_ids = [port[0]['probe'] for _, port in ports]
    require(probe_ids == sorted(set(probe_ids))
            and all(probe <= policy['probe_cap'] for probe in probe_ids),
            'gated probe ordinals are lifetime coordinates', probe_ids)
    closes = records(rows, 'continuation_frame_close')
    for close in closes:
        uints(close, 'work', 'states', 'products', 'choices', 'attempts')
        require(close['work'] <= summary['work'], 'bank snapshot already paid once', close)
    for key in ('states', 'products', 'choices'):
        require(sum(row[key] for row in closes) == summary[key],
                'bank-only snapshots enter global counters once', key, summary)
    require(sum(port[-1]['attempts'] for _, port in ports) <= summary['attempts']
            and sum(port[-1]['work'] for _, port in ports) <= summary['work'],
            'port deltas are subsets of lifetime spending', summary)
    require(sum(row.get('matched') is True for row in records(rows, 'port_match')) == summary['probes']
            and len(ports) <= summary['probes']
            and sum(port[-1].get('promoted') is True for _, port in ports) == summary['promotions']
            and len(commits) == summary['commits']
            and sum(row.get('strict') is True for row in commits) == summary['strict']
            and sum(row.get('exploratory') is True for row in commits) == summary['exploratory']
            and summary['strict'] + summary['exploratory'] == summary['commits'],
            'actual probes/promotions/commits, not per-epoch credit', summary)
    if previous_end is not None:
        require(all(previous_end[key] == summary[key] for key in ('attempts', 'promotions', 'commits'))
                and summary['work'] >= previous_end['global_work'], 'final lifetime snapshots', summary)
    return ports, commits


def current_checks(args, directory, original, final, rows, initial, columns,
                   strict_required=False, cap=None, mixed_required=True):
    policy, summary = one(rows, 'continuation_policy'), one(rows, 'continuation_summary')
    reuse = one(rows, 'reuse_policy')
    entry_verified = retired(rows, initial, current=True,
                             bootstrap_cap=cap in ('global', 'call', 'publication'))
    for row in records(rows, 'continuation_bootstrap'):
        uints(row, 'work', 'assignment_work', 'chart_work', 'copy_work', 'initial_value')
        require(all(row[key] <= row['work'] for key in ('assignment_work', 'chart_work', 'copy_work')),
                'bootstrap components are paid within bootstrap WORK', row)
    uints(policy, 'work_cap', 'soft_ns', 'attempt_cap', 'probe_cap', 'promotion_cap',
          'commit_cap', 'exploratory_cap', 'state_cap', 'product_cap', 'choice_cap',
          'four_requests', 'join_requests', 'fragment_requests', 'publication_reserve')
    require(policy.get('mode') == 'current' and policy.get('arm') == 'current_mixed'
            and policy.get('no_refill') is True and policy.get('global_closure_claim') is False,
            'one finite Current policy', policy)
    require(type(policy.get('operator_order')) is str and bool(policy['operator_order']),
            'explicit finite operator order', policy)
    require(policy['work_cap'] == reuse['screen_work'] + reuse['pair_work']
            and policy['soft_ns'] == 20_000_000_000
            and policy['attempt_cap'] == 2336 and policy['probe_cap'] == 8
            and policy['promotion_cap'] == policy['commit_cap'] == 4
            and policy['exploratory_cap'] == 2
            and policy['state_cap'] == policy['product_cap'] == 4_000_000
            and policy['choice_cap'] == 16_000_000
            and (policy['four_requests'], policy['join_requests'], policy['fragment_requests']) == (60, 100, 96),
            'one lifetime budget and finite mixed quotas', policy)
    uints(summary, 'epochs', 'probes', 'promotions', 'commits', 'strict', 'exploratory',
          'attempts', 'states', 'products', 'choices', 'work', 'work_cap', 'all_in_ns',
          'initial_value', 'final_value', 'prepared_build_calls', 'cold_build_calls',
          'prepared_clone_outputs', 'cold_clone_outputs', 'descriptions', 'complete_trials',
          'unknown_trials', 'discovery_work')
    require(summary['work_cap'] == policy['work_cap']
            and summary.get('global_search_exhausted') is False
            and type(summary.get('stop')) is str and bool(summary['stop']),
            'finite prefix never grants global closure', summary)
    if cap != 'global':
        require(summary['initial_value'] == initial, 'independent initial value', summary)
    for observed, limit in (('work', 'work_cap'), ('attempts', 'attempt_cap'),
                            ('probes', 'probe_cap'), ('promotions', 'promotion_cap'),
                            ('commits', 'commit_cap'), ('exploratory', 'exploratory_cap'),
                            ('states', 'state_cap'), ('products', 'product_cap'),
                            ('choices', 'choice_cap')):
        require(summary[observed] <= policy[limit], 'nonrefundable lifetime cap', observed, summary)
    require(summary['discovery_work'] <= reuse['discovery_work']
            and summary['prepared_clone_outputs'] <= summary['prepared_build_calls']
            and summary['cold_clone_outputs'] <= summary['cold_build_calls'],
            'actual failed-prefix and clone/call accounting', summary)
    for phase in ('prepared', 'cold'):
        visible_outputs = sum(row.get('phase') == phase and row.get('complete') is True
                              and row.get('changed') is True for row in records(rows, 'patch'))
        require(summary[phase + '_clone_outputs'] >= visible_outputs,
                'clone counter includes every complete changed patch output', phase, summary)
    require(summary['descriptions'] >= len(records(rows, 'trial_description'))
            and summary['complete_trials'] >= sum(row.get('complete') is True
                                                  for row in records(rows, 'trial_value'))
            and summary['unknown_trials'] >= sum(row.get('complete') is False
                and row.get('unknown') is True for row in records(rows, 'trial_value')),
            'counters include observable descriptions and priced trial prefixes', summary)
    ports, commits = check_epochs(rows, policy, summary)
    compared, mixed, response_truth = complete_prices(args, directory, original, final, ports, columns)
    require(compared == sum(row.get('complete') is True for row in records(rows, 'trial_value')),
            'no complete price escapes its epoch/port oracle', compared)
    if cap:
        require(summary.get('capped') is True and summary.get('complete') is False,
                'finite refusal is explicit, not exhaustion', summary)
        if cap == 'global':
            require(policy['work_cap'] == 2 and not commits and summary['commits'] == 0,
                    'WORK1+WORK1 is one WORK2 cap without adoption', summary)
        elif cap == 'outside':
            require(reuse['outside_work_per_port'] == 1, 'actual outside cap', reuse)
        if not entry_verified:
            captured_expected = reuse.get('expected_score', MAX)
            require(q.integer(captured_expected) and captured_expected <= MAX,
                    'captured expectation is a uint64 or unavailable', reuse)
            uints(summary, 'witness_value', 'source_initial_value', 'bootstrap_span_gain', 'new_edit_gain')
            require(summary['initial_value'] == summary['final_value'] == captured_expected
                    and summary['witness_value'] == captured_expected
                    and summary['source_initial_value'] == MAX
                    and summary['bootstrap_span_gain'] == summary['new_edit_gain'] == 0
                    and all(summary[key] == 0 for key in
                            ('epochs', 'probes', 'promotions', 'commits', 'strict', 'exploratory'))
                    and summary.get('complete') is False and summary.get('capped') is True
                    and summary.get('final_chart_exact') is False
                    and summary.get('publication_verified') is False and not final.is_file(),
                    'bootstrap refusal retains caller expectation without certifying/publishing a score',
                    summary, reuse)
    else:
        require((not mixed_required or (compared > 0 and mixed))
                and summary.get('publication_verified') is True
                and summary.get('final_chart_exact') is True,
                'declared mixed-pool coverage, exact prices and owned publication', summary)
    if strict_required:
        require(summary['final_value'] == 3 * columns and summary['strict'] > 0,
                'independent joint improvement', summary)
        require(any(earlier['candidate_value'] == earlier['before']
                    and later.get('strict') is True and later['epoch'] > earlier['epoch']
                    and (later['parent'], later['clade']) != (earlier['parent'], earlier['clade'])
                    for earlier in commits for later in commits),
                'actual cross-port strict gain follows a neutral commit', commits)
    elif not cap:
        require(3 * columns <= summary['final_value'] <= 4 * columns,
                'fragment-first order/quota outcome is honestly bounded', summary)
    geometry_response_checks(rows, columns, response_truth)
    return summary, compared



def geometry_response_checks(rows, columns, response_truth):
    """Typed geometry/cache receipts; final scores use the held whole oracle."""
    policy, summary = one(rows, 'continuation_policy'), one(rows, 'continuation_summary')
    require(policy.get('geometry_mode') == 'topology' and policy.get('matching_mode') == 'direct',
            'optimized Current geometry/matching contract', policy)
    mode = policy.get('value_policy')
    require(mode in ('price', 'response') and one(rows, 'reuse_policy').get('value_policy') == mode,
            'captured value policy', policy)
    uints(policy, 'response_work_cap', 'response_owner_bytes', 'complement_cap')
    require(policy['response_work_cap'] == 200_000_000 and policy['response_owner_bytes'] == 128 * 1024 * 1024
            and policy['complement_cap'] == 1, 'existing bounded comparison role and complement quota', policy)
    uints(summary, 'geometry_builds', 'geometry_reuses', 'witness_prepare_calls', 'witness_prepare_reuses',
          'direct_matches', 'response_work', 'response_unknown', 'complement_used')
    require(summary['response_work'] <= policy['response_work_cap']
            and summary['response_work'] <= summary['selection_work_spent']
            and summary['complement_used'] <= 1 and summary['exploratory'] <= 2,
            'comparisons and slots stay in their original lifetime ledgers', summary)
    commits_by_epoch = {row['epoch']: row for row in records(rows, 'continuation_commit')}
    begins_by_epoch = {row['epoch']: row for row in records(rows, 'continuation_epoch_begin')}
    geometries = records(rows, 'continuation_geometry')
    geometry_prices, geometry_positions = {}, {}
    preparations = records(rows, 'continuation_witness_preparation')
    initial_prepare = next((r for r in preparations if r.get('phase') == 'prepare'), None)
    if initial_prepare is not None:
        first_begin = records(rows, 'continuation_epoch_begin')[0]
        require(initial_prepare['current_generation'] == first_begin['current_generation']
                and rows.index(initial_prepare) < min([rows.index(r) for r in geometries] + [len(rows)]),
                'initial preparation revision belongs to borrowed input W', initial_prepare, first_begin)
        geometry_prices[initial_prepare['geometry_revision']] = summary['witness_value']
        geometry_positions[initial_prepare['geometry_revision']] = -1
    attained_states, attained_positions = {}, {}
    for r in records(rows, 'continuation_epoch_begin'):
        key = (r['epoch'], r['current_generation'])
        attained_states[key], attained_positions[key] = r['attained_value'], rows.index(r)
    for r in records(rows, 'continuation_commit'):
        key = (r['epoch'], r['current_generation'])
        attained_states[key], attained_positions[key] = r['attained_value'], rows.index(r)
    for row in geometries:
        uints(row, 'epoch', 'geometry_revision', 'priced_total', 'emission_work', 'assignment_work', 'work', 'ns',
              'total', 'actual_ua')
        require(row['total'] == row['actual_ua'] == MAX and row['assignment_work'] == 0
                and 'planned_work' not in row and row.get('raw_geometry') is True
                and row.get('assigned') is False and row.get('whole_verified') is False
                and all(row.get(k) is True for k in ('source_member_verified', 'observations_verified',
                                                     'reference_verified', 'price_complete'))
                and row.get('authority') == 'complete_function_H_support',
                'temporary raw topology carries no assignment/UA certificate', row)
        commit = commits_by_epoch.get(row['epoch'])
        require(commit is not None and row['priced_total'] == commit['attained_value']
                and row['emission_work'] <= row['work'] <= summary['work']
                and row['geometry_revision'] not in geometry_prices,
                'geometry binds actual selected support price and a fresh revision', row, commit)
        geometry_prices[row['geometry_revision']] = row['priced_total']
        geometry_positions[row['geometry_revision']] = rows.index(row)
        if row.get('literal_available') is True:
            uints(row, 'literal_total', 'literal_ua')
    require(summary['geometry_builds'] >= len(geometries), 'observable geometry builds', summary)
    for row in records(rows, 'continuation_geometry_reuse'):
        uints(row, 'epoch', 'current_generation', 'geometry_revision', 'edges', 'work', 'ns', 'priced_total')
        commit = commits_by_epoch.get(row['epoch'])
        require(commit is not None and row['priced_total'] == commit['attained_value']
                and row['current_generation'] == commit['current_generation'],
                'support comparison belongs to its actual committed frame', row, commit)
        if row.get('kept_object') is True:
            require(all(row.get(k) is True for k in ('same_support', 'price_equal',
                        'literal_prefix_preserved', 'prep_retained'))
                    and geometry_prices.get(row['geometry_revision']) == row['priced_total'],
                    'reuse preserves exact object, full support identity and price', row)
    require(summary['geometry_reuses'] == sum(r.get('kept_object') is True
                for r in records(rows, 'continuation_geometry_reuse')), 'actual geometry reuse census', summary)
    attempted, failed, live, calls = set(), set(), None, 0
    prep_reuses = 0
    for row in records(rows, 'continuation_witness_preparation'):
        uints(row, 'epoch', 'current_generation', 'geometry_revision', 'prepare_calls', 'work', 'native_work',
              'copy_bytes', 'ns', 'leaves', 'columns', 'classes')
        phase, revision = row.get('phase'), row['geometry_revision']
        require(phase in ('prepare', 'reuse', 'retire') and row['prepare_calls'] >= calls
                and row['native_work'] <= row['work'], 'preparation event counters', row)
        calls = row['prepare_calls']
        if phase == 'prepare':
            require(row.get('attempted') is True and revision not in attempted and live is None,
                    'one preparation attempt per unchanged geometry, old borrow retired', row)
            attempted.add(revision)
            if row.get('prepared') is True:
                live = revision
            else:
                failed.add(revision)
        elif phase == 'reuse':
            require(row['native_work'] == 0, 'reuse does not refill or repeat Native preparation', row)
            if row.get('prepared') is True:
                require(row.get('reused') is True and live == revision,
                        'cache reuse binds the same live immutable geometry', row)
                prep_reuses += 1
            else:
                require(row.get('failed_no_retry') is True and revision in failed,
                        'failed unchanged preparation is not silently retried', row)
        else:
            require(row.get('retired') is True and row['work'] == row['native_work'] == row['copy_bytes'] == 0,
                    'retirement is not a fresh allowance', row)
            live = None
        if row.get('prepared') is True and phase in ('prepare', 'reuse'):
            state = (row['epoch'], row['current_generation'])
            require(state in attained_states and geometry_prices.get(revision) == attained_states[state]
                    and attained_positions[state] < rows.index(row)
                    and geometry_positions.get(revision, len(rows)) < rows.index(row),
                    'preparation revision/generation binds the actual attained geometry', row, attained_states)
            require(row['columns'] == columns and row['classes'] == 1 and row['leaves'] > 0,
                    'all original observation columns prepared', row)
    require(live is None and calls == summary['witness_prepare_calls']
            and prep_reuses == summary['witness_prepare_reuses'], 'cached borrower retires and counters agree', summary)
    matches = records(rows, 'port_match')
    for row in matches:
        uints(row, 'work', 'ns', 'extraction_work', 'extraction_ns')
        require(row.get('matching_mode') == 'direct' and row.get('extraction_attempted') is False
                and row.get('extraction_complete') is False
                and row['extraction_work'] == row['extraction_ns'] == 0,
                'direct matching retires temporary extraction', row)
    require(sum(r.get('matched') is True for r in matches) <= summary['direct_matches'] <= len(matches),
            'direct matching counts belong to actual calls', summary)
    frames = records(rows, 'continuation_response_frame')
    responses = records(rows, 'continuation_trial_response')
    prior_work = 0
    response_events = [r for r in rows if r['kind'] in
                       ('continuation_response_frame', 'continuation_trial_response')]
    response_spent = 0
    for row in response_events:
        uints(row, 'work', 'lifetime_work', 'error')
        response_spent += row['work']
        require(prior_work <= row['lifetime_work'] <= summary['response_work']
                and row['work'] <= row['lifetime_work']
                and response_spent <= row['lifetime_work'],
                'response chronology never refills cumulative comparison WORK', row)
        prior_work = row['lifetime_work']
        if row.get('complete') is True:
            require(row.get('unknown') is False, 'complete response is not unknown', row)
        else:
            require(row.get('unknown') is True, 'partial response is explicitly unknown', row)
    require(response_spent <= summary['response_work'], 'response deltas are paid once', summary)
    for row in frames:
        uints(row, 'roots', 'imported_rows', 'union_rows', 'patterns', 'copy_bytes')
        require(row['patterns'] == 1, 'full original pattern frame', row)
        if row.get('complete') is True:
            require(row['roots'] > 0 and 0 < row['union_rows'] <= row['imported_rows'],
                    'complete Current union is nonempty', row)
    response_keys = set()
    for row in responses:
        uints(row, 'epoch', 'raw_recipe', 'rows', 'new_masks', 'cheaper', 'equal', 'dominated', 'cheaper_saving')
        key = (row['epoch'], row['raw_recipe'], row.get('stage'))
        require(key not in response_keys and key in response_truth,
                'response evidence uniquely binds a complete changed trial in its exact frame', key)
        response_keys.add(key)
        truth = response_truth[key]
        uints(truth, 'current_roots', 'current_imported_rows')
        union = {}
        for profile in truth['retained_current_rows']:
            uints(profile, 'baseline')
            mask = tuple(profile['masks'])
            require(len(mask) == 1 and all(q.integer(m) and 1 <= m <= 15 for m in mask),
                    'complete Current SDK frontier mask', profile)
            union[mask] = min(union.get(mask, MAX), profile['baseline'])
        require(union and truth['current_roots'] > 0 and truth['current_imported_rows'] >= len(union),
                'independent Current union imports every actual child', truth)
        if row.get('complete') is True:
            expected = dict(rows=0, new_masks=0, cheaper=0, equal=0, dominated=0, cheaper_saving=0)
            for profile in truth['retained_trial_rows']:
                uints(profile, 'baseline')
                mask = tuple(profile['masks'])
                require(len(mask) == 1 and all(q.integer(m) and 1 <= m <= 15 for m in mask),
                        'complete trial SDK frontier mask', profile)
                baseline = profile['baseline']
                expected['rows'] += 1
                if mask not in union:
                    expected['new_masks'] += 1
                elif baseline < union[mask]:
                    expected['cheaper'] += 1
                    expected['cheaper_saving'] += union[mask] - baseline
                elif baseline == union[mask]:
                    expected['equal'] += 1
                else:
                    expected['dominated'] += 1
            require(all(row[k] == v for k, v in expected.items()),
                    'response classes equal independent full-mask/minB classification of actual retained rows', row, expected)
            frame = [r for r in frames if r['epoch'] == row['epoch']]
            require(len(frame) == 1 and frame[0].get('complete') is True
                    and frame[0]['roots'] == truth['current_roots']
                    and frame[0]['imported_rows'] == truth['current_imported_rows']
                    and frame[0]['union_rows'] == len(union),
                    'frame imports full Current child union, not only the sampled seed beam', frame, truth)
        require(row.get('stage') in ('scan', 'refresh'), 'response has exact evaluation stage', row)
        if row.get('complete') is True:
            require(sum(row[k] for k in ('new_masks', 'cheaper', 'equal', 'dominated')) == row['rows']
                    and row.get('useful') is (row['new_masks'] + row['cheaper'] > 0)
                    and (row['cheaper'] > 0 or row['cheaper_saving'] == 0),
                    'complete response classes and useful definition', row)
        else:
            require(row.get('useful') is False, 'unknown is never a known useful/empty response', row)
    if mode == 'response':
        required = {key for key, truth in response_truth.items()
                    if truth['exact_value'] >= begins_by_epoch[key[0]]['current_value']}
        require(required <= response_keys <= set(response_truth),
                'all nonstrict complete changed trials are compared; strict may bypass novelty',
                response_keys, required, set(response_truth))
    commits = records(rows, 'continuation_commit')
    require(summary['complement_used'] == sum(r.get('complement') is True for r in commits),
            'only actual committed fallback spends complement quota', summary)
    for row in records(rows, 'admission_choice') + commits:
        require(row.get('value_policy') == mode and row.get('response_class') in
                ('strict', 'useful', 'represented', 'unknown', 'price'), 'typed selection evidence', row)
        if row.get('strict') is True:
            require(row.get('complement') is False, 'strict gain never spends unresolved quota', row)
        elif mode == 'response':
            if row.get('response_class') == 'useful':
                require(row.get('response_complete') is True and row.get('response_useful') is True
                        and row.get('complement') is False
                        and row['response_new_masks'] + row['response_cheaper'] > 0,
                        'useful neutral admission needs complete numerical evidence', row)
            else:
                require(row.get('complement') is True and row.get('response_useful') is False,
                        'equivalent/unknown neutral uses bounded unresolved allowance', row)
    if mode == 'price':
        require(not frames and not responses and summary['response_work'] == 0
                and summary['complement_used'] == 0 and summary.get('response_complete') is False,
                'price control does not perform response comparisons', summary)
    else:
        # Derive each chosen raw ID from the complete same-frame candidate prices
        # and reported classifications. Independent scalar Q checks run separately.
        for epoch in epoch_scopes(rows)[0]:
            choices = records(epoch, 'admission_choice')
            if not choices:
                continue
            choice = one(epoch, 'admission_choice')
            changed = {r['raw_recipe'] for r in records(epoch, 'trial_description')
                       if r.get('stage') == 'scan' and r.get('complete') is True and r.get('decision') == 'changed'}
            evidence = {r['raw_recipe']: r for r in records(epoch, 'continuation_trial_response') if r.get('stage') == 'scan'}
            prices = [r for r in records(epoch, 'trial_value') if r.get('stage') == 'scan'
                      and r.get('complete') is True and r['raw_recipe'] in changed]
            strict = [r for r in prices if r['exact_value'] < epoch[0]['current_value']]
            useful = [r for r in prices if r['raw_recipe'] in evidence
                      and evidence[r['raw_recipe']].get('complete') is True
                      and evidence[r['raw_recipe']].get('useful') is True]
            candidates = strict or useful or prices
            require(bool(candidates), 'choice has a complete evaluated candidate', choice)
            def rank(row):
                metric = evidence.get(row['raw_recipe'], {})
                return (row['exact_value'],
                        -(metric.get('new_masks', 0) + metric.get('cheaper', 0)) if useful and not strict else 0,
                        -metric.get('cheaper_saving', 0) if useful and not strict else 0, row['raw_recipe'])
            expected = min(candidates, key=rank)
            require(choice['raw_recipe'] == expected['raw_recipe']
                    and choice['ranked_exact_value'] == expected['exact_value'],
                    'strict, then useful neutral, then unresolved Q/ordinal order', choice, expected)


def pool_identity(row):
    """The public recipe is a typed union; irrelevant coordinates may be absent."""
    producer = operator(row)
    fields = ('parent', 'clade', 'root')
    if producer == 'four':
        fields += ('nested_edge', 'second_nested_edge', 'topology')
    elif producer == 'join':
        fields += ('donor0_parent', 'donor0_clade', 'donor1_parent', 'donor1_clade')
    else:
        require(producer == 'fragment', 'supported Current mixed recipe', row)
        fields += ('topology', 'donor0_parent', 'donor0_clade',
                   'donor1_parent', 'donor1_clade', 'donor2_parent', 'donor2_clade')
    uints(row, *fields)
    return (producer, *(row[field] for field in fields))


def pooled_checks(args, directory, original, final, rows, columns, capped=False):
    """Two-port descriptors have frame-local raw IDs and no retained numeric owner."""
    policy, summary = one(rows, 'continuation_policy'), one(rows, 'continuation_summary')
    reuse = one(rows, 'reuse_policy')
    retired(rows, 4 * columns, current=True)
    require(policy.get('neutral_pooling') == summary.get('neutral_pooling') == 'ports'
            and reuse.get('neutral_pooling') == 'ports', 'captured opt-in pooling', policy, summary)
    uints(policy, 'neutral_pool_cap', 'work_cap', 'promotion_cap', 'commit_cap', 'probe_cap',
          'exploratory_cap', 'state_cap', 'product_cap', 'choice_cap', 'attempt_cap')
    require(policy['neutral_pool_cap'] == 2 and policy['promotion_cap'] == policy['commit_cap'] == 4
            and policy['probe_cap'] == 8 and policy['exploratory_cap'] == 2
            and policy['state_cap'] == policy['product_cap'] == 4_000_000
            and policy['choice_cap'] == 16_000_000 and policy['attempt_cap'] == 2336
            and policy['work_cap'] == reuse['screen_work'] + reuse['pair_work']
            and policy.get('no_refill') is True and policy.get('global_closure_claim') is False,
            'pool descriptors do not buy new resources', policy)
    require(summary.get('neutral_pool_cap') == 2, 'summary captures descriptor capacity', summary)
    uints(summary, 'work', 'attempts', 'states', 'products', 'choices', 'probes', 'promotions',
          'epochs', 'commits', 'strict', 'exploratory', 'complete_trials', 'unknown_trials',
          'pool_considered', 'pool_retained', 'pool_selected')
    for observed, limit in (('work', 'work_cap'), ('attempts', 'attempt_cap'),
                            ('states', 'state_cap'), ('products', 'product_cap'),
                            ('choices', 'choice_cap'), ('probes', 'probe_cap'),
                            ('promotions', 'promotion_cap'), ('commits', 'commit_cap'),
                            ('exploratory', 'exploratory_cap')):
        require(summary[observed] <= policy[limit], 'same cumulative pooling limit', observed, summary)
    require(summary.get('global_search_exhausted') is False
            and summary['initial_value'] == 4 * columns,
            'bounded pooling starts from the independent Source value', summary)
    epochs, scopes = epoch_scopes(rows)
    require(len(epochs) == summary['epochs'], 'pooled epoch census', summary)
    positions = {id(row): index for index, row in enumerate(rows)}
    pos = lambda row: positions[id(row)]
    frames, prices, truth, compared = [], {}, {}, 0
    selections = records(rows, 'continuation_pool_selection')
    candidates = records(rows, 'continuation_pool_candidate')
    pool_ends = records(rows, 'continuation_pool_end')
    commits = records(rows, 'continuation_commit')
    for index, (begin, scope) in enumerate(scopes):
        first, last = scope[0], scope[-1]
        uints(first, 'epoch', 'frame', 'probe', 'parent', 'clade', 'root', 'carrier', 'leaves')
        require(first.get('pool_phase') in ('collect', 'refresh', 'eager')
                and last.get('frame') == first['frame']
                and last.get('pool_phase') == first['pool_phase'], 'exact pool frame closes', first, last)
        key = (first['epoch'], first['frame'])
        require(key not in prices, 'ordered frame disambiguates repeated raw ordinals', key)
        prices[key] = scope
        upper = pos(scopes[index + 1][1][0]) if index + 1 < len(scopes) else len(rows)
        closes = [row for row in rows[pos(last) + 1:upper]
                  if row['kind'] == 'continuation_frame_close' and row['epoch'] == first['epoch']]
        if last.get('promoted') is True:
            require(len(closes) == 1 and all(closes[0].get(flag) is True
                    for flag in ('bank_retired', 'outside_retired')),
                    'every numeric frame drains before next binding', first, closes)
        else:
            require(not closes, 'an unpromoted interval owns no numeric frame', first, closes)
        refresh_request = None
        if first['pool_phase'] == 'refresh':
            selected = [row for row in selections if row['epoch'] == first['epoch']]
            require(len(selected) == 1 and pos(selected[0]) < pos(first),
                    'owned descriptor selected before reserved fresh frame', first, selected)
            selected = selected[0]
            require(all(first[k] == selected[k] for k in ('probe', 'parent', 'clade', 'carrier'))
                    and first['root'] == selected['source_root'],
                    'refresh repeats the matched port, not a new probe', first, selected)
            if not any(row['kind'] == 'continuation_request' and row.get('stage') == 'scan'
                       and row.get('raw_recipe') == selected['raw_recipe'] for row in scope):
                refresh_request = {selected['raw_recipe']: selected}
            require(not records(scope, 'directed_seed_value')
                    and all(row.get('stage') == 'refresh' for row in records(scope, 'trial_value')),
                    'selected frame refreshes only the captured full recipe', scope)
        source_prefix = final if final.is_file() else original
        count, _, local_truth = complete_prices(args, directory, original, source_prefix,
                    [(begin, scope)], columns, refresh_requests=refresh_request,
                    ordinal_offset=compared)
        compared += count
        truth[key] = local_truth
        frames.append(dict(begin=begin, first=first, last=last, scope=scope,
                           close=closes[0] if closes else None))
    require(compared == sum(row.get('complete') is True for row in records(rows, 'trial_value'))
            and summary['complete_trials'] >= compared,
            'all collected, selected and fallback prices retain the scalar oracle', summary)
    previous, previous_begin, previous_commit, previous_geometry = None, None, None, None
    for epoch in epochs:
        begin, end = epoch[0], epoch[-1]
        uints(begin, 'current_generation', 'current_nodes', 'current_edges', 'current_value',
              'attained_value', 'work_before', 'work_ceiling', 'promotions_remaining')
        uints(end, 'work', 'global_work', 'promotions', 'attempts', 'commits')
        require(begin.get('fresh_frame') is True and end['global_work'] == begin['work_before'] + end['work']
                and end['global_work'] <= summary['work'], 'one Current ledger across pool visits', begin, end)
        previous_promotions = 0 if previous is None else previous['promotions']
        require(begin['promotions_remaining'] == 4 - previous_promotions,
                'reserved promotions shrink across epochs', begin)
        if previous is None:
            require(begin['current_nodes'] == 17 and begin['current_edges'] == 16
                    and begin['current_value'] == begin['attained_value'] == 4 * columns,
                    'first collection uses the literal original grammar, not a future prefix', begin)
        if previous is not None:
            require(begin['work_before'] >= previous['global_work']
                    and all(end[k] >= previous[k] for k in ('promotions', 'attempts', 'commits')),
                    'collection and fallback never refill global counters', begin, end)
            if previous_commit is None:
                require(all(begin[k] == previous_begin[k] for k in
                            ('current_generation', 'current_nodes', 'current_edges',
                             'current_value', 'attained_value')),
                        'uncommitted collection keeps exact Current identity', begin)
            else:
                require(begin['current_generation'] == previous_commit['current_generation']
                        and begin['current_value'] == previous_commit['after']
                        and begin['attained_value'] == previous_commit['attained_value']
                        and begin['current_nodes'] == previous_geometry['nodes']
                        and begin['current_edges'] == previous_geometry['edges'],
                        'post-adoption collection recatalogues actual new Current', begin)
        local = [frame for frame in frames if frame['first']['epoch'] == begin['epoch']]
        require([frame['first']['frame'] for frame in local] == list(range(len(local))),
                'frame ordinals are local ordered visits', local)
        if begin['promotions_remaining'] < 3:
            require(all(frame['first']['pool_phase'] == 'eager' for frame in local),
                    'insufficient reserve uses eager, not an over-budget pool', local)
        committed = records(epoch, 'continuation_commit')
        require(len(committed) <= 1, 'one external adoption per pool epoch', committed)
        previous_commit = committed[0] if committed else None
        previous_geometry = one(epoch, 'admission_commit') if committed else None
        if committed:
            commit = committed[0]
            selected_frames = [frame for frame in local if any(row['kind'] == 'trial_value'
                and row.get('stage') == 'refresh' and row.get('raw_recipe') == commit['raw_recipe']
                for row in frame['scope'])]
            require(len(selected_frames) == 1, 'one actual selected numeric frame', selected_frames)
            selected_frame = selected_frames[0]
            scoped_ids = {id(row) for frame in local for row in frame['scope']}
            selected_ids = {id(row) for row in selected_frame['scope']}
            captured_frames = [frame for frame in local if frame['first']['pool_phase'] == 'collect'
                               and any(row['kind'] == 'continuation_request'
                               and row.get('stage') == 'scan' and pool_identity(row) == pool_identity(commit)
                               for row in frame['scope'])]
            captured = [row for frame in captured_frames for row in frame['scope']
                        if (row['kind'] == 'continuation_request' and row.get('stage') == 'scan'
                            and pool_identity(row) == pool_identity(commit))
                        or (row['kind'] == 'trial_value' and row.get('stage') == 'scan'
                            and row.get('raw_recipe') == commit['raw_recipe'])]
            extra_ids = {id(row) for row in captured}
            view = [row for row in epoch if (id(row) not in scoped_ids or id(row) in selected_ids
                    or id(row) in extra_ids) and (row['kind'] != 'continuation_frame_close'
                    or row is selected_frame['close'])]
            if captured:
                captured_requests = {id(row) for row in captured if row['kind'] == 'continuation_request'}
                view = [row for row in view if row['kind'] != 'continuation_request'
                        or row.get('stage') != 'scan' or id(row) in captured_requests]
            require(publication_order(view, pool_identity) is commit,
                    'held full actual/cold/function/root pipeline also applies to pooling')
        previous, previous_begin = end, begin
    require(sum(row.get('matched') is True for row in records(rows, 'port_match')) == summary['probes']
            and sum(frame['last'].get('promoted') is True for frame in frames) == summary['promotions'],
            'refresh spends a promotion without inventing a matched probe', summary)
    for key in ('states', 'products', 'choices'):
        require(sum(frame['close'][key] for frame in frames if frame['close'] is not None) == summary[key],
                'every drained bank snapshot enters cumulative resources once', key, summary)
    require(sum(frame['last']['work'] for frame in frames) <= summary['work']
            and sum(frame['last']['attempts'] for frame in frames) <= summary['attempts'],
            'all port visits and refresh costs remain paid', summary)
    require(sum(row.get('strict') is True for row in commits) == summary['strict']
            and sum(row.get('exploratory') is True for row in commits) == summary['exploratory']
            and len(commits) == summary['commits'] == summary['strict'] + summary['exploratory'],
            'descriptor selection is not commit credit', summary)
    for candidate in candidates:
        uints(candidate, 'epoch', 'current_generation', 'ordinal', 'probe', 'parent', 'clade',
              'source_root', 'carrier', 'raw_recipe', 'exact_value')
        pool_identity(candidate)
        require(candidate.get('arm') == 'current_mixed' and candidate.get('retained') is True
                and candidate.get('complete') is True and candidate.get('exact') is True
                and candidate.get('unknown') is False and candidate['exact_value'] < MAX,
                'owned complete scalar descriptor', candidate)
        matching = [frame for frame in frames if frame['first']['pool_phase'] == 'collect'
                    and frame['first']['epoch'] == candidate['epoch']
                    and all(frame['first'][k] == candidate[k] for k in ('probe', 'parent', 'clade', 'carrier'))
                    and frame['first']['root'] == candidate['source_root']]
        require(len(matching) == 1, 'candidate belongs to one actual completed port', candidate)
        frame = matching[0]
        require(candidate['current_generation'] == frame['begin']['current_generation']
                and candidate.get('strict') is (candidate['exact_value'] < frame['begin']['current_value']),
                'descriptor identity and strictness belong to captured Current', candidate)
        request = [row for row in records(frame['scope'], 'continuation_request')
                   if row.get('stage') == 'scan' and row['raw_recipe'] == candidate['raw_recipe']]
        value = [row for row in records(frame['scope'], 'trial_value')
                 if row.get('stage') == 'scan' and row['raw_recipe'] == candidate['raw_recipe']]
        require(len(request) == len(value) == 1 and pool_identity(request[0]) == pool_identity(candidate)
                and value[0].get('complete') is True and value[0]['exact_value'] == candidate['exact_value'],
                'all donor/form fields bind an independently priced scan', candidate, request, value)
        if policy.get('value_policy') == 'response' and candidate.get('strict') is not True:
            metric = [row for row in records(frame['scope'], 'continuation_trial_response')
                      if row.get('stage') == 'scan' and row['raw_recipe'] == candidate['raw_recipe']]
            require(len(metric) == 1 and candidate.get('response_complete') is metric[0].get('complete')
                    and candidate.get('response_useful') is metric[0].get('useful'),
                    'descriptor response flags bind its own exact frame', candidate, metric)
            if metric[0].get('complete') is True:
                require(all(candidate['response_' + key] == metric[0][key] for key in
                            ('rows', 'new_masks', 'cheaper', 'equal', 'dominated', 'cheaper_saving')),
                        'owned response diagnostics are copied from the checked full-mask metric', candidate)
    for selected in selections:
        uints(selected, 'epoch', 'current_generation', 'selected_ordinal', 'considered', 'retained')
        uints(selected, 'probe', 'parent', 'clade', 'root', 'source_root', 'carrier',
              'raw_recipe', 'exact_value')
        pool_identity(selected)
        local = [row for row in candidates if row['epoch'] == selected['epoch']]
        require(local and len(local) <= 2 and selected['retained'] <= 2
                and len({row['ordinal'] for row in local}) == len(local)
                and selected.get('collection_complete') is True
                and selected.get('history_complete') is True
                and selected.get('refresh_required') is True and selected.get('fresh') is False,
                'complete bounded collection chooses only a descriptor', selected, local)
        strict = [row for row in local if row.get('strict') is True]
        useful = [row for row in local if row.get('response_complete') is True
                  and row.get('response_useful') is True]
        response = policy.get('value_policy') == 'response'
        eligible = strict or (useful if response and useful else local)
        expected = min(eligible, key=lambda row: (row['exact_value'],
                       -(row['response_new_masks'] + row['response_cheaper'])
                       if response and not strict and useful else 0,
                       -row['response_cheaper_saving']
                       if response and not strict and useful else 0, row['ordinal']))
        require(selected['selected_ordinal'] == expected['ordinal']
                and pool_identity(selected) == pool_identity(expected)
                and all(selected[k] == expected[k] for k in
                        ('current_generation', 'probe', 'source_root', 'carrier', 'raw_recipe', 'exact_value')),
                'strict then exact-Q/stable-order cross-port choice', selected, expected)
        require(all(selected.get(key) == expected.get(key) for key in
                    ('response_class', 'response_complete', 'response_useful', 'response_rows',
                     'response_new_masks', 'response_cheaper', 'response_equal',
                     'response_dominated', 'response_cheaper_saving')),
                'selection preserves the captured response ranking evidence', selected, expected)
        collection = [frame for frame in frames if frame['first']['epoch'] == selected['epoch']
                      and frame['first']['pool_phase'] == 'collect']
        first_values = [row for row in records(collection[0]['scope'], 'trial_value')
                        if row.get('stage') == 'scan' and row.get('complete') is True]
        if any(row['exact_value'] < collection[0]['begin']['current_value'] for row in first_values):
            require(len(collection) == 1 and selected.get('strict') is True,
                    'known strict gain refreshes immediately before another neutral port', selected)
        refresh = [row for row in records(rows, 'continuation_pool_refresh')
                   if row['epoch'] == selected['epoch']]
        require(len(refresh) == 1 and pool_identity(refresh[0]) == pool_identity(selected)
                and all(refresh[0][k] == selected[k] for k in
                        ('current_generation', 'probe', 'source_root', 'carrier', 'raw_recipe')),
                'reserved refresh binds every captured coordinate, never just raw ID', selected, refresh)
        fresh = refresh[0]
        uints(fresh, 'exact_value')
        pool_identity(fresh)
        if fresh.get('unknown') is True:
            require(fresh.get('complete') is False and fresh['exact_value'] == MAX,
                    'unknown fresh H is unavailable, never zero', fresh)
        if fresh.get('complete') is True and fresh.get('changed') is True:
            require(fresh['exact_value'] == selected['exact_value'] and fresh['exact_value'] < MAX,
                    'same-Current fresh descriptor price agrees with independent collection', fresh)
        else:
            require(not any(row['epoch'] == selected['epoch'] for row in commits),
                    'stale, noop or unknown refresh grants no admission', fresh)
    for end in pool_ends:
        uints(end, 'epoch', 'considered', 'retained', 'selected', 'work', 'promotions')
        require(end['retained'] <= min(2, end['considered']) and end['selected'] <= 1
                and end.get('descriptors_retired') is True
                and end['work'] <= summary['work'] and end['promotions'] <= summary['promotions'],
                'bounded descriptor owners and failed-prefix costs retire', end)
        require(all(pos(end) < pos(epoch[0]) for epoch in epochs if epoch[0]['epoch'] > end['epoch']),
                'old descriptor bank retires before the next Current scan', end)
        if end.get('collection_complete') is not True:
            require(not any(row['epoch'] == end['epoch'] and row.get('exploratory') is True
                            for row in commits), 'incomplete collection cannot admit a neutral', end)
    require(sum(row['work'] for row in pool_ends) <= summary['work']
            and sum(row['promotions'] for row in pool_ends) <= summary['promotions'],
            'pool event deltas are subsets, never another allowance', summary)
    for key in ('considered', 'retained', 'selected'):
        require(summary['pool_' + key] == sum(row[key] for row in pool_ends),
                'pool counters include failed prefixes without per-epoch refill', key, summary)
    require(summary['pool_selected'] == len(selections), 'selection count is intent, not adoption', summary)
    if capped:
        require(summary.get('capped') is True and summary.get('complete') is False
                and not commits and not selections,
                'unknown/capped collection is not a zero-price winner', summary)
    else:
        first = one([row for row in selections if row['epoch'] == 0], 'continuation_pool_selection')
        retained = [row for row in candidates if row['epoch'] == 0]
        require(len({(row['parent'], row['clade']) for row in retained}) == 2
                and all(row['exact_value'] == 4 * columns for row in retained)
                and first['considered'] >= 2,
                'two actual competing ports are priced before first neutral commit', retained, first)
        require(summary['final_value'] == 3 * columns and summary['strict'] > 0
                and any(earlier['epoch'] < later['epoch'] and earlier.get('exploratory') is True
                        and later.get('strict') is True
                        and (earlier['parent'], earlier['clade']) != (later['parent'], later['clade'])
                        for earlier in commits for later in commits),
                'new Current scan exposes the later cross-port strict improvement', commits)
        require(summary.get('publication_verified') is True and summary.get('final_chart_exact') is True,
                'pooled winner still publishes a checked whole', summary)
        first_commit = commits[0]
        old_functions = [item for frame in frames if frame['first']['epoch'] == 0
                         and (frame['first']['parent'], frame['first']['clade']) !=
                             (first_commit['parent'], first_commit['clade'])
                         for item in truth[(0, frame['first']['frame'])].values()]
        new_functions = [item for frame in frames if frame['first']['epoch'] > 0
                         for item in truth[(frame['first']['epoch'], frame['first']['frame'])].values()]
        require(any(old['exact_value'] == 4 * columns and fresh['exact_value'] == 3 * columns
                    and old['parent'] == fresh['parent'] and old['clade'] == fresh['clade']
                    and old['rows'] == fresh['rows']
                    for old in old_functions for fresh in new_functions),
                'same proper response changes4→3 under freshly changed outside demand')
    pooled_response_checks(rows, frames, truth, policy, summary)
    if policy.get('value_policy') == 'price':
        geometry_response_checks(rows, columns, {})
    return summary, compared


def pooled_response_checks(rows, frames, truth, policy, summary):
    """Use the same SDK-retained/raw-membership oracle with frame-local keys."""
    mode = policy.get('value_policy')
    require(mode in ('price', 'response'), 'captured pool value policy', policy)
    events = [row for row in rows if row['kind'] in
              ('continuation_response_frame', 'continuation_trial_response')]
    if mode == 'price':
        require(not events and summary['response_work'] == 0, 'price pooling has no response debit')
        return
    spent, previous = 0, 0
    for row in events:
        uints(row, 'work', 'lifetime_work', 'error')
        spent += row['work']
        require(previous <= row['lifetime_work'] <= summary['response_work'] <= 200_000_000
                and spent <= row['lifetime_work'] and row['error'] == 0,
                'response comparisons share one lifetime allowance', row)
        previous = row['lifetime_work']
    require(spent <= summary['response_work'] <= summary['selection_work_spent'],
            'pool response cost is already in the global selection ledger', summary)
    for frame in frames:
        scope, first, begin = frame['scope'], frame['first'], frame['begin']
        local_truth = truth[(first['epoch'], first['frame'])]
        seen = set()
        for row in records(scope, 'continuation_trial_response'):
            key = (row['epoch'], row['raw_recipe'], row['stage'])
            require(key not in seen and key in local_truth, 'comparison has exact epoch/frame/stage/raw', row)
            seen.add(key)
            oracle = local_truth[key]
            union = {}
            for profile in oracle['retained_current_rows']:
                mask = tuple(profile['masks'])
                union[mask] = min(union.get(mask, MAX), profile['baseline'])
            require(union, 'complete Current union contains every actual child', oracle)
            if row.get('complete') is True:
                expected = dict(rows=0, new_masks=0, cheaper=0, equal=0, dominated=0, cheaper_saving=0)
                for profile in oracle['retained_trial_rows']:
                    mask, value = tuple(profile['masks']), profile['baseline']
                    expected['rows'] += 1
                    if mask not in union:
                        expected['new_masks'] += 1
                    elif value < union[mask]:
                        expected['cheaper'] += 1
                        expected['cheaper_saving'] += union[mask] - value
                    elif value == union[mask]:
                        expected['equal'] += 1
                    else:
                        expected['dominated'] += 1
                require(all(row[k] == v for k, v in expected.items()) and row.get('unknown') is False
                        and row.get('useful') is bool(expected['new_masks'] + expected['cheaper']),
                        'pooled classification uses all retained weighted full masks', row, expected)
                imported = one(scope, 'continuation_response_frame')
                require(imported.get('complete') is True and imported['roots'] == oracle['current_roots']
                        and imported['imported_rows'] == oracle['current_imported_rows']
                        and imported['union_rows'] == len(union), 'no sampled-seed union substitution', imported)
            else:
                require(row.get('unknown') is True and row.get('useful') is False,
                        'unknown pool comparison is not an empty or useful response', row)
        required = {key for key, item in local_truth.items()
                    if item['exact_value'] >= begin['current_value']}
        require(required <= seen <= set(local_truth),
                'all nonstrict complete functions compared; strict bypass remains valid', first, required, seen)
    commits = records(rows, 'continuation_commit')
    require(summary['complement_used'] == sum(row.get('complement') is True for row in commits)
            and summary['complement_used'] <= 1 and summary['exploratory'] <= 2,
            'pooling does not replenish complement or exploratory slots', summary)


def pool_controls(args, work, fixtures, common):
    totals, compared = {}, 0
    for name, columns, value_policy, capped in (
            ('ports-join', 1, 'price', False),
            ('ports-weighted-join', 3, 'price', False),
            ('ports-response-join', 1, 'response', False),
            ('ports-outside-cap', 1, 'price', True)):
        directory = work / name
        directory.mkdir()
        source, witness = fixtures[columns]
        report, prefix = directory / 'report.jsonl', directory / 'result'
        command = [str(args.caller.resolve()), str(source), str(witness), str(report),
                   '--output-prefix', str(prefix), '--expected-score', str(4 * columns),
                   *common, '--donor-operator', 'join', '--continuation', 'current',
                   '--neutral-pooling', 'ports', '--value-policy', value_policy]
        if capped:
            command += ['--outside-work', '1']
        run(command, 'caller', directory, args.timeout_seconds)
        rows = read_report(report)
        family, tree = (Path(str(prefix) + '.current_mixed.' + suffix + '.pb')
                        for suffix in ('family', 'context'))
        summary, count = pooled_checks(args, directory, source, family, rows, columns, capped)
        compared += count
        limit_checks(rows, True, columns=columns)
        entry_values(rows, 4 * columns, 4 * columns, True)
        require(family.is_file() == tree.is_file()
                and summary.get('publication_verified') is family.is_file(),
                'pooling preserves atomic owned publication', summary)
        if family.is_file():
            owned(args, directory, source, family, tree, summary['final_value'], columns)
        totals[name] = summary['final_value']
    return totals, compared


def off_checks(rows, source_value=4):
    retired(rows, 4)
    require(not records(rows, 'continuation_epoch_begin')
            and not records(rows, 'continuation_commit'), 'off retains its separate controller')
    arms = [row for row in records(rows, 'arm_summary') if row.get('arm') == 'directed_donors']
    require(len(arms) == 1, 'one off directed donor arm', arms)
    arm = arms[0]
    require(arm.get('retained_value') == source_value and all(arm.get(flag) is True for flag in
            ('retained_root_exact', 'staged_chart_matches_retained', 'publication_verified')),
            'fixed exterior retains the independently specified Source optimum', arm)
    for row in records(rows, 'preview_actual_comparison'):
        require(row.get('complete') is True and row.get('equal') is True
                and row.get('h_verified_by_full_function_equality') is True
                and row.get('actual_h_requeried') is False, 'off complete H transfer', row)
    for row in records(rows, 'profile_comparison'):
        require(row.get('complete') is True and row.get('equal') is True, 'off full profile equality', row)
    for row in records(rows, 'patch_comparison'):
        require(all(row.get(flag) is True for flag in
                    ('complete', 'observations_preserved', 'productions_preserved')),
                'off both Source directions', row)


def invalid_current_paired(command, directory, timeout, reason='invalid Current+paired is CLI refusal'):
    stdout, stderr = directory / 'invalid.stdout', directory / 'invalid.stderr'
    with stdout.open('w') as out, stderr.open('w') as err:
        result = subprocess.run(command, stdout=out, stderr=err, text=True,
                                timeout=timeout, check=False)
    require(result.returncode == 2, reason,
            result.returncode, stdout.read_text(), stderr.read_text())
    require(not any(marker in stderr.read_text().casefold() for marker in
                    ('addresssanitizer', 'leaksanitizer', 'undefinedbehaviorsanitizer',
                     'threadsanitizer', 'runtime error:')),
            'invalid invocation remains a normal refusal', stderr.read_text())


def invalid_limits(args, work, common, source, witness):
    cases = [(flag + '-' + label, [flag, value])
             for flag in ('--call-work', '--publication-reserve-work', '--selection-work',
                          '--selection-seconds', '--refresh-work')
             for label, value in (('zero', '0'), ('unavailable', str(MAX)), ('text', '7x'))]
    cases += [('seconds-overflow', ['--selection-seconds', str(MAX // 1_000_000_000 + 1)]),
              ('reserve-sum-overflow', ['--publication-reserve-work', str(MAX - 1)]),
              ('unknown-value-policy', ['--value-policy', 'invalid']),
              ('response-without-current', ['--continuation', 'off', '--value-policy', 'response']),
              ('unknown-neutral-pooling', ['--neutral-pooling', 'invalid']),
              ('pooling-without-current', ['--continuation', 'off', '--neutral-pooling', 'ports'])]
    for name, options in cases:
        directory = work / ('invalid-limit-' + name.lstrip('-'))
        directory.mkdir()
        report, prefix = directory / 'report.jsonl', directory / 'result'
        command = [str(args.caller.resolve()), str(source), str(witness), str(report),
                   '--output-prefix', str(prefix), '--expected-score', '4']
        invalid_current_paired(command + common + ['--continuation', 'current'] + options,
                               directory, args.timeout_seconds, 'invalid limit is CLI refusal before work')
        require(not report.exists() and not list(directory.glob('result.*.pb')),
                'invalid limit rejects before REPORT/work/output opening', name)


def lower_source_entries(args, work, common):
    fixture = work / 'fixture-lower-source'
    run([str(args.exporter.resolve()), 'entry', str(fixture)],
        'export-lower-source', work, args.timeout_seconds)
    exported = one(read_report(work / 'export-lower-source.stdout'), 'entry_fixture_export')
    uints(exported, 'source_nodes', 'source_edges', 'source_parses', 'source_optimum',
          'interface_lower_bound', 'witness_score', 'witness_ua', 'bootstrap_span_gain')
    require(exported.get('complete') is True and exported.get('source_nodes') == 22
            and exported.get('source_edges') == 28 and exported.get('source_parses') == 4
            and exported.get('source_optimum') == exported.get('interface_lower_bound') == 3
            and exported.get('witness_score') == 4 and exported.get('witness_ua') == 1
            and exported.get('witness_source_member') is True
            and exported.get('bootstrap_span_gain') == 1,
            'independent four-display Source3 and old witness4', exported)
    source, witness, original = (fixture / name for name in ('SOURCE.pb', 'WITNESS.pb', 'ORIGINAL.pb'))
    require(all(path.is_file() for path in (source, witness, original)), 'separate owned entry artifacts')
    comparisons, totals = 0, {}
    for mode in ('current', 'off'):
        directory = work / ('lower-source-' + mode)
        directory.mkdir()
        report, prefix = directory / 'report.jsonl', directory / 'result'
        command = [str(args.caller.resolve()), str(source), str(witness), str(report),
                   '--output-prefix', str(prefix), '--expected-score', '4']
        command += common + ['--donor-operator', 'join', '--continuation', mode]
        run(command, 'caller', directory, args.timeout_seconds)
        rows = read_report(report)
        arm = 'current_mixed' if mode == 'current' else 'directed_donors'
        family, tree = (Path(str(prefix) + '.' + arm + suffix)
                        for suffix in ('.family.pb', '.context.pb'))
        entry_values(rows, 4, 3, mode == 'current')
        limit_checks(rows, mode == 'current', optional_fixed=mode == 'off')
        if mode == 'current':
            summary, count = current_checks(args, directory, original, family, rows, 3, 1,
                                            mixed_required=False)
            comparisons += count
            require(summary['final_value'] == 3 and summary['strict'] == 0
                    and summary['new_edit_gain'] == 0 and summary['bootstrap_span_gain'] == 1,
                    'preexisting Source gain earns no new strict edit credit', summary)
            require(summary.get('publication_verified') is family.is_file(),
                    'lower entry publication flag names actual owned output', summary)
        else:
            retired(rows, 4)
            require(not records(rows, 'continuation_epoch_begin')
                    and not records(rows, 'continuation_commit'), 'lower fixed entry stays off')
            require(all(row['new_edit_gain'] == 0 and row['strict_adoptions'] == 0
                        for row in records(rows, 'arm_summary')),
                    'fixed lower entry has no new strict credit', rows)
            if family.is_file():
                off_checks(rows, source_value=3)
            else:
                require(not records(rows, 'admission_commit'),
                        'fixed no-qualifier control retains its existing output policy')
        require(family.is_file() == tree.is_file(), 'lower entry owned pair publishes together', mode)
        if family.is_file():
            owned(args, directory, source, family, tree, 3, 1, verb='check-entry')
        totals['lower-source-' + mode] = 3
    return comparisons, totals


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--caller', required=True, type=Path)
    parser.add_argument('--exporter', required=True, type=Path)
    parser.add_argument('--timeout-seconds', type=int, default=120)
    args = parser.parse_args()
    require(1 <= args.timeout_seconds <= 300, 'finite subprocess timeout')
    literal_joint_control()
    work = Path(tempfile.mkdtemp(prefix='grammar-current-caller-smoke-'))
    success = False
    try:
        fixtures = {}
        for columns in (1, 3):
            fixture = work / ('fixture-' + str(columns))
            command = [str(args.exporter.resolve()), str(fixture)]
            if columns == 3:
                command.append('3')
            run(command, 'export-' + str(columns), work, args.timeout_seconds)
            sdk = one(read_report(work / ('export-' + str(columns) + '.stdout')), 'sdk_geometry_control')
            uints(sdk, 'columns', 'raw_literal_total', 'raw_literal_ua', 'optimum')
            require(sdk['columns'] == columns and sdk['raw_literal_total'] == 9 * columns
                    and sdk['raw_literal_ua'] == 0 and sdk['optimum'] == 4 * columns
                    and sdk.get('score_authority') is False
                    and all(sdk.get(key) is True for key in ('source_member', 'direct_extracted_equal',
                        'internal_state_ignored', 'leaf_mismatch_refused', 'compat_sample_aliases',
                        'identity_guard', 'reset_drained', 'failed_init_drained')),
                    'raw literal states differ from optimum but exact matching/ownership holds', sdk)
            source, witness = fixture / 'SOURCE.pb', fixture / 'WITNESS.pb'
            require(source.is_file() and witness.is_file(), 'literal exported fixture', fixture)
            fixtures[columns] = source, witness
        common = ['--generation', 'directed', '--producer', 'four', '--admission', 'demand',
                  '--port-selection', 'productive', '--preparation', 'shared',
                  '--min-leaves', '4', '--max-leaves', '4', '--bank', '4',
                  '--screen-ports', '4', '--port-probes', '8', '--geometry-limit', '256',
                  '--root-union', 'refuse', '--donor-catalogue', 'diverse',
                  '--scan-seconds', '10']
        cases = (
            ('current-join', 1, 'join', None, True, {}),
            ('current-weighted-join', 3, 'join', None, True, {}),
            ('current-fragment', 1, 'fragment', None, False, {}),
            ('off-fragment', 1, 'fragment', 'off', False, {}),
            ('current-outside-cap', 1, 'join', 'outside', False, {}),
            ('current-global-cap', 1, 'join', 'global', False, {}),
            ('current-explicit-limits', 1, 'join', None, True,
             {'call-work': MAX - 1, 'publication-reserve-work': 200_000_000,
              'selection-work': 1_200_000_000, 'selection-seconds': 10, 'refresh-work': 400_000_000}),
            ('off-explicit-limits', 1, 'fragment', 'off', False,
             {'call-work': 300_000_000, 'publication-reserve-work': 150_000_000,
              'selection-work': 900_000_000, 'selection-seconds': 9, 'refresh-work': 300_000_000}),
            ('current-call-cap', 1, 'join', 'call', False, {'call-work': 1}),
            ('current-selection-cap', 1, 'join', 'selection', False, {'selection-work': 1}),
            ('current-refresh-cap', 1, 'join', 'refresh', False, {'refresh-work': 1}),
            ('current-publication-reserve-cap', 1, 'join', 'publication', False,
             {'publication-reserve-work': 9_600_000_000}),
        )
        cases = tuple((*case, 'price') for case in cases) + (
            ('response-fragment', 1, 'fragment', None, False, {}, 'response'),
            ('response-weighted-fragment', 3, 'fragment', None, False, {}, 'response'),
        )
        totals, comparisons = {}, 0
        for name, columns, order, cap, strict, limits, value_policy in cases:
            directory = work / name
            directory.mkdir()
            source, witness = fixtures[columns]
            report, prefix = directory / 'report.jsonl', directory / 'result'
            command = [str(args.caller.resolve()), str(source), str(witness), str(report),
                       '--output-prefix', str(prefix), '--expected-score', str(4 * columns)]
            command += common + ['--donor-operator', order,
                                  '--continuation', 'off' if cap == 'off' else 'current']
            for option, value in limits.items():
                command += ['--' + option, str(value)]
            command += ['--value-policy', value_policy]
            if cap == 'outside':
                command += ['--outside-work', '1']
            if cap == 'global':
                command += ['--screen-work', '1', '--pair-work', '1']
            run(command, 'caller', directory, args.timeout_seconds)
            rows = read_report(report)
            arm = 'directed_donors' if cap == 'off' else 'current_mixed'
            family = Path(str(prefix) + '.' + arm + '.family.pb')
            tree = Path(str(prefix) + '.' + arm + '.context.pb')
            if cap == 'off':
                off_checks(rows)
                total = 4
            else:
                summary, count = current_checks(args, directory, source, family, rows,
                                               4 * columns, columns, strict, cap)
                comparisons += count
                total = summary['final_value']
            limit_checks(rows, cap != 'off', limits, columns=columns)
            if cap == 'off' or any(row.get('complete') is True
                                   for row in records(rows, 'continuation_bootstrap')):
                entry_values(rows, 4 * columns, 4 * columns, cap != 'off')
            require(family.is_file() == tree.is_file(), 'owned pair publishes together', name)
            if cap != 'off':
                require(summary.get('publication_verified') is family.is_file(),
                        'publication flag describes actual owned pair', name, summary)
            if family.is_file():
                require(total < MAX, 'published total is actually available', name, total)
                owned(args, directory, source, family, tree, total, columns)
            elif cap not in ('outside', 'global', 'call', 'selection', 'refresh', 'publication'):
                require(False, 'successful control has owned outputs', name)
            totals[name] = total
        count, entry_totals = lower_source_entries(args, work, common)
        comparisons += count
        totals.update(entry_totals)
        pool_totals, count = pool_controls(args, work, fixtures, common)
        comparisons += count
        require(pool_totals['ports-join'] == totals['current-join'] == 3
                and pool_totals['ports-weighted-join'] == totals['current-weighted-join'] == 9,
                'same independent eager/delayed endpoint without requiring a policy win', totals, pool_totals)
        totals.update(pool_totals)
        source, witness = fixtures[1]
        invalid_limits(args, work, common, source, witness)
        invalid_current_paired(
            [str(args.caller.resolve()), str(source), str(witness), str(work / 'invalid.jsonl')]
            + common[:common.index('--admission') + 1] + ['paired']
            + common[common.index('--admission') + 2:] + ['--continuation', 'current'],
            work, args.timeout_seconds)
        print('Current continuation: twenty valid controls, twenty-one invalid selector/limit controls, paired CLI refusal,',
              comparisons, 'independent complete-price comparisons;', totals)
        success = True
    finally:
        if success:
            shutil.rmtree(work)
        else:
            print('preserved failed caller artifacts:', work)


if __name__ == '__main__':
    main()
