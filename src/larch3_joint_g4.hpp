#pragma once

#include "larch3_coverage.hpp"
#include "larch3_shape.hpp"
#include "topology_certify_verify.hpp"
#include <ogi/io/byte_sink.hpp>

namespace matsen::larch3 {

// A disjoint family of receipts. No changes to the semantics of topology_verify
// v1-5. A G4 receipt always refers to the entire binary universe, with no
// inherited restrictions or cutoff. The projection is fixed by the version.
enum class g4_method { shape, coverage };
struct g4_result {
  g4_method method{};
  ogi::sha256_digest observations{}, reference{};
  shape_panel panel{};
  coverage_result coverage{};
  topology_receipt_verification replay{};
};

// Source is the private source.pb in the proof directory. No result or
// partial table from produce_g4 may be used for an interval update.
bool produce_g4(g4_method, const char* source, const char* receipt, memory_budget&,
                topology_bound_meter&, bool& published, error&) noexcept;
bool replay_g4(const char* source, const char* receipt, memory_budget&,
               topology_bound_meter&, g4_result&, error&) noexcept;
int verify_g4_cli(int argc, char** argv, ogi::io::byte_sink, ogi::io::byte_sink) noexcept;

} // namespace matsen::larch3
