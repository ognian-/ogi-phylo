// Exact price / minimum archive traceback on a finite named split grammar.
// A charged split costs one only when used. Child spans are disjoint, so
// separate subtrees of one witness can never double-charge the same split.
#include "larch3_retain_splits.hpp"
#include "topology_family_commands.hpp"
#include <ogi/c_string_build.hpp>

namespace matsen::larch3 {
namespace {

using family_commands::write_uint;
using ogi::io::byte_sink;
using ogi::string_view;
constexpr size_t nil = SIZE_MAX;

struct reader {
  string_view text;
  static bool space(char c) noexcept {
    return c == '\n' || topology_receipt_detail::blank(c);
  }
  string_view next() noexcept {
    size_t i = 0;
    while (i < text.size() && space(text[i])) ++i;
    size_t j = i;
    while (j < text.size() && !space(text[j])) ++j;
    auto word = text.substr(i, j-i);
    text = text.substr(j);
    return word;
  }
  bool number(size_t& result) noexcept {
    uint64_t value{};
    if (!ogi::parse_decimal_u64(next(), value) || value > SIZE_MAX) return false;
    result = size_t(value);
    return true;
  }
};

unsigned nibble(char c) noexcept {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  return 16;
}

struct split { size_t m, a, b, paid; };
struct span { size_t first{}, end{}; };
struct response { size_t head{nil}; };
struct point {
  uint64_t cost;
  size_t used, rule, left, right, next{nil};
};

struct chart {
  memory_budget memory{uint64_t{384} << 20};
  error err{};
  topology_bound_meter work{.limit = 2'000'000'000};
  size_t tips{}, sites{}, count{}, limit{}, cap{}, words{}, joins{}, pairs{}, refs{};
  buffer<split> rules{memory};
  buffer<span> spans{memory};
  buffer<response> rows{memory};
  buffer<point> items{memory};
  buffer<uint64_t> masks{memory};
  buffer<uint8_t> states{memory}, reference{memory}, scratch{memory};
  buffer<size_t> trace{memory};
  size_t best{nil}, winner{nil};
  uint64_t value{};

  uint64_t* mask(size_t i) noexcept { return masks.data() + words*i; }
  int compare(size_t a, size_t b) noexcept {
    for (size_t j = words; j--;) {
      const auto x = mask(a)[j], y = mask(b)[j];
      if (x != y) return x < y ? -1 : 1;
    }
    return 0;
  }
  // Singleton masks are implicit. Each non-tip is given explicitly,
  // even if pruning will eventually make it unreachable.
  bool clades(reader& input) noexcept {
    words = (tips + 63) / 64;
    if (count > SIZE_MAX / words || !work.take(count*words) ||
        !masks.resize(count*words, err) || !spans.resize(count, err)) return false;
    for (size_t i = 0; i < tips; ++i) mask(i)[i/64] = uint64_t{1} << (i%64);
    for (size_t i = tips; i < count; ++i) {
      auto hex = input.next();
      if (hex.empty() || hex.size() > (tips+3)/4 || hex[0] == '0') return false;
      unsigned bits{};
      for (size_t j = 0; j < hex.size(); ++j) {
        const auto d = nibble(hex[hex.size()-1-j]);
        if (d >= 16) return false;
        bits += __builtin_popcount(d);
        mask(i)[j/16] |= uint64_t{d} << (4*(j%16));
      }
      if (bits < 2 || (tips%64 && mask(i)[words-1] >> (tips%64)) ||
          (i > tips && compare(i-1, i) >= 0)) return false;
      if (i+1 == count && bits != tips) return false;
    }
    return true;
  }

  bool read(reader& input) noexcept {
    size_t n{};
    if (!input.number(tips) || tips < 2 || tips > 1'000'000 ||
        !input.number(sites) || sites < 1 || sites > 100'000'000 ||
        !input.number(count) || count <= tips || count > 10'000'000 ||
        !input.number(n) || n > 10'000'000 ||
        !input.number(limit) || !input.number(cap) ||
        !work.take((tips+1)*uint64_t(sites)) ||
        !reference.resize(sites, err) || !scratch.resize(sites, err) ||
        !states.resize(tips*sites, err) || !rows.resize(tips, err) ||
        !items.resize(tips, err) || !rules.resize(n, err)) return false;
    for (size_t i = 0; i <= tips; ++i) {
      auto seq = input.next();
      if (seq.size() != sites) return false;
      auto* dest = i ? states.data() + (i-1)*sites : reference.data();
      for (size_t j = 0; j < sites; ++j) {
        const unsigned d = nibble(seq[j]);
        if (d != 1 && d != 2 && d != 4 && d != 8) return false;
        dest[j] = uint8_t(d);
      }
    }
    if (!clades(input)) return false;
    for (size_t i = 0; i < tips; ++i) {
      spans[i] = {i, i+1};
      rows[i].head = i;
      items[i] = {0, 0, nil, nil, nil};
    }
    // Require canonical span / numeric left-child order and a unique
    // unordered partition. A child mask completely determines its sibling.
    for (size_t i = 0; i < n; ++i) {
      auto& [m, a, b, paid] = rules[i];
      if (!input.number(m) || !input.number(a) || !input.number(b) ||
          !input.number(paid) || paid > 1 || m >= count || m < tips ||
          a >= m || b >= m || !work.take(words * 3) || compare(a, b) >= 0) return false;
      if (i && (m < rules[i-1].m || (m == rules[i-1].m && compare(a, rules[i-1].a) <= 0)))
        return false;
      for (size_t j = 0; j < words; ++j)
        if ((mask(a)[j] & mask(b)[j]) || (mask(a)[j] | mask(b)[j]) != mask(m)[j]) return false;
    }
    return true;
  }

  const uint8_t* state(size_t i) const noexcept { return states.data() + i*sites; }
  int order(const uint8_t* a, const uint8_t* b) const noexcept {
    for (size_t j = 0; j < sites; ++j)
      if (a[j] != b[j]) return a[j] < b[j] ? -1 : 1;
    return 0;
  }
  uint64_t join(const uint8_t* a, const uint8_t* b) noexcept {
    uint64_t delta = 0;
    for (size_t j = 0; j < sites; ++j) {
      const auto z = a[j] & b[j];
      scratch[j] = uint8_t(z ? z : a[j] | b[j]);
      delta += !z;
    }
    return delta;
  }
  bool find(size_t first, size_t& id) noexcept {
    for (id = first; id < rows.size(); ++id) {
      if (!work.take(sites)) return false;
      if (!order(scratch.data(), state(id))) return true;
    }
    if (!work.take(sites) || !rows.push({}, err)) return false;
    for (auto v : scratch) if (!states.push(v, err)) return false;
    return true;
  }

  // Keep the nondominated envelope in ascending storage order. An
  // identical response admits every exterior of the displaced point.
  // Descendants have already been finalized before any parent reads them.
  bool offer(size_t id, point candidate) noexcept {
    size_t previous = nil, p = rows[id].head;
    while (p != nil && items[p].used <= candidate.used) {
      if (!work.take()) return false;
      if (items[p].cost <= candidate.cost) return true;
      if (items[p].used == candidate.used) break;
      previous = p;
      p = items[p].next;
    }
    while (p != nil && items[p].cost >= candidate.cost) {
      if (!work.take()) return false;
      p = items[p].next;
    }
    candidate.next = p;
    const auto index = items.size();
    if (!items.push(candidate, err)) return false;
    if (previous == nil) rows[id].head = index;
    else items[previous].next = index;
    return true;
  }

  bool solve() noexcept {
    size_t pos{};
    for (size_t m = tips; m < count; ++m) {
      auto& bucket = spans[m];
      bucket.first = rows.size();
      for (; pos < rules.size() && rules[pos].m == m; ++pos) {
        const auto& r = rules[pos];
        for (size_t i = spans[r.a].first; i < spans[r.a].end; ++i) {
          if (rows[i].head == nil) continue;
          for (size_t j = spans[r.b].first; j < spans[r.b].end; ++j) {
            if (!work.take()) return false;
            if (rows[j].head == nil) continue;
            if (!work.take(sites)) return false;
            ++joins;
            const auto delta = join(state(i), state(j));
            size_t id{};
            if (!find(bucket.first, id)) return false;
            for (auto a = rows[i].head; a != nil; a = items[a].next)
              for (auto b = rows[j].head; b != nil; b = items[b].next) {
                if (pairs == cap || !work.take()) return false;
                ++pairs;
                const auto n = items[a].used + items[b].used + r.paid;
                if (n <= limit && !offer(id, {items[a].cost + items[b].cost + delta, n, pos, a, b}))
                  return false;
              }
          }
        }
      }
      bucket.end = rows.size();
    }
    for (size_t i = spans[count-1].first; i < rows.size(); ++i) {
      if (rows[i].head == nil) continue;
      if (!work.take(sites)) return false;
      ++refs;
      auto delta = join(state(i), reference.data());
      for (auto p = rows[i].head; p != nil; p = items[p].next) {
        if (!work.take(sites)) return false;
        auto total = delta + items[p].cost;
        if (best == nil || total < value ||
            (total == value && (items[p].used < items[best].used ||
             (items[p].used == items[best].used && order(state(i), state(winner)) < 0)))) {
          value = total;
          best = p;
          winner = i;
        }
      }
    }
    if (best == nil) return true;
    size_t paid{};
    if (!trace.push(best, err)) return false;
    for (size_t k = 0; k < trace.size(); ++k) {
      const auto& x = items[trace[k]];
      if (!work.take() || k >= 2*tips-1) return false;
      if (x.rule != nil) {
        paid += rules[x.rule].paid;
        if (!trace.push(x.left, err) || !trace.push(x.right, err)) return false;
      }
    }
    return trace.size() == 2*tips-1 && paid == items[best].used;
  }

  bool emit(byte_sink sink, size_t job, bool done) noexcept {
    auto field = [&](uint64_t x) noexcept { return sink.write("\t") && write_uint(sink, x); };
    if (!write_uint(sink, job) ||
        !sink.write(!done ? "\tstopped" : best == nil ? "\tempty" : "\tok")) return false;
    if (done && best != nil) {
      if (!field(value) || !field(items[best].used)) return false;
    } else if (!sink.write("\t-\t-")) return false;
    if (!field(pairs) || !field(joins) || !field(refs) || !field(work.used) ||
        !field(memory.peak()) || !sink.write("\t")) return false;
    if (!done || best == nil) return sink.write("-\n");
    bool first = true;
    for (auto i : trace) {
      auto id = items[i].rule;
      if (id == nil) continue;
      if ((!first && !sink.write(",")) || !write_uint(sink, id)) return false;
      first = false;
    }
    return sink.write("\n");
  }
};

bool execute(reader input, byte_sink sink) noexcept {
  size_t n{};
  if (input.next() != "retain-v1" || !input.number(n) || !n ||
      !sink.write("job\tstatus\tprice\treserved\tproducts\tjoins\troot\twork\tpeak\ttrace\n"))
    return false;
  for (size_t i = 0; i < n; ++i) {
    chart c;
    if (!c.read(input)) return false;
    bool complete = c.solve();
    if (!c.emit(sink, i, complete)) return false;
  }
  return input.next().empty();
}

// A malformed final task must not leave the earlier rows looking like
// a successful batch. Charge this buffer against the input budget.
struct receipt {
  buffer<char> text;
  error& err;
  static bool collect(void* context, string_view value) noexcept {
    auto& out = *static_cast<receipt*>(context);
    for (auto c : value) if (!out.text.push(c, out.err)) return false;
    return true;
  }
};

} // namespace

int larch3_retain_splits(int argc, char** argv, byte_sink output, byte_sink diagnostics) noexcept {
  if (argc != 4) {
    bool help = argc == 3 && string_view{argv[2]} == "--help";
    auto sink = help ? output : diagnostics;
    bool ok = sink.write("larch3 retain-splits PROBLEMS RECEIPT\n"
                         "Read a retain-v1 batch of priced split grammars and write a new TSV file.\n"
                         "For each grammar minimize score, then storage, under its slot limit.\n"
                         "See publication/T19.md for the input format and interpretation of stopped rows.\n")
              && sink.flush();
    return help && ok ? 0 : 2;
  }
  memory_budget memory{uint64_t{256} << 20};
  topology_bound_meter load{.limit = uint64_t{1} << 30};
  buffer<uint8_t> bytes{memory};
  error err;
  if (!topology_receipt_detail::load_bytes(argv[2], bytes, load, err)) return 2;
  reader r{{reinterpret_cast<const char*>(bytes.data()), bytes.size()}};
  receipt result{buffer<char>{memory}, err};
  if (!execute(r, {&result, receipt::collect, nullptr})) return 2;
  uint8_t block[32768];
  ogi::io::prepared_output file{};
  char tmp[4096];
  const string_view parts[]{argv[3], ".XXXXXX"};
  if (!ogi::try_build_c_string(tmp, sizeof(tmp), parts, 2) ||
      file.create_temporary(argv[3], tmp) || file.bind_buffer({block, sizeof(block)}) ||
      !ogi::io::buffered_writer_sink(file).write({result.text.data(), result.text.size()}) ||
      file.finish() || file.publish_no_replace()) return 2;
  return 0;
}

} // namespace matsen::larch3
