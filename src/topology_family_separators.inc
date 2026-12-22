  // Whole-context equivalence. Partition each child span according to the
  // parent class reached with each raw sibling. A missing pair goes to an
  // implicit rejecting sink. Parents have strictly larger named masks.
  static constexpr id dead = UINT32_MAX;
  struct incidence {
    id pos, owner, next;
  };
  struct qrow {
    id actual{}, members{}, first{}, depth{}, finish{}, up{}, head{};
    size_t start{}, offset{};
    natural count{};
    bool multiple{};
  };
  struct qrule {
    id p, a, b, raw;
    bool before(const qrule& rhs) const noexcept {
      return p != rhs.p ? p < rhs.p : a != rhs.a ? a < rhs.a : b < rhs.b;
    }
  };
  struct action {
    id sibling, parent, next;
  };
  struct separator {
    id a{}, b{}, length[2]{dead, dead}, via[2]{};
  };
  word classes{}, products{}, separated{}, steps{}, complete_steps{}, shortcut{}, separator_work{};

  bool classify(buffer<id>& label) noexcept {
    const auto count = states.size() - 1;
    if (data.size() >= dead) return invalid("too many directed products for context index");
    buffer<id> span{memory, true}, head{memory, true}, incoming_by_span{memory, true},
        siblings{memory, true}, matrix{memory, true}, partition{memory, true};
    buffer<incidence> links{memory, true};
    if (!resize(span, count) || !resize(head, count) || !resize(incoming_by_span, count) ||
        !resize(label, count) || !work.take(count + data.size())) return false;
    for (id p = 0; p < count; ++p) {
      ++span[states[p].first];
      for (size_t j = states[p].start; j < states[p + 1].start; ++j) {
        const auto i = states[expand(j).ids[0]].first;
        if (span[i] < 2) continue;
        if (!push(links, incidence{static_cast<id>(j), p, head[i]})) return false;
        head[i] = static_cast<id>(links.size());
      }
    }
    for (id end = static_cast<id>(count); end;) {
      const auto i = states[end - 1].first;
      const auto height = span[i];
      siblings.clear();
      for (auto k = head[i]; k;) {
        if (!work.take()) return false;
        auto& e = links[k - 1];
        const auto j = states[expand(e.pos ^ 1).ids[0]].first;
        if (!incoming_by_span[j] && !push(siblings, j)) return false;
        const auto prior = e.next;
        e.next = incoming_by_span[j];
        incoming_by_span[j] = k;
        k = prior;
      }
      id groups_here = 1;
      for (auto sibling : siblings) {
        const auto row = incoming_by_span[sibling];
        incoming_by_span[sibling] = 0;
        if (!work.take()) return false;
        if (groups_here == height) continue;
        const auto dest = label[links[row - 1].owner];
        const auto columns = span[sibling];
        const word area = word(height) * columns;
        word full{};
        bool same = true;
        for (auto k = row; k; k = links[k - 1].next) {
          if (!work.take()) return false;
          const auto& e = links[k - 1];
          same &= dest == label[e.owner];
          full += expand(e.pos).count * expand(e.pos ^ 1).count;
        }
        // Raw products are disjoint by verified deterministic Fitch states.
        if (same && full == area) {
          shortcut += area;
          continue;
        }
        matrix.clear();
        if (!resize(matrix, area) || !resize(partition, height) || !work.take(full)) return false;
        for (auto k = row; k; k = links[k - 1].next) {
          const auto& e = links[k - 1];
          const auto left = expand(e.pos), right = expand(e.pos ^ 1);
          for (size_t u = 0; u < left.count; ++u) {
            const auto offset = word(left.ids[u] - i) * columns;
            for (size_t v = 0; v < right.count; ++v)
              matrix[offset + right.ids[v] - sibling] = label[e.owner] + 1;
          }
        }
        groups_here = 0;
        for (id u = 0; u < height; ++u) {
          id v{};
          for (; v < u; ++v) {
            if (!work.take()) return false;
            if (label[i + u] != label[i + v]) continue;
            if (!work.take(columns)) return false;
            id z{};
            while (z < columns && matrix[word(u) * columns + z] == matrix[word(v) * columns + z]) ++z;
            if (z == columns) break;
          }
          partition[u] = v < u ? partition[v] : groups_here++;
        }
        if (!work.take(height)) return false;
        for (id u = 0; u < height; ++u) label[i + u] = partition[u];
      }
      for (id u = i; u < end; ++u) label[u] += static_cast<id>(classes);
      classes += groups_here;
      end = i;
    }
    if (!work.take(count)) return false;
    for (auto& i : label) i = static_cast<id>(classes) - 1 - i;
    return true;
  }

  bool order_rules(buffer<qrule>& list, buffer<qrule>& temp, size_t start) noexcept {
    const auto count = list.size() - start;
    if (count < 2) return true;
    if (!resize(temp, count)) return false;
    auto* p = list.data() + start;
    auto* q = temp.data();
    for (size_t gap = 1; gap < count; gap *= 2) {
      if (!work.take(count)) return false;
      for (size_t i = 0; i < count; i += 2 * gap) {
        const auto mid = i + gap < count ? i + gap : count;
        const auto end = mid + gap < count ? mid + gap : count;
        size_t a = i, b = mid;
        for (size_t j = i; j < end; ++j)
          q[j] = b == end || (a < mid && p[a].before(p[b])) ? p[a++] : p[b++];
      }
      auto* tmp = p;
      p = q;
      q = tmp;
    }
    if (p == temp.data()) {
      if (!work.take(count)) return false;
      for (size_t j = 0; j < count; ++j) q[j] = p[j];
    }
    return true;
  }

  bool emit_classes(byte_sink sink, const buffer<id>& label, buffer<qrow>& q, buffer<qrule>& arcs) noexcept {
    if (!sink.write("state\tmask\tnamed_count\tchildren\n") || !resize(q, classes + 1)) return false;
    const auto mark = math->checkpoint();
    buffer<qrule> temp{memory, true};
    word pairs_covered{};
    id start{};
    for (id i = 0; i + 1 < states.size();) {
      id end = i, stop = start;
      const auto begin = arcs.size();
      do {
        const auto p = label[end];
        auto& r = q[p];
        r.first = start;
        r.depth = dead;
        ++r.members;
        if (p >= stop) stop = p + 1;
        if (!work.take() || !math->add(r.count, states[end].inside, r.count)) return false;
        // Congruence makes each projected pair Cartesian. Select exactly
        // one raw pair, using the canonical physical witnesses recursively.
        for (auto j = states[end].start; j < states[end + 1].start; j += 2) {
          const auto a = expand(j), b = expand(j + 1);
          if (!work.take(a.count * b.count + 1)) return false;
          for (size_t u = 0; u < a.count; ++u) {
            const auto x = label[a.ids[u]];
            if (q[x].actual != a.ids[u]) continue;
            for (size_t v = 0; v < b.count; ++v) {
              const auto y = label[b.ids[v]];
              if (q[y].actual != b.ids[v]) continue;
              if (!push(arcs, qrule{p, x, y, end})) return false;
              pairs_covered += word(q[x].members) * q[y].members;
            }
          }
        }
        ++end;
      } while (end + 1 < states.size() && states[end].first == i);
      if (!order_rules(arcs, temp, begin)) return false;
      size_t k = begin;
      for (id p = start; p < stop; ++p) {
        auto& r = q[p];
        r.multiple = stop - start > 1;
        r.start = k;
        digits.clear();
        if (!work.take(words) || !math->decimal(r.count, digits) || !write_uint(sink, p) ||
            !sink.write("\t") || !write_mask(sink, mask(i), words) || !sink.write("\t") ||
            !sink.write({digits.data(), digits.size()}) || !sink.write("\t")) return false;
        if (k == arcs.size() || arcs[k].p != p) {
          if (end != i + 1 || states[i].start != states[end].start) return invalid("class missing children");
          r.actual = i;
          if (!sink.write("-")) return false;
        } else {
          r.actual = arcs[k].raw;
          for (; k < arcs.size() && arcs[k].p == p; ++k)
            if (!work.take() || (k > r.start && !sink.write(",")) || !write_uint(sink, arcs[k].a) ||
                !sink.write("/") || !write_uint(sink, arcs[k].b)) return false;
        }
        if (!sink.write("\n")) return false;
      }
      start = stop;
      i = end;
    }
    q[classes].start = products = arcs.size();
    if (pairs_covered != stats.rules || start != classes) return invalid("class rectangle coverage differs");
    return math->rewind(mark) && sink.flush();
  }

  // Keep the entire action row only when two distinct classes share a
  // span. For a singleton, its shortest accepting suffix suffices.
  bool follow(const buffer<qrow>& q, const buffer<action>& moves, id state, id via, id& result) noexcept {
    result = dead;
    for (auto k = q[state].head; k; k = moves[k - 1].next) {
      if (!work.take()) return false;
      if (moves[k - 1].sibling == via) {
        result = moves[k - 1].parent;
        break;
      }
    }
    return true;
  }

  static size_t entry(const buffer<qrow>& q, id a, id b) noexcept {
    return a < b ? q[a].offset + b - a - 1 : q[b].offset + a - b - 1;
  }

  bool distances(buffer<qrow>& q, const buffer<qrule>& arcs, buffer<action>& moves,
                 buffer<separator>& tests) noexcept {
    q[classes - 1].depth = 0;
    for (id end = static_cast<id>(classes); end;) {
      const auto begin = q[end - 1].first;
      if (!work.take(end - begin)) return false;
      for (id a = begin; a < end; ++a) {
        if (q[a].depth == dead) return invalid("unreachable acceptance class");
        q[a].offset = tests.size();
        for (id b = a + 1; b < end; ++b) {
          separator s{a, b};
          for (int which = 0; which < 2; ++which) {
            const auto side = which ? b : a;
            for (auto k = q[side].head; k; k = moves[k - 1].next) {
              if (!work.take()) return false;
              const auto& m = moves[k - 1];
              id other{};
              if (!follow(q, moves, side == a ? b : a, m.sibling, other)) return false;
              if (other == m.parent) continue;
              for (size_t t = 0; t < 2; ++t) {
                const auto below = other == dead ? (t ? q[m.parent].depth : 0)
                                                 : tests[entry(q, other, m.parent)].length[t];
                if (below + 1 < s.length[t] || (below + 1 == s.length[t] && m.sibling < s.via[t])) {
                  s.length[t] = below + 1;
                  s.via[t] = m.sibling;
                }
              }
            }
          }
          if (s.length[0] == dead || s.length[1] == dead) return invalid("inseparable classes");
          if (!push(tests, s)) return false;
        }
      }
      for (id p = begin; p < end; ++p) {
        if (!work.take(q[p + 1].start - q[p].start)) return false;
        for (auto j = q[p].start; j < q[p + 1].start; ++j) {
          const auto& e = arcs[j];
          for (int which = 0; which < 2; ++which) {
            const auto child = which ? e.b : e.a;
            const auto sib = child == e.a ? e.b : e.a;
            auto& r = q[child];
            if (r.depth > q[p].depth + 1) {
              r.depth = q[p].depth + 1;
              r.finish = sib;
              r.up = p;
            }
            if (r.multiple) {
              if (moves.size() >= dead) return invalid("too many directed class products");
              if (!push(moves, action{sib, p, r.head})) return false;
              r.head = static_cast<id>(moves.size());
            }
          }
        }
      }
      end = begin;
    }
    separated = tests.size();
    return true;
  }

  bool reprice(word* x, word& value, const word* y, word addition) noexcept {
    if (!work.take(width)) return false;
    word changes{};
    for (size_t w = 0; w < width; ++w) {
      const word common = x[w] & y[w], different = absent(common);
      x[w] = common | ((x[w] | y[w]) & (15 * different));
      changes += __builtin_popcountll(different);
    }
    return (checked_add(value, addition, value) && checked_add(value, changes, value)) ||
           invalid("exterior cost overflow");
  }

  bool trace_separators(byte_sink sink, const buffer<qrow>& q, const buffer<action>& moves,
                        const buffer<separator>& tests) noexcept {
    if (!sink.write("left\tright\tmode\tstep\tsibling\tleft_parent\tright_parent\tleft_cost\tright_cost\n"))
      return false;
    buffer<word> x{memory, true};
    if (!resize(x, 2 * width)) return false;
    for (const auto& test : tests) {
      for (size_t t = 0; t < 2; ++t) {
        id current[2]{test.a, test.b};
        word value[2]{};
        if (!work.take(2 * width)) return false;
        for (size_t k = 0; k < 2; ++k) {
          const auto raw = q[current[k]].actual;
          value[k] = states[raw].cost;
          for (size_t w = 0; w < width; ++w) x[k * width + w] = profile(raw)[w];
        }
        const auto emit = [&](id step, id via) noexcept {
          if (!work.take() || !write_uint(sink, test.a) || !sink.write("\t") || !write_uint(sink, test.b) ||
              !sink.write(t ? "\tcomplete\t" : "\tprefix\t") || !write_uint(sink, step) || !sink.write("\t") ||
              !(via == dead ? sink.write("-") : write_uint(sink, via))) return false;
          for (auto p : current)
            if (!sink.write("\t") || !(p == dead ? sink.write("-") : write_uint(sink, p))) return false;
          for (auto v : value)
            if (!sink.write("\t") || !write_uint(sink, v)) return false;
          return sink.write("\n");
        };
        if (!emit(0, dead)) return false;
        for (id j = 0; j < test.length[t]; ++j) {
          const id a = current[0], b = current[1];
          id via{};
          if (a == dead || b == dead) {
            const auto index = a == dead ? 1 : 0;
            const auto& r = q[current[index]];
            via = r.finish;
            current[index] = r.up;
          } else {
            via = tests[entry(q, a, b)].via[t];
            if (!follow(q, moves, a, via, current[0]) || !follow(q, moves, b, via, current[1])) return false;
          }
          if (current[0] == current[1]) return invalid("nondistinguishing exterior");
          const auto raw = q[via].actual;
          for (size_t k = 0; k < 2; ++k)
            if (!reprice(x.data() + k * width, value[k], profile(raw), states[raw].cost)) return false;
          if (!emit(j + 1, via)) return false;
        }
        if (current[0] != dead && current[1] != dead) return invalid("missing rejection");
        if (t) {
          // Include the fixed-reference charge in a separate final row.
          for (size_t k = 0; k < 2; ++k)
            if (!reprice(x.data() + k * width, value[k], tip(n), 0)) return false;
          const auto winner = current[0] == dead ? 1 : 0;
          if (current[winner] != classes - 1 || value[winner] != score) return invalid("exterior repricing differs");
          if (!emit(test.length[t] + 1, dead)) return false;
          complete_steps += test.length[t];
        } else steps += test.length[t];
      }
    }
    return sink.flush();
  }

  bool separate() noexcept {
    auto before = work.used;
    buffer<id> label{memory, true};
    buffer<qrow> q{memory, true};
    buffer<qrule> arcs{memory, true};
    buffer<action> moves{memory, true};
    buffer<separator> tests{memory, true};
    if (!classify(label)) return false;
    separator_work = work.used - before;
    if (!job.artifact("/classes.tsv", [&](byte_sink sink) noexcept {
          before = work.used;
          return emit_classes(sink, label, q, arcs);
        }) || !distances(q, arcs, moves, tests)) return false;
    separator_work += work.used - before;
    return job.artifact("/separators.tsv", [&](byte_sink sink) noexcept {
      before = work.used;
      if (!trace_separators(sink, q, moves, tests)) return false;
      separator_work += work.used - before;
      return true;
    });
  }
