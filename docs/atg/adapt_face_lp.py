"""Numerical proposal and separation oracles for the frozen optimal face.

For an old LP with value D, fix c*x<=D and minimize a scalar t subject
to a*x + norm*t >= h for each proposed inequality. Its dual on those
rows is a mixture robust against every old optimum. Only independent
rational checks and native receipts are used to assert endpoints.
"""

import numpy as np
from flow_records import require
from scipy.optimize import linprog
from scipy.sparse import csr_matrix, hstack, vstack


class Face:
    def __init__(self, rows, value):
        self.ids = {}
        self.rows = rows
        self.value = value
        self.a, self.b = self.matrix(rows, True)
        self.c = np.array([int(type(v) is int) for v in self.ids], float)

    def matrix(self, rows, initial=False):
        data, indices, indptr, rhs = [], [], [0], []
        for a, b in rows.values():
            for j, c in a.items():
                indices.append(
                    self.ids.setdefault(j, len(self.ids)) if initial else self.ids[j]
                )
                data.append(-float(c))
            indptr.append(len(data))
            rhs.append(-float(b))
        return csr_matrix(
            (data, indices, indptr), shape=(len(rows), len(self.ids))
        ), np.asarray(rhs)

    def solve(self, rows, price_only=False):
        q, b = self.matrix(rows)
        A = vstack((self.a, q), format="csr")
        rhs = np.r_[self.b, b]
        col = np.max(-q, axis=1).toarray().ravel()
        if price_only:
            A = hstack(
                [A, np.r_[np.zeros(len(self.rows)), -col][:, None]], format="csr"
            )
            A = vstack([A, np.r_[self.c, 0][None, :]], format="csr")
            c = np.r_[np.zeros_like(self.c), 1]
            rhs = np.r_[rhs, float(self.value)]
            bounds = [(0, None)] * len(self.c) + [(None, None)]
        else:
            c, bounds = self.c, (0, None)
        sol = linprog(c, A, rhs, bounds=bounds, method="highs-ds")
        require(sol.success, sol.message)
        point = {
            v: x
            for v, x in zip(self.ids, sol.x[: len(self.ids)], strict=True)
            if x > 1e-10
        }
        if price_only:
            weights = -sol.ineqlin.marginals[len(self.rows) : -1] * col
            require(abs(weights.sum() - 1) < 1e-6, "invalid mixture")
            return (
                sol.fun,
                point,
                {k: w for k, w in zip(rows, weights, strict=True) if w > 1e-10},
            )
        weights = -sol.ineqlin.marginals
        return (
            sol.fun,
            point,
            {
                k: w
                for k, w in zip((*self.rows, *rows), weights, strict=True)
                if w > 1e-10
            },
        )
