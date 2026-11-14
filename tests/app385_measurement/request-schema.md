# Explicit request schema

The actual wire is LF-only `key=value` lines. All keys below occur exactly once.
Decimal integers have no sign, whitespace, expressions or overflow beyond u64.
String values are literal bytes after `=`; there is no whitespace trimming or
CR stripping. LF is the only line delimiter. A CR byte is part of the value,
which means CRLF numeric request lines are invalid unsigned decimals.
Unknown/duplicate keys, embedded NUL and lines longer than8191 bytes are refused.
The JSON schema describes the logical object for review; the client does not
parse JSON. The CLI mode is a separate argument.

| Group | Keys | Meaning |
| --- | --- | --- |
| Paths | ordinary, checkpoint, output_prefix | Explicit caller inputs and a new output prefix. |
| Fresh clades | profile, part0, part1, primary, band_min, band_max | Moderate/large preset; two `node:DECIMAL` ordinary-dense IDs or `names:PATH` complete-name lists; primary0/1; explicit supported PLAN band. |
| Fresh protections | protection_count, protections | Explicit finite count plus LF-only selector-list file. Exactly N nonempty node:DECIMAL/names:PATH lines; same unique proper complete-clade/name binding as parts. Zero requires empty path. |
| Domain roles | controller_bytes, domain_bytes, observations_bytes, context_bytes, local_bytes, scratch_bytes, primary_bytes, alternate_bytes | Eight distinct native providers, each independently capped. Restored caps never widen saved roles. |
| Ancillary providers | ordinary_bytes, input_bytes, carrier_bytes, export_scratch_bytes, checkpoint_writer_bytes, reload_graph_bytes, reload_fold_bytes, io_bytes, client_bytes | Distinct ordinary source/output provider plus separate input/carrier/export/archive/observer providers. |
| IO/shape | max_input_bytes, max_spool_bytes, input_buffer_bytes, max_names_bytes, max_nodes, max_edges, max_record_bytes | Explicit input mappings/spool/buffer/name-list and native graph/record caps. |
| Preparation/selection | prepare_work, selection_work | Per-call bounded original-fold preparation/compatibility and name/clade/identity observation work. External client costs are separate from owner W/J. |
| Observer | snapshot_work, comparison_work, snapshot_words, snapshot_classes, snapshot_memory | Per-observation/comparison WORK, complete local-word/class caps and one arena cap. Client bytes must exceed two arena caps; remaining bytes fund identities and selectors. |
| Kernel/ordinary | kernel_work, kernel_classes, kernel_tile, ordinary_node_site_work, ordinary_tile_sites, ordinary_active_sites | Explicit enrichment conditional work/class tiles and ordinary preparation limits. |
| One-part scan | radius, pair_cap, neutral, improving | Positive radius/CAP; separate quotas0..128 with positive sum<=128. CAP counts filtered emitted records including native-invalid records. |
| Cumulative enrichment | cumulative_rounds, cumulative_objectives, cumulative_cells, cumulative_retained | Explicit finite policy; first admitted call binds, later calls only narrow; restores do not refill. |
| Schedule | cycles | Fresh/checkpoint modes execute this many finite cycles, each part0 then part1, one allowed new query and explicit refresh. No automatic retry of unchanged closed queries. Reload requires0. |
| Query | query_work, query_prefixes, query_sources, query_options, query_derivations, query_witnesses | Explicit finite coherent query request. Lower bounds are separate from verified whole receipts. |
| Export | export_work, export_bytes | Explicit per-export two-pass logical work and graph/helper payload cap. Actual allocation/finalization/genome costs remain bounded by providers and separately reported. |
| Persistence | persistence_work, persistence_bytes, persistence_record_bytes | Public normal checkpoint/restore operation caps. Existing owner cumulative P remains authoritative. |
| Fresh allowances | fresh_W_limit, fresh_W_spent, fresh_P_limit, fresh_P_spent, fresh_J_limit, fresh_max_loci, fresh_seed | Caller-declared new domain allowances/actual initial spent/held joint ceiling and preset locus/seed parameters. No predecessor history is inferred. |

Fresh mode requires an ordinary path, empty checkpoint, moderate/large profile,
two nonempty part selectors, explicit protection count/path, positive cycles/W/P/J/max_loci, spent<=limit and valid
primary/band. Moderate W/P limits must be<=600000000000. Preset geometry is not
rewritten to fit arbitrary clades; public native validation decides support.

Checkpoint mode requires ordinary+checkpoint paths and positive cycles. Profile,
selectors, protection count/path, all fresh allowances/seed/max_loci and band/primary are explicitly
empty/zero. The actual restored two-port owner, history and allowances remain.

Reload requires empty ordinary/checkpoint/profile/selectors, cycles0 and all
fresh/band/primary/protection-count values0 and empty protection path. Recorded
declared protected rank sets are read from the version2 measurement receipt
and rebound, rather than replaced by inactive reload request settings. It reads only the explicit output prefix's normal
checkpoint, whole PB and measurement receipt. Positive provider/IO/observation
and other operation caps remain explicit, but no enrichment/query operation or
policy rebinding occurs. Root invokes reload in a separate new process after
all producing owners/providers have retired.

All provider/operation/class/word/shape bounds are positive. Neutral/improving
may independently be0 as above; primary and initial spent/seed may be0.
Outputs must be absent before a producing run. Requests are not experiment grants.

Protected selector/name files are LF-only and byte-exact. CR is literal, not
automatically removed. Protection rank sets are stored independently of source
form IDs; source cuts become historical after adoption and never name a new
current clade by accident. Zero count is an explicit none choice, not a default.
