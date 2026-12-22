#pragma once

#include "topology_family_partition_choices.hpp"
#include "topology_family_premise.hpp"
#include "topology_certify_intake.hpp"

namespace matsen::larch3::family_commands::partition_detail {

// Every row is conditional on the TWO specified supports attaining their
// distinct-string floors. They may overlap. Only the moved column must be
// absent from the recipient, preserving the multiplicity of each site.
struct exchanges {
  partition_search& engine;
  run& job{engine.job};
  topology_bound_input input{engine.input};
  topology_bound_meter& work{engine.work};
  error& err{engine.err};
  memory_budget& memory{engine.memory};
  evidence bank{engine};
  size_t n{bank.n}, words{bank.words};
  hash_text specification{};

  struct support {
    uint64_t sites[32]{};
    size_t width{}, begin{}, bridges{}, row_begin{}, rows{};
    projection family{};
    bool disconnected{};
  };
  struct candidate {
    size_t donor{}, receiver{}, column{}, single{}, upper{}, lower{};
  };
  struct trial {
    candidate query{};
    size_t before{}, options{}, raw{}, added{}, excluded{}, possible{}, contradiction{};
    uint64_t effort{};
  };
  struct label { size_t trial{}, id{}; };
  struct retained { size_t trial{}, block{}, index{}; bool kept{}; };
  static constexpr size_t limit = 128;
  size_t originals{}, enumerated{}, higher{}, lower{}, equal[2]{}, preferred{SIZE_MAX};
  uint64_t initial_work{}, scan_work{}, start{};
  buffer<support> blocks{memory, true};
  buffer<uint64_t> rows{memory, true}, grouping{memory, true};
  buffer<size_t> required{memory, true}, active{memory, true};
  buffer<candidate> singles{memory, true}, multiple{memory, true};
  buffer<trial> reports{memory, true};
  buffer<label> labels{memory, true};
  buffer<retained> retained_before{memory, true};
  candidate strict{};
  size_t agenda[4]{}, total{};
  bool conflict{};

  bool invalid(const char* reason) noexcept {
    return fail(err, errc::malformed, originals, reason);
  }

  bool insert(support block, size_t& id, bool original) noexcept {
    if (!work.take(blocks.size())) return false;
    for (size_t j = 0; j < blocks.size(); ++j) {
      auto& b = blocks[j];
      if (b.width != block.width) continue;
      if (!work.take(b.width)) return false;
      size_t k{};
      while (k < b.width && b.sites[k] == block.sites[k]) ++k;
      if (k == b.width) {
        id = j;
        return !original || invalid("duplicate pivot support");
      }
    }
    id = blocks.size();
    topology_counted_block basis{memory};
    if (!project_topology_components(input, block.sites, block.width, memory, work, basis, err)) return false;
    block.rows = basis.rows.size();
    if (original) {
      block.row_begin = rows.size();
      for (auto v : basis.rows) if (!bank.push(rows, v)) return false;
      for (auto v : basis.names_to_row) if (!bank.push(grouping, uint64_t(v))) return false;
      if (basis.names_to_row.size() != n + 1)
        return fail(err, errc::invalid_graph, id, "incomplete pivot grouping");
    }
    block.disconnected = basis.components != 1;
    if (!block.disconnected) {
      topology_block_split_index idx{memory};
      if (!append_topology_block_splits(id, block.width, basis, n, idx, memory, work, err)) return false;
      block.begin = bridge_ids.size();
      block.bridges = idx.splits.size();
      for (auto v : idx.splits) {
        size_t key{};
        if (!bank.intern(idx.masks.data() + v.side_offset, key) || !bank.push(bridge_ids, key)) return false;
      }
      evidence::small_graph graph{bank, basis};
      if (!graph.generate(block.family)) return false;
    }
    return bank.push(blocks, block);
  }
  buffer<size_t> bridge_ids{memory, true};

  bool load() noexcept {
    if (n < 2 || n > UINT32_MAX || !input.sites)
      return invalid("pivot plans require a positive alignment and at least two named tips");
    buffer<uint8_t> bytes{memory, true};
    if (!topology_receipt_detail::load_bytes(job.opts.pivot_blocks, bytes, work, err) ||
        !work.take(bytes.size())) return false;
    ogi::sha256_digest hash{};
    if (!ogi::sha256({bytes.data(), bytes.size()}, hash))
      return fail(err, errc::overflow, 0, "pivot input hash failed");
    format_hash(hash, specification);
    const string_view columns{"kind\tvalue\n"};
    string_view text{bytes.empty() ? "" : reinterpret_cast<const char*>(bytes.data()), bytes.size()};
    if (!text.starts_with(columns)) return invalid("expected kind and value pivot columns");
    text = text.substr(columns.size());
    premise::tables reader{job, n, words, {}, {}, {}, {}};
    while (!text.empty()) {
      string_view f[2]{};
      if (!reader.row(text, f)) return false;
      if (f[0] == "tight") {
        support b{};
        auto rest = f[1];
        for (;;) {
          const auto comma = rest.find(',');
          uint64_t x{};
          if (b.width == 32 || !premise::number(rest.substr(0, comma), x) ||
              !x || x > input.sites || (b.width && x <= b.sites[b.width-1]))
            return invalid("expected one to 32 increasing pivot sites in range");
          b.sites[b.width++] = x;
          if (comma == string_view::npos) break;
          rest = rest.substr(comma + 1);
        }
        size_t id{};
        if (!insert(b, id, true)) return false;
        ++originals;
      } else {
        const auto ban = f[0] == "forbid";
        if (!ban && f[0] != "require") return invalid("unknown pivot premise");
        reader.scratch.clear();
        size_t id{};
        if (!reader.mask(f[1], reader.scratch) || !bank.intern(reader.scratch.data(), id)) return false;
        auto& cut = bank.cuts[id];
        if (cut.seen) return invalid("duplicate or contradictory pivot clade");
        cut.seen = ban ? 2 : 1;
        if (!ban && !bank.push(required, id)) return false;
      }
    }
    if (originals < 2) return invalid("expected at least two tight pivot supports");
    for (size_t i = 0; i < required.size(); ++i)
      for (size_t j = 0; j < i; ++j) {
        bool ok{};
        if (!bank.compatible(required[i], bank.mask(required[j]), ok)) return false;
        if (!ok) return invalid("crossing required pivot clades");
      }
    return true;
  }

  // A donor supplies a price ceiling. A receiver supplies a price floor.
  // Compute both from the old row indices. Reproject retained exchanges
  // from the literal input independently before using any consequences.
  bool scan() noexcept {
    buffer<uint8_t> state{memory, true}, seen{memory, true};
    if (!work.take(2*n + 2) || !state.resize(n+1, err) || !seen.resize(n+1, err)) return false;
    for (size_t a = 0; a < originals; ++a) {
      const auto& d = blocks[a];
      if (d.width < 2) continue;
      for (size_t j = 0; j < d.width; ++j) {
        const auto site = d.sites[j];
        const auto& col = input.columns[site-1];
        if (!work.take(state.size() + col.size)) return false;
        for (auto& x : state) x = col.reference_mask;
        unsigned palette = col.reference_mask;
        for (size_t k = 0; k < col.size; ++k) {
          const auto dev = col.deviations[k];
          state[dev.leaf] = dev.mask;
          palette |= dev.mask;
        }
        const auto single = size_t(__builtin_popcount(palette))-1;
        const auto keep = ~(uint64_t{3} << (2*j));
        size_t up{};
        for (size_t k = 0; k < d.rows; ++k) {
          if (!work.take(k+1)) return false;
          for (size_t i = 0; i < k; ++i)
            if (!((rows[d.row_begin+i] ^ rows[d.row_begin+k]) & keep)) {
              ++up;
              break;
            }
        }
        for (size_t b = 0; b < originals; ++b) {
          const auto& r = blocks[b];
          if (!work.take(1+r.width)) return false;
          if (b == a || r.width == 32) continue;
          size_t i{};
          while (i < r.width && r.sites[i] != site) ++i;
          if (i < r.width) continue;
          ++enumerated;
          if (!work.take(n+1 + 2*r.rows)) return false;
          for (i = 0; i < r.rows; ++i) seen[i] = 0;
          for (i = 0; i <= n; ++i) seen[grouping[b*(n+1)+i]] |= state[i];
          size_t down{};
          for (i = 0; i < r.rows; ++i) down += size_t(__builtin_popcount(seen[i]))-1;
          const candidate ask{a,b,size_t(site),single,up,down};
          if (up > down) {
            ++lower;
          } else if (up < down) {
            if (!higher++) strict = ask;
          } else {
            const size_t band = up > single;
            const auto idx = ++equal[band];
            auto& pool = band ? multiple : singles;
            if (idx <= limit) {
              if (!bank.push(pool, ask)) return false;
            } else {
              const auto k = size_t(partition_search::mix(idx + 1000000007ULL*band) % idx);
              if (k < limit) pool[k] = ask;
            }
          }
        }
      }
    }
    return true;
  }

  bool force(size_t key) noexcept {
    auto& cut = bank.cuts[key];
    if (cut.forced || conflict) return true;
    if (cut.seen == 2) conflict = true;
    for (size_t id : active) {
      bool ok{};
      if (!bank.compatible(key, bank.mask(id), ok)) return false;
      if (!ok) { conflict = true; break; }
    }
    if (!conflict) {
      if (!bank.push(active, key)) return false;
      cut.forced = true;
    }
    return true;
  }

  bool attach(size_t id) noexcept {
    for (size_t k=0;k<total;++k) if (agenda[k] == id) return true;
    agenda[total++] = id;
    const auto& b = blocks[id];
    if (b.disconnected) conflict = true;
    for (size_t i=0;i<b.bridges;++i)
      if (!work.take() || !force(bridge_ids[b.begin+i])) return false;
    if (!work.take(b.family.count)) return false;
    for (size_t i=0;i<b.family.count;++i) bank.options[b.family.begin+i].live = true;
    return true;
  }

  bool closure() noexcept {
    size_t choices{};
    for (size_t i=0;i<total;++i) choices += blocks[agenda[i]].family.count;
    bool again = true;
    while (again && !conflict) {
      again = false;
      for (size_t i=0;i<total;++i) {
        const auto& b = blocks[agenda[i]].family;
        if (!work.take(b.count+1)) return false;
        if (!b.count) continue;
        size_t first = SIZE_MAX;
        for (size_t j=b.begin;j<b.begin+b.count;++j) {
          auto& x = bank.options[j];
          if (!x.live) continue;
          bool ok = true;
          for (size_t h=0;ok && h<x.count;++h) {
            const auto id = x.cuts[h];
            if (bank.cuts[id].forced) continue;
            if (bank.cuts[id].seen == 2) ok = false;
            for (size_t k=0;ok && k<active.size();++k)
              if (!bank.compatible(id, bank.mask(active[k]), ok)) return false;
          }
          if (choices <= 128) {
            for (size_t h=0;ok && h<total;++h) {
              const auto& other = blocks[agenda[h]].family;
              if (h != i && other.count && !bank.support(x, other, ok)) return false;
            }
          }
          if (ok) first = j;
          else { x.live = false; again = true; }
        }
        if (first == SIZE_MAX) { conflict = true; return true; }
        const auto& sample = bank.options[first];
        for (size_t j=0;j<sample.count;++j) {
          const auto id = sample.cuts[j];
          if (bank.cuts[id].forced) continue;
          bool common = true;
          for (size_t k=b.begin;common && k<b.begin+b.count;++k) {
            const auto& option = bank.options[k];
            if (!work.take(option.count+1)) return false;
            if (!option.live) continue;
            common = false;
            for (size_t t=0;t<option.count;++t) common |= option.cuts[t] == id;
          }
          if (common) {
            if (!force(id)) return false;
            again = true;
          }
        }
      }
    }
    return true;
  }

  bool evaluate(const candidate& ask) noexcept {
    const auto clock = work.used;
    const auto id = reports.size();
    trial row{ask};
    if (!work.take(active.size() + required.size())) return false;
    for (auto k : active) bank.cuts[k].forced = false;
    active.clear();
    total = 0;
    conflict = false;
    for (auto k : required) {
      bank.cuts[k].forced = true;
      if (!bank.push(active, k)) return false;
    }
    if (!attach(ask.donor) || !attach(ask.receiver) || !closure()) return false;
    const auto begin = retained_before.size();
    if (conflict) row.contradiction = 1;
    else if (ask.lower > ask.upper) row.contradiction = 2;
    else {
      row.before = active.size();
      for (size_t i=0;i<total;++i) {
        const auto& b = blocks[agenda[i]].family;
        if (!work.take(b.count)) return false;
        for (size_t j=0;j<b.count;++j) {
          if (!bank.options[b.begin+j].live) continue;
          if (!bank.push(retained_before, {id, agenda[i], j})) return false;
          ++row.options;
        }
      }
      support a{}, b{};
      const auto donor = blocks[ask.donor], receiver = blocks[ask.receiver];
      for (size_t i=0;i<donor.width;++i)
        if (donor.sites[i] != ask.column) a.sites[a.width++] = donor.sites[i];
      for (size_t i=0;i<receiver.width;++i) {
        const auto x = receiver.sites[i];
        if (x > ask.column && b.width == i) b.sites[b.width++] = ask.column;
        b.sites[b.width++] = x;
      }
      if (b.width == receiver.width) b.sites[b.width++] = ask.column;
      size_t x{}, y{};
      if (!insert(a, x, false) || !insert(b, y, false)) return false;
      if (donor.rows != blocks[x].rows + ask.upper || blocks[y].rows != receiver.rows + ask.lower)
        return fail(err, errc::invalid_graph, id, "inconsistent pivot prices");
      row.raw = blocks[x].bridges + blocks[y].bridges;
      if (!attach(x) || !attach(y)) return false;
      row.possible = active.size() - row.before;
      if (!closure()) return false;
      if (conflict) row.contradiction = 3;
      else {
        row.added = active.size() - row.before;
        for (size_t i=row.before;i<active.size();++i)
          if (!bank.push(labels, {id, active[i]})) return false;
      }
      if (!work.take(row.options)) return false;
      for (size_t i=begin;i<retained_before.size();++i) {
        auto& e = retained_before[i];
        e.kept = !conflict && bank.options[blocks[e.block].family.begin+e.index].live;
        row.excluded += !e.kept;
      }
    }
    row.effort = work.used - clock;
    if (row.contradiction != 1) {
      // Prefer a new contradiction, then incremental forced clades, then
      // excluded alternatives of the OLD supports. Do not rank the raw
      // size of a newly built list or the number of its internal ties.
      const auto better = [&](const trial& other) noexcept {
        if (bool(row.contradiction) != bool(other.contradiction)) return bool(row.contradiction);
        if (row.added != other.added) return row.added > other.added;
        if (row.excluded != other.excluded) return row.excluded > other.excluded;
        return false;
      };
      if (preferred == SIZE_MAX || better(reports[preferred])) preferred = id;
    }
    return bank.push(reports, row);
  }

  bool run_panel() noexcept {
    start = work.used;
    if (!load()) return false;
    initial_work = work.used - start;
    if (!scan()) return false;
    scan_work = work.used - start - initial_work;
    if (higher && !evaluate(strict)) return false;
    for (size_t j=0;j<limit;++j) {
      if (j < singles.size() && !evaluate(singles[j])) return false;
      if (j < multiple.size() && !evaluate(multiple[j])) return false;
    }
    return true;
  }

  bool write(const buffer<uint64_t>& tips) noexcept {
    if (!job.artifact("/pivot-scan.tsv", [&](byte_sink s) noexcept {
          if (!s.write("trial\tdonor\treceiver\tsite\tsingle\tupper\tlower\tprior_cuts\tprior_options\traw_bridges\t"
                       "extra_bridges\tadded\texcluded\tcontradiction\twork\n")) return false;
          size_t i{};
          for (const auto& row : reports) {
            const auto v = row.query;
            const size_t values[]{v.donor,v.receiver,v.column,v.single,v.upper,v.lower,row.before,
                                  row.options,row.raw,row.possible,row.added,row.excluded,row.contradiction};
            if (!work.take() || !write_uint(s,i++)) return false;
            for (auto x : values)
              if (!s.write("\t") || !write_uint(s,x)) return false;
            if (!s.write("\t") || !write_uint(s,row.effort) || !s.write("\n")) return false;
          }
          return s.flush();
        })) return false;

    if (!job.artifact("/pivot-cuts.tsv", [&](byte_sink s) noexcept {
          if (!s.write("trial\tmask\n")) return false;
          for (auto row : labels)
            if (!work.take(words+1) || !write_uint(s,row.trial) || !s.write("\t") ||
                !write_mask(s,bank.mask(row.id),words) || !s.write("\n")) return false;
          return s.flush();
        })) return false;

    if (!job.artifact("/pivot-options.tsv", [&](byte_sink s) noexcept {
          if (!s.write("trial\tblock\toption\tkept\tclades\n")) return false;
          for (auto row : retained_before) {
            const auto& x = bank.options[blocks[row.block].family.begin+row.index];
            if (!work.take(1+words*x.count) || !write_uint(s,row.trial) || !s.write("\t") ||
                !write_uint(s,row.block) || !s.write("\t") || !write_uint(s,row.index) ||
                !s.write(row.kept ? "\t1\t" : "\t0\t")) return false;
            if (!x.count && !s.write("-")) return false;
            for (size_t k=0;k<x.count;++k)
              if ((k && !s.write(",")) || !write_mask(s,bank.mask(x.cuts[k]),words)) return false;
            if (!s.write("\n")) return false;
          }
          return s.flush();
        })) return false;

    return job.artifact("/RESULT.json", [&](byte_sink sink) noexcept {
      json_writer j{sink};
      hash_text ref{}, obs{};
      format_hash(header.reference_sha256, ref);
      format_hash(header.observations_sha256, obs);
      j.object().field("schema","larch3.pivot-blocks.v1")
          .field("scope","pairwise_tight_supports_with_supplied_signs")
          .field("conditional",true).field("global_coverage",false).field("complete",true)
          .field("source_sha256",job.pin).field("specification_sha256",specification)
          .field("reference_sha256",ref).field("observations_sha256",obs)
          .field("sites",input.sites).field("leaves",n).field("supports",originals)
          .field("projections",blocks.size()).field("admission_work",initial_work).field("scan_work",scan_work)
          .field("exchanges",enumerated).field("looser",lower).field("strict",higher)
          .field("equal",equal[0]+equal[1]).field("above_singleton",equal[1])
          .field("per_stratum",limit).field("trials",reports.size());
      if (preferred != SIZE_MAX) j.field("preferred_trial",preferred);
      return job.ranks(j,tips) && j.end().finish_line();
    });
  }
  topology_bound_report header{};
};

}  // namespace matsen::larch3::family_commands::partition_detail

namespace matsen::larch3::family_commands {
bool run::pivot_blocks() noexcept {
  buffer<uint64_t> tips{memory,true};
  buffer<topology_bound_column> columns{memory,true};
  buffer<topology_bound_deviation> entries{memory,true};
  topology_bound_report header{};
  uint64_t deviations{};
  if (!topology_intake::collect_leaves(source,false,tips,work,err) ||
      !topology_intake::check_routes(source,memory,work,nullptr,nullptr,err) ||
      !topology_intake::census(source,tips,columns,deviations,memory,work,header,err) ||
      !topology_intake::gather_columns(source,tips,columns,deviations,memory,entries,work,err))
    return false;
  const topology_bound_input input{columns.data(),columns.size(),tips.size()};
  partition_detail::partition_search storage{*this,input};
  partition_detail::exchanges panel{storage};
  panel.header = header;
  return panel.run_panel() && panel.write(tips);
}
}  // namespace matsen::larch3::family_commands
