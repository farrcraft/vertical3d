# Conventions

This document is for contributors. It sets out the house style for files, code, comments and
documents. Much of the code is old and is being modernised a piece at a time, so files differ in
how modern they are. **Where this document says nothing, match the files around the one you are
editing.**

## Files

- Headers are `.h`. Implementation files are `.cpp` **or** `.cxx`, and both appear even within
  one directory (`api/render/realtime/*.cpp` beside `api/render/realtime/vulkan/*.cxx`). Use the
  extension of the neighbouring files.
- Every source file and header starts with the copyright block. A header follows it with
  `#pragma once`. The block opens with `/*`, not `/**`, because Doxygen takes a `/**` comment
  as the description of the declaration after it, and in a header that is the namespace.

  ```
  /*
   * Vertical3D
   * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
   */
  ```

- Files use LF line endings. [.gitattributes](../../.gitattributes) sets `* text=auto eol=lf`. If
  your editor saves CRLF, the whole file shows as changed. Convert it back to LF before
  committing.
- A shell script is committed with its executable bit set, so that it runs by its path on Linux and
  macOS. Windows has no such bit, so set it in git, after `git add` for a new file:
  `git update-index --chmod=+x <path>`.

### Includes

- **A file includes the header for each name from the tree or the standard library that it
  uses**, rather than receiving it through another header, and includes nothing it does not use.
  clang-tidy's `misc-include-cleaner` reports both. A third-party library is included through its
  public header, such as `<glm/vec3.hpp>` or `<vulkan/vulkan.h>`, and the check does not judge
  those. [Linting.md](Linting.md#clang-tidy) describes the pragmas that answer it.
- **Include a header from another directory by its path from the repository root, in angle
  brackets.** For example, `#include <api/render/realtime/canvas/Canvas.h>`, or
  `#include <vertical3d/src/scene/Node.h>` for an app's own header in another directory.
- **A subdirectory counts as another directory.** From `api/ui`, write
  `<api/ui/component/Bar.h>`, not `"component/Bar.h"`.
- **Only a header in the same directory is included with quotes:** `#include "Neighbour.h"`.
- **A generated header is the exception and stays quoted.** `#include "shaders/quad.vert.inc"`
  names a file that `v3d_add_shader` writes into the build directory. It is not in the source
  tree, so it has no path from the repository root.

Nothing in the build or in cpplint enforces the include rule, because a quoted relative include
compiles just as well. To check for mistakes, run this over the source directories (not the
repository root, whose `out/` directory holds the vcpkg installs):

```
grep -rn '#include "[^"]*/' api moya demos vertical3d imagetool examples
```

It should report only generated `.inc` headers. Searching for `../` alone is not enough, because
it misses `"subdirectory/Header.h"`.

**Include order matters to cpplint.** cpplint treats any angle-bracket include ending in `.h` as a
C system header. The order in a file is therefore:

1. The file's own header (in a source file), or `#pragma once` (in a header).
2. The project's own headers, such as `<api/...>`, together with `<vulkan/vulkan.h>`.
3. C++ standard headers, such as `<string>`.
4. Third-party headers such as boost and glm. Their names end in `.hpp` or have no extension, so
   cpplint does not treat them as C headers.

Background: [ADR-0048](../adr/project/0048-includes-name-headers-from-the-repository-root.md)

### One class per header

- **Each class has its own header, named after the class**, with its out-of-line definitions in
  the source file of the same name.
- A small struct used by one class is still a separate class. An `Allocation` struct goes in
  `Allocation.h`, not in `Allocator.h`.
- A class nested inside another class stays in its owner's header.
- **A header that only its own library's sources include goes in an `internal/` directory** of
  the directory it serves, such as `api/interchange/usd/internal/Reader.h`. Under `api/` it takes
  the namespace that directory gives it. Only files in the directory that holds `internal/`, or in
  a directory below it, may include it, so what it includes is linked PRIVATE. This holds for an
  app library such as `v3dlib_editor` too, whose executable and suites include its other headers.
- A header that several subdirectories of one library share goes in the `internal/` of the
  directory above them. `api/font/internal/` holds the FreeType handles that `face/`, `text/`,
  `glyph/` and `texture/` all use. A header that one subdirectory uses goes in that
  subdirectory's own `internal/`.
- **A header outside `internal/` never includes a header under it**, quoted or from the root.
  Every file that includes it would compile against the internal header, and reach what that
  header links PRIVATE. A class whose members are of internal types keeps them in one struct
  under `internal/`, held by a `std::unique_ptr`. Its destructor is declared in the header and
  defined in the source file, where the struct is complete, and it is not copied unless it
  defines a copy of its own. A type the class names only by pointer, by reference or as the
  element of a `std::vector` member is forward-declared instead, again with the destructor in
  the source file. A type that the library's users name is not internal, and moves out of
  `internal/`.
- A typedef or an enum goes in the header of the class that gives it meaning.
- When splitting leaves a family of headers that are only used together, such as an AST's node
  types or an app's ECS components, put them in a subdirectory of their own.
- A header under `tests/` that fixtures share is exempt, as a test file is from the rules below.
- `scripts/filelocal.ts` reports a header that defines a second class, struct or union at
  namespace scope. An enum, a forward declaration and an explicit specialization, such as of
  `std::hash`, are not counted. It also reports a header outside `internal/` and `tests/` that
  includes one under `internal/`.

Background: [ADR-0260](../adr/project/0260-code-a-public-header-never-includes-an-internal-one.md)

### What a source file keeps to itself

A source file defines what its header declares. Anything else it needs follows these rules.

1. **Every type is declared in a header.** A class, struct, union or enum goes in its own header,
   or is nested in the class that owns it, even when only one source file uses it. A type
   defined in a source file cannot be tested on its own, and the library's headers do not show
   that it exists.
2. **No variable at namespace scope is mutable.** A counter, a cache or a registry is state. It
   belongs to an object that owns it, and is passed to the code that uses it. A `static` data
   member or a `static` local that is not const is the same thing, and follows the same rule. A
   constant is `constexpr`, or `const` all the way down: `const char* const`. A variable in a
   GPU's constant memory, `__constant__`, is a constant too, since device code cannot write it.
   There are three exceptions:
   - A variable that an external standard declares, such as the RenderMan Interface's tokens
     and `RiLastError`, is defined as the standard's header declares it, `extern` in a header
     of this tree.
   - Some state is process-wide for reasons outside this tree, such as Vulkan's loader or the
     RenderMan C interface's one implicit renderer. It is kept in `static` locals of the one
     function that hands it out, with the mutex that guards it when threads share it. Each of
     those lines ends with a comment that starts `process-wide:` and says what makes it so.
   - Some counters only hand out ids that are unique across the run, such as an item's id. Such
     a counter is one `std::atomic` static local in the function that hands the ids out, marked
     `process-wide:` in the same way. It only counts up, is never reset, and its value means
     nothing but that it differs from every other. Ids from one counter stay unique when items
     move between documents, which a counter per owner would not give. A counter that holds
     anything more is state, and follows the rule.
3. **A helper that only one class's code uses is a private static member of that class.** A
   constant that only it uses is a `static constexpr` member. Both are then declared with the
   rest of the class. The exception is a helper whose declaration would make the class's header
   include something it does not otherwise include, such as a package the library links
   PRIVATE. That helper stays in the anonymous namespace, so the header's users do not compile
   against what only the source uses.
4. **What is left goes in one anonymous namespace at the top of the file**, after the includes
   and before any other definition. It holds stateless functions and constants that no single
   class owns, such as the helpers of a file whose header declares only free functions. Close
   it with `};  // namespace`. clang-tidy's `misc-use-internal-linkage` reports a definition
   that is in neither a header nor this namespace.
5. **Nothing at namespace scope follows the first function definition** except more function
   definitions. A constant or a type declared between two functions is easy to miss, and is
   read after the code that uses it.

A test file follows rules 2, 4 and 5, and is exempt from rule 1. Its cases, fixtures and helpers
all sit in its one anonymous namespace, for the reason [Testing.md](Testing.md) gives, with every
fixture and helper before the first case. A fixture that two test files share gets a header.

| Breaks the rules | Follows them |
|---|---|
| A `Reader` class defined in `Usd.cxx`, which only `usd::read()` uses | `Reader` declared in `internal/Reader.h`, and constructed by `usd::read()` |
| `struct Form` defined between two functions | `Reader::Form`, nested in the class that uses it |
| `std::map<std::string, Font> loaded;` at namespace scope | A member of the object that loads the fonts, passed to what reads them |
| `constexpr float SPHERE` used only by `Reader`'s methods | `static constexpr float SPHERE` in `Reader` |
| `toGlm()` in the anonymous namespace, called only by `Reader` | A private static member of `Reader` |
| Two anonymous namespaces, or one opened below a function | One anonymous namespace, at the top |

`scripts/filelocal.ts` checks rules 1, 2, 4 and 5, and that no file outside a library includes
its `internal/` headers. The review gates run it on the whole tree. Rule 3 is a judgment, and review
checks it.

Background: [ADR-0137](../adr/project/0137-code-only-stateless-helpers-are-file-local.md)

### Directories

- **Split a directory when its files serve different purposes.** `api/ui` is split into
  `paint/`, `input/`, `shell/` and `style/` because those are separate jobs. `api/font` is split
  into `face/`, `text/`, `glyph/` and `texture/` for the same reason. `api/grid` has thirteen
  headers that all implement one concept, so it stays one directory.
- **A directory holds at most 15 headers.** A directory past that size almost always does
  several jobs, so split it by them. The exception is a directory whose headers all belong to one
  family that is used together, such as `api/rib/requests`, which holds one header for the
  arguments of each RIB request. List such a directory in `COHESIVE` in `scripts/dirsize.ts`,
  with the family it holds. Headers are counted rather than sources, because each class has one
  header and may have no source of its own.
- **A directory under `tests/` holds at most 15 sources**: `.h`, `.cpp`, `.cxx` and `.ts` files.
  Sources are counted there because a test file needs no header. A suite's sources sit in
  subdirectories that mirror the directories they test, as
  [Testing.md](Testing.md#how-the-suites-are-organised) describes.
- `scripts/dirsize.ts` reports a directory over the limit that is not listed, and a listed
  directory that is back within the limit.
- A namespace follows its directory. A class in a subdirectory drops the subdirectory's name
  from its own name: `pipeline::Builder`, not `pipeline::PipelineBuilder`. When the subdirectory
  name is the class's noun, the class keeps it: `device::Device`.

### Size

- **A function is at most 100 lines.** A longer one does several steps that each deserve a
  name. Give each step a function of its own, named for what it does. clang-tidy's
  `readability-function-size` reports a longer C++ function, and oxlint's
  `max-lines-per-function` a longer TypeScript one.
- **A C++ or TypeScript file is at most 1000 lines.** A longer file is a class or a module
  doing several jobs. Split it into classes or modules with one job each, rather than spreading
  one class's definitions over several files. A longer test file checks several things, so split
  it into files by what its cases check. `scripts/filelength.ts` reports a longer file.
- An app does not register every command in one place, because that place then holds every
  job the commands do. Each part of the app has a class that registers that part's commands.

## Language

- **A namespace mirrors its file's directory.** Under `api/` it is `v3d` followed by the path:
  `v3d::asset`, `v3d::render::realtime::vulkan::device`. The editor's `vertical3d/src/` is
  `v3d::editor` and moya's `moya/libmoya/` is `v3d::moya`, each followed by the path below it,
  so `vertical3d/src/scene` is `v3d::editor::scene`. An `internal/` directory adds `internal`.
  A file opens another directory's namespace only to forward-declare what that directory
  defines. `scripts/namespaces.ts` reports a file that never opens its own directory's
  namespace, and a namespace under `v3d` that no directory gives. Close a namespace with
  `};  // namespace <full name>`, including the semicolon.
- **Indent with 4 spaces.** Indent access specifiers one space into the class body
  (` public:`, ` private:`).
- **Do not indent a namespace body.** A continuation line at namespace scope also starts at
  column 0. [Linting.md](Linting.md#namespace-indentation) shows examples and explains why.
- **Use `boost::shared_ptr` and `boost::make_shared`**, not the `std` equivalents.
- **A local that is never modified is `const`**, and so is what a pointer points to when it is
  only read through. `const` goes before the type: `const float x`, `const auto& item`. An
  array of pointers that are not reassigned is `const char* const names[]`. clang-tidy's
  `misc-const-correctness` reports a local that could be `const`. Its fix puts the `const`
  after the type, so do not apply that fix as it stands.
- **A class keeps its data members private.** A derived class reaches its base's state through a
  protected accessor, such as `logger()` or `registry()`. A struct whose data members are all
  public is a record, and is exempt. clang-tidy's `misc-non-private-member-variables-in-classes`
  reports a protected data member, and a public one in a class that also has private data.
- **A record field that a designated initialiser may leave out has a default member
  initialiser.** Write `{}` when the type's default is the value wanted:
  `std::vector<Stop> stops{};`. A field with no initialiser is one every initialiser has to
  name. Clang and GCC both report a designated initialiser that leaves such a field out, under
  `-Wextra`. MSVC does not, so the Clang build on Linux is where it fails. clang-tidy's
  `readability-redundant-member-init` would remove the `{}`, and is turned off for that reason.
- **A number whose meaning is not plain from its line is a named constant.** The name says
  what the number means, not its value. Numbers that are one value, such as a colour or a
  table, are one constant. A count or a length is derived, with `std::size` or `sizeof`,
  rather than written. clang-tidy's `readability-magic-numbers` reports a literal outside a
  constant's initialiser, except in tests and for 0 to 4, 24, 255, powers of two, 0.5, 1.0,
  2.0 and 100.0.
- **A variable or parameter name is at least two letters**, and says what it holds:
  `expected` and `actual`, not `a` and `b`. One letter is allowed only where it is the
  conventional name:
  - `x`, `y`, `z` and `w` for coordinates;
  - `u` and `v` for a surface's parameters, and `s` and `t` for texture coordinates;
  - `i`, `j` and `k` for a loop counter;
  - `n` for a count parameter and `e` for a caught exception.

  clang-tidy's `readability-identifier-length` reports any other name shorter than two letters.
- **A literal's suffix is in capitals:** `1.0F`, `16U`, `0xFFULL`. A lowercase `l` reads as the
  digit 1. clang-tidy's `readability-uppercase-literal-suffix` reports a lowercase suffix,
  inside a macro argument too.
- **Pass a non-trivial type by `const` reference**, including a `boost::shared_ptr` and a
  `std::string`. clang-tidy's `performance-unnecessary-value-param` also accepts a by-value
  parameter that is moved from, but this tree uses the `const` reference in both cases.
- **Log through the spdlog wrapper:** `logger_->get()->info("... {}", value)`. Do not use the
  old `LOG_INFO` and `LOG_ERROR` macros. They appear only in commented-out or non-compiling code.
- Doc comments are `/** **/` blocks. Many trivial members have an empty one.

Background: [ADR-0161](../adr/project/0161-code-a-field-a-caller-may-omit-has-a-default.md)

## Writing

These rules apply to code comments, to every document in [docs/](..) and to the messages a program
gives.

- **Plain words, literal statements.** Say what a thing does or requires. Avoid aphorisms
  ("a character is not a key"), inverted sentences ("X, which is what Y", "the submit is what
  signals the fence") and personification.
  Code requires, stores, returns or receives. Do not describe it as wanting, knowing, owing or
  trusting.
- **Short sentences, one idea each.** Aim for about 25 words. Split anything over 35. Do not
  stack clauses: three joins such as "which", "so", "because" and "rather than" are too many for
  one sentence, and so are two when one is a semicolon or a dash.
- **State a choice without arguing for it.** "Each image has its own semaphore" is a statement.
  "Per image rather than per frame, because a present waits on it" argues for the choice in the
  sentence that makes it. Where the reason is a constraint the reader needs, give it a sentence
  of its own.
- **Define a term before using it,** or use the standard word for it. In-house shorthand such
  as "seam", "the walk" or "the tier" means nothing to a new reader.
- **Use the usual term, not a description of it.** Write "line fill", not "a triangle drawn as its
  edges".
- **Write a negative the usual way:** "is not a material", not "is no material", and "the mesh does
  not have that face", not "a face its mesh has not".
- **Present tense.** Describe the code as it is. No "used to", no "no longer", no dates, no
  "phase N", and no account of how a bug was found. History belongs in git and in the ADRs.
  Plans, roadmaps and [CHANGELOG.md](../../CHANGELOG.md) describe change, and are exempt.
- **Nothing the reader cannot open.** Do not name other repositories, deleted trees such as
  rigel or v3dlibs, or issue-tracker IDs. The public repositories that
  [README.md](../../README.md#related-repositories) lists are the exception.
  [audits/](../audits) is where the deleted trees' lineage lives.
- **No conversational openers** ("And ...", "So ..."), and no editorialising about how bad an
  alternative would have been.

### Messages

These rules apply to log messages, to the reason in a failure and to what an app shows its user, on
top of the rules above. The reader is often fixing a problem and has not seen the code.

- **Say what went wrong first,** then the name of the thing, then the reason: "Could not load image
  {}: {}".
- **Say what the program does about it only where that helps the reader.** Put it in a sentence of
  its own or a short ending: "Using {} instead.", "ignoring it". Do not write "X, so Y".
- **Say what was expected of bad input:** "Ignoring ui member [{}]: expected a number".
- **Leave out effects the reader cannot see or act on,** such as what a buffer holds.
- **Keep it to 25 words.**

| Write | Not |
|---|---|
| Line and point fill are not supported on this GPU. | the device cannot draw a triangle as its edges or its corners |
| image {} not found, using the node's default value | the image {} is not found, so its node gives its default |
| No panel is registered for editor type {} | No panel draws an editor of the kind {}, so an area showing one is empty |

Scripts and tests match the text of some messages. Search for the text before changing one.
[Linting.md](Linting.md#prose) says what a script checks of a log message.

### The project's name

The name is written **Vertical|3D** wherever a person reads it as a name: in documents, in an
app's captions and in its messages. In a Markdown table the bar is escaped, as `Vertical\|3D`,
because a bare one starts a new cell.

It is written `Vertical3D` where it is part of a path, an identifier or stored data. Windows does
not allow the bar in a file name. These are:

- the install directory, the Start menu entries and the directories an app keeps its files in, so
  also the `organization` an app passes to `run<T>`;
- the Flatpak's app ID;
- the `ProductName` in each app's version resource, and the generator named in an exported file;
- the copyright block at the top of a source file.

The repository, the editor's executable and its directory are `vertical3d`.

## Comments

A comment explains the code beside it: a non-obvious invariant, a trap, a unit, or a
constraint the code satisfies. It does not narrate the change that produced the code, justify
the commit, or describe a later phase.

- **A comment stands on its own.** It never cites an ADR, a document, a plan or a milestone.
  When a rule comes from a decision, state the rule in a sentence. The reasoning and the
  rejected alternatives live in the ADR, and a reader who wants them can find it from the
  index.
- **State the rule, not the argument.** "Called once for each whole fixed step since the last
  frame" is a comment. Why a fixed step beat a variable one is not.
- **A test says what it checks**, not the history of the bug it guards against.
- **Write a shared rule once**, on the function or type that owns it. Do not paste the same
  sentence into every caller.
- **Do not count things kept elsewhere.** "The three call sites" or "twelve commands" turns
  false when one is added, and nothing fails to compile. Write "every" or "each", or state the
  rule they all follow.
- **Temporary code says what ends it.** Name the condition, not a date or a plan: "Draws the
  whole texture until the resolver can answer with a region." The work itself is listed in
  [TODO.md](../TODO.md) or an open plan, not tagged `TODO:` in the code.
- **A comment that is now false is worse than none.** A change to code also checks the comments
  beside it, and a comment that names something removed, or says nothing reads a value that
  something now reads, is fixed in the same change.
- Doc comments are `/** **/` blocks, often left empty above trivial members.

### Doc comments in a public header

The API reference is built from the headers outside `internal/` and `tests/`. Three rules hold
there, and `node scripts/docs.ts` reports a break of each:

- **Each class, struct and enum has a doc comment** saying what it is or holds.
- **A function that documents one parameter with `@param` documents each of them**, in the order
  of the signature. A template parameter is documented with `@tparam`.
- **A doc comment is true of the declaration it is on.** It names no parameter the function does
  not take, and documents no return value for a function that returns nothing. A name in angle
  brackets, such as `<T>`, and a preprocessor word such as `#include`, are written in backticks.

A member is documented when it holds something its declaration cannot say, as any other comment
is. An empty block above a trivial member is allowed.

**Each namespace has one description.** It is a doc comment directly above the line that opens
the namespace, in one public header of its directory, and says what the namespace holds. The
other headers of the directory open the namespace with no comment above it. A namespace whose
directory holds only other directories, such as `v3d::font`, is described by an `@namespace`
block in [scripts/docs/namespaces.dox](../../scripts/docs/namespaces.dox). `scripts/namespaces.ts`
reports a namespace of the reference that nothing describes, and one described twice.

## Documents

A reference document states how a thing works and the rules a reader must follow, completely.
A reader should never need an ADR open to understand it. An ADR may follow a section as a
single `Background:` line, for a reader who wants the reasoning.

Each document serves one kind of reader, and [README.md](../README.md) says which. A subject can
appear twice: once for the people who use it and once for the people who change it. Each fact
still has one home per reader, and the other document links to it rather than copying it.

### READMEs

GitHub shows a directory's README to someone browsing the tree, so each component has one. A
component is:

- each directory at the repository root, other than those whose names start with a dot;
- each directory under `demos/` or `examples/` that holds a `CMakeLists.txt`;
- each api library's directory, as `cmake/v3dApiLibraries.cmake` names it.

A README is an entry point, not a reference document. It starts with a `# ` heading, says in a
few sentences what the directory holds, and links the documents that cover it. It does not
restate what those documents say, such as a list of options or dependencies.

An api library's README starts with the library's description from the table in
[docs/api/README.md](../api/README.md#the-libraries), word for word, with any link pointed from
the README's own directory. It then names the library's CMake target and links its documents.
When a library's description changes, change it in both places.

`scripts/readmes.ts` checks that each component has a README, and that a library's README starts
with the table's description.

### Links

A link to a file in the repository is relative to the document it is in. It names a file or a
directory that git does not ignore, in the same case. The part after a `#` is the anchor of a
heading:

- The anchor is the heading in lower case, without its punctuation, and with a hyphen for each
  space. `## The "tick" and the step` has the anchor `the-tick-and-the-step`.
- When two headings of a document have the same text, the second anchor ends in `-1` and the third
  in `-2`.
- A link to a directory can name a heading of the directory's README.

A change that moves a document or renames a heading also changes the links to it. The documents
under a `completed/` directory are frozen, so their own links are left as they are. A link from any
other document into one of them has to be good.

`scripts/links.ts` checks these rules in every Markdown file outside the `completed/` directories.
It reads inline links, images and links by reference, and leaves out code. It does not check a web
address.

### The documentation site

`node scripts/docs.ts` builds the documents in `docs/` into a site in `out/docs/`, with mdBook. The
script fetches mdBook at a pinned version and checks it against a pinned SHA-256. Open
`out/docs/index.html` to read the result.

- **The site holds the pages [SUMMARY.md](../SUMMARY.md) lists.** A new page is added there, under
  its reader's group and after the page that leads to it. `scripts/summary.ts` reports a page under
  `docs/` that is not listed.
- **The project record is not on the site.** `sdlc.md`, `TODO.md` and everything under `adr/`,
  `plans/`, `roadmap/` and `audits/` are read on GitHub. SUMMARY.md does not list them, and
  `scripts/summary.ts` reports an entry that names one.
- **A document is written for GitHub, and the site follows it.** Links stay relative. On the
  site, a link to a file outside `docs/`, or to a document of the project record, goes to that
  file on GitHub. A link to a directory goes to its README.
- **A link to a file that does not exist stops the build.** `scripts/links.ts` checks the anchors.
- **The API reference is built from the public headers**, by Doxygen at a pinned version, into
  `reference/` in the site. A header under `internal/` or `tests/` is left out.
  [scripts/docs/Doxyfile](../../scripts/docs/Doxyfile) holds its settings. A document links the
  reference by its published address, because the reference is not in the repository.
- **A picture in a document is made by `node scripts/pictures.ts`**, and the line under it names
  what it was made from. moya's pictures are rendered from scenes under `docs/`. A picture of an
  app is the app's own capture of its window, taken with `--capture` as
  [api/engine/Lifecycle.md](../api/engine/Lifecycle.md#the-command-line) describes. A new picture
  is added to the script's list, so that one command makes every picture again after a change.
  No picture is taken from the screen.
- **moya's pictures are rendered by a Release build**, with `--build out/build/x64-Release`. A
  Debug build writes the same bytes, many times more slowly. A scene's own shaders are in the
  `shaders` directory beside it. A file it reads, such as an image, an IES profile or an OpenVDB
  file, is in the `data` directory beside it. The scene names it by its bare name, which the
  script replaces with the file's absolute path. Each image a render writes is shown on a page that
  links its scene, which `pictures.test.ts` checks.
- **A gallery picture of moya is 960 by 540**, at the fewest samples a pixel that show no grain,
  at most 1024. It renders in at most 15 minutes in Release on a desktop CPU of 16 threads, and
  its PNG takes at most 768 KB. The pictures under `docs/manual/moya/images/` take at most 8 MB
  together. A picture is committed only when it shows its subject with no fireflies and no grain
  in a smooth area.
- **The site is published from `main`.** [docs.yml](../../.github/workflows/docs.yml) builds it
  on each pull request, so a broken link fails the pull request. It builds and publishes it to
  GitHub Pages on each push to `main`, at https://farrcraft.github.io/vertical3d/. A branch is
  never published.

Background: [ADR-0162](../adr/project/0162-docs-an-mdbook-site-with-a-doxygen-reference.md)

## API design

**A new option keeps today's behaviour as the default.** When a consumer needs the api to
behave differently, add a parameter whose default is the current behaviour, rather than
changing the behaviour or forking the type. The swapchain format and the camera's handedness
follow this rule. A default changes only on a measured reason, recorded in an ADR, as the
allocator's did.

**A `switch` over an enum has no `default:`.** MSVC warning C4062 is an error in this tree,
so adding an enumerator fails the build at every switch that does not handle it.

- List every enumerator. Ones that need no action are grouped together under a comment that
  says why.
- Adding a `default:` back silently turns the check off for that switch.
- Where an enum is parsed from text, the parser's upper bound is the last enumerator. Keep the
  bound and the enum in step, and keep a test that checks the round trip.

**An enum names its base type, the smallest that holds its enumerators.** That is usually
`std::uint8_t`, from `<cstdint>`. clang-tidy's `performance-enum-size` reports a base wider
than the enumerators need, whether it is the implicit `int` or a type that was named.

- A set of bits takes a wider base when a bit is added that needs one.
- An enum used as an id, such as `audio::Voice`, takes values the enumerators do not list. Its
  base is as wide as the ids, and a `NOLINTNEXTLINE(performance-enum-size)` says so.

## Failures

A failure is one of two kinds, and each is reported one way.

- **A failure on good use returns a value.** Bad input, a missing file, a full disk and a device
  or a process that refuses are failures a correct caller meets. The call returns
  `std::expected`, and the error says what failed and why, in words a person can read, with the
  place in the input where there is one. The error is `v3d::type::Failure`, which
  [Types.md](../api/Types.md#failures) describes. The function is `[[nodiscard]]`, so a caller
  cannot drop it unread. A caller that cannot handle the error returns it to its own caller.
- **A broken precondition throws.** An index out of range, a null where none is allowed, or a call
  made in the wrong state is a bug in the caller. It throws `std::invalid_argument`,
  `std::out_of_range` or `std::logic_error`. An app catches it at its edge, reports it, and keeps
  the work it holds.
- **The log describes.** A failure may be logged where it happens, but the log is never the only
  place its reason goes.
- **A library catches what its dependencies throw**, at its own edge, and returns it as a value or
  throws it as a broken precondition, by which kind it is.
- **The kernel uses values alone.** It builds without exceptions.

A RIB handler that refuses a request returns the reason, and the reader stops there and reports
it with the place in the file. A command the editor runs returns its outcome, and a script sees a
failed command as an error.

`node scripts/failures.ts` checks the lines a change adds. It reports a `std::string` pointer or
non-const reference parameter named for a problem, such as `problem`, `error` or `reason`. It
also reports a return of false, null, `std::nullopt` or `{}` in the same block as a logger's
`error()` or `critical()`. Both checks read text, not types, so a reason passed under another
name or logged through a helper is missed. The script's header lists what it cannot see.

Background: [ADR-0261](../adr/project/0261-code-expected-failures-are-values-bugs-throw.md)

## Boundary input

A value from a file, the command line or a caller goes through the checked helpers before it is
used.

- **A float that becomes an integer** goes through `toCount` or `toInteger` in
  [api/type/Checked.h](../../api/type/Checked.h), not a bare `static_cast`.
  [Types.md](../api/Types.md#checked-conversions) states their rules.
- **A member of a JSON object** is read through `readString`, `readNumber`, `readBool`,
  `readObject` or `readArray` in [api/asset/Json.h](../../api/asset/Json.h), not through
  `boost::json::value_to`. [Assets.md](../api/Assets.md#json-documents) states their rules.
- A conversion that clamps, wraps or rounds to nearest states its own rule beside the code. It
  clamps or tests the value before the cast, so the cast is always defined.
- **A cast the boundary gate reports and that is defined** ends with a comment naming why, such
  as `// checked: fx is finite`, and the gate then accepts the line. A clamp alone is not a
  reason, because `std::clamp` passes a NaN through.

`node scripts/boundary.ts` checks the lines a change adds. It reports any `value_to`, and any
`static_cast` to an integer type whose operand contains a float function, a float literal or
`.value()`. The second check reads text, not types, so it misses a float held in a plain
variable and reports some casts that are safe. The script's header lists what it cannot see.

## Commits

One concern per commit. The message says *why* where the diff does not make it obvious. Where
a commit implements a decision, it names the ADR. [sdlc.md](../sdlc.md) has the rest of the
process.
