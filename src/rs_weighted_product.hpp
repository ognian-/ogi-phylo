#pragma once
#include <ogi/type_traits.hpp>

namespace ogi_phylo::rs_spr_detail {
// Largest multiplicand whose product fits uint64; zero weight returns MAX.
ogi::uint64_t weight_limit(ogi::uint64_t weight) noexcept;
// Precondition: valid_limit==weight_limit(weight). Failure preserves out;
// success writes the exact product, including MAX. Inputs are copied by value.
bool multiply_with_limit(ogi::uint64_t minimum,ogi::uint64_t weight,
                        ogi::uint64_t valid_limit,ogi::uint64_t& out) noexcept;
}
