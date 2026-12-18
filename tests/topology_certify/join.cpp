#include "../../src/larch3_certificate_cli.hpp"
#include "../../src/larch3_certificate_join.hpp"
#include "../../src/topology_certify_verify_internal.hpp"
#include "../../src/topology_certify_wide_write.hpp"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

namespace {
using namespace matsen;
using namespace matsen::larch3;
namespace td = topology_receipt_detail;

void check(bool value, const char* text, int line) {
  if (value) return;
  fprintf(stderr, "joint certificate line %d: %s\n", line, text);
  exit(1);
}
#define CHECK(x) check(bool(x), #x, __LINE__)

constexpr uint64_t cap = 300'000'000;

// Use the 14-site star from production_autonomous.cmake. All sites are
// binary. Rename the last tip to test identity independently of scores.
void star(const char* path, bool foreign) {
  constexpr const char* words[]{
      "00100100100110", "00000010101100", "00001010011110", "11100000110000",
      "01000110111111", "00100000001001", "10011101101110", "10100110111101",
      "01110101001110", "10000110111000", "10011001011110", "11000011000100",
      "00110001000010", "10100101011000"};
  auto* file = fopen(path, "wb");
  CHECK(file);
  const auto emit = [&](const char* data, size_t n) { CHECK(fwrite(data, 1, n, file) == n); };
  emit("\012\006\010\001\020\001\040\002", 8);
  for (int j = 0; j < 14; ++j) {
    int length = j ? 8 : 6;
    for (auto k = 0; k < 14; ++k)
      if (words[j][k] == '1') length += 9;
    CHECK(length <= 127);
    const char edge[]{10, char(length), 8, char(j+2), 16, 2};
    const char slot[]{24, char(j)};
    const char child[]{32, char(j+3)};
    emit(edge, sizeof(edge));
    if (j) emit(slot, sizeof(slot));
    emit(child, sizeof(child));
    for (int k = 0; k < 14; ++k) {
      if (words[j][k] == '0') continue;
      const char step[]{42, 7, 8, char(k+1), 16, 1, 26, 1, 2};
      emit(step, sizeof(step));
    }
  }
  emit("\022\002\010\001\022\002\010\002", 8);
  for (int j = 0; j < 14; ++j) {
    const char node[]{18, 5, 8, char(j+3), 18, 1, char(foreign && j == 13 ? 'Z' : 'A'+j)};
    emit(node, sizeof(node));
  }
  emit("\032\001R\042\016" "CCCCCCCCCCCCCC", 19);
  CHECK(!fclose(file));
}

void seed(const char* dir, bool foreign) {
  star("input.pb", foreign);
  certificate_options options{};
  options.source = "input.pb";
  options.witness = options.source;
  options.out = dir;
  options.improve = false;
  options.work = cap;
  certificate_result r{};
  error err{};
  CHECK(certify_directory(options, r, err));
  CHECK(r.verified.lower_bound >= 30 && r.verified.upper_available);
}

// A bridge charges each of its sites and releases one unit of occurrence
// capacity per observed block label. Use the actual first block so the
// check is independent of which starting partition wins.
uint64_t width{}, excess{};
void part(unsigned index, uint64_t denominator, bool foreign = false,
          unsigned prime = 0, bool corrupt = false) {
  char file[128];
  snprintf(file, sizeof(file), "part-%u/source.pb", index);
  star(file, foreign);
  snprintf(file, sizeof(file), "part-%u/witness.pb", index);
  star(file, foreign);
  memory_budget memory;
  topology_bound_meter work{cap};
  error err{};
  buffer<uint8_t> bytes{memory};
  CHECK(td::load_bytes(foreign ? "other/proof.txt" : "seed/proof.txt", bytes, work, err));
  td::frame original{memory};
  CHECK(original.read({reinterpret_cast<const char*>(bytes.data()), bytes.size()}, "S", memory, work, err));
  td::claim claim{};
  CHECK(claim.decode(original, err) && claim.base == 14);
  uint64_t local_width{}, lower{};
  for (const auto& item : original.rows) {
    if (item.kind != td::row_kind::structure) continue;
    td::fields block{memory};
    CHECK(block.parse(item.payload, item.offset, work, err));
    CHECK(block.number("width", local_width, err) && block.number("lower", lower, err));
    break;
  }
  CHECK(local_width > 0 && lower > local_width);
  if (!foreign) {
    width = local_width;
    excess = lower - width;
  }
  td::wide_recipe recipe{memory};
  CHECK(recipe.primitives.push({hybrid_kind::bridge, 0}, err));
  CHECK(recipe.selection.push({0, {1, denominator}}, err));
  hybrid_packing packing{memory};
  packing.numerator = 14 * denominator + (lower - local_width) + unsigned(corrupt);
  packing.denominator = denominator;
  snprintf(file, sizeof(file), "part-%u/proof.txt", index);
  auto* stream = fopen(file, "wb");
  CHECK(stream);
  CHECK(td::write_widened(ogi::io::stdio_sink(stream), original, claim, recipe, packing, prime, 0,
                           memory, work, err));
  CHECK(!fclose(stream));
}

struct text {
  char data[4096]{};
  size_t used{};
  ogi::io::byte_sink sink() {
    return {this, [](void* ptr, ogi::string_view s) noexcept {
      auto& t = *static_cast<text*>(ptr);
      if (s.size() >= sizeof(t.data) - t.used) return false;
      for (auto c : s) t.data[t.used++] = c;
      return true;
    }};
  }
};

void run() {
  CHECK(!mkdir("part-0", 0700) && !mkdir("part-1", 0700) && !mkdir("part-2", 0700));
  seed("seed", false);
  seed("other", true);
  memory_budget memory;
  joint_certificate_result r{};
  error err{};
  const auto write = [&](uint64_t count) {
    topology_bound_meter work{cap};
    const bool ok = write_joint_certificate(".", count, memory, work, r, err);
    CHECK(!memory.current() && work.used <= cap);
    CHECK(ok ? r.work == work.used && err.code == errc::none : !r.lower && err.code != errc::none);
    return ok;
  };
  const auto verify = [&](uint64_t limit, uint64_t bytes, uint64_t deadline = 0) {
    memory_budget mem{bytes};
    topology_bound_meter work{limit};
    work.deadline_ns = deadline;
    const bool ok = verify_joint_certificate(".", mem, work, r, err);
    CHECK(!mem.current() && work.used <= limit && mem.peak() <= bytes);
    CHECK(ok ? r.work == work.used && r.peak_bytes == mem.peak() : !r.parts && !r.lower && !r.denominator);
    return ok;
  };
  CHECK(!write(1) && !write(0) && !write(2));
  part(0, 2);
  part(1, 3);
  part(2, 5);
  CHECK(!write(3) && err.offset > 0 && !strcmp(err.message, "joint site capacity exceeded"));
  part(2, 6, true);
  CHECK(!write(3) && strstr(err.message, "observation"));
  part(2, 6, false, 2);
  CHECK(!write(3));
  part(2, 6, false, 0, true);
  CHECK(!write(3) && access("JOIN.txt", F_OK));
  part(2, 6);
  CHECK(write(3));
  CHECK(r.parts == 3 && r.sites == 14 && r.shared == width && r.base == 14 && r.numerator == 14 + excess &&
        r.denominator == 1 && r.lower == 14 + excess && r.upper_available);
  const auto expected = r;
  CHECK(!write(2)); // Cannot replace an existing manifest.
  CHECK(verify(cap, 1 << 26));
  CHECK(r.lower == expected.lower && !strcmp(r.manifest_sha256, expected.manifest_sha256));
  const auto spent = r.work, peak = r.peak_bytes;
  CHECK(verify(spent, peak));
  CHECK(!verify(spent - 1, peak));
  CHECK(!verify(spent, peak - 1));
  CHECK(!verify(cap, 1 << 26, 1));

  star("part-0/witness.pb", true);
  CHECK(!verify(cap, 1 << 26));
  star("part-0/witness.pb", false);
  // Replacing a part by a valid cheaper proof must invalidate its pin.
  part(2, 12);
  CHECK(!verify(cap, 1 << 26));
  // Each subreceipt separately rounds its packing to 15. The true
  // joint charge is only 14 + 1/2 and its ceiling is also 15.
  part(0, 3 * excess);
  part(1, 6 * excess);
  CHECK(!unlink("JOIN.txt") && write(2));
  CHECK(r.lower == 15 && r.numerator == 29 && r.denominator == 2);
  CHECK(verify(cap, 1 << 26));
  char cmd[] = "larch3", sub[] = "verify", opt[] = "--joint", root[] = ".";
  char* args[]{cmd, sub, opt, root, opt, root};
  text output;
  CHECK(!joint_certificate_cli(4, args, output.sink(), {}));
  CHECK(strstr(output.data, "\"lower_bound\":15") && strstr(output.data, "\"parts\":2"));
  CHECK(joint_certificate_cli(6, args, {}, {}) == 2);
  auto* file = fopen("JOIN.txt", "ab");
  CHECK(file && fputs("extra\n", file) >= 0 && !fclose(file));
  CHECK(!verify(cap, 1 << 26));
  file = fopen("JOIN.txt", "wb");
  CHECK(file && fputs("LARCH3_JOIN 2 2\n", file) >= 0 && !fclose(file));
  CHECK(!verify(cap, 1 << 26));
  CHECK(!unlink("JOIN.txt") && !unlink("input.pb"));
  const char* dirs[]{"part-0", "part-1", "part-2", "seed", "other"};
  for (const auto* dir : dirs) {
    char name[128];
    const char* files[]{"proof.txt", "source.pb", "witness.pb", "RESULT.json"};
    for (const auto* entry : files) {
      snprintf(name, sizeof(name), "%s/%s", dir, entry);
      if (!access(name, F_OK)) CHECK(!unlink(name));
    }
    CHECK(!rmdir(dir));
  }
}
} // namespace

int main() {
  char dir[] = "joint-certificate-XXXXXX";
  CHECK(mkdtemp(dir) && !chdir(dir));
  run();
  CHECK(!chdir("..") && !rmdir(dir));
}
