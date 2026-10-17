# ogi-phylo

Phylogenetic DAG storage, loading and incremental merging built on libogi.
Native larch DAG and UShER protobuf import use planned MADAG storage and bounded
input buffering. Shared inherited genomes and appendable merge-owned storage
extend that foundation. The broader
direction is recorded in [PLAN.md](PLAN.md). Campaign checks,
measurements, counterexamples and current frontier are in [RESULTS.md](RESULTS.md).

## Build and test

The current local setup needs CMake 3.31+, the installed GCC-trunk C++26
reflection compiler, libogi, pthreads, Python 3 for verification tools, and
optionally the C zlib library for gzip input. CMake defaults to the development
checkouts reviewed in the plan:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j4
ctest --test-dir build --output-on-failure
```

Override `CMAKE_CXX_COMPILER`, `OGI_PHYLO_LIBOGI_SOURCE`, and
`OGI_PHYLO_LARCH2_SOURCE` to use other paths. `OGI_PHYLO_BUILD_REFERENCE=OFF`
builds without the independent larch2 executable and its differential tests.
`OGI_PHYLO_WITH_ZLIB=OFF` additionally removes gzip compatibility; combine it
with reference building disabled. Default application builds use libogi's strict
profile and do not link the hosted C++ runtime. The reference utility is a
separate hosted executable using the existing larch2 implementation.

Debug, AddressSanitizer, UndefinedBehaviorSanitizer, and ThreadSanitizer builds
can be selected through `CMAKE_BUILD_TYPE` and
`OGI_PHYLO_SANITIZER=address|undefined|thread`. Those development builds retain
the no-hosted-C++-header compile profile but permit the compiler's runtime
linkage for instrumentation; their dependencies are not the default runtime
closure. UndefinedBehaviorSanitizer failures stop execution.

## Loading

```sh
build/ogi-phylo --format native --storage chain --workers 4 input.pb.gz
build/ogi-phylo --format usher --reference reference.fa --validate tree.pb
build/ogi-phylo --format native --storage cdra --memory-bytes 268435456 input.pb
build/ogi-phylo --format native --genomes copied input.pb
```

The reference accepts a raw sequence or a single-record FASTA. Input may be
plain protobuf, gzip regardless of filename, a FIFO, or `-` for stdin. Plain
regular files are mapped. Gzip and non-seekable inputs use bounded buffers and
an anonymous temporary file, which is mapped for the planning/fill passes.
This avoids retaining the complete decompressed input in owned heap storage;
the final graph remains resident in memory.

`--help` lists node, edge, record, encoded/decoded input, temporary-file, and
owned-memory limits. Input files must remain unchanged during the load.

The native importer sorts source IDs for deterministic dense handles, plans
all final tables, and decodes edge batches into disjoint ranges. Each batch
contains up to 256 edges. Requested workers are capped at 64; small inputs use
fewer workers. Worker stacks are explicitly budgeted at 256 KiB per additional
worker, using libogi thread wrappers. UShER import is currently serial; its
Newick parser is iterative, with indexed condensed-name lookup. Metrics report
requested and actually used workers.

## Storage and semantics

Both import storage policies use libogi `chain` tables with capacity acquired before
materialization. The `chain` policy obtains exact planned backing spans from
the owned-memory budget. The `cdra` policy obtains whole dyadic reservations
from a 4 GiB virtual arena with 4 KiB leaves, then uses a bump allocator inside
each reservation for the normal chain block layout. The CDRA token is released
only after its table is destroyed. This compares coarse backing policies; it
does not establish a general `chain_allocator` replacement.

Growing genome and merge records use fixed-size append-only chunks, obtained
from the same backing pool. Their descriptor arrays can grow without moving
published records. This remains a comparison of backing policies with the same
logical layout, not a claim that CDRA replaces arbitrary chain allocation.
For growing records, `--storage chain` names the exact malloc-backed pool
policy; the append chunks themselves are not internally `ogi::chain`.

Nodes, edges, mutations, alternative alleles, strings, sample names, and clade
annotations have separate stores. Incoming and outgoing adjacency use planned
offsets. Addresses stay stable until graph destruction. Source IDs, original
Newick labels/text, reference identifiers, chromosome strings, all condensed
names, alternative alleles, annotations, and edge-weight bits are retained.
Expanded UShER siblings share immutable mutation/annotation ranges and retain
their source node ID as provenance; runtime handles remain distinct.

The compatibility projection reconstructs sparse compact genomes using the
first mutant allele, matching larch2. It preserves other alternatives in the
source model. Reference letters outside A/C/G/T project to A; the original
reference bytes remain available. Mutation records at the same position use
last-write-wins in this projection. Native sample selection follows the first
name from the last
nonempty source name record while retaining all names. Missing sample labels
use compact-genome text; native duplicates receive deterministic numeric
suffixes. Assignment of these synthetic suffixes can differ from larch2's
unordered iteration when otherwise identical unnamed leaves occupy different
positions; explicit source sample names avoid that ambiguity.

Every successful load checks payload ranges, mutation scalar bounds, one root,
acyclicity/reachability, contiguous clade indices, and duplicate children, then
reconstructs compact genomes. `--validate` additionally checks all incoming
genome projections and exact leaf-set equality within clade alternatives, with
disjoint leaf identities across different clades. Its leaf-set workspace is
O(nodes × leaves) bits and is charged to the memory budget. It is intended for
bounded correctness fixtures rather than extreme-scale validation. Parent and
reference nucleotide fields are retained/range-checked, but their contextual
consistency is not yet independently verified. Full ambiguity semantics,
appendable dagbin and out-of-core algorithms remain later campaigns.

Inconsistent source DAGs can produce traversal-dependent compatibility genomes.
For example, larch2's `data/madag/fluC_PB2_10taxa.pb` is an inconsistent-clade
reproducer: its topology and source payloads match, but `--validate` rejects
conflicting incoming genomes. It is a negative semantic fixture, not a
performance-equivalence workload.

## Shared inherited genomes

`--genomes shared` is the default; `--genomes copied` retains the full-copy
algorithm for comparison. Both expose a store-owned `genome_handle`, ordered
cursor, materialization and exact equality through
[genome.hpp](include/ogi_phylo/genome.hpp). Graph nodes hold handles rather than
offsets into one moving flat buffer.

Shared mode uses immutable, exactly interned Patricia branches and encoded
leaves. An unchanged branch reuses its parent's handle; a site change creates
only its changed search path. Reversions remove that site. Different mutation
histories reaching equal states canonicalize exactly. Hash collisions do not
establish equality. Copied mode batches a whole edge's mutations in scratch
before retaining its complete result; it does not create a copy per mutation.

Handles and cursors belong to their store. Published versions remain valid
until that owner is destroyed, with no per-version collection. Failed updates
leave outputs and old versions intact, but may retain unpublished path nodes
until owner destruction. This is an explicit lifetime tradeoff, not a garbage
collector. Materialization is optional and charged to the supplied budget;
hot paths can use ordered cursors instead.

`genome_store::compare` compares sparse `(position, base)` entry sequences;
`begin_difference`/`next_difference` yield ordered differences with explicit
presence flags. Missing entries are not a nucleotide value: the graph adapter
supplies the reference base when producing biological mutations. Same-owner
shared queries align Patricia ranges and skip exactly identical subtrees.
Copied and foreign-store queries use exact cursor fallbacks; neither coincident
foreign IDs nor fingerprints justify a skip. Both owners must outlive a query
cursor. Queries allocate no memory; optional caller-owned work counters report
expanded branches, inspected leaves and skipped subtrees/entries.

## Incremental merging

```sh
build/ogi-phylo --merge --format native --storage chain --genomes shared a.pb b.pb
build/ogi-phylo --merge --format usher --reference reference.fa a.pb.gz b.pb.gz
build/ogi-phylo --merge --snapshot-each --format native --dump a.pb b.pb
```

The [merge_dag API](include/ogi_phylo/merge.hpp) provides `initialize`, `add`,
`snapshot`, and stable owner-local node/edge access. `add` owns its canonical
data: input maps and graphs may be destroyed immediately afterward. Snapshots
own separate graph storage and remain valid after further additions or merger
destruction. Their IDs are not the merger's IDs. Public merge record addresses
and handles do not move as chunks or indexes grow. Serialize owner operations,
including snapshots and additions; diagnostic counters are not concurrent
atomics. Reclamation is destruction of the complete owner.

Merge identity uses exact compact genomes, sample identities and canonical
clade leaf sets, following larch2's scientific projection. Strings are interned
in owned slabs. Input source IDs and clade numbers are not canonical identity.
Equal sequences with different sample names remain different leaves. Duplicate
nodes/edges retain source occurrence counts; duplicate edge and synthesized
root-edge weights keep the minimum. Equal-weight ties retain the first source's
bits, including signed zero, matching larch2. Snapshot ordering is canonical;
bitwise determinism assumes a fixed input sequence when such ties differ.

Inputs must be finalized, subsequently unmodified, semantically valid complete
DAGs with byte-identical references and the same sample-identity universe.
Different topologies on the same taxa are supported. Conflicting genomes for
one named sample, differing/partial sample universes, nonfinite weights, and
canonicalization that creates self-edges or cycles are rejected explicitly.
The reference tool checks reference/sample compatibility around its actual
larch2 merge implementation. It does not silently rename conflicting samples
to their sequences. larch2's canonicalization can itself produce invalid unary
self-edges/cycles; that behavior is not treated as a valid-output oracle.
Fragment/forest union and degenerate unary-history normalization are not implemented.

An unsuccessful `add` poisons the merge owner: destruction is safe, but later
additions/snapshots fail. There is no rollback promise. A snapshot requires a
fresh output graph; failed snapshots can be destroyed and retried into a new
graph without poisoning the merger. Source occurrence counts are the retained
merge provenance, not complete original protobuf records. Chromosome strings,
ambiguity alternatives, annotations and original IDs remain in imported source
graphs; the merged snapshot is a compatibility projection, not an archive.

Merging checks alternative incoming genomes and canonical leaf/clade sets
without the optional dense validator. [Persistent leaf sets](include/ogi_phylo/leaf_set.hpp)
use exactly interned Patricia branches, canonical union and exact overlap
detection instead of flattening descendant lists at each ancestor. The first
complete sample universe establishes immutable sample-byte lexical ranks;
arrival-order IDs never stand in for this order. Subsequent inputs must name
the same universe. Singleton ranks are encoded directly in handles; branches
and indexes remain owned until merger destruction. Failed unions preserve old
handles/outputs but may retain unpublished branches until that destruction.

Set union and ordering reuse shared subtrees, including when sorting clade
partitions. On caterpillars, retained set branches grow with changed trie paths
rather than the sum of descendant memberships. Arbitrary unions can still visit
large structures: this is not a universal linear-time graph algorithm or a
solution to all extreme-scale memory limits. Snapshot planning caches each
edge's clade and remapped endpoints once, then sorts integer keys. Genome
ordering and both mutation count/write passes use the subtree-aware operations.
The resulting graph still receives normal structural validation and independent
owned genome reconstruction. `--validate` remains optional on snapshots and
retains its documented dense-workspace cost.

## Resource and timing metrics

The CLI emits TSV metrics. `--dump` emits a compatibility graph inventory to
stdout and sends metrics to stderr. Complete load time includes opening,
decompression/spooling, planning, materialization, structural checks, and
compact-genome reconstruction. Optional exact semantic checks and dumping are
timed separately or excluded from load time.

Merge mode additionally reports input load, canonicalization/add, snapshot and
complete `total_seconds`. `--snapshot-each` includes its extra materializations
in snapshot and total time. `workers_used` is the maximum actual input decoder
count; `merge_workers_used` is currently one. Inputs are loaded/added/destroyed
in sequence; the final snapshot coexists with its merger.

`owned_peak_bytes` covers requested backing/scratch storage, allocation
headers, CDRA metadata and claimed capacity, explicit worker stacks, and zlib
allocations. It is not an RSS ceiling: mapped input pages, allocator/runtime
bookkeeping, the main stack, and OS page tables are separate. Input and spool
caps bound file-backed resources. `virtual_arena_bytes` distinguishes CDRA's
address-space reservation from its claimed capacity.

`string_payload_copied_bytes` counts source text copied into final tables.
`tracked_copy_bytes` additionally counts instrumented scratch growth and
compact-genome copying; it is not a hardware memory-traffic measurement.
`planned_bytes`, `reserved_bytes`, and `metadata_bytes` describe table backing
and its allocator/container overhead, while owned peak also includes other
resources. Linux `peak_rss_kib` observes the complete process.

In merge mode, backing/index/virtual fields describe the live merger plus final
snapshot; `merge_owner_*` fields isolate retained merge storage. Virtual peak
also includes source/intermediate snapshot overlap: CDRA may reserve 8 GiB
concurrently, or 12 GiB with `--snapshot-each`, without those bytes being RSS.
Genome counters distinguish logical entries from copied entries, persistent
branches, index capacity and reuse. `source_genome_logical_entries` counts all
input versions, while final logical entries describe the snapshot.

Leaf-set metrics separate `logical_leaf_memberships` (summed over distinct
canonical complete sets) from physical branch payloads and index capacity;
singleton leaves do not allocate branch records. Union/comparison visits and
shared skips describe actual structural work. `leaf_members_enumerated` counts
explicit set cursor output; the merge path does not enumerate whole sets.
Genome query counters aggregate node sorting and both count/write passes over
successful snapshots, with skipped entries counted on one side of equal pairs.
`snapshot_clade_assignments` counts edge plans across snapshot attempts;
`snapshot_plan_bytes` is maximum completed plan-buffer payload capacity, excluding
headers/transient growth. `scratch_owned_peak_bytes` includes allocation headers
and overlapping growth of tagged temporary importer/genome/merge/finalization
buffers. Retained index growth, explicit worker stacks and codecs are accounted
in total owned memory, not this scratch subset. Snapshot genome/structure times
are subsets of snapshot time, not additional complete-operation costs.

## Differential checks and benchmarks

```sh
python3 tools/compare_loaders.py \
  --ogi build/ogi-phylo --larch2 build/ogi_phylo_larch2_reference \
  --format native --storage cdra input.pb.gz

python3 tools/benchmark_loaders.py \
  --ogi build/ogi-phylo --larch2 build/ogi_phylo_larch2_reference \
  --format native --storage chain,cdra --workers 1,4 \
  --rounds 5 --output results/run.tsv input.pb

python3 tools/benchmark_merge.py \
  --ogi build/ogi-phylo --larch2 build/ogi_phylo_larch2_reference \
  --operation merge --format native --storage chain,cdra \
  --genomes copied,shared --workers 1,4 --rounds 3 \
  --output results/merge-run.tsv a.pb b.pb

python3 tools/benchmark_frontier.py \
  --baseline ../ogi-phylo-baseline-campaign3/build/ogi-phylo \
  --current build/ogi-phylo --larch2 build/ogi_phylo_larch2_reference \
  --operation merge --format native --storage chain,cdra --genomes shared \
  --output results/frontier-run.tsv a.pb b.pb
```

For UShER add `--reference reference.fa`. The output parent directory must
exist. Benchmark output and its identity manifest are created exclusively;
choose a new path for each collection. The benchmark validates complete graph
equivalence first, warms each configuration, alternates execution order, and
retains every measured run. Comparisons check labels, genomes, mutations,
weights, endpoints, clade grouping, multiplicity, and actual DAG sharing using
an exact bijection. Ambiguous comparisons have an explicit work bound and fail
as unproven if it is exhausted. Retained source extras have separate importer
tests because larch2's compatibility graph does not contain those fields.

The native `ogi_phylo_measure` launcher supplies an independent fork boundary
before measuring the loader, preventing the Python driver's RSS history from
inflating small child-process observations. Manifests retain input, reference,
source, compiler, binary, build, and command identities. The larch2 native
loader uses its existing default thread pool; its results are labeled
`default`, not an equal-worker-count control. Warmup/cache and host conditions
must accompany any performance interpretation.

Generate deterministic larger inputs without adding datasets to git:

```sh
mkdir -p build/workloads
python3 tools/generate_workloads.py --format native --leaves 100000 \
  --output build/workloads/native-100k.pb
python3 tools/generate_workloads.py --format usher --leaves 20000 \
  --output build/workloads/usher-20k.pb
```

The generator writes expected-count/hash metadata and a reference FASTA
sidecar. These synthetic inputs complement real fixtures; they do not establish
performance on datasets larger than RAM.

The generator also accepts native `--workload inheritance|repeated|alternatives|overlap|fanout`,
`--inherited-sites N` and topology/weight `--variant 0|1|2`. These add cumulative
changes, recurrent positions/reversions, long unchanged inheritance and
compatible quartet alternatives. Use the merge harness's `--operation load`
with one input to isolate genome representation. It retains all reported
metrics, flushed raw observations and a source/input/build identity manifest.
`--source-id-seed N` bijectively permutes nonterminal source IDs for ordering
regressions. The frontier harness compares a separately built frozen checkout
(campaign 3 uses `1588d15`) with the current executable, requiring byte-identical
canonical dumps as well as semantic equality. `--larch2` adds the independent
scientific oracle; without it the manifest explicitly labels baseline equivalence
only. Outputs, raw JSONL, manifests and failure identities are created exclusively.
