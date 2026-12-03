#pragma once

#include <ckit/core.hpp>
#include <ogi/io/byte_sink.hpp>
#include <ogi_phylo/base.hpp>

namespace ogi_phylo::larch3 {
class workspace;

namespace public_cli {
inline constexpr size_t source_limit = 1u << 20;
enum class submission_status { ready, incomplete, invalid };
struct dispatch_result { uint64_t committed{}; bool quit{}; };

class frontend {
  ckit::graph graph_;
  ckit::diagnostic diagnostic_{};
  bool initialized_{};
  bool ready_{};
  bool consumed_{};
public:
  frontend() noexcept;
  bool begin(error&) noexcept;
  bool append(ogi::string_view, error&) noexcept;
  size_t source_size() const noexcept { return graph_.source().size; }
  submission_status refine(error&) noexcept;
  bool dispatch(workspace&, ogi::io::byte_sink, ogi::io::byte_sink,
                dispatch_result&, error&) noexcept;
};

bool report_failure(ogi::io::byte_sink, uint64_t committed, const error&) noexcept;
} // namespace public_cli
} // namespace ogi_phylo::larch3
