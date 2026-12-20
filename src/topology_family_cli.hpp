#pragma once
#include <ogi/io/byte_sink.hpp>

namespace matsen::larch3 {
int topology_family_cli(int argc, char** argv, ogi::io::byte_sink, ogi::io::byte_sink) noexcept;
}
