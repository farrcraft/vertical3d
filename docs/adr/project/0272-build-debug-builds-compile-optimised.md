# ADR-0272: Build: Debug builds compile optimised

**Status**: accepted
**Date**: 2026-12-02
**Tags**: build, testing, offline
**Documented in**: [Build.md](../../contributing/Build.md#compiler-settings)

## Context

The everyday tree is an MSVC Debug build, which compiles without optimisation and with the
run-time checks of `/RTC1`. moya's suite renders pictures, and runs about ten times slower in
that tree than in Release, so a local run of it takes most of an hour. The Debug runtime, the
iterator checks and the asserts find defects that the renders exercise, and a Release build has
none of them. The everyday tree is also the one a debugger steps through, and unoptimised code
is the easiest to follow. MSVC's dynamic debugging builds an unoptimised copy of each function
beside the optimised one, and Visual Studio's debugger runs that copy for a function it steps
into.

## Decision

Under MSVC, a Debug build compiles with `/O2` and `/Ob2` in place of `/Od`, `/Ob0` and `/RTC1`.
It keeps the Debug runtime, the iterator checks and the asserts. The everyday tree also compiles
and links with `/dynamicdeopt`, so the debugger steps through any function as unoptimised code.

## Alternatives

### Optimise only moya's libraries in Debug
- **For**: the code outside moya compiles and debugs exactly as before.
- **Against**: the libraries moya links stay unoptimised, so it gains less. One library's flags
  differ from the rest of the tree, and every new moya target has to carry the exception.
- **Rejected because**: dynamic debugging removes the reason to keep the rest of the tree
  unoptimised.

### Run the renders from a Release tree
- **For**: the fastest run, and the tree already exists for releases.
- **Against**: every change builds twice before its tests run. The renders never run with the
  Debug runtime, the iterator checks or the asserts on this machine.
- **Rejected because**: it gives up the checks that make a Debug run worth having, and doubles
  the build.

### Skip the renders in the local loop
- **For**: no build change at all, and a large render suite is commonly skipped in a debug build
  of other renderers.
- **Against**: a change to moya learns of a broken render only from CI, an hour or more later.
- **Rejected because**: most of the work in this tree is on moya, so its renders belong in the
  local loop.

## Consequences

- **Gains**: moya's suite runs several times faster in the everyday tree, with every check but
  `/RTC1`. A defect that shows only in optimised code now shows in the Debug build too.
- **Costs**: `/RTC1` no longer reports a read of an uninitialised local or a corrupted stack
  frame. AddressSanitizer reports the stack faults, and `/analyze` reports
  many uninitialised reads before the code runs, but not every one. A cold
  build takes about a third longer. `/dynamicdeopt` writes a second object for each source and
  a second executable for each program, and turns incremental linking off. Only Visual Studio's
  debugger runs the unoptimised copies, so another debugger sees optimised code.
- **Revisit when**: dynamic debugging is withdrawn from MSVC, or a debugger used on this tree
  cannot read its output.
