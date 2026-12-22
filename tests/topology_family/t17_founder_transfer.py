"""Lock transfer predictions from the direct named clades only."""

from argparse import ArgumentParser
from pathlib import Path

from a15_founder import Experiment, check, parse, table
from a15_founder_native import digest
from t17_founder_starts import assignments

PROTOCOL = "c2f6fc67444450e1022ffe039fdb5030ec32113256ef6afd745f103ebdf5f1af"
FILES = ("transfer.txt", "predictions.tsv")


def actions(e):
    def mask(*names):
        return sum(1 << e.names.index(n) for n in names)

    x = mask("KF938752"), mask("KY634854")
    y = mask("KF938752", "KY634854", "KC443366"), mask("AB796463", "AB975983", "LC465295")
    return x, y


def direct(history):
    with history.open() as stream:
        check(stream.readline().split() == "lineage phase step path work sha256 score key clades".split(),
              "history header")
        for r in stream:
            name, phase, data = r.rstrip().split("\t", 2)
            if phase == "direct":
                _, key, clades = data.rsplit("\t", 2)
                yield name, key, parse(clades)


def freeze(source, parent, out):
    out.mkdir(exist_ok=True, parents=True)
    spec = out / "transfer.txt"
    if not spec.exists():
        spec.write_bytes(Path(__file__).with_name("t17_founder_transfer.txt").read_bytes())
    check(not (out / "predictions.tsv").exists() and digest(spec) == PROTOCOL, "protocol or stale output")
    e = Experiment(source)
    rows = []
    for name, key, clades in direct(parent / "parent-history.tsv"):
        available = clades | e.tips.keys()
        x, y = [int(a in available and b in available and (a | b) not in available) for a, b in actions(e)]
        rows.append([name, key, x, y, x * y])
    check(sorted(r[0] for r in rows) == [f"{i}-de-novo" for i in range(33201, 33219)], "lineage coverage")
    table(out / "predictions.tsv", "lineage direct_key legal_x legal_y predict", sorted(rows))
    (out / "sealed.sha256").write_text(assignments(out, FILES))


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("source", type=Path)
    p.add_argument("parent", type=Path)
    p.add_argument("out", type=Path)
    a = p.parse_args()
    freeze(a.source, a.parent, a.out)
