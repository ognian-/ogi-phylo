#pragma once

#include <larch3/topology_bound.hpp>
#include <ogi/io/byte_sink.hpp>

namespace matsen::larch3 {

struct joint_certificate_result {
  uint64_t parts{}, sites{}, shared{}, base{}, numerator{}, denominator{}, lower{}, upper{};
  uint64_t work{}, peak_bytes{}, elapsed_ns{};
  bool upper_available{};
  char observations_sha256[65]{}, reference_sha256[65]{}, manifest_sha256[65]{};
};

// The caller stages source.pb, proof.txt and any pinned witness.pb
// in the subdirectories part-0, part-1, ... of the root.
// Both operations fully replay all parts using the supplied aggregate limits.
// The writer publishes JOIN.txt without replacement only after validation.
bool write_joint_certificate(const char* root, uint64_t parts, memory_budget&, topology_bound_meter&,
                             joint_certificate_result&, error&) noexcept;
bool verify_joint_certificate(const char* root, memory_budget&, topology_bound_meter&,
                              joint_certificate_result&, error&) noexcept;
int joint_certificate_cli(int argc, char** argv, ogi::io::byte_sink output,
                          ogi::io::byte_sink diagnostics) noexcept;

} // namespace matsen::larch3
