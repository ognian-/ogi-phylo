#pragma once

#include <ogi/io/byte_sink.hpp>

namespace matsen::larch3 {
int larch3_retain_splits(int argc, char** argv, ogi::io::byte_sink output,
                         ogi::io::byte_sink diagnostics) noexcept;
} // namespace matsen::larch3
