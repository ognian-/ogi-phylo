#include "larch3_joint_snapshot.hpp"

#include <ogi/c_string_build.hpp>
#include <ogi/format.hpp>
#include <ogi/io/owned_readonly_file.hpp>
#include <ogi/io/prepared_output.hpp>
#include <ogi/parse_decimal_u64.hpp>

namespace matsen::larch3 {
namespace {
namespace io = ogi::io;
using ogi::string_view;
using path = char[4096];

bool name(path& out, const char* dir, const char* leaf, error& err) noexcept {
  const string_view parts[]{dir, "/", leaf};
  return bool(ogi::try_build_c_string(out, sizeof(out), parts, 3)) ||
         fail(err, errc::overflow, 0, "grammar commit path too long");
}

bool hash(ogi::span<const uint8_t> bytes, char (&out)[65]) noexcept {
  ogi::sha256_digest digest{};
  if (!ogi::sha256(bytes, digest)) return false;
  constexpr char hex[] = "0123456789abcdef";
  for (size_t i = 0; i < sizeof(digest.bytes); ++i) {
    out[2*i] = hex[digest.bytes[i] >> 4];
    out[2*i+1] = hex[digest.bytes[i] & 15];
  }
  out[64] = 0;
  return true;
}

bool mapped(io::owned_readonly_file& file, const char* dir, const char* leaf,
            uint64_t limit, topology_bound_meter& work, error& err) noexcept {
  path input{};
  io::readonly_file_status s{};
  if (!name(input, dir, leaf, err)) return false;
  if (file.open_readonly(input, true) || file.inspect(s) || !s.regular || s.negative_size || !s.bytes)
    return fail(err, errc::io, 0, "missing or invalid grammar file");
  if (s.bytes > limit)
    return fail(err, errc::malformed, s.bytes, "grammar file exceeds the snapshot format limit");
  if (!work.take(s.bytes))
    return fail(err, errc::resource_limit, s.bytes, "grammar digest exceeds intake budget");
  return !file.map_readonly(s.bytes) || fail(err, errc::io, 0, "could not read grammar file");
}

// Closed, canonical encoding. Parse only the six decimal fields and
// regenerate the entire envelope from the staged native files on restore.
struct envelope {
  char data[512]{};
  size_t used{};

  bool put(string_view s) noexcept {
    if (s.size() > sizeof(data)-used) return false;
    for (size_t i = 0; i < s.size(); ++i) data[used++] = s[i];
    return true;
  }
  bool encode(grammar_commit& c, const char* dir, topology_bound_meter& work, error& err) noexcept {
    const auto pin = [&](const char* leaf, char (&out)[65]) noexcept {
      io::owned_readonly_file file;
      if (!mapped(file, dir, leaf, uint64_t{512} << 20, work, err)) return false;
      return (hash(file.view(), out) && !file.finish()) ||
             fail(err, errc::io, 0, "could not digest grammar file");
    };
    if (!pin("source.pb", c.source) || !pin("witness.pb", c.witness) || !pin("trace.jsonl", c.trace))
      return false;
    if (!work.take(0)) return fail(err, errc::resource_limit, 0, "grammar intake deadline");
    if (!put("LARCH3-G1")) return false;
    const uint64_t numbers[]{c.epoch, c.generation, c.total, c.ua, c.nodes, c.edges};
    for (const auto value : numbers) {
      char digits[20];
      const auto n = ogi::try_format_decimal_u64_padded(digits, sizeof(digits), value, 1);
      if (!n || !put(" ") || !put({digits,*n})) return false;
    }
    return (put("\n") && put(c.source) && put("\n") && put(c.witness) && put("\n") && put(c.trace) &&
            put("\n") && hash({reinterpret_cast<const uint8_t*>(data),used}, c.checksum) &&
            put(c.checksum) && put("\n")) || fail(err, errc::overflow, 0, "grammar manifest overflow");
  }
};
} // namespace

void grammar_commit::fields(io::json_writer& j) const noexcept {
  j.field("epoch", epoch).field("generation", generation).field("total", total).field("ua", ua)
   .field("nodes", nodes).field("edges", edges).field("source_sha256", source)
   .field("witness_sha256", witness).field("trace_sha256", trace).field("commit_sha256", checksum);
}

bool grammar_commit::publish(const char* dir, topology_bound_meter& work, error& err) noexcept {
  envelope text{};
  path target{}, temporary{};
  if (!text.encode(*this, dir, work, err) || !name(target, dir, "COMMIT.txt", err) ||
      !name(temporary, dir, ".COMMIT.XXXXXX", err)) return false;
  io::prepared_output file{};
  uint8_t storage[1024];
  return (!file.create_temporary(target, temporary) && !file.bind_buffer({storage, sizeof(storage)}) &&
          !file.raw({reinterpret_cast<const uint8_t*>(text.data),text.used}) &&
          !file.finish() && !file.publish_no_replace()) ||
          fail(err, errc::io, 0, "could not publish grammar commit");
}

bool grammar_commit::read(const char* dir, topology_bound_meter& work, error& err) noexcept {
  envelope text{};
  io::owned_readonly_file file;
  if (!mapped(file, dir, "COMMIT.txt", sizeof(text.data), work, err)) return false;
  const string_view bytes{reinterpret_cast<const char*>(file.view().data),file.view().size()};
  const auto invalid = [&]() noexcept { return fail(err, errc::invalid_graph, 0, "grammar commit mismatch"); };
  size_t pos = sizeof("LARCH3-G1");
  uint64_t* numbers[]{&epoch, &generation, &total, &ua, &nodes, &edges};
  for (auto dest : numbers) {
    const auto start = pos;
    while (pos < bytes.size() && bytes[pos] >= '0' && bytes[pos] <= '9') ++pos;
    if (pos == start || pos == bytes.size() ||
        !ogi::parse_decimal_u64({bytes.data()+start, pos-start}, *dest)) return invalid();
    ++pos;
  }
  if (!text.encode(*this, dir, work, err)) return false;
  return (bytes == string_view{text.data,text.used} && !file.finish()) || invalid();
}
} // namespace matsen::larch3
