#pragma once

#include <larch3/topology_certify.hpp>
#include <ogi/io/text_output.hpp>

namespace matsen::larch3 {

struct topology_receipt_verification;

// Borrow the front end's output for one plain-text receipt row. A failed
// field may have written a prefix, so the caller stops producing that frame.
class topology_receipt_row {
  ogi::io::byte_sink out_;

  bool key(const char* name) noexcept {
    return out_.write(" ") && out_.write(name) && out_.write("=");
  }

 public:
  explicit topology_receipt_row(ogi::io::byte_sink output) noexcept : out_{output} {}

  bool begin(const char* tag, const char* subject) noexcept {
    return out_.write(tag) && out_.write(" ") && out_.write(subject);
  }
  bool text(const char* name, ogi::string_view value) noexcept {
    return key(name) && out_.write(value);
  }
  bool u64(const char* name, uint64_t value) noexcept {
    return key(name) && ogi::io::decimal_u64(out_,value);
  }
  bool i64(const char* name, int64_t value) noexcept {
    const auto magnitude = value < 0 ? uint64_t{0} - uint64_t(value) : uint64_t(value);
    return key(name) && (value >= 0 || out_.write("-")) && ogi::io::decimal_u64(out_,magnitude);
  }
  bool finish() noexcept { return out_.write("\n"); }
};

bool write_topology_certify_response(ogi::io::byte_sink,const char* source,const char* witness,
    const topology_certify_report&,const topology_certify_certificate&,bool accepted,const error&) noexcept;
bool write_topology_verify_response(ogi::io::byte_sink, const char* source,
    const topology_receipt_verification&, bool accepted,const error&) noexcept;

} // namespace matsen::larch3
