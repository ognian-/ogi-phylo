#pragma once

#include <larch3/topology_certify.hpp>
#include <ogi/string_view.hpp>

#ifdef LARCH3_RESEARCH_CONTROLS
namespace matsen::family { struct slack_rows; }
#endif

namespace matsen::larch3 {

enum class topology_receipt_status : uint8_t { invalid, unresolved, verified };

// Optional caller-owned space for a completed v5 packing's unspent
// original-site prices. A nonzero denominator is published only on a
// verified replay. The consumer pays for the copy on its separate meter.
// Numerator and prices share that denominator, excluding any residue
// correction. A caller can also request the v2 disjoint pair packing.
struct topology_site_prices {
  uint64_t* values{};
  size_t count{};
  uint64_t denominator{};
  topology_bound_meter* extraction{};
  uint64_t numerator{};
  bool allow_pairs{};
#ifdef LARCH3_RESEARCH_CONTROLS
  // Optional. The same extraction meter pays for selected v5 row copies.
  // A v2 pair packing publishes its site prices with an empty row list.
  family::slack_rows* rows{};
#endif
};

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
                             topology_bound_meter&, topology_receipt_verification&, error&,
                             topology_site_prices* = nullptr) noexcept;
bool verify_topology_receipt_file(const graph& source, const graph* witness, const char* path,
                                  ogi::string_view source_name, const char* plan_path, memory_budget&,
                                  topology_bound_meter&, topology_receipt_verification&, error&,
                                  topology_site_prices* = nullptr) noexcept;

} // namespace matsen::larch3
