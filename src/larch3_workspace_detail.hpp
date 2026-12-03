#pragma once

#include <ogi/type_traits.hpp>
#include <ogi/string_view.hpp>
#include <ogi/interval.hpp>
#include <ogi_phylo/fitch.hpp>
#include <stdint.h>

namespace ogi_phylo::larch3::detail {

// A slot reaching the terminal generation is quarantined rather than wrapping
// and resurrecting an old graph handle. Shared with focused private tests.
constexpr uint64_t next_graph_generation(uint64_t generation) noexcept {
  return generation == __UINT64_MAX__ ? generation : generation + 1;
}
constexpr bool graph_generation_reusable(uint64_t generation) noexcept {
  return generation != __UINT64_MAX__;
}

inline bool valid_name(const char* name) noexcept {
  if (!name || !*name) return false;
  const auto letter = [](unsigned char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_'; };
  if (!letter(static_cast<unsigned char>(*name))) return false;
  size_t size{};
  for (; name[size]; ++size)
    if (size >= 63 || (!letter(static_cast<unsigned char>(name[size])) && !(name[size] >= '0' && name[size] <= '9'))) return false;
  return true;
}
inline bool add(uint64_t& value, uint64_t increment) noexcept {
  return checked_add(value, increment, value);
}
inline bool valid_genome_access(fitch_genome_access access) noexcept {
  return access == fitch_genome_access::point || access == fitch_genome_access::stream ||
         access == fitch_genome_access::stream_events || access == fitch_genome_access::stream_bulk;
}
inline bool valid_emission(fitch_emission emission) noexcept {
  return emission == fitch_emission::two_pass || emission == fitch_emission::transition_journal;
}

// Names have already passed identifier validation and fit the workspace slot.
// Copy the terminator as well so publication fully overwrites a reused slot.
template <size_t N> inline void copy_name(char (&out)[N],const char* name) noexcept {
  const size_t bytes = ogi::string_view{name}.size() + 1;
  ogi::span<char>{out,N}.copy_from(ogi::span<const char>{name,bytes});
}

inline bool same_text(const char* lhs,const char* rhs) noexcept {
  return ogi::string_view{lhs} == ogi::string_view{rhs};
}
}  // namespace ogi_phylo::larch3::detail
