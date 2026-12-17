#pragma once

#include "larch3_certificate_cli.hpp"

namespace matsen::larch3 {

// Rebuild the verified premise, search without external pricing inputs and
// write at most one tentative stronger receipt. The caller must independently
// verify that file against the staged inputs before replacing the incumbent.
bool improve_certificate(const certificate_options& staged, const topology_receipt_verification& verified,
                         const char* candidate_path, topology_bound_meter& work, memory_budget& memory,
                         bool& produced, error& err, certificate_improvement_report& report) noexcept;

} // namespace matsen::larch3
