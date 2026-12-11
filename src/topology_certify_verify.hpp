#pragma once

#include <larch3/topology_certify.hpp>
#include <ogi/string_view.hpp>

namespace matsen::larch3 {

enum class topology_receipt_status : uint8_t { invalid, unresolved, verified };

struct topology_receipt_verification {
  topology_receipt_status status{};
  topology_bound_stop stop{};
  uint64_t proof_version{}, lower_bound{}, upper_bound{}, actual_ua{}, work{}, peak_bytes{};
  bool lower_available{}, upper_available{}, ua_available{}, globally_optimal{};
};

// Recheck a saved receipt under the verifier's own finite counters against
// borrowed, finalized graphs. The receipt may include surrounding REPL output.
// true returns verified or unresolved with checked endpoints; false is invalid.
bool verify_topology_receipt(const graph& source, const graph* witness, byte_view receipt,
                             ogi::string_view source_name, const char* plan_path, memory_budget&,
                             topology_bound_meter&, topology_receipt_verification&, error&) noexcept;
bool verify_topology_receipt_file(const graph& source, const graph* witness, const char* path,
                                  ogi::string_view source_name, const char* plan_path, memory_budget&,
                                  topology_bound_meter&, topology_receipt_verification&, error&) noexcept;

} // namespace matsen::larch3
