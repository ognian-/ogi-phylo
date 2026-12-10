#!/usr/bin/env python3
"""Widen a checked exact split scaffold using bounded score-only chart cases."""

import argparse
from dataclasses import dataclass
from hashlib import sha256
import json
import os
from pathlib import Path
import signal
import tempfile
import time

from refinement_chart import hierarchy, load_refinement_input, run_refinement


CAPS = {
    'join_cap': (300_000, 4_000_000),
    'row_cap': (24_000, 250_000),
    'probe_cap': (4_000_000, 50_000_000),
    'production_cap': (300_000, 5_000_000),
    'width_cap': (10, 15),
}
CAP_KIND = {key: key for key in CAPS} | {'pruning_cap': 'probe_cap', 'pruning_work_cap': 'probe_cap'}
OPEN = frozenset(CAP_KIND) | {'wall_cap', 'memory_cap'}


def require(condition, message):
    if not condition:
        raise ValueError(message)


def pin(path):
    path = Path(path).resolve(strict=True)
    with path.open('rb') as stream:
        from hashlib import file_digest
        return {'path': str(path), 'bytes': path.stat().st_size, 'sha256': file_digest(stream, sha256).hexdigest()}


def manifest_for(basis, options):
    evidence = options.evidence_dir.resolve()
    census = json.loads((evidence / 'census.json').read_text())
    engine = Path(__file__).resolve().parent
    replay = options.replay_dir or engine.parents[1] / 'tests/topology_certify'
    paths = [engine / name for name in ('cumulative_release.py', 'refinement_chart.py', 'outside.py',
                                        'pruning.py', 'coherent_gate.py', 'coherent_outside.py', 'frontier_cache.py')]
    paths.extend(replay / name for name in ('replay.py', 'replay_multiblock.py', 'repl.py', 'archived.py'))
    paths.extend((replay.parent / 'topology_bound/repl.py', replay.parent / 'app368/io_cli_oracle.py'))
    checked = [pin(evidence / name) for name in ('census.json', 'source-splits.tsv', 'name-ranks.txt')]
    checked.extend(pin(record['path']) for record in [census['source'], *census['inputs']])
    require(checked[-3:] == [census['source'], *census['inputs']], 'census inputs changed while opening the ledger')
    require(basis.consensus_splits <= basis.selected_splits,
            'Source attainment does not cover every proposed consensus split')
    masks = basis.consensus_splits if options.scaffold == 'consensus' else basis.selected_splits
    return {'format': 1, 'scaffold': options.scaffold, 'initial_incumbent': basis.source_total,
            'initial_required': hexes(sorted(masks)), 'input': checked,
            'observation_sha256': basis.observations_sha256, 'reference_sha256': basis.reference_sha256,
            'engine': [pin(path) for path in paths if path.is_file()]}


def hexes(masks):
    return [hex(mask) for mask in masks]


def encode(value):
    return (json.dumps(value, indent=2, sort_keys=True, allow_nan=False) + '\n').encode('utf-8')


def install_file(path, value):
    """Publish an immutable complete record without clobbering another writer."""
    payload = encode(value)
    with tempfile.NamedTemporaryFile(dir=path.parent, prefix='.entry-', delete=False) as handle:
        staged = Path(handle.name)
        try:
            handle.write(payload)
            handle.flush()
            os.fsync(handle.fileno())
            handle.close()
            os.link(staged, path)
            directory = os.open(path.parent, os.O_RDONLY | os.O_DIRECTORY)
            try:
                os.fsync(directory)
            finally:
                os.close(directory)
        finally:
            staged.unlink()
    return sha256(payload).hexdigest()


def read_ledger(directory, manifest):
    payload = (directory / 'manifest.json').read_bytes()
    require(json.loads(payload) == manifest, 'ledger manifest or pinned inputs differ')
    tip = sha256(payload).hexdigest()
    entries = []
    for index, path in enumerate(sorted(directory.glob('entry-*.json')), 1):
        require(path.name == f'entry-{index:08}.json', 'ledger record sequence is incomplete')
        payload = path.read_bytes()
        entry = json.loads(payload)
        require(entry['format'] == 1 and entry['index'] == index and entry['previous'] == tip,
                'ledger record chain is broken at ' + path.name)
        recorded = entry.pop('record_sha256')
        require(recorded == sha256(encode(entry)).hexdigest(), 'ledger record changed at ' + path.name)
        entry['record_sha256'] = recorded
        entries.append(entry)
        tip = sha256(payload).hexdigest()
    return entries, tip


@dataclass(frozen=True)
class State:
    required: frozenset
    released: tuple
    incumbent: int
    sealed: bool


def initial_state(manifest):
    masks = manifest['initial_required']
    required = frozenset(int(mask, 16) for mask in masks)
    require(manifest['format'] == 1 and masks == hexes(sorted(required)) and all(required),
            'invalid initial split ledger')
    incumbent = manifest['initial_incumbent']
    require(type(incumbent) is int and incumbent >= 0, 'invalid initial attainable score')
    return State(required, (), incumbent, False)


def transition(state, entry):
    """Check the exhaustive union step, independent of candidate scheduling."""
    require(entry['prior_released'] == hexes(state.released) and entry['incumbent_before'] == state.incumbent,
            'ledger entry begins in another scope or score')
    target = entry['target']
    require(target == state.incumbent - 1, 'ledger entry has the wrong cutoff')
    new = entry['release']
    newest = int(new, 16) if new is not None else None
    if state.sealed:
        require(newest in state.required and new == hex(newest), 'release is absent from the parent scaffold')
    else:
        require(new is None, 'release requires a sealed parent scaffold')
    released = state.released if newest is None else (*state.released, newest)
    required = state.required if newest is None else state.required - {newest}
    chart = entry['chart']
    require(chart['cutoff'] == target and chart['released_splits'] == hexes(released) and
            chart['omitted_split'] == new and chart['retained_split_masks'] == hexes(sorted(required)) and
            chart['forbidden_split_masks'] == ([] if new is None else [new]),
            'chart covers another split case')
    action = entry['action']
    status = chart['status']
    if status == 'target_excluded':
        require(chart['conditional_lower'] == target + 1 and
                action == ('baseline' if newest is None else 'exclude_release'), 'invalid cutoff exclusion')
        next_state = State(required, released, state.incumbent, True)
    elif status == 'target_feasible':
        score = chart['exact_total']
        require(type(score) is int and 0 <= score <= target, 'invalid attained score below cutoff')
        if action == 'kept_feasible':
            next_state = state
        else:
            require(action == ('improve_baseline' if newest is None else 'improve_release'),
                    'feasible exact result has the wrong transition')
            next_state = State(required, released, score, True)
    else:
        require(status in OPEN and action == 'open', 'interrupted chart cannot alter the sealed scope')
        next_state = state
    require(entry['incumbent_after'] == next_state.incumbent, 'recorded incumbent differs from the checked transition')
    return next_state


def state_from(manifest, entries):
    state = initial_state(manifest)
    for entry in entries:
        state = transition(state, entry)
    return state


def limits(options, old=None, warm=None):
    result = {}
    for key in CAPS:
        measured = warm.get(key, 0) if warm else 0
        initial = max(getattr(options, key), (5 * measured + 3) // 4)
        result[key] = min(getattr(options, 'max_' + key), initial)
    if old is None:
        return result
    status = old['chart']['status']
    if status == 'target_feasible':
        return None if options.keep_incumbent else result
    if status in ('wall_cap', 'memory_cap'):
        return result
    key = CAP_KIND[status]
    previous = old['allowances']
    for name in CAPS:
        result[name] = min(getattr(options, 'max_' + name), max(result[name], previous[name]))
    if result[key] == previous[key] and result[key] == getattr(options, 'max_' + key):
        return None
    floor = old['chart'].get('observed_width', 0) if key == 'width_cap' else 0
    result[key] = min(getattr(options, 'max_' + key), max(result[key], floor, previous[key] * 2))
    return result if result[key] > previous[key] else None


def rank_choices(state, full):
    graph = hierarchy(set(state.required), full)
    parents = {child: parent for parent, kids in graph.items() for child in kids}
    width_counts = {}
    for kids in graph.values():
        width_counts[len(kids)] = width_counts.get(len(kids), 0) + 1
    initial_width = max(width_counts, default=1)
    if not state.sealed:
        return {None: (initial_width, 0, 0)}
    ranks = {}
    for mask in state.required:
        parent = parents[mask]
        up, down = len(graph[parent]), len(graph[mask])
        fused = up + down - 1
        pressure = 3 ** fused - 3 ** up - 3 ** down
        ranks[mask] = (max(initial_width, fused), pressure, parent.bit_count())
    return ranks


def choose(entries, state, full, options):
    target = state.incumbent - 1
    passed = hexes(state.released)
    previous = {entry['release']: entry for entry in entries if entry['target'] == target and
                entry['prior_released'] == passed and entry['action'] in ('open', 'kept_feasible')}
    last_seal = next((entry['chart'] for entry in reversed(entries)
                      if entry['action'] in ('baseline', 'exclude_release', 'improve_baseline', 'improve_release')), {})
    warm = {'join_cap': last_seal.get('numeric_joins', 0), 'row_cap': last_seal.get('new_profile_rows', 0),
            'probe_cap': last_seal.get('pruning', {}).get('pruning_work', 0),
            'production_cap': last_seal.get('production_visits', 0) + last_seal.get('subset_visits', 0)}
    preference = {mask: index for index, mask in enumerate(options.prefer_mask)}
    ranks = rank_choices(state, full)
    eligible = []
    for mask, (width, pressure, size) in ranks.items():
        key = hex(mask) if mask is not None else None
        caps = limits(options, previous.get(key), warm)
        if caps is None:
            continue
        explicit = preference.get(mask, len(preference))
        eligible.append(((explicit, width, pressure, size, mask or 0), mask, width, caps))
    if not eligible:
        return None
    last = entries[-1] if entries else None
    if len(eligible) > 1 and last and last['target'] == target and last['prior_released'] == passed and \
            last['action'] in ('open', 'kept_feasible'):
        failed = int(last['release'], 16) if last['release'] else None
        eligible = [row for row in eligible if row[1] != failed]
    _, mask, width, caps = min(eligible)
    return mask, width, caps


class WallStop(Exception):
    pass


def stop_alarm(_signal, _frame):
    raise WallStop


def chart_attempt(basis, state, choice, options, remaining, runner, cache):
    mask, width, allowances = choice
    released = state.released if mask is None else (*state.released, mask)
    required = state.required if mask is None else state.required - {mask}
    target = state.incumbent - 1
    released_split = hex(mask) if mask is not None else None
    scope = {'cutoff': target, 'released_splits': hexes(released), 'omitted_split': released_split,
             'retained_split_masks': hexes(sorted(required)),
             'forbidden_split_masks': [released_split] if mask is not None else []}
    if width > allowances['width_cap']:
        result = {'status': 'width_cap', 'observed_width': width}
    else:
        caps = {key: val for key, val in allowances.items() if key != 'width_cap'}
        old_handler = signal.signal(signal.SIGALRM, stop_alarm)
        try:
            signal.setitimer(signal.ITIMER_REAL, max(remaining, 0.000001))
            result = runner(basis, scaffold=options.scaffold, release_masks=released, omit_release=mask is not None,
                            cutoff=target, prune=options.prune, dominance=options.dominance, frontier_cache=cache,
                            **caps)
        except WallStop:
            result = {'status': 'wall_cap'}
        except MemoryError:
            result = {'status': 'memory_cap'}
        finally:
            signal.setitimer(signal.ITIMER_REAL, 0)
            signal.signal(signal.SIGALRM, old_handler)
    for key, expected in scope.items():
        require(result.setdefault(key, expected) == expected, 'chart result used another ' + key)
    return result


def make_entry(previous, index, state, choice, options, chart):
    mask, _, caps = choice
    status = chart['status']
    incumbent = state.incumbent
    if status == 'target_excluded':
        action = 'baseline' if mask is None else 'exclude_release'
    elif status == 'target_feasible':
        if options.keep_incumbent:
            action = 'kept_feasible'
        else:
            action = 'improve_baseline' if mask is None else 'improve_release'
            incumbent = chart['exact_total']
    else:
        action = 'open'
    entry = {'format': 1, 'index': index, 'previous': previous, 'prior_released': hexes(state.released),
             'incumbent_before': state.incumbent, 'target': state.incumbent - 1,
             'release': hex(mask) if mask is not None else None, 'allowances': caps,
             'chart': chart, 'action': action, 'incumbent_after': incumbent,
             'settings': {'prune': options.prune, 'dominance': options.dominance, 'cache_rows': options.cache_rows}}
    # Hash JSON object keys in their on-disk form, including numeric histogram keys.
    entry = json.loads(json.dumps(entry, allow_nan=False))
    entry['record_sha256'] = sha256(encode(entry)).hexdigest()
    return entry


def run(basis, directory, options, *, runner=run_refinement, clock=time.monotonic, manifest=None, began=None):
    began = clock() if began is None else began
    directory = Path(directory).resolve()
    directory.mkdir(parents=True, exist_ok=True)
    if manifest is None:
        manifest = manifest_for(basis, options)
    manifest_path = directory / 'manifest.json'
    if not manifest_path.exists():
        try:
            install_file(manifest_path, manifest)
        except FileExistsError:
            pass
    entries, tip = read_ledger(directory, manifest)
    state = state_from(manifest, entries)
    if options.cache_rows:
        from frontier_cache import FrontierCache
        cache = FrontierCache(row_cap=options.cache_rows)
    else:
        cache = None
    checked_count = len(entries)
    initial_released = len(state.released)
    stop = 'attempts_limit'
    for _ in range(options.max_attempts):
        if state.sealed and (not state.required or state.incumbent == 0):
            stop = 'global_optimum'
            break
        if state.sealed and len(state.released) - initial_released >= options.max_releases:
            stop = 'releases_limit'
            break
        if clock() - began >= options.wall_seconds:
            stop = 'wall_cap'
            break
        choice = choose(entries, state, basis.full, options)
        if choice is None:
            stop = 'all_trials_deferred'
            break
        remaining = options.wall_seconds - (clock() - began)
        if remaining <= 0:
            stop = 'wall_cap'
            break
        chart = chart_attempt(basis, state, choice, options, remaining, runner, cache)
        entry = make_entry(tip, len(entries) + 1, state, choice, options, chart)
        next_state = transition(state, entry)
        tip = install_file(directory / f"entry-{entry['index']:08}.json", entry)
        state = next_state
        entries.append(entry)
        if chart['status'] == 'wall_cap':
            stop = 'wall_cap'
            break
    global_optimum = state.sealed and (not state.required or state.incumbent == 0)
    if global_optimum:
        stop = 'global_optimum'
    return {'format': 1, 'ledger': str(directory), 'tip_sha256': tip, 'stop': stop,
            'exact_for_retained_scaffold': state.sealed, 'attained_total': state.incumbent,
            'target': state.incumbent - 1, 'conditional_lower': state.incumbent if state.sealed else None,
            'globally_optimal': global_optimum, 'global_optimum': state.incumbent if global_optimum else None,
            'released': hexes(state.released), 'remaining_assumptions': hexes(sorted(state.required)),
            'retained_count': len(state.required), 'attempts': len(entries) - checked_count,
            'new_releases': len(state.released) - initial_released, 'elapsed_seconds': clock() - began}


def parser():
    result = argparse.ArgumentParser(description=__doc__)
    result.add_argument('evidence_dir', type=Path)
    result.add_argument('output_dir', type=Path)
    result.add_argument('--replay-dir', type=Path)
    result.add_argument('--scaffold', choices=('consensus', 'selected'), default='consensus')
    result.add_argument('--max-releases', type=int, default=4, help='maximum new certified releases this invocation')
    result.add_argument('--max-attempts', type=int, default=24)
    result.add_argument('--wall-seconds', type=float, default=180)
    result.add_argument('--address-bytes', type=int, help='optional process address-space limit')
    result.add_argument('--prefer-mask', action='append', type=lambda text: int(text, 0), default=[])
    result.add_argument('--keep-incumbent', action='store_true', help='leave a feasible lower-score release pending')
    result.add_argument('--prune', choices=('cost', 'demand', 'group'), default='group')
    result.add_argument('--dominance', type=int, default=16)
    result.add_argument('--cache-rows', type=int, default=30_000)
    for key, (initial, maximum) in CAPS.items():
        flag = key.replace('_', '-')
        result.add_argument('--' + flag, type=int, default=initial)
        result.add_argument('--max-' + flag, type=int, default=maximum)
    return result


def main():
    cli = parser()
    options = cli.parse_args()
    began = time.monotonic()
    try:
        require(options.max_releases >= 0 and options.max_attempts > 0 and
                0 < options.wall_seconds < float('inf'), 'invalid release, attempt or elapsed-time limit')
        require(options.cache_rows >= 0 and options.dominance >= 0, 'negative cache or dominance allowance')
        for key in CAPS:
            require(0 < getattr(options, key) <= getattr(options, 'max_' + key), 'invalid limit for ' + key)
        require(all(mask > 0 for mask in options.prefer_mask) and len(set(options.prefer_mask)) == len(options.prefer_mask),
                'preferred release masks must be unique and positive')
        if options.address_bytes is not None:
            import resource
            require(options.address_bytes > 0, 'address space limit must be positive')
            resource.setrlimit(resource.RLIMIT_AS, (options.address_bytes, options.address_bytes))
        basis = load_refinement_input(options.evidence_dir, options.replay_dir)
        scope = basis.consensus_splits if options.scaffold == 'consensus' else basis.selected_splits
        require(set(options.prefer_mask) <= scope, 'preferred release is outside the chosen scaffold')
        result = run(basis, options.output_dir, options, began=began)
    except (ValueError, OSError, KeyError) as error:
        cli.error(str(error))
    print(encode(result).decode('utf-8'), end='')


if __name__ == '__main__':
    main()
