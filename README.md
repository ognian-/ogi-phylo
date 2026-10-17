# ogi-phylo

Phylogenetic DAG storage and loading built on libogi. The first campaign
implements native larch DAG and UShER protobuf import, planned MADAG storage,
bounded input buffering, and application comparisons with larch2. The broader
direction is recorded in [PLAN.md](PLAN.md). The completed campaign's checks,
measurements, and next frontier are recorded in [RESULTS.md](RESULTS.md).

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

Both storage policies use libogi `chain` tables with capacity acquired before
materialization. The `chain` policy obtains exact planned backing spans from
the owned-memory budget. The `cdra` policy obtains whole dyadic reservations
from a 4 GiB virtual arena with 4 KiB leaves, then uses a bump allocator inside
each reservation for the normal chain block layout. The CDRA token is released
only after its table is destroyed. This compares coarse backing policies; it
does not establish a general `chain_allocator` replacement.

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
last-write-wins in this projection. Native sample selection follows the first name from the last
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
MergeDAG, appendable dagbin, and out-of-core algorithms remain later campaigns.

Inconsistent source DAGs can produce traversal-dependent compatibility genomes.
For example, larch2's `data/madag/fluC_PB2_10taxa.pb` is an inconsistent-clade
reproducer: its topology and source payloads match, but `--validate` rejects
conflicting incoming genomes. It is a negative semantic fixture, not a
performance-equivalence workload.

## Resource and timing metrics

The CLI emits TSV metrics. `--dump` emits a compatibility graph inventory to
stdout and sends metrics to stderr. Complete load time includes opening,
decompression/spooling, planning, materialization, structural checks, and
compact-genome reconstruction. Optional exact semantic checks and dumping are
timed separately or excluded from load time.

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

## Differential checks and benchmarks

```sh
python3 tools/compare_loaders.py \
  --ogi build/ogi-phylo --larch2 build/ogi_phylo_larch2_reference \
  --format native --storage cdra input.pb.gz

python3 tools/benchmark_loaders.py \
  --ogi build/ogi-phylo --larch2 build/ogi_phylo_larch2_reference \
  --format native --storage chain,cdra --workers 1,4 \
  --rounds 5 --output results/run.tsv input.pb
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
