#pragma once

#include "larch3_joint_request.hpp"
#include "larch3_plateau_pairs.hpp"

namespace matsen::larch3 {

// Optional session storage, reserved independently of search scratch. One
// writer at a time. Every retained byte belongs to this provider. No graph,
// request or caller memory is borrowed. Rows carry no membership authority.
class joint_profile_bank {
  friend class joint_pricer;
  struct profile {
    plateau_detail::row_span children{}, masks{};
    uint64_t baseline{}, next{};
  };
  struct pool {
    buffer<profile> rows;
    buffer<uint64_t> head, keys;
    buffer<plateau_detail::mask_entry> masks;
    explicit pool(memory_budget& m) noexcept
        : rows{m, true}, head{m, true}, keys{m, true}, masks{m, true} {}
  };

  struct leaf {
    plateau_detail::row_span masks{};
    uint64_t next{}, multiplicity{}, seen{};
  };
  struct basis {
    buffer<leaf> leaves;
    buffer<uint64_t> head;
    uint64_t reference_id_bytes{}, tips{};
    buffer<uint8_t> text;
    buffer<plateau_detail::mask_entry> masks;
    explicit basis(memory_budget& m) noexcept
        : leaves{m}, head{m}, text{m}, masks{m} {}
  };

  memory_budget storage;
  basis original{storage};
  pool retained{storage};
  uint64_t serial{};
  bool adaptive{}, pending{};
  ogi::sha256_digest last{}, observation{};
  uint64_t age{};

 public:
  explicit joint_profile_bank(uint64_t bytes, bool adaptive_reuse = false) noexcept
      : storage{bytes}, adaptive{adaptive_reuse} {}
  joint_profile_bank(const joint_profile_bank&) = delete;
  joint_profile_bank& operator=(const joint_profile_bank&) = delete;
  uint64_t bytes() const noexcept { return storage.current(); }
  uint64_t peak_bytes() const noexcept { return storage.peak(); }
  bool is_adaptive() const noexcept { return adaptive; }

  // Supply once before constructing the next adaptive bank/check pricer.
  // This predicts repeated work only. It never substitutes for bind().
  void observe(const ogi::sha256_digest& literal) noexcept {
    if (adaptive) { observation = literal; pending = true; }
  }
};

// One immutable literal and reference per batch. A price replaces all the
// listed carriers simultaneously on that literal. It is an exact score for
// that one topology, advisory until publication and independent verification.
// The bank interns ordered child tuples, including unchanged exterior pieces.
// Across requests, leaf messages depend only on absolute sparse genotype and
// reference. Equal messages can be shared across different named samples.
// Cover, attachment and publication checks still use actual literal IDs.
class joint_pricer {
  using profile = joint_profile_bank::profile;
  using pool = joint_profile_bank::pool;
  const plateau_detail::tree& initial;
  memory_budget& memory;
  topology_bound_meter& work;
  error& err;
  joint_bundle_pricing mode;
  memory_budget storage;
  pool retained{storage};
  uint64_t reserved{};
  bool disabled{};
  joint_profile_bank* session;
  buffer<uint64_t> leaf_keys{memory, true};
  uint64_t ticket{}, prior_rows{};
  ogi::sha256_digest observation{};
  bool observed{}, scheduled{};

  bool schedule() noexcept;
  bool bind() noexcept;
  void reset_session() noexcept;
  bool evaluate(pool&, bool cache, const buffer<plateau_detail::layout_node>&,
                const buffer<uint64_t>&, const buffer<plateau_detail::connector>&,
                uint64_t& total, uint64_t& actual_ua) noexcept;
  void release() noexcept;

 public:
  // Hits and misses count internal profile rows, never individual columns.
  // Work is cumulative, including failed attempts. Bytes are the retained
  // provider's peak, including overlapping old/new allocations during growth.
  uint64_t ua{}, bank_hits{}, bank_misses{}, bank_fallbacks{}, bank_bytes{},
           bank_work{}, direct_work{};
  // Subsets of bank_hits and bank_work. Count hits on rows completed before
  // the request and work spent on scheduling and exact rebinding, respectively.
  uint64_t persistent_hits{}, persistent_resets{}, persistent_bytes{}, persistent_work{};
  // Adaptive age counts consecutive observations, starting at one. Zero
  // means no observation. The policy is selected at the first paid price.
  const char* reuse_policy{"local"};
  uint64_t reuse_age{};

  // A non-null session must outlive the pricer. Its own limit supersedes
  // bank_limit only while retaining profiles across requests. Local mode
  // uses ordinary request scratch. Direct mode leaves the session untouched.
  joint_pricer(const plateau_detail::tree&, memory_budget&, topology_bound_meter&,
               error&, joint_bundle_pricing, uint64_t bank_limit = 64ULL << 20,
               joint_profile_bank* session = nullptr) noexcept;
  ~joint_pricer() { release(); }
  joint_pricer(const joint_pricer&) = delete;
  joint_pricer& operator=(const joint_pricer&) = delete;

  bool price(const buffer<plateau_detail::layout_node>&, const buffer<uint64_t>& links,
             const buffer<plateau_detail::connector>&, uint64_t& total) noexcept;
};

} // namespace matsen::larch3
