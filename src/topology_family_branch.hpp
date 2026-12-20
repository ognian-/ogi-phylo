#pragma once

#include "topology_family_dual.hpp"
#include "topology_family_math.hpp"
#include "topology_family_slack.hpp"

#include <ogi/io/byte_sink.hpp>

namespace matsen::family {

// Caller verifies the certificate and identity, recounts the witness, and
// supplies the matching unspent prices. Only strict exclusions in evidence
// may constrain this experiment's initial search domain.
bool branch(topology_bound_input input, uint64_t upper, uint64_t certificate_lower,
            const dual_report& evidence, const buffer<uint64_t>& prices, size_t probes,
            family_math&, memory_budget&, topology_bound_meter&, ogi::io::byte_sink, error&,
            const slack_rows* rows = nullptr) noexcept;

}  // namespace matsen::family
