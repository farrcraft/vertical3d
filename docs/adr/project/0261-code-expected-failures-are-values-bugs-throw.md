# ADR-0261: Code: expected failures are values, bugs throw

**Status**: accepted
**Date**: 2026-11-24
**Tags**: code
**Documented in**: [Conventions.md](../../contributing/Conventions.md#failures)

## Context

The tree's tools spend most of their time reading files other programs wrote, so bad input, a
missing file and a refused device are ordinary events, not rare ones. A caller has to learn that a
call failed and why, because the reason must reach a person through a notice, a script or a saved
document. A bug in a caller is a different event, and in an editor holding unsaved work or a long
render it must be loud without ending the session. The renderer's kernel builds without
exceptions, and the third-party libraries the tree uses throw their own. LLVM, Abseil, OpenUSD,
OpenImageIO and Godot each carry an expected failure as a value or a report, and keep a broken
precondition apart from it.

## Decision

A call that can fail on good use returns its result in a `std::expected` whose error says what
failed and why, and the caller has to look at it. A broken precondition, which only a bug in the
caller can cause, throws, and an app catches it at its edge, reports it and keeps the work it
holds. The log describes what happened, and is never the only place a reason is given.

## Alternatives

### A throw for every failure
- **For**: one mechanism, as C++ Core Guidelines E.2 advises. A failure cannot pass unseen,
  because an exception nobody catches ends the run.
- **Against**: bad input becomes control flow through `try` and `catch` in every reader. A bug
  and a malformed file arrive the same way, so neither can be handled as what it is. The kernel
  cannot take part.
- **Rejected because**: in tools whose input is mostly other programs' files, a failure of the
  input is the common case, and a throw is the wrong cost and the wrong signal for it.

### A false or null return and a line in the log, with the reason returned beside it
- **For**: the api's present practice, and that of SDL and OpenImageIO. No new type.
- **Against**: the reason travels apart from the result, so a caller that checks the bool can
  drop the reason, and one that ignores the bool loses both. Nothing in the type makes a caller
  look.
- **Rejected because**: a dropped reason is how a failed save came to say only that it failed.

### A value for an expected failure, and an assert or a fatal error for a bug
- **For**: the strictest treatment of a bug, as in LLVM, Abseil and Unreal. No exceptions
  anywhere.
- **Against**: a bug in any command ends the editor with its unsaved work, and a bug late in a
  render loses the render. Those projects abort largely because they build without exceptions.
- **Rejected because**: a tool that holds a person's work should report a bug and keep the work,
  and this tree builds with exceptions outside the kernel.

## Consequences

- **Gains**: a caller's type says whether a call can fail and why. A reason reaches the notice,
  the script or the document that needs it. A bug stays loud and is told apart from bad input.
  The same rule holds in the kernel, which uses values alone.
- **Costs**: every function that can fail on good input carries its error in its return type, and
  every caller up the chain passes it on. The checks of input that throw today, most of them in
  moya's scene, become values. Each library has to catch what its dependencies throw, at its own
  edge.
- **Revisit when**: C++ gains a lighter exception mechanism that the kernel's compilers support,
  so that one mechanism could serve both kinds of failure.
