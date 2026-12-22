#pragma once

#include "topology_family_commands.hpp"
#include "topology_certify_block_count.hpp"

namespace matsen::larch3::family_commands::partition_detail {

// Two bits per observed base, in separate coordinate planes. These prices
// guide discovery only. Every retained projection is rebuilt by the
// ordinary block counter before its floor or any split is used.
struct sequence {
  uint64_t low{}, high{};
  void set(size_t site, uint8_t base) noexcept {
    const auto bit = uint64_t{1} << site;
    low = (low & ~bit) | (base & 10 ? bit : 0);
    high = (high & ~bit) | (base & 12 ? bit : 0);
  }
};

struct offer {
  uint64_t left{}, right{};
  size_t distinct[2]{}, cuts{}, gained{}, cumulative{};
};

struct partition_search {
  run& job;
  topology_bound_input input;
  memory_budget& memory{job.memory};
  topology_bound_meter& work{job.work};
  error& err{job.err};
  uint64_t full{}, seed{job.opts.seed}, floor{}, trials{}, moves{}, evaluations{}, hits{};
  buffer<sequence> tips{memory, true};
  buffer<offer> menu{memory, true};
  hash_text proposals{};

  bool prepare() noexcept {
    if (input.sites < 2 || input.sites > 64 || input.leaves < 2 || input.leaves > UINT32_MAX)
      return fail(err, errc::unsupported, input.sites, "equal partitions require 2 to 64 sites and at least two tips");
    full = UINT64_MAX >> (64 - input.sites);
    if (!work.take(input.leaves + 1) || !tips.resize(size_t(input.leaves + 1), err)) return false;
    sequence ref{};
    for (size_t s = 0; s < input.sites; ++s) ref.set(s, input.columns[s].reference_mask);
    for (auto& tip : tips) tip = ref;
    for (size_t s = 0; s < input.sites; ++s) {
      const auto& c = input.columns[s];
      if (!work.take(c.size + 1)) return false;
      for (size_t i = 0; i < c.size; ++i) tips[c.deviations[i].leaf].set(s, c.deviations[i].mask);
    }
    return true;
  }

  bool legal(uint64_t a) const noexcept {
    return a && a < full && size_t(__builtin_popcountll(a)) <= topology_block_sites_max &&
           size_t(__builtin_popcountll(a ^ full)) <= topology_block_sites_max;
  }

  bool load() noexcept {
    buffer<uint8_t> bytes{memory, true};
    if (!topology_receipt_detail::load_bytes(job.opts.partitions, bytes, work, err) ||
        !work.take(bytes.size())) return false;
    ogi::sha256_digest hash{};
    if (!ogi::sha256({bytes.data(), bytes.size()}, hash))
      return fail(err, errc::overflow, 0, "partition input hash failed");
    format_hash(hash, proposals);
    const string_view header{"left_hex\tright_hex\n"};
    const string_view text{bytes.empty() ? "" : reinterpret_cast<const char*>(bytes.data()), bytes.size()};
    if (text.substr(0, header.size()) != header)
      return fail(err, errc::malformed, 0, "expected left_hex and right_hex partition columns");
    size_t i = header.size();
    const auto field = [&](uint64_t& value, char delimiter) noexcept {
      if (text.substr(i, 2) != "0x") return false;
      i += 2;
      if (i == text.size() || text[i] == '0') return false;
      size_t n{};
      for (; i < text.size() && text[i] != delimiter; ++i) {
        const auto c = text[i];
        if (++n > 16 || !((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return false;
        value = (value << 4) | unsigned(c <= '9' ? c - '0' : c - 'a' + 10);
      }
      if (!n || i == text.size()) return false;
      ++i;
      return true;
    };
    while (i < text.size()) {
      offer v{};
      if (!field(v.left, '\t') || !field(v.right, '\n') || !legal(v.left) || v.right != (v.left ^ full))
        return fail(err, errc::malformed, i, "expected two disjoint nonempty complementary blocks of at most 32 sites");
      if (!work.take(menu.size() + 1)) return false;
      for (const auto& old : menu)
        if (old.left == v.left || old.right == v.left)
          return fail(err, errc::malformed, i, "repeated partition");
      if (!menu.push(v, err)) return false;
    }
    return !menu.empty() || fail(err, errc::malformed, 0, "empty partition input");
  }

  struct bucket {
    uint64_t epoch{}, a{}, b{};
  };
  struct memo {
    uint64_t key{}, score{};
  };
  buffer<bucket> slots{memory, true};
  buffer<memo> cache{memory, true};
  uint64_t generation{};

  static uint64_t mix(uint64_t v) noexcept {
    v = (v ^ (v >> 30)) * 0xbf58476d1ce4e5b9ULL;
    v = (v ^ (v >> 27)) * 0x94d049bb133111ebULL;
    return v ^ (v >> 31);
  }
  uint64_t draw() noexcept { return mix(seed += 0x9e3779b97f4a7c15ULL); }
  bool distinct(uint64_t mask, uint64_t& score) noexcept {
    if (!work.take(tips.size()) || !work.take(1)) return false;
    ++generation;
    for (const auto v : tips) {
      const auto a = mask & v.low, b = mask & v.high;
      size_t j = size_t(mix(a + b * 0x9e3779b97f4a7c15ULL)) & (slots.size() - 1);
      while (slots[j].epoch == generation && (slots[j].a != a || slots[j].b != b)) {
        if (!work.take()) return false;
        j = (j + 1) & (slots.size() - 1);
      }
      if (slots[j].epoch != generation) {
        slots[j] = {generation, a, b};
        ++score;
      }
    }
    --score;
    return true;
  }
  uint64_t key(uint64_t mask) const noexcept { return mask < (full ^ mask) ? mask : full ^ mask; }
  bool evaluate(uint64_t mask, uint64_t& score) noexcept {
    if (!work.take()) return false;
    mask = key(mask);
    auto& found = cache[size_t(mix(mask)) & (cache.size() - 1)];
    if (found.key == mask) {
      ++hits;
      score = found.score;
      return true;
    }
    ++evaluations;
    score = 0;
    if (!distinct(mask, score) || !distinct(full ^ mask, score)) return false;
    found = {mask, score};
    return true;
  }
  bool retain(uint64_t mask, uint64_t score) noexcept {
    if (score < floor || !mask) return true;
    if (score > floor) {
      menu.clear();
      floor = score;
    }
    mask = key(mask);
    if (!work.take(menu.size() + 1)) return false;
    for (auto v : menu)
      if (v.left == mask) return true;
    return menu.push({mask, full ^ mask}, err);
  }

  bool search() noexcept {
    if (job.opts.partitions) return load();
    size_t table = 16;
    while (table < 4 * tips.size()) {
      if (table > SIZE_MAX / 2) return fail(err, errc::overflow, table, "projection table size");
      table *= 2;
    }
    const size_t records = size_t{1} << (input.sites < 16 ? input.sites : 16);
    if (!work.take(table) || !work.take(records) || !slots.resize(table, err) || !cache.resize(records, err))
      return false;
    // Start near a balanced partition. Search the entire one-column
    // neighborhood first. Only try two columns at a one-column plateau.
    // Carry a random equal-price neighbor as a separate structural offer.
    for (size_t restart = 0; restart < 24; ++restart) {
      ++trials;
      uint64_t coords[64]{}, current{}, cost{}, other{};
      for (size_t i = 0; i < input.sites; ++i) {
        const auto j = size_t(draw() % (i + 1));
        coords[i] = coords[j];
        coords[j] = uint64_t{1} << i;
      }
      for (size_t i = 0; i < input.sites / 2; ++i) current |= coords[i];
      if (!evaluate(current, cost)) return false;
      for (;;) {
        uint64_t best = cost, next{}, ties{}, equal{};
        other = 0;
        for (size_t d = 1; d <= 2 && best == cost; ++d) {
          for (size_t i = 0; i < input.sites; ++i) {
            for (size_t j = i + 1; j <= (d == 1 ? i + 1 : input.sites - 1); ++j) {
              const auto m = current ^ coords[i] ^ (d == 2 ? coords[j] : 0);
              if (!legal(m)) continue;
              uint64_t value{};
              if (!evaluate(m, value)) return false;
              if (value > best) {
                best = value;
                next = m;
                ties = 1;
              } else if (value == best && best > cost) {
                if (draw() % ++ties == 0) next = m;
              } else if (value == cost && key(m) != key(current)) {
                if (draw() % ++equal == 0) other = m;
              }
            }
          }
        }
        if (!next) break;
        current = next;
        cost = best;
        ++moves;
      }
      if (!retain(current, cost) || !retain(other, cost)) return false;
    }
    return !menu.empty() || fail(err, errc::invalid_graph, 0, "empty partition search");
  }
};

}  // namespace matsen::larch3::family_commands::partition_detail
