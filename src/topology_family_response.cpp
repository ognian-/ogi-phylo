#include "topology_family_incoming.hpp"

namespace matsen::larch3::family_commands {
namespace {

// At any column where the parent misses the target's Fitch set, changing
// it to a matching base saves one. No rival can save more than one. Thus
// we need only consider parents matching the target everywhere. Of its
// rivals only those with strictly lower inside cost can then beat it.
struct parent_search {
  conditional_cache& cache;
  conditional_cache::entry& row;
  run& job{cache.job};
  topology_bound_meter& work{job.work};
  const size_t sites{cache.basis.sites};
  byte_sink sink{cache.parents};
  buffer<char> digits{job.memory, true};
  buffer<size_t> rivals{job.memory, true};
  struct column {
    size_t site{};
    unsigned bases[4]{}, count{}, index{};
  };
  buffer<column> varying{job.memory, true};

  unsigned mask(size_t i, size_t s) const noexcept {
    return cache.states[(row.begin + i) * sites + s];
  }
  uint64_t score(size_t i) const noexcept { return cache.rows[row.begin + i].score; }

  // Keep the smallest base for each distinct set of penalized rivals.
  // Discard a choice only if another penalizes a superset at this same
  // site. Neither step changes whether a winning parent exists.
  bool choices(size_t i, column& col) noexcept {
    col.count = col.index = 0;
    const auto states = mask(i, col.site);
    for (unsigned bit = 8; bit; bit >>= 1) {
      if (!(states & bit)) continue;
      bool skip{};
      auto representative = bit;
      for (unsigned other = 8; other; other >>= 1) {
        if (!(states & other) || other == bit) continue;
        if (!work.take(rivals.size())) return false;
        bool loss{}, gain{};
        for (auto j : rivals) {
          const auto rival = mask(j, col.site);
          loss |= !(rival & bit) && (rival & other);
          gain |= (rival & bit) && !(rival & other);
        }
        if (loss) continue;
        if (gain || other > bit) {
          skip = true;
          break;
        }
        representative = other;
      }
      if (!skip) col.bases[col.count++] = representative;
    }
    return col.count || fail(job.err, errc::invalid_graph, col.site, "empty incoming base set");
  }

  bool advance() noexcept {
    for (size_t s = varying.size(); s--;) {
      auto& c = varying[s];
      if (++c.index < c.count) return true;
      c.index = 0;
    }
    return false;
  }

  bool edits(size_t i) noexcept {
    bool first = true;
    if (!work.take(varying.size())) return false;
    for (const auto& c : varying) {
      const auto states = mask(i, c.site);
      const auto parent = c.bases[c.index];
      if (parent == (states & -states)) continue;
      if ((!first && !sink.write(",")) || !write_uint(sink, c.site + 1) ||
          !sink.write("/") || !write_uint(sink, parent)) return false;
      first = false;
    }
    return (!first || sink.write("-")) && sink.write("\n");
  }

  bool classify(size_t i) noexcept {
    auto& target = cache.rows[row.begin + i];
    digits.clear();
    auto number = [&](uint64_t x) noexcept { return sink.write("\t") && write_uint(sink, x); };
    if (!work.take(row.count) || !cache.math.decimal(target.ways, digits) ||
        !write_uint(sink, row.box) || !number(i + 1) || !number(target.score) ||
        !sink.write("\t") || !sink.write({digits.data(), digits.size()})) return false;
    rivals.clear();
    for (size_t j = 0; j < row.count; ++j) {
      if (score(j) >= target.score) continue;
      if (!work.take(varying.size())) return false;
      uint64_t advantage{};
      for (const auto& c : varying)
        advantage += (mask(i, c.site) & ~mask(j, c.site)) != 0;
      const auto gap = target.score - score(j);
      if (advantage < gap) {
        target.dominated = true;
        return sink.write("\tdominated") && number(j + 1) && number(gap) &&
               number(advantage) && sink.write("\t-\n");
      }
      if (!rivals.push(j, job.err)) return false;
    }
    if (!work.take(varying.size())) return false;
    for (auto& c : varying)
      if (!choices(i, c)) return false;
    // Enumerate jointly over sites. Different rivals can rule out
    // different parents. A hard stop is never a certificate of coverage.
    do {
      if (!work.take(varying.size()) || !work.take()) return false;
      bool won = true;
      for (auto j : rivals) {
        if (!work.take(varying.size())) return false;
        uint64_t debit{};
        for (const auto& c : varying)
          debit += !(mask(j, c.site) & c.bases[c.index]);
        if (debit < target.score - score(j)) {
          won = false;
          break;
        }
      }
      if (won) {
        ++row.survivors;
        return cache.math.add(row.possible, target.ways, row.possible) &&
               sink.write("\tattained\t-\t-\t-\t") && edits(i);
      }
    } while (advance());
    target.dominated = true;
    return sink.write("\tcovered\t-\t-\t-\t-\n");
  }

  bool solve() noexcept {
    if (!work.take(sites) || !work.take(row.count) ||
        !rivals.reserve(row.count, job.err)) return false;
    // A site with identical sets in all root classes adds the same stem
    // cost everywhere. Use its lowest matching base in every witness.
    for (size_t s = 0; s < sites; ++s) {
      if (!work.take(row.count)) return false;
      for (size_t i = 1; i < row.count; ++i) {
        if (mask(i, s) == mask(0, s)) continue;
        if ((varying.size() == varying.capacity() && !work.take(varying.size())) ||
            !varying.push({s}, job.err)) return false;
        break;
      }
    }
    for (size_t i = 0; i < row.count; ++i)
      if (!classify(i)) return false;
    int cmp{};
    return cache.math.compare(row.possible, row.refinements, cmp) &&
           ((row.survivors && cmp <= 0) ||
            fail(job.err, errc::invalid_graph, row.box, "invalid response union cardinality"));
  }
};

}  // namespace

bool parent_witnesses(conditional_cache& cache, conditional_cache::entry& row) noexcept {
  return parent_search{cache, row}.solve();
}

}  // namespace matsen::larch3::family_commands
