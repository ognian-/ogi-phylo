# One-port Native grammar experiment

Build `larch3-grammar-experiment`. It consumes an ordinary Native DAG and a
verified whole-tree witness with identical reference and named observations:

```sh
larch3-grammar-experiment SOURCE.pb WITNESS.pb REPORT.jsonl --output-prefix OUTPUT
larch3-grammar-experiment SOURCE.pb WITNESS.pb SPR.jsonl --output-prefix SPR --spr-control-only
```

All report/output paths must be fresh. `--expected-score` defaults to 11870;
set it explicitly for another verified input. Input-W Source membership needs
an independent precheck. The caller checks original observations, freshly
assigns/verifies W, and validates Source semantics. It writes every finite
limit, selected exact leaf-name list, actual port and phase outcomes.

Selection is deterministic: proper binary roots with 4..128 leaves, largest
first then runtime ID; require an exact displayed W clade; use the lowest
incoming parent/group port. Every old root alternative at this same port is
eligible for its two three-block family rotations. The bank cap is 16, geometry
tuple cap 256, discovery WORK 100M, cumulative proposal WORK 3.2B and soft scan 30 s.
The bank may contain fewer than 16 proposals. The role-limit sum is finite below
16 GiB; provider peaks include actual growth overlap. Run without arguments to
print the available narrowing options.

The direct mode builds separate ordinary Base/Repair charts. It uses closed
local graphs and the existing typed-profile kernel over the Base chart's full
original descriptors; B excludes local UA closure. A coherent outside query
predicts each new completed score. The minimum with the old whole value covers
parses bypassing the new alternative. Checked additive repair is the reference
at each admitted publication. Caps remain unknown/incomplete and do not refill
allowances. The SPR mode uses the same loaded/reassigned W and selected clade;
its finite allowance partitions search and whole publication.

`.family.pb` contains all admitted direct productions and all old parses.
`.context.pb` is the best priced *new response*, materialized to check its
attained score; it can be worse than the retained incumbent. `.spr.pb` is the
checked bounded context-search endpoint. Read completion, exactness and
whole-verification flags alongside scores; an incomplete value is not a
certificate. The caller does not install a new ordinary optimizer default.

Reports use one unique string `kind` tag per row. Important tags are `port`,
`query`, `comparison`, `summary`, `spr_control`, `spr_start` and `retirement`.
`spr_start.start_kind` is the numeric restart type, distinct from the row tag.
Compare exact/complete flags before consuming scores, and check
`retirement.all_owned_roles_retired` when automating an invocation.

Count local extraction, basis preparation, profile solves, outside preparation,
queries, map/repair, copies, ownership coexistence and selected verification.
The direct measurement deliberately pays for both pricing methods; its total
is not a standalone outside-only timing. Numeric WORK is not CPU time.

[Direction and actual d1 result](../GRAMMAR-NATIVE-SEARCH-DIRECTION.md).
