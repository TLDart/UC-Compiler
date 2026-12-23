# UC compiler technical report

## 1. Grammar and error recovery

Flex tracks one-based line and column numbers. A carriage return, line feed,
or CRLF pair starts a new line. The scanner records the start of a block
comment so it can report that location even when it reaches the end of the
file. Rules for character constants consume invalid escapes and extra
characters together. The next valid token can then start immediately after
the closing quote.

The yacc grammar uses left recursion for sequences. It reduces each item as
it arrives, which keeps the parser stack small for long lists. A function
header can end with a semicolon or continue into a body. Only the outer
function body accepts declarations mixed with statements.

The grammar separates comma expressions from expressions that can occur as
single arguments or initializers. For example, `f(a, b)` has two arguments.
In `f((a, b))`, the comma belongs to one argument. Commas group to the left
and assignment groups to the right. Unary signs bind more tightly than
multiplication. Giving `else` higher precedence than an incomplete `if`
attaches it to the nearest unmatched `if`.

On a syntax error, the parser can resume at a semicolon, a closing brace,
or the closing parenthesis of a call or expression. It reports the token
that caused the error. A syntax error stops later passes from using an
incomplete tree.

## 2. Syntax tree and symbol tables

Each node stores a kind, its source token, and links to the first child,
last child, and next sibling. The last child link makes a single append
constant time. A grouped declaration produces one node per variable. Empty
statements disappear from lists. A required empty branch, loop body, or
return value becomes a `Null` node. A block with a single statement returns
that statement directly.

The compiler allocates tokens, nodes, and symbols in zeroed blocks. One
cleanup pass releases all blocks, including nodes discarded during error
recovery. Flex releases its own buffers separately.

Semantic analysis visits declarations in source order. The global list
starts with `putchar` and `getchar`. Each defined function has a list of
parameters and locals. Name lookup checks that list before the global
list. Linear lookup keeps the implementation simple for small programs.
A function definition reuses the position of its first compatible
prototype. The definition supplies the parameter names. Installing the
function before checking its body permits recursion.

The analyzer checks operands before their parent expression. It records
the type on the node and links each identifier to its symbol. Missing
symbols receive `undef`. The analyzer continues after a diagnostic so
the reader can inspect subsequent errors and the annotated tree.

## 3. LLVM code generation

The backend emits textual LLVM IR after all checks pass. It declares the
two standard I/O functions and any other functions that lack definitions.
A module constructor evaluates global initializers once in source order.
The compiler allocates local storage in the entry block and copies named
parameters into numbered slots. Initializers still run at each declaration
in the source.

All integral values use `i32`. At assignment, argument, and return boundaries,
shifts restore the signed 8-bit or 16-bit value of a `char` or `short`.
Mixed arithmetic converts integers to `double` with `sitofp`. Hexadecimal
floating constants preserve the binary value read by the compiler.

Each operand stores a numeric value and a tag for an integer, floating-point
bit pattern, register or argument. The emitter prints the value directly
with the correct LLVM prefix. A comparison yields an
`i1` that the backend extends to `i32` when used as a UC value. Logical
operators branch around the right operand when the left operand determines
the result. A `phi` instruction combines values from the actual exit blocks
of the operands, including nested logical expressions.

Each statement reports whether control can continue. A return ends its
block. An `if` needs a join block only when at least one branch can reach
it. A loop adds a back edge only if its body can finish. This prevents
extra instructions after a terminator.
