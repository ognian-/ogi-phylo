#pragma once

#include <ogi/io/byte_sink.hpp>

namespace matsen::larch3 {
// Shared by public and development binaries. No changes to the independent
// optimize command or to the proof and replay command languages.
int joint_cli(int argc, char** argv, ogi::io::byte_sink output,
              ogi::io::byte_sink diagnostics) noexcept;
} // namespace matsen::larch3
