#pragma once

#include "topology_family.hpp"
#include <ogi/io/byte_sink.hpp>

namespace matsen::family {

// Both sinks are borrowed. The caller flushes after a successful operation.
bool prove_counts(const family_graph&, bool support, memory_budget&, topology_bound_meter&,
                  ogi::io::byte_sink, family_circuit& shapes, error&) noexcept;
// The supplied sink compares against the untrusted file. Its owner checks EOF.
bool check_counts(const family_graph&, bool support, memory_budget&, topology_bound_meter&,
                  ogi::io::byte_sink, family_circuit& shapes, family_circuit& routes, error&) noexcept;

namespace proof_detail {

// L3B2v1. Each event has a one-byte ASCII tag followed by canonical unsigned
// LEB128 integers. IDs start at zero. W = ceil(members/64), low word first,
// with bit i identifying member i in P. The trace is bound to the source by
// the enclosing result. Graph IDs use the validated postorder from intake.
//
// H support nodes slots edges clades
// P clade arity members node[members]                  per partition
// S position clade                                     per slot
// I parent targets node[targets]                       per parent in P
// O child_state gate owners[W]                         per accepted state
// C choice gate owners[W]                              grouped projections
// T prefix choice intersection[W]                      all pairs, even empty
// B next_prefix gate owners[W]                         grouped nonempty rows
// D state gate owners[W]                               completed, except UA
// Z root states products gates max_prefix max_partition_nodes
//
// Only the wire encoding is shared. Each side generates its own event sequence.
struct writer {
  topology_bound_meter& work;
  ogi::io::byte_sink sink;

  bool start() const noexcept { return sink && work.take(8) && sink.write("L3B2v1\r\n"); }
  static void put(char*& p, uint64_t value) noexcept {
    do {
      *p++ = char((value & 127) | (value > 127 ? 128 : 0));
      value >>= 7;
    } while (value);
  }
  template <class... T>
  bool event(char tag, T... fields) const noexcept {
    char bytes[1 + 10 * sizeof...(T)];
    char* p = bytes;
    *p++ = tag;
    (put(p, fields), ...);
    const auto length = size_t(p - bytes);
    return work.take(length) && sink.write({bytes, length});
  }
  template <class T>
  bool list(const T* values, size_t count) const noexcept {
    while (count) {
      char bytes[320];
      char* p = bytes;
      const auto n = count < 32 ? count : size_t{32};
      for (size_t i = 0; i < n; ++i) put(p, values[i]);
      const auto length = size_t(p - bytes);
      if (!work.take(length) || !sink.write({bytes, length})) return false;
      values += n;
      count -= n;
    }
    return true;
  }
};

}  // namespace proof_detail
}  // namespace matsen::family
