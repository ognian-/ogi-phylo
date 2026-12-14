#pragma once

#include <larch3/topology_bound.hpp>
#include <ogi/io/json_writer.hpp>

namespace matsen::larch3 {

// A commit is a transport envelope for a settled grammar. Neither the file
// hashes nor any of its numbers confer authority on a bound or a witness.
struct grammar_commit {
  uint64_t epoch{}, generation{}, total{}, ua{}, nodes{}, edges{};
  char source[65]{}, witness[65]{}, trace[65]{}, checksum[65]{};

  void fields(ogi::io::json_writer&) const noexcept;
  bool publish(const char* dir, topology_bound_meter&, error&) noexcept;
  // Only call on privately staged files. Recompute the cold chart and
  // validate both native inputs against the original problem after reading.
  bool read(const char* dir, topology_bound_meter&, error&) noexcept;
};

} // namespace matsen::larch3
