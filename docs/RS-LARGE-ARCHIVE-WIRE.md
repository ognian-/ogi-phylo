# Large owned-local archive wire layout

This document describes the shipped large archive format. Indices below are **zero based**; every numbered
word is an unsigned64-bit little-endian value, with no C++ structure padding.

The large archive begins with eight bytes `L3LOCA3\0`, then48 header words.
Header word `H[i]` begins at byte `8+8*i`; header plus magic is392 bytes.

| Header words | Fields in wire order |
|---|---|
|0..3|outer version3, policy tag2, section count6, normalization|
|4..8|leaves, sites, classes, whole TOTAL, reference UA|
|9..13|W limit, W spent, P limit, P spent, persistence operation-policy work ceiling|
|14..26|controller, domain, observations, context, local-owner, scratch, primary, alternate, native-writer, native-reload-graph, native-reload-fold, native-query, IO provider ceilings|
|27..30|storage kind, output maximum nodes, output maximum edges, output record ceiling|
|31..36|native, identity, value, epoch, query, refinement section byte lengths|
|37..43|logical local entries, changed parts, new contexts, no-change rows, outside projections, retired ports, retired contexts|
|44..47|outcome, trajectory stop, archive byte ceiling, section/record ceiling|

The six nonempty sections follow consecutively in that order. Section0 starts
at392; section `s` starts at `392+sum(H[31+i], i<s)`. Lengths exclude header and
trailer. Thus the epoch starts at `392+H[31]+H[32]+H[33]`.

At the end of the body is the **24-byte trailer**, in exact order: eight-byte
little-endian body byte count, eight-byte little-endian body checksum, then the
eight marker bytes `L3LOCE3\0`. The body includes magic, header and all six
sections; it excludes the trailer. Its exact checked length is
`392+sum(H[31..36])`. The checksum is byte-wise FNV-1a64 over that complete body:
initial14695981039346656037; each unsigned byte is XORed, then multiplied by
1099511628211 modulo2^64. It is an integrity check, not scientific authority.

The large epoch has37 header words `E[0..36]`, or296 bytes:

| Epoch words | Fields in wire order |
|---|---|
|0..5|epoch version3, leaves, W limit, W spent, P limit, P spent|
|6..10|initial RNG, next RNG, moves, starts, adoptions|
|11..16|max loci, domain, endpoint storage, minimum leaves, maximum leaves, retained endpoints per locus|
|17..24|search starts, max sweeps, perturbations, max keys, max donors, local max nodes, local max moves, local max trials|
|25..29|workers, factor-invariant flag, kernel work ceiling, kernel maximum classes, kernel tile classes|
|30..34|row count R, history-member count A, initial-part-member count M, changed-part count C, initial-part-key count K|
|35..36|experiment kind2, cut batch1..8|

`E[24]` is the saved local trial ceiling, distinct from `E[8]` acquired-locus
moves and from refinement-base trial accounting. Its byte offset is192 within
the epoch section. Version3 preserves the35-word epoch-v1 layout.
Moderate epoch-v2 has the same37-word layout, with word0=2 and word35=1.
Large requires word0=3 and word35=2. Legacy epoch-v1 has only35 header words,
with implicit legacy kind and cut batch1. No new fields are inserted in the
shared prefix.

After the large/moderate header come the existing banks, without extra padding
or count words:

1. R rows, **11 words/88 bytes each**: member-range first/count, changed-part-range
   first/count, initial RNG, next RNG, moves, starts, new contexts, adopted,
   outside-changed.
2. A history-member words, then M initial-part-member words, then C changed-part
   words.
3. K initial-key ranges, **two words/16 bytes each**: first/count.
4. K initial-role words, **one word/eight bytes each**, even though the in-memory
   role is byte-sized.

The epoch section therefore has exactly
`8*(37+11*R+A+M+C+3*K)` bytes for versions2/3. Boolean words are exactly0 or1;
roles use the existing mandatory0/optional1 encoding. Ranges address records
in their corresponding banks, not byte offsets. Counts, geometry, exact keys,
profile bounds and complete section consumption are validated.

Outer version, epoch version and refinement-payload version are independent.
Large requires outer refinement version3/tag2 and epoch version3/kind2, with
outer/epoch W/P agreement, before installation. Tag1 keeps old600b checks;
tag2 permits only its saved cumulative2T ceiling, with operation ceilings still
600b. The refinement section keeps its existing payload version2 before any
prepared history, or payload version3 after a prepared attempt. Their fixed
prefixes are101 and168 words respectively, followed by the existing variable
LAST banks; they do not serialize shared endpoint handles or numerical planes.

The saved local trial ceiling governs future admission. A zero local ceiling
can accompany complete retained historical trial counts; it does not erase
that history. See [trial ceilings](RS-TRIAL-CEILINGS.md).

Public references: `docs/RS-LARGE-PREPARED-REFINEMENT.md` (Public archive
framing), `docs/RS-LOCAL-ARCHIVE-V3.md` and `docs/RS-PREPARED-REFINEMENT.md`.
Matching shipped codecs: `src/rs_local_contributor_archive.cpp`,
`src/rs_local_contributor_epoch.cpp`, unchanged libogi
`common/src/binary_cursor.cpp` and `common/include/ogi/fnv1a.hpp`.
