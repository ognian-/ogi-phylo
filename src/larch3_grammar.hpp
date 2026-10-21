#pragma once

#include <ckit/grammar.hpp>

namespace ogi_phylo::larch3::grammar_detail {

inline constexpr uint64_t syntax_key = 0x6c61726368330001ULL;
inline constexpr uint64_t command_key = 0x6c61726368330002ULL;
inline constexpr uint64_t constant_kind = 21;
inline constexpr size_t initializer_word = 13;
enum class initializer : uint64_t { quoted_path = 1, alias = 2, numeric = 3 };

struct constant_syntax {
  size_t name_begin{}, name_end{}, initializer_begin{}, initializer_end{};
  initializer kind{};
};

// Only this first declaration slice is grammar-authored. Numeric precedence
// remains an explicitly bounded native leaf; ordinary commands are bootstrap.
bool recognize_constant(ckit::context&, ckit::delta&, size_t begin, size_t end,
                        constant_syntax&) noexcept;
ckit::grammar::semantic_description const& constant_semantics() noexcept;

} // namespace ogi_phylo::larch3::grammar_detail
