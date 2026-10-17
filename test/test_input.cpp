#include <ogi_phylo/input.hpp>

#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

using namespace ogi_phylo;
namespace {
int failures = 0;
void check(bool okay, int line) {
  if (!okay) { printf("input assertion failed at line %d\n", line); ++failures; }
}
#define CHECK(value) check((value), __LINE__)

struct temporary {
  char path[64] = "/tmp/ogi-phylo-test-input-XXXXXX";
  int fd = ::mkstemp(path);
  temporary(const uint8_t* bytes, size_t size) {
    CHECK(fd >= 0);
    if (size) CHECK(::write(fd, bytes, size) == static_cast<ssize_t>(size));
    if (fd >= 0) ::close(fd);
  }
  ~temporary() { ::unlink(path); }
};

const uint8_t compressed[] = {
  0x1f, 0x8b, 0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0x02, 0xff, 0xcb,
  0x48, 0xcd, 0xc9, 0xc9, 0x57, 0x28, 0xcf, 0x2f, 0xca, 0x49, 0xe1,
  0x02, 0x00, 0x2d, 0x3b, 0x08, 0xaf, 0x0c, 0x00, 0x00, 0x00
};
const uint8_t content[] = "hello world\n";

void reject(const uint8_t* bytes, size_t size, const input_limits& limits,
            errc expected, uint64_t memory_limit = 1024 * 1024) {
  temporary file(bytes, size);
  memory_budget memory(memory_limit);
  error err;
  {
    input_source input;
    CHECK(!input.open(file.path, limits, memory, err));
    CHECK(err.code == expected);
  }
  CHECK(memory.current() == 0);
}

void streams(bool standard_input) {
  temporary file(nullptr, 0);
  CHECK(::unlink(file.path) == 0);
  CHECK(::mkfifo(file.path, 0600) == 0);
  pid_t writer = ::fork();
  CHECK(writer >= 0);
  if (writer < 0) return;
  if (!writer) {
    int fd = ::open(file.path, O_WRONLY);
    if (fd < 0) ::_exit(2);
    // Split the two-byte sniff across writes; FIFO reads may be short.
    if (::write(fd, content, 1) != 1 ||
        ::write(fd, content + 1, sizeof(content) - 2) != static_cast<ssize_t>(sizeof(content) - 2))
      ::_exit(3);
    ::close(fd);
    ::_exit(0);
  }
  int saved_stdin = -1;
  if (standard_input) {
    saved_stdin = ::dup(STDIN_FILENO);
    int fd = ::open(file.path, O_RDONLY);
    CHECK(fd >= 0 && saved_stdin >= 0);
    CHECK(::dup2(fd, STDIN_FILENO) >= 0);
    ::close(fd);
  }
  memory_budget memory;
  error err;
  {
    input_source input;
    CHECK(input.open(standard_input ? "-" : file.path, {.buffer_bytes = 1}, memory, err));
    CHECK(input.view().size == sizeof(content) - 1);
    if (input.view().size == sizeof(content) - 1)
      CHECK(!::memcmp(input.view().data, content, sizeof(content) - 1));
    CHECK(input.metrics().spooled && !input.metrics().compressed);
    CHECK(input.metrics().spool_bytes == sizeof(content) - 1);
  }
  CHECK(memory.current() == 0);
  if (standard_input) {
    CHECK(::dup2(saved_stdin, STDIN_FILENO) >= 0);
    ::close(saved_stdin);
  }
  int status;
  CHECK(::waitpid(writer, &status, 0) == writer && WIFEXITED(status) && WEXITSTATUS(status) == 0);
}
}  // namespace

int main() {
  {
    temporary file(content, sizeof(content) - 1);
    memory_budget memory(0);
    error err;
    input_source input;
    CHECK(input.open(file.path, {}, memory, err));
    CHECK(input.view().size == sizeof(content) - 1);
    CHECK(!::memcmp(input.view().data, content, sizeof(content) - 1));
    CHECK(input.metrics().source_bytes == sizeof(content) - 1);
    CHECK(input.metrics().mapped_bytes == sizeof(content) - 1);
    CHECK(!input.metrics().spooled && !input.metrics().compressed);
    CHECK(!input.open(file.path, {}, memory, err));
    CHECK(memory.peak() == 0);
  }
  {
    temporary file(nullptr, 0);
    memory_budget memory(0);
    error err;
    input_source input;
    CHECK(input.open(file.path, {}, memory, err));
    CHECK(input.view().size == 0 && input.view().data == nullptr);
  }
  reject(content, sizeof(content) - 1, {.max_input_bytes = 3}, errc::resource_limit);
  reject(content, sizeof(content) - 1, {.buffer_bytes = 0}, errc::resource_limit);
  streams(false);
  streams(true);
#ifdef OGI_PHYLO_ZLIB
  const size_t buffer_sizes[] = {1, 2, 64 * 1024};
  for (size_t buffer_size : buffer_sizes) {
    temporary file(compressed, sizeof(compressed));
    memory_budget memory(1024 * 1024);
    error err;
    {
      input_source input;
      bool opened = input.open(file.path, {.buffer_bytes = buffer_size}, memory, err);
      if (!opened) printf("gzip error: %s\n", err.message);
      CHECK(opened);
      CHECK(input.view().size == sizeof(content) - 1);
      if (input.view().size == sizeof(content) - 1)
        CHECK(!::memcmp(input.view().data, content, sizeof(content) - 1));
      CHECK(input.metrics().compressed && input.metrics().spooled);
      CHECK(input.metrics().decoded_bytes == sizeof(content) - 1);
      CHECK(input.metrics().source_bytes == sizeof(compressed));
      CHECK(input.metrics().codec_peak_bytes > 0);
    }
    CHECK(memory.current() == 0);
  }
  {
    uint8_t concatenated[sizeof(compressed) * 2];
    ::memcpy(concatenated, compressed, sizeof(compressed));
    ::memcpy(concatenated + sizeof(compressed), compressed, sizeof(compressed));
    temporary file(concatenated, sizeof(concatenated));
    memory_budget memory;
    error err;
    input_source input;
    CHECK(input.open(file.path, {.buffer_bytes = 3}, memory, err));
    CHECK(input.view().size == 2 * (sizeof(content) - 1));
  }
  reject(compressed, sizeof(compressed) - 1, {}, errc::malformed);
  reject(compressed, 2, {}, errc::malformed);
  reject(compressed, sizeof(compressed), {.max_spool_bytes = 2}, errc::resource_limit);
  reject(compressed, sizeof(compressed), {}, errc::resource_limit, 1024);
  reject(compressed, sizeof(compressed), {.buffer_bytes = 1}, errc::resource_limit, 1024);
  {
    uint8_t bad[sizeof(compressed) + 1];
    ::memcpy(bad, compressed, sizeof(compressed));
    bad[sizeof(compressed)] = 0;
    reject(bad, sizeof(bad), {}, errc::malformed);
    bad[sizeof(compressed) - 8] ^= 1;
    reject(bad, sizeof(compressed), {}, errc::malformed);
  }
#else
  reject(compressed, sizeof(compressed), {}, errc::unsupported);
#endif
  return failures ? 1 : 0;
}
