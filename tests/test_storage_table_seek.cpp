#include <ogi_phylo/storage.hpp>
#include <ogi/interval.hpp>
#include <ogi/ranges.hpp>
#include <ogi/type_traits.hpp>
#include <stdio.h>
#include <stdlib.h>

// Public-contract originals; no production template configuration overrides.
namespace {
using namespace ogi_phylo;
const char* stage = "setup";
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"table_seek:%d %s stage=%s\n",__LINE__,#x,stage); abort(); } } while(false)
template<class T> T&& value() noexcept;
template<class T> struct seek_contract {
  static_assert(ogi::is_same_v<decltype(*value<table<T>&>().iter_at(uint64_t{})),T&>);
  static_assert(ogi::is_same_v<decltype(*value<const table<T>&>().iter_at(uint64_t{})),const T&>);
  static_assert(noexcept(value<table<T>&>().iter_at(uint64_t{})));
  static_assert(noexcept(value<const table<T>&>().iter_at(uint64_t{})));
};
struct record {
  uint64_t ordinal, bits;
  int32_t signed_value;
  friend bool operator==(const record&,const record&) = default;
};
static_assert(sizeof(seek_contract<uint8_t>) > 0);
static_assert(sizeof(seek_contract<record>) > 0);

struct ledger {
  uint64_t current,peak,allocations,copies,scratch,scratch_peak;
  uint64_t planned,reserved,metadata,virtual_bytes;
  friend bool operator==(const ledger&,const ledger&) = default;
};
ledger observe(const memory_budget& memory,const storage_pool& pool) {
  return {memory.current(),memory.peak(),memory.allocation_count(),memory.tracked_copy_bytes(),
    memory.scratch_current(),memory.scratch_peak(),pool.metrics.planned_bytes,
    pool.metrics.reserved_bytes,pool.metrics.metadata_bytes,pool.metrics.virtual_bytes};
}
template<class T> T datum(uint64_t i);
template<> uint8_t datum<uint8_t>(uint64_t i) {
  constexpr uint8_t literal[]{0,255,128,'A',7,0,'z',19,3,254,61};
  return literal[i % 11];
}
template<> record datum<record>(uint64_t i) {
  return {i,0xfedcba9876543210ULL ^ (17*i),int32_t(i%13)-6};
}
template<class T> T marker();
template<> uint8_t marker<uint8_t>() { return 117; }
template<> record marker<record>() { return {999999,0x123456789abcdef0ULL,-91}; }

template<class T> void endpoints(table<T>& source) {
  const table<T>& immutable = source;
  const uint64_t count = source.size();
  CHECK(source.iter_at(count) == source.end());
  CHECK(source.iter_at(count+1) == source.end());
  CHECK(source.iter_at(uint64_t{1}<<32) == source.end());
  CHECK(source.iter_at((uint64_t{1}<<32)+1) == source.end());
  CHECK(source.iter_at(__UINT64_MAX__) == source.end());
  CHECK(immutable.iter_at(count) == immutable.end());
  CHECK(immutable.iter_at(count+1) == immutable.end());
  CHECK(immutable.iter_at(uint64_t{1}<<32) == immutable.end());
  CHECK(immutable.iter_at((uint64_t{1}<<32)+1) == immutable.end());
  CHECK(immutable.iter_at(__UINT64_MAX__) == immutable.end());
  if (!count) {
    CHECK(source.iter_at(0) == source.begin());
    CHECK(immutable.iter_at(0) == immutable.begin());
  } else {
    const uint64_t positions[]{0,count/2,count-1};
    for (auto i : positions) {
      CHECK(&*source.iter_at(i) == &source[i]);
      CHECK(&*immutable.iter_at(i) == &immutable[i]);
      CHECK(*immutable.iter_at(i) == datum<T>(i));
    }
    auto last = source.iter_at(count-1); ++last;
    auto const_last = immutable.iter_at(count-1); ++const_last;
    CHECK(last == source.end() && const_last == immutable.end());
  }
}

template<class T> void exercise(storage_backend backend,uint64_t count) {
  error e{}; memory_budget destination_memory;
  {
    storage_pool destination_pool; CHECK(destination_pool.initialize(destination_memory,backend,e));
    table<T> destination; CHECK(destination.initialize(count+7,destination_pool,e));
    for (uint64_t i=0;i<destination.size();++i) destination[i]=marker<T>();
    const auto destination_held=observe(destination_memory,destination_pool);
    const uint64_t first=count>7?3:0, last=count>7?count-2:count;
    const uint64_t output_first=2, output_last=output_first+last-first;
    memory_budget source_memory;
    {
      storage_pool source_pool; CHECK(source_pool.initialize(source_memory,backend,e));
      table<T> source; CHECK(source.initialize(count,source_pool,e));
      for (uint64_t i=0;i<count;++i) source[i]=datum<T>(i);
      const auto source_held=observe(source_memory,source_pool);
      stage="mutable/const seek boundaries and maximum uint64 index";
      endpoints(source);
      if (count) {
        const auto middle=count/2;
        *source.iter_at(middle)=marker<T>();
        const table<T>& immutable=source;
        CHECK(*immutable.iter_at(middle)==marker<T>());
        *source.iter_at(middle)=datum<T>(middle);
      }
      stage="partial const range into unrelated output offset and empty range";
      const table<T>& immutable=source;
      const auto copied=ogi::copy(ogi::range(immutable.iter_at(first),immutable.iter_at(last)),
                                  destination.iter_at(output_first));
      CHECK(copied==destination.iter_at(output_last));
      const auto empty=ogi::copy(ogi::range(immutable.iter_at(last),immutable.iter_at(last)),
                                 destination.iter_at(output_first));
      CHECK(empty==destination.iter_at(output_first));
      for (uint64_t i=0;i<count;++i) CHECK(source[i]==datum<T>(i));
      CHECK(observe(source_memory,source_pool)==source_held);
      CHECK(observe(destination_memory,destination_pool)==destination_held);
    }
    CHECK(!source_memory.current()&&!source_memory.scratch_current());
    stage="literal destination payload and sentinels survive source retirement";
    for (uint64_t i=0;i<destination.size();++i) {
      const auto expected=i>=output_first&&i<output_last?datum<T>(i-output_first+first):marker<T>();
      CHECK(destination[i]==expected);
    }
    CHECK(observe(destination_memory,destination_pool)==destination_held);
  }
  CHECK(!destination_memory.current()&&!destination_memory.scratch_current());
}
} // namespace

int main() {
  table<uint8_t> empty; endpoints(empty);
  constexpr storage_backend backends[]{storage_backend::chain,storage_backend::cdra};
  constexpr uint64_t counts[]{0,1,7,16403};
  for (auto backend:backends) for (auto count:counts) {
    exercise<uint8_t>(backend,count); exercise<record>(backend,count);
  }
  puts("table seek: boundaries, const/mutable borrowing, partial copies, unchanged resource ledgers and owner retirement: PASS; physical piece count unmeasured");
}
