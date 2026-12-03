"""Exhaust a registered enrichment round on the exact retained Source."""

from time import monotonic


MENU = (('pure', 0), ('regional', 0), ('paid', 0), ('paid', 1), ('paid', 2), ('paid', 3))
LARGE_MENU = (('pure', 0), ('paid', 0), ('regional', 0), ('paid', 1), ('paid', 2), ('paid', 3))
WORK = 40_000_000
LARGE_PAIR_WORK = 120_000_000
LARGE_REGIONAL_SECONDS = 320


def completed(kind, result):
    if kind == 'pure':
        return result.get('status') == 'complete'
    if kind == 'regional':
        return result.get('registered_plan_complete') is True
    return result.get('stop') == 'completed_declared_menu' and result.get('status') == 'flat'


def run_enrichment(optimizer):
    """A plateau needs one complete, flat round on an unchanged Source.

    The regional schedule includes its finite per-target restart, sweep and
    scan allowances. An interrupted regional batch or an incomplete paid
    menu does not complete the round. The certificate covers this menu.
    """
    end = optimizer.search_end
    rounds = []
    regional_neutral_totals = set()
    menu = LARGE_MENU if optimizer.deep else MENU
    policies = []
    for kind, depth in menu:
        work = WORK
        seconds = 220 if kind == 'regional' else (110 if optimizer.deep else 40)
        if optimizer.deep and kind == 'regional':
            seconds = LARGE_REGIONAL_SECONDS
        if optimizer.deep and kind == 'paid' and depth == 3:
            work = LARGE_PAIR_WORK
            seconds = 205
        policies.append({'kind': kind, 'depth': depth, 'work': work, 'seconds': seconds})
    scope = {'min_leaves': 8, 'max_leaves': 150, 'target_count': 20,
             'basis': 'witness' if optimizer.deep else 'source',
             'geometry_plan': optimizer.deep,
             'scan_seconds': 6,
             'small_starts': 8, 'large_starts': 5, 'full_sweeps': 20,
             'inc_phases': 12, 'sample_destinations': 40}
    optimizer.emit('plateau-enrichment-plan', menu=menu, regional_scope=scope,
                   producer_policies=policies, regional_neutral_sweeps_per_total=1)
    while True:
        begin = optimizer.generation
        start = optimizer.exact_tree(end)
        if start is None:
            return 'enrichment_chart_incomplete', rounds
        jobs = []
        for policy in policies:
            kind, depth = policy['kind'], policy['depth']
            current = optimizer.exact_tree(end)
            remaining = end - monotonic() - max(4, optimizer.last_chart_s)
            if current is None or remaining < 4:
                return 'enrichment_time_limit', rounds
            job_scope = {}
            if kind == 'regional':
                job_scope = scope | {'neutrals': int(current.total not in regional_neutral_totals)}
                regional_neutral_totals.add(current.total)
            optimizer.producer(kind, current, depth, job_scope,
                               policy['work'], monotonic() + min(remaining, policy['seconds']))
            receipt = optimizer.enrichment[-1]['result']
            jobs.append({'kind': kind, 'depth': depth, 'complete': completed(kind, receipt),
                         'stop': receipt.get('stop'), 'status': receipt['status']})
            if optimizer.chart_state != 'exact':
                return 'enrichment_repair_incomplete', rounds
            if optimizer.owner_status['exact_total'] < start.total:
                break

        while optimizer.retry_offer():
            if not optimizer.settle(end):
                return 'enrichment_repair_incomplete', rounds
        row = {'round': len(rounds) + 1, 'jobs': jobs,
               'start_generation': begin, 'end_generation': optimizer.generation,
               'start_TOTAL': start.total, 'end_TOTAL': optimizer.owner_status['exact_total']}
        rounds.append(row)
        optimizer.emit('plateau-enrichment-round', **row)
        if optimizer.generation != begin:
            continue
        if optimizer.offer_queue or (optimizer.best_checked and
                                     optimizer.best_checked.total < row['end_TOTAL']):
            return 'enrichment_offers_pending', rounds
        if len(jobs) == len(menu) and all(job['complete'] for job in jobs):
            return 'declared_enrichment_plateau', rounds
        return 'enrichment_scope_incomplete', rounds
