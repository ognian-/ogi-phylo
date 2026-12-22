  // Match exact typed spans, independent of input row numbers, ordering
  // within a span and cardinality. A key need not imply equal languages.
  bool align(id i) noexcept {
    auto& d = changed[i];
    for (id j = base_cursor; j + 1 < old->states.size(); ++j) {
      if (!work.take(words)) return false;
      int order{};
      for (size_t w = words; w-- && !order;)
        if (old->mask(j)[w] != mask(i)[w]) order = old->mask(j)[w] < mask(i)[w] ? -1 : 1;
      if (order > 0) break;
      if (order < 0) { base_cursor = j + 1; continue; }
      if (old->states[j].cost != states[i].cost) continue;
      if (!work.take(width)) return false;
      size_t w = 0;
      while (w < width && profile(i)[w] == old->profile(j)[w]) ++w;
      if (w != width) continue;
      if (forward[j]) return invalid("repeated target response");
      d.prior = j + 1;
      forward[j] = i + 1;
      forward_span[old->states[j].first] = states[i].first + 1;
      d.all_before = d.all_after = true;
      ++mapped;
      break;
    }
    return true;
  }

  // Reuse a structural factor after proving equality of its entire split
  // relation. The values of individual children may still have changed.
  bool copy_side(size_t p) noexcept {
    const auto x = old->data[p];
    const auto m = old->expand(p);
    stats.members += m.count;
    if (m.count == 1) return push(data, forward[x] - 1);
    auto& cache = remapped[x - forward.size()];
    if (!cache) {
      const auto start = data.size();
      for (size_t j = 0; j < m.count; ++j)
        if (!push(data, forward[m.ids[j]] - 1)) return false;
      id result{};
      if (!intern(start, id(m.count), result) || !data.resize(start, err)) return false;
      cache = result + 1;
    }
    return push(data, cache - 1);
  }

  // For a present pair, an exclusive child and any sibling give a
  // difference witness. For an absent pair both children are arbitrary.
  static void difference(choice& out, bool& subset, id a, id b, bool present,
                         bool left_ok, bool right_ok) noexcept {
    if (!subset || (present && left_ok && right_ok)) return;
    subset = false;
    out = {a, b, present && !left_ok, present && left_ok};
  }

  // Only call for a fully embedded old split. All its children have
  // earlier keys in the target. Memoize zero as well as positive sums.
  bool common_side(size_t p, natural& out) noexcept {
    const auto x = old->data[p];
    if (x < forward.size()) {
      out = changed[forward[x] - 1].common;
      return true;
    }
    auto& memo = intersections[x - forward.size()];
    if (!memo.ready) {
      const auto list = old->expand(p);
      const auto mark = math->checkpoint();
      if (!work.take(list.count)) return false;
      for (size_t j = 0; j < list.count; ++j)
        if (!math->add(memo.value, changed[forward[list.ids[j]] - 1].common, memo.value)) return false;
      if (!math->retain(mark, memo.value)) return false;
      memo.ready = true;
      ++intersection_factors;
    }
    out = memo.value;
    return true;
  }

  bool common_row(change& d) noexcept {
    const bool sums_enabled = job.opts.intersection_sums;
    // Populate every persistent side before taking the temporary product
    // checkpoint. A changed split may still contain the entire old split.
    if (sums_enabled) {
      if (!work.take(deltas.size())) return false;
      for (const auto& q : deltas) {
        if (q.previous != q.matched) continue;
        if (!work.take(q.end - q.start)) return false;
        for (size_t p = q.start; p < q.end; ++p) {
          natural v{};
          if (!common_side(p, v)) return false;
        }
      }
    }
    const auto mark = math->checkpoint();
    word embedded{}, hits{};
    if (sums_enabled) {
      if (!work.take(deltas.size())) return false;
      for (const auto& q : deltas) {
        hits += q.matched;
        if (q.previous != q.matched) continue;
        embedded += q.matched;
        for (size_t p = q.start; p < q.end; p += 2) {
          natural a{}, b{}, product{};
          if (!work.take() || !common_side(p, a) || !common_side(p + 1, b) ||
              !math->mul(a, b, product) || !math->add(d.common, product, d.common)) return false;
          ++intersection_products;
        }
      }
      intersection_saved += embedded;
    }
    if (!sums_enabled || hits != embedded) {
      for (const auto& e : incoming) {
        if (!work.take()) return false;
        if (!e.visited) continue;
        if (sums_enabled) {
          const auto& q = deltas[states[states[e.x[0]].first].split - 1];
          if (q.previous == q.matched) continue;
        }
        natural product{};
        if (!math->mul(changed[e.x[0]].common, changed[e.x[1]].common, product) ||
            !math->add(d.common, product, d.common)) return false;
        ++intersection_direct;
      }
    }
    return math->retain(mark, d.common);
  }

  bool update(id i) noexcept {
    if (!align(i)) return false;
    auto& d = changed[i];
    // A changed parent can retain many entire named splits. An old
    // product whose left span has no aligned key cannot supply any hit.
    // Once even one key aligns, count *all* old products on this split,
    // including pairs containing children with no mapping.
    deltas.clear();
    if (!resize(deltas, partitions.size())) return false;
    word previous{}, matched{};
    if (d.prior) {
      for (size_t p = old->states[d.prior - 1].start; p < old->states[d.prior].start; p += 2) {
        const auto a = old->expand(p), b = old->expand(p + 1);
        const auto span = forward_span[old->states[a.ids[0]].first];
        const auto part = span ? states[span - 1].split : 0;
        previous += a.count * b.count;
        if (!work.take()) return false;
        if (part) {
          auto& q = deltas[part - 1];
          if (q.end && q.end != p) return invalid("nonconsecutive base split");
          if (!q.end) q.start = p;
          q.end = p + 2;
          q.previous += a.count * b.count;
        }
        for (size_t u = 0; u < a.count; ++u) {
          const auto x = a.ids[u], tx = forward[x];
          for (size_t v = 0; v < b.count; ++v) {
            if (!work.take()) return false;
            const auto y = b.ids[v], ty = forward[y];
            size_t k{};
            if (tx && ty && !find(tx - 1, ty - 1, k)) return false;
            const bool hit = tx && ty && pairs[k];
            if (hit) {
              auto& e = incoming[pairs[k] - 1];
              if (e.visited) return invalid("noninjective rectangle map");
              if (!part) return invalid("unmapped base split");
              ++deltas[part - 1].matched;
              e.visited = true;
              ++matched;
            }
            difference(d.loss, d.all_before, x, y, hit,
                       hit && changed[tx - 1].all_before, hit && changed[ty - 1].all_before);
          }
        }
      }
    }
    matched_pairs += matched;
    if (!work.take(incoming.size())) return false;
    for (const auto& e : incoming) {
      const auto a = e.x[0], b = e.x[1];
      ++deltas[states[states[a].first].split - 1].total;
      if (!e.visited && &e != incoming.data() && !validate_pair(a, b, i)) return false;
      if (e.visited && !d.agree.b && changed[a].common.count && changed[b].common.count)
        d.agree = {a, b, true, true};
      difference(d.gain, d.all_after, a, b, e.visited, changed[a].all_after, changed[b].all_after);
    }

    // Only non-nested rows need an intersection sum. Each tree fixes its
    // top pair uniquely, and both child subtrees must survive independently.
    if (d.agree.b && !d.all_after && !d.all_before) {
      ++mixed_rows;
      if (!common_row(d)) return false;
    }
    if (!work.take(deltas.size())) return false;
    for (auto& q : deltas) q.reuse = q.previous == q.matched && q.matched == q.total;
    const bool unchanged = matched == previous && matched == incoming.size();
    if (unchanged) ++reused;
    else {
      if (!work.take(incoming.size())) return false;
      for (auto& e : incoming) e.visited = false;
    }
    return factor(unchanged);
  }

  bool copy_products(const split_delta& q) noexcept {
    // The bijection onto all pairs transports disjointness and coverage.
    ++reused_splits;
    reused_pairs += q.matched;
    stats.checked += q.matched;
    for (size_t p = q.start; p < q.end; p += 2) {
      if (!copy_side(p) || !copy_side(p + 1)) return false;
      ++stats.rectangles;
      ++reused_products;
    }
    return true;
  }

  bool updated_count(id i) noexcept {
    auto& d = changed[i];
    if (d.all_before) {
      if (!math->import_count(*old->math, old->states[d.prior - 1].inside, d.common)) return false;
      if (d.all_after) {
        ++imported;
        states[i].inside = d.common;
        return true;
      }
    }
    if (!evaluate(i, false)) return false;
    if (d.all_after) d.common = states[i].inside;
    return true;
  }

  // Emit a complete product address, including offsets into shared sums.
  // Free branches always use the first product and its first members.
  bool trace(byte_sink out, compiler& c, id i, const char* label, choice selected,
             buffer<request>& plan_rows) noexcept {
    auto& r = plan_rows[i];
    for (size_t p = c.states[i].start; p < c.states[i + 1].start; p += 2) {
      const auto a = c.expand(p), b = c.expand(p + 1);
      size_t u{}, v{};
      if (!work.take(a.count + b.count)) return false;
      if (selected.b) {
        while (u < a.count && a.ids[u] != selected.a) ++u;
        while (v < b.count && b.ids[v] != selected.b) ++v;
        if (u == a.count || v == b.count) continue;
      }
      r.a = a.ids[u];
      r.b = b.ids[v];
      if (plan_rows[r.a].kind != want::skip || plan_rows[r.b].kind != want::skip)
        return invalid("repeated clade in rectangle witness");
      plan_rows[r.a].kind = selected.descend_left ? r.kind : want::any;
      plan_rows[r.b].kind = selected.descend_right ? r.kind : want::any;
      return out.write(label) && out.write("\t") && write_uint(out, i) && out.write("\t") &&
             write_uint(out, (p - c.states[i].start) / 2) && out.write("\t") && write_uint(out, u) &&
             out.write("\t") && write_uint(out, v) && out.write("\t") && write_uint(out, r.a) &&
             out.write("\t") && write_uint(out, r.b) && out.write("\n");
    }
    return invalid("missing rectangle witness product");
  }

  bool witness(byte_sink out, compiler& c, want kind, const char* label, const char* file,
               hash_text& pin) noexcept {
    const auto count = c.states.size() - 1;
    const bool prior = &c == old;
    buffer<request> requests{memory, true};
    if (!resize(requests, count)) return false;
    bool chosen{};
    for (id i = id(count - c.roots); i < count; ++i) {
      if (!work.take()) return false;
      const auto key = prior ? forward[i] : i + 1;
      if (kind == want::retained && !changed[i].common.count) continue;
      if (kind == want::exclusive && key &&
          (prior ? changed[key - 1].all_before : changed[key - 1].all_after)) continue;
      requests[i].kind = kind;
      chosen = true;
      break;
    }
    if (!chosen) return invalid("missing rectangle witness root");
    if (!work.take(count)) return false;
    for (id i = id(count); i--;) {
      const auto ask = requests[i].kind;
      if (ask == want::skip) continue;
      if (c.states[i].start == c.states[i + 1].start) {
        if (ask == want::exclusive) return invalid("exclusive terminal in rectangle witness");
        continue;
      }
      choice selected{};
      const auto key = prior ? forward[i] : i + 1;
      if (ask == want::retained) selected = changed[i].agree;
      if (ask == want::exclusive && key)
        selected = prior ? changed[key - 1].loss : changed[key - 1].gain;
      if (ask == want::retained && !selected.b) return invalid("retained witness lacks common pair");
      if (!trace(out, c, i, label, selected, requests)) return false;
    }
    sampled_tree t{memory};
    t.score = c.score;
    if (!resize(t.children, n) || !work.take(count)) return false;
    size_t rank{};
    for (auto& r : requests) {
      if (r.kind == want::skip) continue;
      if (!r.b) { r.serial = rank++; continue; }
      r.serial = t.children.size();
      if (!push(t.children, dag_pair{requests[r.a].serial, requests[r.b].serial})) return false;
    }
    if (rank != n || t.children.size() != 2 * n - 1) return invalid("incomplete rectangle witness");
    buffer<topology_bound_column> columns{memory, true};
    buffer<topology_bound_deviation> entries{memory, true};
    topology_bound_report report{};
    word deviations{};
    if (!topology_intake::census(job.source, tips, columns, deviations, memory, work, report, err) ||
        !topology_intake::gather_columns(job.source, tips, columns, deviations, memory, entries, work, err))
      return false;
    const topology_bound_input input{columns.data(), columns.size(), n};
    if (!job.artifact(file, [&](byte_sink sink) noexcept {
          return write_sample(sink, job.source, tips, input, t, memory, work, err);
        })) return false;
    graph tree{};
    path full{};
    buffer<word> ranks{memory, true};
    word literal{}, ua{};
    return join(full, job.dir, file, err) && job.load(full, tree, pin) &&
           topology_intake::collect_leaves(tree, true, ranks, work, err) &&
           topology_intake::same_observations(job.source, tips, tree, ranks, work, err) &&
           topology_intake::check_routes(tree, memory, work, &literal, &ua, err) &&
           (literal == c.score || invalid("rectangle witness score differs"));
  }

  bool no_witness(const char* file) noexcept {
    if (!job.opts.verify) return true;
    path full{};
    if (!join(full, job.dir, file, err)) return false;
    struct stat st{};
    return (::lstat(full, &st) && errno == ENOENT) ||
           invalid("unexpected witness for empty rectangle difference");
  }

  bool finish_update() noexcept {
    natural base_total{}, overlap{}, plus{}, minus{};
    for (size_t i = changed.size() - roots; i < changed.size(); ++i)
      if (!math->add(overlap, changed[i].common, overlap)) return false;
    if (!math->import_count(*old->math, old->total, base_total) ||
        !math->sub(total, overlap, plus) || !math->sub(base_total, overlap, minus) ||
        !math->decimal(overlap, retained) || !math->decimal(plus, gained) ||
        !math->decimal(minus, lost)) return false;
    return job.artifact("/rectangle-update.tsv", [&](byte_sink out) noexcept {
      return out.write("kind\tstate\tproduct\tleft_pos\tright_pos\tleft\tright\n") &&
             witness(out, *this, overlap.count ? want::retained : want::any,
                     overlap.count ? "retained" : "target", "/witness.pb", witness_pin) &&
             (plus.count ? witness(out, *this, want::exclusive, "gained", "/gained.pb", gain_pin)
                         : no_witness("/gained.pb")) &&
             (minus.count ? witness(out, *old, want::exclusive, "lost", "/lost.pb", loss_pin)
                          : no_witness("/lost.pb")) &&
             out.flush();
    });
  }

  void update_report(json_writer& j) noexcept {
    j.field("base_sha256", old->grammar).field("base_score", old->score)
        .key("base_count").string({old->total_digits.data(), old->total_digits.size()})
        .key("retained").string({retained.data(), retained.size()})
        .key("gained").string({gained.data(), gained.size()})
        .key("lost").string({lost.data(), lost.size()})
        .field("base_compile_work", base_work).field("target_compile_work", update_work)
        .field("mapped_states", mapped).field("reused_rows", reused).field("reused_counts", imported)
        .field("reused_splits", reused_splits).field("matched_pairs", matched_pairs).field("reused_pairs", reused_pairs)
        .field("reused_products", reused_products).field("mixed_rows", mixed_rows)
        .field("witness_sha256", witness_pin);
    if (*gain_pin) j.field("gained_sha256", gain_pin);
    if (*loss_pin) j.field("lost_sha256", loss_pin);
    if (job.opts.intersection_sums)
      j.field("intersection_sums", true).field("common_embedded_pairs", intersection_saved)
          .field("common_rectangles", intersection_products).field("common_direct_pairs", intersection_direct)
          .field("common_factors", intersection_factors);
  }
