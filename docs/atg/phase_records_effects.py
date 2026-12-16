"""Measure point coverage and separation margins of independently replayed recipes."""

from fractions import Fraction as Q

import response_proof
from adapt_separate_trial import mix
from phase_records import DIRECTED, RESTORED, point_file, require


def decode(raw):
    head, *rows = raw.decode().splitlines()
    tag, n, d = head.split()
    points = [list(map(int, r.split())) for r in rows]
    require(
        tag == "POINTS1"
        and int(n) == len(points)
        and all(int(d) == len(p) for p in points),
        "point dimensions",
    )
    return points


def retained(path, audit):
    """Include every retained shape, even if it is only a cut ingredient.

    Mixed cuts may have occurrence coefficients that a site projection
    cannot evaluate. Include cuts only when all ingredients are shapes.
    """
    debits = {
        i: h
        for i, _, _, h, _ in (
            map(int, term.split("/")) for term in audit["q_details"].split(",") if term
        )
    }
    primitives = {}
    rows = {}
    mixed = 0
    with path.open() as stream:
        for line in stream:
            if not line.startswith("topology_certify_hybrid S "):
                continue
            r = dict(t.split("=", 1) for t in line.split()[2:])
            kind = r["kind"]
            if kind not in ("q", "g"):
                continue
            i, index = int(r["ordinal"]), int(r["index"])
            terms = [tuple(map(int, t.split(":"))) for t in r["terms"].split(",")]
            if kind == "q":
                rows[i] = primitives[i] = (dict(terms[index:]), debits[i])
            elif all(j in primitives for j, _ in terms):
                rows[i] = response_proof.combine(index, terms, primitives)
            elif any(j in primitives for j, _ in terms):
                mixed += 1
    require(
        len(primitives) == len(debits) == audit["q"]
        and len(rows) - len(primitives) + mixed == audit["q_cuts"],
        "missing shapes",
    )
    return rows, mixed


def gaps(rows, points):
    return [
        [
            Q(rhs - sum(w * p[i - 1] for i, w in a.items()), max(a.values()))
            for p in points
        ]
        for a, rhs in rows.values()
    ]


def covered(values):
    return sum(max(col) > 0 for col in zip(*values, strict=True)) if values else 0


def evaluate(rows, train, held, restored):
    g = gaps(rows, train)
    h = gaps(rows, held)
    r = gaps(rows, restored)
    summary = {
        "eligible": len(rows),
        "training_covered": covered(g),
        "held_covered": covered(h),
        "restored_covered": covered(r),
        "trained_margin": None,
        "held_margin": None,
        "restored_margin": None,
        "bundle_size": 0,
    }
    if not g:
        return summary, {}
    game = mix(g)
    w = [(i, Q(v)) for i, v in game["row_weights"]]

    def worst(matrix):
        return min(sum(v * matrix[i][j] for i, v in w) for j in range(len(matrix[0])))

    summary.update(
        trained_margin=game["lower"],
        held_margin=str(worst(h)),
        restored_margin=str(worst(r)),
        bundle_size=len(w),
    )
    return summary, {"row_ordinals": list(rows), **game}


def effects(study, trial, audit):
    case = trial["case"]
    path = study / trial["phase"] / trial["mode"] / case / "proof.txt"
    rows, mixed = retained(path, audit) if audit else ({}, 0)
    train = decode(point_file(study, case, DIRECTED))
    held = decode(point_file(study, case, "held"))
    restored = decode(point_file(study, case, RESTORED))
    stats, game = evaluate(rows, train, held, restored)
    return {
        "case": case,
        "phase": trial["phase"],
        "mode": trial["mode"],
        "lower": trial["lower"],
        "omitted_mixed_cuts": mixed,
        **stats,
    }, game
