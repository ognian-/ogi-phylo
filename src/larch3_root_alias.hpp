#pragma once

#include "larch3_root_rights.hpp"

namespace matsen::larch3::root_detail {
struct problem;
struct temporal_model;
bool direct_model(const temporal_model&) noexcept;
const char* focus_name(retain_focus) noexcept;

// After transport, before ranking. A focused predictor may reorder the
// leader's direct-equivalence class only. Abstention uses the direct score.
bool alias_gate(problem&) noexcept;
} // namespace matsen::larch3::root_detail
