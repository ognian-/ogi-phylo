# External ORIGINAL packet

This directory is external and inert. Root owns review, installation, builds,
native tests, scoring and commits. Preserve the packet and SHA256 manifests
before installation; an independent producer-blind original peer should review
it first.

Copy the five `.hpp`/`.cpp` sources into `tests/app372/attempt/` (two headers,
three C++ sources). Keep their local include paths. They use the existing
`tests/app372/bootstrap/bootstrap_fixture.hpp`,
`tests/app372/archive/archive_wire.hpp`,
`tests/app372/archive/archive_fixture.hpp`, and
`tests/rs_local_spr_original_fixture.hpp`; their hashes are in INPUTS.sha256.
The test does not depend on any producer-private fixture or implementation.

`proposed-CMake.cmake` is an inert proposal for Root's ordinary strict C++26
and `-nostdinc++` build. Native links `ogi_phylo` and the narrow public
whole-score linker wrapper. Workspace links `ogi_larch3` without that wrapper.
Both need the repository `tests` include directory. There are no hosted C++
headers, facilities, containers or algorithms in the new sources.

Give each executable one distinct, fresh writable artifact directory. Neither
test creates directories; fixture filenames must not already exist. Both
delete the PB/archive files they create. Set the two documented CMake artifact
variables before registration or spell literal reviewed directories in Root's
runner. Run serially under the shared native-build budget. The 900s proposal
is a ceiling, not a timing claim. Relevant memory/layout sanitizers remain
Root's campaign responsibility.

The author executed only read-only source/git/hash operations and external
file writing/hash generation. There was no production import, preprocessing,
configuration, build, executable/probe/test/scorer execution, repository edit,
installation or commit. All expected values and required coverage are stated
in ORACLE.md. This packet contains no fabricated pass result.
