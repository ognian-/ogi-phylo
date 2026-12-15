#include "topology_certify_block_partition.hpp"
#include "topology_certify_block_count.hpp"
#include "topology_certify_structure.hpp"

#include <ogi/fallible_sort_u64.hpp>
#include <ogi/hash.hpp>

namespace matsen {
namespace {

enum class seed_order : uint8_t { support, witness, shuffled };

struct schedule_policy {
  uint8_t width{};
  seed_order order{};
  bool permit_ties{}, polish{};
};

// First compare the widths that worked on d1, then include wider blocks and
// vary seed order, zero-gain admissions and the deterministic shortlist stream.
constexpr schedule_policy schedules[]{
  {12, seed_order::support,  true,  true},
  { 8, seed_order::support,  false, false},
  {16, seed_order::support,  true,  true},
  {12, seed_order::shuffled, false, false},
  {24, seed_order::witness,  true,  true},
  {32, seed_order::support,  false, true},
  {16, seed_order::witness,  false, false},
  {20, seed_order::shuffled, true,  true},
  { 8, seed_order::witness,  true,  true},
  {32, seed_order::shuffled, false, false},
};
static_assert(topology_projected_block::capacity >= 32);

constexpr schedule_policy policy_for(uint64_t schedule) noexcept {
  return schedules[schedule % (sizeof(schedules) / sizeof(*schedules))];
}

struct site_priority {
  size_t site{}, support{};
  uint64_t headroom{}, shuffle{};
  uint8_t floor{};
};

constexpr size_t no_position = SIZE_MAX;

bool concrete(unsigned mask) noexcept { return mask && mask <= 8 && !(mask & (mask - 1)); }

bool inspect_sites(topology_bound_input input, const uint64_t* scores, uint64_t seed,
                   buffer<site_priority>& active, topology_bound_meter& work, error& err) noexcept {
  for (size_t site = 0; site < input.sites; ++site) {
    if (!work.take()) return false;
    const auto& column = input.columns[site];
    if (!concrete(column.reference_mask) || column.size > input.leaves ||
        (column.size && !column.deviations))
      return fail(err, errc::invalid_graph, site + 1, "invalid topology block observation column");
    if (!column.size) continue;
    size_t counts[4]{};
    counts[__builtin_ctz(unsigned(column.reference_mask))] = size_t(input.leaves) + 1 - column.size;
    uint64_t previous{};
    for (size_t row = 0; row < column.size; ++row) {
      if (!work.take()) return false;
      const auto& dev = column.deviations[row];
      if (dev.leaf >= input.leaves || (row && dev.leaf <= previous) || !concrete(dev.mask) ||
          dev.mask == column.reference_mask)
        return fail(err, errc::invalid_graph, site + 1, "invalid topology block observation deviation");
      ++counts[__builtin_ctz(unsigned(dev.mask))];
      previous = dev.leaf;
    }
    unsigned occupied{};
    size_t largest{};
    for (const auto count : counts) {
      occupied += count != 0;
      if (count > largest) largest = count;
    }
    const auto floor = uint8_t(occupied - 1);
    const auto headroom = scores && scores[site] > floor ? scores[site] - floor : 0;
    if (!work.take() || !active.push({site, size_t(input.leaves) + 1 - largest, headroom,
                                    ogi::hash<uint64_t>{}(seed + site), floor}, err)) return false;
  }
  return true;
}

struct projected_row { uint64_t epoch{}; size_t id{}; };
struct class_vote { uint64_t stamp{}; size_t affected{}; uint8_t states{}; bool reuse{}; };
struct class_children { size_t ids[4]{}; };

class tuple_classes {
  const size_t terminals_;
  buffer<projected_row> rows_;
  buffer<size_t> sizes_;
  buffer<class_vote> votes_;
  buffer<class_children> destinations_;
  uint64_t epoch_{}, stamp_{};
  size_t count_{};

  size_t row_class(uint64_t leaf) const noexcept {
    const auto& row = rows_[size_t(leaf)];
    return row.epoch == epoch_ ? row.id : 0;
  }

 public:
  tuple_classes(size_t terminals, memory_budget& memory) noexcept
      : terminals_{terminals}, rows_{memory, true}, sizes_{memory, true}, votes_{memory, true},
        destinations_{memory, true} {}

  bool prepare(topology_bound_meter& work, error& err) noexcept {
    return work.take(terminals_) && rows_.resize(terminals_, err) &&
           work.take(terminals_) && sizes_.resize(terminals_, err) &&
           work.take(terminals_) && votes_.resize(terminals_, err) &&
           work.take(terminals_) && destinations_.resize(terminals_, err);
  }

  bool reset(topology_bound_meter& work) noexcept {
    if (!work.take()) return false;
    ++epoch_;
    count_ = 1;
    sizes_[0] = terminals_;
    return true;
  }

  bool saturated() const noexcept { return count_ == terminals_; }
  size_t distinct() const noexcept { return count_; }

  bool splits(const topology_bound_column& site, topology_bound_meter& work, size_t& delta) noexcept {
    if (!work.take()) return false;
    ++stamp_;
    size_t created{}, removed{};
    for (size_t row = 0; row < site.size; ++row) {
      if (!work.take()) return false;
      const auto& deviation = site.deviations[row];
      const auto previous = row_class(deviation.leaf);
      auto& vote = votes_[previous];
      if (vote.stamp != stamp_) vote = {stamp_};
      created += !(vote.states & deviation.mask);
      vote.states |= deviation.mask;
      removed += ++vote.affected == sizes_[previous];
    }
    // Nonreference classes can only be created in affected old classes.
    // The old reference bin survives unless all of its rows deviate here.
    delta = created - removed;
    return true;
  }

  bool refine(const topology_bound_column& site, topology_bound_meter& work, error& err) noexcept {
    size_t delta{};
    if (!splits(site, work, delta)) return false;
    const auto before = count_;
    for (size_t row = 0; row < site.size; ++row) {
      if (!work.take()) return false;
      const auto& deviation = site.deviations[row];
      const auto previous = row_class(deviation.leaf);
      auto& vote = votes_[previous];
      auto& destinations = destinations_[previous];
      if (vote.affected) {
        sizes_[previous] -= vote.affected;
        vote.reuse = sizes_[previous] == 0;
        vote.affected = 0;
        for (auto& id : destinations.ids) id = no_position;
      }
      auto& id = destinations.ids[__builtin_ctz(unsigned(deviation.mask))];
      if (id == no_position) {
        if (vote.reuse) {
          id = previous;
          vote.reuse = false;
        } else {
          if (count_ == terminals_)
            return fail(err, errc::invalid_graph, count_, "topology block refinement exceeds terminal count");
          id = count_++;
          sizes_[id] = 0;
        }
      }
      ++sizes_[id];
      rows_[size_t(deviation.leaf)] = {epoch_, id};
    }
    if (count_ - before != delta)
      return fail(err, errc::invalid_graph, count_, "topology block refinement changed tuple count");
    return true;
  }
};

struct order_context {
  const buffer<site_priority>& facts;
  topology_bound_meter& work;
  seed_order order{};
};

bool by_seed(void* opaque, uint64_t a, uint64_t b, int& cmp) noexcept {
  auto& context = *static_cast<order_context*>(opaque);
  if (!context.work.take()) return false;
  const auto& left = context.facts[a];
  const auto& right = context.facts[b];
  if (context.order == seed_order::witness && left.headroom != right.headroom)
    cmp = left.headroom > right.headroom ? -1 : 1;
  else if (context.order != seed_order::shuffled && left.support != right.support)
    cmp = left.support > right.support ? -1 : 1;
  else if (left.shuffle != right.shuffle)
    cmp = left.shuffle > right.shuffle ? -1 : 1;
  else cmp = a < b ? -1 : int(a != b);
  return true;
}

bool charge_swap(void* opaque, ogi::u64_sort_swap_kind) noexcept {
  return static_cast<topology_bound_meter*>(opaque)->take();
}

bool draw(uint64_t& state, size_t extent, topology_bound_meter& work, size_t& index) noexcept {
  const auto threshold = (uint64_t{0} - extent) % extent;
  for (;;) {
    if (!work.take()) return false;
    state += 0x9e3779b97f4a7c15ULL;
    const auto value = ogi::hash<uint64_t>{}(state);
    if (value >= threshold) {
      index = size_t(value % extent);
      return true;
    }
  }
}

class block_proposer {
  topology_bound_input input_;
  const schedule_policy policy_;
  topology_bound_meter& work_;
  error& err_;
  uint64_t random_;
  buffer<site_priority> facts_;
  buffer<uint64_t> order_, remaining_, singles_;
  buffer<size_t> positions_;
  tuple_classes projection_;

  void exchange(size_t a, size_t b) noexcept {
    const auto left = remaining_[a], right = remaining_[b];
    remaining_[a] = right;
    remaining_[b] = left;
    positions_[left] = b;
    positions_[right] = a;
  }

  void remove(size_t index) noexcept {
    exchange(positions_[index], remaining_.size() - 1);
    remaining_.pop();
    positions_[index] = no_position;
  }

  bool add(size_t index, topology_projected_block& block) noexcept {
    const auto site = facts_[index].site;
    if (!projection_.refine(input_.columns[site], work_, err_)) return false;
    block.sites[block.count++] = site + 1;
    remove(index);
    return true;
  }

  bool preferred_tie(const site_priority& left, const site_priority& right) const noexcept {
    if (policy_.order == seed_order::witness && left.headroom != right.headroom)
      return left.headroom > right.headroom;
    return left.shuffle > right.shuffle;
  }

  bool choose(size_t shortlist, size_t& best) noexcept {
    best = no_position;
    size_t best_gain{};
    const auto size = remaining_.size();
    const auto count = size < shortlist ? size : shortlist;
    for (size_t i = 0; i < count; ++i) {
      if (count < size) {
        size_t offset{};
        if (!draw(random_, size - i, work_, offset)) return false;
        exchange(i, i + offset);
      }
      const auto index = size_t(remaining_[i]);
      const auto& candidate = facts_[index];
      size_t splits{};
      if (!projection_.splits(input_.columns[candidate.site], work_, splits)) return false;
      if (splits < candidate.floor || (splits == candidate.floor && !policy_.permit_ties)) continue;
      const auto gain = splits - candidate.floor;
      if (best == no_position || gain > best_gain ||
          (gain == best_gain && preferred_tie(candidate, facts_[best]))) {
        best = index;
        best_gain = gain;
      }
    }
    return true;
  }

  bool find_site(size_t site, size_t& index) noexcept {
    size_t low{}, high = facts_.size();
    while (low < high) {
      if (!work_.take()) return false;
      const auto middle = low + (high - low) / 2;
      if (facts_[middle].site < site) low = middle + 1;
      else high = middle;
    }
    if (low == facts_.size() || facts_[low].site != site)
      return fail(err_, errc::invalid_graph, site + 1, "topology block swap lost its original column");
    index = low;
    return true;
  }

  bool polish_block(topology_projected_block& block) noexcept {
    constexpr size_t shortlist = 32;
    // Rebuild one partial block and compare its removed column with leftover
    // singletons. A swap must increase tuple gain relative to separate sites.
    const auto drop = size_t(random_ % block.count);
    const auto site = size_t(block.sites[drop] - 1);
    const size_t trials = singles_.size() < shortlist ? singles_.size() : shortlist;
    uint64_t need = 64;
    for (unsigned i = 0; i < block.count; ++i) {
      const uint64_t deviations = input_.columns[block.sites[i] - 1].size;
      if (!checked_add(need, 2 * (deviations + 1), need)) return true;
    }
    uint64_t scan{};
    if (!checked_mul(trials, input_.leaves + 2, scan) || !checked_add(need, scan, need) ||
        need > work_.limit - work_.used) return true;
    if (!projection_.reset(work_)) return false;
    for (unsigned i = 0; i < block.count; ++i)
      if (i != drop && !projection_.refine(input_.columns[block.sites[i] - 1], work_, err_)) return false;
    size_t old_split{}, retired{}, first{};
    if (!projection_.splits(input_.columns[site], work_, old_split) ||
        !find_site(site, retired) || !draw(random_, singles_.size(), work_, first)) return false;
    const auto old_floor = facts_[retired].floor;
    size_t best = no_position, best_improvement{};
    for (size_t attempt = 0, index = first; attempt < trials; ++attempt) {
      const auto& candidate = facts_[singles_[index]];
      size_t split{};
      if (!projection_.splits(input_.columns[candidate.site], work_, split)) return false;
      const auto benefit = split + old_floor;
      const auto cost = old_split + candidate.floor;
      if (benefit > cost && benefit - cost > best_improvement) {
        best = index;
        best_improvement = benefit - cost;
      }
      if (++index == singles_.size()) index = 0;
    }
    if (best == no_position) return true;
    // Retire exactly the previous coordinate into the chosen singleton slot.
    block.sites[drop] = facts_[singles_[best]].site + 1;
    singles_[best] = retired;
    return true;
  }

 public:
  block_proposer(topology_bound_input input, uint64_t schedule, memory_budget& memory,
                 topology_bound_meter& work, error& err) noexcept
      : input_{input}, policy_{policy_for(schedule)},
        work_{work}, err_{err}, random_{ogi::hash<uint64_t>{}(schedule)}, facts_{memory, true},
        order_{memory, true}, remaining_{memory, true}, singles_{memory, true}, positions_{memory, true},
        projection_{size_t(input.leaves) + 1, memory} {}

  // Preserve the sorted order as winners are removed from the shortlist.
  bool excess(const uint64_t* scores, size_t shortlist, size_t width,
              buffer<topology_projected_block>& output) noexcept {
    if (!inspect_sites(input_, scores, random_, facts_, work_, err_)) return false;
    for (size_t i = 0; i < facts_.size(); ++i) {
      if (!work_.take()) return false;
      facts_[i].shuffle = 0; // excess, support, coordinate
      if (facts_[i].headroom && !order_.push(i, err_)) return false;
    }
    const auto count = order_.size();
    if (count < 2) return true;
    order_context context{facts_, work_, seed_order::witness};
    if (!ogi::controlled_fallible_sort_u64(order_.data(), count, by_seed, &context, {&work_, charge_swap}) ||
        !projection_.prepare(work_, err_) || !work_.take(count) || !positions_.resize(count, err_)) return false;
    auto& next = positions_;
    for (size_t i = 0; i < count; ++i) next[i] = i + 1;
    size_t first{};
    while (first < count) {
      if (!projection_.reset(work_)) return false;
      topology_projected_block block{};
      while (block.count < width && first < count && !projection_.saturated()) {
        size_t* best{};
        size_t gain{}, seen{};
        for (auto* link = &first; *link < count && seen < shortlist; link = &next[*link], ++seen) {
          const auto& c = facts_[order_[*link]];
          size_t delta{};
          if (!projection_.splits(input_.columns[c.site], work_, delta)) return false;
          if (delta < c.floor || (best && delta - c.floor <= gain)) continue;
          best = link;
          gain = delta - c.floor;
          if (!block.count) break; // all singleton seeds have zero gain
        }
        if (!best) break;
        const auto site = facts_[order_[*best]].site;
        if (!projection_.refine(input_.columns[site], work_, err_)) return false;
        block.sites[block.count++] = site + 1;
        *best = next[*best];
      }
      if (!block.count) return fail(err_, errc::invalid_graph, first, "empty excess block");
      if (block.count > 1 && (!work_.take(block.count) || !output.push(block, err_))) return false;
    }
    return true;
  }

  bool run(const uint64_t* scores, buffer<topology_projected_block>& output, size_t cap) noexcept {
    if (!inspect_sites(input_, scores, random_, facts_, work_, err_)) return false;
    const auto count = facts_.size();
    if (count < 2) return true;
    if (!work_.take(count) || !order_.resize(count, err_) ||
        !work_.take(count) || !remaining_.resize(count, err_) ||
        !work_.take(count) || !positions_.resize(count, err_) ||
        !projection_.prepare(work_, err_)) return false;
    for (size_t i = 0; i < count; ++i) order_[i] = remaining_[i] = positions_[i] = i;
    order_context context{facts_, work_, policy_.order};
    if (!ogi::controlled_fallible_sort_u64(order_.data(), order_.size(), by_seed, &context,
                                         {&work_, charge_swap})) return false;
    // Medium cohorts use the 400-column shortlist from the independent probe.
    // Larger cohorts spend proportionately less on repeated sparse row scans.
    size_t shortlist = input_.leaves > 16384 ? 32 : input_.leaves > 4096 ? 64
                            : input_.leaves > 1024 ? 128 : 400;
    if (cap && cap < shortlist) shortlist = cap;
    const bool polish = policy_.polish && input_.leaves <= 1024;
    for (const auto seed : order_) {
      if (!work_.take()) return false;
      if (positions_[seed] == no_position) continue;
      topology_projected_block block{};
      if (!projection_.reset(work_) || !add(size_t(seed), block)) return false;
      while (block.count < policy_.width && !remaining_.empty() && !projection_.saturated()) {
        size_t candidate{};
        if (!choose(shortlist, candidate)) return false;
        if (candidate == no_position) break;
        if (!add(candidate, block)) return false;
      }
      if (block.count > 1) {
        if (!work_.take(block.count) || !output.push(block, err_)) return false;
      } else if (polish && (!work_.take() || !singles_.push(seed, err_))) return false;
    }
    if (polish && !singles_.empty()) {
      for (size_t i = 0; i < output.size() && i < 64; ++i)
        if (!polish_block(output[i])) return false;
    }
    return true;
  }
};

struct partition_entry {
  topology_projected_block block{};
  uint64_t lower{}, distinct{}, headroom{};
  bool touched{};
};

enum class exchange_kind : uint8_t { swap, merge, cycle, paired_swap };
struct partition_exchange {
  size_t ids[4]{};
  uint8_t positions[4]{};
  uint8_t count{};
  exchange_kind kind{};
  int64_t grade{};
};

struct exchange_menu {
  static constexpr size_t capacity = 96;
  partition_exchange exchanges[capacity]{};
  size_t size{};

  bool keep(partition_exchange candidate, topology_bound_meter& work, size_t limit = capacity) noexcept {
    auto i = size < limit ? size : limit - 1;
    if (!work.take()) return false;
    if (size == limit && candidate.grade <= exchanges[i].grade) return true;
    while (i && exchanges[i - 1].grade < candidate.grade) {
      if (!work.take()) return false;
      exchanges[i] = exchanges[i - 1];
      --i;
    }
    exchanges[i] = candidate;
    size += size < limit;
    return true;
  }
};

class partition_refinement {
  static constexpr size_t ordinary_selection = 24, selection_size = 30;
  static constexpr size_t cycle_slots = 24;
  struct slot { size_t id{}; uint8_t position{}; };
  struct measured_exchange {
    partition_entry entries[4]{};
    size_t ids[4]{}, count{};
    uint64_t lower{};
  };
  struct measured_swap { partition_exchange move{}; uint64_t lower{}; };
  struct cached_block { uint64_t key{}; partition_entry price{}; };

  topology_bound_input input_;
  const uint64_t* scores_;
  memory_budget& memory_;
  topology_bound_meter& work_;
  error& err_;
  topology_repartition_report& report_;
  const bool count_only_, price_only_, wide_search_;
  buffer<partition_entry> entries_;
  buffer<cached_block> prices_;
  buffer<uint8_t> floors_;
  buffer<uint64_t> priorities_;
  tuple_classes projection_;

  bool metric_price(const topology_counted_block& counted, size_t width, uint64_t& lower) noexcept {
    if (counted.rows.size() > 5 && counted.components <= 1) return true;
    // A one-time measurement can afford the structural proof's full metric
    // allowance. Many repeated exchange prices still use the smaller cap.
    const uint64_t allowance = counted.components >= 64 ? (price_only_ ? 2'000'000 : 1'000'000) : 250'000;
    const auto limit = work_.limit;
    const bool sliced = allowance < limit - work_.used;
    if (sliced) work_.limit = work_.used + allowance;
    uint64_t metric{};
    const auto complete = topology_structure_detail::metric_floor(counted, width, memory_, work_, metric, err_);
    work_.limit = limit;
    if (complete) {
      if (metric > lower) lower = metric;
      return true;
    }
    if (sliced && work_.stop == topology_bound_stop::work_limit && err_.code == errc::none) {
      work_.stop = topology_bound_stop::none;
      return true;
    }
    return false;
  }

  bool tally(const topology_projected_block& block, partition_entry& entry) noexcept {
    entry = {};
    entry.block = block;
    if (!block.count) return true;
    if (!work_.take(block.count)) return false;
    uint64_t witness{};
    for (size_t i = 0; i < block.count; ++i) {
      const auto site = block.sites[i] - 1;
      entry.lower += floors_[site];
      if (scores_ && !checked_add(witness, scores_[site], witness))
        return fail(err_, errc::overflow, site + 1, "repartition witness score overflows");
    }
    if (block.count > 1) {
      topology_counted_block counted{memory_};
      if (!count_topology_block(input_, block.sites, block.count, memory_, work_, counted, err_))
        return false;
      if (counted.lower > entry.lower) entry.lower = counted.lower;
      entry.distinct = counted.rows.size();
      if (wide_search_ && !metric_price(counted, block.count, entry.lower)) return false;
    } else {
      entry.distinct = entry.lower + 1;
    }
    entry.headroom = witness > entry.lower ? witness - entry.lower : 0;
    return true;
  }

  bool candidate_price(const topology_projected_block& block, partition_entry& price) noexcept {
    if (!wide_search_ || block.count < 2) return tally(block, price);
    if (!work_.take(block.count + 1)) return false;
    uint64_t key = block.count;
    for (size_t i = 0; i < block.count; ++i) key = ogi::hash<uint64_t>{}(key + block.sites[i]);
    for (const auto& saved : prices_) {
      if (!work_.take()) return false;
      if (saved.key != key || saved.price.block.count != block.count) continue;
      if (!work_.take(block.count)) return false;
      size_t i{};
      while (i < block.count && saved.price.block.sites[i] == block.sites[i]) ++i;
      if (i == block.count) { price = saved.price; return true; }
    }
    if (!tally(block, price) || (prices_.size() == prices_.capacity() && !work_.take(prices_.size()))) return false;
    return prices_.push({key, price}, err_);
  }

  bool initialize(const buffer<topology_projected_block>& owned) noexcept {
    buffer<site_priority> facts{memory_, true};
    buffer<uint8_t> assigned{memory_, true};
    if (!inspect_sites(input_, scores_, 0, facts, work_, err_) || !work_.take(input_.sites) ||
        !assigned.resize(input_.sites, err_) || !work_.take(input_.sites) ||
        !floors_.resize(input_.sites, err_)) return false;
    uint64_t lower{};
    if (!work_.take(facts.size())) return false;
    for (const auto& fact : facts) {
      floors_[fact.site] = fact.floor;
      if (!checked_add(lower, fact.floor, lower))
        return fail(err_, errc::overflow, fact.site + 1, "repartition singleton floor overflows");
    }
    for (const auto& block : owned) {
      if (block.count < 2 || block.count > topology_projected_block::capacity)
        return fail(err_, errc::invalid_graph, block.count, "invalid repartition seed width");
      uint64_t removed{};
      if (!work_.take(block.count)) return false;
      for (size_t i = 0; i < block.count; ++i) {
        const auto site = block.sites[i];
        if (!site || site > input_.sites || assigned[site - 1])
          return fail(err_, errc::invalid_graph, site, "repeated or invalid repartition seed coordinate");
        assigned[site - 1] = 1;
        removed += floors_[site - 1];
      }
      partition_entry entry{};
      if (!tally(block, entry) || !entries_.push(entry, err_)) return false;
      if (removed > lower || !checked_add(lower - removed, entry.lower, lower))
        return fail(err_, errc::overflow, removed, "repartition seed floor overflows");
    }
    report_.initial_lower = report_.lower = lower;
    report_.available = true;
    if (price_only_) return true;

    // Keep a small window of unused coordinates. Columns outside it retain
    // their singleton floor and never enter a speculative move.
    buffer<uint64_t> singles{memory_, true};
    for (size_t i = 0; i < facts.size(); ++i)
      if (!work_.take() || (!assigned[facts[i].site] && !singles.push(i, err_))) return false;
    order_context context{facts, work_, scores_ ? seed_order::witness : seed_order::support};
    if (singles.size() > 1 &&
        !ogi::controlled_fallible_sort_u64(singles.data(), singles.size(), by_seed, &context,
                                          {&work_, charge_swap})) return false;
    const auto count = singles.size() < 24 ? singles.size() : size_t{24};
    for (size_t i = 0; i < count; ++i) {
      partition_entry single{};
      if (!tally({{facts[singles[i]].site + 1}, 1}, single) || !entries_.push(single, err_)) return false;
    }
    return entries_.size() < 2 || projection_.prepare(work_, err_);
  }

  bool select(size_t (&selected)[selection_size], size_t& count, size_t shifted_window) noexcept {
    priorities_.clear();
    for (size_t i = 0; i < entries_.size(); ++i)
      if (!work_.take() || (entries_[i].block.count && !priorities_.push(i, err_))) return false;
    const auto order = [](void* opaque, uint64_t i, uint64_t j, int& cmp) noexcept {
      auto& self = *static_cast<partition_refinement*>(opaque);
      if (!self.work_.take()) return false;
      const auto& a = self.entries_[i];
      const auto& b = self.entries_[j];
      const auto surplus_a = a.lower - (a.distinct - 1);
      const auto surplus_b = b.lower - (b.distinct - 1);
      if (a.touched != b.touched) cmp = a.touched ? -1 : 1;
      else if (surplus_a != surplus_b) cmp = surplus_a > surplus_b ? -1 : 1;
      else if (a.distinct != b.distinct) cmp = a.distinct > b.distinct ? -1 : 1;
      else if (a.headroom != b.headroom) cmp = a.headroom > b.headroom ? -1 : 1;
      else cmp = i < j ? -1 : int(i != j);
      return true;
    };
    if (priorities_.size() > 1 &&
        !ogi::controlled_fallible_sort_u64(priorities_.data(), priorities_.size(), order, this,
                                          {&work_, charge_swap})) return false;
    const auto limit = wide_search_ ? selection_size : input_.leaves <= 1024 ? ordinary_selection : size_t{12};
    size_t multis{}, singles{}, skipped{};
    for (const auto i : priorities_) {
      if (!work_.take()) return false;
      if (entries_[i].block.count > 1 && multis < limit - 4) {
        if (multis == 8 && skipped < (count_only_ ? 4 : 6) * shifted_window) { ++skipped; continue; }
        selected[count++] = i;
        ++multis;
      }
      if (entries_[i].block.count == 1 && singles < 4) { selected[count++] = i; ++singles; }
      if (count == limit) break;
    }
    // Let either family use slots left over by the other.
    for (const auto i : priorities_) {
      if (count == limit) break;
      if (!work_.take(count + 1)) return false;
      bool listed{};
      for (size_t j = 0; j < count; ++j) listed |= selected[j] == i;
      if (!listed) selected[count++] = i;
    }
    return true;
  }

  bool refine_projection(const topology_projected_block& block, size_t omit) noexcept {
    for (size_t i = 0; i < block.count; ++i)
      if (i != omit && !projection_.refine(input_.columns[block.sites[i] - 1], work_, err_))
        return false;
    return true;
  }

  bool offer(exchange_menu& menu, partition_exchange exchange) noexcept {
    ++report_.screened;
    return menu.keep(exchange, work_, shortlist_limit());
  }

  size_t shortlist_limit() const noexcept { return count_only_ ? 48 : exchange_menu::capacity; }

  bool screen(exchange_menu (&menus)[3], size_t round, size_t shifted_window) noexcept {
    size_t selected[selection_size]{}, count{};
    if (!select(selected, count, shifted_window)) return false;
    if (count < 2) return true;
    slot slots[selection_size * topology_projected_block::capacity]{};
    size_t offsets[selection_size + 1]{}, cycles[cycle_slots]{}, cycle_count{};
    size_t n{};
    for (size_t i = 0; i < count; ++i) {
      offsets[i] = n;
      const auto id = selected[i];
      const auto width = size_t(entries_[id].block.count);
      const auto limit = input_.leaves <= 300 ? width : input_.leaves <= 1024 ? size_t{6} : size_t{3};
      const auto choices = width < limit ? width : limit;
      for (size_t j = 0; j < choices; ++j)
        slots[n++] = {id, uint8_t(((round % width) + j * width / choices) % width)};
    }
    offsets[count] = n;
    // Each partial projected block serves every incoming site in this round.
    buffer<int64_t> deltas{memory_, true};
    if (!work_.take(n * n) || !deltas.resize(n * n, err_)) return false;
    for (size_t group = 0; group < count; ++group) {
      const auto& dest = entries_[selected[group]];
      size_t retained[3]{}, best[3]{};
      for (size_t i = offsets[group]; i < offsets[group + 1]; ++i) {
        if (!projection_.reset(work_) || !refine_projection(dest.block, slots[i].position)) return false;
        const auto rows = projection_.distinct();
        if (group < cycle_slots / 3) {
          for (size_t rank = 0; rank < 3; ++rank) {
            if (rows <= retained[rank]) continue;
            for (size_t move = 2; move > rank; --move) {
              retained[move] = retained[move - 1];
              best[move] = best[move - 1];
            }
            retained[rank] = rows;
            best[rank] = i;
            break;
          }
        }
        for (size_t j = 0; j < n; ++j) {
          if (slots[i].id == slots[j].id) continue;
          const auto site = entries_[slots[j].id].block.sites[slots[j].position] - 1;
          size_t delta{};
          if (!projection_.splits(input_.columns[site], work_, delta)) return false;
          deltas[i * n + j] = int64_t(rows + delta) - int64_t(dest.distinct);
        }
      }
      for (size_t i = 0; i < 3 && retained[i]; ++i) cycles[cycle_count++] = best[i];
    }
    for (size_t left = 0; left < count; ++left) {
      for (size_t right = left + 1; right < count; ++right) {
        exchange_menu within_pair{};
        for (size_t a = offsets[left]; a < offsets[left + 1]; ++a) {
          for (size_t b = offsets[right]; b < offsets[right + 1]; ++b) {
            ++report_.screened;
            if (!within_pair.keep({{slots[a].id, slots[b].id}, {slots[a].position, slots[b].position},
                                   2, exchange_kind::swap, deltas[a*n + b] + deltas[b*n + a]}, work_, 4)) return false;
          }
        }
        for (size_t i = 0; i < within_pair.size; ++i)
          if (!menus[0].keep(within_pair.exchanges[i], work_, shortlist_limit())) return false;
      }
    }
    for (size_t i = 0; i < cycle_count; ++i) {
      const auto a = cycles[i];
      for (size_t j = i + 1; j < cycle_count; ++j) {
        const auto b = cycles[j];
        if (slots[a].id == slots[b].id) continue;
        for (size_t k = j + 1; k < cycle_count; ++k) {
          if (!work_.take()) return false;
          const auto c = cycles[k];
          if (slots[c].id == slots[a].id || slots[c].id == slots[b].id) continue;
          if (!offer(menus[2], {{slots[a].id, slots[b].id, slots[c].id},
                                {slots[a].position, slots[b].position, slots[c].position}, 3,
                                exchange_kind::cycle, deltas[a*n+b]+deltas[b*n+c]+deltas[c*n+a]}) ||
              !offer(menus[2], {{slots[a].id, slots[c].id, slots[b].id},
                                {slots[a].position, slots[c].position, slots[b].position}, 3,
                                exchange_kind::cycle, deltas[a*n+c]+deltas[c*n+b]+deltas[b*n+a]})) return false;
        }
      }
    }
    for (size_t a = 0; a < count; ++a) {
      for (size_t b = a + 1; b < count; ++b) {
        if (!work_.take()) return false;
        const auto& left = entries_[selected[a]];
        const auto& right = entries_[selected[b]];
        if (size_t(left.block.count) + right.block.count > topology_projected_block::capacity) continue;
        if (!projection_.reset(work_) || !refine_projection(left.block, no_position) ||
            !refine_projection(right.block, no_position)) return false;
        const auto grade = int64_t(projection_.distinct() + 1) - int64_t(left.distinct + right.distinct);
        const auto first = selected[a] < selected[b] ? selected[a] : selected[b];
        const auto second = selected[a] < selected[b] ? selected[b] : selected[a];
        if (!offer(menus[1], {{first, second}, {}, 2, exchange_kind::merge, grade})) return false;
      }
    }
    return true;
  }

  bool measure(partition_exchange edit, measured_exchange& changed, bool speculate) noexcept {
    topology_projected_block blocks[4]{};
    size_t owners[4]{};
    changed = {};
    auto& lower = changed.lower;
    lower = report_.lower;
    for (size_t i = 0; i < edit.count; ++i) {
      auto& owner = owners[i];
      while (owner < changed.count && changed.ids[owner] != edit.ids[i]) ++owner;
      if (owner < changed.count) continue;
      const auto& entry = entries_[edit.ids[i]];
      if (!work_.take(entry.block.count)) return false;
      changed.ids[changed.count++] = edit.ids[i];
      blocks[owner] = entry.block;
      if (entry.lower > lower) return fail(err_, errc::invalid_graph, i, "repartition old block exceeds floor");
      lower -= entry.lower;
    }
    if (edit.kind == exchange_kind::merge) {
      for (size_t position = 0; position < blocks[1].count; ++position)
        blocks[0].sites[blocks[0].count++] = blocks[1].sites[position];
      blocks[1] = {};
    } else {
      for (size_t i = 0; i < edit.count; ++i) {
        const auto source = edit.kind == exchange_kind::paired_swap ? i ^ size_t{1} : (i + 1) % edit.count;
        blocks[owners[i]].sites[edit.positions[i]] = entries_[edit.ids[source]].block.sites[edit.positions[source]];
      }
    }
    for (size_t i = 0; i < changed.count; ++i) {
      if (!(speculate ? candidate_price(blocks[i], changed.entries[i]) : tally(blocks[i], changed.entries[i])))
        return false;
      if (!checked_add(lower, changed.entries[i].lower, lower))
        return fail(err_, errc::overflow, i, "repartition candidate floor overflows");
    }
    return true;
  }

  bool measure_round(const exchange_menu (&menus)[3], partition_exchange& best) noexcept {
    constexpr size_t swap_pool = 32;
    measured_swap swaps[swap_pool]{};
    size_t kept{};
    const bool paired = input_.leaves <= 1024;
    const auto swap_limit = wide_search_ ? swap_pool : size_t{18};
    auto best_lower = report_.lower;
    const auto assess = [&](partition_exchange move, uint64_t& lower) noexcept {
      measured_exchange candidate{};
      if (!measure(move, candidate, true)) return false;
      ++report_.scored;
      lower = candidate.lower;
      if (lower > best_lower) { best = move; best_lower = lower; }
      return true;
    };
    for (size_t family = 0; family < 3; ++family) {
      const auto limit = paired ? (family == 0 ? (wide_search_ ? exchange_menu::capacity : size_t{48})
                                               : (wide_search_ ? size_t{18} : size_t{12})) : size_t{4};
      const auto& menu = menus[family];
      for (size_t i = 0; i < menu.size && i < limit; ++i) {
        const auto move = menu.exchanges[i];
        uint64_t lower{};
        if (!assess(move, lower)) return false;
        if (!paired || family != 0) continue;
        auto at = kept < swap_limit ? kept : swap_limit - 1;
        if (kept == swap_limit && lower <= swaps[at].lower) continue;
        while (at && lower > swaps[at - 1].lower) {
          if (!work_.take()) return false;
          swaps[at] = swaps[at - 1];
          --at;
        }
        swaps[at] = {move, lower};
        kept += kept < swap_limit;
      }
    }
    exchange_menu bundles[2]{};
    for (size_t i = 0; i < kept; ++i) {
      const auto& first = swaps[i].move;
      for (size_t j = i + 1; j < kept; ++j) {
        if (!work_.take()) return false;
        const auto& second = swaps[j].move;
        bool conflict{}, shared{};
        for (size_t a = 0; a < 2; ++a) {
          for (size_t b = 0; b < 2; ++b) {
            if (first.ids[a] != second.ids[b]) continue;
            shared = true;
            conflict |= first.positions[a] == second.positions[b];
          }
        }
        if (conflict) continue;
        const partition_exchange bundle{{first.ids[0], first.ids[1], second.ids[0], second.ids[1]},
          {first.positions[0], first.positions[1], second.positions[0], second.positions[1]},
          4, exchange_kind::paired_swap, first.grade + second.grade};
        ++report_.screened;
        if (!bundles[shared].keep(bundle, work_, wide_search_ ? 24 : 12)) return false;
      }
    }
    for (const auto& bundle : bundles) {
      for (size_t i = 0; i < bundle.size; ++i) {
        uint64_t lower{};
        if (!assess(bundle.exchanges[i], lower)) return false;
      }
    }
    return true;
  }

  bool install(partition_exchange edit, buffer<topology_projected_block>& owned, bool& adopted) noexcept {
    measured_exchange changed{};
    // Recount from original coordinates without the speculative grade or
    // counters. Ownership must match both directions before publication.
    if (!measure(edit, changed, false)) return false;
    // The contact census can return a weaker floor when less allowance is
    // available for the recount. Keep the existing partition in that case.
    if (changed.lower <= report_.lower) return true;
    size_t before{}, after{};
    for (size_t i = 0; i < changed.count; ++i) {
      const auto& old = entries_[changed.ids[i]].block;
      before += old.count;
      after += changed.entries[i].block.count;
      for (size_t j = 0; j < old.count; ++j) {
        size_t matches{};
        for (size_t k = 0; k < changed.count; ++k) {
          const auto& candidate = changed.entries[k].block;
          if (!work_.take(candidate.count + 1)) return false;
          for (size_t p = 0; p < candidate.count; ++p) matches += candidate.sites[p] == old.sites[j];
        }
        if (matches != 1)
          return fail(err_, errc::invalid_graph, old.sites[j], "repartition changes coordinate ownership");
      }
    }
    if (before != after) return fail(err_, errc::invalid_graph, after, "repartition changes column count");
    size_t size = owned.size();
    for (size_t i = 0; i < changed.count; ++i) {
      size -= entries_[changed.ids[i]].block.count > 1;
      size += changed.entries[i].block.count > 1;
    }
    if (!work_.take(entries_.size()) || !owned.resize(size, err_)) return false;
    for (size_t i = 0; i < changed.count; ++i) {
      changed.entries[i].touched = true;
      entries_[changed.ids[i]] = changed.entries[i];
    }
    size_t written{};
    for (const auto& entry : entries_) if (entry.block.count > 1) owned[written++] = entry.block;
    report_.lower = changed.lower;
    if (edit.kind == exchange_kind::swap || edit.kind == exchange_kind::paired_swap) ++report_.swaps;
    else if (edit.kind == exchange_kind::merge) ++report_.merges;
    else ++report_.cycles;
    adopted = true;
    return true;
  }

 public:
  partition_refinement(topology_bound_input input, const uint64_t* scores, memory_budget& memory,
                       topology_bound_meter& work, topology_repartition_report& report, error& err,
                       topology_repartition_pricing pricing) noexcept
      : input_{input}, scores_{scores}, memory_{memory}, work_{work}, err_{err}, report_{report},
        count_only_{pricing == topology_repartition_pricing::counted},
        price_only_{pricing == topology_repartition_pricing::metric_only},
        wide_search_{price_only_ || (!count_only_ && input.leaves <= 1024 && work.limit - work.used >= 100'000'000)},
        entries_{memory, true}, prices_{memory, true}, floors_{memory, true}, priorities_{memory, true},
        projection_{size_t(input.leaves) + 1, memory} {}

  bool run(buffer<topology_projected_block>& owned) noexcept {
    if (!initialize(owned)) return false;
    if (price_only_) { report_.complete = true; return true; }
    const size_t rounds = wide_search_ ? SIZE_MAX : input_.leaves <= 300 ? 8 : input_.leaves <= 1024 ? 5
                                                                   : input_.leaves <= 4096 ? 2 : 1;
    const size_t stall_windows = wide_search_ ? 3 : input_.leaves <= 1024 ? 2 : 1;
    size_t missed{};
    for (size_t round = 0; round < rounds && entries_.size() >= 2; ++round) {
      ++report_.rounds;
      exchange_menu menus[3]{};
      if (!screen(menus, round, missed)) return false;
      prices_.clear();
      partition_exchange best{};
      const auto limit = work_.limit;
      work_.limit -= (limit - work_.used) / 5;
      const auto measured = measure_round(menus, best);
      work_.limit = limit;
      const bool capped = !measured && work_.stop == topology_bound_stop::work_limit && err_.code == errc::none;
      if (!measured && !capped) return false;
      if (capped) work_.stop = topology_bound_stop::none;
      bool adopted{};
      if (best.count && !install(best, owned, adopted)) return false;
      if (capped) { work_.stop = topology_bound_stop::work_limit; return false; }
      missed = adopted ? 0 : missed + 1;
      if (missed == stall_windows) break;
    }
    report_.complete = true;
    return true;
  }
};

} // namespace

size_t topology_block_schedule_width(uint64_t schedule) noexcept {
  return policy_for(schedule).width;
}

bool propose_topology_blocks(topology_bound_input input, uint64_t schedule, const uint64_t* scores,
                            memory_budget& memory, topology_bound_meter& work,
                            buffer<topology_projected_block>& output, error& err, size_t cap) noexcept {
  output.clear();
  if (!input.leaves || input.leaves >= SIZE_MAX / 4 || (input.sites && !input.columns))
    return fail(err, errc::invalid_graph, 0, "invalid topology block projection extent");
  if (!work.take(0)) return false;
  block_proposer proposal{input, schedule, memory, work, err};
  const bool ready = proposal.run(scores, output, cap);
  if (!ready) output.clear();
  return ready;
}

bool propose_excess_blocks(topology_bound_input input, const uint64_t* scores, size_t shortlist,
                           size_t width, memory_budget& memory, topology_bound_meter& work,
                           buffer<topology_projected_block>& output, error& err) noexcept {
  output.clear();
  if (!scores || !shortlist || width < 2 || width > topology_projected_block::capacity ||
      !input.leaves || input.leaves >= SIZE_MAX / 4 || (input.sites && !input.columns))
    return fail(err, errc::invalid_graph, 0, "invalid excess block proposal");
  block_proposer proposal{input, 0, memory, work, err};
  const auto ready = proposal.excess(scores, shortlist, width, output);
  if (!ready) output.clear();
  return ready;
}

bool refine_topology_partition(topology_bound_input input, const uint64_t* scores, memory_budget& memory,
                               topology_bound_meter& work, buffer<topology_projected_block>& owned,
                               topology_repartition_report& report, error& err,
                               topology_repartition_pricing pricing) noexcept {
  report = {};
  if (!input.leaves || input.leaves >= SIZE_MAX / 4 || input.leaves >= INT64_MAX / 4 ||
      (input.sites && !input.columns))
    return fail(err, errc::invalid_graph, 0, "invalid topology repartition extent");
  if (!work.take(0)) return false;
  partition_refinement refinement{input, scores, memory, work, report, err, pricing};
  return refinement.run(owned);
}

} // namespace matsen
