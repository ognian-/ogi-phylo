#pragma once

#include <ogi/string_view.hpp>
#include <stddef.h>
#include <stdint.h>

namespace ogi_phylo::sampling_output_path_detail {

// Private sized digits, without a terminator. Consumers retain this small
// factory value while reusing their own dynamically allocated path buffer.
struct sample_id_text {
  char bytes[20]{};
  size_t size{};
  bool complete{true};
};

sample_id_text format_sample_id(uint64_t) noexcept;

// Caller owns allocation, prefix validation, lifetime, errors and publication.
// Prefix is the unchanged nonnull strlen-derived byte range; digits come from
// the factory and suffix is the caller's literal. No path/encoding policy or
// allocation is added. Payload length retains snprintf's signed-int bound.
bool build_sample_path(char* destination,size_t capacity,const char* prefix,
    size_t prefix_bytes,const sample_id_text&,ogi::string_view suffix) noexcept;

} // namespace ogi_phylo::sampling_output_path_detail
