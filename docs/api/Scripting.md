# Scripting

`v3dlib_script` runs TypeScript. A host binds the functions a script may call, and runs
sources in one shared scope. It also parses [expressions](#expressions), which are arithmetic over
named numbers. The editor's console and scripts are built on the library, as
[editor/Scripting.md](../editor/Scripting.md) describes.

## The runtime

`v3d::script::Runtime` owns one QuickJS-ng runtime and one context, and is used from one
thread.

- **`run(source, name)`** strips the source's types, as below, and runs the JavaScript left as
  a script in the global scope. Every run shares that scope, so a `let` or a function one run
  declares, the next can use. The `name` is the source a failure's place names.
- **The result.** `run()` returns a `std::expected<std::string, v3d::type::Failure>`. The value
  is the last statement's, as a person reads it. A string is in quotes, an object or an array
  is JSON, a function or a number is as the engine writes it, and `undefined` is nothing. A run
  that stops early returns why, with the line and column in the source when they are known.
- **What a script can reach.** The language's built-ins, and the functions the host bound.
  There are no files, no network, no modules and no timers.
- **`bind(path, function)`** makes a `v3d::script::Function` callable by a path of names
  joined by dots, such as `timeline.set`. The objects along the path are made when they do not
  exist. A path that is empty, holds an empty name, or passes through something that is not an
  object binds nothing.
- **A call's arguments and value are JSON.** Each argument arrives as a `boost::json::value`,
  as `JSON.stringify` writes it. One JSON cannot hold, such as a function or `undefined`,
  arrives as null. The value the function returns is the call's value in the script, and a
  null returned is `undefined`, so a function with nothing to return gives nothing.
- **A refusal is an error in the script.** A function throws `v3d::script::Refused` to refuse
  a call, and the script sees an `Error` with its message, which it can catch. Any other
  exception arrives as an `InternalError`.
- **A failure names its place.** An error a script throws or the engine finds reading it is
  reported as its name and message, as `ReferenceError: missing is not defined`, at the first
  place in the source its stack names. A value thrown that is not an error is reported as
  `uncaught` and the value.

**Limits.** A run is stopped when it passes its time limit, a second unless `limit()` sets
another, and when it asks for more than 256 MB of memory or 256 kB of stack. The runtime
runs again after a run is stopped. The stack limit is measured from where each run begins.

## Stripping types

A script is TypeScript limited to syntax that can be erased. `v3d::script::strip()` takes the types
out and leaves JavaScript to run. It returns a `std::expected<std::string, v3d::type::Failure>`:
the JavaScript, or why the source was refused. The types are never checked.

- **What is erased.**
  - Annotations on variables, parameters, returns and fields.
  - The `?` of an optional parameter or member, and the `!` of a definite assignment.
  - Type parameters and type arguments.
  - `as`, `satisfies` and the non-null `!`.
  - Interfaces, type aliases, `declare` declarations, overloads and `implements` clauses.
  - The modifiers `public`, `private`, `protected`, `readonly` and `override`, abstract members
    and index signatures.
  - Type-only imports and exports.
- **Positions are kept.** Each run erased becomes spaces, and its line breaks stay, so an error
  the engine reports names the line and column of the TypeScript.
- **Two runs carry a character.** A return type that runs onto another line takes the `)` before
  it to its end, since `=>` may not follow a line break. An erased modifier that opens a member
  with a computed name or a generator's `*` leaves a `;`, so a field before it that has none
  does not run on into it.
- **What is refused.** An `enum`, a `namespace` or `module` that is not `declare`d, a parameter
  property, a type assertion written `<T>value`, `import =` and `export =`. Each needs code
  written for it, so none can be erased. A refusal names the line and column where the syntax
  begins.
- **What does not read.** A source that does not read as TypeScript is refused where reading
  stopped. A comment, string or template left open is refused at the place it opens, and a
  source nested more than 256 levels deep where it passes that depth.

The output is what Node's `module.stripTypeScriptTypes()` makes of the same source in its strip
mode, byte for byte, which the strip suite's cases are taken from.

**How it reads.** `api/script/internal/` holds a scanner and a parser that reads statements and
expressions just far enough to find where each type begins and ends, and keeps nothing else.
Where the source can be read two ways, it tries one and goes back for the other, as TypeScript
does. A parenthesis may open an arrow function's parameters or an expression, and a `<` may open
type arguments or be a comparison. Type arguments are taken only when what follows them could, as
TypeScript decides. A place where an arrow function did not read is remembered, so a nesting
read twice is not read again at every level.

Background: [ADR-0153](../adr/editor/0153-editor-scripts-are-typescript-run-on-quickjs.md)

## Expressions

`v3d::script::expression::Expression` is arithmetic in TypeScript's syntax over named inputs, such
as `0.5 * turn + Math.max(left, right)`. It is parsed once and then run on numbers. It does not
use QuickJS, and needs no `Runtime`.

- **`parse(text, inputs)`** reads the text, where `inputs` lists the names it may use. It returns a
  `std::expected<Expression, v3d::type::Failure>`. A failure names the line and column in the text
  where the part refused begins.
- **`reads()`** gives the inputs the text names, each once, in the order it first names them.
- **`run(values)`** takes a number for each input `parse()` was given, in that order, and throws
  `std::invalid_argument` when the count differs. It returns a `Result`: the value, and whether it
  is finite. A division by zero gives an infinity or NaN, as it does in TypeScript.
- **A result depends only on the inputs.** An expression cannot read a clock, a file or a scene, and
  keeps nothing between runs. Text from a stranger is safe to parse and to run.
- **Any number of threads may run one expression at once.** It does not change once parsed.

The value is the number that QuickJS gives for the same text and the same inputs, to the last bit.
The suite runs both over many inputs to check this.

### The language

This is the whole language. Anything else is refused. An expression is one value, which is a
number.

| Part | Written |
|---|---|
| Number | In decimal: `12`, `0.5`, `.5`, `5.`, `1e-3` |
| Input | Its name |
| Constant | `Math.E`, `Math.LN10`, `Math.LN2`, `Math.LOG10E`, `Math.LOG2E`, `Math.PI`, `Math.SQRT1_2`, `Math.SQRT2` |
| Brackets | `(a + b)` |
| Sign | `-a`, `+a` |
| Arithmetic | `a + b`, `a - b`, `a * b`, `a / b`, `a % b`, `a ** b` |
| Comparison | `a < b`, `a <= b`, `a > b`, `a >= b`, `a == b`, `a != b`, `a === b`, `a !== b` |
| Choice | `test ? a : b` |
| Function of one number | `Math.abs`, `acos`, `acosh`, `asin`, `asinh`, `atan`, `atanh`, `cbrt`, `ceil`, `cos`, `cosh`, `exp`, `expm1`, `floor`, `log`, `log10`, `log1p`, `log2`, `round`, `sign`, `sin`, `sinh`, `sqrt`, `tan`, `tanh`, `trunc` |
| Function of two numbers | `Math.atan2(y, x)`, `Math.pow(a, b)` |
| Function of any count of numbers | `Math.hypot`, `Math.max`, `Math.min` |

Every function is written with `Math.` before it. Angles are in radians, as in TypeScript. Spaces
and line breaks may come between any two parts.

**Precedence** is TypeScript's. From the first applied to the last, it is: `**`, the signs, then
`*` `/` `%`, then `+` `-`, then `<` `<=` `>` `>=`, then `==` `!=` `===` `!==`, then `? :`.
Operators of one level apply from the left, and `**` and `? :` from the right. A sign before the
left side of a power is refused, as TypeScript refuses it: write `-(a ** b)` or `(-a) ** b`.

**A comparison is not a number**, as in TypeScript's types. It can be the test of a choice, or be
compared with another comparison by `==`, `!=`, `===` or `!==`. A sign makes a number of it, so
`+(a > b)` is 1 when it is true and 0 when it is false. Anywhere else it is refused. Both values
of a choice are numbers, or both are comparisons. A test that is a number is false when it is 0 or
NaN.

**An input's name** is made of the letters `a` to `z` and `A` to `Z`, digits, `_` and `$`, and
does not start with a digit. It is not `Math`, a word TypeScript reserves, or a built-in value
such as `NaN`. `parse()` refuses an input with another name, and two inputs of one name.

**What is refused** includes:

- a name that is not an input, and a call of anything but the functions above;
- `Math.random`, and the functions of `Math` that round to fewer bits or work on them;
- an assignment, `++` and `--`;
- a string, a template and a comment;
- `&&`, `||`, `!`, `??` and the operators on bits. A choice can do the work of the first three;
- a number in another base, with separators, or with a size outside what a double holds;
- text that nests more than 32 levels. Each bracket, call, sign, power and middle of a choice is a
  level. A long sum is not nested, and neither is a chain such as `a ? 1 : b ? 2 : 3`.

Background: [ADR-0364](../adr/editor/0364-editor-a-drivers-expression-is-arithmetic-in-typescripts-syntax.md)
