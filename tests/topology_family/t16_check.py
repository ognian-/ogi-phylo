"""Independent checks for the held temporal comparison, including the A15 control."""

from argparse import ArgumentParser
from collections import Counter, defaultdict
from pathlib import Path
from statistics import fmean

from a15_temporal import rows
from campaign import table
from optimal import check
from t16_geometry import digest, face, smooth


def operator():
    paths = [(0, 1, 2), (1, 0, 2), (1, 2, 3), (2, 4, 3), (4, 0, 1)]
    signs = [2, -1, 0, 3, -3]
    for unsigned in (False, True):
        for rename in (list(range(5)), [4, 0, 2, 1, 3]):
            faces = [face(*(rename[x] for x in t)) for t in paths]
            actual = smooth(faces, signs, unsigned)
            degrees = Counter(e for f in faces for e, v in f)
            # Direct dense multiplication on the original labels.
            def inc(t):
                x, y, z = t
                return [(x, y), (y, z), (z, x)]

            def entry(t1, t2):
                v = 0
                for a, b in inc(t1):
                    d = degrees[tuple(sorted((rename[a], rename[b])))]
                    v += (((a, b) in inc(t2)) + (1 if unsigned else -1)*((b, a) in inc(t2))) / (3*d)
                return v

            for t, val in zip(paths, actual, strict=True):
                expected = sum(x*entry(t, u) for x, u in zip(signs, paths, strict=True))
                check(abs(val - expected) < 1e-12, "orientation convention")
            check(sum(x*x for x in actual) <= sum(x*x for x in signs), "face norm")
            doubled = smooth(faces*2, signs*2, unsigned)
            check(all(abs(a-b) < 1e-12 for a, b in zip(actual*2, doubled, strict=True)), "face degree")


def audit(prior, held, out):
    inputs = [Path(__file__).with_name("t16_geometry.py"), prior/"orders.tsv", held/"starts.tsv",
              held/"paid/actions.tsv", held/"paid/orders.tsv", out/"weights.tsv", out/"forecasts.tsv"]
    check([(f.name, digest(f)) for f in inputs] == [(r["file"], r["hash"]) for r in rows(out/"lock.tsv")],
          "sealed input changed")
    old = {(r["start"], r["a"], r["b"]): round(float(r["direct"]), 8) for r in rows(held/"scores.tsv")}
    for r in rows(out/"forecasts.tsv"):
        baseline = old.pop((r["start"], r["a"], r["b"]))
        check(abs(baseline-float(r["direct"])) < 2e-8, "wrong control model")
    check(not old, "missing control")
    fixed = {(r["start"], r["a"], r["b"]) for r in rows(held/"decisions.tsv") if r["policy"] == "direct"}
    got = {(r["start"], r["a"], r["b"]) for r in rows(out/"decisions.tsv") if r["arm"] == "direct"}
    check(fixed == got, "direct disagreement")
    by_arm = defaultdict(list)
    for r in rows(out/"decisions.tsv"):
        by_arm[r["arm"]].append(r)
    detail = []
    for arm, tests in by_arm.items():
        by_seed = defaultdict(list)
        for t in tests:
            by_seed[t["start"].split("-")[0]].append(t)
        for seed, chunk in by_seed.items():
            pos = [t for t in chunk if int(t["best"])]
            auc = [float(t["auc"]) for t in pos if t["auc"] != "-"]
            detail.append([arm, seed, len(chunk), len(pos), sum(int(t["gain"]) > 0 for t in pos),
                           sum(int(t["regret"]) for t in pos), sum(int(t["changed"]) for t in pos),
                           round(fmean(auc), 6) if auc else "-"])
    table(out/"lineages.tsv", "arm seed starts chances hit regret changed auc", detail)
    print("operator checks and all held direct predictions verified")


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    for name in ("prior", "held", "out"):
        cli.add_argument(name, type=Path)
    args = cli.parse_args()
    operator()
    audit(args.prior, args.held, args.out)
