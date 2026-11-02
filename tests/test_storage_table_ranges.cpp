#include <ogi_phylo/storage.hpp>
#include <ogi/ranges.hpp>
#include <ogi/type_traits.hpp>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Independent external C275/App307 originals. NOT COMPILED OR RUN BY AUTHOR.
// ROOT completes the all-three source-first barrier and independent original
// peer before installation/original commit; only then may ROOT run this unit.
namespace {
using ogi_phylo::error;
using ogi_phylo::errc;
using ogi_phylo::memory_budget;
using ogi_phylo::storage_backend;
using ogi_phylo::storage_pool;
using ogi_phylo::table;
const char* stage = "setup";
const char* value_kind = "none";
uint64_t logical_count{};
storage_backend selected_backend = storage_backend::chain;
#define CHECK(x) do { if (!(x)) { \
  fprintf(stderr,"storage_table_ranges:%d: %s stage=%s type=%s count=%llu backend=%s\n", \
    __LINE__,#x,stage,value_kind,static_cast<unsigned long long>(logical_count), \
    selected_backend==storage_backend::chain?"chain":"cdra");abort(); \
} } while(false)

struct value_record {
  uint64_t ordinal{}, bits{};
  int32_t signed_value{};
  uint32_t tag{};
  friend bool operator==(const value_record&,const value_record&) = default;
};
static_assert(ogi::is_trivially_copyable_v<value_record>);
static_assert(sizeof(value_record)>1);

// Declarations used only in unevaluated type/noexcept checks.
template<class T> T&& type_value() noexcept;
template<class T> struct public_range_contract {
  static_assert(ogi::Range<table<T>> && ogi::Range<const table<T>>);
  static_assert(ogi::is_same_v<decltype(*type_value<table<T>&>().begin()),T&>);
  static_assert(ogi::is_same_v<decltype(*type_value<const table<T>&>().begin()),const T&>);
  static_assert(noexcept(type_value<table<T>&>().begin()));
  static_assert(noexcept(type_value<table<T>&>().end()));
  static_assert(noexcept(type_value<const table<T>&>().begin()));
  static_assert(noexcept(type_value<const table<T>&>().end()));
};
static_assert(sizeof(public_range_contract<uint64_t>)>0);
static_assert(sizeof(public_range_contract<value_record>)>0);

struct resource_snapshot {
  uint64_t current{},peak{},allocations{},tracked_copy{},scratch_current{},scratch_peak{};
  uint64_t planned{},reserved{},metadata{},virtual_bytes{};
  friend bool operator==(const resource_snapshot&,const resource_snapshot&) = default;
};
resource_snapshot snapshot(const memory_budget& memory,const storage_pool& pool) {
  return {memory.current(),memory.peak(),memory.allocation_count(),memory.tracked_copy_bytes(),
    memory.scratch_current(),memory.scratch_peak(),pool.metrics.planned_bytes,
    pool.metrics.reserved_bytes,pool.metrics.metadata_bytes,pool.metrics.virtual_bytes};
}
void unchanged(resource_snapshot before,const memory_budget& memory,const storage_pool& pool) {
  CHECK(before==snapshot(memory,pool));
}
void cleaned(const memory_budget& memory) {
  // Cumulative allocations/peaks/copy counts are intentionally not reset.
  CHECK(memory.current()==0&&memory.scratch_current()==0);
}

// Literal small values and bounded ordinal formulas are independent of the
// production adopter loops. These records contain no borrowed pointers.
template<class T> struct values;
template<> struct values<uint64_t> {
  static const char* name() { return "uint64"; }
  static uint64_t initial(uint64_t i) {
    constexpr uint64_t literal[]{0,1,0x8000000000000000ULL,0xffffffffffffffffULL,
      0x0102030405060708ULL,42,0x5555aaaa5555aaaaULL};
    return i<7?literal[i]:(0x8000000000000000ULL|i*17);
  }
  static uint64_t changed(uint64_t i) { return initial(i)^0x00ff00ff00ff00ffULL; }
  static void mutate(uint64_t& value) { value^=0x00ff00ff00ff00ffULL; }
  static uint64_t marker() { return 0xfedcba9876543210ULL; }
};
template<> struct values<value_record> {
  static const char* name() { return "value_record"; }
  static value_record initial(uint64_t i) {
    constexpr int32_t small_signed[]{-9,0,9,-1,1,40,-40};
    return {i,values<uint64_t>::initial(i),
      i<7?small_signed[i]:static_cast<int32_t>(i%19)-9,
      0xa5000000u|static_cast<uint32_t>(i%256)};
  }
  static value_record changed(uint64_t i) {
    const auto original=initial(i);
    return {i+100000,original.bits^0x00ff00ff00ff00ffULL,
      -original.signed_value,original.tag^0x80000000u};
  }
  static void mutate(value_record& value) {
    value.ordinal+=100000;value.bits^=0x00ff00ff00ff00ffULL;
    value.signed_value=-value.signed_value;value.tag^=0x80000000u;
  }
  static value_record marker() { return {999999,0xdeadbeef12345678ULL,123,0x31415926u}; }
};

template<class T> void fill_source(table<T>& source,uint64_t count) {
  uint64_t i{};const auto last=source.end();
  for(auto it=source.begin();!(it==last);++it) {
    CHECK(i<count);T& value=*it;CHECK(&value==&source[i]);
    value=values<T>::initial(i);++i;
  }
  CHECK(i==count&&source.size()==count);
}
template<class T> void initialize_destination_values(table<T>& destination,uint64_t count) {
  uint64_t i{};const auto last=destination.end();
  for(auto it=destination.begin();!(it==last);++it) {
    CHECK(i<count);T& value=*it;CHECK(&value==&destination[i]);
    value=values<T>::marker();CHECK(value==values<T>::marker());++i;
  }
  CHECK(i==count&&destination.size()==count);
}
template<class T> void mutate_source(table<T>& source,uint64_t count) {
  uint64_t i{};const auto last=source.end();
  for(auto it=source.begin();!(it==last);++it) {
    CHECK(i<count);T& value=*it;CHECK(&value==&source[i]);
    values<T>::mutate(value);++i;
  }
  CHECK(i==count&&source.size()==count);
}
template<class T> void expect_values(const table<T>& source,uint64_t count,
    bool changed,bool marked_front=false) {
  uint64_t i{};const auto last=source.end();
  for(auto it=source.begin();!(it==last);++it) {
    CHECK(i<count);const T& value=*it;CHECK(&value==&source[i]);
    const T wanted=marked_front&&i==0?values<T>::marker():
      changed?values<T>::changed(i):values<T>::initial(i);
    CHECK(value==wanted&&source[i]==wanted);++i;
  }
  CHECK(i==count&&source.size()==count);
  if(!count)CHECK(source.begin()==source.end());
}

template<class T> void default_empty_range() {
  stage="default_empty_const_and_mutable";value_kind=values<T>::name();logical_count=0;
  table<T> source,destination;
  const table<T>& immutable=source;
  const table<T>& immutable_destination=destination;
  CHECK(source.size()==0&&destination.size()==0&&source.begin()==source.end());
  CHECK(immutable.begin()==immutable.end()&&destination.begin()==destination.end()&&
    immutable_destination.begin()==immutable_destination.end());
  const auto output=ogi::copy(immutable,destination.begin());
  CHECK(output==destination.end()&&source.size()==0&&destination.size()==0);
}

template<class T> void owned_range_copy_and_retirement(storage_backend backend,uint64_t count) {
  stage="initialize_distinct_destination";value_kind=values<T>::name();
  logical_count=count;selected_backend=backend;
  memory_budget destination_memory;
  {
    storage_pool destination_pool;error e{};
    CHECK(destination_pool.initialize(destination_memory,backend,e));
    {
      table<T> destination;CHECK(destination.initialize(count,destination_pool,e));
      const auto destination_ready=snapshot(destination_memory,destination_pool);
      initialize_destination_values(destination,count);
      unchanged(destination_ready,destination_memory,destination_pool);
      {
        memory_budget source_memory;
        {
          storage_pool source_pool;
          CHECK(source_pool.initialize(source_memory,backend,e));
          {
            table<T> source;CHECK(source.initialize(count,source_pool,e));
            const auto source_ready=snapshot(source_memory,source_pool);
            stage="literal_mutable_fill_and_const_traversal";
            fill_source(source,count);expect_values(source,count,false);
            unchanged(source_ready,source_memory,source_pool);
            unchanged(destination_ready,destination_memory,destination_pool);
            stage="mutable_reference_changes_seen_by_const_range";
            mutate_source(source,count);expect_values(source,count,true);
            unchanged(source_ready,source_memory,source_pool);
            unchanged(destination_ready,destination_memory,destination_pool);
            stage="copy_complete_const_range_to_preinitialized_distinct_owner";
            {
              const table<T>& immutable=source;
              const auto output=ogi::copy(immutable,destination.begin());
              CHECK(output==destination.end());
            }
            expect_values(source,count,true);expect_values(destination,count,true);
            unchanged(source_ready,source_memory,source_pool);
            unchanged(destination_ready,destination_memory,destination_pool);
            stage="destination_mutation_cannot_change_source";
            if(count) {
              T& first=*destination.begin();CHECK(&first==&destination[0]);
              first=values<T>::marker();
            }
            expect_values(source,count,true);
            expect_values(destination,count,true,count!=0);
            unchanged(source_ready,source_memory,source_pool);
            unchanged(destination_ready,destination_memory,destination_pool);
          } // All source iterators/references expire before its table.
        } // Source pool retires after its table, before its budget.
        cleaned(source_memory);
      }
      stage="destination_survives_complete_source_ownership_retirement";
      expect_values(destination,count,true,count!=0);
      unchanged(destination_ready,destination_memory,destination_pool);
    }
  } // Destination table, then pool, then the still-live budget.
  cleaned(destination_memory);
  printf("storage_table_ranges type=%s backend=%s count=%llu current=0 scratch_current=0\n",
    value_kind,backend==storage_backend::chain?"chain":"cdra",
    static_cast<unsigned long long>(count));
}

void count_overflow_precedes_acquisition(storage_backend backend) {
  stage="public_count_overflow_before_acquire";value_kind="value_record";
  selected_backend=backend;
  const uint64_t impossible=uint64_t(__SIZE_MAX__/sizeof(value_record))+1;
  logical_count=impossible;memory_budget memory;
  {
    storage_pool pool;error e{};CHECK(pool.initialize(memory,backend,e));
    const auto ready=snapshot(memory,pool);
    {
      table<value_record> rejected;
      CHECK(!rejected.initialize(impossible,pool,e)&&e.code==errc::overflow&&
        e.offset==0&&!strcmp(e.message,"table size overflow"));
      const table<value_record>& immutable=rejected;
      CHECK(rejected.size()==0&&rejected.begin()==rejected.end()&&
        immutable.begin()==immutable.end());
      unchanged(ready,memory,pool);
    }
    unchanged(ready,memory,pool);
  }
  cleaned(memory);
}
} // namespace

int main() {
  default_empty_range<uint64_t>();default_empty_range<value_record>();
  const storage_backend backends[]{storage_backend::chain,storage_backend::cdra};
  const uint64_t counts[]{0,1,7,4099};
  for(storage_backend backend:backends) {
    for(uint64_t count:counts) {
      owned_range_copy_and_retirement<uint64_t>(backend,count);
      owned_range_copy_and_retirement<value_record>(backend,count);
    }
    count_overflow_precedes_acquisition(backend);
  }
  puts("logical table ranges, const copy, owned retirement and zero operation-time accounting delta: PASS");
}
