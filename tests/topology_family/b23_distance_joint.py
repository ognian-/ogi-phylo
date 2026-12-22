"""Audit the distances of the rare uphill neutral paths without production anchors."""
from pathlib import Path
from sys import argv

from b20_distance_report import check, emit, records


def verify(grammar, paths, output):
    transitions, leaves = {}, set()
    with grammar.open('rb') as stream:
        next(stream)
        for i, line in enumerate(stream):
            sid, name, _, arcs = line.rstrip().split(b'\t')
            check(i == int(sid) < 1 << 20, 'state number')
            if arcs == b'-':
                leaves.add(i)
                continue
            for arc in arcs.split(b','):
                a, b = map(int, arc.split(b'/'))
                if a > b:
                    a, b = b, a
                key = (a << 20) | b
                check(a < b < i and key not in transitions, 'ambiguous transition')
                transitions[key] = i
    check(len(leaves) == 297, 'incomplete terminals')

    def join(a, b):
        if a is None or b is None:
            return None
        return transitions.get((a << 20) | b if a < b else (b << 20) | a)

    # Carry every possible grammar state at distance exactly one inside
    # a subtree, even when it has no parse at distance zero.
    def combine(a, b):
        one = set()
        for x, y in ((a, b), (b, a)):
            if x[2]:
                one.update(join(t, y[0]) for t in x[1])
                p, q = x[2]
                one.add(join(join(p[0], y[0]), q[0]))
                one.add(join(join(q[0], y[0]), p[0]))
        one.discard(None)
        return join(a[0], b[0]), one, (a, b)

    def neighbors(node):
        if node[2]:
            a, b = node[2]
            for x, y in ((a, b), (b, a)):
                if x[2]:
                    p, q = x[2]
                    yield combine(combine(p, y), q)
                    yield combine(combine(q, y), p)
                    for child in neighbors(x):
                        yield combine(child, y)

    results = []
    for row in records(paths):
        source = iter(map(int, row['start'].split(',')))
        parent, edges, states = [], [], []

        def read():
            state = next(source)
            children = [] if state in leaves else [read(), read()]
            node = len(states)
            for x in children:
                parent[x] = node
            parent.append(None)
            edges.append(children)
            states.append(state)
            return node

        def parse(v):
            if edges[v]:
                return combine(*map(parse, edges[v]))
            return states[v], set(), ()

        root = read()
        check(next(source, None) is None and parse(root)[0] == states[root], 'outside start')
        for step in (1, 2, 3):
            u, side = divmod(int(row['step' + str(step)]), 2)
            v = parent[u]
            other = 1 - edges[v].index(u)
            a, b = edges[u][side], edges[v][other]
            edges[u][side], edges[v][other] = b, a
            parent[a], parent[b] = v, u
            tree = parse(root)
            check(tree[0] is None and (step == 1 or not tree[1]), 'shorter prefix')
        count = 0
        for state, one, _ in neighbors(tree):
            count += 1
            check(state is None and not one, 'two-move repair')
        check(count == 590, 'incomplete neighborhood')
        results.append(dict(trial=row['trial'], distance1=1, distance2=2, distance3=3,
                            neighbors=count, repairs=0))
    emit(output, results)


if __name__ == '__main__':
    verify(*(Path(v) for v in argv[1:]))
