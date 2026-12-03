#include <ogi_phylo/input.hpp>
#include <ogi/io/byte_sink.hpp>
#include <ogi/io/gzip_reader.hpp>
#include <ogi/io/read_fd.hpp>
#include <ogi/io/write_fd.hpp>

namespace ogi_phylo {
namespace {

bool stopped(const input_limits& limits, uint64_t offset, error& out) noexcept {
  if (!limits.cancellation.stop_requested()) return false;
  fail(out, errc::resource_limit, offset, "input cancelled");
  return true;
}

bool read_some(int fd, uint8_t* bytes, size_t capacity, const input_limits& limits,
               input_metrics& metrics, size_t& count, error& out) noexcept {
  if (stopped(limits, metrics.source_bytes, out)) return false;
  const uint64_t remaining = limits.max_input_bytes - metrics.source_bytes;
  if (remaining < capacity) capacity = static_cast<size_t>(remaining) + 1;
  const auto result = ogi::io::read_fd_some(fd, {bytes, capacity});
  if (result.error_number) return fail(out, errc::io, metrics.source_bytes, "input read failed");
  count = result.bytes_read;
  if (count > remaining)
    return fail(out, errc::resource_limit, metrics.source_bytes, "input byte limit exceeded");
  metrics.source_bytes += count;
  return true;
}

bool spool_write(int fd, const uint8_t* bytes, size_t count,
                 const input_limits& limits, input_metrics& metrics, error& out) noexcept {
  if (stopped(limits, metrics.source_bytes, out)) return false;
  if (count > limits.max_input_bytes - metrics.decoded_bytes)
    return fail(out, errc::resource_limit, metrics.decoded_bytes, "decoded input byte limit exceeded");
  if (count > limits.max_spool_bytes - metrics.spool_bytes)
    return fail(out, errc::resource_limit, metrics.decoded_bytes, "temporary spool byte limit exceeded");
  const auto result=ogi::io::write_fd_all(fd,{bytes,count});
  if(result.error_number)
    return fail(out, errc::io, metrics.decoded_bytes + result.bytes_written, "temporary spool write failed");
  metrics.decoded_bytes += count;
  metrics.spool_bytes += count;
  return true;
}

#if defined(OGI_PHYLO_ZLIB) || defined(OGI_PHYLO_NATIVE_GZIP)
struct spool_codec {
  int source;
  int destination;
  const input_limits& limits;
  input_metrics& metrics;
  error& failure;
};

bool decompress(int source, int destination, uint8_t* input, size_t initial,
                uint8_t* output, const input_limits& limits,
                memory_budget& budget, input_metrics& metrics, error& out) {
  buffer<ogi::io::gzip_workspace> scratch{budget, true};
  if (!scratch.resize(1, out)) return false;
  metrics.codec_peak_bytes = sizeof(scratch[0]);
  spool_codec context{source, destination, limits, metrics, out};
  const ogi::io::gzip_stream stream{
    &context,
    [](void* opaque, ogi::span<uint8_t> bytes, size_t& count) noexcept {
      auto& c = *static_cast<spool_codec*>(opaque);
      return read_some(c.source, bytes.data, bytes.size(), c.limits, c.metrics, count, c.failure);
    },
    [](void* opaque, ogi::span<const uint8_t> bytes) noexcept {
      auto& c = *static_cast<spool_codec*>(opaque);
      return spool_write(c.destination, bytes.data, bytes.size(), c.limits, c.metrics, c.failure);
    },
    [](void* opaque) noexcept {
      return static_cast<spool_codec*>(opaque)->limits.cancellation.stop_requested();
    }
  };
  const auto decoded_limit = limits.max_input_bytes < limits.max_spool_bytes
      ? limits.max_input_bytes : limits.max_spool_bytes;
  ogi::io::gzip_metrics decoded{};
  using status = ogi::io::gzip_error;
  switch (ogi::io::read_gzip(stream, {limits.max_input_bytes, decoded_limit},
      {input, initial}, {input, limits.buffer_bytes}, {output, limits.buffer_bytes},
      scratch[0], decoded)) {
    case status::none: return true;
    case status::input_failed:
    case status::output_failed: return false; // Preserve the cause reported by the callback.
    case status::input_limit:
      return fail(out, errc::resource_limit, metrics.source_bytes, "input byte limit exceeded");
    case status::output_limit:
      return fail(out, errc::resource_limit, metrics.decoded_bytes,
          decoded_limit == limits.max_input_bytes ? "decoded input byte limit exceeded" :
                                                   "temporary spool byte limit exceeded");
    case status::cancelled:
      return fail(out, errc::resource_limit, decoded.consumed_bytes, "input cancelled");
    case status::truncated:
      return fail(out, errc::malformed, decoded.consumed_bytes, "truncated gzip stream or trailer");
    default:
      return fail(out, errc::malformed, decoded.consumed_bytes, "invalid gzip data, header, or checksum");
  }
}
#endif

}  // namespace

input_source::~input_source() = default;

bool input_source::open(const char* path, const input_limits& limits,
                        memory_budget& budget, error& out) {
  if (file_.owns_descriptor() || file_.is_mapped())
    return fail(out, errc::io, 0, "input source is already open");
  if (!path || !limits.buffer_bytes || limits.buffer_bytes > ~unsigned{0})
    return fail(out, errc::resource_limit, 0, "input buffer must contain 1..UINT_MAX bytes");
  metrics_ = {};
  if (stopped(limits, 0, out)) return false;
  const bool use_stdin = path[0] == '-' && !path[1];
  ogi::io::owned_readonly_file source{};
  if (use_stdin ? source.adopt_duplicate(ogi::io::standard_input) : source.open_readonly(path))
    return fail(out, errc::io, 0, "cannot open input");
  ogi::io::readonly_file_status status{};
  if (source.inspect(status))
    return fail(out, errc::io, 0, "cannot stat input");
  const bool regular = status.regular;
  if (regular && (status.negative_size || status.bytes > limits.max_input_bytes))
    return fail(out, errc::resource_limit, 0, "input byte limit exceeded");

  uint8_t prefix[2]{};
  size_t prefix_size = 0;
  while (prefix_size < 2) {
    size_t count = 0;
    if (!read_some(source.descriptor(), prefix + prefix_size, 2 - prefix_size,
                   limits, metrics_, count, out)) return false;
    if (!count) break;
    prefix_size += count;
  }
  metrics_.compressed = prefix_size == 2 && prefix[0] == 0x1f && prefix[1] == 0x8b;
  if (regular && !use_stdin && !metrics_.compressed) {
    if (status.bytes > __SIZE_MAX__)
      return fail(out, errc::overflow, 0, "input mapping exceeds address space");
    const auto size = static_cast<size_t>(status.bytes);
    if (source.map_readonly(size)) return fail(out, errc::io, 0, "input mmap failed");
    source.advise_sequential();
    if (stopped(limits, metrics_.source_bytes, out)) return false;
    file_.swap(source);
    metrics_.source_bytes = metrics_.decoded_bytes = metrics_.mapped_bytes = size;
    return true;
  }
#if !defined(OGI_PHYLO_ZLIB) && !defined(OGI_PHYLO_NATIVE_GZIP)
  if (metrics_.compressed)
    return fail(out, errc::unsupported, 0, "gzip input requires the optional zlib adapter");
#endif
  ogi::io::owned_readonly_file spool{};
  if (spool.open_anonymous_spool())
    return fail(out, errc::io, 0, "cannot create anonymous input spool");
  metrics_.spooled = true;
  buffer<uint8_t> input{budget, true};
  buffer<uint8_t> output{budget, true};
  size_t capacity = limits.buffer_bytes < 2 ? 2 : limits.buffer_bytes;
  if (!input.resize(capacity, out)) return false;
  for (size_t i = 0; i < prefix_size; ++i) input[i] = prefix[i];
  if (metrics_.compressed) {
#if defined(OGI_PHYLO_ZLIB) || defined(OGI_PHYLO_NATIVE_GZIP)
    if (!output.resize(limits.buffer_bytes, out)) return false;
    if (!decompress(source.descriptor(), spool.descriptor(), input.data(), prefix_size,
                    output.data(), limits, budget, metrics_, out)) return false;
#endif
  } else {
    if (!spool_write(spool.descriptor(), input.data(), prefix_size, limits, metrics_, out)) return false;
    for (;;) {
      size_t count = 0;
      if (!read_some(source.descriptor(), input.data(), limits.buffer_bytes,
                     limits, metrics_, count, out)) return false;
      if (!count) break;
      if (!spool_write(spool.descriptor(), input.data(), count, limits, metrics_, out)) return false;
    }
  }
  if (metrics_.decoded_bytes > __SIZE_MAX__)
    return fail(out, errc::overflow, 0, "decoded mapping exceeds address space");
  const auto size = static_cast<size_t>(metrics_.decoded_bytes);
  if (spool.map_readonly(size)) return fail(out, errc::io, 0, "spool mmap failed");
  spool.advise_sequential();
  if (stopped(limits, metrics_.source_bytes, out)) return false;
  file_.swap(spool);
  metrics_.mapped_bytes = size;
  return true;
}

}  // namespace ogi_phylo
