"""T17 prospective acquisition and four-arm randomized-code intervention."""

from argparse import ArgumentParser
from collections import defaultdict
from pathlib import Path
from random import Random

from a15_founder import Experiment, check, named, nodes, parse, proper, table, tags
from a15_founder_native import digest, read
from a15_founder_starts import impose
from t16_founder_fit import TRAIN
from t17_founder_acquire import PIN

PRIOR = "larch3-A16-B16.MlbTX4vQ/founder"
PROTOCOL = "da6dd0f1e2cdded4069d7f75776f127a261362e2e9c763ee5bbee950ca77c987"
FIT = "7eb82780349bc639cb88708909714aa192011d637791a371fd8f26d1d422de30"
FOLDERS = ("natural", "slot0", "slot1", "slot2", "slot3")
ARMS = ("base", "insert", "local", "remote")


def assignments(folder, filenames):
    return "".join(f"{digest(folder / f)}  {f}\n" for f in filenames)


def lock(folder):
    files = ("seeds.txt", "protocol.txt", "parent-history.tsv", "warm-parent-history.tsv",
             "assignment.tsv", "backgrounds.tsv", *(name + "/starts.tsv" for name in FOLDERS))
    return assignments(folder, files)


def motif(e):
    def mask(*names):
        return sum(1 << e.names.index(n) for n in names)
    a = mask("JF304925", "JF304936", "JQ715677"), mask("KC443586")
    b = mask("OK349188"), mask("KC443520")
    c = mask("OK349199"), mask("OK349188")
    return (a, b, c), b[1], mask("KC443652", "KX655516", "OK349188", "OK349199")


def matched(e, t):
    """Match score, box, priority count and source tip before menu pricing."""
    _, tip, four = motif(e)
    ref = proper(t)
    answer = {"base": (t, 0, 0, 0)}
    if four not in ref or (tip | four) in ref:
        return answer, "missing-four" if four not in ref else "already-present", 0
    target = e.score(t), e.labels(ref)
    undo, = [x.mask ^ tip for x in nodes(t) if x.left and tip in (x.left.mask, x.right.mask)]
    candidates = {}
    for q in nodes(t):
        m = q.mask
        if m & tip:
            continue
        s = e.move(t, (tip, m))
        if not s or e.score(s) != target[0]:
            continue
        new = proper(s)
        if e.labels(new) == target[1]:
            back = e.move(s, (tip, undo))
            if back is not None and back.key == t.key:
                # Insertion below a child can create the same five-tip
                # clade with a different split. Preserve that placebo.
                check(((tip | four) in new and four in new) == (m == four), "five-tip split")
                candidates[m] = (s, m, undo, len(ref - new))
    available = len(candidates)
    if four not in candidates:
        return answer, "no-neutral-insertion", len(candidates)
    answer["insert"] = candidates.pop(four)
    distance = answer["insert"][3]

    def error(m):
        return abs(candidates[m][3] - distance)

    if candidates:
        m = min(candidates, key=lambda x: ((x ^ four).bit_count(), error(x), x))
        answer["local"] = candidates.pop(m)
    remote = [m for m in candidates if not m & four]
    if remote:
        m = min(remote, key=lambda x: (error(x), abs(x.bit_count() - 4), x))
        answer["remote"] = candidates[m]
    return answer, "complete" if len(answer) == 4 else "missing-control", available


def main(root, out):
    protocol = out / "protocol.txt"
    if not protocol.exists():
        protocol.write_bytes(Path(__file__).with_name("t17_founder_protocol.txt").read_bytes())
    fit = root / PRIOR / "weights.json"
    check((digest(out / "seeds.txt"), digest(protocol), digest(fit)) == (PIN, PROTOCOL, FIT), "pins")
    e = Experiment(root)
    previous = {r["key"] for src in (TRAIN, PRIOR) for r in read(root / src / "starts.tsv")}
    previous.update(e.read(parse(r["clades"])).key.hex() for r in read(root / PRIOR / "bridge-changes.tsv"))
    seen = set()
    rows, verify = defaultdict(list), defaultdict(set)
    mapping, backgrounds = [], []
    parents = defaultdict(lambda: defaultdict(list))
    for p in ("", "warm-"):
        for r in read(out / (p + "parent-history.tsv")):
            check(digest(out / r["path"]) == r["sha256"], "parent binary changed")
            parents[r["lineage"]][r["phase"]].append(r)
    check([int(n[:5]) for n in parents] == list(range(33101, 33137)), "lineages")
    _, tip, four = motif(e)

    def store(folder, label, name, stage, tree):
        topo = proper(tree)
        key = tree.key.hex()
        check(key not in seen and key not in previous, "duplicate topology")
        seen.add(key)
        price = e.score(tree)
        verify[price].add(topo)
        b, k = e.labels(topo)
        rows[folder].append([label, name, f"{b}-{k}", stage, 0, price, b, k, 0, key, tags(topo)])

    for parent, paths in parents.items():
        seed = int(parent[:5])
        de_novo = seed <= 33118
        scans = paths["tbr"]
        check([int(s["step"]) for s in scans] == list(range(len(scans))), "TBR order")
        n = len(scans) - 1
        check(not n or scans[-1]["key"] == scans[-2]["key"], "flat terminal")
        anchor = e.read(parse(scans[-1]["clades"]))
        selected = [("terminal", scans[-1])]
        if de_novo:
            check(n >= 6, "short TBR")
            selected.extend([("entry", paths["entry"][0]), ("direct", paths["direct"][0]),
                             ("early", scans[0]), ("mid", scans[(n - 1) // 2]),
                             ("five", scans[n - 6]), ("one", scans[n - 2])])
        local_keys = set()
        for stage, r in selected:
            if r["key"] in local_keys:
                continue
            t = e.read(parse(r["clades"]))
            check(e.score(t) == int(r["score"]) and t.key.hex() == r["key"], "parent price")
            local_keys.add(r["key"])
            store("natural", parent, f"{parent}-{stage}", stage, t)
        base, move = impose(e, anchor, 22)
        strata = "de-novo" if de_novo else "warm"
        cases, reason, active = matched(e, base)
        backgrounds.append([parent, strata, e.score(anchor), len(move), e.score(base), *e.labels(proper(base)),
                            active, len(cases), reason, ",".join(f"{a:x}/{b:x}" for a, b in move) or "-"])
        slots = list(FOLDERS[1:])
        rng = Random(seed + 74391)
        rng.shuffle(slots)
        opaque = f"{rng.getrandbits(64):016x}-hidden"
        for arm, folder in zip(ARMS, slots, strict=True):
            if arm not in cases:
                continue
            s, dest, undo, distance = cases[arm]
            store(folder, opaque, opaque, "blind", s)
            mapping.append([folder, opaque, parent, strata, arm, f"{tip:x}", f"{dest:x}", f"{undo:x}",
                            dest.bit_count(), int(bool(dest & four)), distance, s.key.hex()])
    e.verify(verify)
    table(out / "backgrounds.tsv", "lineage stratum anchor moves base box eight choices arms status generation",
          backgrounds)
    table(out / "assignment.tsv", "folder start lineage stratum arm tip target inverse cardinality overlap "
          "distance key", mapping)
    table(out / "start-cost.tsv", "metric count", sorted(e.work.items()))
    for folder in FOLDERS:
        path = out / folder
        path.mkdir(exist_ok=True)
        check(rows[folder], "empty panel")
        table(path / "starts.tsv", "lineage start group radius rep score box eight distance key clades",
              sorted(rows[folder]))
        (path / "weights.json").write_bytes(fit.read_bytes())
        (path / "precommit.txt").write_bytes(protocol.read_bytes())
    (out / "assignment.sha256").write_text(lock(out))


if __name__ == "__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("root", type=Path)
    p.add_argument("out", type=Path)
    a = p.parse_args()
    main(a.root, a.out)
