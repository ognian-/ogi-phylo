#include "topology_family_seed.hpp"

#include <ogi/sha256.hpp>

namespace matsen::larch3::family_commands {
namespace {

constexpr string_view header =
    "node\tleaf\tparent\tsite\tbranch\trequired\tforbidden\tmass\tarity\ttypes\tmax_cells"
    "\tactive\tconstant\tlp_rejected\tprojection_rejected\tsplit\tstatus\tscore\ttrees\n";

bool pinned(run& job, string_view plan, string_view table) noexcept {
  if (plan.size() > SIZE_MAX - table.size() || plan.size() + table.size() > UINT64_MAX / 8)
    return fail(job.err, errc::overflow, 0, "adaptive seed extent overflows");
  const auto size = plan.size() + table.size();
  buffer<uint8_t> bytes{job.memory, true};
  if (!job.work.take(size) || !bytes.resize(size, job.err) || !job.work.take(size)) return false;
  __builtin_memcpy(bytes.data(), plan.data(), plan.size());
  if (!table.empty()) __builtin_memcpy(bytes.data() + plan.size(), table.data(), table.size());
  ogi::sha256_digest hash{};
  hash_text computed{};
  if (!job.work.take(size) || !ogi::sha256({bytes.data(), bytes.size()}, hash)) return false;
  format_hash(hash, computed);
  return string_view{computed} == string_view{job.opts.extend} ||
         fail(job.err, errc::invalid_graph, 0, "adaptive seed digest mismatch");
}

// Large diagnostic counts are checked as text only. No mass or score
// from this table is transferred to the new search.
bool positive(string_view text) noexcept {
  if (text.empty() || text[0] == '0') return false;
  for (auto c : text)
    if (c < '0' || c > '9') return false;
  return true;
}

bool number(string_view text, uint64_t& value) noexcept {
  if (text.empty() || (text.size() > 1 && text[0] == '0')) return false;
  value = 0;
  for (auto c : text) {
    if (c < '0' || c > '9') return false;
    const auto digit = unsigned(c - '0');
    if (value > (UINT64_MAX - digit) / 10) return false;
    value = value * 10 + digit;
  }
  return true;
}

struct entry {
  uint64_t leaf, split;
  string_view required, forbidden, added{};
  unsigned branches{};
};

// The adaptive writer copies a parent's two lists verbatim and appends
// the same mask on opposite sides in its two complementary children.
bool extension(string_view list, string_view prefix, string_view& extra) noexcept {
  if (prefix != "-") {
    if (list.size() <= prefix.size() || !list.starts_with(prefix) || list[prefix.size()] != ',')
      return false;
    list = list.substr(prefix.size() + 1);
  }
  extra = list;
  return !extra.empty() && extra != "-" && !extra.contains(',');
}

struct reader {
  run& job;
  const size_t tips, words;
  topology_bound_meter& work{job.work};
  error& err{job.err};
  adaptive_inputs output{job.memory};
  buffer<entry> nodes{job.memory, true};
  buffer<uint64_t> required{job.memory, true}, forbidden{job.memory, true};
  uint64_t last_root{};
  bool branching{};

  bool invalid(const char* explanation) noexcept {
    return fail(err, errc::invalid_graph, nodes.size() + 1, explanation);
  }

  template <class T>
  bool push(buffer<T>& values, const T& value) noexcept {
    return work.take() && (values.size() < values.capacity() || work.take(values.size())) &&
           values.push(value, err);
  }

  bool masks(string_view text, buffer<uint64_t>& out) noexcept {
    out.clear();
    if (text == "-") return true;
    for (;;) {
      const auto comma = text.find(',');
      const auto item = text.substr(0, comma);
      if (item.empty() || item[0] == '0' || item.size() > (tips - 1) / 4 + 1)
        return invalid("invalid adaptive mask width");
      const auto start = out.size();
      for (size_t w = 0; w < words; ++w)
        if (!push(out, uint64_t{})) return false;
      for (size_t i = 0; i < item.size(); ++i) {
        const auto c = item[item.size() - i - 1];
        unsigned digit{};
        if (c >= '0' && c <= '9') digit = unsigned(c - '0');
        else if (c >= 'a' && c <= 'f') digit = unsigned(c - 'a') + 10;
        else return invalid("invalid adaptive mask digit");
        out[start + i / 16] |= uint64_t{digit} << (4 * (i % 16));
      }
      size_t size{};
      if (!work.take(words)) return false;
      for (size_t w = 0; w < words; ++w) size += __builtin_popcountll(out[start + w]);
      if (size < 2 || size >= tips || (tips % 64 && (out[start + words - 1] >> (tips % 64))))
        return invalid("expected a proper adaptive clade");
      if (comma == string_view::npos) return true;
      text = text.substr(comma + 1);
    }
  }

  bool lineage(entry row, uint64_t parent, uint64_t site, string_view branch) noexcept {
    if (!parent) {
      if (branch != "root" || site || branching || row.leaf <= last_root)
        return invalid("invalid adaptive root");
      last_root = row.leaf;
    } else {
      branching = true;
      if (parent > nodes.size() || !site) return invalid("invalid adaptive parent");
      auto& p = nodes[parent - 1];
      const bool absent = branch == "positive";
      const auto bit = absent ? 2u : 1u;
      string_view extra;
      if (!(absent || branch == "perfect") || p.leaf != row.leaf || p.split != site ||
          (p.branches & bit) ||
          (absent ? row.required != p.required || !extension(row.forbidden, p.forbidden, extra)
                  : row.forbidden != p.forbidden || !extension(row.required, p.required, extra)) ||
          (p.branches && extra != p.added))
        return invalid("inconsistent adaptive branch");
      p.added = extra;
      p.branches |= bit;
    }
    return push(nodes, row);
  }

  bool record(string_view line) noexcept {
    string_view f[19]{};
    for (size_t i = 0; i < 19; ++i) {
      const auto tab = line.find('\t');
      if ((tab == string_view::npos) != (i == 18)) return invalid("invalid adaptive column count");
      f[i] = line.substr(0, tab);
      if (i < 18) line = line.substr(tab + 1);
    }
    uint64_t id{}, leaf{}, parent{}, site{}, arity{}, types{}, active{}, constant{}, lp{}, proj{}, split{};
    if (!number(f[0], id) || id != nodes.size() + 1 || !number(f[1], leaf) || !leaf ||
        !number(f[2], parent) || !number(f[3], site) || !positive(f[7]) || !number(f[8], arity) ||
        arity < 2 || arity > tips || !number(f[9], types) || !types || types > arity ||
        !positive(f[10]) || !number(f[11], active) || !number(f[12], constant) || !number(f[13], lp) ||
        lp > 1 || !number(f[14], proj) || proj > 1 || !number(f[15], split) ||
        split > job.source.reference_sequence.size || active > job.source.reference_sequence.size)
      return invalid("invalid adaptive node fields");
    const bool rejected = lp || proj;
    if ((split && rejected) || f[16] != (split ? "split" : rejected ? "rejected" : "open"))
      return invalid("inconsistent adaptive status");
    uint64_t score{};
    if (f[17] == "-") {
      if (f[18] != "-" && (split || f[18] != "0")) return invalid("invalid adaptive tree count");
    } else if (split || rejected || !number(f[17], score) || !positive(f[18]))
      return invalid("invalid adaptive score");

    if (!masks(f[5], required) || !masks(f[6], forbidden) ||
        !lineage({leaf, split, f[5], f[6]}, parent, site, f[4])) return false;
    if (split || (rejected && !job.opts.partitioned)) return true;
    return output.save(size_t(id), words, {required.data(), required.size() / words},
                       {forbidden.data(), forbidden.size() / words}, {}, work, err);
  }

  bool parse(string_view text) noexcept {
    if (!work.take(text.size())) return false;
    if (!text.starts_with(header)) return invalid("invalid adaptive seed header");
    text = text.substr(header.size());
    while (!text.empty()) {
      const auto end = text.find('\n');
      if (end == string_view::npos) return invalid("unterminated adaptive record");
      // Charge the field scan, validation and parent-prefix comparisons.
      if (!work.take(end) || !work.take(end) || !work.take(end) || !record(text.substr(0, end))) return false;
      text = text.substr(end + 1);
    }
    if (!work.take(nodes.size())) return false;
    for (size_t i = 0; i < nodes.size(); ++i)
      if (nodes[i].split && nodes[i].branches != 3)
        return fail(err, errc::invalid_graph, i + 1, "incomplete adaptive split");
    return work.take(0);
  }
};

}  // namespace

bool read_seeds(run& job, string_view result_json, size_t width, adaptive_inputs& seeds) noexcept {
  if (!job.opts.extend || !job.opts.reuse || result_json.empty() || width < 2 || width > SIZE_MAX / 2)
    return fail(job.err, errc::invalid_graph, 0, "invalid adaptive seed inputs");
  buffer<uint8_t> raw{job.memory, true};
  string_view table;
  if (!job.premise("/adaptive.tsv", raw, table) || !pinned(job, result_json, table)) return false;
  reader r{job, width, (width - 1) / 64 + 1};
  if (!r.parse(table)) return false;
  seeds = static_cast<adaptive_inputs&&>(r.output);
  return true;
}

}  // namespace matsen::larch3::family_commands
