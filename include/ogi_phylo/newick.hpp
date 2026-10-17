#pragma once

#include <ogi_phylo/wire.hpp>

namespace ogi_phylo {

// IDs are allocated when a subtree starts, rather than when its label is
// encountered. This is the preorder required by UShER's mutation and metadata
// tables. The scanner uses no recursion and does not allocate.
struct newick_entry {
  ogi::size_t parent = static_cast<ogi::size_t>(-1);
  ogi::size_t clade = 0;
  wire::slice label{};
  ogi::size_t label_size = 0;
  bool quoted = false;
  bool internal = false;
};

struct newick_frame {
  ogi::size_t node = 0;
  ogi::size_t next_clade = 0;
};

struct newick_result {
  ogi::size_t count = 0;
  ogi::size_t depth = 0;
  ogi::size_t label_bytes = 0;
  ogi::size_t offset = 0;
  const char* message = nullptr;
};

namespace detail {

class newick_scanner {
 public:
  newick_scanner(wire::slice input, newick_entry* output,
                 ogi::size_t capacity, newick_frame* frames,
                 ogi::size_t frame_capacity, newick_result& result)
      : input_(input), output_(output), capacity_(capacity), frames_(frames),
        frame_capacity_(frame_capacity), result_(result) { result_ = {}; }

  bool run() {
    bool expecting_node = true;
    while (true) {
      if (!ignored()) return false;
      if (position_ == input_.size) return fail("Newick requires a final semicolon");
      const auto value = input_.data[position_];
      if (expecting_node) {
        if (value == ',' || value == ')' || value == ';')
          return fail("expected a Newick subtree");
        ogi::size_t node;
        if (!create(value == '(', node)) return false;
        if (value == '(') {
          if (output_ && !frames_) return fail("Newick fill requires a parsing stack");
          if (frames_) {
            if (depth_ >= frame_capacity_) return fail("Newick stack capacity exceeded");
            frames_[depth_] = {node, 0};
          }
          ++depth_;
          if (depth_ > result_.depth) result_.depth = depth_;
          ++position_;
          continue;
        }
        if (!suffix(node, true)) return false;
        expecting_node = false;
        continue;
      }
      if (value == ',') {
        if (!depth_) return fail("comma outside a Newick child list");
        ++position_;
        expecting_node = true;
      } else if (value == ')') {
        if (!depth_) return fail("unmatched Newick closing parenthesis");
        --depth_;
        const auto node = frames_ ? frames_[depth_].node : 0;
        ++position_;
        if (!suffix(node, false)) return false;
      } else if (value == ';') {
        if (depth_) return fail("Newick child list is not closed");
        ++position_;
        if (!ignored()) return false;
        if (position_ != input_.size) return fail("trailing bytes after Newick tree");
        return true;
      } else {
        return fail("expected Newick comma, closing parenthesis, or semicolon");
      }
    }
  }

 private:
  static bool space(ogi::uint8_t c) {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '\f';
  }
  static bool delimiter(ogi::uint8_t c) {
    return c == '(' || c == ')' || c == ',' || c == ':' || c == ';' ||
           c == '[' || c == ']' || space(c);
  }
  bool fail(const char* message) {
    result_.offset = input_.offset + position_;
    result_.message = message;
    return false;
  }
  bool ignored() {
    while (position_ < input_.size) {
      if (space(input_.data[position_])) { ++position_; continue; }
      if (input_.data[position_] != '[') break;
      ogi::size_t nesting = 1;
      ++position_;
      while (position_ < input_.size && nesting) {
        const auto c = input_.data[position_++];
        if (c == '[') ++nesting;
        else if (c == ']') --nesting;
      }
      if (nesting) return fail("unterminated Newick comment");
    }
    return true;
  }
  bool create(bool internal, ogi::size_t& node) {
    node = result_.count++;
    if (output_) {
      if (node >= capacity_) return fail("Newick node capacity exceeded");
      auto& target = output_[node];
      target = {};
      target.internal = internal;
      if (depth_) {
        target.parent = frames_[depth_ - 1].node;
        target.clade = frames_[depth_ - 1].next_clade++;
      }
    }
    return true;
  }
  bool suffix(ogi::size_t node, bool leaf) {
    if (!ignored()) return false;
    wire::slice label{input_.data ? input_.data + position_ : nullptr, 0,
                      input_.offset + position_};
    ogi::size_t label_size = 0;
    bool quoted = false;
    bool have_label = false;
    if (position_ < input_.size && input_.data[position_] == '\'') {
      quoted = have_label = true;
      const auto begin = ++position_;
      bool closed = false;
      while (position_ < input_.size) {
        if (input_.data[position_] == '\'') {
          if (position_ + 1 < input_.size && input_.data[position_ + 1] == '\'') {
            position_ += 2;
            ++label_size;
          } else {
            label = {input_.data + begin, position_ - begin, input_.offset + begin};
            ++position_;
            closed = true;
            break;
          }
        } else { ++position_; ++label_size; }
      }
      if (!closed) return fail("unterminated quoted Newick label");
    } else {
      const auto begin = position_;
      while (position_ < input_.size && !delimiter(input_.data[position_])) {
        if (input_.data[position_] == '\'' || input_.data[position_] == 0)
          return fail("invalid unquoted Newick label");
        ++position_;
      }
      label = {input_.data ? input_.data + begin : nullptr, position_ - begin,
               input_.offset + begin};
      label_size = label.size;
      have_label = label_size != 0;
    }
    if (!ignored()) return false;
    bool branch = position_ < input_.size && input_.data[position_] == ':';
    if (branch) {
      ++position_;
      if (!ignored()) return false;
      if (position_ < input_.size &&
          (input_.data[position_] == '+' || input_.data[position_] == '-')) ++position_;
      ogi::size_t digits = 0;
      while (position_ < input_.size && input_.data[position_] >= '0' && input_.data[position_] <= '9') {
        ++position_; ++digits;
      }
      if (position_ < input_.size && input_.data[position_] == '.') {
        ++position_;
        while (position_ < input_.size && input_.data[position_] >= '0' && input_.data[position_] <= '9') {
          ++position_; ++digits;
        }
      }
      if (!digits) return fail("invalid Newick branch length");
      if (position_ < input_.size && (input_.data[position_] == 'e' || input_.data[position_] == 'E')) {
        ++position_;
        if (position_ < input_.size &&
            (input_.data[position_] == '+' || input_.data[position_] == '-')) ++position_;
        const auto begin = position_;
        while (position_ < input_.size && input_.data[position_] >= '0' && input_.data[position_] <= '9') ++position_;
        if (position_ == begin) return fail("invalid Newick branch exponent");
      }
      if (!ignored()) return false;
    }
    if (leaf && !have_label && !branch) return fail("Newick leaf requires a label or branch length");
    if (output_) {
      output_[node].label = label;
      output_[node].label_size = label_size;
      output_[node].quoted = quoted;
    }
    if (label_size > static_cast<ogi::size_t>(-1) - result_.label_bytes)
      return fail("Newick label size overflow");
    result_.label_bytes += label_size;
    return true;
  }

  wire::slice input_;
  newick_entry* output_;
  ogi::size_t capacity_;
  newick_frame* frames_;
  ogi::size_t frame_capacity_;
  newick_result& result_;
  ogi::size_t position_ = 0;
  ogi::size_t depth_ = 0;
};

}  // namespace detail

// First call with null output/frames to count nodes, label bytes, and stack
// depth. A second call fills caller-owned tables with those exact capacities.
inline bool scan_newick(wire::slice source, newick_entry* output,
                        ogi::size_t capacity, newick_frame* frames,
                        ogi::size_t frame_capacity, newick_result& result) {
  if (!source.data && source.size) {
    result = {};
    result.offset = source.offset;
    result.message = "null Newick input";
    return false;
  }
  return detail::newick_scanner(source, output, capacity, frames,
                                frame_capacity, result).run();
}

}  // namespace ogi_phylo
