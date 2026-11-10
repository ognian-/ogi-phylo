#include <ogi_phylo/leaf_set.hpp>
#include <ogi/external_id_index.hpp>
#include "leaf_set_transfer.hpp"

namespace ogi_phylo {
namespace {
constexpr uint64_t leaf_tag = uint64_t{1} << 63;
bool leaf(uint64_t id) noexcept { return id & leaf_tag; }
uint64_t rank_of(uint64_t id) noexcept { return id & ~leaf_tag; }
uint8_t highest_bit(uint64_t value) noexcept { return uint8_t(63 - __builtin_clzll(value)); }
uint64_t mix(uint64_t value) noexcept {
  value ^= value >> 30; value *= 0xbf58476d1ce4e5b9ULL;
  value ^= value >> 27; value *= 0x94d049bb133111ebULL;
  return value ^ (value >> 31);
}
bool index_failure(ogi::external_id_index_errc reason,error& err) noexcept {
  if(reason==ogi::external_id_index_errc::visitor_rejected)return false;
  const bool overflow=reason==ogi::external_id_index_errc::extent_overflow;
  return fail(err,overflow?errc::overflow:errc::invalid_graph,0,
    overflow?"leaf-set interning index overflow":"invalid leaf-set interning index");
}
}  // namespace

bool leaf_set_workspace::reserve(size_t max_operands, error& err) noexcept {
  if (max_operands <= capacity_) return true;
  uint64_t slots{}, bytes{};
  if (!checked_mul(uint64_t(max_operands), 64, slots) ||
      !checked_mul(slots, sizeof(uint64_t), bytes) || bytes > __SIZE_MAX__)
    return fail(err, errc::overflow, 0, "leaf-set multiway workspace overflow");
  if (!roots_.resize(size_t(slots), err)) return false;
  capacity_ = max_operands;
  return true;
}

bool leaf_set_store::initialize(memory_budget& memory, storage_pool& pool,
                                error& err, bool force_hash_collisions) noexcept {
  if (memory_) return fail(err, errc::invalid_graph, 0, "leaf-set store initialized twice");
  memory_ = &memory; force_collisions_ = force_hash_collisions;
  index_ = buffer<uint64_t>{memory};
  return nodes_.initialize(pool, memory, err);
}
bool leaf_set_store::valid(leaf_set_handle handle) const noexcept {
  if (!memory_) return false;
  if (!handle.id) return !handle.count;
  if (leaf(handle.id)) return handle.count == 1;
  return handle.id <= nodes_.size() && handle.count == nodes_[handle.id - 1].count;
}
uint64_t leaf_set_store::representative(uint64_t id) const noexcept {
  return leaf(id) ? rank_of(id) : nodes_[id - 1].representative;
}
uint64_t leaf_set_store::count(uint64_t id) const noexcept {
  return !id ? 0 : leaf(id) ? 1 : nodes_[id - 1].count;
}
uint64_t leaf_set_store::key_hash(uint64_t left, uint64_t right) const noexcept {
  return force_collisions_ ? 0 : mix(left) ^ mix(right + 0x9e3779b97f4a7c15ULL);
}
bool leaf_set_store::grow_index(error& err) noexcept {
  if (index_.size() > __SIZE_MAX__ / 2)
    return fail(err, errc::overflow, 0, "leaf-set interning index overflow");
  const size_t capacity = index_.empty() ? 64 : index_.size() * 2;
  buffer<uint64_t> next{*memory_};
  if (!next.resize(capacity, err)) return false;
  const auto rebuilt=ogi::rebuild_external_ids({next.data(),next.size()},nodes_.size(),
    {this,[](const void* context,uint64_t id) noexcept {
      const auto& owner=*static_cast<const leaf_set_store*>(context);
      const auto& node=owner.nodes_[id-1];return owner.key_hash(node.left,node.right);
    }});
  if(!rebuilt)return index_failure(rebuilt.error(),err);
  index_ = static_cast<buffer<uint64_t>&&>(next);
  return true;
}
bool leaf_set_store::intern(uint64_t left, uint64_t right, uint64_t& out, error& err) noexcept {
  if (!left || !right) { out = left ? left : right; return true; }
  size_t slot{};
  if (!index_.empty()) {
    struct key_request {const leaf_set_store& owner;uint64_t left,right;error& err;} current{*this,left,right,err};
    const auto position=ogi::probe_external_ids({index_.data(),index_.size()},key_hash(left,right),
      {&current,[](void* context,uint64_t id) noexcept {
        using action=ogi::external_id_index_action;
        auto& value=*static_cast<key_request*>(context);if(!id)return action::next;
        if(id>value.owner.nodes_.size()) {
          fail(value.err,errc::invalid_graph,id,"invalid leaf-set interning index");return action::reject;
        }
        const auto& old=value.owner.nodes_[id-1];
        return old.left==value.left&&old.right==value.right?action::match:action::next;
      }});
    if(!position)return index_failure(position.error(),err);
    slot=position->slot;
    if(position->id) {
      ++metrics_.intern_hits;out=position->id;return true;
    }
  }
  if (nodes_.size() >= leaf_tag - 1)
    return fail(err, errc::overflow, 0, "leaf-set branch handle overflow");
  if (index_.empty() || nodes_.size() + 1 > index_.size() - index_.size() / 4) {
    if (!grow_index(err)) return false;
    const auto position=ogi::probe_external_ids({index_.data(),index_.size()},key_hash(left,right));
    if(!position)return index_failure(position.error(),err);
    slot=position->slot;
  }
  auto first = representative(left), last_prefix = representative(right);
  auto differing = first ^ last_prefix;
  uint64_t members{};
  if (!differing || first >= last_prefix || !checked_add(count(left), count(right), members))
    return fail(err, errc::invalid_graph, 0, "invalid leaf-set radix branch");
  branch node{left, right, first, members, highest_bit(differing)};
  uint64_t index{};
  if (!nodes_.push(node, index, err)) return false;
  out = index + 1; index_[slot] = out;
  return true;
}
bool leaf_set_store::singleton(uint64_t rank, leaf_set_handle& out, error& err) noexcept {
  if (!memory_ || rank > uint64_t(__INT64_MAX__))
    return fail(err, errc::invalid_graph, rank, "leaf-set rank exceeds the supported lexical universe");
  out = {leaf_tag | rank, 1}; return true;
}

bool leaf_set_store::find_existing_root(const leaf_set_store& query,uint64_t root,
    uint64_t* memo,unsigned depth,uint64_t& out,bool& found,
    leaf_set_lookup_metrics& metrics,error& err) const noexcept {
  if(!root||leaf(root)){out=root;found=true;return true;}
  if(depth>=64||root>query.nodes_.size())
    return fail(err,errc::invalid_graph,root,"invalid query leaf-set branch");
  auto& cached=memo[size_t(root-1)];
  if(cached){
    ++metrics.memo_hits;
    if(cached==__UINT64_MAX__){found=false;return true;}
    if(leaf(cached)||cached>nodes_.size()||nodes_[cached-1].count!=query.nodes_[root-1].count)
      return fail(err,errc::invalid_graph,root,"invalid leaf-set lookup memo binding");
    out=cached;found=true;return true;
  }
  ++metrics.branches;
  const auto node=query.nodes_[root-1];uint64_t left{},right{};bool present{};
  if(!find_existing_root(query,node.left,memo,depth+1,left,present,metrics,err))return false;
  if(present){
    if(!find_existing_root(query,node.right,memo,depth+1,right,present,metrics,err))return false;
  }
  if(present&&!index_.empty()){
    struct lookup_request {
      const leaf_set_store& owner;uint64_t left,right,count;leaf_set_lookup_metrics& metrics;error& err;
    } current{*this,left,right,node.count,metrics,err};
    const auto position=ogi::probe_external_ids({index_.data(),index_.size()},key_hash(left,right),
      {&current,[](void* context,uint64_t id) noexcept {
        using action=ogi::external_id_index_action;
        auto& value=*static_cast<lookup_request*>(context);++value.metrics.index_probes;
        if(!id)return action::next;
        if(id>value.owner.nodes_.size()) {
          fail(value.err,errc::invalid_graph,id,"invalid leaf-set lookup index");return action::reject;
        }
        const auto& candidate=value.owner.nodes_[id-1];
        if(candidate.left!=value.left||candidate.right!=value.right)return action::next;
        if(candidate.count!=value.count) {
          fail(value.err,errc::invalid_graph,id,"inconsistent leaf-set lookup count");return action::reject;
        }
        return action::match;
      }});
    if(!position) {
      if(position.error()!=ogi::external_id_index_errc::exhausted)return index_failure(position.error(),err);
    } else if(position->id) {
      cached=position->id;out=position->id;found=true;return true;
    }
  }
  cached=__UINT64_MAX__;++metrics.missing_branches;found=false;return true;
}
bool leaf_set_store::find_existing(const leaf_set_store& query,leaf_set_handle input,
    uint64_t* memo,size_t memo_count,leaf_set_handle& out,bool& found,
    leaf_set_lookup_metrics& metrics,error& err) const noexcept {
  uint64_t bytes{};
  if(!memory_||!query.memory_||!query.valid(input)||query.nodes_.size()>memo_count||
     !checked_mul(memo_count,sizeof(uint64_t),bytes)||bytes>__SIZE_MAX__||
     (memo_count&&(!memo||reinterpret_cast<uintptr_t>(memo)%alignof(uint64_t)||
       bytes>__UINTPTR_MAX__-reinterpret_cast<uintptr_t>(memo))))
    return fail(err,errc::invalid_graph,0,"invalid leaf-set lookup input or memo span");
  ++metrics.roots;uint64_t root{};bool present{};
  if(!find_existing_root(query,input.id,memo,0,root,present,metrics,err))return false;
  if(present)out={root,input.count};
  found=present;return true;
}

bool merge_detail::leaf_set_transfer::prepare(const leaf_set_store& source,
                                             leaf_set_store& destination,
                                             error& err) noexcept {
  return prepare_impl(source, destination, nullptr, 0, false, false, err);
}
bool merge_detail::leaf_set_transfer::prepare_remapped(const leaf_set_store& source,
    leaf_set_store& destination, const uint64_t* ranks, size_t count, error& err) noexcept {
  return prepare_impl(source, destination, ranks, count, true, false, err);
}
bool merge_detail::leaf_set_transfer::prepare_known_ranks(const leaf_set_store& source,
    leaf_set_store& destination, const uint64_t* ranks, size_t count, error& err) noexcept {
  return prepare_impl(source, destination, ranks, count, true, true, err);
}
bool merge_detail::leaf_set_transfer::prepare_impl(const leaf_set_store& source,
    leaf_set_store& destination, const uint64_t* ranks, size_t count, bool remapped, bool allow_unknown,
    error& err) noexcept {
  if (attempted_) { ready_ = false; return fail(err, errc::invalid_graph, 0, "leaf-set transfer is one-shot"); }
  attempted_ = true;
  if (&source == &destination || !source.memory_ || !destination.memory_ ||
      source.memory_ == destination.memory_)
    return fail(err, errc::invalid_graph, 0, "leaf-set transfer needs independent initialized stores");
  if (remapped) {
    uint64_t bytes{};
    if (!checked_mul(count, sizeof(uint64_t), bytes) || bytes > __SIZE_MAX__ ||
        (count && (!ranks || reinterpret_cast<uintptr_t>(ranks) % alignof(uint64_t) ||
                   bytes > __UINTPTR_MAX__ - reinterpret_cast<uintptr_t>(ranks))))
      return fail(err, errc::invalid_graph, 0, "invalid leaf-set lexical rank map span");
    if (allow_unknown) {
      uint64_t previous{}; bool known{};
      for (size_t i = 0; i < count; ++i) {
        if (ranks[i] == __UINT64_MAX__) continue;
        if (ranks[i] > uint64_t(__INT64_MAX__) || (known && previous >= ranks[i]))
          return fail(err,errc::invalid_graph,i,"known leaf-set ranks must be injective and increasing");
        previous = ranks[i]; known = true;
      }
    } else {
      for (size_t i = 0; i < count; ++i)
        if (ranks[i] > uint64_t(__INT64_MAX__) || (i && ranks[i - 1] >= ranks[i]))
          return fail(err, errc::invalid_graph, i, "leaf-set lexical rank map must be injective and increasing");
    }
    ranks_ = ranks; rank_count_ = count; remapped_ = true;
  }
  source_ = &source; destination_ = &destination; bound_ = source.nodes_.size();
  uint64_t bytes{};
  if (!checked_mul(bound_, sizeof(uint64_t), bytes) || bytes > __SIZE_MAX__)
    return fail(err, errc::overflow, 0, "leaf-set transfer map overflow");
  map_ = buffer<uint64_t>{*destination.memory_, true};
  if (!map_.resize(size_t(bound_), err)) return false;
  ready_ = true; return true;
}
bool merge_detail::leaf_set_transfer::import_root(uint64_t root, unsigned depth,
                                                uint64_t& out, error& err) noexcept {
  if (!root) { out = root; return true; }
  if (leaf(root)) {
    if (!remapped_) { out = root; return true; }
    const auto rank = rank_of(root);
    if (rank >= rank_count_) return fail(err, errc::invalid_graph, rank, "prepared leaf rank is outside its map");
    if (ranks_[size_t(rank)] == __UINT64_MAX__)
      return fail(err,errc::invalid_graph,rank,"prepared leaf rank is unknown in this transfer");
    out = leaf_tag | ranks_[size_t(rank)]; return true;
  }
  if (depth >= 64 || root > bound_)
    return fail(err, errc::invalid_graph, 0, "invalid prepared leaf-set branch");
  if (map_[size_t(root - 1)]) { ++memo_hits; out = map_[size_t(root - 1)]; return true; }
  ++branches;
  const auto node = source_->nodes_[root - 1];
  uint64_t left{}, right{}, imported{};
  if (!import_root(node.left, depth + 1, left, err) ||
      !import_root(node.right, depth + 1, right, err)) return false;
  if (remapped_) {
    ++union_calls;
    const auto visits = destination_->metrics_.union_node_visits, nodes = destination_->nodes_.size();
    leaf_set_handle result{}; bool overlap{};
    const auto okay = destination_->unite({left, destination_->count(left)},
        {right, destination_->count(right)}, result, overlap, err);
    union_visits += destination_->metrics_.union_node_visits - visits;
    new_branches += destination_->nodes_.size() - nodes;
    if (!okay) return false;
    if (overlap) return fail(err, errc::invalid_graph, 0, "mapped leaf-set branches overlap");
    imported = result.id;
  } else {
    ++intern_attempts;
    if (!destination_->intern(left, right, imported, err)) return false;
  }
  map_[size_t(root - 1)] = imported; out = imported; return true;
}
bool merge_detail::leaf_set_transfer::import(leaf_set_handle input,
                                           leaf_set_handle& out, error& err) noexcept {
  ++roots;
  if (!ready_ || source_ == destination_ || source_->nodes_.size() != bound_ || !source_->valid(input)) {
    ready_ = false;
    return fail(err, errc::invalid_graph, 0, "invalid leaf-set transfer binding or handle");
  }
  uint64_t root{};
  if (!import_root(input.id, 0, root, err)) { ready_ = false; return false; }
  out = {root, input.count}; return true;
}
bool leaf_set_store::unite_roots(uint64_t a, uint64_t b, uint64_t& out,
                                bool& overlap, error& err) noexcept {
  ++metrics_.union_node_visits;
  if (!a || !b) { out = a ? a : b; overlap = false; return true; }
  if (a == b) { ++metrics_.identity_shortcuts; out = a; overlap = true; return true; }
  auto first_a = representative(a), first_b = representative(b);
  const int split_a = leaf(a) ? -1 : nodes_[a - 1].split;
  const int split_b = leaf(b) ? -1 : nodes_[b - 1].split;
  auto differing = first_a ^ first_b;
  const int differing_bit = differing ? highest_bit(differing) : -1;
  if (differing_bit > split_a && differing_bit > split_b) {
    ++metrics_.disjoint_shortcuts;
    overlap = false;
    return first_a < first_b ? intern(a, b, out, err) : intern(b, a, out, err);
  }
  if (split_a == split_b) {
    // Equal singleton ranks were handled by root identity above.
    const auto left_a = nodes_[a - 1].left, right_a = nodes_[a - 1].right;
    const auto left_b = nodes_[b - 1].left, right_b = nodes_[b - 1].right;
    uint64_t left{}, right{}; bool left_overlap{}, right_overlap{};
    if (!unite_roots(left_a, left_b, left, left_overlap, err) ||
        !unite_roots(right_a, right_b, right, right_overlap, err) || !intern(left, right, out, err)) return false;
    overlap = left_overlap || right_overlap; return true;
  }
  if (split_a > split_b) {
    // Copy descriptors before appending, since only their directory can move.
    const auto old_left = nodes_[a - 1].left, old_right = nodes_[a - 1].right;
    bool insert_right = (first_b >> split_a) & 1;
    uint64_t merged{};
    if (!unite_roots(insert_right ? old_right : old_left, b, merged, overlap, err)) return false;
    return insert_right ? intern(old_left, merged, out, err) : intern(merged, old_right, out, err);
  }
  const auto old_left = nodes_[b - 1].left, old_right = nodes_[b - 1].right;
  bool insert_right = (first_a >> split_b) & 1;
  uint64_t merged{};
  if (!unite_roots(a, insert_right ? old_right : old_left, merged, overlap, err)) return false;
  return insert_right ? intern(old_left, merged, out, err) : intern(merged, old_right, out, err);
}
bool leaf_set_store::unite(leaf_set_handle a, leaf_set_handle b, leaf_set_handle& out,
                          bool& overlap, error& err) noexcept {
  if (!valid(a) || !valid(b)) return fail(err, errc::invalid_graph, 0, "invalid leaf-set union handle");
  ++metrics_.union_calls;
  uint64_t root{}; bool intersection{};
  if (!unite_roots(a.id, b.id, root, intersection, err)) return false;
  out = {root, count(root)}; overlap = intersection; return true;
}
bool leaf_set_store::unite_frontier(leaf_set_workspace& workspace, uint64_t* roots,
                                   size_t operands, unsigned depth, uint64_t& out,
                                   bool& overlap, error& err) noexcept {
  metrics_.multiway_node_visits += operands;
  if (!operands) { out = 0; overlap = false; return true; }
  if (operands == 1) { out = roots[0]; overlap = false; return true; }
  const auto first = roots[0];
  auto minimum = representative(first), maximum = minimum;
  int split = -1;
  bool identical = true;
  for (size_t i = 0; i < operands; ++i) {
    auto root = roots[i], prefix = representative(root);
    identical &= root == first;
    if (prefix < minimum) minimum = prefix;
    if (prefix > maximum) maximum = prefix;
    if (!leaf(root) && int(nodes_[root - 1].split) > split) split = nodes_[root - 1].split;
  }
  if (identical) { out = first; overlap = true; return true; }
  if (auto differing = minimum ^ maximum) {
    auto prefix_split = int(highest_bit(differing));
    if (prefix_split > split) split = prefix_split;
  }
  // All ranks have at most 63 bits. Every nontrivial partition consumes one
  // strictly decreasing split, and both resulting frontiers are nonempty.
  if (split < 0 || depth >= 63)
    return fail(err, errc::invalid_graph, 0, "invalid leaf-set multiway radix depth");
  auto* pending = workspace.roots_.data() + (size_t(depth) + 1) * workspace.capacity_;
  size_t left_count{}, right_count{};
  for (size_t i = 0; i < operands; ++i) {
    const auto root = roots[i];
    if (!leaf(root) && int(nodes_[root - 1].split) == split) {
      // Read both descriptors before compacting over the active frontier.
      const auto left = nodes_[root - 1].left, right = nodes_[root - 1].right;
      roots[left_count++] = left; pending[right_count++] = right;
    } else if ((representative(root) >> split) & 1) {
      pending[right_count++] = root;
    } else {
      roots[left_count++] = root;
    }
  }
  if (!left_count || !right_count)
    return fail(err, errc::invalid_graph, 0, "invalid leaf-set multiway radix partition");
  uint64_t left{}, right{}; bool left_overlap{}, right_overlap{};
  // The active slice is at most depth; pending siblings occupy depth+1.
  // Neither child can touch any still-pending ancestor frontier. Consume the
  // right slice directly rather than copying it back to the active slice.
  if (!unite_frontier(workspace, roots, left_count, depth + 1, left, left_overlap, err)) return false;
  if (!unite_frontier(workspace, pending, right_count, depth + 1, right, right_overlap, err) ||
      !intern(left, right, out, err)) return false;
  overlap = left_overlap || right_overlap;
  return true;
}
bool leaf_set_store::unite_many(const leaf_set_handle* operands, size_t operand_count,
                               leaf_set_workspace& workspace, leaf_set_handle& out,
                               bool& overlap, error& err) noexcept {
  if (!memory_ || (operand_count && !operands))
    return fail(err, errc::invalid_graph, 0, "invalid leaf-set multiway operands");
  // Do not modify even scratch before validating the complete input range;
  // publishing only at the end also permits out to alias any input handle.
  for (size_t i = 0; i < operand_count; ++i)
    if (!valid(operands[i])) return fail(err, errc::invalid_graph, i, "invalid leaf-set multiway handle");
  ++metrics_.multiway_calls; metrics_.multiway_operands += operand_count;
  if (operand_count <= 1) {
    out = operand_count ? operands[0] : leaf_set_handle{};
    overlap = false;
    metrics_.multiway_node_visits += operand_count;
    return true;
  }
  if (workspace.capacity_ < operand_count)
    return fail(err, errc::resource_limit, 0, "leaf-set multiway workspace was not reserved");
  if (workspace.workspace_bytes() > metrics_.multiway_workspace_bytes)
    metrics_.multiway_workspace_bytes = workspace.workspace_bytes();
  size_t active{};
  for (size_t i = 0; i < operand_count; ++i)
    if (operands[i].id) workspace.roots_[active++] = operands[i].id;
  const auto before = nodes_.size();
  uint64_t root{}; bool intersection{};
  const auto okay = unite_frontier(workspace, workspace.roots_.data(), active, 0, root, intersection, err);
  // Include unpublished branches from failures: they remain genuinely owned.
  metrics_.multiway_new_branches += nodes_.size() - before;
  if (!okay) return false;
  out = {root, count(root)}; overlap = intersection;
  return true;
}
bool leaf_set_store::exact_equal(leaf_set_handle a, leaf_set_handle b) const noexcept {
  return valid(a) && valid(b) && a.id == b.id && a.count == b.count;
}
leaf_set_cursor leaf_set_store::begin(leaf_set_handle handle) const noexcept {
  leaf_set_cursor cursor{};
  if (valid(handle) && handle.id) cursor.pending[cursor.pending_count++] = handle.id;
  return cursor;
}
bool leaf_set_store::next(leaf_set_cursor& cursor, uint64_t& rank) const noexcept {
  while (cursor.pending_count) {
    auto root = cursor.pending[--cursor.pending_count];
    if (leaf(root)) { rank = rank_of(root); ++metrics_.cursor_members; return true; }
    const auto& node = nodes_[root - 1];
    cursor.pending[cursor.pending_count++] = node.right;
    cursor.pending[cursor.pending_count++] = node.left;
  }
  return false;
}
int leaf_set_store::compare(leaf_set_handle a, leaf_set_handle b) const noexcept {
  // Same-owner valid handles are the public precondition. Keep malformed
  // diagnostic callers bounded as well; equality never accepts invalid IDs.
  if (!valid(a) || !valid(b)) return a.id == b.id ? 0 : a.id < b.id ? -1 : 1;
  auto left = begin(a), right = begin(b);
  auto expand = [&](leaf_set_cursor& cursor) {
    auto id = cursor.pending[--cursor.pending_count];
    const auto& node = nodes_[id - 1];
    cursor.pending[cursor.pending_count++] = node.right;
    cursor.pending[cursor.pending_count++] = node.left;
  };
  while (left.pending_count && right.pending_count) {
    ++metrics_.comparison_node_visits;
    auto x = left.pending[left.pending_count - 1], y = right.pending[right.pending_count - 1];
    if (x == y) {
      --left.pending_count; --right.pending_count; ++metrics_.comparison_shared_skips; continue;
    }
    auto first_x = representative(x), first_y = representative(y);
    if (first_x != first_y) return first_x < first_y ? -1 : 1;
    if (leaf(x)) { expand(right); continue; }
    if (leaf(y)) { expand(left); continue; }
    auto split_x = nodes_[x - 1].split, split_y = nodes_[y - 1].split;
    if (split_x >= split_y) expand(left);
    if (split_y >= split_x) expand(right);
  }
  return left.pending_count == right.pending_count ? 0 : left.pending_count ? 1 : -1;
}

}  // namespace ogi_phylo
