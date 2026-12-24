"""Validate the T31 rank stream and reuse the T30 accounting conventions."""
from hashlib import sha256
from random import Random
from unittest.mock import patch

from a15_founder import check, proper, tags
from t24_predict import distribution
from t30_founder_states import STATE, GRANT, LANE, NAMES
import t30_founder_states as base
from t31_founders import token


def audit_draw(e, g, view, lane):
    p, count, sample, cost = distribution(e, view["menu"])
    check((p, count) == (view["price"], view["count"]), "different population")
    name = f"T31/{g}/{lane}/fixed"
    check(name == token(g,lane), "wrong lane")
    rng = Random(int(sha256(name.encode("ascii")).hexdigest(), 16))
    rows, seen = [], set()
    for i in range(1, min(2, count-1)+1):
        while True:
            k = rng.randrange(count)
            if k not in seen:
                seen.add(k)
                cost += e.n*len(e.columns)+(2*e.n-1)*((e.n+63)//64)
                v = sample(k)
                if proper(v) != proper(view["tree"]):
                    break
        check(e.score(v) == p, "wrong sample score")
        rows.append([g, i, k, v.key.hex(), p, cost, tags(proper(v))])
    return rows, cost


def histories(e, out, g, paths, history, results, names):
    # The predecessor reader binds the vote to the rank and literal tree
    # before emitting its cohort-specific address strings. Give every new
    # state, reference and RNG token the T31 namespace on output.
    lengths = {k: len(v) for k,v in results.items()}
    with patch.object(base, 'audit_draw', audit_draw):
        base.histories(e, out, g, paths, history, results, names)
    for k in ('states','grants'):
        for r in results[k][lengths[k]:]:
            for i in (3,4):
                if r[i] != '-':
                    check(r[i].startswith(f'T30/{g}/'), 'foreign address')
                    r[i] = 'T31/'+r[i][4:]
            if k == 'grants':
                check(r[4] == token(g,r[1]), 'wrong draw token')
