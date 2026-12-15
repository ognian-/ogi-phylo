#pragma once

#include "larch3_root.hpp"

namespace matsen::larch3::root_detail {
// Keep this guard alive through selection and traceback. All closure row
// IDs expire when the guard leaves scope. A copied layout remains valid.
class closure_scope {
  problem& p;
  const size_t rows{p.rows.size()}, masks{p.masks.size()}, children{p.children.size()};
public:
  explicit closure_scope(problem& state) noexcept : p{state} {}
  closure_scope(const closure_scope&) = delete;
  closure_scope& operator=(const closure_scope&) = delete;
  ~closure_scope() noexcept;
};

// Price the optional union described by x.enabled. Its pivot is the hub
// and x.degree is the number of enabled anchors. No layout is published.
bool closure_chart(problem&, expansion&) noexcept;
} // namespace matsen::larch3::root_detail
