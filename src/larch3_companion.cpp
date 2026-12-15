#include "larch3_companion.hpp"
#include <larch3/base.hpp>
#include <ogi/io/buffered_fd_sink.hpp>
#include <ogi/io/json_writer.hpp>
#include <ogi/io/owned_readonly_file.hpp>
#include <ogi/parse_decimal_u64.hpp>
#include <ogi/sort.hpp>

namespace matsen::larch3 {
namespace {
namespace io = ogi::io;
using ogi::string_view;
constexpr uint64_t none = UINT64_MAX;
constexpr char usage[]{
  "usage: larch3 companions --input FILE [--work N] [--memory-mib N] [--volume-extra 0|1]\n"
  "  Exact minimum donor count for one named parent. Output is JSON.\n"
  "  FILE: c1 slots labels targets requests, then one nonempty sorted set\n"
  "  per (label,slot) in that order, encoded as size followed by values.\n"
  "  Then request rows (slot value), then complete target vectors.\n"
  "  c2 appends a sorted label set to each request and target (0 = any).\n"
  "  All numbers are unsigned 32-bit decimal. Indices start at zero.\n"
  "  Optional volume pass minimizes labelled products under minimum + 0 or 1 donor.\n"
  "  Defaults: 100000000 work, 64 MiB. Exit 0 exact, 3 capped, 2 error.\n"
};

struct options {
  const char* path{};
  uint64_t work{100'000'000}, mib{64}, extra{none};
  bool parse(int argc, char** argv) noexcept {
    bool w{}, m{};
    for (int i=2; i<argc; i+=2) {
      if (i+1 == argc) return false;
      const string_view key{argv[i]};
      const auto* v = argv[i+1];
      if (key == "--input" && !path && *v) path = v;
      else if (key == "--work" && !w && ogi::parse_decimal_u64(v,work)) w = true;
      else if (key == "--memory-mib" && !m && ogi::parse_decimal_u64(v,mib)) m = true;
      else if (key == "--volume-extra" && extra == none &&
               ogi::parse_decimal_u64(v,extra) && extra <= 1) continue;
      else return false;
    }
    return path && work && work != none && mib && mib <= 4096;
  }
};

struct decoder {
  string_view text;
  size_t pos{};
  void spaces() noexcept {
    while (pos < text.size()) {
      const auto c = text[pos];
      if (c != ' ' && c != '\t' && c != '\n' && c != '\r') break;
      ++pos;
    }
  }
  string_view token() noexcept {
    spaces();
    const auto start = pos;
    while (pos < text.size() && text[pos] > ' ') ++pos;
    return text.substr(start,pos-start);
  }
  bool number(uint64_t& x) noexcept {
    return ogi::parse_decimal_u64(token(),x) && x <= UINT32_MAX;
  }
};

struct span { uint64_t first{}, size{}; };
struct cell {
  span installed{};
  uint64_t head{none}, count{}; // distinct local deficits in the active branch
};
struct request {
  uint64_t slot{}, value{}, copies{}, witness{none};
  span allowed{};
};
struct index_entry { uint64_t key{}, id{}; };
struct need {
  uint64_t slot{}, value{}, request_id{none}, next{none};
};
struct frame {
  span needs{}, allowed{};
  uint64_t cursor{}, label{}, old_quota{}, old_bound{}, best{none};
};

struct solver {
  memory_budget& memory;
  uint64_t limit;
  error err{};
  uint64_t spent{}, nodes{}, slots{}, labels{}, targets{}, requests{};
  uint64_t bound{}, fixed{}, minimum{none};
  buffer<uint32_t> values{memory};
  buffer<cell> cells{memory};
  buffer<request> asked{memory};
  buffer<index_entry> index{memory};
  buffer<need> needs{memory};
  buffer<frame> frames{memory};
  buffer<uint64_t> quota{memory}, pressure{memory}, donor_labels{memory}, donors{memory};

  bool take(uint64_t n=1) noexcept {
    if (n > limit-spent) return fail(err,errc::resource_limit,spent,"work_cap");
    spent += n;
    return true;
  }
  bool invalid(const char* msg) noexcept { return fail(err,errc::malformed,spent,msg); }
  bool inconsistent() noexcept { return fail(err,errc::invalid_graph,spent,"inconsistent companion solution"); }

  bool read_set(decoder& in, span& row, bool permission) noexcept {
    row.first = values.size();
    if (!in.number(row.size) || (!permission && !row.size) ||
        (permission && row.size > labels) || row.size > in.text.size()) return false;
    for (size_t j=0; j<row.size; ++j) {
      uint64_t x{};
      if (!in.number(x) || (permission && x >= labels) ||
          (j && values[row.first+j-1] >= x) || !values.push(uint32_t(x),err)) return false;
    }
    return true;
  }

  bool installed(const cell& c, uint64_t x, bool& yes) noexcept {
    auto lo = c.installed.first, hi = lo + c.installed.size;
    while (lo < hi) {
      if (!take()) return false;
      const auto mid = lo + (hi-lo)/2;
      if (values[mid] == x) { yes = true; return true; }
      if (values[mid] < x) lo = mid+1;
      else hi = mid;
    }
    yes = false;
    return true;
  }

  bool historical(uint64_t s, uint64_t v, bool& yes) noexcept {
    for (size_t l=0; l<labels; ++l) {
      if (!installed(cells[l*slots+s],v,yes)) return false;
      if (yes) return true;
    }
    return true;
  }

  bool lookup(uint64_t s, uint64_t v, uint64_t& id) noexcept {
    const auto key = (s << 32) | v;
    size_t lo{}, hi = requests;
    while (lo < hi) {
      if (!take()) return false;
      const auto mid = lo + (hi-lo)/2;
      if (index[mid].key == key) { id = index[mid].id; return true; }
      if (index[mid].key < key) lo = mid+1;
      else hi = mid;
    }
    id = none;
    return true;
  }

  bool load(decoder& in) noexcept {
    const auto kind = in.token();
    const bool restricted = kind == "c2";
    if ((!restricted && kind != "c1") || !in.number(slots) || !slots ||
        !in.number(labels) || !labels || !in.number(targets) || !in.number(requests))
      return invalid("bad companion dimensions");
    // All bounds are also limited by input length before any allocation.
    // Products of two input integers fit in uint64_t.
    const auto bytes = in.text.size();
    if (slots*labels > bytes || slots*targets > bytes || requests > bytes)
      return invalid("truncated companion input");
    if (!take(slots*labels + slots + labels + 2*requests) ||
        !cells.resize(slots*labels,err) || !quota.resize(labels,err) ||
        !pressure.resize(slots,err) || !asked.resize(requests,err) ||
        !index.resize(requests,err)) return false;
    for (auto& c : cells) if (!read_set(in,c.installed,false)) return false;
    size_t extra{};
    for (size_t i=0; i<requests; ++i) {
      auto& r = asked[i];
      if (!in.number(r.slot) || r.slot >= slots || !in.number(r.value) ||
          (restricted && !read_set(in,r.allowed,true))) return false;
      bool found{};
      if (!historical(r.slot,r.value,found)) return false;
      if (found) return invalid("request already installed");
      index[i] = {(r.slot << 32) | r.value,i};
      if (++pressure[r.slot] > bound) bound = pressure[r.slot];
      extra += !!r.allowed.size;
    }
    if (requests > 1) {
      for (auto n=requests; n; n >>= 1) if (!take(4*requests)) return false;
      ogi::heap_sort_in_place(index.begin(),index.end(),
          [](const index_entry& a, const index_entry& b) { return a.key < b.key; });
      for (size_t i=1; i<requests; ++i)
        if (index[i].key == index[i-1].key) return invalid("duplicate request");
    }
    if (!take(targets+extra+targets*slots+extra) ||
        !frames.resize(targets+extra,err) || !needs.reserve(targets*slots+extra,err))
      return false;
    for (size_t i=0; i<targets; ++i) {
      auto& f = frames[i];
      f.needs = {needs.size(),slots};
      for (size_t s=0; s<slots; ++s) {
        need x{s};
        if (!in.number(x.value) || !lookup(s,x.value,x.request_id)) return false;
        if (x.request_id == none) {
          bool found{};
          if (!historical(s,x.value,found)) return false;
          if (!found) return invalid("target outside historical and requested choices");
        }
        if (!needs.push(x,err)) return false;
      }
      if (restricted && !read_set(in,f.allowed,true)) return false;
    }
    // A restricted request is itself a one-slot target. Unrestricted
    // requests are handled simultaneously by the column pressure bound.
    size_t k = targets;
    for (size_t i=0; i<requests; ++i) {
      const auto& r = asked[i];
      if (!r.allowed.size) continue;
      frames[k++] = {{needs.size(),1},r.allowed};
      if (!needs.push({r.slot,r.value,i},err)) return false;
    }
    in.spaces();
    return in.pos == bytes || invalid("trailing companion input");
  }

  // At a physical parent, one donor supplies one value per slot. The
  // maximum local deficit multiplicity is the number of compulsory rows.
  // Distinct requests not yet covered consume a further seat in their
  // column, anywhere. Both lower bounds are monotone on a search path.
  bool assign(frame& f, uint64_t label) noexcept {
    f.label = label;
    f.old_quota = quota[label];
    f.old_bound = bound;
    if (!take(1+f.needs.size)) return false;
    for (size_t j=0; j<f.needs.size; ++j) {
      const auto id = f.needs.first+j;
      auto& x = needs[id];
      auto& c = cells[label*slots+x.slot];
      bool found{};
      if (x.request_id == none && !installed(c,x.value,found)) return false;
      if (found) continue;
      for (auto i=c.head; i!=none; i=needs[i].next) {
        if (!take()) return false;
        if (needs[i].value == x.value) { found = true; break; }
      }
      if (found) continue;
      x.next = c.head;
      c.head = id;
      if (++c.count > quota[label]) {
        ++quota[label];
        ++fixed;
        if (bound < fixed) bound = fixed;
      }
      if (x.request_id == none || asked[x.request_id].copies++) {
        const auto n = ++pressure[x.slot];
        if (bound < n) bound = n;
      }
    }
    return true;
  }

  bool undo(const frame& f) noexcept {
    if (!take(1+f.needs.size)) return false;
    for (size_t j=0; j<f.needs.size; ++j) {
      const auto id = f.needs.first+j;
      const auto& x = needs[id];
      auto& c = cells[f.label*slots+x.slot];
      if (c.head != id) continue; // already installed or a repeated demand
      c.head = x.next;
      --c.count;
      if (x.request_id == none || --asked[x.request_id].copies) --pressure[x.slot];
    }
    fixed -= quota[f.label]-f.old_quota;
    quota[f.label] = f.old_quota;
    bound = f.old_bound;
    return true;
  }

  bool search() noexcept {
    const auto floor = bound;
    size_t pos{};
    for (;;) {
      if (!take()) return false;
      if (pos == frames.size()) {
        if (bound < minimum) {
          minimum = bound;
          if (!take(pos)) return false;
          for (auto& f : frames) f.best = f.label;
          if (minimum == floor) break;
        }
      } else {
        auto& f = frames[pos];
        if (bound < minimum && f.cursor < (f.allowed.size ? f.allowed.size : labels)) {
          const auto l = f.allowed.size ? uint64_t(values[f.allowed.first+f.cursor]) : f.cursor;
          ++f.cursor;
          ++nodes;
          if (!assign(f,l)) return false;
          ++pos;
          continue;
        }
        f.cursor = 0;
      }
      if (!pos) break;
      if (!undo(frames[--pos])) return false;
    }
    while (pos) if (!undo(frames[--pos])) return false;
    for (auto& f : frames)
      if (f.best == none || !assign(f,f.best)) return false;
    return (bound == minimum && fixed <= minimum) || inconsistent();
  }

  bool allowed(span set, uint64_t label) noexcept {
    if (!set.size) return true;
    if (!take(set.size)) return false;
    for (size_t j=0; j<set.size; ++j) if (values[set.first+j] == label) return true;
    return inconsistent();
  }

  bool exposed(uint64_t l, uint64_t s, uint64_t x, const buffer<uint64_t>& offset) noexcept {
    if (l >= labels) return inconsistent();
    bool yes{};
    if (!installed(cells[l*slots+s],x,yes)) return false;
    if (yes) return true;
    for (size_t i=0; i<quota[l]; ++i) {
      if (!take()) return false;
      if (donors[(offset[l]+i)*slots+s] == x) return true;
    }
    return inconsistent();
  }

  uint64_t new_rights{}, placed{}, volume{}, before_volume{}, refine_nodes{}, refine_work{};
  uint64_t extra{none};

  bool sort_column(buffer<uint64_t>& column) noexcept {
    if (column.size() < 2) return true;
    for (auto k=column.size(); k; k >>= 1) if (!take(4*column.size())) return false;
    ogi::heap_sort_in_place(column.begin(),column.end(),[](auto a, auto b) { return a < b; });
    return true;
  }

  bool materialize(bool refined=false) noexcept {
    if (!refined) placed = minimum;
    buffer<uint64_t> column{memory};
    // All compulsory columns fit in their local blocks. Surplus rows may
    // have any label. Allocate them at label zero. Uncovered requests
    // have no label restrictions and independent columns, so each can
    // take the first remaining free cell in that column.
    const auto size = placed*slots; // placed <= number of target and request rows
    if (!take(3*labels + slots + placed + targets + requests + cells.size()) ||
        !take(size) || !take(size)) return false;
    buffer<uint64_t> offset{memory}, first{memory}, cursor{memory};
    if (!offset.resize(labels,err) || !first.resize(labels,err) || !cursor.resize(slots,err) ||
        !donor_labels.resize(placed,err) || !donors.reserve(size,err)) return false;
    for (size_t i=0; i<size; ++i) if (!donors.push(none,err)) return false;
    for (auto& f : first) f = none;
    for (size_t i=0; i<targets; ++i) {
      auto& f = first[frames[i].best];
      if (f == none) f = frames[i].needs.first;
    }
    quota[0] += placed-fixed;
    size_t next{};
    for (size_t l=0; l<labels; ++l) {
      offset[l] = next;
      for (size_t i=0; i<quota[l]; ++i) donor_labels[next++] = l;
      for (size_t s=0; s<slots; ++s) {
        const auto& c = cells[l*slots+s];
        auto remaining = c.count;
        if (remaining > quota[l]) return inconsistent();
        column.clear();
        for (auto k=c.head; k!=none; k=needs[k].next) {
          if (!take()) return false;
          const auto& x = needs[k];
          if (refined) {
            if (!column.push(x.value,err)) return false;
          } else donors[(offset[l]+--remaining)*slots+s] = x.value;
          ++new_rights;
          if (x.request_id != none) {
            auto& r = asked[x.request_id];
            if (r.witness == none) r.witness = l;
          }
        }
        if (refined) {
          if (!take(column.size()) || !sort_column(column)) return false;
          for (size_t j=0; j<column.size(); ++j)
            donors[(offset[l]+j)*slots+s] = column[j];
        }
      }
    }
    for (size_t j=targets; j<frames.size(); ++j) {
      const auto& f = frames[j];
      asked[needs[f.needs.first].request_id].witness = f.best;
    }
    for (auto& r : asked) {
      if (r.witness != none) continue;
      auto& row = cursor[r.slot];
      while (row < placed && donors[row*slots+r.slot] != none) {
        if (!take()) return false;
        ++row;
      }
      if (row == placed || r.allowed.size) return inconsistent();
      donors[row*slots+r.slot] = r.value;
      r.witness = donor_labels[row++];
      ++new_rights;
    }
    // Copy complementary choices from a requested traceback at this
    // label, falling back to the smallest installed choice. This adds
    // no further physical rights beyond the computed deficits.
    for (size_t row=0; row<placed; ++row) {
      const auto l = donor_labels[row];
      for (size_t s=0; s<slots; ++s) {
        auto& value = donors[row*slots+s];
        if (value == none)
          value = refined || first[l] == none ? values[cells[l*slots+s].installed.first]
                                   : needs[first[l]+s].value;
      }
    }
    // Verify every obligation against the actual vectors to be emitted,
    // independently of the search's linked lists and pressure counts.
    for (const auto& r : asked)
      if (!allowed(r.allowed,r.witness) || !exposed(r.witness,r.slot,r.value,offset)) return false;
    for (size_t i=0; i<targets; ++i) {
      const auto& f = frames[i];
      if (!allowed(f.allowed,f.best)) return false;
      for (size_t s=0; s<slots; ++s)
        if (!exposed(f.best,s,needs[f.needs.first+s].value,offset)) return false;
    }
    return take(64+targets+requests+labels+2*placed) && take(size);
  }

  // The number of labelled products is monotone as choices are added.
  // Count each physical label independently even if products overlap.
  bool overflow() noexcept {
    return fail(err,errc::resource_limit,spent,"volume_overflow");
  }

  bool measure(uint64_t& total, bool emitted) noexcept {
    if (!take(labels+cells.size()) || (emitted && !take(donors.size()))) return false;
    buffer<uint64_t> column{memory};
    total = 0;
    size_t offset{};
    for (size_t l=0; l<labels; ++l) {
      uint64_t product = 1;
      for (size_t s=0; s<slots; ++s) {
        const auto& c = cells[l*slots+s];
        uint64_t width = c.installed.size;
        if (!emitted) width += c.count;
        else {
          // Reprice from serialized choices independently of search state.
          column.clear();
          for (size_t i=0; i<quota[l]; ++i) {
            const auto v = donors[(offset+i)*slots+s];
            bool known{};
            if (!installed(c,v,known) || (!known && !column.push(v,err))) return false;
          }
          if (!sort_column(column) || !take(column.size())) return false;
          for (size_t j=0; j<column.size(); ++j)
            width += !j || column[j-1] != column[j];
        }
        if (!checked_mul(product,width,product)) return overflow();
      }
      if (!checked_add(total,product,total)) return overflow();
      offset += quota[l];
    }
    return true;
  }

  struct branch { uint64_t id{}, next{}, end{}; };

  uint64_t option_count(const frame& f) const noexcept {
    return f.allowed.size ? f.allowed.size : labels;
  }
  uint64_t option_label(const frame& f, uint64_t k) const noexcept {
    return f.allowed.size ? values[f.allowed.first+k] : k;
  }

  bool open(branch& b) noexcept {
    const auto& f = frames[b.id];
    b.next = 0;
    b.end = option_count(f);
    // If any eligible label already satisfies a demand, no extension
    // benefits from adding choices solely to witness it elsewhere.
    for (size_t j=0; j<b.end; ++j) {
      const auto l = option_label(f,j);
      bool covered = true;
      for (size_t k=0; k<f.needs.size; ++k) {
        const auto& x = needs[f.needs.first+k];
        const auto& c = cells[l*slots+x.slot];
        bool yes{};
        if (!installed(c,x.value,yes)) return false;
        for (auto i=c.head; !yes && i!=none; i=needs[i].next) {
          if (!take()) return false;
          yes = needs[i].value == x.value;
        }
        if (!yes) { covered = false; break; }
      }
      if (covered) { b.next = j; b.end = j+1; break; }
    }
    return true;
  }

  bool refine() noexcept {
    if (!measure(before_volume,true)) return false;
    volume = before_volume;
    quota[0] -= minimum-fixed; // remove the primary plan's surplus block
    for (size_t k=frames.size(); k; --k) if (!undo(frames[k-1])) return false;

    // Volume depends on where even an unrestricted request is placed.
    // Rebuild one frame per request and process longer demands first.
    const auto count = targets+requests;
    buffer<branch> order{memory};
    if (!take(3*count+needs.size()) || !order.resize(count,err) ||
        !frames.resize(count,err) || !needs.resize(targets*slots,err) ||
        !needs.reserve(targets*slots+requests,err)) return false;
    for (size_t i=0; i<requests; ++i) {
      const auto& r = asked[i];
      frames[targets+i] = {{needs.size(),1},r.allowed};
      if (!needs.push({r.slot,r.value,i},err)) return false;
    }
    for (size_t i=0; i<count; ++i) order[i].id = i;
    if (count > 1) {
      for (auto k=count; k; k >>= 1) if (!take(4*count)) return false;
      ogi::heap_sort_in_place(order.begin(),order.end(),[&](const branch& a, const branch& b) {
        const auto& x = frames[a.id];
        const auto& y = frames[b.id];
        if (x.needs.size != y.needs.size) return x.needs.size > y.needs.size;
        if (option_count(x) != option_count(y)) return option_count(x) < option_count(y);
        return a.id < b.id;
      });
    }
    const auto ceiling = minimum+extra;
    size_t pos{};
    bool entering = true;
    for (;;) {
      if (!take()) return false;
      if (entering) {
        ++refine_nodes;
        if (pos<count) order[pos].next = order[pos].end = 0;
        if (bound <= ceiling) {
          uint64_t current{};
          if (!measure(current,false)) return false;
          if (current < volume || (current == volume && bound < placed)) {
            if (pos == count) {
              if (bound != fixed || bound < minimum) return inconsistent();
              if (!take(count)) return false;
              for (auto& f : frames) f.best = f.label;
              volume = current;
              placed = fixed;
            } else if (!open(order[pos])) return false;
          }
        }
      }
      if (pos<count && order[pos].next < order[pos].end) {
        auto& b = order[pos++];
        auto& f = frames[b.id];
        if (!assign(f,option_label(f,b.next++))) return false;
        entering = true;
      } else {
        if (!pos) break;
        if (!undo(frames[order[--pos].id])) return false;
        entering = false;
      }
    }
    if (volume == before_volume) {
      // The first pass already used the minimum number of donors. Keep
      // its exact bytes and assignment witnesses on a volume tie.
      if (!take(placed)) return false;
      for (auto l : donor_labels) ++quota[l];
      return true;
    }
    for (auto& f : frames) if (!assign(f,f.best)) return false;
    if (fixed != placed || placed > ceiling) return inconsistent();
    if (!take(requests)) return false;
    for (auto& r : asked) r.witness = none;
    new_rights = 0;
    donors.clear();
    donor_labels.clear();
    uint64_t checked{};
    if (!materialize(true) || !measure(checked,true)) return false;
    return checked == volume || inconsistent();
  }

  void fields(io::json_writer& j) const noexcept {
    if (extra != none)
      j.field("placed",placed).field("volume",volume).field("before_volume",before_volume);
    j.field("minimum",minimum).field("new_rights",new_rights).key("assignments").array();
    for (size_t i=0; i<targets; ++i) j.number(frames[i].best);
    j.end().key("request_labels").array();
    for (const auto& r : asked) j.number(r.witness);
    j.end().key("counts").array();
    for (auto q : quota) j.number(q);
    j.end().key("donors").array();
    for (size_t i=0; i<placed; ++i) {
      j.array().number(donor_labels[i]);
      for (size_t s=0; s<slots; ++s) j.number(donors[i*slots+s]);
      j.end();
    }
    j.end();
  }
};

int emit(const solver& s, uint64_t mapped, bool exact) noexcept {
  uint8_t bytes[8192];
  io::buffered_fd_sink sink;
  if (sink.bind(io::standard_output,{bytes,sizeof(bytes)})) return 2;
  io::json_writer j{io::buffered_writer_sink(sink)};
  j.object().field("status",exact ? "exact" : "capped").field("work",s.spent)
   .field("peak_bytes",s.memory.peak()+mapped).field("search_nodes",s.nodes);
  if (s.extra != none)
    j.field("volume_extra",s.extra).field("refine_nodes",s.refine_nodes).field("refine_work",s.refine_work);
  if (exact) s.fields(j);
  else j.key("minimum").null().field("reason",s.err.message);
  if (!j.end().finish_line() || sink.flush()) return 2;
  return exact ? 0 : 3;
}

int message(int code, string_view msg) noexcept {
  const auto out = io::descriptor_sink(code ? io::standard_error : io::standard_output);
  return out.write(msg) && out.write("\n") && out.flush() ? code : 2;
}
} // namespace

int companions_main(int argc, char** argv) noexcept {
  if (argc == 3 && string_view{argv[2]} == "--help") return message(0,usage);
  options cap{};
  if (!cap.parse(argc,argv)) return message(2,usage);
  io::owned_readonly_file file;
  io::readonly_file_status status{};
  if (file.open_readonly(cap.path,true) || file.inspect(status) || !status.regular ||
      status.negative_size || !status.bytes)
    return message(2,"companions requires a nonempty regular file");
  const uint64_t bytes = cap.mib << 20;
  const auto charge = status.bytes <= bytes ? status.bytes : 0;
  memory_budget memory{bytes-charge};
  solver s{memory,cap.work};
  s.extra = cap.extra;
  if (!charge) {
    fail(s.err,errc::resource_limit,0,"input exceeds memory cap");
    return emit(s,0,false);
  }
  if (!s.take(3*charge)) return emit(s,0,false);
  if (file.map_readonly(charge)) return message(2,"cannot map companion input");
  decoder in{{reinterpret_cast<const char*>(file.view().data),file.view().size()}};
  const bool loaded = s.load(in);
  if (file.finish()) return message(2,"cannot close companion input");
  bool ok = loaded && s.search() && s.materialize();
  if (ok && cap.extra != none) {
    const auto start = s.spent;
    ok = s.refine();
    s.refine_work = s.spent-start;
  }
  if (!ok && s.err.code != errc::resource_limit)
    return message(2,s.err.code == errc::none ? "malformed companion input" : s.err.message);
  return emit(s,charge,ok);
}
} // namespace matsen::larch3
