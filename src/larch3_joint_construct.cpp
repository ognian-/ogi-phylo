#include "larch3_joint_construct.hpp"
#include "larch3_joint_five.hpp"
#include "larch3_joint_profile.hpp"
#include "larch3_joint_recover.hpp"
#include "topology_certify_intake.hpp"

#include <ogi/io/text_output.hpp>
#include <ogi/parse_decimal_u64.hpp>

namespace matsen::larch3::constructive {
const char* continuation(const char* policy) noexcept {
  if (!policy) return nullptr;
  const ogi::string_view name{policy};
  if (name == "active") return "propagate";
  if (name == "active-band") return "band";
  if (name == "active-wide") return "wide";
  return nullptr;
}

namespace {
using ogi::string_view;
namespace io = ogi::io;

bool window_policy(string_view name) noexcept {
  return name == "window" || name == "larger" || name == "shift" || name == "neutral";
}

bool binary(string_view name) noexcept {
  return window_policy(name) || name == "ordered" || name == "lookahead" || name == "wide" || name == "cross" ||
         name == "band" || name == "propagate" || name == "band-only" ||
         name == "band-direct" || name == "band-uniform";
}

temporal::mode binary_mode(string_view name) noexcept {
  if (name == "ordered") return temporal::mode::ordered;
  if (name == "lookahead") return temporal::mode::lookahead;
  if (name == "band") return temporal::mode::band;
  if (name == "propagate") return temporal::mode::propagate;
  if (name == "band-only") return temporal::mode::band_only;
  if (name == "band-direct") return temporal::mode::band_direct;
  if (name == "band-uniform") return temporal::mode::band_uniform;
  return temporal::mode::wide;
}

void record(const temporal::construction& p, report& r) noexcept {
  r.sixth = p.sixth; r.terminal = p.terminal; r.debit = 0;
  r.offers = p.offers; r.second_offers = p.second_offers;
  r.ties = p.ties; r.selected = p.selected; r.count = p.count;
  r.low = p.low; r.high = p.high;
  for (size_t j = 0; j < 2; ++j) r.moves[j] = p.moves[j];
}

void charge(const temporal::construction& p, report& r) noexcept {
  r.scans += p.scans; r.reserved += p.reserved; r.local_checks += p.local_checks;
  r.far_checks += p.far_checks; r.stable += p.stable;
  r.hits += p.hits; r.misses += p.misses;
}

// Use the saved child order, never a set of leaf names as an ordering key.
// Names give the same rank for observation intake and final traceback.
bool build(const char* witness, const char* policy, const char* output, report& r,
           memory_budget& memory, topology_bound_meter& work, error& err) noexcept {
  graph g;
  buffer<uint64_t> names{memory, true};
  uint64_t ua{};
  using namespace topology_intake;
  if (!load_joint_graph(witness, g, memory, work, err) ||
      !collect_leaves(g, true, names, work, err) ||
      !check_routes(g, memory, work, &r.literal, &ua, err)) return false;
  r.start = r.sixth = r.terminal = r.literal;
  const auto tips = names.size();
  if (tips < 2) return true;
  if (tips > 1'000'000)
    return fail(err, errc::resource_limit, tips, "too many leaves for constructive exchange");
  if (!work.take(g.nodes.size())) return false;
  size_t missing{};
  for (auto id : g.topological) {
    if (id == g.root || g.nodes[id].kind == node_kind::leaf) continue;
    const auto degree = g.nodes[id].outgoing_count;
    if (degree < 2) return true;
    missing += degree-2;
  }
  const auto* then = continuation(policy);
  const string_view name{then ? "neutral" : policy};
  const bool refine = missing && (window_policy(name) || name == "refine" || name == "cross" || (name == "auto" && missing > 1));
  r.ternary = missing == 1 && !refine;
  if (!refine && (missing > 1 || (name != "auto" && name != "refine" &&
                                  r.ternary == binary(name)))) return true;
  buffer<temporal::node> tree{memory};
  buffer<five::node> three{memory};
  buffer<uint32_t> rank{memory,true}, children{memory,true};
  if (!work.take(g.nodes.size()) || !work.take(tips) || !work.take(tips-1-missing) ||
      !rank.resize(g.nodes.size(), err) || !tree.resize(tips-1, err) ||
      (r.ternary && !three.resize(tips-2, err)) ||
      (refine && !children.resize(tips,err))) return false;
  for (size_t i = 0; i < tips; ++i) rank[names[i]] = uint32_t(i);
  // A refinement preserves every existing clade. Construct a binary
  // resolution for each fan before exploring exchanges across its edges.
  const auto encode = [&](size_t trial) noexcept {
    size_t n{};
    uint64_t seed = (trial+1)*0x9e3779b97f4a7c15ULL;
    if (refine && !work.take(g.nodes.size()+4*g.edges.size())) return false;
    for (size_t i = g.topological.size(); i; --i) {
      const auto id = g.topological[i-1];
      const auto& node = g.nodes[id];
      if (id == g.root || node.kind == node_kind::leaf) continue;
      const auto child = [&](size_t j) noexcept {
        return rank[g.edges[g.outgoing[node.outgoing_begin+j]].child];
      };
      const auto degree = node.outgoing_count;
      if (r.ternary) {
        three[n++] = {child(0), child(1), degree == 3 ? child(2) : UINT32_MAX};
      } else if (degree == 2) {
        tree[n++] = {child(0), child(1)};
      } else {
        for (size_t j = 0; j < degree; ++j) children[j] = child(j);
        // Keep the first two layouts deterministic in slot order.
        if (trial > 1) for (size_t j = degree-1; j; --j) {
          seed ^= seed << 13;
          seed ^= seed >> 7;
          seed ^= seed << 17;
          const auto k = seed % (j+1);
          const auto tmp = children[k];
          children[k] = children[j];
          children[j] = tmp;
        }
        // Alternate comb and near-balanced pair reductions.
        for (size_t d = degree; d > 1;) {
          size_t take = 0, used = 0;
          while (take+1 < d) {
            tree[n] = {children[take],children[take+1]};
            children[used++] = uint32_t(tips+n++);
            take += 2;
            if (!(trial & 1)) break;
          }
          if (!(trial & 1)) {
            for (; take < d; ++take) {
              tree[n] = {children[0],children[take]};
              children[0] = uint32_t(tips+n++);
            }
          } else if (take < d) children[used++] = children[take];
          d = used;
        }
      }
      rank[id] = uint32_t(tips+n-1);
    }
    return n == tips-1-r.ternary || fail(err, errc::invalid_graph, n, "incomplete tree");
  };
  if (!encode(0)) return false;

  buffer<topology_bound_column> columns{memory,true};
  buffer<topology_bound_deviation> entries{memory,true};
  topology_bound_report basis{};
  uint64_t count{};
  if (!census(g, names, columns, count, memory, work, basis, err) ||
      !gather_columns(g, names, columns, count, memory, entries, work, err)) return false;
  // Reference-only columns can neither vote nor change a price. Keep
  // their original coordinates for traceback, and keep the order of
  // all other sites for the nomination and tie rules.
  const auto sites = size_t(basis.active_sites);
  if (!sites) { r.reason = "no_gain"; return true; }
  buffer<joint_recovery_join> joins{memory,true};
  {
    buffer<uint8_t> masks{memory};
    uint64_t cells{};
    if (!checked_mul(tips+1, sites, cells) || cells > SIZE_MAX)
      return fail(err, errc::overflow, sites, "alignment dimensions overflow");
    if (!work.take(cells) || !work.take(count) || !work.take(columns.size()) ||
        !masks.resize(cells, err)) return false;
    size_t s{};
    for (const auto& column : columns) {
      if (!column.size) continue;
      if (s >= sites) return fail(err, errc::invalid_graph, s, "inconsistent active site count");
      for (size_t i = 0; i <= tips; ++i) masks[i*sites+s] = column.reference_mask;
      for (size_t i = 0; i < column.size; ++i) {
        const auto d = column.deviations[i];
        masks[(d.leaf+1)*sites+s] = d.mask;
      }
      ++s;
    }
    if (s != sites) return fail(err, errc::invalid_graph, s, "missing active site");
    if (r.ternary) {
      const auto mode = name == "resolve" ? five::mode::resolve :
                        name == "ordinary" ? five::mode::ordinary : five::mode::direct;
      five::report p{};
      if (!five::construct(tips, sites, masks.data(), three.data(), mode, tree.data(),
                           p, memory, work, err)) return false;
      r.start = p.start; r.sixth = p.intermediate; r.terminal = p.total;
      r.offers = p.candidates; r.ties = p.ties; r.debit = p.debit;
      r.low = r.high = p.total;
      r.count = p.available;
    } else if (window_policy(name)) {
      const auto mode = name == "neutral" ? window::mode::neutral :
                        name == "window" ? window::mode::single :
                        name == "larger" ? window::mode::larger : window::mode::shift;
      auto& w=r.region;
      buffer<temporal::node> dest{memory};
      if (!work.take(tips-1) || !dest.resize(tips-1,err) ||
          !window::construct(tips, sites, masks.data(), tree.data(), mode, dest.data(),
                             w, memory, work, err)) return false;
      tree=static_cast<buffer<temporal::node>&&>(dest);
      r.start=r.sixth=w.start;
      r.low=r.high=r.terminal=w.total;
      r.offers=w.shapes; r.second_offers=w.replies;
      r.count=w.shifted ? 2 : w.offered;
      r.refinements=refine ? 1 : 0;
      r.neutral=mode==window::mode::neutral && w.offered && w.total==r.literal;
      // The standalone command returns the final physical witness. The
      // shared controller publishes the two steps separately so the
      // neutral input remains available even if follow-up work is cut.
      if (then && r.neutral) {
        temporal::bank bank{memory};
        temporal::construction p{memory};
        if (!bank.prepare(tips,sites,masks.data(),work,err) ||
            !bank.construct(tree.data(),binary_mode(then),false,p,work,err)) return false;
        if (p.start!=w.total)
          return fail(err,errc::invalid_graph,p.start,"neutral continuation price mismatch");
        record(p,r);
        charge(p,r);
        r.neutral=p.terminal==r.literal;
        tree=static_cast<buffer<temporal::node>&&>(p.final);
      }
    } else {
      temporal::bank bank{memory};
      temporal::construction p{memory};
      const auto mode = binary_mode(name);
      if (!bank.prepare(tips, sites, masks.data(), work, err)) return false;
      buffer<temporal::node> winner{memory};
      r.refinements = refine ? 8 : 0;
      for (size_t i = 0; i < (refine ? r.refinements : 1); ++i) {
        if ((i && !encode(i)) || !bank.construct(tree.data(), mode, false, p, work, err)) return false;
        if (p.start > r.literal)
          return fail(err, errc::invalid_graph, p.start, "refinement exceeds literal score");
        charge(p,r);
        buffer<temporal::node> crossed{memory};
        five::report x{};
        if (name == "cross") {
          if (!work.take(tips-1) || !crossed.resize(tips-1, err) ||
              !five::cross(tips, sites, masks.data(), tree.data(), crossed.data(),
                           x, memory, work, err)) return false;
          if (x.start != p.start)
            return fail(err, errc::invalid_graph, x.start, "inconsistent binary start price");
          r.crossings += x.candidates;
        }
        const bool use_cross = x.available && x.total < p.terminal;
        const auto total = use_cross ? x.total : p.terminal;
        if (i && total >= r.terminal) continue;
        r.refinement = i;
        r.start = p.start; r.terminal = total; r.crossed = use_cross;
        if (use_cross) {
          r.sixth = p.start; r.debit = x.debit; r.ties = x.ties; r.offers = x.candidates;
          r.second_offers = r.selected = 0; r.count = 1; r.low = r.high = x.total;
          r.moves[0] = r.moves[1] = {};
          winner = static_cast<buffer<temporal::node>&&>(crossed);
          continue;
        }
        // For an NNI path each step carries its own debit in moves.
        record(p,r);
        winner = static_cast<buffer<temporal::node>&&>(p.final);
      }
      tree = static_cast<buffer<temporal::node>&&>(winner);
    }
    if (r.start > r.literal)
      return fail(err, errc::invalid_graph, r.start, "conditional price exceeds literal score");
    if (!r.neutral && r.terminal >= (refine ? r.literal : r.start)) { r.reason = "no_gain"; return true; }
    if (tree.size() != tips-1)
      return fail(err, errc::invalid_graph, tree.size(), "incomplete constructive traceback");
    if (!work.take(tree.size()) || !joins.resize(tree.size(), err)) return false;
    for (size_t j = 0; j < tree.size(); ++j) joins[j] = {tree[j].left, tree[j].right};
  }
  // Release the potentially large message bank before assigning each site.
  const topology_bound_input input{columns.data(), columns.size(), tips};
  if (!save_joint_traceback(g, names, input, joins, r.terminal, UINT64_MAX, output,
                            memory, work, err)) return false;
  r.status = "offered";
  r.reason = r.neutral ? "neutral" : "strict";
  r.offered = true;
  return true;
}
} // namespace

bool valid(const char* policy) noexcept {
  if (!policy) return false;
  const string_view p{policy};
  return continuation(policy) || binary(p) || p == "auto" || p == "refine" ||
         p == "direct" || p == "resolve" || p == "ordinary";
}

bool propose(const char* witness, const char* policy, const char* output, report& r,
             memory_budget& memory, topology_bound_meter& work, error& err) noexcept {
  r = {};
  if (!valid(policy) || !output || !*output)
    return fail(err, errc::malformed, 0, "invalid construction policy or output");
  if (build(witness, policy, output, r, memory, work, err)) return true;
  if (work.stop != topology_bound_stop::none && err.code == errc::none)
    return fail(err, errc::resource_limit, work.used, "construction budget exhausted");
  return false;
}

int cli(int argc, char** argv, io::byte_sink out, io::byte_sink diagnostics) noexcept {
  const auto bad = [&](const char* reason) noexcept {
    if (diagnostics.write("joint --construct-donor: ") && diagnostics.write(reason) && diagnostics.write("\n"))
      (void)diagnostics.flush();
    return 2;
  };
  uint64_t units{}, bytes{}, ms{}, deadline{};
  const auto begin = clock_ns();
  if (argc != 9 || !valid(argv[4]) || !ogi::parse_decimal_u64(argv[6],units) ||
      !ogi::parse_decimal_u64(argv[7],bytes) || !ogi::parse_decimal_u64(argv[8],ms) ||
      !units || units == UINT64_MAX || !bytes || bytes == UINT64_MAX || !ms ||
      !begin || ms > UINT64_MAX/1'000'000 || !checked_add(begin,ms*1'000'000,deadline))
    return bad("expected TREE POLICY OUTPUT WORK BYTES MILLIS");
  topology_bound_meter work{units};
  work.deadline_ns = deadline;
  memory_budget memory{bytes};
  error err{};
  report r{};
  const bool ok = propose(argv[3], argv[4], argv[5], r, memory, work, err);
  if (!ok && err.code != errc::resource_limit) return bad(err.message);
  const auto field = [&](const char* key, uint64_t value) noexcept {
    return out.write(key) && io::decimal_u64(out,value);
  };
  if (!out.write("construct status=") || !out.write(ok ? r.status : "limit") ||
      !out.write(" reason=") || !out.write(ok ? r.reason : "resource") ||
      !field(" literal=",r.literal) || !field(" start=",r.start) || !field(" sixth=",r.sixth) ||
      !field(" terminal=",r.terminal) || !field(" count=",r.count) || !field(" offers=",r.offers) ||
      !field(" second_offers=",r.second_offers) || !field(" ties=",r.ties) ||
      !field(" selected=",r.selected) || !field(" low=",r.low) || !field(" high=",r.high) ||
      !field(" refinements=",r.refinements) || !field(" refinement=",r.refinement) ||
      !field(" crossings=",r.crossings) || !field(" crossed=",r.crossed) ||
      !field(" scans=",r.scans) || !field(" reserved=",r.reserved) || !field(" local_checks=",r.local_checks) ||
      !field(" far_checks=",r.far_checks) || !field(" stable=",r.stable) ||
      !field(" windows=",r.region.windows) || !field(" equal=",r.region.equal) ||
      !field(" different=",r.region.different) || !field(" kept=",r.region.kept) ||
      !field(" carried=",r.region.carried) || !field(" span=",r.region.span) ||
      !field(" changed_sites=",r.region.first) || !field(" shifted=",r.region.shifted) ||
      !field(" hits=",r.hits) || !field(" misses=",r.misses) || !field(" debit=",r.debit) ||
      !field(" work=",work.used) || !field(" peak_bytes=",memory.peak()) ||
      !field(" elapsed_ns=",clock_ns()-begin) || !out.write("\n") || !out.flush()) return 2;
  return ok ? 0 : 2;
}
} // namespace matsen::larch3::constructive
