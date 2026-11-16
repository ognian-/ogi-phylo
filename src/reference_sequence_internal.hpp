#pragma once
#include <ogi_phylo/base.hpp>

namespace ogi_phylo::reference_sequence_detail {
// Existing bounded FASTA/raw reference parser, without a second grammar.
// Preserve sequence case while omitting line/space syntax. Exactly one FASTA
// record or a nonempty raw A/C/G/T sequence; max_record bounds raw records.
// Caller inputs live through the call; success moves owned bytes to output.
// Failure preserves output; no header/reference ID is invented for MAT.
bool decode(byte_view,uint64_t max_record,memory_budget&,buffer<uint8_t>&,
            error&) noexcept;
}
