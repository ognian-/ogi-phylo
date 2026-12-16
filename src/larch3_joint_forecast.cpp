#include "larch3_joint_forecast.hpp"
#include "larch3_joint_temporal.hpp"

#include <ogi/io/owned_readonly_file.hpp>
#include <ogi/io/text_output.hpp>
#include <ogi/parse_decimal_u64.hpp>

namespace matsen::larch3 {
namespace {
namespace io = ogi::io;
constexpr uint64_t max_file = 512ULL << 20;
constexpr char usage[]{"expected FILE [--deeper] [--work N] [--bytes N]"};

int invalid(io::byte_sink out, const char* message) noexcept {
  if (out.write("joint --forecast failed, ") && out.write(message) && out.write("\n"))
    (void)out.flush();
  return 2;
}

struct reader {
  ogi::string_view text;
  size_t position{};

  static bool space(char c) noexcept {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
  }

  ogi::string_view token() noexcept {
    while (position < text.size() && space(text[position])) ++position;
    const auto start = position;
    while (position < text.size() && !space(text[position])) ++position;
    return text.substr(start, position - start);
  }

  bool number(uint64_t& value, uint64_t lo, uint64_t hi) noexcept {
    return ogi::parse_decimal_u64(token(), value) && value >= lo && value <= hi;
  }

  bool sequence(uint8_t* dest, size_t sites) noexcept {
    // Character index is the Fitch set, in A,C,G,T bit order.
    constexpr ogi::string_view iupac{"-ACMGRSVTWYHKDBN"};
    const auto row = token();
    if (row.size() != sites) return false;
    for (size_t i = 0; i < sites; ++i) {
      const auto mask = iupac.find(row[i]);
      if (!mask || mask == ogi::string_view::npos) return false;
      dest[i] = static_cast<uint8_t>(mask);
    }
    return true;
  }
};

struct row {
  temporal::quote value{};
  uint64_t work{};
};

struct batch {
  memory_budget& memory;
  topology_bound_meter& work;
  buffer<row> results{memory};
  uint64_t unique{}, setup{}, bytes{};

  bool compute(const char* path, bool deeper, error& err) noexcept {
    io::owned_readonly_file file;
    io::readonly_file_status s{};
    if (file.open_readonly(path, true) || file.inspect(s) || !s.regular ||
        s.negative_size || !s.bytes || s.bytes > max_file)
      return fail(err, errc::io, 0, "expected nonempty regular file of at most 512 MiB");
    bytes = s.bytes;
    // Scan each byte once to identify tokens and once to decode their values.
    if (!work.take(2 * bytes)) return false;
    if (file.map_readonly(bytes)) return fail(err, errc::io, 0, "cannot map forecast file");
    reader input{{reinterpret_cast<const char*>(file.view().data), file.view().size()}};
    uint64_t tips{}, sites{}, trees{};
    if (input.token() != "forecast1" || !input.number(tips, 2, 1'000'000) ||
        !input.number(sites, 1, 100'000'000) || !input.number(trees, 1, 1'000'000))
      return fail(err, errc::malformed, 0, "invalid forecast dimensions or version");
    // All products below fit under the declared dimension caps. Reject
    // impossible lengths before allocating any caller-sized storage.
    const auto cells = (tips + 1) * sites;
    if (cells + 2 * (tips - 1) * trees > bytes)
      return fail(err, errc::malformed, 0, "truncated forecast file");
    buffer<uint8_t> masks{memory};
    buffer<temporal::node> tree{memory, true};
    if (!work.take(cells + tips + trees) || !masks.resize(cells, err) ||
        !tree.resize(tips - 1, err) || !results.resize(trees, err)) return false;
    for (size_t i = 0; i <= tips; ++i)
      if (!input.sequence(masks.data() + i * sites, sites))
        return fail(err, errc::malformed, i, "expected one uppercase IUPAC row per sequence");
    temporal::bank cache{memory};
    if (!cache.prepare(tips, sites, masks.data(), work, err)) return false;
    setup = work.used;
    for (size_t i = 0; i < trees; ++i) {
      const auto before = work.used;
      if (!work.take(tips - 1)) return false;
      for (size_t j = 0; j < tips - 1; ++j) {
        uint64_t left{}, right{};
        if (!input.number(left, 0, tips + j - 1) || !input.number(right, 0, tips + j - 1))
          return fail(err, errc::malformed, i, "invalid ordered pair of tree children");
        tree[j] = {static_cast<uint32_t>(left), static_cast<uint32_t>(right)};
      }
      auto& r = results[i];
      if (!cache.forecast(tree.data(), deeper, r.value, work, err)) return false;
      if (!r.value.reused) ++unique;
      r.work = work.used - before;
    }
    if (!input.token().empty()) return fail(err, errc::malformed, trees, "extra forecast input");
    return !file.finish() || fail(err, errc::io, 0, "cannot close forecast input");
  }

  // Delay all output until every tree and trailing token has been checked.
  bool report(io::byte_sink out) const noexcept {
    const auto field = [&](const char* key, uint64_t value) noexcept {
      return out.write(key) && io::decimal_u64(out, value);
    };
    for (size_t i = 0; i < results.size(); ++i) {
      const auto& q = results[i].value;
      if (!field("forecast_tree index=", i) || !field(" start=", q.start) ||
          !field(" sixth=", q.sixth) || !field(" terminal=", q.terminal) ||
          !field(" low=", q.low) || !field(" high=", q.high) ||
          !field(" sum=", q.sum) || !field(" ties=", q.ties) ||
          !field(" offers=", q.offers) || !field(" second_offers=", q.second_offers) ||
          !field(" deep_gain=", q.deep_gain) || !field(" edges=", q.edges) ||
          !field(" hits=", q.hits) || !field(" misses=", q.misses) ||
          !field(" cached=", q.reused) || !field(" work=", results[i].work) ||
          !out.write("\n")) return false;
    }
    return field("forecast_stop trees=", results.size()) && field(" unique=", unique) &&
           field(" work=", work.used) && field(" peak_bytes=", memory.peak()) &&
           field(" bytes_in=", bytes) && field(" setup_work=", setup) && out.write("\n") && out.flush();
  }
};
} // namespace

int forecast_cli(int argc, char** argv, io::byte_sink output, io::byte_sink diagnostics) noexcept {
  if (argc < 4 || !*argv[3]) return invalid(diagnostics, usage);
  uint64_t limit{}, bytes{};
  bool deeper{};
  for (int i = 4; i < argc; ++i) {
    const ogi::string_view option{argv[i]};
    if (option == "--deeper" && !deeper) {
      deeper = true;
      continue;
    }
    auto* value = option == "--work" ? &limit : option == "--bytes" ? &bytes : nullptr;
    if (!value || *value || ++i == argc || !ogi::parse_decimal_u64(argv[i], *value) || !*value)
      return invalid(diagnostics, usage);
  }
  memory_budget memory{bytes ? bytes : 512ULL << 20};
  topology_bound_meter work{limit ? limit : 500'000'000};
  batch run{memory, work};
  error err{};
  if (!run.compute(argv[3], deeper, err)) {
    if (work.stop == topology_bound_stop::work_limit) return invalid(diagnostics, "work limit");
    return invalid(diagnostics, err.code == errc::none ? "invalid forecast" : err.message);
  }
  return run.report(output) ? 0 : 2;
}
} // namespace matsen::larch3
