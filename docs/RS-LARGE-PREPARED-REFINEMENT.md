# Large owned local experiment profile

The large profile is a separately initialized domain. It admits acquisition
parts301..1300 and an explicit laminar PLAN in101..1300, including nested
mandatory parts. Legacy and moderate profiles retain their existing policies,
saved ceilings and archive interpretation. A prepared request, restore or fork
does not widen an existing owner.
An exhausted large owner has a separate explicit one-time
[continued-large admission](RS-CONTINUED-PREPARED-REFINEMENT.md), after a fresh
current-bank query. That route preserves its histories and W/P rather than
reinitializing it; it is neither a new preset nor a checkpoint fork.

Native callers use `rs_large_locus_policy` and the existing
`rs_local_domain::initialize_experiment`. Workspace callers use
`begin_rs_local_experiment` or `begin_rs_local_experiment_preorder` with that
policy. The authored creation command is:

```text
rs_local_domain_large_experiment(NAME,"PB","PLAN",PRIMARY,SEED,LOCI,W_LIMIT,P_LIMIT,W_SPENT,P_SPENT)
```

A named finished owning fold can instead use the transactional
[in-memory experiment handoff](RS-OWNED-EXPERIMENT-HANDOFF.md), with no PB
write/reload roundtrip. Both routes use the same fresh native initializer and
held policy; neither continues another experiment's search history.

```text
rs_local_domain_large_experiment_from_fold(NAME,SOURCE,"PLAN",PRIMARY,SEED,LOCI,W_LIMIT,P_LIMIT,W_SPENT,P_SPENT)
```

SOURCE names a current owning fixed RS fold, including an output of
`rs_local_domain_finish`; it is an object name, not a file path or local-domain
name. NAME must be unused and distinct from the old local-owner name. The new
PLAN and explicit allowances create a cold history; no source domain's old
language, exclusions, trial/RNG history or pruning is inherited. Success alone
replaces the previous local owner after complete validation and provider pinning.

It has the same argument representation as the moderate creation command.
PRIMARY is a proper current carrier node, and PLAN preorder rows retain the
existing mandatory/optional and hierarchy rules. Acquisition selects301..1300;
prepared refinement can select a proper current PLAN port, including a smaller
nested port admitted by the101..1300 PLAN band. The existing prepared begin,
advance, publish, discard, inspection and coherent query commands apply.

Large cumulative W and P limits are explicit and at most2,000,000,000,000 each.
Each operation remains bounded by600,000,000,000, the captured kernel policy and
the owner's remaining allowance. The legacy/moderate cumulative ceiling remains
600,000,000,000. A profile ceiling grants no work or memory. New-owner allowance
arguments may carry previously paid W/P prefixes; these remain spent and each
new actual phase adds its delta once. Failed imports and preparation keep their
actual paid prefix. Do not lower SPENT when retrying the same paid workflow.

The new domain has a declared acquisition seed and cold locus/trial/query/
prepared histories. A carried work prefix does not import another domain's
PLAN, exclusion keys, trial attribution, RNG, retained language, numerical
planes, pruning or optimality. Retain the previous checkpoint and full history
separately when starting from its qualified whole output. This is a new
experiment, rather than an archive continuation. Large-profile checkpoint fork
is not supported by this interface.

The full carrier and local part have separate admission needs. The preset
allows100,000 source/local nodes; workspace options can narrow this and must
explicitly admit the full imported carrier as well as the selected binary
tree. A33,039-leaf complete binary carrier has66,077 nodes; its imported source
does not fit the default4096 search-node option. At1300 local members the
binary tree has2599 nodes and the checked conservative raw geometry is6,754,801.
That bound is not an actual move count or completed-neighborhood claim. All
global weighted patterns remain in scope through exact active/invariant
responses; tile64 bounds storage and does not subsample patterns.

Large archives declare outer policy tag2 and outer refinement version3. The
epoch uses inner version3/kind2 and keeps its explicit cut-batch field. Restore
cross-checks those declarations before installation. Outer tag1 retains old
600b checks and inner epoch versions1/2 retain legacy/moderate behavior. The
large tag only permits its saved cumulative2T ceiling; saved/current operation,
byte, memory, class and persistence limits still narrow admission. A fresh
restore request cannot replenish a saved allowance.

Prepared endpoints have one immutable owned key/member payload with bounded
strong views for the global working subset, active-start diagnostics and
publication. The views use existing libogi `intrusive_owner` and confined
reference counting. Payload final release uses the external controller budget;
metadata arrays retain their own immovable allocator contexts. Providers must
outlive every retained view. No whole carrier is copied per endpoint.

The prepared numerical path does not construct or execute the one-shot
two-payload filter/export owner. The one-shot route retains that value owner
and its limits. Prepared payload copying/validation, reference acquisitions,
metadata stores/comparisons and publication control spend actual W and report
actual tracked copies. Sharing publication views does not clone payloads.
The per-start report remains the start's own bounded one-/two-endpoint result,
not the global retained count.

A complete global arrival commits before later per-start diagnostic work.
Allocation, reference or WORK refusal leaves each replaced destination atomic;
a prior complete global prefix can survive a later resource stop. Cancellation
or fatal errors still follow the existing unavailable/close rules: private
ownership grants no publication authority. Trial/seed completions remain charged
once even when later retention fails. The fixed immutable start basis,
complete-neighborhood continuation and strict fresh whole-TOTAL adoption rules
remain in force. Work retirement can change tight-cap stop positions; it does
not establish a timing win, unrestricted optimum or biological improvement.

## Public archive framing

All word indices below are zero based. Words are unsigned64-bit little-endian;
the eight-byte magic is separate from the word array. The large outer archive
uses `L3LOCA3\0`,48 header words, then six consecutive sections. Its header is
392 bytes. The header word groups are:

| Words | Fields, in order |
|---|---|
|0..3|version3, policy2, section count6, normalization|
|4..8|leaves, sites, classes, whole TOTAL, UA|
|9..13|W limit, W spent, P limit, P spent, persistence operation work limit|
|14..26|thirteen saved memory-role limits, in the existing archive order|
|27..30|storage kind, output maximum nodes, output maximum edges, output record limit|
|31..36|byte lengths of native, identity, value, epoch, query and refinement sections|
|37..43|local entries, changed parts, new contexts, no change, outside projections, retired ports, retired contexts|
|44..47|outcome, stop, archive byte limit, archive record limit|

The six lengths locate the sections starting at byte392; they do not include
the header or trailer. The existing binary trailer has eight-byte ending magic
`L3LOCE3\0`, body byte count and FNV-1a64 body checksum, with the same encoding
and hash convention as earlier local archives. The body includes the header.

The epoch section starts with37 words for both moderate epoch version2 and
large epoch version3. Version3 preserves the first35-word layout and appends
the same two fields as version2; it does not insert fields into that prefix.

| Words | Fields, in order |
|---|---|
|0..5|epoch version, leaves, W limit, W spent, P limit, P spent|
|6..10|initial RNG, next RNG, moves, starts, adoptions|
|11..16|max loci, domain, endpoint storage, minimum leaves, maximum leaves, retain per locus|
|17..24|search starts, max sweeps, perturbations, max keys, max donors, local max nodes, local max moves, local max trials|
|25..29|workers, factor-invariant flag, kernel work limit, kernel maximum classes, kernel tile classes|
|30..34|row count, history-member count, part-member count, changed-part count, part-key count|
|35..36|experiment kind, cut batch|

Large requires epoch word0=3 and word35=2. Moderate uses2 and1 respectively.
Cut batch is1..8. Legacy epoch version1 ends its header after word34 and has
implicit legacy kind and cut batch1. Rows and following record banks retain
their existing formats. The outer version3 refinement section is unchanged by
the large-profile addition: its existing payload version2 remains in use before
any prepared attempt is recorded, and payload version3 carries the prepared
history after such an attempt. These payload versions are independent of the
outer archive version3 and the epoch version3. Readers must validate all bounds, section lengths,
checksum and outer/inner profile agreement before installing a domain.
