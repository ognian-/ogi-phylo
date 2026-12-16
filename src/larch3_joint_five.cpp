#include "larch3_joint_five.hpp"

namespace matsen::larch3::five {
namespace {
constexpr uint32_t none = UINT32_MAX;

// All rooted binary resolutions of three and four ordered children,
// respectively. A row is a sequence of child pairs in postorder. The
// earliest child of a split stays on the left. The exterior is fixed.
using recipe = uint8_t[6];
constexpr recipe three[]{{1,2,0,3}, {0,1,3,2}, {0,2,3,1}};
constexpr recipe four[]{
  {2,3,1,4,0,5}, {1,2,4,3,0,5}, {1,3,4,2,0,5}, {0,1,2,3,4,5}, {0,2,1,3,4,5},
  {1,2,0,4,5,3}, {0,1,4,2,5,3}, {0,2,4,1,5,3}, {0,3,1,2,4,5}, {1,3,0,4,5,2},
  {0,1,4,3,5,2}, {0,3,4,1,5,2}, {2,3,0,4,5,1}, {0,2,4,3,5,1}, {0,3,4,2,5,1}};

// The outer pairs of a five-arm tree can cross two ways. The
// exterior belongs either to the middle arm ((a,b),(d,e)) or to
// the far pair (((a,b),c),d). Hold the middle arm fixed.
constexpr recipe crossed[]{
  {0,2,1,3,4,5}, {0,3,1,2,4,5},
  {0,3,4,2,5,1}, {1,3,4,2,5,0}};

struct patch {
  uint32_t parent{none}, removed{none}, arms[4]{};
  unsigned degree{}, slot{}, resolution{};
  uint32_t removed2{none};
};

bool retained(const recipe& r, unsigned d, unsigned group) noexcept {
  unsigned covered[7]{1,2,4,8};
  for (unsigned j = 0; j < d-1; ++j) {
    covered[d+j] = covered[r[2*j]] | covered[r[2*j+1]];
    if (covered[d+j] == group) return true;
  }
  return false;
}

uint32_t at(node n, unsigned i) noexcept {
  return i == 0 ? n.left : i == 1 ? n.right : n.third;
}

// A site belongs to each plane for which this side admits that
// state at its minimum. Padding sites are absent from every plane.
struct word { uint64_t bits[4]{}; };

word binary(const word& a, const word& b, uint64_t& cost) noexcept {
  word answer{};
  uint64_t common{}, live{};
  for (unsigned i = 0; i < 4; ++i) {
    common |= answer.bits[i] = a.bits[i] & b.bits[i];
    live |= a.bits[i];
  }
  cost += __builtin_popcountll(live & ~common);
  for (unsigned i = 0; i < 4; ++i) answer.bits[i] |= (a.bits[i] | b.bits[i]) & ~common;
  return answer;
}

// A vertex with k incident messages pays k minus the greatest count
// of arms supporting one state, per site. Keep all states tied for
// greatest count. This also handles a true ternary without arbitrarily
// introducing an extra edge when computing the initial price.
word star(const word* arms, unsigned count, uint64_t& cost) noexcept {
  word levels[5]{};
  for (unsigned i = 0; i < count; ++i)
    for (unsigned k = 0; k < 4; ++k) {
      auto carry = arms[i].bits[k];
      for (unsigned j = 0; j <= i; ++j) {
        const auto old = levels[j].bits[k];
        levels[j].bits[k] |= carry;
        carry &= old;
      }
    }
  word best{};
  uint64_t seen{};
  for (unsigned j = count; j; --j) {
    auto before = seen;
    for (unsigned k = 0; k < 4; ++k) {
      best.bits[k] |= levels[j-1].bits[k] & ~before;
      seen |= levels[j-1].bits[k];
    }
    cost += (count-j) * __builtin_popcountll(seen & ~before);
  }
  return best;
}

struct search {
  uint32_t tips;
  size_t sites;
  const node* nodes;
  temporal::node* dest;
  memory_budget& memory;
  topology_bound_meter& work;
  error& err;
  const bool unresolved{true};
  const uint32_t n{2*tips-1-unresolved};
  const size_t words{(sites+63)/64};
  uint32_t ternary{none};
  buffer<uint32_t> ids{memory,true};
  buffer<word> messages{memory,true};
  buffer<uint64_t> cost{memory,true};
  report result{};
  patch best{};

  bool prepare(const uint8_t* masks, bool direct) noexcept {
    const size_t rows = direct ? 2*n : n+1;
    if (rows > SIZE_MAX / words) return fail(err, errc::overflow, rows, "five-arm storage overflow");
    if (!work.take(n*2 + rows*(words+1)) || !ids.resize(n, err)) return false;
    for (uint32_t i = tips; i < n; ++i) {
      const auto v = nodes[i-tips];
      if (v.third != none) {
        if (ternary != none)
          return fail(err, errc::malformed, i, "expected exactly one ternary");
        ternary = i;
      }
      for (unsigned j = 0; j < (v.third == none ? 2u : 3u); ++j) {
        const auto c = at(v,j);
        if (c >= i || ids[c]) return fail(err, errc::malformed, i, "invalid five-arm input tree");
        ids[c] = 1;
      }
    }
    if (unresolved && ternary == none) return fail(err, errc::malformed, n, "missing ternary");
    if (!cost.resize(rows, err) || !messages.resize(rows*words, err)) return false;
    for (uint32_t i = 0; i <= tips; ++i) {
      // The reference is the exterior of the top vertex.
      auto* out = ptr(i ? i-1 : n);
      for (size_t j = 0; j < sites; ++j) {
        if (!(j%1024) && !work.take(sites-j < 1024 ? sites-j : 1024)) return false;
        const auto mask = masks[static_cast<size_t>(i)*sites+j];
        if (!mask || mask > 15) return fail(err, errc::malformed, i, "invalid five-arm DNA mask");
        for (unsigned k = 0; k < 4; ++k)
          if (mask & (1u << k)) out[j/64].bits[k] |= uint64_t{1} << (j%64);
      }
    }
    return upward(none, result.start);
  }

  word* ptr(uint32_t id) noexcept { return messages.data() + static_cast<size_t>(id)*words; }
  uint32_t outside(uint32_t id) const noexcept { return n + (n-1-id); }

  bool join(uint32_t out, uint32_t a, uint32_t b, uint32_t c = none) noexcept {
    if (!work.take(words * (c == none ? 1 : 6))) return false;
    auto total = cost[a] + cost[b] + (c == none ? 0 : cost[c]);
    for (size_t w = 0; w < words; ++w) {
      if (!(w%1024) && !work.take(0)) return false;
      if (c == none) ptr(out)[w] = binary(ptr(a)[w], ptr(b)[w], total);
      else {
        const word arms[]{ptr(a)[w], ptr(b)[w], ptr(c)[w]};
        ptr(out)[w] = star(arms,3,total);
      }
    }
    cost[out] = total;
    return true;
  }

  bool upward(unsigned resolution, uint64_t& price) noexcept {
    for (uint32_t i = tips; i < n; ++i) {
      const auto v = nodes[i-tips];
      if (i != ternary || resolution == none) {
        if (!join(i,v.left,v.right,v.third)) return false;
      } else {
        const auto& r = three[resolution];
        if (!join(i,at(v,r[0]),at(v,r[1])) || !join(i,i,at(v,r[2] == 3 ? r[3] : r[2]))) return false;
      }
    }
    if (!work.take(words)) return false;
    price = cost[n-1];
    for (size_t w = 0; w < words; ++w)
      (void)binary(ptr(n-1)[w], ptr(n)[w], price);
    return true;
  }

  bool downward(unsigned resolution) noexcept {
    for (uint32_t i = n; i-- > tips;) {
      const auto v = nodes[i-tips];
      const auto z = outside(i);
      if (i == ternary) {
        const auto& r = three[resolution];
        const auto a = at(v,r[0]), b = at(v,r[1]), c = at(v,r[2] == 3 ? r[3] : r[2]);
        // Use the child's exterior slot as local scratch before its final join.
        if (!join(outside(c),a,b) || !join(outside(c),outside(c),z) ||
            !join(outside(a),c,z) || !join(outside(b),outside(a),a) ||
            !join(outside(a),outside(a),b)) return false;
      } else if (!join(outside(v.left),z,v.right) || !join(outside(v.right),z,v.left)) return false;
    }
    return true;
  }

  bool consider(uint64_t value, uint64_t intermediate, uint64_t debit,
                uint64_t multiplicity = 1) noexcept {
    if (result.ties && value > result.total) return false;
    if (result.ties && value == result.total) {
      result.ties += multiplicity;
      return false;
    }
    result.total = value;
    result.ties = multiplicity;
    result.intermediate = intermediate;
    result.debit = debit;
    return true;
  }

  bool edge(uint32_t parent, unsigned ordinal, unsigned resolution, uint64_t resolved) noexcept {
    const auto v = nodes[parent-tips];
    const auto c = at(v,ordinal);
    if (c < tips) return true;
    const auto child = nodes[c-tips];
    const bool five = parent == ternary || c == ternary;
    // At an incident edge, releasing it subsumes the entire ternary.
    // None of the four child arms or the exterior depends on the
    // resolution in this case, so enumerate its 15 options only once.
    if (five && resolution) return true;
    patch offer{parent,c};
    offer.resolution = resolution;
    unsigned group{};
    for (unsigned j = 0; j < (parent == ternary ? 3u : 2u); ++j) {
      if (j != ordinal) offer.arms[offer.degree++] = at(v,j);
      else {
        for (unsigned k = 0; k < (c == ternary ? 3u : 2u); ++k) {
          group |= 1u << offer.degree;
          offer.arms[offer.degree++] = at(child,k);
        }
      }
    }

    return price(offer, five ? result.start : resolved, group);
  }

  bool price(patch offer, uint64_t previous, unsigned group) noexcept {
    const auto d = offer.degree;
    const bool crossing = offer.removed2 != none;
    const auto* options = crossing ? crossed + offer.resolution : d == 4 ? four : three;
    const unsigned count = crossing ? 2 : d == 4 ? 15 : 3;
    const auto ext = outside(offer.parent);
    uint64_t base = cost[ext];
    for (unsigned j = 0; j < d; ++j) base += cost[offer.arms[j]];
    uint64_t flat = base;
    uint64_t values[15]{};
    unsigned active[15]{}, selected{};
    if (!work.take(count*d)) return false;
    for (unsigned i = 0; i < count; ++i) {
      if (group && retained(options[i],d,group)) continue; // already a pure resolution
      values[i] = base;
      active[selected++] = i;
    }
    for (size_t w = 0; w < words; ++w) {
      if (!work.take(16 + selected*d)) return false;
      word arms[7]{};
      for (unsigned j = 0; j < d; ++j) arms[j] = ptr(offer.arms[j])[w];
      arms[d] = ptr(ext)[w];
      (void)star(arms,d+1,flat);
      for (unsigned k = 0; k < selected; ++k) {
        const auto i = active[k];
        const auto& r = options[i];
        for (unsigned j = 0; j < d-1; ++j)
          arms[d+j] = binary(arms[r[j*2]], arms[r[j*2+1]], values[i]);
        (void)binary(arms[2*d-2], ptr(ext)[w], values[i]);
      }
    }
    if (flat < previous) return fail(err, errc::invalid_graph, offer.parent, "negative contraction debit");
    result.candidates += selected;
    for (unsigned k = 0; k < selected; ++k) {
      offer.slot = active[k];
      if (consider(values[offer.slot], previous, flat-previous)) best = offer;
    }
    return true;
  }

  bool crossings() noexcept {
    if (!downward(none) || !work.take(8*n)) return false;
    // Preorder fixes tie order independently of postorder row numbering.
    // Reuse the validation array as a stack, then for traceback.
    unsigned depth{};
    ids[depth++] = n-1;
    while (depth) {
      auto parent = ids[--depth];
      auto top = nodes[parent-tips];
      if (top.left >= tips && top.right >= tips) {
        const auto a = nodes[top.left-tips], d = nodes[top.right-tips];
        patch offer{parent,top.left,{a.left,a.right,d.left,d.right},4,0,0,top.right};
        if (!price(offer,result.start,0)) return false;
      }
      for (unsigned j = 0; j < 2; ++j) {
        const auto center = at(top,j);
        if (center < tips) continue;
        auto mid = nodes[center-tips];
        for (unsigned k = 0; k < 2; ++k) {
          const auto end = at(mid,k);
          if (end < tips) continue;
          auto a = nodes[end-tips];
          patch offer{parent,center,{a.left,a.right,at(mid,1-k),at(top,1-j)},4,0,2,end};
          if (!price(offer,result.start,0)) return false;
        }
      }
      if (top.right >= tips) ids[depth++] = top.right;
      if (top.left >= tips) ids[depth++] = top.left;
    }
    if (!result.ties) result.intermediate = result.total = result.start;
    return emit(best,dest);
  }

  bool direct() noexcept {
    for (unsigned r = 0; r < 3; ++r) {
      uint64_t price{};
      if (!upward(r,price) || !downward(r)) return false;
      ++result.candidates;
      if (consider(price,price,0)) {
        best = {};
        best.resolution = r;
      }
      for (uint32_t i = tips; i < n; ++i)
        for (unsigned j = 0; j < (i == ternary ? 3u : 2u); ++j)
          if (!edge(i,j,r,price)) return false;
    }
    return emit(best,dest);
  }

  bool emit(const patch& chosen, temporal::node* target) noexcept {
    if (!work.take(2*n)) return false;
    for (uint32_t i = 0; i < tips; ++i) ids[i] = i;
    uint32_t cursor = tips;
    for (uint32_t i = tips; i < n; ++i) {
      if (i == chosen.removed || i == chosen.removed2) continue;
      const auto v = nodes[i-tips];
      const auto add = [&](uint32_t left, uint32_t right) {
        target[cursor-tips] = {left,right};
        return cursor++;
      };
      if (i != chosen.parent && i != ternary) {
        ids[i] = add(ids[v.left],ids[v.right]);
        continue;
      }
      const bool replacement = i == chosen.parent;
      const auto d = replacement ? chosen.degree : 3u;
      const auto& r = !replacement ? three[chosen.resolution] :
                      chosen.removed2 != none ? crossed[chosen.resolution+chosen.slot] :
                      (d == 4 ? four : three)[chosen.slot];
      uint32_t use[7]{};
      for (unsigned j = 0; j < d; ++j)
        use[j] = ids[replacement ? chosen.arms[j] : at(v,j)];
      for (unsigned j = 0; j < d-1; ++j)
        use[d+j] = add(use[r[j*2]],use[r[j*2+1]]);
      ids[i] = use[2*d-2];
    }
    return cursor == n+unresolved || fail(err, errc::invalid_graph, cursor, "incomplete five-arm construction");
  }

  bool controls(const uint8_t* masks, bool resolve) noexcept {
    // All controls share the native ordinary nomination policy and one
    // physical alignment cache. They return only the first paid step.
    messages = buffer<word>{memory,true};
    cost = buffer<uint64_t>{memory,true};
    temporal::bank bank{memory};
    temporal::construction move{memory};
    buffer<temporal::node> initial{memory,true};
    if (!work.take(tips-1) || !initial.resize(tips-1,err) ||
        !bank.prepare(tips,sites,masks,work,err)) return false;
    for (unsigned r = 0; r < (resolve ? 3u : 1u); ++r) {
      patch task{};
      task.resolution = r;
      if (!emit(task,initial.data()) ||
          !bank.construct(initial.data(),temporal::mode::ordered,false,move,work,err)) return false;
      result.candidates += 1 + move.offers;
      if (consider(move.sixth, move.start, move.count ? move.moves[0].debit : 0,
                   move.ties ? move.ties : 1)) {
        if (!work.take(tips-1)) return false;
        for (size_t j = 0; j < tips-1; ++j) dest[j] = move.first[j];
      }
    }
    return true;
  }
};
bool stopped(topology_bound_meter& work, error& err) noexcept {
  if (err.code == errc::resource_limit && work.stop == topology_bound_stop::none)
    work.stop = topology_bound_stop::memory_limit;
  if (err.code == errc::none)
    return fail(err, errc::resource_limit,work.used,"five-arm search meter stopped");
  return false;
}
} // namespace

bool cross(size_t tips, size_t sites, const uint8_t* masks, const temporal::node* nodes,
           temporal::node* dest, report& out, memory_budget& memory,
           topology_bound_meter& work, error& err) noexcept {
  out = {};
  err = {};
  if (!masks || !nodes || !dest || tips < 2 || tips > 1'000'000 || !sites || sites > 100'000'000)
    return fail(err, errc::malformed, 0, "invalid crossing input");
  buffer<node> binary{memory,true};
  if (!work.take(tips-1) || !binary.resize(tips-1,err)) return stopped(work,err);
  for (size_t i = 0; i < tips-1; ++i) binary[i] = {nodes[i].left,nodes[i].right};
  search job{static_cast<uint32_t>(tips),sites,binary.data(),dest,memory,work,err,false};
  if (!job.prepare(masks,true) || !job.crossings() || !work.take(0)) return stopped(work,err);
  out = job.result;
  out.available = out.total < out.start;
  return true;
}

bool construct(size_t tips, size_t sites, const uint8_t* masks, const node* nodes, mode choice,
               temporal::node* dest, report& out, memory_budget& memory,
               topology_bound_meter& work, error& err) noexcept {
  out = {};
  err = {};
  if (!masks || !nodes || !dest || tips < 3 || tips > 1'000'000 || !sites || sites > 100'000'000 ||
      (choice != mode::direct && choice != mode::ordinary && choice != mode::resolve))
    return fail(err, errc::malformed, 0, "invalid five-arm input");
  search job{static_cast<uint32_t>(tips),sites,nodes,dest,memory,work,err};
  if (!job.prepare(masks, choice == mode::direct) ||
      !(choice == mode::direct ? job.direct() : job.controls(masks,choice == mode::resolve)) ||
      !work.take(0)) return stopped(work,err);
  out = job.result;
  out.available = out.total < out.start;
  return true;
}
} // namespace matsen::larch3::five
