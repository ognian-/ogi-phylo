#pragma once

#include <ogi_phylo/graph.hpp>

namespace ogi_phylo {

struct vcf_metrics {
  uint64_t sample_columns{},records{},calls{},reference_calls{},changed_calls{},changed_leaves{};
  uint64_t nodes{},edges{},mutations{},workspace_bytes{};
  uint64_t parse_ns{},build_ns{},finalize_ns{},total_ns{};
};

// Apply a strict single-contig concrete SNP VCF to an immutable finalized TREE.
// contig explicitly maps CHROM to the source's one reference sequence; it need
// not equal a descriptive reference_id. POS is positive/in range and REF must
// match that sequence. Records must have strictly increasing positions.
// Require the standard nine fixed #CHROM columns and one or more unique sample
// columns. Each selected name must match exactly one primary source leaf
// (compat_sample, otherwise first sample), with no multiple identity aliases.
// The header may select a subset; unmentioned leaves/positions are unchanged.
//
// Find GT anywhere in FORMAT. Accept a full decimal haploid allele index or
// homozygous diploid a/a or a|a, including multi-ALT selection. REF/ALT are
// concrete A/C/G/T SNPs; ALT bases are distinct and differ from REF. GT0 is an
// explicit reference call that removes an old nonreference state. Missing,
// uncertain/heterozygous/polyploid calls, indels, IUPAC and gaps reject. Other
// FORMAT fields and ID/QUAL/FILTER/INFO are not interpreted or retained. Metadata
// lines are ignored before #CHROM; this is a bounded VCF subset, not a complete
// VCF validator or filter policy. LF/CRLF/EOF and lowercase bases are accepted.
// max_record_bytes bounds each raw header/metadata/data line.
//
// Source UA must be ordinary reference (empty genome), and source reference
// must be concrete. General DAG/aliased-sample expansion is unsupported. Options
// must provide a distinct output budget and ordinary UA, with fresh output.
// Inputs/source remain alive during the call. Temporary metadata/private changed
// leaf genomes use that budget; no full genotype matrix is copied. Output owns
// all topology, names/reference, annotations and concrete genomes. Preserve
// source IDs/clades/weight bits; regenerate canonical single-allele endpoint
// mutations, omitting original mutation annotations. No ancestral reassignment
// is implicit: use existing tree_fitch separately. Existing native PB projection
// losses still apply when publishing. Destroy partial output after admitted
// allocation failure; the source is never mutated.
//
// Metrics reset on entry and retain actual reached/planned work on failure.
// reference_calls counts GT0, changed_calls actual concrete base changes, and
// changed_leaves unique leaves with a changed call. workspace_bytes counts
// retained parser/node/import buffer payload only, not temporary genome-store
// storage or headers/growth peaks, which remain in the budget's actual peaks.
bool apply_vcf_snps(const graph&,byte_view vcf,byte_view contig,const load_options&,
                    graph&,error&) noexcept;
bool apply_vcf_snps(const graph&,byte_view vcf,byte_view contig,const load_options&,
                    graph&,error&,vcf_metrics&) noexcept;

}  // namespace ogi_phylo
