#include "larch3_joint_pair.hpp"
#include "larch3_joint_profile.hpp"
#include "topology_certify_intake.hpp"

#include <larch3/save_native.hpp>

namespace matsen::larch3 {
namespace {
using namespace topology_intake;

// The parent pays w on a mismatch. Preserve its base in a tie.
struct costs {
  uint64_t value[4]{};
  unsigned best{};

  void finish() noexcept {
    best = 0;
    for (unsigned i = 1; i < 4; ++i) if (value[i] < value[best]) best = i;
  }
  unsigned pick(unsigned state, unsigned w) const noexcept {
    return value[state] <= value[best]+w ? state : best;
  }
  uint64_t message(unsigned state, unsigned w) const noexcept {
    const auto s = pick(state, w);
    return value[s] + (s == state ? 0 : w);
  }
  void fixed(unsigned state) noexcept {
    best = state;
    for (unsigned i = 0; i < 4; ++i) value[i] = i == state ? 0 : UINT64_MAX / 4;
  }
  void uniform_children(unsigned ref, uint64_t count) noexcept {
    for (unsigned i = 0; i < 4; ++i) value[i] = i == ref ? 0 : count;
  }
  void add(const costs& child, unsigned w) noexcept {
    for (unsigned i = 0; i < 4; ++i) {
      const auto s = child.pick(i,w);
      value[i] += child.value[s] + (s == i ? 0 : w);
    }
  }
};

struct vertex {
  costs free{}, paired{};
  size_t start{}, last{}, width{}, peer{SIZE_MAX}, rank{SIZE_MAX};
  // The paths to deviations form a rooted subtree at each site.
  uint64_t stamp{}, mutations{};
  size_t first{}, next{}, inactive{};
  unsigned state{};
};

struct price {
  int64_t gain{};
  uint64_t opportunity{};
};

struct alternatives {
  price exchange[2]{};
};

struct donor {
  graph input{}, output{};
  buffer<uint64_t> names;
  buffer<vertex> data;
  buffer<size_t> by_rank, order;
  uint64_t epoch{};

  explicit donor(memory_budget& m) noexcept : names{m,true}, data{m,true}, by_rank{m,true}, order{m,true} {}

  size_t child(size_t id, size_t i) const noexcept {
    return input.edges[input.outgoing[input.nodes[id].outgoing_begin + i]].child;
  }

  bool load(const char* path, memory_budget& mem, topology_bound_meter& work, error& err) noexcept {
    if (!load_joint_graph(path,input,mem,work,err) || !collect_leaves(input,true,names,work,err) ||
        !check_routes(input,mem,work,nullptr,nullptr,err)) return false;
    // With at most 2^31-1 sites the two literal totals and all four-state
    // recurrences fit in uint64_t under this node limit.
    if (input.nodes.size() > UINT32_MAX)
      return fail(err,errc::resource_limit,0,"paired tree is too large");
    if (!work.take(input.nodes.size()) || !work.take(names.size()) ||
        !data.resize(input.nodes.size(),err) || !by_rank.resize(names.size(),err)) return false;
    for (auto& v : data) v = {};
    for (size_t i = 0; i < names.size(); ++i) {
      by_rank[i] = names[i];
      data[names[i]].rank = i;
    }
    return true;
  }

  bool triplet(size_t id, size_t& single, size_t& pair) const noexcept {
    if (input.nodes[id].outgoing_count != 2) return false;
    const auto a = child(id,0), b = child(id,1);
    single = data[a].rank != SIZE_MAX ? a : b;
    pair = single == a ? b : a;
    return data[single].rank != SIZE_MAX && input.nodes[pair].outgoing_count == 2 &&
           data[child(pair,0)].rank != SIZE_MAX && data[child(pair,1)].rank != SIZE_MAX;
  }

  // Switch one leaf of each disjoint rooted triplet with the outer leaf.
  // Permute the rank-to-node map so adjacency and traversal remain valid.
  bool complement(const buffer<alternatives>& prices, joint_pair_report& r,
                  topology_bound_meter& work) noexcept {
    for (auto id : input.topological) {
      if (!work.take()) return false;
      size_t single{}, pair{};
      if (!triplet(id,single,pair)) continue;
      unsigned which = 1;
      if (!prices.empty()) {
        const auto* p = prices[id].exchange;
        if (p[0].gain > p[1].gain ||
            (p[0].gain == p[1].gain && p[0].opportunity > p[1].opportunity)) {
          which = 0;
          ++r.reversed;
        }
        if (p[which].gain > 0) {
          ++r.improving;
          r.singleton_gain += uint64_t(p[which].gain);
        }
      }
      const auto inner = child(pair,which);
      const auto x = data[single].rank, y = data[inner].rank;
      by_rank[x] = inner;
      by_rank[y] = single;
      data[single].rank = y;
      data[inner].rank = x;
      ++r.changes;
    }
    return true;
  }

  size_t incoming(size_t i) const noexcept {
    return input.incoming[input.nodes[i].incoming_begin];
  }

  // Append each new path parent-first. A subtree without deviations
  // contributes exactly one mismatch per incident edge if its parent
  // is off-reference. This also handles high-degree constant stars.
  bool inside(const topology_bound_column& column, unsigned ref,
              topology_bound_meter& work, error& err) noexcept {
    ++epoch;
    order.clear();
    for (size_t j=0; j<column.size; ++j) {
      if (!work.take()) return false;
      const auto& d = column.deviations[j];
      size_t v = by_rank[d.leaf];
      data[v].free.fixed(unsigned(__builtin_ctz(d.mask)));
      const auto first = order.size();
      while (data[v].stamp != epoch) {
        if (!work.take() || !order.push(v,err)) return false;
        auto& x = data[v];
        x.stamp = epoch;
        x.inactive = input.nodes[v].outgoing_count;
        x.first = SIZE_MAX;
        if (v == input.root) break;
        v = input.edges[incoming(v)].parent;
      }
      const auto length = order.size()-first;
      if (!work.take(length)) return false;
      for (size_t k=0; k<length/2; ++k) {
        const auto t = order[first+k];
        order[first+k] = order[order.size()-1-k];
        order[order.size()-1-k] = t;
      }
    }
    for (size_t n=order.size(); n; --n) {
      if (!work.take()) return false;
      const auto i = order[n-1];
      auto& x = data[i];
      if (x.rank == SIZE_MAX) {
        x.free.uniform_children(ref,x.inactive);
        for (auto c=x.first; c!=SIZE_MAX; c=data[c].next) {
          if (!work.take(4)) return false;
          x.free.add(data[c].free,1);
        }
        x.free.finish();
      }
      if (i != input.root) {
        auto& parent = data[input.edges[incoming(i)].parent];
        x.next = parent.first;
        parent.first = i;
        --parent.inactive;
      }
    }
    return true;
  }

  // Reuse the paired scratch as an outside message before donor matching.
  // Every gain is for one switch on the original donor with all ancestors
  // reoptimized. Gains from different switches cannot in general be added.
  bool price_triplets(const buffer<topology_bound_column>& columns, buffer<alternatives>& prices,
                      topology_bound_meter& work, error& err) noexcept {
    if (!work.take(data.size()) || !prices.resize(data.size(),err)) return false;
    for (auto& p : prices) p = {};
    for (const auto& column : columns) {
      if (!work.take()) return false;
      if (!column.size) continue;
      const auto ref = unsigned(__builtin_ctz(column.reference_mask));
      if (!inside(column,ref,work,err)) return false;
      costs constant{};
      constant.fixed(ref);
      auto tip = [&](size_t i) -> const costs& {
        return data[i].stamp == epoch ? data[i].free : constant;
      };
      data[input.root].paired.fixed(ref);
      const auto score = data[input.root].free.value[ref];
      for (auto i : order) {
        if (!work.take()) return false;
        auto& x = data[i];
        if (x.rank != SIZE_MAX) continue;
        if (i != input.root) {
          if (!work.take(8)) return false;
          const auto& parent = data[input.edges[incoming(i)].parent];
          costs rest{};
          for (unsigned k=0; k<4; ++k)
            rest.value[k] = parent.paired.value[k]+parent.free.value[k]-x.free.message(k,1);
          rest.finish();
          for (unsigned k=0; k<4; ++k) x.paired.value[k] = rest.message(k,1);
        }
        size_t single{}, pair{};
        if (!triplet(i,single,pair)) continue;
        if (!work.take(48)) return false;
        for (unsigned j=0; j<2; ++j) {
          costs cherry{}, root{};
          cherry.add(tip(single),1);
          cherry.add(tip(child(pair,1-j)),1);
          cherry.finish();
          root.add(cherry,1);
          root.add(tip(child(pair,j)),1);
          root.finish();
          auto& candidate = prices[i].exchange[j];
          uint64_t best = UINT64_MAX;
          for (unsigned k=0; k<4; ++k) {
            const auto v = root.value[k]+x.paired.value[k];
            if (v < best) best = v;
            const auto before = x.free.message(k,1), after = root.message(k,1);
            if (after < before) candidate.opportunity += before-after;
          }
          candidate.gain += int64_t(score)-int64_t(best);
        }
      }
    }
    return true;
  }

  bool record(size_t id, size_t site, unsigned parent, unsigned state, unsigned ref,
              bool emit, uint64_t& literal, error& err) noexcept {
    auto& x = data[id];
    if (!emit) {
      ++literal;
      ++x.mutations;
      return true;
    }
    const auto edge = incoming(id);
    auto& e = output.edges[edge];
    if (e.mutation_count >= x.mutations)
      return fail(err,errc::invalid_graph,edge,"paired mutation extent changed");
    const auto at = e.mutation_begin+e.mutation_count++;
    output.mutations[at] = {.position=int32_t(site+1),.parent=int32_t(parent),
                            .reference=int32_t(ref),.has_reference=true,
                            .alleles_begin=at,.allele_count=1};
    output.alleles[at] = int32_t(state);
    return true;
  }

  // Count mutations first, then allocate exactly and repeat the traceback.
  bool prepare(uint64_t total, memory_budget& mem, topology_bound_meter& work, error& err) noexcept {
    const auto n = input.nodes.size();
    if (!work.take(n) || !work.take(total) || !work.take(input.strings.size()) ||
        !output.initialize({n,n-1,total,total,input.strings.size(),names.size()}, {.memory=&mem},err))
      return false;
    output.reference_id = input.reference_id;
    output.reference_sequence = input.reference_sequence;
    for (size_t i=0; i<input.strings.size(); ++i) output.strings[i] = input.strings[i];
    uint64_t cursor{};
    for (size_t i=0; i<n; ++i) {
      if (!work.take()) return false;
      auto& node = output.nodes[i];
      node.source_id = int64_t(i);
      if (data[i].rank != SIZE_MAX) {
        const auto rank = data[i].rank;
        const auto& original = input.nodes[names[rank]];
        output.samples[rank] = original.sample_count ? input.samples[original.samples_begin] : original.compat_sample;
        node.samples_begin = rank;
        node.sample_count = 1;
      }
    }
    for (size_t i=0; i<n-1; ++i) {
      if (!work.take()) return false;
      const auto& e = input.edges[i];
      output.edges[i] = {.source_id=int64_t(i),.parent=e.parent,.child=e.child,
                         .clade=e.clade,.mutation_begin=cursor};
      cursor += data[e.child].mutations;
    }
    return cursor == total || fail(err,errc::invalid_graph,0,"paired assignment cost mismatch");
  }

  bool save(const char* path, uint64_t literal, memory_budget& mem,
            topology_bound_meter& work, error& err) noexcept {
    const load_options opts{.memory=&mem};
    for (const auto& e : output.edges) {
      if (!work.take()) return false;
      if (e.mutation_count != data[e.child].mutations)
        return fail(err,errc::invalid_graph,e.child,"paired traceback extent changed");
    }
    if (!work.take(output.nodes.size()) || !work.take(literal) || !finalize_graph(output,opts,err)) return false;
    validation_metrics stats{};
    const auto valid = validate_semantics(output,opts,err,&stats);
    if (!work.take(stats.nodes_checked) || !work.take(stats.edges_checked) ||
        !work.take(stats.genome_branch_visits) || !work.take(stats.genome_leaf_visits) ||
        !work.take(stats.genome_shared_subtrees_skipped) || !valid) return false;
    buffer<uint64_t> ordered{mem,true};
    uint64_t total{}, ua{}, bytes{};
    if (!collect_leaves(output,true,ordered,work,err) ||
        !same_observations(input,names,output,ordered,work,err) ||
        !check_routes(output,mem,work,&total,&ua,err)) return false;
    if (total != literal) return fail(err,errc::invalid_graph,total,"paired donor price mismatch");
    native_save_metrics metrics{};
    return work.take(output.nodes.size()) && work.take(total) &&
           measure_native(output,UINT64_MAX,bytes,err) && work.take(bytes) &&
           save_native_bounded_atomic(output,path,bytes,mem,err,metrics);
  }
};

// Number leaves in a depth-first order of A. Every clade of A is an
// interval. The leaf count and extrema certify exact interval equality
// for B because the sample ranks are a permutation, with no repeats.
bool match(donor& a, donor& b, joint_pair_report& r, memory_budget& mem,
           topology_bound_meter& work, error& err) noexcept {
  buffer<size_t> first{mem,true};
  if (!work.take(a.names.size()) || !first.resize(a.names.size(),err)) return false;
  for (auto& index : first) index = SIZE_MAX;
  for (size_t n=a.data.size(); n; --n) {
    const auto id = a.input.topological[n-1];
    if (!work.take(1+a.input.nodes[id].outgoing_count)) return false;
    auto& x = a.data[id];
    x.width = x.rank != SIZE_MAX;
    for (size_t j=0; j<a.input.nodes[id].outgoing_count; ++j)
      x.width += a.data[a.child(id,j)].width;
  }
  for (const auto id : a.input.topological) {
    if (!work.take(1+a.input.nodes[id].outgoing_count)) return false;
    auto next = a.data[id].start;
    for (size_t j=0; j<a.input.nodes[id].outgoing_count; ++j) {
      auto& c = a.data[a.child(id,j)];
      c.start = next;
      next += c.width;
    }
  }
  for (size_t n=b.data.size(); n; --n) {
    const auto id = b.input.topological[n-1];
    if (!work.take(1+b.input.nodes[id].outgoing_count)) return false;
    auto& x = b.data[id];
    if (x.rank != SIZE_MAX) {
      x.start = x.last = a.data[a.by_rank[x.rank]].start;
      x.width = 1;
    } else {
      x.start = SIZE_MAX;
      for (size_t j=0; j<b.input.nodes[id].outgoing_count; ++j) {
        const auto& c = b.data[b.child(id,j)];
        if (c.start < x.start) x.start = c.start;
        if (c.last > x.last) x.last = c.last;
        x.width += c.width;
      }
    }
  }
  a.data[a.input.root].peer = b.input.root;
  for (auto i : a.input.topological) {
    const auto k = a.data[i].peer;
    const auto degree = a.input.nodes[i].outgoing_count;
    if (!work.take(1+degree)) return false;
    if (k == SIZE_MAX || !degree) continue;
    auto& peer = a.data[i].peer;
    peer = SIZE_MAX;
    if (degree != b.input.nodes[k].outgoing_count) continue;
    if (!work.take(3*degree)) return false;
    for (size_t j=0; j<degree; ++j) {
      const auto y = b.child(k,j);
      first[b.data[y].start] = y;
    }
    bool equal = true;
    for (size_t j=0; j<degree; ++j) {
      const auto& x = a.data[a.child(i,j)];
      const auto y = first[x.start];
      if (y == SIZE_MAX || b.data[y].width != x.width || b.data[y].last+1 != x.start+x.width)
        equal = false;
    }
    for (size_t j=0; j<degree; ++j) {
      auto& x = a.data[a.child(i,j)];
      if (equal) x.peer = first[x.start];
    }
    for (size_t j=0; j<degree; ++j) first[b.data[b.child(k,j)].start] = SIZE_MAX;
    if (!equal) continue;
    peer = k;
    b.data[k].peer = i;
    if (i != a.input.root) ++r.shared;
  }
  return true;
}

// The common UA and every matched internal vertex have a single
// assigned state. A matched child pays two equal edge costs. Below
// the first unequal partition, both subtrees respond independently.
bool assign(donor& a, donor& b, const buffer<topology_bound_column>& columns,
            bool emit, joint_pair_report& r, topology_bound_meter& work, error& err) noexcept {
  donor* trees[]{&a,&b};
  uint64_t paired{};
  for (size_t s=0; s<columns.size(); ++s) {
    if (!work.take()) return false;
    const auto& column = columns[s];
    if (!column.size) continue;
    const auto ref = unsigned(__builtin_ctz(column.reference_mask));
    for (size_t t=0; t<2; ++t) {
      auto& u = *trees[t];
      if (!u.inside(column,ref,work,err)) return false;
      if (!emit) r.free[t] += u.data[u.input.root].free.value[ref];
    }
    for (size_t n=a.order.size(); n; --n) {
      const auto i = a.order[n-1];
      auto& x = a.data[i];
      if (!work.take()) return false;
      if (x.peer == SIZE_MAX || x.rank != SIZE_MAX) continue;
      const auto& other = b.data[x.peer];
      if (other.stamp != b.epoch || x.inactive != other.inactive)
        return fail(err,errc::invalid_graph,i,"inconsistent paired site support");
      x.paired.uniform_children(ref,2*x.inactive);
      for (auto j=x.first; j!=SIZE_MAX; j=a.data[j].next) {
        if (!work.take(8)) return false;
        const auto& y = a.data[j];
        if (y.peer != SIZE_MAX && y.rank == SIZE_MAX) x.paired.add(y.paired,2);
        else x.paired.add(y.free,1);
      }
      for (auto j=other.first; j!=SIZE_MAX; j=b.data[j].next) {
        const auto& y = b.data[j];
        if (y.peer == SIZE_MAX || y.rank != SIZE_MAX) x.paired.add(y.free,1);
      }
      x.paired.finish();
    }
    paired += a.data[a.input.root].paired.value[ref];
    for (size_t t=0; t<2; ++t) {
      auto& u = *trees[t];
      u.data[u.input.root].state = ref;
      for (auto i : u.order) {
        if (!work.take()) return false;
        const auto& v = u.data[i];
        const auto parent = v.state;
        for (auto j=v.first; j!=SIZE_MAX; j=u.data[j].next) {
          if (!work.take()) return false;
          auto& x = u.data[j];
          if (x.peer == SIZE_MAX || x.rank != SIZE_MAX) x.state = x.free.pick(parent,1);
          else x.state = t ? a.data[x.peer].state : x.paired.pick(parent,2);
          if (x.state != parent && !u.record(j,s,parent,x.state,ref,emit,r.literal[t],err)) return false;
        }
        if (parent == ref || !v.inactive) continue;
        // A uniform child switches back to the reference at its first
        // non-unary vertex. On unary chains the original tie keeps parent.
        if (!work.take(u.input.nodes[i].outgoing_count)) return false;
        for (size_t j=0; j<u.input.nodes[i].outgoing_count; ++j) {
          auto c = u.child(i,j);
          if (u.data[c].stamp == u.epoch) continue;
          while (u.input.nodes[c].outgoing_count == 1) {
            if (!work.take()) return false;
            c = u.child(c,0);
          }
          if (!u.record(c,s,parent,ref,ref,emit,r.literal[t],err)) return false;
        }
      }
    }
  }
  return (paired == r.literal[0]+r.literal[1] && r.free[0] <= r.literal[0] && r.free[1] <= r.literal[1]) ||
         fail(err,errc::invalid_graph,0,"paired label objective mismatch");
}
} // namespace

bool coordinate_joint_donors(const char* first, const char* second, const char* out0, const char* out1,
                             bool priced, joint_pair_report& r, memory_budget& mem, topology_bound_meter& work,
                             error& err) noexcept {
  r = {};
  donor a{mem}, b{mem};
  buffer<topology_bound_column> columns{mem,true};
  buffer<topology_bound_deviation> entries{mem,true};
  buffer<alternatives> prices{mem,true};
  topology_bound_report basis{};
  uint64_t count{};
  return a.load(first,mem,work,err) && b.load(second ? second : first,mem,work,err) &&
         topology_intake::same_observations(a.input,a.names,b.input,b.names,work,err) &&
         topology_intake::census(a.input,a.names,columns,count,mem,work,basis,err) &&
         topology_intake::gather_columns(a.input,a.names,columns,count,mem,entries,work,err) &&
         (!priced || a.price_triplets(columns,prices,work,err)) &&
         (second || b.complement(prices,r,work)) && match(a,b,r,mem,work,err) &&
         assign(a,b,columns,false,r,work,err) &&
         a.prepare(r.literal[0],mem,work,err) && b.prepare(r.literal[1],mem,work,err) &&
         assign(a,b,columns,true,r,work,err) &&
         a.save(out0,r.literal[0],mem,work,err) && b.save(out1,r.literal[1],mem,work,err);
}
} // namespace matsen::larch3
