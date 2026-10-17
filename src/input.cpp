#include <ogi_phylo/input.hpp>

#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdint.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

#ifdef OGI_PHYLO_ZLIB
#include <zlib.h>
#endif

namespace ogi_phylo {
namespace {

struct fd_owner {
  int value = -1;
  ~fd_owner() { if (value >= 0) ::close(value); }
};

bool read_some(int fd, uint8_t* bytes, size_t capacity, uint64_t limit,
               input_metrics& metrics, size_t& count, error& out) {
  const uint64_t remaining = limit - metrics.source_bytes;
  if (remaining < capacity) capacity = static_cast<size_t>(remaining) + 1;
  ssize_t result;
  do { result = ::read(fd, bytes, capacity); } while (result < 0 && errno == EINTR);
  if (result < 0) return fail(out, errc::io, metrics.source_bytes, "input read failed");
  count = static_cast<size_t>(result);
  if (count > remaining)
    return fail(out, errc::resource_limit, metrics.source_bytes, "input byte limit exceeded");
  metrics.source_bytes += count;
  return true;
}

bool spool_write(int fd, const uint8_t* bytes, size_t count,
                 const input_limits& limits, input_metrics& metrics, error& out) {
  if (count > limits.max_input_bytes - metrics.decoded_bytes)
    return fail(out, errc::resource_limit, metrics.decoded_bytes, "decoded input byte limit exceeded");
  if (count > limits.max_spool_bytes - metrics.spool_bytes)
    return fail(out, errc::resource_limit, metrics.decoded_bytes, "temporary spool byte limit exceeded");
  size_t offset = 0;
  while (offset < count) {
    ssize_t result;
    do { result = ::write(fd, bytes + offset, count - offset); }
    while (result < 0 && errno == EINTR);
    if (result <= 0)
      return fail(out, errc::io, metrics.decoded_bytes + offset, "temporary spool write failed");
    offset += static_cast<size_t>(result);
  }
  metrics.decoded_bytes += count;
  metrics.spool_bytes += count;
  return true;
}

#ifdef OGI_PHYLO_ZLIB
struct alignas(16) codec_header { size_t bytes; };
struct codec_budget {
  memory_budget& budget;
  error& failure;
  uint64_t current = 0;
  uint64_t peak = 0;
};

void* codec_allocate(void* opaque, unsigned items, unsigned width) {
  auto& context = *static_cast<codec_budget*>(opaque);
  if (width && items > (__SIZE_MAX__ - sizeof(codec_header)) / width) {
    fail(context.failure, errc::overflow, 0, "codec allocation overflow");
    return nullptr;
  }
  size_t bytes = static_cast<size_t>(items) * width + sizeof(codec_header);
  auto* header = static_cast<codec_header*>(context.budget.allocate(bytes, context.failure));
  if (!header) return nullptr;
  header->bytes = bytes;
  context.current += bytes;
  if (context.current > context.peak) context.peak = context.current;
  return header + 1;
}

void codec_release(void* opaque, void* address) {
  if (!address) return;
  auto& context = *static_cast<codec_budget*>(opaque);
  auto* header = static_cast<codec_header*>(address) - 1;
  context.current -= header->bytes;
  context.budget.deallocate(header);
}

bool decompress(int source, int destination, uint8_t* input, size_t initial,
                uint8_t* output, const input_limits& limits,
                memory_budget& budget, input_metrics& metrics, error& out) {
  codec_budget context{budget, out};
  z_stream codec{};
  codec.zalloc = codec_allocate;
  codec.zfree = codec_release;
  codec.opaque = &context;
  if (::inflateInit2(&codec, 15 + 16) != Z_OK) {
    if (out.code == errc{})
      fail(out, errc::resource_limit, 0, "gzip decoder initialization failed");
    return false;
  }
  bool okay = true;
  bool at_member_end = false;
  codec.next_in = input;
  codec.avail_in = static_cast<unsigned>(initial);
  for (;;) {
    if (!codec.avail_in) {
      size_t count = 0;
      if (!read_some(source, input, limits.buffer_bytes, limits.max_input_bytes,
                     metrics, count, out)) { okay = false; break; }
      if (!count) {
        if (!at_member_end)
          okay = fail(out, errc::malformed, metrics.source_bytes, "truncated gzip stream or trailer");
        break;
      }
      codec.next_in = input;
      codec.avail_in = static_cast<unsigned>(count);
    }
    if (at_member_end) {
      if (::inflateReset2(&codec, 15 + 16) != Z_OK) {
        okay = fail(out, errc::malformed, metrics.source_bytes, "gzip decoder reset failed");
        break;
      }
      at_member_end = false;
    }
    codec.next_out = output;
    codec.avail_out = static_cast<unsigned>(limits.buffer_bytes);
    const unsigned before = codec.avail_in;
    const int status = ::inflate(&codec, Z_NO_FLUSH);
    const size_t produced = limits.buffer_bytes - codec.avail_out;
    if (produced && !spool_write(destination, output, produced, limits, metrics, out)) {
      okay = false; break;
    }
    if (status == Z_STREAM_END) { at_member_end = true; continue; }
    if (status != Z_OK && status != Z_BUF_ERROR) {
      okay = fail(out, status == Z_MEM_ERROR ? errc::resource_limit : errc::malformed,
                  metrics.source_bytes - codec.avail_in, "invalid gzip data, header, or checksum");
      break;
    }
    if (!produced && before == codec.avail_in) {
      okay = fail(out, errc::malformed, metrics.source_bytes - codec.avail_in,
                  "gzip decoder made no progress");
      break;
    }
  }
  ::inflateEnd(&codec);
  metrics.codec_peak_bytes = context.peak;
  return okay;
}
#endif

}  // namespace

input_source::~input_source() {
  if (data_) ::munmap(const_cast<uint8_t*>(data_), size_);
  if (mapped_fd_ >= 0) ::close(mapped_fd_);
}

bool input_source::open(const char* path, const input_limits& limits,
                        memory_budget& budget, error& out) {
  if (mapped_fd_ >= 0 || data_)
    return fail(out, errc::io, 0, "input source is already open");
  if (!path || !limits.buffer_bytes || limits.buffer_bytes > UINT_MAX)
    return fail(out, errc::resource_limit, 0, "input buffer must contain 1..UINT_MAX bytes");
  metrics_ = {};
  const bool use_stdin = path[0] == '-' && !path[1];
  fd_owner source{use_stdin ? ::dup(STDIN_FILENO) : ::open(path, O_RDONLY | O_CLOEXEC)};
  if (source.value < 0) return fail(out, errc::io, 0, "cannot open input");
  struct stat status{};
  if (::fstat(source.value, &status) < 0)
    return fail(out, errc::io, 0, "cannot stat input");
  const bool regular = S_ISREG(status.st_mode);
  if (regular && (status.st_size < 0 || static_cast<uint64_t>(status.st_size) > limits.max_input_bytes))
    return fail(out, errc::resource_limit, 0, "input byte limit exceeded");

  uint8_t prefix[2]{};
  size_t prefix_size = 0;
  while (prefix_size < 2) {
    size_t count = 0;
    if (!read_some(source.value, prefix + prefix_size, 2 - prefix_size,
                   limits.max_input_bytes, metrics_, count, out)) return false;
    if (!count) break;
    prefix_size += count;
  }
  metrics_.compressed = prefix_size == 2 && prefix[0] == 0x1f && prefix[1] == 0x8b;
  if (regular && !use_stdin && !metrics_.compressed) {
    if (static_cast<uint64_t>(status.st_size) > __SIZE_MAX__)
      return fail(out, errc::overflow, 0, "input mapping exceeds address space");
    size_ = static_cast<size_t>(status.st_size);
    if (size_) {
      void* mapped = ::mmap(nullptr, size_, PROT_READ, MAP_PRIVATE, source.value, 0);
      if (mapped == MAP_FAILED) { size_ = 0; return fail(out, errc::io, 0, "input mmap failed"); }
      data_ = static_cast<const uint8_t*>(mapped);
      ::madvise(mapped, size_, MADV_SEQUENTIAL);
    }
    mapped_fd_ = source.value;
    source.value = -1;
    metrics_.source_bytes = metrics_.decoded_bytes = metrics_.mapped_bytes = size_;
    return true;
  }
#ifndef OGI_PHYLO_ZLIB
  if (metrics_.compressed)
    return fail(out, errc::unsupported, 0, "gzip input requires the optional zlib adapter");
#endif
  char spool_name[] = "/tmp/ogi-phylo-input-XXXXXX";
  fd_owner spool{::mkstemp(spool_name)};
  if (spool.value < 0) return fail(out, errc::io, 0, "cannot create anonymous input spool");
  if (::unlink(spool_name) < 0)
    return fail(out, errc::io, 0, "cannot unlink input spool");
  ::fcntl(spool.value, F_SETFD, FD_CLOEXEC);
  metrics_.spooled = true;
  buffer<uint8_t> input{budget, true};
  buffer<uint8_t> output{budget, true};
  size_t capacity = limits.buffer_bytes < 2 ? 2 : limits.buffer_bytes;
  if (!input.resize(capacity, out)) return false;
  for (size_t i = 0; i < prefix_size; ++i) input[i] = prefix[i];
  if (metrics_.compressed) {
#ifdef OGI_PHYLO_ZLIB
    if (!output.resize(limits.buffer_bytes, out)) return false;
    if (!decompress(source.value, spool.value, input.data(), prefix_size,
                    output.data(), limits, budget, metrics_, out)) return false;
#endif
  } else {
    if (!spool_write(spool.value, input.data(), prefix_size, limits, metrics_, out)) return false;
    for (;;) {
      size_t count = 0;
      if (!read_some(source.value, input.data(), limits.buffer_bytes,
                     limits.max_input_bytes, metrics_, count, out)) return false;
      if (!count) break;
      if (!spool_write(spool.value, input.data(), count, limits, metrics_, out)) return false;
    }
  }
  if (metrics_.decoded_bytes > __SIZE_MAX__)
    return fail(out, errc::overflow, 0, "decoded mapping exceeds address space");
  size_ = static_cast<size_t>(metrics_.decoded_bytes);
  if (size_) {
    void* mapped = ::mmap(nullptr, size_, PROT_READ, MAP_PRIVATE, spool.value, 0);
    if (mapped == MAP_FAILED) { size_ = 0; return fail(out, errc::io, 0, "spool mmap failed"); }
    data_ = static_cast<const uint8_t*>(mapped);
    ::madvise(mapped, size_, MADV_SEQUENTIAL);
  }
  mapped_fd_ = spool.value;
  spool.value = -1;
  metrics_.mapped_bytes = size_;
  return true;
}

}  // namespace ogi_phylo
