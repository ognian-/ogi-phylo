"""Seal pilot-only cubic nominations first, then draw and reveal unseen columns."""

import argparse
import hashlib
import json
import random
import secrets
import subprocess
import sys
from itertools import combinations, product
from pathlib import Path
from time import process_time_ns

import numpy as np

ROOT = Path(__file__).resolve().parents[2]
TOOLS = ROOT / "tests" / "topology_certify"
sys.path.insert(0, str(TOOLS))
from repl import binary_shapes, load_fixture, score_tree, sparse_rows
from replay import native, parse_tree

COHORTS = ("free", "grouped", "shift")
OWNERS = 96
S, P, H = 10, 10, 44
NAMES = tuple(f"t{i:02}" for i in range(12))
BUDGETS = (1, 4, 8)
SEED = "d2-named-roles-v1"
ART = ROOT.parent / "ogi-phylo-results" / "atg-bundles.HFoqQ48S"
DEPENDENCIES = [Path(__file__), TOOLS / "repl.py", TOOLS / "replay.py",
                ROOT / "tests/topology_bound/repl.py", ROOT / "tools/generate_workloads.py"]
RANK = 3


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def encode(obj):
    return json.dumps(obj, sort_keys=True, separators=(",", ":"), allow_nan=False) + "\n"


def owner_random(key, purpose, salt=SEED):
    return random.Random(f"{key}/{purpose}/{salt}")


# The exterior joins four distinct covers. Each interior joins its three
# tips. A mark chooses one complete local resolution, exactly once.
EXTERIOR = list(binary_shapes(tuple(range(4))))
OPTIONS = (15, 3, 3, 3, 3)
CONTACTS = [(i, j) for i, size in enumerate(OPTIONS) for j in range(1, size)]
ACTIONS = sorted((tuple(CONTACTS.index((i, j)) for i, j in enumerate(opts) if j)
                  for opts in product(*(range(n) for n in OPTIONS)) if sum(map(bool, opts)) <= 3),
                 key=lambda row: (len(row), row))
TRIPLES = [a for a in ACTIONS if len(a) == 3]
ACTION_ID = {a: i for i, a in enumerate(ACTIONS)}
assert [sum(len(t) == d for t in ACTIONS) for d in range(4)] == [1, 22, 136, 368]
SUBSETS = np.asarray([[ACTION_ID[s] for k in range(3) for s in combinations(t, k)] for t in TRIPLES])
TRI = np.asarray(TRIPLES)
PAIR_ID = {p: i for i, p in enumerate(combinations(range(len(CONTACTS)), 2))}
ROW = np.asarray([[PAIR_ID[tuple(v for v in t if v != k)] for k in t] for t in TRIPLES])


def replace(tree, leaves):
    if isinstance(tree, tuple):
        return tuple(replace(child, leaves) for child in tree)
    return leaves[tree]


def covers(key):
    ranks = list(range(12))
    owner_random(key, "ranks").shuffle(ranks)
    return tuple(tuple(ranks[i:i + 3]) for i in range(0, 12, 3))


def language(groups):
    interiors = [list(binary_shapes(g)) for g in groups]
    trees = []
    for actions in ACTIONS:
        choices = [0] * 5
        for c in actions:
            role, option = CONTACTS[c]
            assert not choices[role]
            choices[role] = option
        nodes = [menu[i] for menu, i in zip(interiors, choices[1:], strict=True)]
        trees.append(replace(EXTERIOR[choices[0]], nodes))
    assert len({tuple(sorted(clades(t))) for t in trees}) == len(ACTIONS)
    return trees


def clades(tree):
    if isinstance(tree, int):
        return [1 << tree]
    left, right = map(clades, tree)
    assert not left[-1] & right[-1]
    return left + right + [left[-1] | right[-1]]


def shape(tree, anchors):
    a, b, c = (1 << rank for rank in anchors)
    pairs = (a | b, a | c, b | c)
    found = {mask & (a | b | c) for mask in clades(tree)}.intersection(pairs)
    assert len(found) == 1
    return pairs.index(found.pop())


def latent(key, groups, clustered, salt=SEED):
    # Randomly coalesce two subtrees, without drawing a target from the
    # grammar. One stratum gives a 6:1 preference to same-group merges.
    rng = owner_random(key, "genealogy", salt)
    forest = [1 << i for i in range(12)]
    local = [sum(1 << i for i in group) for group in groups]
    cuts = []
    while len(forest) > 2:
        pairs = list(combinations(forest, 2))
        weights = [6 if clustered and any(not ((a | b) & ~g) for g in local) else 1
                   for a, b in pairs]
        a, b = rng.choices(pairs, weights)[0]
        forest.remove(a)
        forest.remove(b)
        cuts.append(a | b)
        forest.append(a | b)
    return cuts


def draw(cuts, rng, count, exclude=()):
    # Binary nonreference masks. Each column perturbs an internal cut
    # at zero, one or two tips. Never repeat an original across panels.
    selected = []
    used = set(exclude)
    for _ in range(10000):
        mask = rng.choice(cuts)
        for i in rng.sample(range(12), rng.choice((0, 1, 1, 2))):
            mask ^= 1 << i
        if mask.bit_count() < 2 or mask == 4095 or mask in used:
            continue
        selected.append(mask)
        used.add(mask)
        if len(selected) == count:
            return tuple(selected)
    raise RuntimeError("exhausted unique mask sampler")


def observations(columns):
    return {name: bytes(b"AC"[(m >> i) & 1] for m in columns) for i, name in enumerate(NAMES)}


def fitch(trees, columns):
    # Lanes represent originals. A change at a binary join makes both
    # states available. The final zero state is fixed by the reference.
    active = (1 << len(columns)) - 1
    tips = []
    for i in range(12):
        one = sum(((m >> i) & 1) << j for j, m in enumerate(columns))
        tips.append((active ^ one, one, 0))

    def visit(t):
        if isinstance(t, int):
            return tips[t]
        l0, l1, left = visit(t[0])
        r0, r1, right = visit(t[1])
        zero, one = l0 & r0, l1 & r1
        change = active ^ (zero | one)
        return zero | change, one | change, left + right + change.bit_count()

    return np.asarray([cost + (active ^ zero).bit_count() for zero, _, cost in map(visit, trees)])


def literal(path, tree, columns, cost):
    word = b"A" * len(columns)
    tips = observations(columns)
    named = replace(tree, NAMES)
    assert score_tree(named, tips, word)[0] == cost
    load_fixture(path, word, tips, [named])
    parsed = native(path)
    observed, _, _, total, _ = parse_tree(parsed, literal=True)
    assert total == cost and parsed.reference == word
    assert observed == sparse_rows(word, tips)
    return digest(path)


def proof(folder, tree, columns, cost, producer, cli):
    source, receipt = folder / "source.pb", folder / "proof.txt"
    file_hash = literal(source, tree, columns, cost)
    try:
        work, peak = map(int, subprocess.check_output(
            [producer, source, receipt], timeout=30, text=True).split())
        check = json.loads(subprocess.check_output(
            [cli, "joint", "--verify-g4", folder, "100000000", "268435456", "30000"],
            timeout=30, text=True))
    except subprocess.CalledProcessError:
        # A failed proof cannot become an unreported shape-free fallback.
        raise RuntimeError(f"native G4 failed at {folder}") from None
    lines = receipt.read_text().splitlines()
    assert lines[:4] == ["LARCH3-G4-1 shape", file_hash,
                         check["observations_sha256"], check["reference_sha256"]]
    a, b, c, blocks = map(int, lines[4].split())
    base, independent, x, y, z, lower, preferred = map(int, lines[5].split())
    assert check["lower_bound"] == lower == min(x, y, z)
    assert check["upper_bound"] is None and check["method"] == "shape"
    return dict(anchors=[a, b, c], cells=[x, y, z], preferred=preferred, blocks=blocks,
                singleton=base, independent=independent, lower=lower, receipt=digest(receipt),
                proof_source=file_hash, work=work, peak=peak, replay=check["work"])


def spectral(weights):
    # Flatten the symmetric cubic without repeated indices. Average all
    # three readings of a legal triple after projection. Keep every vector
    # in a tied boundary eigenspace so the score is basis independent.
    m = np.zeros((len(PAIR_ID), len(CONTACTS)))
    m[ROW, TRI] = weights[:, None]
    assert np.array_equal(m[ROW, TRI].sum(axis=1), weights * 3)
    if not np.any(weights):
        return np.zeros(len(weights)), 0
    values, vectors = np.linalg.eigh(m.T @ m)
    cutoff = values[-RANK]
    keep = values >= cutoff - 1e-10 * values[-1]
    v = vectors[:, keep]
    scores = ((m @ v) @ v.T)[ROW, TRI].mean(axis=1)
    return scores, int(keep.sum())


def signed(gain):
    # g_ijk estimated by the order-two expansion about the founder.
    return gain[SUBSETS[:, 4:]].sum(axis=1) - gain[SUBSETS[:, 1:4]].sum(axis=1)


def nominate(key, s, p, proof_row, shapes):
    benefit = s[0] - s
    visible = benefit + (p[0] - p)
    w = np.maximum(benefit[-len(TRIPLES):], 0)
    w_all = np.maximum(visible[-len(TRIPLES):], 0)
    h = shapes[-len(TRIPLES):]
    floor = np.asarray(proof_row["cells"])
    channels = (h[:, None] == np.arange(3)[None, :]) * w[:, None]
    assert np.array_equal(channels.sum(axis=1), w)
    weights = np.exp2(-(floor - floor.min()) / 2)
    ties = list(range(len(TRIPLES)))
    owner_random(key, "ties").shuffle(ties)
    tie = np.asarray(ties)
    result, ranks = {}, {}

    def add(name, scores):
        assert np.isfinite(scores).all()
        order = np.lexsort((tie, -np.round(scores, 9)))
        result[name] = order[:max(BUDGETS)].tolist()

    def pair(name, weights):
        add("direct" + name, weights)
        estimates, ranks[name or "base"] = spectral(weights)
        add("svd" + name, estimates)

    add("random", np.zeros_like(w))
    # Extra matched controls separate degree, loss ordering, and the
    # extra information in the proof columns from a change of decoder.
    mass = np.bincount(TRI.ravel(), weights=np.repeat(w, 3), minlength=len(CONTACTS))
    add("degree", mass[TRI].sum(axis=1))
    add("signed", signed(benefit))
    add("pilot", benefit[-len(TRIPLES):])
    add("proof", weights[h])
    pair("", w)
    for offset in range(3):
        factor = weights[(np.arange(3) + offset) % 3]
        if np.any(w):
            factor /= factor[h[w > 0]].max()
        pair(("_shape", "_shift1", "_shift2")[offset], channels @ factor)
    pair("_visible", w_all)
    add("signed_visible", signed(visible))
    add("pilot_visible", visible[-len(TRIPLES):])
    informative = len(set(floor[h[w > 0]].tolist())) > 1
    return dict(lists=result, rank=ranks, positive=int((w > 0).sum()),
                shapes=np.bincount(h, minlength=3).tolist(),
                support=np.bincount(h[w > 0], minlength=3).tolist(), informative=informative,
                pilot=s.tolist(), proof_cost=p.tolist())


def families():
    for cohort in COHORTS:
        for index in range(OWNERS):
            yield cohort, f"{cohort}-{index:03}"


def design(producer, cli):
    return dict(protocol=SEED, sources={str(p.relative_to(ROOT)): digest(p) for p in DEPENDENCIES},
                producer=digest(producer), verifier=digest(cli), numpy=np.__version__, python=sys.version,
                owner_count=OWNERS, strata=COHORTS, pilot=S, proof=P, hidden=H,
                budgets=BUDGETS, rank=RANK, primary="best unseen-only score reduction at four",
                primary_groups=["free", "grouped"], proper_subsets="score separately after sealing",
                inference="paired mean, 5000 stratified owner bootstrap draws, 95% percentile interval",
                primary_tests=["svd_shape minus svd", "svd_shape minus mean(svd_shift1,svd_shift2)"],
                superiority=["svd_shape minus direct_shape", "svd_shape minus pilot_visible"],
                tie="owner-specific common random order, round to 1e-9", contacts=CONTACTS,
                action_sets=ACTIONS)


def seal(out, producer, cli):
    out.mkdir(parents=True, exist_ok=False)
    plan = out / "plan.json"
    plan.write_text(encode(design(producer, cli)))
    offers = out / "offers.jsonl"
    with offers.open("x") as stream:
        for cohort, key in families():
            groups = covers(key)
            cuts = latent(key, groups, cohort == "grouped")
            columns = draw(cuts, owner_random(key, "visible"), S + P)
            trees = language(groups)
            started = process_time_ns()
            s = fitch(trees, columns[:S])
            p = fitch(trees, columns[S:])
            price_ns = process_time_ns() - started
            folder = out / "proofs" / key
            folder.mkdir(parents=True)
            record = proof(folder, trees[0], columns[S:], p[0], producer, cli)
            shapes = np.asarray([shape(t, record["anchors"]) for t in trees])
            assert np.all(p >= np.asarray(record["cells"])[shapes])
            started = process_time_ns()
            proposals = nominate(key, s, p, record, shapes)
            proposals["nomination_ns"] = process_time_ns() - started
            stream.write(encode(dict(cohort=cohort, key=key, groups=groups, columns=columns,
                                     g4=record, pricing_ns=price_ns, **proposals)))
    stamp = dict(plan=digest(plan), offers=digest(offers))
    (out / "SEALED.json").write_text(encode(stamp))
    print("sealed", len(COHORTS) * OWNERS, stamp)


def reveal(out, seed):
    stage = out / "SEALED.json"
    stamp = json.loads(stage.read_text())
    offers = out / "offers.jsonl"
    plan = json.loads((out / "plan.json").read_text())
    assert stamp == dict(plan=digest(out / "plan.json"), offers=digest(offers))
    assert all(digest(ROOT / p) == pin for p, pin in plan["sources"].items())
    keyfile = out / "reveal.json"
    if keyfile.exists():
        saved = json.loads(keyfile.read_text())
        assert saved["seal"] == digest(stage) and (not seed or saved["seed"] == seed)
        seed = saved["seed"]
    else:
        seed = seed or secrets.token_hex(24)
        with keyfile.open("x") as f:
            f.write(encode(dict(seed=seed, seal=digest(stage))))
    rows = [json.loads(line) for line in offers.read_text().splitlines()]
    with (out / "grade.jsonl").open("x") as stream:
        for (cohort, key), row in zip(families(), rows, strict=True):
            assert row["key"] == key and row["cohort"] == cohort
            groups = covers(key)
            cuts = latent(key, groups, cohort == "grouped")
            visible = draw(cuts, owner_random(key, "visible"), S + P)
            assert list(visible) == row["columns"]
            if cohort == "shift":
                cuts = latent(key, groups, False, seed)
            unseen = draw(cuts, owner_random(key, "unseen", seed), H, visible)
            columns = visible + unseen
            assert len(set(columns)) == len(columns)
            trees = language(groups)
            started = process_time_ns()
            hidden = fitch(trees, unseen)
            total = fitch(trees, columns)
            price_ns = process_time_ns() - started
            assert np.array_equal(total, hidden + row["pilot"] + row["proof_cost"])
            c = total[-len(TRIPLES):]
            proper = total[SUBSETS].min(axis=1)
            essential = (c < total[0]) & (proper == total[0])
            assert np.all(np.asarray(row["proof_cost"]) >= row["g4"]["lower"])
            # Store a named full-score literal for the aligned policy's
            # four-proposal choice. Independently validate the founder and
            # best exact triple too, without using them to change a slate.
            path = out / "witnesses" / key
            path.mkdir(parents=True)
            paid = row["lists"]["svd_shape"][:4]
            best = min(paid, key=lambda x: c[x])
            winner = 0 if c[best] >= total[0] else best + len(ACTIONS) - len(TRIPLES)
            pin = literal(path / "winner.pb", trees[winner], columns, total[winner])
            tips, reference = observations(columns), b"A" * len(columns)
            for i in [0, int(np.argmin(c)) + len(ACTIONS) - len(TRIPLES)]:
                assert score_tree(replace(trees[i], NAMES), tips, reference)[0] == total[i]
            stream.write(encode(dict(key=key, columns=unseen, total=total.tolist(), hidden=hidden.tolist(),
                                     essential=int(essential.sum()), pricing_ns=price_ns,
                                     aligned4_winner=winner, witness=pin)))
    print("revealed", len(rows), digest(out / "grade.jsonl"))


if __name__ == "__main__":
    if not __debug__:
        raise RuntimeError("Run with assertions enabled")
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("phase", choices=("seal", "reveal"))
    parser.add_argument("folder", type=Path)
    parser.add_argument("--producer", type=Path, default=ART / "shape/bin/shape-probe")
    parser.add_argument("--larch3", type=Path, default=ART / "larch3-primary")
    parser.add_argument("--seed", help="repeat a previous reveal using its saved key")
    args = parser.parse_args()
    if args.phase == "seal":
        seal(args.folder, args.producer, args.larch3)
    else:
        reveal(args.folder, args.seed)
