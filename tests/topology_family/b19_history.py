"""Recognize both named sides of every M exterior in earlier and later grammars.
Usage: python3 -B tests/topology_family/b19_history.py WORK ROOT
"""
from collections import Counter, defaultdict
from functools import lru_cache
from pathlib import Path
import csv
import sys
from a15_founder import Experiment, nodes


def main(work, root):
    e = Experiment(root)
    a18 = root / "larch3-A18-B18.gDtsiCTc"
    paths = dict(J=a18 / "acceptance/J-before.q.tsv", A=a18 / "acceptance/J-after.q.tsv",
                 K=a18 / "pool/K.q.tsv", L=a18 / "pool/L.q.tsv", M=a18 / "pool/M.q.tsv",
                 first=work / "first.q.tsv", wave=work / "wave.q.tsv", third=work / "third.q.tsv")
    canonical = []
    with paths["M"].open("rb") as stream:
        next(stream)
        for i, line in enumerate(stream):
            _, mask, _, body = line.rstrip().split(b"\t")
            canonical.append((int(mask,16), body.split(b",",1)[0]))

    @lru_cache(None)
    def build(i):
        m, first = canonical[i]
        if first == b"-":
            return e.tips[m]
        a, b = map(int, first.split(b"/"))
        t = e.join(build(a), build(b))
        assert t.mask == m
        return t

    trials = defaultdict(list)
    with (work / "M/separators.tsv").open() as stream:
        for record in csv.DictReader(stream, delimiter="\t"):
            if record["mode"] == "complete" and record["sibling"] != "-":
                a, b = int(record["left"]), int(record["right"])
                trials[a,b].append(build(int(record["sibling"])))
    expected = {}
    needed = set()
    with (work / "physical-M.tsv").open() as stream:
        for r in csv.DictReader(stream, delimiter="\t"):
            a, b = int(r["accepted"]), int(r["rejected"])
            siblings = trials[min(a,b), max(a,b)]
            left = [build(a)]
            right = [build(b)]
            for s in siblings:
                left.append(e.join(left[-1],s))
                right.append(e.join(right[-1],s))
            assert left[-1].key.hex() == r["accepted_hash"]
            assert right[-1].key.hex() == r["rejected_hash"]
            for t in (left[-1],right[-1]):
                needed.update(node.mask for node in nodes(t))
            expected[a,b] = left, right, siblings
    output = (work / "history.tsv").open("w")
    print("panel", "accepted", "rejected", "left", "right", "steps", "siblings", "accepted_depth",
          "rejected_depth", "left_complete", "right_complete", sep="\t", file=output)
    for name, file in paths.items():
        by_mask = defaultdict(list)
        count = Counter()
        with file.open("rb") as stream:
            next(stream)
            for i, line in enumerate(stream):
                _, m, _, body = line.rstrip().split(b"\t")
                m = int(m,16)
                if m in needed:
                    by_mask[m].append((i,body))

        @lru_cache(None)
        def state(t):
            if not t.left:
                return by_mask[t.mask][0][0]
            x,y = state(t.left),state(t.right)
            if x is None or y is None:
                return None
            token = f"{x}/{y}".encode()
            return next((i for i,body in by_mask[t.mask] if token in body.split(b",")), None)

        for (a,b), (left,right,siblings) in expected.items():
            shared = sum(state(s) is not None for s in siblings)
            lengths = [sum(state(t) is not None for t in path) - 1 for path in (left,right)]
            keep = int(state(left[-1]) is not None)
            reject = int(state(right[-1]) is not None)
            assert not reject
            if name in ("M","first","wave","third"):
                assert keep
            print(name,a,b,state(left[0]),state(right[0]),len(siblings),shared,*lengths,keep,reject,
                  sep="\t",file=output)
            count[shared == len(siblings),keep] += 1
        state.cache_clear()
        print(name, count, flush=True)
    output.close()


if __name__ == "__main__":
    if not __debug__:
        sys.exit("assertions required")
    main(*map(Path,sys.argv[1:]))
