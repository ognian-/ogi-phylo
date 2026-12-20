#include "topology_family_questions.hpp"

#include "topology_family_profiles.hpp"
#include "topology_family_residual.hpp"

namespace matsen::family {
namespace {

struct support {
  size_t site{}, begin{};
  unsigned states{};
  bool binary{};
};

struct generator {
  topology_bound_input input;
  const joint_state& state;
  symbolic_masks required, forbidden;
  natural total;
  size_t max_limbs;
  family_math& totals;
  memory_budget& memory;
  topology_bound_meter& work;
  error& err;
  family_math math{memory, work, max_limbs, 0, err};
  question_set result{memory};
  symbolic_result base{memory};
  profile_report profile{memory};
  buffer<support> choices{memory, true};
  buffer<uint64_t> keys{memory, true}, mask{memory, true}, extra{memory, true};
  buffer<uint8_t> side{memory, true};
  natural mass{};

  template <class T>
  bool push(buffer<T>& dst, const T& value) noexcept {
    return work.take() && (dst.size() < dst.capacity() || work.take(dst.size())) && dst.push(value, err);
  }

  bool invalid(size_t site, const char* message) noexcept {
    return fail(err, errc::invalid_graph, site, message);
  }

  // First occurrence wins among sites of the same kind. If the first
  // binary representative comes later, retire the earlier multistate
  // entry and append its replacement to preserve (site, states) order.
  bool insert(size_t site, unsigned states, bool binary) noexcept {
    auto begin = keys.size();
    for (auto& old : choices) {
      if (!work.take(base.words)) return false;
      if (!old.site || __builtin_memcmp(keys.data() + old.begin, mask.data(), base.words * sizeof(uint64_t)))
        continue;
      if (old.binary || !binary) return true;
      begin = old.begin;
      old.site = 0;
      break;
    }
    if (begin == keys.size()) {
      for (const auto word : mask)
        if (!push(keys, word)) return false;
      ++result.distinct;
    }
    return push(choices, {site, begin, states, binary});
  }

  bool collect() noexcept {
    buffer<uint8_t> open{memory, true};
    if (!work.take(input.sites) || !open.resize(input.sites, err) ||
        !work.take(base.words) || !mask.resize(base.words, err)) return false;
    for (auto site : state.unresolved) {
      if (!work.take()) return false;
      if (!site || site > input.sites || open[site - 1])
        return invalid(site, "invalid unresolved question coordinate");
      open[site - 1] = 1;
    }

    // profile_boxes has checked the concrete DNA observations and tip
    // order. Include the fixed UA in the reference count. A partition
    // with at most one repeated state is invariant on every topology.
    for (size_t s = 0; s < input.sites; ++s) {
      const auto& col = input.columns[s];
      if (!work.take(1 + col.size)) return false;
      size_t counts[4]{};
      counts[__builtin_ctz(unsigned(col.reference_mask))] = base.tips + 1 - col.size;
      unsigned derived{};
      for (size_t j = 0; j < col.size; ++j) {
        const auto bits = unsigned(col.deviations[j].mask);
        derived |= bits;
        ++counts[__builtin_ctz(bits)];
      }
      unsigned repeated{};
      for (auto n : counts) repeated += n > 1;
      const bool binary = !(derived & (derived - 1));
      if (repeated < 2 || (binary && !open[s])) continue;
      for (unsigned states = 1; states <= derived; ++states) {
        if (states & ~derived) continue;
        if (!work.take(base.words) || !work.take(col.size)) return false;
        for (auto& word : mask) word = 0;
        size_t size{};
        for (size_t j = 0; j < col.size; ++j) {
          const auto [tip, bits] = col.deviations[j];
          if (states & bits) {
            mask[tip / 64] |= uint64_t{1} << (tip % 64);
            ++size;
          }
        }
        if (size >= 2 && size < base.tips && !insert(s + 1, states, binary)) return false;
      }
    }
    return true;
  }

  // The hierarchy is child-before-parent. The first containing region is
  // the unique junction at which a new clade could be formed. An existing
  // clade, a crossing, or an explicit ban settles one branch immediately.
  bool locate(const uint64_t* key, size_t& owner) noexcept {
    owner = base.regions.size();
    for (size_t i = 0; i < base.regions.size(); ++i) {
      if (!work.take(base.words)) return false;
      const auto* region = base.masks.data() + i * base.words;
      uint64_t outside{}, missing{}, hit{};
      for (size_t w = 0; w < base.words; ++w) {
        outside |= key[w] & ~region[w];
        missing |= region[w] & ~key[w];
        hit |= key[w] & region[w];
      }
      if (!hit || (outside && !missing)) continue;
      if (outside || !missing) return true;
      for (size_t j = 0; j < forbidden.count; ++j) {
        if (!work.take(base.words)) return false;
        const auto* ban = forbidden.data + j * base.words;
        if (!__builtin_memcmp(key, ban, base.words * sizeof(uint64_t))) return true;
      }
      owner = i;
      return true;
    }
    return invalid(0, "question outside root");
  }

  bool reprofile(const uint64_t* key, natural& cells) noexcept {
    if (extra.empty()) {
      if (forbidden.count >= SIZE_MAX / sizeof(uint64_t) / base.words)
        return fail(err, errc::overflow, forbidden.count, "question exclusion extent overflows");
      const auto words = (forbidden.count + 1) * base.words;
      if (!work.take(words) || !extra.resize(words, err)) return false;
      for (size_t k = 0; k < forbidden.count * base.words; ++k) extra[k] = forbidden.data[k];
    }
    if (!work.take(base.words)) return false;
    for (size_t w = 0; w < base.words; ++w) extra[forbidden.count * base.words + w] = key[w];
    profile_report absent{memory};
    if (!profile_boxes(input, base, {extra.data(), forbidden.count + 1}, math, memory, work, absent, err))
      return false;
    cells = absent.max_cells;
    return true;
  }

  // A new exclusion only refines the groups at its junction by one
  // membership bit. Reuse the parent box if every group already agrees
  // on that bit, otherwise profile the new bans.
  bool absent_box(size_t owner, const uint64_t* key, natural& cells) noexcept {
    const auto& row = profile.rows[owner];
    if (!work.take(row.types) || !work.take(row.arity)) return false;
    for (size_t j = 0; j < row.types; ++j) side[j] = 0;
    for (size_t j = row.begin; j < row.begin + row.arity; ++j) {
      const auto unit = base.children[j];
      bool hit{};
      if (unit < base.tips) {
        hit = (key[unit / 64] >> (unit % 64)) & 1;
      } else {
        if (!work.take(base.words)) return false;
        const auto* child = base.masks.data() + (unit - base.tips) * base.words;
        for (size_t w = 0; w < base.words; ++w) hit |= (key[w] & child[w]) != 0;
      }
      auto& tag = side[profile.group[j]];
      tag |= hit ? 1 : 2;
      if (tag == 3) return reprofile(key, cells);
    }
    cells = profile.max_cells;
    return true;
  }

  bool consider(const support& item) noexcept {
    const auto* key = keys.data() + item.begin;
    size_t owner{};
    if (!locate(key, owner)) return false;
    if (owner == base.regions.size()) return true;
    symbolic_result present{memory};
    if (!symbolic(base.tips, &required, 1, {key, 1}, math, memory, work, present, err)) return false;
    if (!present.total.count) return true;
    natural yes = present.total;
    if (forbidden.count && !residual_count(present, forbidden, math, memory, work, yes, err)) return false;
    int order{};
    if (!math.compare(yes, mass, order)) return false;
    if (order > 0) return invalid(item.site, "question branch exceeds parent mass");
    if (!yes.count || !order) return true;

    profile_report p{memory};
    natural no_cells{};
    if (!profile_boxes(input, present, forbidden, math, memory, work, p, err) ||
        !absent_box(owner, key, no_cells)) return false;

    clade_question row{item.site, result.masks.size(), item.states, item.binary};
    if (!totals.import_count(math, yes, row.yes_mass) || !totals.sub(total, row.yes_mass, row.no_mass) ||
        !totals.import_count(math, p.max_cells, row.yes_cells) ||
        !totals.import_count(math, no_cells, row.no_cells) || !push(result.rows, row)) return false;
    for (size_t w = 0; w < base.words; ++w)
      if (!push(result.masks, key[w])) return false;
    return true;
  }

  bool run() noexcept {
    if (input.sites > SIZE_MAX / sizeof(topology_bound_column))
      return fail(err, errc::overflow, input.sites, "question input extent overflows");
    if (!total.count) return invalid(0, "empty question parent");
    if (!math.import_count(totals, total, mass) ||
        !symbolic(input.leaves, &required, 1, {}, math, memory, work, base, err) ||
        !profile_boxes(input, base, forbidden, math, memory, work, profile, err) ||
        !work.take(profile.max_types) || !side.resize(profile.max_types, err) || !collect()) return false;
    result.words = base.words;
    const auto mark = math.checkpoint();
    for (const auto& item : choices)
      if (!work.take() || (item.site && (!consider(item) || !math.rewind(mark)))) return false;
    return work.take(0);
  }
};

}  // namespace

bool questions(topology_bound_input input, const joint_state& state, symbolic_masks required,
               symbolic_masks forbidden, natural total, size_t max_limbs, family_math& totals,
               memory_budget& memory, topology_bound_meter& work, question_set& out, error& err) noexcept {
  generator run{input, state, required, forbidden, total, max_limbs, totals, memory, work, err};
  if (!run.run()) return false;
  out = static_cast<question_set&&>(run.result);
  return true;
}

}  // namespace matsen::family
