#include "larch3_root_access.hpp"
#include "larch3_root_screen.hpp"
#include "larch3_exchange_io.hpp"

#include <ogi/c_string_build.hpp>
#include <ogi/io/json_writer.hpp>
#include <ogi/io/prepared_output.hpp>
#include <ogi/sort.hpp>

namespace matsen::larch3::root_detail {
const char* access_name(access_mode mode) noexcept {
  switch (mode) {
    case access_mode::observe: return "observe";
    case access_mode::new_single: return "new_single";
    case access_mode::single: return "single";
    case access_mode::pair: return "pair";
  }
  ogi::trap();
}

namespace {
namespace io = ogi::io;
namespace exchange_io = plateau::exchange_io;
using plateau_detail::meter;
using plateau_detail::layout_node;
using entry = access_bank::entry;

bool equal(lineage_id a, lineage_id b) noexcept { return a.hi == b.hi && a.lo == b.lo; }
bool less(lineage_id a, lineage_id b) noexcept {
  return a.hi != b.hi ? a.hi < b.hi : a.lo < b.lo;
}

// Index both installed and missing contacts. A collision never suffices
// to declare a particular edge novel or to carry forward its prices.
bool index(meter& work, buffer<entry>& data) noexcept {
  for (auto n = data.size(); n; n >>= 1)
    if (!work.take(4*data.size())) return false;
  if (!data.empty())
    ogi::heap_sort_in_place(data.begin(), data.end(),
                            [](const entry& a, const entry& b) { return less(a.id,b.id); });
  return work.take(0);
}

struct match {
  uint64_t index{none};
  bool ambiguous{};
};

bool find(meter& work, const buffer<entry>& data, lineage_id id, match& result) noexcept {
  size_t lo{}, hi = data.size();
  while (lo < hi) {
    if (!work.take()) return false;
    const auto mid = lo + (hi-lo)/2;
    if (less(data[mid].id,id)) lo = mid + 1;
    else hi = mid;
  }
  if (lo < data.size() && equal(data[lo].id,id)) {
    if (lo+1 < data.size() && equal(data[lo+1].id,id)) result.ambiguous = true;
    else result.index = data[lo].index;
  }
  return true;
}

void optional(io::json_writer& j, uint64_t x) noexcept {
  if (x == none) j.null();
  else j.number(x);
}

// Difference of unsigned gains as signed decimal, including the extreme
// cases without a conversion to signed machine arithmetic.
void difference(io::json_writer& j, uint64_t x, uint64_t y) noexcept {
  char text[22]{};
  size_t i = sizeof(text)-1;
  auto n = x < y ? y-x : x-y;
  do { text[--i] = static_cast<char>('0' + n%10); n /= 10; } while (n);
  if (x < y) text[--i] = '-';
  j.string(text+i);
}

unsigned degree(const response& row) noexcept {
  return unsigned(row.marks[0] != none) + unsigned(row.marks[1] != none);
}

bool better(const problem& p, uint64_t x, uint64_t y) noexcept {
  if (y == none) return true;
  const auto& a = p.rows[x];
  const auto& b = p.rows[y];
  if (a.total != b.total) return a.total < b.total;
  if (degree(a) != degree(b)) return degree(a) < degree(b);
  for (unsigned j = 0; j < 2; ++j)
    if (a.marks[j] != b.marks[j]) return a.marks[j] < b.marks[j];
  return a.node != b.node ? a.node < b.node : x < y;
}

struct curve { uint64_t ids[3]{none, none, none}; };
struct identity {
  bool ambiguous{}, known{}, novel{};
  void fields(io::json_writer& j) const noexcept {
    j.key("new");
    if (known) j.boolean(novel); else j.null();
  }
};
struct contact {
  uint64_t index{none}; // Alternative index, even for an installed contact.
  bool reachable{};
};
struct prices {
  buffer<uint64_t> single, pair;
  explicit prices(memory_budget& m) noexcept : single{m,true}, pair{m,true} {}
  bool reset(problem& p, size_t n) noexcept {
    const size_t cells = p.cap.degree == 1 ? 0 : n*n;
    if (!p.work.take(2*(n+cells)) || !single.resize(n,p.err) || !pair.resize(cells,p.err))
      return false;
    for (auto& x : single) x = none;
    for (auto& x : pair) x = none;
    return true;
  }
  void take(uint64_t a, uint64_t b, uint64_t total) noexcept {
    if (a == none) return;
    if (b != none && a > b) ogi::swap(a,b);
    auto& x = b == none ? single[a] : pair[a*single.size()+b];
    if (total < x) x = total;
  }
};

struct measurement {
  problem& p;
  const access_limits& cap;
  const access_bank& prior;
  access_bank& next;
  access_result& out;
  meter& work{p.work};
  error& err{p.err};
  buffer<lineage_id> rules{p.memory,true};
  buffer<identity> identities{p.memory,true}, tops{p.memory,true};
  buffer<uint64_t> edge{p.memory,true}, member{p.memory,true};
  buffer<contact> panel{p.memory,true};
  buffer<uint8_t> seen{p.memory,true};
  buffer<curve> roots{p.memory,true};
  buffer<uint64_t> bounds{p.memory,true};
  screen_stats filter{};
  curve envelope{};
  uint64_t ties[3]{}, candidate{none};
  prices global{p.memory}, local{p.memory};
  bool censored{};
  unsigned levels() const noexcept { return cap.singleton ? 2 : 3; }

  bool classify(const buffer<entry>& data, const buffer<entry>& before,
                buffer<identity>& flags) noexcept {
    if (!work.take(2*data.size()) || !flags.resize(data.size(),err)) return false;
    for (size_t i = 0; i < data.size(); ++i) {
      const auto& a = data[i];
      auto& f = flags[a.index];
      f.ambiguous = (i && equal(a.id,data[i-1].id)) ||
                    (i+1 < data.size() && equal(a.id,data[i+1].id));
      if (!prior.valid || f.ambiguous) continue;
      match old{};
      if (!find(work,before,a.id,old)) return false;
      f.known = !old.ambiguous;
      f.novel = f.known && old.index == none;
    }
    return true;
  }

  bool track(lineage_id key, bool ambiguous) noexcept {
    match now{};
    if (!work.take(2) || !find(work,next.edges,key,now)) return false;
    ambiguous |= now.ambiguous;
    if (ambiguous) now.index = none;
    if (now.index != none) member[now.index] = panel.size();
    return next.contacts.push({key,ambiguous},err) && panel.push({now.index},err);
  }

  bool identify() noexcept {
    if (!lineage(p,&rules)) return false;
    const auto n = p.lineage.size(), r = p.roots.size(), m = out.marks;
    if (!work.take(4*n+2*r+m+2*cap.panel) ||
        !next.edges.resize(n,err) || !next.roots.resize(r,err) ||
        !edge.resize(m,err) || !member.resize(n,err) ||
        !next.contacts.reserve(cap.panel,err) || !panel.reserve(cap.panel,err)) return false;
    for (size_t i = 0; i < n; ++i) {
      next.edges[i] = {p.lineage[i],i};
      member[i] = none;
      const auto mark = p.alternatives[i].mark;
      if (mark != none) edge[mark] = i;
    }
    for (size_t i = 0; i < r; ++i) next.roots[i] = {rules[p.roots[i]],i};
    if (!index(work,next.edges) || !index(work,next.roots) ||
        !classify(next.edges,prior.edges,identities) || !classify(next.roots,prior.roots,tops)) return false;
    if (prior.valid) {
      for (const auto& c : prior.contacts) {
        if (panel.size() == cap.panel) break;
        if (!track(c.id,c.ambiguous)) return false;
      }
    }
    if (!work.take(m)) return false;
    for (auto k : edge) {
      if (identities[k].novel) ++out.newly;
      if (panel.size() == cap.panel || member[k] != none) continue;
      // Previous collisions remain masked. Avoid a duplicate panel entry
      // if an ambiguous key becomes unique on the next observation.
      const auto id = p.lineage[k];
      if (!work.take(panel.size())) return false;
      bool duplicate{};
      for (const auto& c : next.contacts) duplicate |= equal(c.id,id);
      if (!duplicate && !track(id,false)) return false;
    }
    return work.take(0);
  }

  // Minimize each root independently before any envelope reduction. A
  // singleton can be selected outside the telemetry panel.
  bool minima() noexcept {
    if (!work.take(p.roots.size()) || !roots.resize(p.roots.size(),err) ||
        !global.reset(p,panel.size())) return false;
    for (size_t i = 0; i < p.roots.size(); ++i) {
      const auto r = p.roots[i];
      const auto span = p.nodes[r].replies;
      auto& c = roots[i];
      if (!work.take(4)) return false;
      for (size_t k = 0; k < span.count; ++k) {
        if (!work.take(6)) return false;
        const auto id = span.begin+k;
        const auto& row = p.rows[id];
        const auto a = row.marks[0], b = row.marks[1];
        if (row.node != r || row.total == none || row.pivot_used || row.marks[2] != none ||
            (a != none && a >= edge.size()) || (b != none && (cap.singleton || b >= edge.size() || a >= b)))
          return p.invalid("invalid access reply");
        for (auto d = degree(row); d < levels(); ++d)
          if (better(p,id,c.ids[d])) c.ids[d] = id;
        if (a == none) continue;
        if (b == none && identities[edge[a]].novel && better(p,id,candidate)) candidate = id;
        price_row(global,row);
      }
      for (unsigned d = 0; d < levels(); ++d) {
        const auto row = c.ids[d];
        if (row == none) return p.invalid("missing access baseline");
        auto& winner = envelope.ids[d];
        if (winner == none || p.rows[row].total < p.rows[winner].total) ties[d] = 0;
        if (better(p,row,winner)) winner = row;
        if (p.rows[row].total == p.rows[winner].total) ++ties[d];
      }
    }
    for (unsigned d = 0; d < levels(); ++d) out.a[d] = p.rows[envelope.ids[d]].total;
    if (out.a[0] != out.baseline) return p.invalid("access baseline mismatch");
    switch (cap.mode) {
      case access_mode::observe: candidate = none; break;
      case access_mode::new_single: break;
      case access_mode::single: candidate = envelope.ids[1]; break;
      case access_mode::pair: candidate = envelope.ids[2]; break;
    }
    if (candidate != none) {
      const auto& row = p.rows[candidate];
      if (row.total >= out.baseline || row.total >= cap.improve_on) candidate = none;
      else {
        out.exact_row = candidate;
        out.selected[0] = row.marks[0];
        out.selected[1] = row.marks[1];
      }
    }
    return work.take(0);
  }

  void price_row(prices& data, const response& row) const noexcept {
    if (row.marks[0] == none) return;
    const auto a = member[edge[row.marks[0]]];
    if (row.marks[1] == none) data.take(a,none,row.total);
    else {
      const auto b = member[edge[row.marks[1]]];
      if (b != none) data.take(a,b,row.total);
    }
  }

  bool reachable(size_t r, bool& masked) noexcept {
    if (!work.take(3*p.nodes.size()+panel.size()) || !seen.resize(p.nodes.size(),err)) return false;
    for (auto& x : seen) x = 0;
    for (auto& c : panel) c.reachable = false;
    seen[r] = 1;
    // Reachability uses the full grammar, before any pricing screen.
    for (size_t t = p.order.size(); t; --t) {
      const auto v = p.order[t-1];
      if (!seen[v]) continue;
      const auto slots = p.nodes[v].slots;
      if (!work.take(1+slots.count)) return false;
      for (size_t j = 0; j < slots.count; ++j) {
        const auto group = p.slots[slots.begin+j];
        if (!work.take(3*group.count)) return false;
        for (size_t k = 0; k < group.count; ++k) {
          const auto index = group.begin+k;
          const auto x = p.alternatives[index];
          seen[x.child] = 1;
          if (x.mark != none && !p.allow[x.mark]) masked = true;
          if (member[index] != none) panel[member[index]].reachable = true;
        }
      }
    }
    return true;
  }

  void marks(io::json_writer& j, uint64_t id) const noexcept {
    j.array();
    for (const auto x : p.rows[id].marks) if (x != none) j.number(x);
    j.end();
  }

  bool fields(io::json_writer& j, const curve& c, prices& data, bool top, bool masked) noexcept {
    const auto n = panel.size();
    if (!work.take(32 + 3*n)) return false;
    j.key("curve").array();
    for (unsigned k = 0; k < levels(); ++k) {
      if (masked && k) j.null();
      else j.number(p.rows[c.ids[k]].total);
    }
    j.end().key("supports").array();
    for (unsigned k = 0; k < levels(); ++k) {
      if (masked && k) j.null();
      else marks(j,c.ids[k]);
    }
    j.end();
    if (top) {
      j.key("margin").array();
      for (unsigned k = 0; k < levels(); ++k) {
        if (masked && k) j.null();
        else j.number(p.rows[c.ids[k]].total-out.a[k]);
      }
      j.end();
    } else {
      j.key("winners").array();
      for (unsigned k=0; k<levels(); ++k) j.number(p.rows[c.ids[k]].node);
      j.end().key("ties").array();
      for (unsigned k = 0; k < levels(); ++k) {
        if (censored && k) j.null();
        else j.number(ties[k]);
      }
      j.end();
    }
    const auto base = p.rows[c.ids[0]].total;
    j.key("single").array();
    for (size_t i = 0; i < n; ++i) {
      auto& cost = data.single[i];
      if (masked || panel[i].index == none || (top && !panel[i].reachable)) cost = none;
      else if (cost > base) cost = base;
      optional(j,cost);
    }
    j.end().key("pairs").array();
    uint64_t priced{};
    for (size_t i = 0; i < n; ++i) {
      const auto a = data.single[i];
      if (cap.singleton || a == none) continue;
      if (!work.take(n-i)) return false;
      for (size_t k = i+1; k < n; ++k) {
        const auto b = data.single[k];
        if (b == none) continue;
        if (!work.take(12)) return false;
        auto pair = data.pair[i*n+k];
        if (pair > a) pair = a;
        if (pair > b) pair = b;
        j.array().number(i).number(k).number(pair);
        difference(j,a-pair,base-b);
        j.number(a-pair).number(b-pair).end();
        ++priced;
      }
    }
    j.end().field("priced",priced);
    return work.take(0);
  }

  bool trace(io::json_writer& j) noexcept {
    if (!work.take(64 + 12*panel.size())) return false;
    j.object().field("version",1u).field("scope","advisory").field("mode",access_name(cap.mode))
     .field("prior",prior.valid).field("screened",cap.screen)
     .field("marks",out.marks).field("newly",out.newly).field("panel",cap.panel);
    if (cap.singleton) j.field("singleton",true);
    if (cap.incremental) {
      if (!work.take(16)) return false;
      j.key("incremental").object().field("reused_roots",out.reused_roots)
       .field("reused_nodes",out.reused_nodes).field("reused_rows",out.reused_rows)
       .field("invalidated",out.invalidated).field("cache_bytes",out.cache_bytes)
       .field("cache_work",out.cache_work).end();
    }
    if (cap.screen) {
      j.key("screen").object();
      screen_fields(j,filter);
      j.end();
    }
    j.key("catalog").array();
    for (size_t i = 0; i < p.lineage.size(); ++i) {
      if (!work.take(4)) return false;
      j.array();
      optional(j,p.alternatives[i].mark);
      j.number(p.lineage[i].hi).number(p.lineage[i].lo).end();
    }
    j.end().key("contacts").array();
    for (size_t i = 0; i < panel.size(); ++i) {
      const auto k = panel[i].index;
      const auto& c = next.contacts[i];
      const auto mark = k == none ? none : p.alternatives[k].mark;
      const auto status = c.ambiguous ? "ambiguous" : k == none ? "absent" :
                          mark == none ? "present" : "missing";
      j.object().field("hi",c.id.hi).field("lo",c.id.lo).field("status",status).key("mark");
      optional(j,mark);
      if (k == none) j.key("new").null();
      else identities[k].fields(j);
      j.field("screened",mark != none && !p.allow[mark]).end();
    }
    j.end().key("roots").array();
    for (size_t i = 0; i < roots.size(); ++i) {
      const auto root = p.roots[i];
      const auto id = rules[root];
      bool masked{};
      if (!reachable(root,masked) || !local.reset(p,panel.size())) return false;
      censored |= masked;
      if (!masked) {
        const auto span = p.nodes[root].replies;
        for (size_t k = 0; k < span.count; ++k) {
          if (!work.take(2)) return false;
          price_row(local,p.rows[span.begin+k]);
        }
      }
      j.object().field("root",root).field("hi",id.hi).field("lo",id.lo)
       .field("ambiguous",tops[i].ambiguous).field("censored",masked).key("bound");
      optional(j,cap.screen ? bounds[i] : none);
      tops[i].fields(j);
      j.key("reachable").array();
      for (const auto& c : panel) {
        if (c.index == none) j.null();
        else j.boolean(c.reachable);
      }
      j.end();
      if (!fields(j,roots[i],local,true,masked)) return false;
      j.end();
    }
    j.end().key("envelope").object();
    if (!fields(j,envelope,global,false,false)) return false;
    j.end().key("selected");
    if (candidate == none) j.null();
    else {
      const auto& row = p.rows[candidate];
      j.object().field("total",row.total).field("ua",row.total-row.cost)
       .field("root",row.node).key("marks");
      marks(j,candidate);
      j.end();
    }
    j.end();
    return work.take(0);
  }
};

bool run(const char* const* paths, size_t count, const char* output, const char* trace,
         const access_limits& cap, const access_bank& prior, access_bank& next, access_result& out,
         meter& work, memory_budget& original, memory_budget& scratch,
         memory_budget& staging, memory_budget& destination) noexcept {
  auto& err = work.problem;
  if (!paths || !count || count > input_limit || !trace || !*trace ||
      (!output && cap.mode != access_mode::observe) ||
      (output && (!*output || ogi::string_view{trace} == output)) ||
      !cap.panel || cap.panel > access_panel_limit || cap.degree != 2 || cap.forced ||
      (cap.incremental && !cap.singleton) ||
      (cap.singleton && (!cap.screen || (cap.mode != access_mode::single &&
                                         cap.mode != access_mode::observe))) ||
      cap.mode > access_mode::pair)
    return fail(err,errc::invalid_graph,0,"invalid access inputs or limits");
  graph incumbent;
  plateau_detail::tree source{original};
  buffer<uint64_t> leaves{scratch,true}, links{scratch,true};
  buffer<layout_node> layouts{scratch,true};
  if (!exchange_io::read(paths[0],incumbent,original,work) ||
      !source.initialize(incumbent,work) || !exchange_io::ranked(incumbent,leaves,work)) return false;
  if (leaves.size() < 2) return fail(err,errc::unsupported,0,"access needs at least two leaves");

  char tmp[4096]{};
  const ogi::string_view parts[]{trace,".XXXXXX"};
  uint8_t bytes[8192];
  io::prepared_output file{};
  {
    limits chart_cap = cap;
    if (cap.singleton) chart_cap.degree = 1;
    problem p{source,leaves,chart_cap,out,scratch,work};
    measurement m{p,cap,prior,next,out};
    auto start = work.spent;
    const auto step = [&](bool ok, uint64_t& used) {
      used = work.spent - start;
      start = work.spent;
      return ok && work.take(0);
    };
    if (!step(build_root_grammar(p,paths,count),out.grammar_work) ||
        !step(m.identify(),out.identity_work)) return false;
    screen_reuse cache{p,prior.cache,next.cache,next.memory,out};
    if (cap.screen) {
      auto* reuse = cap.incremental ? &cache : nullptr;
      if (!step(screen(p,source.total,p.allow,m.bounds,m.filter,reuse),out.screen_work)) return false;
      if (m.bounds.size() != p.roots.size()) return p.invalid("incomplete access root bounds");
      if (!step(screened_chart(p,p.allow,reuse),out.chart_work)) return false;
    } else {
      if (!work.take(out.marks) || !p.allow.resize(out.marks,err)) return false;
      for (auto& x : p.allow) x = 1;
      if (!step(chart(p),out.chart_work)) return false;
    }
    if (!step(m.minima(),out.quote_work)) return false;
    if (m.candidate != none && !step(access_layout(p,m.candidate,layouts,links),out.repair_work))
      return false;
    if (cap.incremental) {
      // Copying a chart is optional. Give a winning repair headroom for
      // independent Fitch assignment and replay before funding the next
      // round. This estimate affects storage only, never admissibility.
      const auto cells = (__uint128_t{layouts.size()}+1)*source.input->reference_sequence.size;
      const auto hold = out.quote_work + (m.candidate == none ? 0 : 3*cells + out.identity_work);
      const bool saved = cache.capture(m.bounds, hold > UINT64_MAX ? UINT64_MAX : uint64_t(hold));
      out.chart_work += work.spent-start;
      if (!saved) return false;
      start = work.spent;
    }
    if (!ogi::try_build_c_string(tmp,sizeof(tmp),parts,2) ||
        file.create_temporary(trace,tmp) || file.bind_buffer({bytes,sizeof(bytes)}))
      return fail(err,errc::io,0,"could not prepare access trace");
    io::json_writer j{io::buffered_writer_sink(file)};
    if (!m.trace(j)) return false;
    if (!j.finish_line(false) || file.finish())
      return fail(err,errc::io,0,"could not finish access trace");
    out.quote_work += work.spent-start;
  }
  if (!work.take(0)) return false;
  if (out.exact_row != none) {
    const auto start = work.spent;
    const bool saved = exchange_io::save(source,leaves,layouts,links,output,out.total,out.ua,out,
                                          work,scratch,staging,destination);
    out.publication_work = work.spent-start;
    if (!saved) return false;
  } else out.stop = cap.mode == access_mode::observe ? "diagnostic" : "no_strict_gain";
  return !file.publish_no_replace() || fail(err,errc::io,0,"could not publish access trace");
}
} // namespace

bool access(const char* const* paths, size_t count, const char* output, const char* trace,
            const access_limits& cap, access_bank& bank, access_result& out, error& err) noexcept {
  out = {};
  err = {};
  const auto unit = cap.memory_bytes / 5;
  memory_budget original{unit}, scratch{2*unit}, staging{unit}, destination{unit};
  meter work{cap.work_limit,0,cap.deadline_ns,clock_ns(),nullptr,err,cap.cancellation};
  access_bank next{bank.memory};
  const bool ok = run(paths,count,output,trace,cap,bank,next,out,work,original,scratch,staging,destination);
  out.work = work.spent;
  out.peak_bytes = original.peak() + scratch.peak() + staging.peak() + destination.peak();
  if (!ok) {
    bank.invalidate();
    const auto reason = work.stop ? work.stop : err.code == errc::resource_limit ? "resource_cap" :
                        err.code == errc::io ? "io" : err.code == errc::unsupported ? "unsupported" : "invalid";
    // A cap can arrive after selection, even during independent TREE
    // publication. Never expose a partial observation as a usable quote.
    out.a[0] = out.a[1] = out.a[2] = none;
    out.selected[0] = out.selected[1] = out.exact_row = none;
    out.verified = false;
    out.newly = out.total = out.ua = 0;
    out.stop = reason;
    return false;
  }
  ogi::swap(bank.cache,next.cache);
  ogi::swap(bank.edges,next.edges);
  ogi::swap(bank.roots,next.roots);
  ogi::swap(bank.contacts,next.contacts);
  out.complete = bank.valid = true;
  return true;
}
} // namespace matsen::larch3::root_detail
