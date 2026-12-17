"""Price connectivity before ranking either added position in a projection."""

import itertools
import json
from pathlib import Path
from time import monotonic

import numpy as np
from active_parity_project import incidence
from alternatives_cover import chart, packed
from cursors_growth import base_cli, finish, panel, state
from preserve_growth_frontier import representative, sparse


def prices(q, raw, keys, single):
    r = sparse(q / "prices.so", raw, keys)
    matrix = incidence(keys, raw.shape[0])
    base = matrix @ single
    simple = r[:, 0] - 1 - base
    contact = simple + np.maximum(r[:, 2], r[:, 3])
    final = contact.copy()
    ids = np.flatnonzero((r[:, 1] >= 3) & (r[:, 1] <= 8) & (final < simple + 11))
    work = caps = 0
    if len(ids):
        out = chart(
            q / "chart.so",
            raw,
            packed([keys[i] for i in ids]),
            np.full(len(ids), 10),
            visits=30000,
            arity=8,
        )
        if not np.array_equal(out[:, :2], r[ids, :2]):
            raise ValueError("component count disagreement")
        final[ids] = np.maximum(contact[ids], simple[ids] + out[:, 2])
        work = int(out[:, 4].sum())
        caps = int(out[:, 3].sum())
    return (
        matrix,
        simple,
        contact,
        final,
        (len(keys), len(ids), work, caps, int((final > contact).sum())),
    )


def sample(s, pts, anchors, trials, rng):
    # Draw near supports from known network wins, LP support and the tight
    # surfaces of survivors. Reuse identical seed and noise for every arm.
    paid = [
        s.keys[i] for i in s.act[s.y > 1.0e-9] if i in s.keys and len(s.keys[i]) >= 8
    ]
    tight = np.flatnonzero(
        (s.A @ pts[0] == s.B) & (np.diff(s.A.indptr) >= 12) & (s.A @ s.x < s.B + 0.9)
    )
    tight = [
        s.keys[i]
        for i in rng.choice(tight, min(len(tight), 4096), replace=False)
        if i in s.keys
    ]
    seen = set()
    for i in range(trials):
        options = [anchors or paid, paid, tight][i % 3]
        for j in range(10):
            row = options[int(rng.integers(len(options)))]
            n = int(rng.choice([2, 2, 2, 1, 0, 3]))
            core = tuple(
                sorted(
                    rng.choice(
                        row, min(30, max(2, len(row) - n)), replace=False
                    ).tolist()
                )
            )
            if core not in seen:
                seen.add(core)
                yield core
                break


def arm_scores(plain, metric, att, prices, alpha, noise):
    adj = noise - (1 - alpha) * prices[:, 0] - alpha * prices[:, 1]
    return {
        "diversity": plain + adj,
        "contact": metric + adj,
        "attachment": att + adj,
        "shuffle": noise,
    }


def run(a):
    s = state(a)
    pts = panel(s, a.points)
    rng = np.random.default_rng(a.seed)
    anchors = [tuple(r) for src in a.anchors for r, _ in json.loads(src.read_text())]
    choices = representative(s, s.x)
    seeds = list(sample(s, pts, anchors, a.trials, rng))
    old = {key: s.B[i] for i, key in s.keys.items()}
    new = {}
    costs = np.vstack([s.x, pts])[:, :667]
    arms = {}
    log = []
    total = np.zeros(5, dtype=np.int64)
    t = monotonic()
    for k, core in enumerate(seeds):
        selected = [i for i in choices if i not in core]
        keys = [
            tuple(sorted((*core, i, j))) for i, j in itertools.combinations(selected, 2)
        ]
        matrix, simple, contact, final, counts = prices(s.q, s.raw, keys, s.single)
        total += counts
        paid = matrix @ costs.T
        gap = final[:, None] - paid
        focus = int(rng.integers(len(pts)))
        alpha = [0.0, 0.75, 0.9, 0.42][k % 4]
        noise = rng.uniform(0.0, a.noise, len(keys))
        scores = arm_scores(
            simple, contact, final, paid[:, [0, focus + 1]], alpha, noise
        )
        fresh = np.array(
            [old.get(row, 0) < v for row, v in zip(keys, final, strict=True)]
        )
        hit = fresh & (np.max(gap, axis=1) > 1.0e-6)
        for i in np.flatnonzero(hit):
            new[keys[i]] = int(final[i])
        record = {
            "core": core,
            "focus": focus,
            "alpha": alpha,
            "fresh": int(fresh.sum()),
            "hits": int(hit.sum()),
            "arms": {},
        }
        valid = np.flatnonzero(fresh)
        for name, value in scores.items():
            kept = valid[np.argsort(-value[valid], kind="stable")[: a.keep]]
            picks = arms.setdefault(name, {})
            for i in kept:
                picks[keys[i]] = int(final[i])
            record["arms"][name] = [
                int(hit[kept].sum()),
                int(np.any(gap[kept, 1:] > 0, axis=0).sum()),
                float(max(gap[kept, 0], default=0.0)),
            ]
        log.append(record)
        if k % 10 == 0 or k == len(seeds) - 1:
            print(
                "priced",
                k + 1,
                list(map(int, total)),
                len(new),
                round(monotonic() - t, 3),
                flush=True,
            )
    (s.q / f"{a.name}-log.json").write_text(json.dumps(log))
    for name, pool in arms.items():
        dest = s.q / f"{a.name}-{name}.json"
        dest.write_text(json.dumps(list(pool.items())))
        keys = list(pool)
        margins = (
            np.array(list(pool.values()))[:, None] - incidence(keys, 667) @ costs.T
        )
        print(
            "arm",
            name,
            len(pool),
            int(np.sum(margins[:, 0] > 1.0e-6)),
            int(np.sum(np.max(margins[:, 1:], axis=1) > 0)),
            int(np.sum(np.max(margins[:, 1:], axis=0) > 0)),
            flush=True,
        )
    # A parity ingredient may need independent rounding if its debit is
    # strengthened. Use only lifts outside existing cuts here.
    forbidden = {s.keys[i] for cut in s.cuts for i in cut if i in s.keys}
    keep = {key: v for key, v in new.items() if key not in forbidden}
    print("strict", len(new), len(keep), flush=True)
    finish(s, a, pts, keep, new)


if __name__ == "__main__":
    cli = base_cli(__doc__)
    cli.add_argument("--trials", type=int, default=90)
    cli.add_argument("--keep", type=int, default=32)
    cli.add_argument("--seed", type=int, default=561)
    cli.add_argument("--noise", type=float, default=0.55)
    cli.add_argument("--anchors", type=Path, nargs="*", default=[])
    run(cli.parse_args())
