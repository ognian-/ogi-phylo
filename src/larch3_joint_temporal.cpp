#include "larch3_joint_temporal.hpp"

namespace matsen::larch3::temporal {
namespace {

bool stopped(topology_bound_meter& work, error& err) noexcept {
  if (err.code == errc::resource_limit && work.stop == topology_bound_stop::none)
    work.stop = topology_bound_stop::memory_limit;
  if (err.code == errc::none)
    return fail(err, errc::resource_limit, work.used, "temporal forecast meter stopped");
  return false;
}

template<class T>
bool grow(buffer<T>& data, size_t count, topology_bound_meter& work, error& err) noexcept {
  if (count <= data.capacity()) return true;
  if (!work.take(data.size())) return false;
  const auto next = data.capacity() + data.capacity() / 2;
  return data.reserve(next > count ? next : count, err);
}

uint64_t hash(node key) noexcept {
  uint64_t x = (uint64_t{key.left} << 32) | key.right;
  x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
  x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
  return x ^ (x >> 31);
}

// At most 25 active sites can be nominated. The ordinary pass needs
// only nine. Crosses with the current edge are considered only for
// debit <=3 and fewer than eight active-active pairs.
struct vote {
  uint32_t site{};
  unsigned supports{}; // bit 0 for AC, bit 1 for BC, 0 for AB
  bool higher{};
};

struct quartet {
  uint64_t debit{}, support[2]{};
  vote active[25]{}, old[3]{};
  size_t count{}, taken{};

  unsigned shallow() const noexcept {
    unsigned used{};
    size_t pairs{};
    const auto nominate = [&](vote a, vote b) {
      const unsigned selected = a.higher ? a.supports : b.supports;
      if (!used && selected == 2) used = 4; // BC was nominated first
      used |= selected;
      ++pairs;
    };
    for (size_t i = 0; i < count && pairs < 8; ++i)
      for (size_t j = i + 1; j < count && pairs < 8; ++j) nominate(active[i], active[j]);
    // The remaining mixed pairs are ordered by (min site, max site).
    size_t a{}, b{};
    while (pairs < 8 && a < count && b < taken) {
      if (active[a].site < old[b].site) {
        for (size_t j = b; j < taken && pairs < 8; ++j) nominate(active[a], old[j]);
        ++a;
      } else {
        for (size_t j = a; j < count && pairs < 8; ++j) nominate(old[b], active[j]);
        ++b;
      }
    }
    return used;
  }

  unsigned deep() const noexcept {
    unsigned used{};
    for (size_t j = 0; j < count; ++j) used |= active[j].supports;
    return used;
  }
};

} // namespace

bool bank::initialize(size_t tips, size_t sites, const uint8_t* masks, topology_bound_meter& work,
                      error& err) noexcept {
  if (!masks || tips < 2 || tips > 1'000'000 || !sites || sites > 100'000'000)
    return fail(err, errc::malformed, 0, "invalid temporal basis dimensions");
  tips_ = static_cast<uint32_t>(tips);
  words = (sites + 63) / 64;
  last = UINT64_MAX >> ((64 - sites % 64) % 64);
  if (!work.take((tips+1) * (words+1)) || !entries.resize(tips+1, err) ||
      !bits.resize((tips+1) * words, err)) return false;
  for (size_t i = 0; i <= tips; ++i) {
    auto* dest = bits.data() + (i ? i-1 : tips) * words;
    for (size_t j = 0; j < sites; ++j) {
      if (!(j % 1024) && !work.take(sites-j < 1024 ? sites-j : 1024)) return false;
      const auto mask = masks[i*sites+j];
      if (!mask || mask > 15)
        return fail(err, errc::malformed, i*sites+j, "invalid temporal DNA mask");
      for (unsigned k = 0; k < 4; ++k)
        if ((mask >> k) & 1) dest[j/64].plane[k] |= uint64_t{1} << (j % 64);
    }
  }
  return work.take(0);
}

bool bank::prepare(size_t tips, size_t sites, const uint8_t* masks, topology_bound_meter& work,
                   error& err) noexcept {
  err = {};
  entries = buffer<row>{memory};
  bits = buffer<message>{memory};
  index = buffer<uint32_t>{memory};
  answers = buffer<quote>{memory};
  ready = initialize(tips, sites, masks, work, err);
  return ready || stopped(work, err);
}

struct bank::search {
  bank& b;
  topology_bound_meter& work;
  error& err;
  quote result{};

  struct visit { uint32_t inside{}, outside{}, parent{}; };
  struct move { uint32_t parent{}, stay{}, swap{}, sibling{}; };
  struct choice {
    move change{};
    uint64_t debit{}, gain{};
  };
  // Construction can retain either all first moves or just the best
  // immediate ties. For the second move only one witness is needed.
  struct capture {
    buffer<choice> candidates;
    choice best{}, fallback{};
    uint64_t ties{}, deep_offers{};
    bool wide{}, first{};
    explicit capture(memory_budget& m, bool all, bool collect) noexcept
        : candidates{m,true}, wide{all}, first{collect} {}
  };
  struct plan {
    uint64_t gain{}, offers{}, fallback{};
    buffer<move> best;
    explicit plan(memory_budget& m) noexcept : best{m,true} {}
  };
  buffer<visit> path{b.memory,true}, trial{b.memory,true};
  buffer<uint32_t> todo{b.memory,true};

  bool expand() noexcept {
    buffer<uint32_t> map{b.memory,true};
    const auto size = b.index.empty() ? 16 : b.index.size()*2;
    if (!work.take(size) || !map.resize(size, err)) return false;
    for (size_t i = b.tips_+1; i < b.entries.size(); ++i) {
      if (!work.take()) return false;
      auto pos = hash(b.entries[i].children) & (size-1);
      while (map[pos]) {
        if (!work.take()) return false;
        pos = (pos+1) & (size-1);
      }
      map[pos] = static_cast<uint32_t>(i);
    }
    b.index = static_cast<buffer<uint32_t>&&>(map);
    return true;
  }

  // A directed Fitch message is shared by its ordered child IDs. Outside
  // messages use the very same cache, with the extra reference leaf.
  bool join(uint32_t left, uint32_t right, uint32_t& id) noexcept {
    if (!work.take()) return false;
    const node key{left, right};
    const auto h = hash(key);
    size_t pos{};
    for (;;) {
      if (!b.index.empty()) {
        pos = h & (b.index.size()-1);
        while (const auto slot = b.index[pos]) {
          if (!work.take()) return false;
          const auto pair = b.entries[slot].children;
          if (pair.left == left && pair.right == right) {
            ++result.hits;
            id = slot;
            return true;
          }
          pos = (pos+1) & (b.index.size()-1);
        }
        if (b.entries.size()-b.tips_ <= b.index.size()/2) break;
      }
      if (!expand()) return false;
    }
    const size_t n = b.entries.size();
    if (n >= UINT32_MAX || (n+1) > SIZE_MAX / b.words)
      return fail(err, errc::overflow, n, "temporal cache capacity exceeded");
    const auto size = (n+1)*b.words;
    if (!work.take(b.words + 1) || !grow(b.entries, n+1, work, err) ||
        !grow(b.bits, size, work, err) || !b.bits.resize(size, err)) return false;
    auto cost = b.entries[left].cost + b.entries[right].cost;
    for (size_t w = 0; w < b.words; ++w) {
      if (!(w % 1024) && !work.take(0)) return false;
      const auto& a = b.bits[left*b.words+w];
      const auto& c = b.bits[right*b.words+w];
      auto& dest = b.bits[n*b.words+w];
      uint64_t overlap{};
      for (unsigned k = 0; k < 4; ++k) overlap |= a.plane[k] & c.plane[k];
      const auto clash = ~overlap & (w+1 == b.words ? b.last : UINT64_MAX);
      cost += __builtin_popcountll(clash);
      for (unsigned k = 0; k < 4; ++k)
        dest.plane[k] = (a.plane[k] & c.plane[k]) | ((a.plane[k] | c.plane[k]) & clash);
    }
    if (!b.entries.push({cost, key}, err)) return false;
    ++result.misses;
    id = b.index[pos] = static_cast<uint32_t>(n);
    return true;
  }

  // Relative to an unresolved star, a resolution saves one iff both
  // pairs admit a common state and no state belongs to three arms.
  // This includes multistate and ambiguous arms. Two resolutions can
  // share a vote. Debit and both gains are exact. Nomination is heuristic.
  bool price(node group, uint32_t sibling, uint32_t exterior, quartet& q, bool wide) noexcept {
    const auto* a = b.bits.data() + group.left*b.words;
    const auto* c = b.bits.data() + sibling*b.words;
    const auto* d = b.bits.data() + exterior*b.words;
    const auto* z = b.bits.data() + group.right*b.words;
    for (size_t w = 0; w < b.words; ++w) {
      if (!work.take()) return false;
      uint64_t ab{}, ac{}, bc{}, ad{}, bd{}, cd{}, triple{};
      for (unsigned k = 0; k < 4; ++k) {
        const auto x = a[w].plane[k], y = z[w].plane[k], v = c[w].plane[k], u = d[w].plane[k];
        ab |= x & y;
        ac |= x & v;
        bc |= y & v;
        ad |= x & u;
        bd |= y & u;
        cd |= v & u;
        triple |= (x & y & (v | u)) | (v & u & (x | y));
      }
      const auto old = ab & cd & ~triple;
      q.debit += __builtin_popcountll(old);
      if (!wide && q.debit > 5) break;
      const auto first = ac & bd & ~triple, second = bc & ad & ~triple;
      q.support[0] += __builtin_popcountll(first);
      q.support[1] += __builtin_popcountll(second);
      if (wide) continue;
      auto votes = old | (q.count < 25 ? first | second : 0);
      while (votes) {
        if (!work.take()) return false;
        const auto bit = votes & (0-votes);
        votes ^= bit;
        const auto site = static_cast<uint32_t>(64*w + __builtin_ctzll(bit));
        const auto flags = bit & old ? 0u : (first & bit ? 1u : 0u) | (second & bit ? 2u : 0u);
        if ((flags && q.count == 25) || (!flags && q.taken == 3)) continue;
        // The biallelic pair-product traversal promotes the earlier
        // vote if its exterior base has the higher nucleotide rank.
        // On ambiguous data use the lowest shared base on each side.
        const auto& with_d = !flags ? c[w] : flags & 1 ? z[w] : a[w];
        const auto& left   = flags == 2 ? z[w] : a[w];
        const auto& right  = !flags ? z[w] : c[w];
        bool higher{};
        for (unsigned k = 0; k < 4; ++k) {
          if (bit & d[w].plane[k] & with_d.plane[k]) break;
          if (bit & left.plane[k] & right.plane[k]) { higher = true; break; }
        }
        auto& dst = flags ? q.active[q.count++] : q.old[q.taken++];
        dst = {site, flags, higher};
        if (q.count == 25) votes &= old;
      }
    }
    return true;
  }

  bool propose(uint32_t pos, uint32_t group, uint32_t sibling, uint32_t outside,
               plan& p, bool keep, capture* record) noexcept {
    const auto children = b.entries[group].children;
    quartet q{};
    const bool wide = record && record->wide;
    if (!price(children, sibling, outside, q, wide)) return false;
    if ((!wide && (!q.debit || q.debit > 5)) ||
        (q.support[0] <= q.debit && q.support[1] <= q.debit)) return true;
    if (!work.take(8 + q.count)) return false;
    const auto shallow = wide ? 3u : q.debit <= 3 ? q.shallow() : 0u;
    const auto deep = q.deep();
    for (unsigned i = 0; i < 2; ++i) {
      const auto which = i ^ (shallow >> 2);
      if (q.support[which] <= q.debit) continue;
      const auto gain = q.support[which] - q.debit;
      const auto stay = which ? children.left : children.right;
      const auto swap = which ? children.right : children.left;
      const choice offer{{pos, stay, swap, sibling}, q.debit, gain};
      if ((deep >> which) & 1) {
        if (record) ++record->deep_offers;
        if (gain > p.fallback) {
          p.fallback = gain;
          if (record) record->fallback = offer;
        }
      }
      if (!((shallow >> which) & 1)) continue;
      ++p.offers;
      if (record) {
        if (!work.take()) return false;
        if (gain > p.gain) {
          record->best = offer;
          record->ties = 0;
          if (!wide) record->candidates.clear();
        }
        if (gain >= p.gain) ++record->ties;
        if (record->first && (wide || gain >= p.gain)) {
          auto& v = record->candidates;
          if (!grow(v,v.size()+1,work,err) || !v.push(offer,err)) return false;
        }
      }
      if (gain < p.gain) continue;
      if (gain > p.gain) {
        p.gain = gain;
        p.best.clear();
      }
      if (!keep) continue;
      if (!grow(p.best, p.best.size()+1, work, err) ||
          !p.best.push(offer.change, err)) return false;
    }
    return true;
  }

  // Preorder. Price both adjacent internal edges before descending left.
  bool scan(uint32_t root, buffer<visit>& tree, plan& p, bool keep,
            capture* record = nullptr) noexcept {
    tree.clear();
    todo.clear();
    if (!work.take(1) || !tree.reserve(b.tips_-1, err) || !todo.reserve(b.tips_-1, err) ||
        !tree.push({root, b.tips_, UINT32_MAX}, err) || !todo.push(0, err)) return false;
    while (!todo.empty()) {
      if (!work.take(1)) return false;
      const auto pos = todo[todo.size()-1];
      todo.pop();
      const auto v = tree[pos];
      const auto [l,r] = b.entries[v.inside].children;
      if (l > b.tips_ && !propose(pos,l,r,v.outside,p,keep,record)) return false;
      if (r > b.tips_ && !propose(pos,r,l,v.outside,p,keep,record)) return false;
      const auto next = [&](uint32_t group, uint32_t sibling) noexcept {
        if (group <= b.tips_) return true;
        uint32_t outside{};
        return join(v.outside, sibling, outside) &&
               todo.push(static_cast<uint32_t>(tree.size()), err) &&
               tree.push({group, outside, pos}, err);
      };
      if (!next(r, l) || !next(l, r)) return false;
    }
    return true;
  }

  // Preserve the history-dependent producer order. Only intern changed
  // nodes on the path back to the root. The other children keep their IDs.
  bool rotate(const buffer<visit>& tree, move m, uint32_t& root) noexcept {
    uint32_t fresh{};
    if (!join(m.swap, m.sibling, fresh) || !join(m.stay, fresh, root)) return false;
    auto child = tree[m.parent];
    while (child.parent != UINT32_MAX) {
      const auto v = tree[child.parent];
      const auto [l,r] = b.entries[v.inside].children;
      if (!(l == child.inside ? join(root,r,root) : join(l,root,root))) return false;
      child = v;
    }
    return true;
  }

  bool score(uint32_t root, uint64_t& total) noexcept {
    uint32_t with_ref{};
    if (!join(root, b.tips_, with_ref)) return false;
    total = b.entries[with_ref].cost;
    return true;
  }

  bool compute(uint32_t root) noexcept {
    if (const auto cached = b.entries[root].answer) {
      const auto hits = result.hits, misses = result.misses;
      result = b.answers[cached-1];
      result.reused = true;
      result.hits = hits;
      result.misses = misses;
      return true;
    }
    plan first{b.memory};
    if (!score(root, result.start) || !scan(root, path, first, true)) return false;
    result.edges = b.tips_-2;
    result.offers = first.offers;
    result.ties = first.best.size();
    result.sixth = result.start-first.gain;
    if (!result.ties) {
      result.deep_gain = first.fallback;
      result.low = result.high = result.sum = result.terminal = result.sixth;
    }
    for (size_t i = 0; i < first.best.size(); ++i) {
      uint32_t alt{};
      uint64_t total{};
      plan second{b.memory};
      if (!rotate(path, first.best[i], alt) || !score(alt, total)) return false;
      if (total != result.sixth)
        return fail(err, errc::invalid_graph, i, "temporal price disagrees with rerooted Fitch");
      if (!scan(alt, trial, second, false)) return false;
      const auto end = total - second.gain;
      if (!i) {
        result.terminal = result.low = result.high = end;
        result.second_offers = second.offers;
      }
      if (!checked_add(result.sum, end, result.sum))
        return fail(err, errc::overflow, i, "temporal tie sum overflow");
      if (end < result.low) result.low = end;
      if (end > result.high) result.high = end;
    }
    if (!grow(b.answers, b.answers.size()+1, work, err) || !work.take(1) ||
        !b.answers.push(result, err)) return false;
    b.entries[root].answer = static_cast<uint32_t>(b.answers.size());
    return true;
  }

  bool load(const node* nodes, buffer<uint32_t>& ids, buffer<uint8_t>& seen) noexcept {
    if (!nodes || !b.ready)
      return fail(err, errc::malformed, 0, "temporal forecast needs prepared basis and tree");
    const auto n = b.tips_;
    if (!work.take(4*n) || !ids.resize(2*n-1, err) || !seen.resize(2*n-1, err)) return false;
    for (uint32_t i = 0; i < n; ++i) ids[i] = i;
    for (uint32_t i = n; i < 2*n-1; ++i) {
      const auto [a,c] = nodes[i-n];
      if (!work.take()) return false;
      if (a >= i || c >= i || a == c || seen[a] || seen[c])
        return fail(err, errc::malformed, i-n, "temporal input is not a rooted binary tree");
      seen[a] = seen[c] = 1;
    }
    for (uint32_t i = n; i < 2*n-1; ++i) {
      const auto [a,c] = nodes[i-n];
      if (!join(ids[a], ids[c], ids[i])) return false;
    }
    return true;
  }

  bool forecast(const node* nodes) noexcept {
    buffer<uint32_t> ids{b.memory,true};
    buffer<uint8_t> seen{b.memory,true};
    return load(nodes,ids,seen) && compute(ids[2*b.tips_-2]);
  }

  // Recover the caller's node numbers from the interned subtree IDs.
  // Sibling sets are disjoint, hence all of these IDs occur exactly once.
  bool describe(choice c, const buffer<uint32_t>& ids, step& s) noexcept {
    if (!work.take(ids.size())) return false;
    s = {UINT32_MAX,UINT32_MAX,UINT32_MAX,UINT32_MAX,c.debit,c.gain};
    for (uint32_t i = 0; i < ids.size(); ++i) {
      if (ids[i] == c.change.parent) s.parent = i;
      if (ids[i] == c.change.stay) s.stay = i;
      if (ids[i] == c.change.swap) s.swap = i;
      if (ids[i] == c.change.sibling) s.sibling = i;
    }
    return (s.parent != UINT32_MAX && s.stay != UINT32_MAX && s.swap != UINT32_MAX &&
            s.sibling != UINT32_MAX) ||
           fail(err, errc::invalid_graph, 0, "temporal move has a missing subtree");
  }

  // Iterative left-first postorder. On return ids names this tree, so the
  // second move remains replayable even for a differently numbered input.
  bool emit(uint32_t root, buffer<node>& dest, buffer<uint32_t>& ids) noexcept {
    const auto n = b.tips_;
    buffer<node> stack{b.memory,true};
    if (!work.take(n) || !dest.resize(n-1,err) || !stack.reserve(n-1,err)) return false;
    auto active = root;
    uint32_t used{};
    for (;;) {
      while (active > n) {
        if (!work.take() || !stack.push({active,UINT32_MAX},err)) return false;
        active = b.entries[active].children.left;
      }
      auto child = active;
      while (true) {
        if (!work.take()) return false;
        if (stack.empty())
          return used == n-1 || fail(err, errc::invalid_graph, used, "incomplete temporal tree");
        auto& current = stack[stack.size()-1];
        if (current.right == UINT32_MAX) {
          current.right = child;
          active = b.entries[current.left].children.right;
          break;
        }
        dest[used] = {current.right,child};
        child = n+used++;
        ids[child] = current.left;
        stack.pop();
      }
    }
  }

  bool copy(const node* nodes, buffer<node>& dest) noexcept {
    const auto size = b.tips_-1;
    if (!work.take(size) || !dest.resize(size,err)) return false;
    for (size_t j = 0; j < size; ++j) dest[j] = nodes[j];
    return true;
  }

  // After ((a,b),c) -> (a,(b,c)), only incident edges have immediate
  // access to the newly formed group. Price these replies from directed
  // messages. The central edge itself could only undo the move or reach
  // the third resolution, which was already available at the start.
  bool adjacent(move m, uint64_t& best, construction& out, bool propagate) noexcept {
    const auto v = path[m.parent];
    const auto a = m.stay, x = m.swap, y = m.sibling;
    const auto test = [&](node pair, uint32_t sibling, uint32_t outside, bool far=false) noexcept {
      quartet q{};
      if (!price(pair,sibling,outside,q,true)) return false;
      ++out.local_checks;
      if (far) ++out.far_checks;
      for (auto support : q.support)
        if (support > q.debit && support-q.debit > best) best = support-q.debit;
      return true;
    };
    uint32_t d{}, group{};
    if (x > b.tips_ || y > b.tips_) {
      if (!join(a,v.outside,d) ||
          (x > b.tips_ && !test(b.entries[x].children,y,d)) ||
          (y > b.tips_ && !test(b.entries[y].children,x,d))) return false;
    }
    if (a > b.tips_ || v.parent != UINT32_MAX) {
      if (!join(x,y,group) ||
          (a > b.tips_ && !test(b.entries[a].children,group,v.outside))) return false;
      if (v.parent != UINT32_MAX) {
        const auto parent = path[v.parent];
        const auto [l,r] = b.entries[parent.inside].children;
        if (!test({a,group},l == v.inside ? r : l,parent.outside)) return false;
      }
    }
    if (!propagate) return true;

    // At distance two, all four arm partitions at a candidate edge are
    // unchanged. Only the message pointing away from the first edit may
    // differ. A constant change in its offset cancels in an NNI gain.
    const auto compare = [&](uint32_t before, uint32_t after, bool& changed) noexcept {
      for (size_t w=0; w<b.words; ++w) {
        if (!work.take()) return false;
        const auto& left=b.bits[before*b.words+w];
        const auto& right=b.bits[after*b.words+w];
        for (size_t k=0; k<4; ++k)
          if (left.plane[k]!=right.plane[k]) { changed=true; return true; }
      }
      ++out.stable;
      return true;
    };
    const auto descend = [&](uint32_t arm, uint32_t old_inside, uint32_t old_outside,
                             uint32_t new_inside, uint32_t new_outside) noexcept {
      if (arm <= b.tips_) return true;
      const auto [l,r]=b.entries[arm].children;
      if (l <= b.tips_ && r <= b.tips_) return true;
      uint32_t before{}, after{};
      bool changed{};
      if (!join(old_outside,old_inside,before) || !join(new_outside,new_inside,after) ||
          !compare(before,after,changed)) return false;
      return !changed ||
             ((l<=b.tips_ || test(b.entries[l].children,r,after,true)) &&
              (r<=b.tips_ || test(b.entries[r].children,l,after,true)));
    };
    const auto original=b.entries[v.inside].children;
    const auto old_group=original.left==y ? original.right : original.left;
    uint32_t previous{};
    if (((a>b.tips_ || x>b.tips_) && !join(v.outside,y,previous)) ||
        !descend(a,x,previous,group,v.outside) ||
        !descend(x,a,previous,y,d) ||
        !descend(y,old_group,v.outside,x,d)) return false;
    if (v.parent==UINT32_MAX) return true;
    const auto parent=path[v.parent];
    const auto [l,r]=b.entries[parent.inside].children;
    const auto sibling=l==v.inside ? r : l;
    if (sibling<=b.tips_ && parent.parent==UINT32_MAX) return true;
    uint32_t updated{};
    bool changed{};
    if (!join(a,group,updated) || !compare(v.inside,updated,changed)) return false;
    if (!changed) return true;
    if (sibling>b.tips_ && !test(b.entries[sibling].children,updated,parent.outside,true))
      return false;
    if (parent.parent!=UINT32_MAX) {
      const auto next=path[parent.parent];
      const auto pair=b.entries[next.inside].children;
      return test({updated,sibling},pair.left==parent.inside ? pair.right : pair.left,
                  next.outside,true);
    }
    return true;
  }

  bool reserve(const buffer<choice>& options, uint64_t top, mode policy,
               construction& out) noexcept {
    if (policy == mode::band_only || top <= 4) return true;
    size_t excluded{};
    for (const auto& c : options) {
      if (!work.take()) return false;
      if (top-c.gain > 3 && ++excluded > 2) break;
    }
    if (!excluded) return true;
    // No dependence on join IDs, cache state or the order of previous
    // queries. Keep the first two priorities on ties. The random control
    // uses reservoir sampling without replacement with unbiased draws.
    uint64_t state = 0x7142f5e126a93b81ULL ^ (out.start << 32) ^ options.size();
    uint64_t rank[2]{}, seen{};
    auto* slots = out.reserve_indices;
    for (size_t i = 0; i < options.size(); ++i) {
      if (!work.take()) return false;
      const auto c = options[i];
      if (top-c.gain <= 3) continue;
      if (excluded <= 2) {
        slots[out.reserved++] = i;
        continue;
      }
      if (policy == mode::band_uniform) {
        if (++seen <= 2) {
          slots[out.reserved++] = i;
          continue;
        }
        uint64_t draw{};
        do {
          if (!work.take()) return false;
          auto u = (state += 0x9e3779b97f4a7c15ULL);
          u = (u ^ (u >> 30)) * 0xbf58476d1ce4e5b9ULL;
          u = (u ^ (u >> 27)) * 0x94d049bb133111ebULL;
          draw = u ^ (u >> 31);
        } while (draw < (0-seen)%seen);
        if (draw%seen < 2) slots[draw%seen] = i;
        continue;
      }
      uint64_t gain{};
      if ((policy == mode::band || policy == mode::propagate) &&
          !adjacent(c.change,gain,out,policy == mode::propagate)) return false;
      gain += c.gain;
      if (gain > rank[0]) {
        rank[1] = rank[0]; slots[1] = slots[0];
        rank[0] = gain; slots[0] = i;
      } else if (gain > rank[1]) {
        rank[1] = gain; slots[1] = i;
      }
      if (out.reserved < 2) ++out.reserved;
    }
    return true;
  }

  bool construct(const node* nodes, mode policy, bool deeper, construction& out) noexcept {
    const bool band = policy == mode::band || policy == mode::propagate || policy == mode::band_direct ||
                      policy == mode::band_uniform || policy == mode::band_only;
    const bool wide = band || policy == mode::wide;
    if (!wide && policy != mode::ordered && policy != mode::lookahead)
      return fail(err, errc::malformed, 0, "unknown temporal construction policy");
    buffer<uint32_t> ids{b.memory,true};
    buffer<uint8_t> seen{b.memory,true};
    if (!load(nodes,ids,seen)) return false;
    const auto root = ids[2*b.tips_-2];
    plan first{b.memory};
    capture starts{b.memory,wide,true};
    if (!score(root,out.start) || !scan(root,path,first,false,&starts)) return false;
    out.ties = starts.ties;
    out.offers = first.offers;
    if (starts.candidates.empty()) {
      if (!copy(nodes,out.first)) return false;
      out.sixth = out.terminal = out.start;
      if (deeper && starts.fallback.gain) {
        auto chosen = starts.fallback;
        uint32_t alt{};
        if (!rotate(path,chosen.change,alt) || !score(alt,out.terminal)) return false;
        if (out.terminal + chosen.gain != out.start)
          return fail(err, errc::invalid_graph, 0, "incorrect temporal fallback gain");
        chosen.change.parent = path[chosen.change.parent].inside;
        if (!describe(chosen,ids,out.moves[0]) || !emit(alt,out.final,ids)) return false;
        out.escalated = true;
        out.count = 1;
        out.second_offers = starts.deep_offers;
      } else if (!copy(nodes,out.final)) return false;
      out.low = out.high = out.sum = out.terminal;
      return true;
    }
    // Keep only the best two roots. A strictly better terminal can
    // override traversal order in lookahead and wide modes.
    uint32_t first_root{}, last_root{};
    choice chosen{}, following{};
    if (band && !reserve(starts.candidates,first.gain,policy,out)) return false;
    for (size_t i = 0; i < starts.candidates.size(); ++i) {
      const auto candidate = starts.candidates[i];
      if (band) {
        if (!work.take()) return false;
        if (first.gain-candidate.gain > 3 &&
            !(out.reserved && i == out.reserve_indices[0]) &&
            !(out.reserved > 1 && i == out.reserve_indices[1])) continue;
      }
      uint32_t alt{};
      uint64_t total{};
      plan second{b.memory};
      capture replies{b.memory,wide,false};
      if (!rotate(path,candidate.change,alt) || !score(alt,total)) return false;
      if (total + candidate.gain != out.start)
        return fail(err, errc::invalid_graph, i, "incorrect temporal first gain");
      if (!scan(alt,trial,second,false,&replies)) return false;
      const auto end = total - second.gain;
      if (!checked_add(out.sum,end,out.sum))
        return fail(err, errc::overflow, i, "temporal continuation sum overflow");
      if (!out.scans || end < out.low) out.low = end;
      if (!out.scans || end > out.high) out.high = end;
      ++out.scans;
      if (out.scans > 1 && (policy == mode::ordered || end >= out.terminal)) continue;
      out.selected = i;
      out.sixth = total;
      out.terminal = end;
      out.second_offers = second.offers;
      out.count = second.gain ? 2 : 1;
      chosen = candidate;
      chosen.change.parent = path[chosen.change.parent].inside;
      first_root = alt;
      if (second.gain) {
        following = replies.best;
        if (!rotate(trial,following.change,last_root)) return false;
        following.change.parent = trial[following.change.parent].inside;
      }
    }
    if (!describe(chosen,ids,out.moves[0]) || !emit(first_root,out.first,ids)) return false;
    if (out.count == 1) return copy(out.first.data(),out.final);
    uint64_t total{};
    if (!score(last_root,total)) return false;
    if (total != out.terminal)
      return fail(err, errc::invalid_graph, 0, "incorrect temporal second gain");
    return describe(following,ids,out.moves[1]) && emit(last_root,out.final,ids);
  }
};

bool bank::forecast(const node* nodes, bool deeper, quote& out, topology_bound_meter& work,
                    error& err) noexcept {
  out = {};
  err = {};
  search run{*this, work, err};
  if (!run.forecast(nodes) || !work.take(0)) return stopped(work, err);
  out = run.result;
  if (deeper && !out.ties)
    out.low = out.high = out.sum = out.terminal = out.sixth - out.deep_gain;
  return true;
}

bool bank::construct(const node* nodes, mode policy, bool deeper, construction& out,
                     topology_bound_meter& work, error& err) noexcept {
  err = {};
  search run{*this,work,err};
  construction next{*out.storage};
  if (!run.construct(nodes,policy,deeper,next) || !work.take(0)) {
    out = construction{*out.storage};
    return stopped(work,err);
  }
  next.hits = run.result.hits;
  next.misses = run.result.misses;
  out = static_cast<construction&&>(next);
  return true;
}

} // namespace matsen::larch3::temporal
