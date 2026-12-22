// Named menus are untrusted split proposals. State prices, multiplicities
// and alleged source scores give no authority to this independent chart.
struct menu_expansion {
  expansion_pool& p;
  run& job{p.job};
  memory_budget& memory{job.memory};
  topology_bound_meter& work{job.work};
  error& err{job.err};
  size_t files{};
  uint64_t parsed{}, link_count{};
  hash_text initial_pin{}, final_pin{};

  struct scanner {
    menu_expansion& owner;
    const uint8_t* at;
    const uint8_t* end;

    bool take(unsigned char x) noexcept {
      if (at == end || *at != x) return false;
      ++at;
      return true;
    }
    bool header(string_view text) noexcept {
      if (text.size() > size_t(end - at)) return false;
      for (size_t i = 0; i < text.size(); ++i)
        if (at[i] != uint8_t(text[i])) return false;
      at += text.size();
      return true;
    }
    bool number(size_t& x) noexcept {
      if (at == end || *at < '0' || *at > '9') return false;
      x = 0;
      do {
        const auto digit = unsigned(*at++ - '0');
        if (x > (SIZE_MAX - digit) / 10) return false;
        x = x * 10 + digit;
      } while (at != end && *at >= '0' && *at <= '9');
      return true;
    }
    bool mask(size_t& id) noexcept {
      auto& p = owner.p;
      const auto begin = at;
      while (at != end && *at != '\t' && *at != '\n') ++at;
      const auto digits = size_t(at - begin);
      if (!digits || digits > (p.n + 3) / 4 || *begin == '0' || !owner.work.take(p.words)) return false;
      for (auto& x : p.tmp) x = 0;
      for (size_t k = 0; k < digits; ++k) {
        const auto c = at[-1 - static_cast<ptrdiff_t>(k)];
        unsigned d{};
        if (c >= '0' && c <= '9') d = c - '0';
        else if (c >= 'a' && c <= 'f') d = c - 'a' + 10;
        else return false;
        p.tmp[k / 16] |= uint64_t(d) << (4 * (k % 16));
      }
      if ((p.n % 64) && (p.tmp[p.words - 1] >> (p.n % 64))) return false;
      return p.label(id);
    }
  };

  bool partition(size_t parent, size_t x, size_t y) noexcept {
    if (!work.take(p.words)) return false;
    for (size_t w = 0; w < p.words; ++w) {
      const auto a = p.mask(x)[w], b = p.mask(y)[w];
      if ((a & b) || (a | b) != p.mask(parent)[w]) return false;
    }
    return true;
  }

  bool grammar(scanner& in) noexcept {
    buffer<size_t> labels{memory, true}, seen{memory, true};
    size_t previous = nil;
    while (in.at != in.end) {
      size_t id{}, parent{};
      if (!work.take(p.words) || !in.number(id) || id != labels.size() || !in.take('\t') ||
          !in.mask(parent) || !in.take('\t') || in.at == in.end || *in.at < '1' || *in.at > '9')
        return false;
      // The count can have arbitrary precision. Deliberately discard it.
      while (in.at != in.end && *in.at >= '0' && *in.at <= '9') ++in.at;
      if (!in.take('\t')) return false;
      if (parent != previous) {
        if (previous != nil && p.compare(previous, parent) >= 0) return false;
        previous = parent;
        // The parent and smaller named child determine the sibling.
        // Deduplicate millions of state transitions before insertion.
        while (seen.size() < p.clades.size()) if (!p.push(seen, nil)) return false;
        for (auto k = p.clades[parent].head; k != nil; k = p.splits[k].next) {
          if (!work.take()) return false;
          seen[p.splits[k].a] = parent;
        }
      }
      if (in.take('-')) {
        if (parent >= p.n) return false;
      } else {
        do {
          size_t i{}, j{};
          if (!in.number(i) || !in.take('/') || !in.number(j) || i >= j || j >= id ||
              !partition(parent, labels[i], labels[j])) return false;
          ++link_count;
          const auto a = labels[i], b = labels[j];
          if (seen[a] != parent) {
            if (!p.insert(parent, a, b)) return false;
            seen[a] = parent;
          }
        } while (in.take(','));
      }
      if (!in.take('\n') || !p.push(labels, parent)) return false;
      ++parsed;
    }
    if (previous == nil || !work.take(p.words)) return false;
    size_t tips{};
    for (size_t w = 0; w < p.words; ++w) tips += __builtin_popcountll(p.mask(previous)[w]);
    if (tips != p.n) return false;
    p.root = previous;
    return true;
  }

  bool supplement(scanner& in) noexcept {
    if (p.root == nil || in.at == in.end) return false;
    while (in.at != in.end) {
      size_t m{}, a{}, b{};
      if (!in.mask(m) || !in.take('\t') || !in.mask(a) || !in.take('\t') ||
          !in.mask(b) || !in.take('\n') || !partition(m, a, b) || !p.insert(m, a, b)) return false;
      ++link_count;
    }
    return true;
  }

  struct checkpoint {
    stats panel{};
    restricted_menu::counters updates{};
  };
  buffer<checkpoint> history{memory, true};

  bool stage(price_chart& chart, size_t previous) noexcept {
    checkpoint point{};
    auto& current = point.panel;
    auto& changes = point.updates;
    const auto start = work.used;
    if (history.empty()) {
      if (!chart.solve(current)) return false;
      changes.repriced = p.parents;
    } else {
      if (!chart.update(previous, current, changes)) return false;
      const auto& prior = history[history.size() - 1].panel;
      if (current.score > prior.score) return p.invalid("updated menu lost a feasible score");
      if (current.score == prior.score) {
        int comparison{};
        if (!p.math.compare(current.count, prior.count, comparison)) return false;
        if (comparison < 0) return p.invalid("updated menu lost accepting trees");
      }
    }
    current.added = p.splits.size() - previous;
    changes.work = work.used - start;
    return p.push(history, point);
  }

  bool changes(byte_sink out) noexcept {
    if (!out.write("menu\tadded\tinner_changed\touter_changed\tdirect\texterior_only\trepriced"
                   "\tstable\treused\tjoins\twork\tscore\tnamed_count\tstates\trules\n")) return false;
    size_t i{};
    for (const auto& entry : history) {
      auto& c = entry.updates;
      auto& s = entry.panel;
      p.digits.clear();
      const auto number = [&](uint64_t x) noexcept { return out.write("\t") && write_uint(out, x); };
      if (!work.take() || !p.math.decimal(s.count, p.digits) || !write_uint(out, ++i) || !number(s.added) ||
          !number(c.inner) || !number(c.outer) || !number(c.direct) || !number(c.outside_only) ||
          !number(c.repriced) || !number(c.stable) || !number(s.parents - c.repriced) ||
          !number(s.joins) || !number(c.work) || !number(s.score) || !out.write("\t") ||
          !out.write({p.digits.data(), p.digits.size()}) || !number(s.states) || !number(s.rules) ||
          !out.write("\n")) return false;
    }
    return out.flush();
  }

  bool load(byte_sink out, price_chart* chart = nullptr) noexcept {
    buffer<uint8_t> list{memory, true};
    if (!topology_receipt_detail::load_bytes(job.opts.menus, list, work, err) ||
        !work.take(list.size()) || !out.write("menu\ttype\tsha256\trows\tlinks\tadded\n")) return false;
    for (size_t i = 0; i < list.size();) {
      path file{};
      size_t length{};
      while (i < list.size() && list[i] != '\n') {
        if (length + 1 >= sizeof(file) || !list[i] || list[i] == '\r') return p.invalid("invalid menu path");
        file[length++] = char(list[i++]);
      }
      if (i < list.size()) ++i;
      if (!length) return p.invalid("empty menu path");
      const auto before = p.splits.size(), rows = parsed, count = link_count;
      buffer<uint8_t> raw{memory, true};
      ogi::sha256_digest hash{};
      hash_text pin{};
      if (!topology_receipt_detail::load_bytes(file, raw, work, err) || !work.take(raw.size()) ||
          !ogi::sha256({raw.data(), raw.size()}, hash) || !work.take(raw.size())) return false;
      format_hash(hash, pin);
      scanner input{*this, raw.data(), raw.data() + raw.size()};
      const bool full = input.header("state\tmask\tnamed_count\tchildren\n");
      if (!(full ? grammar(input) : input.header("parent\tleft\tright\n") && supplement(input)))
        return err.code != errc::none || work.stop != topology_bound_stop::none ? false :
               p.invalid("malformed named split menu");
      if (!write_uint(out, ++files) || !out.write(full ? "\tgrammar\t" : "\tsplits\t") ||
          !out.write(pin) || !out.write("\t") || !write_uint(out, parsed - rows) ||
          !out.write("\t") || !write_uint(out, link_count - count) || !out.write("\t") ||
          !write_uint(out, p.splits.size() - before) || !out.write("\n")) return false;
      if (chart) {
        raw = buffer<uint8_t>{};
        if (!stage(*chart, before)) return false;
      }
    }
    return (p.root != nil || p.invalid("empty named menu")) && out.flush();
  }

  bool line(byte_sink out, size_t step, const stats& s) noexcept {
    const auto number = [&](uint64_t x) noexcept { return out.write("\t") && write_uint(out, x); };
    p.digits.clear();
    return p.math.decimal(s.count, p.digits) && write_uint(out, step) && number(s.parents) &&
           number(s.splits) && number(s.joins) && number(s.peak) && number(s.dominated) &&
           number(s.score) && out.write("\t") && out.write({p.digits.data(), p.digits.size()}) &&
           number(s.states) && number(s.rules) && number(s.roots) && number(s.oriented) &&
           number(s.tested) && number(s.accepted) && number(s.added) && out.write("\n");
  }

  bool summary(byte_sink out, const stats& s, size_t iterations) noexcept {
    p.digits.clear();
    if (!p.math.decimal(s.count, p.digits)) return false;
    json_writer j{out};
    j.object().field("schema", job.opts.compact ? "larch3.restricted-menu-repricing.v1" : "larch3.named-menu-repricing.v1")
        .field("scope", "unrestricted_recombination_over_supplied_named_splits")
        .field("global_coverage", false)
        .field("complete", true)
        .field("source_sha256", job.pin)
        .field("reference_sha256", p.reference)
        .field("observations_sha256", p.obs)
        .field("leaves", p.n)
        .field("active_sites", p.active)
        .field("menus", files)
        .field("second", job.opts.second)
        .field("iteration_limit", job.opts.iterations)
        .field("iterations", iterations)
        .field("score", s.score)
        .field("witness", job.opts.compact ? "restricted.pb" : iterations == 1 ? "repriced.pb" : "closure.pb")
        .field("witness_sha256", iterations == 1 ? initial_pin : final_pin)
        .key("named_count").string({p.digits.data(), p.digits.size()});
    if (job.opts.update_menu) j.field("update_menu", true);
    return job.ranks(j, p.tips) && j.end().finish_line();
  }

  // Every accepting state gets one actual exterior, obtained by descending
  // an accepting root and joining the sibling at each step. The parent
  // response suffices: the inside tree below it may be freely replaced.
  bool acquire(price_chart& chart, size_t step, uint64_t score,
               byte_sink out, stats& next, uint64_t& predicted) noexcept {
    struct context {
      size_t begin{}, count{};
      uint64_t price{};
      bool assigned{};
    };
    buffer<context> outside{memory, true};
    buffer<uint64_t> sets{memory, true}, child{memory, true};
    buffer<size_t> candidates{memory, true}, rule_ids{memory, true};
    const auto count = chart.order.size();
    uint64_t extent{};
    if (!checked_mul(count, p.width, extent)) return p.invalid("exterior response overflow");
    if (!p.resize(sets, extent) || !p.resize(outside, count) || !p.resize(child, p.width)) return false;
    const auto vector = [&](size_t i) noexcept { return sets.data() + p.width * i; };
    const auto& rows = chart.rows;
    const auto& links = chart.links;
    for (size_t t = count; t--;) {
      const auto i = chart.order[t];
      const auto& parent = rows[i];
      auto& c = outside[t];
      if (!work.take()) return false;
      if (parent.label == p.root) {
        if (!work.take(p.width)) return false;
        for (size_t w = 0; w < p.width; ++w) vector(t)[w] = p.tip(p.n)[w];
        c.assigned = true;
      }
      if (!c.assigned) return p.invalid("unreachable menu state");
      uint64_t value{};
      if (!p.fitch(chart.profile(i), vector(t), nullptr, parent.cost, c.price, value)) return false;
      if (value != score) return p.invalid("inconsistent menu exterior");
      if (parent.head == nil) continue;
      c.begin = rule_ids.size();
      const auto first = links[parent.head];
      if ((rows[first.a].head != nil || rows[first.b].head != nil) && !p.push(candidates, t))
        return false;
      const auto assign = [&](size_t x, size_t y) noexcept {
        const auto rank = rows[x].serial;
        auto& dst = outside[rank];
        if (dst.assigned) return true;
        dst.assigned = true;
        return p.fitch(vector(t), chart.profile(y), vector(rank), c.price, rows[y].cost, dst.price);
      };
      for (size_t k = parent.head; k != nil; k = links[k].next) {
        const auto r = links[k];
        if (!p.push(rule_ids, k) || !assign(r.a, r.b) || !assign(r.b, r.a)) return false;
        ++c.count;
      }
    }

    predicted = score;
    if (candidates.empty()) return true;
    const auto before = p.splits.size();
    const uint64_t limit = job.opts.second ? job.opts.second : 65536;
    uint64_t state = 0x618f7fa18ca02241ULL ^ step;
    const auto pick = [&](size_t n) noexcept {
      uint64_t z = state += 0x9e3779b97f4a7c15ULL;
      z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
      z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
      z ^= z >> 31;
      return size_t((__uint128_t(z) * n) >> 64);
    };
    const auto select = [&](size_t t) noexcept {
      const auto& c = outside[t];
      return links[rule_ids[c.begin + pick(c.count)]];
    };
    // Two-stage sampling prevents a few very wide states from consuming
    // the whole budget. Every attempt is charged, including repeated draws.
    for (uint64_t j = 0; j < limit; ++j) {
      if (!work.take(5)) return false;
      ++next.oriented;
      const size_t t = candidates[pick(candidates.size())];
      const auto i = chart.order[t];
      const auto r = select(t);
      const bool left = rows[r.b].head == nil || (rows[r.a].head != nil && pick(2));
      const size_t d = left ? r.a : r.b, s = left ? r.b : r.a;
      const auto inner = select(rows[d].serial);
      const bool first = pick(2);
      const size_t x = first ? inner.a : inner.b, y = first ? inner.b : inner.a;
      uint64_t cost{}, total{};
      if (!p.fitch(chart.profile(x), chart.profile(s), child.data(), rows[x].cost, rows[s].cost, cost) ||
          !p.fitch(child.data(), chart.profile(y), chart.tmp.data(), cost, rows[y].cost, total) ||
          !work.take(p.width)) return false;
      // A gain in any exterior needs either a cheaper subtree or an
      // additional supported base at some site. This is a steering rule
      // only. Other moves could still be useful in future combinations.
      const auto& old = rows[i];
      uint64_t extra{};
      for (size_t w = 0; w < p.width; ++w)
        extra += __builtin_popcountll(low ^ p.empty(chart.tmp[w] & ~chart.profile(i)[w]));
      if (total >= old.cost && total - old.cost >= extra) continue;
      ++next.tested;
      uint64_t actual{};
      if (!p.fitch(chart.tmp.data(), vector(t), nullptr, total, outside[t].price, actual)) return false;
      if (actual > score && actual - score > 1) continue;
      ++next.accepted;
      const auto start = p.splits.size();
      size_t z{};
      if (!p.unite(rows[x].label, rows[s].label, z) || !p.insert(z, rows[x].label, rows[s].label) ||
          !p.insert(old.label, z, rows[y].label)) return false;
      if (actual < predicted) predicted = actual;
      if (start == p.splits.size()) continue;
      const auto number = [&](uint64_t v) noexcept { return out.write("\t") && write_uint(out, v); };
      const auto label = [&](size_t r) noexcept {
        return work.take(p.words) && out.write("\t") && write_mask(out, p.mask(rows[r].label), p.words);
      };
      if (!write_uint(out, step) || !number(j + 1) || !number(t) || !number(rows[d].serial) ||
          !number(rows[x].serial) || !number(rows[y].serial) || !number(rows[s].serial) ||
          !label(i) || !label(x) || !label(y) || !label(s) ||
          !number(old.cost) || !number(total) || !number(extra) || !number(actual) ||
          !number(p.splits.size() - start) || !out.write("\n")) return false;
    }
    next.added = p.splits.size() - before;
    return true;
  }

  bool incremental() noexcept {
    price_chart chart{p};
    if (!p.prepare() ||
        !job.artifact("/menu-inputs.tsv", [&](byte_sink out) noexcept { return load(out, &chart); }) ||
        !job.artifact("/menu-updates.tsv", [&](byte_sink out) noexcept { return changes(out); })) return false;
    const auto& last = history[history.size() - 1].panel;
    return chart.save("/restricted.tsv") && chart.materialize("/restricted.pb", last, initial_pin) &&
           job.artifact("/batches.tsv", [&](byte_sink out) noexcept {
             return out.write("iteration\tparents\tsplits\tjoins\tpeak\tdominated\tbest\toptimum\tlive_states"
                              "\tlive_rules\troots\toriented\ttested\tadmitted\tadded\n") &&
                    line(out, 1, last) && out.flush();
           }) &&
           job.artifact("/RESULT.json", [&](byte_sink out) noexcept { return summary(out, last, 1); });
  }

  bool execute() noexcept {
    if (job.opts.update_menu) return incremental();
    if (!p.prepare() || !job.artifact("/menu-inputs.tsv", [&](byte_sink out) noexcept {
          return load(out);
        })) return false;
    buffer<stats> panels{memory, true};
    const auto run_panels = [&](byte_sink receipt) noexcept {
      if (job.opts.iterations > 1 &&
          !receipt.write("iteration\tprobe\tparent_state\tchild_state\tx_state\ty_state\tsibling_state"
                         "\tparent\tx\ty\tsibling\tbefore\tafter\textra\tquoted\tadded\n")) return false;
      if (!p.resize(panels, job.opts.iterations)) return false;
      uint64_t predicted = UINT64_MAX;
      for (size_t k = 0; k < panels.size(); ++k) {
        price_chart chart{p};
        auto& s = panels[k];
        if (!chart.solve(s)) return false;
        if (s.score > predicted) return p.invalid("menu search lost a feasible proposal");
        if (k && s.score == panels[k - 1].score) {
          int diff{};
          if (!p.math.compare(s.count, panels[k - 1].count, diff)) return false;
          if (diff < 0) return p.invalid("menu search lost accepting trees");
        }
        if (!k && (!chart.save(job.opts.compact ? "/restricted.tsv" : "/repriced.tsv") ||
                   !chart.materialize(job.opts.compact ? "/restricted.pb" : "/repriced.pb", s, initial_pin))) return false;
        if (k + 1 == panels.size()) {
          if (k && (!chart.save("/closure.tsv") ||
                    !chart.materialize("/closure.pb", s, final_pin))) return false;
        } else if (!acquire(chart, k + 2, s.score, receipt, panels[k + 1], predicted)) return false;
      }
      return job.opts.iterations == 1 || receipt.flush();
    };
    if (job.opts.iterations > 1) {
      if (!job.artifact("/acquired.tsv", run_panels)) return false;
    } else if (!run_panels({})) return false;
    return job.artifact("/batches.tsv", [&](byte_sink out) noexcept {
             if (!out.write("iteration\tparents\tsplits\tjoins\tpeak\tdominated\tbest\toptimum\tlive_states"
                            "\tlive_rules\troots\toriented\ttested\tadmitted\tadded\n")) return false;
             for (size_t k = 0; k < panels.size(); ++k)
               if (!line(out, k + 1, panels[k])) return false;
             return out.flush();
           }) &&
           job.artifact("/RESULT.json", [&](byte_sink out) noexcept {
             return summary(out, panels[panels.size() - 1], panels.size());
           });
  }
};
