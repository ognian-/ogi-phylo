"""Cross-check literal centroids with edge insertion and the U30 enumerator."""
from argparse import ArgumentParser
from math import prod
from pathlib import Path
from random import Random
import subprocess

from a13_response_junction import Fitch
from campaign import table
from optimal import check
from u29_oracle import catalogue
from u29_region import combine
from u30_oracle import literal
from u30_run import rows
from u30_walk import Engine
from u31_windows import Local

HEAD = "region total cap optimum count candidates kept tested"


def stream(binary, lines):
    output = subprocess.run([binary], input="".join(lines), encoding="ascii",
                            stdout=subprocess.PIPE, check=True).stdout.splitlines()
    check(len(output) == len(lines), "incomplete oracle response")
    for line, row in zip(lines, output, strict=True):
        name, *values = row.split()
        check(name == line.split()[0] and len(values) == 5, "invalid oracle row")
        yield tuple(map(int, values))


def controls(binary, old):
    rand = Random(3131)
    lines, exhaustive, answers = [], [], []
    for n in range(3, 8):
        for size in (1, 2, 5, 65, 138):
            for i in range(3):
                alphabet = ([1], [1, 2, 4, 8], [1, 2, 4, 8, 3, 6, 9, 15])[i]
                cols = [[rand.choice(alphabet) for _ in range(n+1)] for j in range(size)]
                f = Fitch(cols)
                def score(t):
                    if len(t) == 1:
                        return f.leaves[t[0]], 0
                    return combine(f, score(t[1]), score(t[2]))
                values = [combine(f, score(t), (f.leaves[0], 0))[1] for t in catalogue(n)]
                best = min(values)
                obs = " ".join(format(v, f"0{size}x") for v in f.leaves.values())
                key = f"{len(lines)} {n} {size}"
                lines.append(f"{key} {best} {obs}\n")
                exhaustive.append(f"{key} 0 {obs}\n")
                answers.append((best, values.count(best)))
    full = literal(old, "".join(exhaustive))
    for j, (row, answer) in enumerate(zip(stream(binary, lines), answers, strict=True)):
        check(row[:2] == answer == (min(full[str(j)]), full[str(j)][answer[0]]),
              "centroid disagrees with literal enumeration")
    print("Centroid controls", len(answers), "matched two literal enumerators", flush=True)


def oracle(binary, folder):
    inputs = rows(folder/"inputs.tsv")
    caps, index, lines = {}, {}, []
    for row in inputs:
        r = Local(row)
        key = r.offset, r.width, r.above, tuple(r.tips.values())
        if key not in index:
            index[key] = r.name
        # The independent oracle can use any physical feasible cap on
        # this exact boundary. It reads no chart results or evaluations.
        e = Engine(r, False)
        _, reading = e.execute("P")
        check(r.price(e.boards["P"].best) == reading.score, "bad cap")
        caps[key] = min(caps.get(key, r.score), reading.score)
    for k, name in index.items():
        off, width, above, tips = k
        symbols = " ".join(format(v, f"0{width}x") for v in (above, *tips))
        lines.append(f"{name} {len(tips)} {width} {caps[k]-off} {symbols}\n")
    answers = dict(zip(index, stream(binary, lines), strict=True))
    report = []
    for row in inputs:
        r = Local(row)
        k = r.offset, r.width, r.above, tuple(r.tips.values())
        price, count, candidates, kept, tested = answers[k]
        total = prod(range(1, 2*r.size-2, 2))
        check(r.lower <= r.offset+price <= caps[k] <= r.score and 0 < count <= tested <= total,
              "impossible centroid output")
        report.append((r.name, total, caps[k], price+r.offset, count, candidates, kept, tested))
        print(*report[-1], flush=True)
    table(folder/"oracle.tsv", HEAD, report)


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("binary", type=Path)
    p.add_argument("folder", type=Path)
    p.add_argument("--literal", type=Path)
    a = p.parse_args()
    if a.literal:
        controls(a.binary, a.literal)
    oracle(a.binary, a.folder)
