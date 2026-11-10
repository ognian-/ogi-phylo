# U339 original public-contract equations

Root granted this producer-blind packet after the all-four source-first gate
SHA256 `ac4575e521f5ee7d000b939919a6040d1cafdd074077d1fc5e80b560a9be6fea`.
The author used the public `external_id_index.hpp` declarations/comments,
unchanged public genome/leaf-set/storage/budget APIs, completed independent
fixtures and the following Root-curated English laws. No current producer body,
private implementation header, diff, source review, handoff, executable or
source author supplied expected values. No author configure, preprocessing,
probe, compilation, import, native execution, scoring, tests or commit occurred.

* Slots are borrowed live 8-byte uint64 cells, zero vacant. Null/misaligned,
  zero-count and non-power-of-two geometry fail `invalid_geometry` before any
  callback. Independently shape-valid byte-count/address-end overflow fails
  `extent_overflow`. Tests do not combine competing invalid shapes/priorities.
* A probe visits at most slot count, linearly from hash modulo count with wrap.
  Its borrowed visitor sees each inspected ID exactly once, including zero.
  `next` on zero returns that vacancy; `match` on a nonzero ID returns it.
  `reject` yields `visitor_rejected`; action99 or `match` on zero yields
  `invalid_callback`, including at the terminal empty slot. An absent visitor
  searches for vacancy. Full unequal occupancy yields `exhausted`. No probe
  mutates slots or publishes a position on error.
* Rebuild takes a separate already-zeroed private destination, reinserts row IDs
  1..N in ascending order and calls the borrowed hash exactly once for each
  inserted row. There must be a spare slot. Geometry, spare capacity and needed
  hash checks precede writes; row_count0 permits a null hash. Capacity and
  callback negatives are separate. A deliberately broken zeroed-destination
  precondition may leave a partial private table on exhaustion, and supplies
  no publication authority. The retained old slot table stays untouched.
* The stores retain exact equality and forced hash0 collision behavior. A
  controlled sequence of N disjoint two-member values creates exactly N
  canonical branch rows. Their index begins at 64 slots, doubles at the 75%
  boundary, keeps 64 at 48 rows, and needs 128 for row49. An existing intern hit
  at row48 precedes growth. Old/new payloads512+1024 and two16-byte allocation
  headers overlap: 1568 index bytes, separately from all existing pool/chunk
  and other provider charges. New growth needs1040 additional charged bytes;
  tight remaining1039 refuses before any necessary malloc callback.
* With forced hash0 and ascending row-ID rehash, independently inserted
  disjoint two-member row k takes k read-only probes; a missing row in a
  49-row table takes50 including terminal empty. One-branch query first work is
  roots1/branches1/memo_hits0, with missing_branches0 for found or1 for missing.
  A repeat using the same valid memo increments only roots/memo_hits; no new
  branch/probe/missing count is added. Memo is discarded/reset before either
  store changes. Stores, provider ledgers and store metrics stay unchanged.
* Public failures preserve caller outputs and existing handles. Constructors
  may retain unpublished canonical intermediate rows and capacity: stored_nodes
  is the entire append-only store, not just the final tree. Multi-entry/union
  tests therefore observe actual baseline rows and allocator calls, verify
  complete literal values, retain actual failed prefixes and make no private
  constructor-schedule golden. No mandatory partial-prefix hit is invented.
  A same-state retry retains prior actual rows/capacity; no reset/refund occurs.

No branch-ID tag, private hash constant, physical node layout, cross-store
fingerprint equality or native handler seam supplies an oracle. The public
`UINT64_MAX` singleton is checked as a real leaf-set value. All exact biological
or set comparisons use complete ordered entries/members; IDs are compared only
for same-owner canonical-equivalence equations.
