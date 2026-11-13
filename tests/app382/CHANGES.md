# Narrow v2 claim correction

The clean Original peer found that v1's README said repeated getter calls
"allocate nothing, copy nothing" without qualifying the observed counters.
The tests actually compare the eight role providers' allocation/copy/current
counters, domain W/P and authoritative J. They do not interpose host malloc
or compare coherent-query summary counters around those64 reads.

V2 scopes README and oracle-rationale claims to those actual observations and
states the two unobserved areas explicitly. Role/readlist/dependency records
identify this documentation-only revision and the immutable v1 seals.

All nine executable/CMake members are byte-identical to v1: fixture.hpp,
numerical.cpp, resources.cpp, integration_support.hpp, integration.cpp,
authored.cpp, malloc_fault.hpp, malloc_fault.cpp and proposed-CMake.cmake.
Every independent DP/scaffold/J/lifecycle assertion, input, weight, limit and
oracle is preserved. No new framework or test expansion was introduced.

V1 remains unchanged. No Source/private/runtime/artifact acquisition or author
native work occurred. Clean peer approval is required before installation.
