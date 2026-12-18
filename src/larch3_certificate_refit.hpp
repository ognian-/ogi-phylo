#pragma once
#include <ogi/io/byte_sink.hpp>

namespace matsen::larch3 {
int certificate_refit_cli(int argc, char** argv, ogi::io::byte_sink, ogi::io::byte_sink) noexcept;
} // namespace matsen::larch3
