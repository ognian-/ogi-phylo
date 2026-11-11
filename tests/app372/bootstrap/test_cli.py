#!/usr/bin/env python3
"""Independent App372 bootstrap CLI original. Execution is Root-only.

This file was authored from the data-only public contract and public APIs.
No selected implementation, current ELF, source handoff or runtime was read.
"""
import argparse
import json
from pathlib import Path
import re
import subprocess

WORK = 4_000_000_000
# Completed public App368 CLI originals and Root's curated CLI law document
# status1 for script syntax/semantic/admission errors (usage errors are2).
# A signal or runtime fault is never that
# expected refusal, even when a sanitizer happens to use the same exit status.
CLI_ERROR_EXIT = 1
RUNTIME_FAULT = re.compile(
    r'(?:Address|Leak|UndefinedBehavior|Thread|Memory)Sanitizer'
    r'|Sanitizer:|runtime error:|Segmentation fault|Bus error|Illegal instruction'
    r'|(?:^|\n)Aborted(?:\s|$)|fatal signal|stack smashing detected'
    r'|double free|invalid pointer|malloc\(\):|free\(\):|corrupted size'
    r'|terminate called|pure virtual method called|assertion[^\n]*failed'
    r'|internal ownership imbalance',
    re.IGNORECASE)
LIMITS = ('--memory-bytes', str(256 << 20), '--aggregate-bytes', str(2 << 30),
          '--controller-bytes', str(64 << 20), '--score-bytes', str(64 << 20),
          '--output-bytes', str(64 << 20), '--merge-bytes', str(64 << 20),
          '--seed-bytes', str(64 << 20), '--working-bytes', str(64 << 20),
          '--max-node-site-work', str(WORK), '--tile-sites', '4', '--workers', '1')


def quote(value):
    return json.dumps(str(value))


def varint(data, at):
    value = 0
    for shift in range(0, 70, 7):
        assert at < len(data), ('truncated varint', at)
        byte = data[at]
        at += 1
        value |= (byte & 127) << shift
        if byte < 128:
            return value, at
    raise AssertionError('invalid varint')


def fields(data):
    at = 0
    while at < len(data):
        key, at = varint(data, at)
        number, wire = key >> 3, key & 7
        assert number
        if wire == 0:
            value, at = varint(data, at)
        elif wire == 2:
            count, at = varint(data, at)
            assert count <= len(data) - at
            value, at = data[at:at + count], at + count
        elif wire == 5:
            assert len(data) - at >= 4
            value, at = data[at:at + 4], at + 4
        else:
            raise AssertionError(('unsupported wire', wire))
        yield number, wire, value


def decode(data):
    nodes, edges, reference, identity = {}, [], None, None
    for number, wire, value in fields(data):
        if number == 4:
            assert wire == 2 and reference is None
            reference = value
        elif number == 3:
            assert wire == 2 and identity is None
            identity = value
        elif number == 2:
            key, names = None, []
            for tag, kind, item in fields(value):
                if tag == 1:
                    assert kind == 0 and key is None
                    key = item
                elif tag == 2:
                    assert kind == 2
                    names.append(item.decode())
            assert key is not None and key not in nodes
            nodes[key] = names
        elif number == 1:
            values, mutations = {}, []
            for tag, kind, item in fields(value):
                if tag in (2, 3, 4):
                    assert kind == 0 and tag not in values
                    values[tag] = item
                elif tag == 5:
                    position, alleles = None, []
                    for mtag, mkind, mvalue in fields(item):
                        if mtag == 1:
                            assert mkind == 0 and position is None
                            position = mvalue
                        elif mtag == 3:
                            if mkind == 0:
                                alleles.append(mvalue)
                            else:
                                assert mkind == 2
                                index = 0
                                while index < len(mvalue):
                                    allele, index = varint(mvalue, index)
                                    alleles.append(allele)
                    assert position is not None and alleles and all(0 <= a < 4 for a in alleles)
                    mutations.append((position, sum(1 << a for a in set(alleles))))
            assert 2 in values and 4 in values
            edges.append((values[2], values[4], values.get(3, 0), mutations))
    assert reference and identity
    assert all(chr(base) in 'ACGT' for base in reference)
    incoming, outgoing = {}, {key: [] for key in nodes}
    for parent, child, clade, mutations in edges:
        assert parent in nodes and child in nodes and child not in incoming
        incoming[child] = parent
        outgoing[parent].append((clade, child, mutations))
    roots = set(nodes) - incoming.keys()
    assert len(roots) == 1
    ua = roots.pop()
    assert len(outgoing[ua]) == 1 and not nodes[ua]
    masks, seen = {}, set()

    def visit(key, inherited):
        assert key not in seen
        seen.add(key)
        if not outgoing[key]:
            assert len(nodes[key]) == 1
            name = nodes[key][0]
            assert name not in masks
            masks[name] = tuple(inherited)
            return name
        assert not nodes[key]
        children = []
        for _, child, changes in sorted(outgoing[key]):
            states = list(inherited)
            for position, mask in changes:
                assert 1 <= position <= len(states) and 0 < mask < 16
                states[position - 1] = mask
            children.append(visit(child, states))
        assert key == ua or len(children) == 2
        return children[0] if key == ua else tuple(children)

    topology = visit(ua, [1 << 'ACGT'.index(chr(base)) for base in reference])
    assert seen == nodes.keys()
    return {'tree': topology, 'masks': masks, 'reference': reference, 'identity': identity}


def score(decoded):
    total = ua = 0
    for site, ref in enumerate(decoded['reference']):
        def states(tree):
            if isinstance(tree, str):
                mask = decoded['masks'][tree][site]
                return [0 if mask & (1 << color) else 10**12 for color in range(4)]
            left, right = map(states, tree)
            return [min(left[b] + (a != b) for b in range(4)) +
                    min(right[b] + (a != b) for b in range(4)) for a in range(4)]
        row = states(decoded['tree'])
        reference = 'ACGT'.index(chr(ref))
        cost = min(row[a] + (a != reference) for a in range(4))
        edge = int(row[reference] != min(row))
        assert cost == min(row) + edge
        total += cost
        ua += edge
    assert ua >= 2
    return total, ua


def rows(output, tag):
    return [dict(re.findall(r'([A-Za-z_][A-Za-z_0-9]*)=([^ ]+)', line))
            for line in output.splitlines() if line.startswith(tag + ' ')]


def one(output, tag):
    result = rows(output, tag)
    assert len(result) == 1, (tag, result, output)
    return result[0]


class Runner:
    def __init__(self, args):
        self.args, self.count = args, 0

    def run(self, name, source, ok=True):
        self.count += 1
        folder = self.args.output / f'{self.count:02d}-{name}'
        folder.mkdir(parents=True)
        (folder / 'input.larch').write_text(source)
        argv = [str(self.args.larch3), *LIMITS]
        (folder / 'argv.json').write_text(json.dumps(argv) + '\n')
        with (folder / 'stdout').open('w') as out, (folder / 'stderr').open('w') as err:
            result = subprocess.run(argv, input=source, text=True, stdout=out, stderr=err, timeout=180)
        output, error = (folder / 'stdout').read_text(), (folder / 'stderr').read_text()
        assert result.returncode >= 0, ('terminated by signal', name,
                                        result.returncode, output, error)
        assert not RUNTIME_FAULT.search(output + '\n' + error), (
            'runtime fault is not an expected CLI refusal', name,
            result.returncode, output, error)
        expected = 0 if ok else CLI_ERROR_EXIT
        assert result.returncode == expected, (name, result.returncode,
                                                expected, output, error)
        if ok:
            assert not error, (name, error)
        else:
            assert error, ('ordinary CLI error must retain its diagnostic', name, output)
        return output, error


def command(source, plan, primary, loci=2, w=WORK, p=WORK, ws=113, ps=227):
    # NAME, PB, PLAN-preorders, PRIMARY actual node ID, SEED, LOCI, W, P,
    # W_SPENT, P_SPENT. The preorder entry maps PLAN, never PRIMARY.
    return (f'rs_local_domain_experiment(fresh,{quote(source)},{quote(plan)},'
            f'{primary},19,{loci},{w},{p},{ws},{ps});')


def fnv1a64(data):
    value = 14695981039346656037
    for byte in data:
        value = ((value ^ byte) * 1099511628211) & ((1 << 64) - 1)
    return value


def literal_original():
    names = [f'App372-original-leaf-{leaf:03d}' for leaf in range(103)]
    weights = (2, 3, 1, 5)

    def balanced(first, count):
        if count == 1:
            return names[first]
        left = count // 2
        return balanced(first, left), balanced(first + left, count - left)

    masks = {}
    for leaf, name in enumerate(names):
        patterns = (2, 15, 1 << ((leaf // 7) % 4),
                    9 if leaf % 3 == 0 else 12 if leaf % 3 == 1 else 8)
        masks[name] = tuple(mask for mask, weight in zip(patterns, weights)
                            for _ in range(weight))
    return {'tree': (balanced(0, 101), balanced(101, 2)), 'masks': masks,
            'reference': b'AACCCGTTTTT',
            'identity': b'App372/bootstrap-original/four-mask-columns/v1'}


def subtree_names(tree):
    if isinstance(tree, str):
        return (tree,)
    return tuple(sorted(subtree_names(tree[0]) + subtree_names(tree[1])))


def preorder_members(tree):
    output = [subtree_names(tree)]
    if not isinstance(tree, str):
        output.extend(preorder_members(tree[0]))
        output.extend(preorder_members(tree[1]))
    return output


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--larch3', type=Path, required=True)
    parser.add_argument('--native-helper', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    source = args.output / 'original-103.pb'
    metadata_path = args.output / 'original-103.coordinates.json'
    created = subprocess.run([str(args.native_helper), '--write-native', str(source),
                              str(metadata_path)],
                             text=True, capture_output=True, timeout=60)
    (args.output / 'input-generator.stdout').write_text(created.stdout)
    (args.output / 'input-generator.stderr').write_text(created.stderr)
    assert created.returncode == 0, created.stderr
    source_bytes = source.read_bytes()
    coordinates = json.loads(metadata_path.read_text())
    assert coordinates['version'] == 1 and coordinates['path'] == str(source)
    assert coordinates['file_bytes'] == len(source_bytes)
    assert coordinates['file_fnv1a64'] == fnv1a64(source_bytes)
    assert coordinates['root_node'] != coordinates['primary_node']
    for field in ('root_node', 'primary_node', 'primary_preorder'):
        assert isinstance(coordinates[field], int) and 0 <= coordinates[field] < 1 << 64
    assert coordinates['primary_members'] == list(range(101))
    original = decode(source_bytes)
    assert original == literal_original()
    mapped_members = preorder_members(original['tree'])
    primary_preorder = coordinates['primary_preorder']
    assert primary_preorder < len(mapped_members)
    assert mapped_members[primary_preorder] == tuple(
        f'App372-original-leaf-{leaf:03d}' for leaf in range(101))
    plan = f'M:{primary_preorder}'

    def selected_command(path, **overrides):
        options = {'plan': plan, 'primary': coordinates['primary_node']}
        options.update(overrides)
        return command(path, **options)

    expected = score(original)
    assert len(original['masks']) == 103
    runner = Runner(args)
    saved = args.output / 'detached.pb'
    text = selected_command(source) + 'rs_local_domain_status(fresh);'
    text += 'rs_local_domain_finish(winner,fresh);rs_local_domain_drop(fresh);'
    text += f'rs_score(winner);rs_checkpoint(winner,{quote(saved)});rs_drop(winner);objects;'
    output, _ = runner.run('ten-original-roles-and-preorder', text)
    status = one(output, 'rs_local_domain_status')
    assert int(status['leaves']) == 103 and int(status['ports']) == 1
    assert int(status['loci']) == int(status['moves']) == int(status['starts']) == 0
    assert int(status['W_limit']) == int(status['P_limit']) == WORK
    assert 113 < int(status['W_spent']) <= WORK and 227 < int(status['P_spent']) <= WORK
    assert (int(status['total']), int(status['ua'])) == expected
    detached = decode(saved.read_bytes())
    assert detached == original and score(detached) == expected
    domain_drop = one(output, 'rs_local_domain_drop')
    assert int(domain_drop['ready']) == int(domain_drop['retained']) == 1
    assert (int(domain_drop['total']), int(domain_drop['ua'])) == expected
    fold_drop = one(output, 'rs_drop')
    assert int(fold_drop['retained_objects']) == int(fold_drop['loads']) == 0
    inventory = one(output, 'objects')
    # These are the established formatter fields used by completed App368/370
    # CLI controls. The native workspace snapshot's has_local_domain member is
    # not a promised CLI field; exact private ownership/reservations must drain.
    for key in ('graphs', 'folds', 'has_part_bank',
                'private_owned_bytes', 'private_reserved_bytes'):
        assert int(inventory[key]) == 0, (key, inventory)
    # The tenth original role must not disappear into an old nine-role frame.
    for label, text in (
        ('new-nine-rejected', selected_command(source).replace(',113,227);', ',113);')),
        ('new-eleven-rejected', selected_command(source).replace(',113,227);', ',113,227,0);')),
        ('wrong-PB-kind', selected_command(source).replace(quote(source), '17')),
        ('wrong-PLAN-kind', selected_command(source).replace(quote(plan), '17')),
        ('wrong-last-role', selected_command(source).replace(',113,227);', ',113,"227");')),
        ('loci-zero', selected_command(source, loci=0)),
        ('loci-seventeen', selected_command(source, loci=17)),
        ('initial-W-over-limit', selected_command(source, ws=WORK + 1)),
        ('initial-P-over-limit', selected_command(source, ps=WORK + 1)),
        ('whole-PRIMARY-rejected', selected_command(source, primary=coordinates['root_node'])),
        ('nonexistent-PB', selected_command(args.output / 'missing.pb')),
    ):
        output, error = runner.run(label, text, ok=False)
        for row in rows(output, 'rs_local_domain_experiment'):
            assert row.get('workspace_published', row.get('published', '0')) == '0', (label, row)
        assert error, label
    # Old authored signatures preserve the original nine-role envelope. Ten
    # arguments fail in refinement before a nonexistent builder can dispatch.
    for name in ('rs_local_domain_begin', 'rs_local_domain_experiment'):
        malformed = (f'{name}(old,missing,19,1,10,{WORK},{WORK},113,227,999);'
                     if name.endswith('_begin') else 'rs_local_domain_experiment(x);')
        output, error = runner.run('old-envelope-' + name, malformed, ok=False)
        assert not rows(output, name) and error
    assert runner.count == 14, runner.count
    (args.output / 'summary.json').write_text(json.dumps({
        'completed': True, 'children': runner.count, 'logical_leaves': 103,
        'primary_leaves': 101, 'expected_total': expected[0], 'expected_ua': expected[1],
        'input_coordinates': coordinates,
        'scientific_data': 'bounded independently authored synthetic fixture only',
    }, indent=2) + '\n')
    print(f'App372 authored bootstrap CLI originals PASS children={runner.count} total={expected[0]} ua={expected[1]}')


if __name__ == '__main__':
    main()
