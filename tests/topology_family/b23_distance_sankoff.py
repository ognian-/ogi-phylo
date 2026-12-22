"""Multistate test of the RF DP on small languages with shared interiors."""
from collections import defaultdict
from functools import cache
from pathlib import Path
from random import Random
from sys import argv
from tempfile import TemporaryDirectory
import subprocess

from b20_distance_report import check, emit, one
from b21_distance_literal import clades, trees


def prices(column, pool):
    # A conditional Sankoff vector charges the edge up to a parent
    # already fixed to one of the four bases.
    @cache
    def conditional(t):
        if isinstance(t,int):
            return tuple(int(h!=column[t]) for h in range(4))
        x,y = map(conditional, t)
        costs = [a+b for a,b in zip(x,y)]
        other = min(costs)+1
        return tuple(min(c,other) for c in costs)
    return [conditional(t)[0] for t in pool]


def write_language(path, roots, columns, baseline):
    # Each small tree has deterministic states below the six-tip
    # junction. At that junction permit exactly the tied choices.
    # Shared subtrees elsewhere are represented just once.
    count = len(roots)
    graph = {}
    def build(t):
        if t in graph:
            return t
        if isinstance(t,int):
            graph[t] = (1<<t, [], 1)
        else:
            x,y = map(build,t)
            graph[t] = (graph[x][0] | graph[y][0], [(x,y)], 1)
        return t
    alternatives = [tuple(map(build,t)) for t in roots]
    graph[-1] = (63, alternatives, count)
    last = -1
    for j in range(6,297):
        build(j)
        graph[-j] = ((1<<(j+1))-1, [(last,j)], count)
        last = -j
    ids = {v:i for i,v in enumerate(sorted(graph,key=lambda x:graph[x][0]))}
    with (path/'grammar.tsv').open('w') as stream:
        print('state\tmask\tnamed_count\tchildren',file=stream)
        for t, i in ids.items():
            m, arcs, names = graph[t]
            choices = [tuple(sorted((ids[a],ids[b]))) for a,b in arcs]
            rhs = ','.join(f'{a}/{b}' for a,b in choices) or '-'
            print(i, f'{m:x}', names, rhs, sep='\t', file=stream)
    k,r = divmod(629-baseline,3)
    pad = [3]*k+([r] if r else [])
    with (path/'obs.txt').open('w') as stream:
        print(297,len(columns)+len(pad),file=stream)
        for j in range(-1,297):
            v = ''.join(str(1<<p[j]) if 0<=j<6 else '1' for p in columns)
            v += ''.join(str(2<<(j-6)) if 6<=j<6+s else '1' for s in pad)
            print(v,file=stream)


def audit(tool,out):
    pool = trees(range(6))
    cuts = [clades(t)[1] for t in pool]
    check(len(pool)==945, 'missing small trees')
    rng = Random(23)
    report = []
    with TemporaryDirectory() as work:
        path = Path(work)
        for case in range(64):
            score = [0]*len(pool)
            columns = []
            for _ in range(3+case%8):
                alphabet = 2+rng.randrange(3)
                pattern = tuple(rng.randrange(alphabet) for _ in range(6))
                weight = rng.randrange(1,4)
                columns.extend([pattern]*weight)
                for i,x in enumerate(prices(pattern,pool)):
                    score[i] += weight*x
            groups = defaultdict(list)
            for i, v in enumerate(score):
                groups[v].append(i)
            options = sorted(v for v,ids in groups.items() if len(ids)>=4)
            base = options[0] if case%4==0 else rng.choice(options)
            chosen = rng.sample(groups[base],1+case%4)
            write_language(path,[pool[i] for i in chosen],columns,base)
            eligible = [s for c,s in zip(cuts,score) if any(len(c-cuts[i])<=3 for i in chosen)]
            expect = 629+min(eligible)-base
            with (path/'test.tsv').open('wb') as stream:
                subprocess.run([tool,path/'obs.txt',path/'grammar.tsv',str(len(chosen)),'0','629'],
                               check=True,stdout=stream)
            observed = one(path/'test.tsv')
            check(observed['best']==expect and observed['trees']==len(chosen),
                  f'RF mismatch on multistate case {case}')
            report.append(dict(test=case, starts=len(chosen), sites=len(columns),
                               eligible=len(eligible), minimum=expect, observed=observed['best']))
    emit(out,report)


if __name__=='__main__':
    audit(Path(argv[1]),Path(argv[2]))
