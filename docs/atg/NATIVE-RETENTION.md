# Retaining a tied tree to change the next grammar

[Public commands](../../README.public.md#retain-neutral-productions) · [Exhaustive oracle](retention_oracle.md) · [Historical inputs](retention_frozen.md) · [Longitudinal experiment](retention_results.md) · [Earlier temporal steering](NATIVE-TEMPORAL.md)

**All three extensions are opt-in.** The writer can acquire a tree carrying one missing production at no immediate increase in parsimony score. A sequence of such decisions can vary the available productions while preserving the literal incumbent. Across these decisions a temporal sheaf tracks the response of the *same* production to the *same* partner. A separate predictive model ranks which tied donor to submit or chooses to abstain.

The shared index here is one derivation through the grammar. Each cost includes all columns and the fixed reference edge on that derivation. Distinct best-cost derivations can support different future changes. Both the score and the right to construct a tree matter. This is a research use of the shared-index idea. The only lower bounds in the experiments come from the normal global proof verifier.

## 1. An exact-use chart

Let a contact be an adjacency absent from the input union, between a parent slot and a child partition on the required named cover. A literal donor can make that contact historical. Let $M(T)$ be the set of contacts used by a tree. For a sampled panel $P$, price

$$
E(S)=\min_{M(T)=S}\operatorname{TOTAL}(T),\qquad
C(U)=\min_{S\subseteq U} E(S),\qquad B=E(\varnothing).
$$

Here $S,U\subseteq P$ and their cardinalities are bounded by the selected degree, two or three. Every other missing contact stays closed. An unavailable exact support costs infinity. Setting $C(\{a\})=B$ alone would admit candidates whose cheapest use actually raises the score. **Require $E(\{a\})=B$ and reconstruct that exact singleton.** The ordinary strict-improvement path remains available separately.

[Chart changes](../../src/larch3_root_chart.cpp) restrict dominance to identical supports in this mode. This applies both to partial joins and to the final response comparison. The usual conditional Fitch dominance test within a support is unchanged. The [price reducer](../../src/larch3_root_rights.cpp) scans completed root rows, checks the unmarked minimum and takes the subset minimum for optional prices. The [traceback](../../src/larch3_root_frontier.cpp) checks the selected root, physical slots, disjoint supports, leaf coverage, TOTAL and UA. The existing saver reassigns states, checks the resulting tree and publishes it without replacing an earlier file.

For an eligible $a$ compute two kinds of delayed savings. Omit braces in arguments to $C$.

* On a future offer $b$, the marginal saving is $C(b)-C(a,b)$.
* On two offers $b,c$, count $C(b,c)-C(a,b,c)>0$ as hidden only when $C(b)=C(a,b)$ and $C(c)=C(a,c)$. An optimal optional derivation may ignore either offer. These two equalities ensure that a strict hidden saving requires all three contacts.

The reducer keeps sums, maxima and positive counts, with a best hidden partner pair if one exists, otherwise a best single partner. Degree two omits hidden effects. Stored zeros there convey no information about triples. The public trace contains every optional pair in the panel, exact singleton prices and triple summaries. Independent repricing of *all* triples needs the grammar or an oracle.

## 2. Intervene before search

The [selector](../../src/larch3_root_retain.cpp) samples the smallest seeded hash priorities of the [contact identities](../../src/larch3_root_lineage.cpp). The same seed and panel size expose each policy to the same population at a matched fork. The random-order comparator uses a different hash seed. Ties end at the lower local mark. An integer rank selects an eligible candidate *within the current order*. A numerical mark can denote another production on the next call.

| Order | Priority before the local mark |
|---|---|
| `direct` | None. This is the ID control, distinct from learned direct regression and signed root pricing. |
| `random` | Stable seeded order |
| `pair` | Largest pair saving, then pair sum |
| `triple` | Largest hidden saving, then hidden sum, then pair order |
| `temporal` | Fixed signed rule over current evidence, old responses and movement, then triple order |
| `predictive` | Signed model score, then triple order. Abstain at a nonpositive maximum unless an explicit rank is supplied. |

The [controller](../../src/larch3_joint.cpp) attempts a bounded batch before root repair and the next request. Each slot reads the last exact grammar, its chart witness and available donor trees. A changed unmarked score relative to that owner prevents a purported tie from being submitted. Every accepted donor still passes normal intake, single-writer admission and chart repair. Recombination can lower the score below the donor price. A changed owner triggers the normal proof and recovery path. A pending chart has no authority to replace the last commit. No slot is promised after closure, exhaustion, resource stops, a completed search or the round limit.

`--retain-plan '0,1,-'` and `--retain-plan '0,-,-'` compare an intervention at slot two under the same earlier choice. A hold still prices the menu and updates the measurement history. An actual submission additionally pays for exact traceback, checked tree construction, intake and writer work. If a later run must reconstruct a previously passed-over donor, it has to price and emit that donor again. There is no free persistent donor cache. Compare input and parent hashes, logged actions and realized budgets. A tied score does not guarantee byte-identical witnesses. The [audit](retention_longitudinal_audit.py) separately checks literal equality and evidence of a change to the physical DAG.

For a concrete positive control, the [12-tip integration test](../../tests/topology_certify/retain.py) has a minimum of 10 with zero, one or two of the relevant contacts and 9 with all three. Two checked ties preserve the incumbent bytes and allow an ordinary bounded root chart to reach 9 before search. Ordinary search can reach 9 as well. This isolates an earlier opportunity without claiming a better final answer.

## 3. Transport signed responses

[Native implementation](../../src/larch3_root_sheaf.cpp) · [Independent replay, geometry and training](retention_sheaf.py) · [Reference tests](retention_sheaf_test.py)

Write $s_a=B-C(a)$ and $s_{ab}=B-C(a,b)$. At time $t$ a contact carries a vector space with three coordinates per measured partner. For the directed observation $a\to b$ use

$$
D=s_{ab}-s_a-s_b,\qquad
G=s_{ab}-s_a,\qquad
H=s_{ab}-s_b.
$$

$D$ is signed. Its positive part is complementarity and its negative part measures overlapping savings. $G$ is the gain from adding $b$ with $a$ available, and $H$ is the gain in the opposite direction. Optional prices make both nonnegative. Reversing the endpoint order exchanges $G,H$. Compute differences with wide signed arithmetic before clipping any feature.

The base graph of the native sheaf consists of paths between successive **completed** observations of the same contact. On a time edge both restriction maps project onto measured partners with unique matching identities at both ends. The coboundary subtracts these aligned vectors. A partner that disappeared contributes a loss count, never a fabricated measurement of zero. Equal local IDs in different panels confer no identity. A cap rolls the observation back. A successful hold, abstention or unavailable rank is still an observation. A missing or ambiguous identity in a completed panel resets that trajectory. This state is session-local and cold after restart.

Let $B_s$ denote the sparse signed incidence matrix with these restriction maps. Python provides `geometry(panels, endpoints=False)` for the directed paths. The augmented default uses one copy of each unordered edge, adds its two endpoint singleton coordinates and enforces $H-D=s_a$ and $G-D=s_b$. Endpoints are aligned even if the local numerical order changes. The implementation applies $B_s$, $B_s^\top B_s$ and the squared energy using integer sparse operations. On valid data the spatial constraints contribute zero and the directed energy equals twice the augmented energy. The structural nullity follows by eliminating $G,H$ and counting the surviving independent edge and vertex trajectories. Native scoring uses sums of absolute changes and stable counts directly. It does not diagonalize a graph on every admission.

There is an important limitation. For a neutral $a$, $s_a=0$, so $H=D\ge0$. At an eligible contact the current mixed-response sum and maximum duplicate the pair sum and maximum. Some feature channels are identically zero. A richer temporal operator can add information only if the previous partner responses, exposure or movements actually differ. The [alias diagnostic](retention_aliases.py) checks this condition within each menu.

### Retention model contract

Each candidate has 28 nonnegative integer inputs clipped at $10^7$. Positive and negative parts are separate magnitudes. Numbers below are zero-based. Old response sums use only the common partner coordinates.

| Indices | Values |
|---|---|
| 0–3 | Optional singleton saving, sum, maximum and count of positive one-offer savings |
| 4–7 | Sum, maximum and count of hidden savings, then positive exact singleton debit or the cap for an unreachable singleton |
| 8–11 | Sum of positive $D$, sum of negative magnitudes, maximum of each part |
| 12–16 | Previous consecutive observations, age in thousands of spent retention work units, shared, new and lost partner counts |
| 17–23 | Floor of 1,024 times mean absolute old $D$, followed by positive and negative sums for old $D,G,H$, in that order |
| 24–27 | Sum of absolute changes of all three channels, unchanged partner count, prior positive and negative moving averages of the $D$ sums |

The averages initialize from the first measurement. At each subsequent observation they become the floored mean of the stored average and the new sum. Prediction happens before that update. Age uses the work clock at entry to each pricing call. It excludes writer, proof and search work. The native hand rule and its independent implementation are `predict` and `temporal` in the files linked above.

For each matched intervention the response is the vector of control minus action TOTAL after jobs one to four. [The predictive operator](temporal_operator.py) cross-fits the history and future outcomes on the 12 current features in grouped training folds. A whitened, ridge-regularized SVD of the residual cross-covariance selects at most two additional predictive directions. The fit collapses into raw slopes for each horizon. This spectral step is supervised by delayed improvements. The native controller uses a single exported horizon.

`--retain-model` expects `v1,intercept,w0,...,w27` with each coefficient in $[-10^9,10^9]$. The integer dot product fits signed 64 bits. Both that score and the fixed temporal score use signed decimal strings in the JSON trace. The earlier root gate has a different feature layout despite its identical token syntax. Keep separate model files. A forecast authorizes neither a contact nor a proof.

### Bounds on the computation and audit trail

* Sampling orders at most 128 entries per inspected mark. The chart keeps full supports and may grow rapidly. Degree three permits $1+k+\binom{k}{2}+\binom{k}{3}$ supports even before accounting for distinct conditional masks. For $k=32$ this is 5,489. A single partition can exceed the default width of 4,096. A smaller panel or degree is often appropriate. A capped partial solve supplies no usable price table or state update.
* After chart construction the reducer stores $\binom{k}{2}$ optional pair prices and allocates $\binom{k}{3}$ gain cells only if needed. The persistent sheaf stores at most two $k\times k$ directed tables during a transaction. The usual chart, work, deadline and memory limits remain in force. Each new retention slot rebuilds its chart. Numerical messages from earlier panels serve only as features.
* The event identifies its pre-action snapshot, generation, owner and slot. The subsequent `commit` or `pending` event uses `reason=retention` and the slot number. Inspect `complete` before reading a trace, since successful diagnostic publication can precede a failure to publish a tree. Inspect `verified` before using a literal. Inspect the commit and replay for any lasting effect. No entry in this advisory stream is a proof.
* [The trajectory extractor](temporal_lineage.py) preserves the earlier tables. Retention adds `retention.tsv`, `rights.tsv`, `retention_pairs.tsv`, `retention_outcomes.tsv` and `models.tsv`, including past exposures, selections, later admissions, future scores and the two independent model namespaces. Keep the outcome columns outside the feature matrix.

~~~sh
python3 -B docs/atg/retention_sheaf_test.py
python3 -B tools/larch3_joint_replay.py retained --larch3 /path/to/larch3 > replay.json
python3 -B docs/atg/temporal_lineage.py retained --out trajectory --replay replay.json
~~~

See [the longitudinal protocol](retention_results.md) for executable training, controls and full replay.
