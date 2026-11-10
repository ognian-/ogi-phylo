#include <ogi_phylo/genome.hpp>
#include <ogi/external_id_index.hpp>
#include "genome_transfer.hpp"

namespace ogi_phylo {
namespace {
constexpr uint64_t leaf_tag = uint64_t{1} << 63;
uint64_t mix(uint64_t value) noexcept {
  value ^= value >> 30; value *= 0xbf58476d1ce4e5b9ULL;
  value ^= value >> 27; value *= 0x94d049bb133111ebULL;
  return value ^ (value >> 31);
}
bool leaf(uint64_t value) noexcept { return value & leaf_tag; }
uint64_t make_leaf(uint32_t position, uint8_t base) noexcept {
  return leaf_tag | (uint64_t(position) << 2) | base;
}
uint32_t leaf_position(uint64_t value) noexcept { return uint32_t((value & ~leaf_tag) >> 2); }
uint8_t leaf_base(uint64_t value) noexcept { return uint8_t(value & 3); }
uint8_t highest_bit(uint32_t value) noexcept { return uint8_t(31 - __builtin_clz(value)); }
void record_work(uint64_t& counter, uint64_t amount = 1) noexcept {
  counter = amount > __UINT64_MAX__ - counter ? __UINT64_MAX__ : counter + amount;
}
bool index_failure(ogi::external_id_index_errc reason,error& err) noexcept {
  if(reason==ogi::external_id_index_errc::visitor_rejected)return false;
  const bool overflow=reason==ogi::external_id_index_errc::extent_overflow;
  return fail(err,overflow?errc::overflow:errc::invalid_graph,0,
    overflow?"genome interning index overflow":"invalid genome interning index");
}
}

bool genome_store::initialize(memory_budget& memory, storage_pool& pool,
                              genome_mode mode, error& err, bool force_hash_collisions) noexcept {
  if (memory_) return fail(err, errc::invalid_graph, 0, "genome store initialized twice");
  memory_ = &memory; mode_ = mode; force_collisions_ = force_hash_collisions;
  index_ = buffer<uint64_t>{memory};
  return entries_.initialize(pool, memory, err) && nodes_.initialize(pool, memory, err);
}
uint32_t genome_store::representative(uint64_t id) const noexcept {
  return leaf(id) ? leaf_position(id) : nodes_[id - 1].representative;
}
uint64_t genome_store::count(uint64_t id) const noexcept {
  return !id ? 0 : leaf(id) ? 1 : nodes_[id - 1].count;
}
uint64_t genome_store::root_fingerprint(uint64_t id) const noexcept {
  return !id ? 0 : leaf(id) ? mix(id) : nodes_[id - 1].fingerprint;
}
bool genome_store::valid(genome_handle handle) const noexcept {
  if (!memory_) return false;
  if (!handle.id) return !handle.count;
  if (mode_ == genome_mode::copied)
    return handle.id - 1 <= entries_.size() && handle.count &&
      handle.count <= entries_.size() - (handle.id - 1);
  if (leaf(handle.id))
    return handle.count == 1 && leaf_position(handle.id) &&
      leaf_position(handle.id) <= uint32_t(__INT32_MAX__) &&
      !(handle.id & ~(leaf_tag | ((uint64_t{1} << 33) - 1)));
  return handle.id <= nodes_.size() && handle.count == nodes_[handle.id - 1].count;
}
uint64_t genome_store::key_hash(uint64_t left, uint64_t right) const noexcept {
  return force_collisions_ ? 0 : mix(left) ^ mix(right + 0x9e3779b97f4a7c15ULL);
}
bool genome_store::grow_index(error& err) noexcept {
  if (index_.size() > __SIZE_MAX__ / 2)
    return fail(err, errc::overflow, 0, "genome interning index overflow");
  const size_t capacity = index_.size() ? index_.size() * 2 : 64;
  buffer<uint64_t> next{*memory_};
  if (!next.resize(capacity, err)) return false;
  const auto rebuilt=ogi::rebuild_external_ids({next.data(),next.size()},nodes_.size(),
    {this,[](const void* context,uint64_t id) noexcept {
      const auto& owner=*static_cast<const genome_store*>(context);
      const auto& node=owner.nodes_[id-1];return owner.key_hash(node.left,node.right);
    }});
  if(!rebuilt)return index_failure(rebuilt.error(),err);
  index_ = static_cast<buffer<uint64_t>&&>(next);
  return true;
}
bool genome_store::intern(uint64_t left, uint64_t right, uint64_t& out, error& err) noexcept {
  if (!left || !right) { out = left ? left : right; return true; }
  size_t slot = 0;
  if (index_.size()) {
    struct key_request {const genome_store& owner;uint64_t left,right;error& err;} current{*this,left,right,err};
    const auto position=ogi::probe_external_ids({index_.data(),index_.size()},key_hash(left,right),
      {&current,[](void* context,uint64_t id) noexcept {
        using action=ogi::external_id_index_action;
        auto& value=*static_cast<key_request*>(context);if(!id)return action::next;
        if(id>value.owner.nodes_.size()) {
          fail(value.err,errc::invalid_graph,id,"invalid genome interning index");return action::reject;
        }
        const auto& existing=value.owner.nodes_[id-1];
        return existing.left==value.left&&existing.right==value.right?action::match:action::next;
      }});
    if(!position)return index_failure(position.error(),err);
    slot=position->slot;
    if(position->id) {
      ++metrics_.intern_hits;out=position->id;return true;
    }
  }
  if (!index_.size() || nodes_.size() + 1 > index_.size() - index_.size() / 4) {
    if (!grow_index(err)) return false;
    const auto position=ogi::probe_external_ids({index_.data(),index_.size()},key_hash(left,right));
    if(!position)return index_failure(position.error(),err);
    slot=position->slot;
  }
  const auto position = representative(left);
  const auto differing = position ^ representative(right);
  if (!differing || count(left) + count(right) > uint64_t(__INT32_MAX__))
    return fail(err, errc::invalid_graph, 0, "invalid genome trie branch");
  const trie_node node{left, right, root_fingerprint(left) ^ root_fingerprint(right),
                       position, uint32_t(count(left) + count(right)), highest_bit(differing)};
  uint64_t index{};
  if (!nodes_.push(node, index, err)) return false;
  out = index + 1; index_[slot] = out;
  return true;
}
bool genome_store::update_root(uint64_t root, uint32_t position, uint8_t base,
                               bool erase, uint64_t& out, error& err) noexcept {
  if (!root) { out = erase ? 0 : make_leaf(position, base); return true; }
  const auto existing_position = representative(root);
  const auto differing = position ^ existing_position;
  if (leaf(root)) {
    if (!differing) { out = erase ? 0 : make_leaf(position, base); return true; }
    if (erase) { out = root; return true; }
    const auto bit = highest_bit(differing);
    const auto added = make_leaf(position, base);
    return (position >> bit) & 1 ? intern(root, added, out, err) : intern(added, root, out, err);
  }
  // Copy only the small branch descriptor; appending a path can grow the
  // chunk-directory, although the nodes themselves have stable addresses.
  const auto node = nodes_[root - 1];
  if (differing && highest_bit(differing) > node.split) {
    if (erase) { out = root; return true; }
    const auto bit = highest_bit(differing);
    const auto added = make_leaf(position, base);
    return (position >> bit) & 1 ? intern(root, added, out, err) : intern(added, root, out, err);
  }
  const bool right = (position >> node.split) & 1;
  const auto previous = right ? node.right : node.left;
  uint64_t replacement{};
  if (!update_root(previous, position, base, erase, replacement, err)) return false;
  if (replacement == previous) { out = root; return true; }
  return right ? intern(node.left, replacement, out, err) : intern(replacement, node.right, out, err);
}
bool genome_store::update(genome_handle parent, int32_t position, int32_t base,
                          int32_t reference_base, genome_handle& out, error& err) noexcept {
  if (!valid(parent) || position <= 0 || base < 0 || base > 3 || reference_base < 0 || reference_base > 3)
    return fail(err, errc::invalid_graph, 0, "invalid genome handle or mutation");
  ++metrics_.updates;
  if (mode_ == genome_mode::shared) {
    uint64_t root{};
    if (!update_root(parent.id, uint32_t(position), uint8_t(base), base == reference_base, root, err)) return false;
    if (root == parent.id) ++metrics_.unchanged_updates;
    out = {root, count(root)};
    return true;
  }
  const uint64_t begin = parent.id ? parent.id - 1 : 0;
  uint64_t lo = 0, hi = parent.count;
  while (lo < hi) {
    const auto mid = lo + (hi - lo) / 2;
    if (entries_[begin + mid].position < position) lo = mid + 1; else hi = mid;
  }
  const bool present = lo < parent.count && entries_[begin + lo].position == position;
  const bool erase = base == reference_base;
  if ((erase && !present) || (present && !erase && entries_[begin + lo].base == base)) {
    ++metrics_.unchanged_updates; out = parent; return true;
  }
  buffer<genome_entry> scratch{*memory_, true};
  if (!materialize(parent, scratch, err)) return false;
  if (erase) {
    for (size_t i = size_t(lo) + 1; i < scratch.size(); ++i) scratch[i - 1] = scratch[i];
    scratch.pop();
  } else if (present) scratch[size_t(lo)].base = base;
  else {
    const auto previous = scratch.size();
    if (!scratch.push({position, base}, err)) return false;
    for (size_t i = previous; i > size_t(lo); --i) scratch[i] = scratch[i - 1];
    scratch[size_t(lo)] = {position, base};
  }
  return from_entries(scratch.data(), scratch.size(), out, err);
}
bool genome_store::build(const genome_entry* entries, size_t size, uint64_t& out, error& err) noexcept {
  if (!size) { out = 0; return true; }
  if (size == 1) { out = make_leaf(uint32_t(entries[0].position), uint8_t(entries[0].base)); return true; }
  const auto bit = highest_bit(uint32_t(entries[0].position) ^ uint32_t(entries[size - 1].position));
  size_t lo = 0, hi = size;
  while (lo < hi) {
    const auto mid = lo + (hi - lo) / 2;
    if ((uint32_t(entries[mid].position) >> bit) & 1) hi = mid; else lo = mid + 1;
  }
  uint64_t left{}, right{};
  return build(entries, lo, left, err) && build(entries + lo, size - lo, right, err) && intern(left, right, out, err);
}
bool genome_store::from_entries(const genome_entry* entries, size_t size,
                                genome_handle& out, error& err) noexcept {
  if (!memory_ || (size && !entries) || size > size_t(__INT32_MAX__))
    return fail(err, errc::invalid_graph, 0, "invalid genome entries");
  for (size_t i = 0; i < size; ++i)
    if (entries[i].position <= 0 || entries[i].base < 0 || entries[i].base > 3 ||
        (i && entries[i - 1].position >= entries[i].position))
      return fail(err, errc::invalid_graph, i, "genome entries must have sorted unique positive positions and valid bases");
  if (!size) { out = {}; return true; }
  if (mode_ == genome_mode::shared) {
    uint64_t root{};
    if (!build(entries, size, root, err)) return false;
    out = {root, size}; return true;
  }
  const uint64_t first = entries_.size();
  for (size_t i = 0; i < size; ++i) {
    uint64_t index{};
    if (!entries_.push(entries[i], index, err)) return false;
  }
  memory_->note_copy(size * sizeof(genome_entry));
  out = {first + 1, size};
  return true;
}
bool genome_store::import_root(const genome_store& source, uint64_t root,
                               uint64_t& out, error& err) noexcept {
  if (!root || leaf(root)) { out = root; return true; }
  const auto node = source.nodes_[root - 1];
  uint64_t left{}, right{};
  return import_root(source, node.left, left, err) && import_root(source, node.right, right, err) && intern(left, right, out, err);
}
bool genome_store::import_from(const genome_store& source, genome_handle handle,
                          genome_handle& out, error& err) noexcept {
  if (!memory_ || !source.valid(handle)) return fail(err, errc::invalid_graph, 0, "invalid imported genome handle");
  if (this == &source) { out = handle; return true; }
  if (mode_ == genome_mode::shared && source.mode_ == genome_mode::shared) {
    uint64_t root{};
    if (!import_root(source, handle.id, root, err)) return false;
    out = {root, handle.count}; return true;
  }
  buffer<genome_entry> scratch{*memory_, true};
  if (!source.materialize(handle, scratch, err)) return false;
  return from_entries(scratch.data(), scratch.size(), out, err);
}

namespace snapshot_detail {
namespace {
struct plan_timer {
  uint64_t& total;
  uint64_t start{clock_ns()};
  ~plan_timer() { record_work(total, clock_ns() - start); }
};
}  // namespace

void shared_genome_transfer::poison() noexcept {
  if (!failed_) record_work(metrics_.failures);
  failed_ = true; ready_ = false;
}
bool shared_genome_transfer::requirements(uint64_t source_branches, size_t& slots,
                                          uint64_t& bytes, error& err) noexcept {
  uint64_t payload{};
  if (source_branches > __SIZE_MAX__ ||
      !checked_mul(source_branches, sizeof(uint64_t), payload) || payload > __SIZE_MAX__)
    return fail(err, errc::overflow, 0, "shared genome transfer map size overflow");
  slots = size_t(source_branches); bytes = payload;
  return true;
}
bool shared_genome_transfer::prepare(const genome_store& source, genome_store& destination,
                                     error& err) noexcept {
  record_work(metrics_.calls);
  plan_timer timer{metrics_.plan_ns};
  if (attempted_ || failed_) {
    poison(); return fail(err, errc::invalid_graph, 0, "shared genome transfer preparation is one-shot");
  }
  attempted_ = true;
  if (&source == &destination || !source.memory_ || !destination.memory_) {
    poison(); return fail(err, errc::invalid_graph, 0, "shared genome transfer requires distinct initialized stores");
  }
  if (source.mode_ != genome_mode::shared || destination.mode_ != genome_mode::shared) {
    poison(); return fail(err, errc::unsupported, 0, "shared genome transfer requires shared stores");
  }
  source_ = &source; destination_ = &destination;
  metrics_.source_branches = source.nodes_.size();
  size_t slots{}; uint64_t bytes{};
  if (!requirements(metrics_.source_branches, slots, bytes, err)) { poison(); return false; }
  map_ = buffer<uint64_t>{*destination.memory_, true};
  const auto allocated = map_.resize(slots, err);
  metrics_.map_slots = map_.capacity(); metrics_.map_bytes = uint64_t(map_.capacity()) * sizeof(uint64_t);
  if (!allocated) { poison(); return false; }
  metrics_.zeroed_bytes = bytes;
  ready_ = true;
  return true;
}
bool shared_genome_transfer::prepare_reachable(const genome_store& source, genome_store& destination,
                                               error& err) noexcept {
  record_work(metrics_.calls);
  plan_timer timer{metrics_.plan_ns};
  if (attempted_ || failed_) {
    poison(); return fail(err,errc::invalid_graph,0,"shared genome transfer preparation is one-shot");
  }
  attempted_ = true; reachable_ = metrics_.reachable_memo = true;
  if (&source == &destination || !source.memory_ || !destination.memory_) {
    poison(); return fail(err,errc::invalid_graph,0,"shared genome transfer requires distinct initialized stores");
  }
  if (source.mode_ != genome_mode::shared || destination.mode_ != genome_mode::shared) {
    poison(); return fail(err,errc::unsupported,0,"shared genome transfer requires shared stores");
  }
  source_ = &source; destination_ = &destination;
  metrics_.source_branches = source.nodes_.size(); size_t slots{};
  if (!requirements(metrics_.source_branches,slots,dense_bytes_,err)) { poison(); return false; }
  map_ = buffer<uint64_t>{*destination.memory_,true};
  sparse_ = buffer<memo_slot>{*destination.memory_,true};
  ready_ = true; return true;
}
uint64_t shared_genome_transfer::find_reachable(uint64_t root) noexcept {
  if (!sparse_.size()) return 0;
  const auto mask = sparse_.size()-1;
  auto slot = size_t(mix(root)) & mask;
  for (;;) {
    record_work(metrics_.memo_probes);
    const auto value = sparse_[slot];
    if (!value.source || value.source == root) return value.destination;
    slot = (slot+1) & mask;
  }
}
bool shared_genome_transfer::grow_reachable(error& err) noexcept {
  plan_timer timer{metrics_.plan_ns};
  if (sparse_.size() > __SIZE_MAX__/2)
    return fail(err,errc::overflow,0,"reachable genome transfer capacity overflow");
  const size_t capacity = sparse_.size() ? sparse_.size()*2 : 16;
  uint64_t bytes{};
  if (!checked_mul(capacity,sizeof(memo_slot),bytes) || bytes > __SIZE_MAX__)
    return fail(err,errc::overflow,0,"reachable genome transfer map size overflow");
  if (bytes >= dense_bytes_) {
    buffer<uint64_t> next{*destination_->memory_,true};
    if (!next.resize(size_t(metrics_.source_branches),err)) return false;
    record_work(metrics_.zeroed_bytes,dense_bytes_);
    for (const auto value : sparse_)
      if (value.source) next[size_t(value.source-1)] = value.destination;
    const auto copied = metrics_.memo_entries*sizeof(uint64_t);
    destination_->memory_->note_copy(copied); record_work(metrics_.memo_copy_bytes,copied);
    map_ = static_cast<buffer<uint64_t>&&>(next);
    sparse_ = buffer<memo_slot>{}; dense_ = true;
    record_work(metrics_.dense_promotions);
    if (map_.capacity() > metrics_.map_slots) metrics_.map_slots = map_.capacity();
    if (dense_bytes_ > metrics_.map_bytes) metrics_.map_bytes = dense_bytes_;
    return true;
  }
  buffer<memo_slot> next{*destination_->memory_,true};
  if (!next.resize(capacity,err)) return false;
  record_work(metrics_.zeroed_bytes,bytes);
  for (const auto value : sparse_) if (value.source) {
    auto slot = size_t(mix(value.source)) & (capacity-1);
    while (next[slot].source) { record_work(metrics_.memo_probes); slot = (slot+1) & (capacity-1); }
    record_work(metrics_.memo_probes); next[slot] = value;
  }
  const auto copied = metrics_.memo_entries*sizeof(memo_slot);
  destination_->memory_->note_copy(copied); record_work(metrics_.memo_copy_bytes,copied);
  sparse_ = static_cast<buffer<memo_slot>&&>(next);
  record_work(metrics_.memo_grows);
  if (capacity > metrics_.map_slots) metrics_.map_slots = capacity;
  if (bytes > metrics_.map_bytes) metrics_.map_bytes = bytes;
  return true;
}
bool shared_genome_transfer::remember_reachable(uint64_t root, uint64_t destination, error& err) noexcept {
  if (!dense_ && metrics_.memo_entries >= sparse_.size()/2 && !grow_reachable(err)) return false;
  if (dense_) map_[size_t(root-1)] = destination;
  else {
    const auto mask = sparse_.size()-1; auto slot = size_t(mix(root)) & mask;
    while (sparse_[slot].source && sparse_[slot].source != root) {
      record_work(metrics_.memo_probes); slot = (slot+1) & mask;
    }
    record_work(metrics_.memo_probes); sparse_[slot] = {root,destination};
  }
  record_work(metrics_.memo_entries); return true;
}
bool shared_genome_transfer::prepared() const noexcept {
  return ready_ && !failed_ && source_ && destination_ && source_->memory_ && destination_->memory_ &&
    source_->mode_ == genome_mode::shared && destination_->mode_ == genome_mode::shared &&
    source_->nodes_.size() == metrics_.source_branches;
}
bool shared_genome_transfer::bound_to(const genome_store& destination) const noexcept {
  return prepared() && destination_ == &destination;
}
bool shared_genome_transfer::valid_destination(genome_handle handle) const noexcept {
  return prepared() && destination_->valid(handle);
}
void shared_genome_transfer::release_workspace() noexcept {
  map_ = buffer<uint64_t>{};
  sparse_ = buffer<memo_slot>{};
  source_ = nullptr; destination_ = nullptr; ready_ = false;
}
bool shared_genome_transfer::import_root(uint64_t root, unsigned depth, unsigned parent_split,
                                         uint64_t& out, error& err) noexcept {
  if (!root) { out = 0; return true; }
  if (leaf(root)) {
    if (!source_->valid({root, 1}))
      return fail(err, errc::invalid_graph, 0, "invalid shared genome transfer leaf");
    out = root; return true;
  }
  if (depth >= 31 || root > metrics_.source_branches || ((!reachable_ || dense_) && root > map_.size()))
    return fail(err, errc::invalid_graph, root, "shared genome transfer branch or depth exceeds plan");
  const auto mapped = reachable_ && !dense_ ? find_reachable(root) : map_[size_t(root - 1)];
  if (mapped) { record_work(metrics_.memo_hits); out = mapped; return true; }
  const auto node = source_->nodes_[root - 1];
  if (node.split >= parent_split || !node.left || !node.right ||
      (!leaf(node.left) && node.left >= root) || (!leaf(node.right) && node.right >= root))
    return fail(err, errc::invalid_graph, root, "invalid shared genome transfer branch");
  record_work(metrics_.branches);
  uint64_t left{}, right{};
  if (!import_root(node.left, depth + 1, node.split, left, err) ||
      !import_root(node.right, depth + 1, node.split, right, err)) return false;
  record_work(metrics_.intern_attempts);
  const auto old_nodes = destination_->nodes_.size();
  const auto old_hits = destination_->metrics_.intern_hits;
  uint64_t imported{};
  const auto okay = destination_->intern(left, right, imported, err);
  record_work(metrics_.new_branches, destination_->nodes_.size() - old_nodes);
  record_work(metrics_.intern_hits, destination_->metrics_.intern_hits - old_hits);
  if (!okay) return false;
  if (reachable_) {
    if (!remember_reachable(root,imported,err)) return false;
  } else map_[size_t(root-1)] = imported;
  out = imported;
  return true;
}
bool shared_genome_transfer::import(genome_handle handle, genome_handle& out, error& err) noexcept {
  record_work(metrics_.roots);
  if (!prepared()) {
    poison(); return fail(err, errc::invalid_graph, 0, "shared genome transfer session is unusable");
  }
  if (!source_->valid(handle)) {
    poison(); return fail(err, errc::invalid_graph, 0, "invalid shared genome transfer handle");
  }
  uint64_t imported{};
  if (!import_root(handle.id, 0, 31, imported, err)) { poison(); return false; }
  const genome_handle result{imported, handle.count};
  if (!destination_->valid(result)) {
    poison(); return fail(err, errc::invalid_graph, 0, "shared genome transfer count mismatch");
  }
  out = result; record_work(imported_roots_);
  return true;
}
}  // namespace snapshot_detail

genome_cursor genome_store::begin(genome_handle handle) const noexcept {
  genome_cursor cursor{};
  if (!valid(handle) || !handle.id) return cursor;
  if (mode_ == genome_mode::copied) {
    cursor.copied_index = handle.id - 1;
    cursor.copied_end = cursor.copied_index + handle.count;
  } else cursor.pending[cursor.pending_count++] = handle.id;
  return cursor;
}
bool genome_store::next(genome_cursor& cursor, genome_entry& out) const noexcept {
  return next(cursor, out, nullptr);
}
bool genome_store::next(genome_cursor& cursor, genome_entry& out, genome_work* work) const noexcept {
  if (mode_ == genome_mode::copied) {
    if (cursor.copied_index == cursor.copied_end) return false;
    out = entries_[cursor.copied_index++];
    if (work) record_work(work->leaf_visits);
    return true;
  }
  while (cursor.pending_count) {
    const auto root = cursor.pending[--cursor.pending_count];
    if (leaf(root)) {
      out = {int32_t(leaf_position(root)), int32_t(leaf_base(root))};
      if (work) record_work(work->leaf_visits);
      return true;
    }
    const auto& node = nodes_[root - 1];
    cursor.pending[cursor.pending_count++] = node.right;
    cursor.pending[cursor.pending_count++] = node.left;
    if (work) record_work(work->branch_visits);
  }
  return false;
}
bool genome_store::materialize(genome_handle handle, buffer<genome_entry>& out, error& err) const noexcept {
  if (!valid(handle) || handle.count > __SIZE_MAX__)
    return fail(err, errc::invalid_graph, 0, "invalid materialized genome handle");
  if (!out.resize(size_t(handle.count), err)) return false;
  auto cursor = begin(handle); genome_entry entry{}; size_t index = 0;
  while (next(cursor, entry)) out[index++] = entry;
  memory_->note_copy(handle.count * sizeof(genome_entry));
  return true;
}
bool genome_store::exact_equal(genome_handle left, genome_handle right) const noexcept {
  if (!valid(left) || !valid(right) || left.count != right.count) return false;
  if (left.id == right.id) return true;
  if (mode_ == genome_mode::shared) return false; // Canonical, exactly interned trie roots.
  auto a = begin(left), b = begin(right); genome_entry av{}, bv{};
  while (next(a, av)) {
    if (!next(b, bv) || av.position != bv.position || av.base != bv.base) return false;
  }
  return !next(b, bv);
}
uint64_t genome_store::fingerprint(genome_handle handle) const noexcept {
  if (!valid(handle)) return 0;
  if (mode_ == genome_mode::shared) return root_fingerprint(handle.id);
  uint64_t hash = 0; auto cursor = begin(handle); genome_entry value{};
  while (next(cursor, value)) hash ^= mix(make_leaf(uint32_t(value.position), uint8_t(value.base)));
  return hash;
}
bool genome_store::lookup(genome_handle handle, int32_t position, bool& present,
                           int32_t& base, error& err, genome_work* work) const noexcept {
  if (!valid(handle) || position <= 0)
    return fail(err, errc::invalid_graph, 0, "invalid genome lookup handle or position");
  bool found = false; int32_t value{};
  if (mode_ == genome_mode::copied) {
    uint64_t lo{}, hi = handle.count, begin = handle.id ? handle.id - 1 : 0;
    while (lo < hi) {
      auto mid = lo + (hi - lo) / 2;
      if (work) record_work(work->leaf_visits);
      const auto& candidate = entries_[begin + mid];
      if (candidate.position < position) lo = mid + 1;
      else if (candidate.position > position) hi = mid;
      else { found = true; value = candidate.base; break; }
    }
  } else {
    auto root = handle.id;
    while (root && !leaf(root)) {
      if (work) record_work(work->branch_visits);
      const auto& node = nodes_[root - 1];
      root = (uint32_t(position) >> node.split) & 1 ? node.right : node.left;
    }
    if (root) {
      if (work) record_work(work->leaf_visits);
      found = leaf_position(root) == uint32_t(position);
      if (found) value = leaf_base(root);
    }
  }
  present = found; base = value; return true;
}

bool genome_store::begin_difference(genome_handle left, const genome_store& other,
                                    genome_handle right, genome_difference_cursor& out, error& err) const noexcept {
  if (!valid(left) || !other.valid(right))
    return fail(err, errc::invalid_graph, 0, "invalid compared genome handle");
  genome_difference_cursor cursor{};
  cursor.owner = this; cursor.other = &other;
  cursor.shared = this == &other && mode_ == genome_mode::shared;
  cursor.left = begin(left); cursor.right = other.begin(right);
  out = cursor;
  return true;
}

bool genome_store::next_difference(genome_difference_cursor& cursor, genome_difference& out,
                                   genome_work* work) const noexcept {
  if (cursor.owner != this || !cursor.other) return false;
  auto expand = [&](genome_cursor& pending) {
    const auto root = pending.pending[--pending.pending_count];
    const auto& node = nodes_[root - 1];
    pending.pending[pending.pending_count++] = node.right;
    pending.pending[pending.pending_count++] = node.left;
    if (work) record_work(work->branch_visits);
  };
  auto read = [&](const genome_store& store, genome_cursor& pending, genome_entry& value) {
    if (store.mode_ == genome_mode::copied) {
      if (pending.copied_index == pending.copied_end) return false;
      value = store.entries_[pending.copied_index++];
      if (work) record_work(work->leaf_visits);
      return true;
    }
    while (pending.pending_count) {
      const auto root = pending.pending[--pending.pending_count];
      if (leaf(root)) {
        value = {int32_t(leaf_position(root)), int32_t(leaf_base(root))};
        if (work) record_work(work->leaf_visits);
        return true;
      }
      const auto& node = store.nodes_[root - 1];
      pending.pending[pending.pending_count++] = node.right;
      pending.pending[pending.pending_count++] = node.left;
      if (work) record_work(work->branch_visits);
    }
    return false;
  };
  if (!cursor.shared) {
    // This fallback deliberately never compares IDs, even if unrelated stores
    // happened to assign equal numeric root IDs or encoded leaf IDs.
    for (;;) {
      if (!cursor.left_ready && !cursor.left_done) {
        cursor.left_ready = read(*this, cursor.left, cursor.left_entry);
        cursor.left_done = !cursor.left_ready;
      }
      if (!cursor.right_ready && !cursor.right_done) {
        cursor.right_ready = read(*cursor.other, cursor.right, cursor.right_entry);
        cursor.right_done = !cursor.right_ready;
      }
      if (!cursor.left_ready && !cursor.right_ready) return false;
      const auto a = cursor.left_entry, b = cursor.right_entry;
      if (cursor.left_ready && cursor.right_ready && a.position == b.position) {
        cursor.left_ready = cursor.right_ready = false;
        if (a.base == b.base) continue;
        out = {a.position, a.base, b.base, true, true}; return true;
      }
      if (cursor.left_ready && (!cursor.right_ready || a.position < b.position)) {
        cursor.left_ready = false;
        out = {a.position, a.base, 0, true, false}; return true;
      }
      cursor.right_ready = false;
      out = {b.position, 0, b.base, false, true}; return true;
    }
  }
  // Patricia branches may cover unequal prefixes after an insertion/deletion.
  // Refine only the wider overlapping prefix until the frontiers align. A
  // blind paired descent could split a shared subtree before finding its ID.
  for (;;) {
    if (!cursor.left.pending_count && !cursor.right.pending_count) return false;
    if (!cursor.left.pending_count || !cursor.right.pending_count) {
      const bool have_left = cursor.left.pending_count;
      genome_entry value{};
      if (have_left) (void)read(*this, cursor.left, value);
      else (void)read(*this, cursor.right, value);
      out = {value.position, have_left ? value.base : 0, have_left ? 0 : value.base, have_left, !have_left};
      return true;
    }
    const auto left = cursor.left.pending[cursor.left.pending_count - 1];
    const auto right = cursor.right.pending[cursor.right.pending_count - 1];
    if (left == right) {
      --cursor.left.pending_count; --cursor.right.pending_count;
      if (work) {
        record_work(work->shared_subtrees_skipped);
        record_work(work->shared_entries_skipped, count(left));
      }
      continue;
    }
    if (leaf(left) && leaf(right)) {
      const auto a = leaf_position(left), b = leaf_position(right);
      if (a == b) {
        --cursor.left.pending_count; --cursor.right.pending_count;
        if (work) record_work(work->leaf_visits, 2);
        out = {int32_t(a), int32_t(leaf_base(left)), int32_t(leaf_base(right)), true, true};
      } else if (a < b) {
        --cursor.left.pending_count;
        if (work) record_work(work->leaf_visits);
        out = {int32_t(a), int32_t(leaf_base(left)), 0, true, false};
      } else {
        --cursor.right.pending_count;
        if (work) record_work(work->leaf_visits);
        out = {int32_t(b), 0, int32_t(leaf_base(right)), false, true};
      }
      return true;
    }
    const int left_bit = leaf(left) ? -1 : int(nodes_[left - 1].split);
    const int right_bit = leaf(right) ? -1 : int(nodes_[right - 1].split);
    const uint64_t left_width = uint64_t{1} << (left_bit + 1);
    const uint64_t right_width = uint64_t{1} << (right_bit + 1);
    const auto left_begin = uint64_t(representative(left)) & ~(left_width - 1);
    const auto right_begin = uint64_t(representative(right)) & ~(right_width - 1);
    if (left_begin + left_width <= right_begin || right_begin + right_width <= left_begin) {
      const bool take_left = left_begin < right_begin;
      genome_entry value{};
      if (take_left) (void)read(*this, cursor.left, value);
      else (void)read(*this, cursor.right, value);
      out = {value.position, take_left ? value.base : 0, take_left ? 0 : value.base, take_left, !take_left};
      return true;
    }
    if (left_bit >= right_bit) expand(cursor.left);
    if (right_bit >= left_bit) expand(cursor.right);
  }
}

bool genome_store::compare(genome_handle left, const genome_store& other, genome_handle right,
                           int& result, error& err, genome_work* work) const noexcept {
  genome_difference_cursor cursor{};
  if (!begin_difference(left, other, right, cursor, err)) return false;
  genome_difference difference{};
  if (!next_difference(cursor, difference, work)) { result = 0; return true; }
  if (difference.left_present && difference.right_present) {
    result = difference.left_base < difference.right_base ? -1 : 1;
  } else if (difference.left_present) {
    // A position present only on the left precedes the next right position,
    // unless the right sequence ended at their equal prefix (shorter first).
    const bool right_remaining = cursor.shared ? cursor.right.pending_count != 0 : cursor.right_ready;
    result = right_remaining ? -1 : 1;
  } else {
    const bool left_remaining = cursor.shared ? cursor.left.pending_count != 0 : cursor.left_ready;
    result = left_remaining ? 1 : -1;
  }
  return true;
}

}  // namespace ogi_phylo
