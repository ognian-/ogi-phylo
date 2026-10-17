#include <ogi_phylo/wire.hpp>

extern "C" int printf(const char*, ...);

using namespace ogi_phylo;
namespace {
int failures = 0;
void check(bool okay, int line) {
  if (!okay) { printf("wire assertion failed at line %d\n", line); ++failures; }
}
#define CHECK(value) check((value), __LINE__)
}

int main() {
  {
    const ogi::uint8_t data[] = {0x08, 0x96, 0x01, 0x12, 0x03, 'a', 0, 'b',
                               0x1d, 0x00, 0x00, 0x80, 0x3f};
    wire::reader r(data, sizeof(data), 100);
    wire::field f;
    ogi::uint64_t value;
    CHECK(r.next(f) && f.number == 1 && f.type == 0 && f.offset == 100);
    CHECK(r.varint(value) && value == 150);
    CHECK(r.next(f) && f.number == 2 && f.type == 2);
    wire::slice text;
    CHECK(r.bytes(text) && text.size == 3 && text.offset == 105);
    CHECK(text.data[0] == 'a' && text.data[1] == 0 && text.data[2] == 'b');
    ogi::uint32_t fixed;
    CHECK(r.next(f) && r.fixed32(fixed) && fixed == 0x3f800000);
    CHECK(!r.next(f) && r.done());
  }
  {
    const ogi::uint8_t negative[] = {0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,1};
    wire::reader r(negative, sizeof(negative));
    ogi::uint64_t value;
    CHECK(r.varint(value) && value == ogi::UINT64_MAX);
    CHECK(wire::as_int32(value) == -1 && wire::as_int64(value) == -1);
    CHECK(r.done());
  }
  {
    const ogi::uint8_t overflow[] = {0x80,0x80,0x80,0x80,0x80,0x80,0x80,0x80,0x80,2};
    wire::reader r(overflow, sizeof(overflow), 21);
    ogi::uint64_t value;
    CHECK(!r.varint(value) && r.problem() == wire::fault::varint_overflow);
    CHECK(r.error_offset() == 21);
    CHECK(!r.varint(value));
  }
  {
    const ogi::uint8_t truncated[] = {0x80};
    wire::reader r(truncated, sizeof(truncated), 7);
    ogi::uint64_t value;
    CHECK(!r.varint(value) && r.problem() == wire::fault::truncated);
    CHECK(r.error_offset() == 8);
  }
  {
    const ogi::uint8_t invalid[] = {0};
    wire::reader r(invalid, sizeof(invalid));
    wire::field f;
    CHECK(!r.next(f) && r.problem() == wire::fault::invalid_tag);
  }
  {
    const ogi::uint8_t invalid[] = {0x0e};
    wire::reader r(invalid, sizeof(invalid));
    wire::field f;
    CHECK(!r.next(f) && r.problem() == wire::fault::invalid_wire_type);
  }
  {
    const ogi::uint8_t oversized_tag[] = {0x80,0x80,0x80,0x80,0x10};
    wire::reader r(oversized_tag, sizeof(oversized_tag));
    wire::field f;
    CHECK(!r.next(f) && r.problem() == wire::fault::invalid_tag);
  }
  {
    const ogi::uint8_t truncated[] = {0x0a, 4, 1, 2};
    wire::reader r(truncated, sizeof(truncated));
    wire::field f;
    wire::slice value;
    CHECK(r.next(f) && !r.bytes(value) && r.problem() == wire::fault::truncated);
  }
  {
    const ogi::uint8_t unknown[] = {0x0b,0x13,0x18,0x01,0x14,0x0c,0x21,
                                  1,2,3,4,5,6,7,8};
    wire::reader r(unknown, sizeof(unknown));
    wire::field f;
    CHECK(r.next(f) && r.skip(f));
    CHECK(r.next(f) && f.number == 4 && r.skip(f) && r.done());
  }
  {
    const ogi::uint8_t mismatch[] = {0x0b,0x14};
    wire::reader r(mismatch, sizeof(mismatch));
    wire::field f;
    CHECK(r.next(f) && !r.skip(f) && r.problem() == wire::fault::group_mismatch);
  }
  {
    const ogi::uint8_t end_group[] = {0x0c};
    wire::reader r(end_group, sizeof(end_group));
    wire::field f;
    CHECK(r.next(f) && !r.skip(f) && r.problem() == wire::fault::group_mismatch);
  }
  {
    ogi::uint8_t nesting[130];
    for (unsigned i = 0; i != 65; ++i) nesting[i] = 0x0b;
    for (unsigned i = 65; i != 130; ++i) nesting[i] = 0x0c;
    wire::reader r(nesting, sizeof(nesting));
    wire::field f;
    CHECK(r.next(f) && !r.skip(f) && r.problem() == wire::fault::depth_limit);
  }
  {
    wire::reader r(nullptr, 0);
    wire::field f;
    CHECK(!r.next(f) && r.good() && r.done());
  }
  if (!failures) printf("wire checks passed\n");
  return failures ? 1 : 0;
}
