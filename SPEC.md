# The Ocean Programming Language — Specification

This document defines the intended behavior of Ocean. It is authoritative
where the compiler, README, website, or editor guidance differs. Independent
implementations must agree on accepted and rejected programs and observable
behavior. Diagnostic wording may differ unless specified.

**Pipeline.** Ocean processes a program in stages: *scan* (§2) → *parse* (§3)
→ *package resolution and name qualification* (§4) → *semantic check* (§5–§12)
→ *backend lowering to LLVM IR* → *native compile and link via Clang*. Some
constructs are accepted by an early stage and rejected by a later one; such
constructs are **not part of the language** and are marked *unsupported* below.
A conforming implementation must reject them (at any stage).

Notation: grammar uses EBNF. `'x'` is a literal token, `[x]` optional, `{x}`
zero or more, `x | y` alternation, `( )` grouping. Terms in *italics* are
defined elsewhere.

---

## 1. Source text

- A source file is a byte sequence interpreted as UTF-8. Invalid UTF-8 inside
  identifiers, character literals, or interpreted string literals is a compile
  error; raw NUL bytes (`0x00`) are rejected inside character and string
  literals (including raw strings).
- Ocean source files have the extension `.oc`.
- Line terminator is `\n`; `\r` is treated as whitespace. Diagnostics report
  1-based line and column numbers (columns count bytes).

---

## 2. Lexical structure

### 2.1 Whitespace and comments

Whitespace (space, tab, CR, LF) separates tokens and is otherwise ignored.
There is no automatic semicolon insertion.

- Line comment: `//` to end of line.
- Block comment: `/* ... */`. Block comments **nest**: every `/*` inside must be
  matched by a `*/`. An unterminated block comment is an error.

### 2.2 Identifiers

```
identifier = id_start { id_continue } .
```

- `id_start`: ASCII letter, `_`, or any Unicode 16.0 `XID_Start` code point.
- `id_continue`: `id_start`, ASCII digit, or any Unicode `XID_Continue` code point.
- The single character `_` is not an identifier; it is the **blank** token
  (used for discards and unnamed parameters). Identifiers may otherwise begin
  with `_` (e.g. `_tmp`).
- An identifier is **exported** by default if its first code point is a Unicode
  uppercase letter, except `extern` and `extern func` declarations (which are
  package-private by default), struct/union fields (which are exported by
  default), and enum record payload fields (which are not access-controlled and
  are accessible wherever their variant is); `@export` and `@private` override
  the defaults for declarations and named struct fields (§4.5).

### 2.3 Keywords

The following are reserved and cannot be used as identifiers:

```
any       as        asm       break     case      const     continue
default   defer     else      enum      extern    fallthrough         for
func      goto      if        import    interface match     mixed
null      package   panic     range     return    struct    switch
try       type      union     varint    varuint
```

`varint` and `varuint` begin the parameterized integer types `varint(n)` and
`varuint(n)` (§6.2.1) and must always be followed by `(width)`.

**Not keywords** (they are ordinary identifiers that have special meaning only
in certain positions): `true`, `false`, `sizeof`, `zero`, `make`, `new`, `len`,
`free`, `delete`, `recover`, `forward`, `use`, `map`, `buffer`, `array`,
`void`, and all built-in type names (`int`, `string`, …). See §5.1 and §9.10.

Reserved spellings with restrictions:

- `array` cannot be declared as a type name (type, struct, enum, interface, or
  type parameter). It may still name variables.

### 2.4 Operators and punctuation

```
{  }  (  )  [  ]  ;  ,  .  :  ?  @  ->  =>
+  -  *  /  %  ^  &  |  ~  !  <  >  <<  >>  &&  ||  ==  !=  <=  >=
=  +=  -=  *=  /=  %=  ^=  &=  |=  <<=  >>=  ++  --
```

- `@` introduces an attribute (`@name`, §3.6). No whitespace or comments may
  appear between `@` and the attribute name, and reserved keywords may not
  follow `@`.
- The scanner is greedy (maximal munch). `...` is three `.` tokens; the parser
  recognizes three consecutive dots as an ellipsis.
- In type-argument lists, `>>`, `>=`, and `>>=` split so their leading `>`
  closes an angle bracket (§3.3).

### 2.5 Integer literals

```
int_lit     = decimal | '0x' hex_digits | '0X' hex_digits
            | '0b' bin_digits | '0B' bin_digits | '0o' oct_digits | '0O' oct_digits .
```

- There are no digit separators and no suffixes. A numeric literal immediately
  followed by a letter, digit, or `_` is an error (`1u`, `0x1g` are invalid).
- Leading zeros in decimal are allowed and do **not** mean octal (`017 == 17`).
- The magnitude may have at most 8,388,608 bits (the maximum parameterized
  integer width, §6.2); a longer literal is an error. Decimal, hexadecimal,
  binary, and octal literals all keep their exact value.
- All integer literals (including negated literals) are *untyped integers* that
  adapt to any contextual numeric type they fit (§7.4). When no context
  constrains the type, a literal whose magnitude fits in `INT64_MAX` defaults to
  `int`; one that exceeds `INT64_MAX` but fits in 64 bits defaults to `uint`;
  one that exceeds 64 bits defaults to `varuint(k)`, where `k` is the bit length
  of the magnitude (`18446744073709551616` and `0x1ffffffffffffffff` default to
  `varuint(65)`).
- A negated literal below the `int` range defaults to `varint(k)` with the
  smallest `k` that holds it (`-9223372036854775809` and
  `-18446744073709551616` default to `varint(65)`).
- `-9223372036854775808` (a `-` immediately applied to the literal
  `9223372036854775808`) is folded to the `int` value `INT64_MIN`.

### 2.6 Floating-point literals

```
float_lit = digits '.' digits [ exponent ]
          | digits exponent
          | ( '0x' | '0X' ) hex_digits '.' hex_digits
          | ( '0b' | '0B' ) bin_digits '.' bin_digits
          | ( '0o' | '0O' ) oct_digits '.' oct_digits .
exponent  = ( 'e' | 'E' ) [ '+' | '-' ] decimal_digits .   (* decimal only *)
```

- A fractional part requires at least one digit on **both** sides of `.`:
  `1.` lexes as the integer `1` followed by `.`; `.5` lexes as `.` then `5`.
- Exponents are permitted only on decimal literals. Hexadecimal `p` exponents
  are not supported.
- For a floating-point literal, select the type by §7.4 (default
  `float`). Each rounding step uses round-to-nearest, ties-to-even.
  For `f16` and `bf16`, first round the exact value to binary64, then
  round that result to the chosen 16-bit format. For `f32`, `float`,
  `f80` and `f128`, round the exact value once to the chosen format.
  Thus `x: f128 = 0.1;` gives the binary128 number nearest to 0.1.
- A non-finite result at the selected precision is an error.

### 2.7 Character literals

`'c'` contains exactly one character or escape. It produces an *untyped
integer* literal whose value is the Unicode scalar value (for a UTF-8 encoded
source character) or the escape's value. `''` and an unterminated literal are errors.

### 2.8 String literals

- **Interpreted**: `"..."`. May not contain an unescaped newline. Escapes are
  decoded (§2.9). Non-ASCII source characters are copied as their UTF-8 bytes.
- **Raw**: `` `...` ``. Any bytes except `` ` `` and NUL (`0x00`), including
  newlines; no escapes and no UTF-8 validation.

The literal's value is the sequence of decoded bytes. **No terminating NUL is
added**; write `"\0"` explicitly when a C API needs one without using the
isolated NUL-terminated copy provided for `string.data` passed directly to an
`extern` call (§11.6). Both forms have type `string`.

### 2.9 Escape sequences (strings and character literals)

| Escape | Value |
|---|---|
| `\a \b \e \f \n \r \t \v` | 7, 8, 27, 12, 10, 13, 9, 11 |
| `\\ \' \" \?` | the character itself |
| `\` followed by a newline | newline (10) |
| `\xHH` | exactly 2 hex digits; one byte |
| `\o`, `\oo`, `\ooo` | 1–3 octal digits; value ≤ 255; one byte |
| `\uXXXX` | exactly 4 hex digits; a Unicode scalar value |
| `\UXXXXXXXX` | exactly 8 hex digits; a Unicode scalar value |

- `\u`/`\U` values must be ≤ U+10FFFF and not a surrogate (U+D800–U+DFFF).
- In a string, `\u`/`\U` escapes and non-ASCII source characters are encoded as
  UTF-8; `\x` and octal escapes insert a single raw byte (even if ≥ 0x80).
- Any other escape character is an error.

### 2.10 Inline assembly bodies

After the tokens `asm IDENT` or `asm IDENT / IDENT`, a `{` begins a raw assembly
body that extends to the matching `}`. Inside the body the Ocean lexer does not
run; brace matching ignores braces inside `"`/`'` quotes, `//` and `/* */`
comments, and (except when the architecture is `aarch64`) `#` line comments.
See §10.13.

---

## 3. Syntax

### 3.1 Source file

```
SourceFile   = PackageClause { ImportDecl | TopLevelDecl } .
PackageClause = [ Attributes ] 'package' identifier ';' .
ImportDecl   = [ Attributes ] 'import' ( ImportSpec ';'
                        | '(' { ImportSpec [ ',' | ';' ] } ')' [ ';' ] ) .
ImportSpec   = [ identifier | '_' | '.' ] string_lit [ 'as' ( identifier | '_' | '.' ) ] .
```

- The package clause must be the first declaration and appear exactly once.
- Within a parenthesized import group, entries are separated by `,`, `;`, or a
  line break.
- An alias may be given before the path or after `as`, but not both. The
  import path must be a non-empty string.

### 3.2 Top-level declarations

```
TopLevelDecl = [ Attributes ] ( FuncDecl | MethodDecl | ExternDecl | ExternFuncDecl
                              | VarDecl ';' | TypeDecl | StructDecl | UnionDecl
                              | EnumDecl | InterfaceDecl | UseDecl )
             | '@' 'target' '(' TargetSelectors ')' '{' { TopLevelDecl | ImportDecl } '}' .
```

Target blocks and `@target` declarations (§4.8) select declarations and imports for the build target.

Any other statement at file scope is a syntax error.

### 3.3 Types

Types are written with the following grammar. **Every type modifier is a prefix
that applies to the entire type written after it.** (Some syntactically valid
spellings are semantically invalid; see §6.)

```
Type        = '*' Type                          (* pointer *)
            | 'const' Type                      (* immutable global or extern variable, §6.16; pointee of *const T, buffer<const T>, §6.4 *)
            | '[' ']' Type                      (* dynamic array *)
            | '[' Dimension ']' Type            (* array of Dimension elements *)
            | '[' '...' ']' Type                (* array sized by its literal; literals only *)
            | 'mixed' '[' ']' Type              (* heterogeneous interface array *)
            | NamedType
            | ( 'varint' | 'varuint' ) '(' int_lit ')'    (* parameterized integer, §6.2 *)
            | 'buffer' [ '<' Type [ ',' BufferSize ] '>' ]
            | 'map' '[' Type ']' Type
            | 'func' Params [ Results | Type ]
            | [ Attributes ] 'extern' 'func' Params [ Type | 'void' ]   (* C function pointer, §6.13 *)
            | 'interface' '{' InterfaceBody '}'
            | [ Attributes ] ( 'struct' | 'union' ) '{' { FieldDecl } '}' .   (* anonymous struct/union, §6.7.3 *)
NamedType   = ( identifier | 'any' ) { '.' identifier } [ TypeArgs ] { '.' identifier } .
TypeArgs    = '<' Type { ',' Type } [ ',' ] '>' .
Dimension   = TernaryExpr .                     (* any expression except assignment/comma *)
BufferSize  = AdditiveExpr .                    (* includes unary expressions; parenthesize looser operators *)
Constraint  = [ '~' ] Type { '|' [ '~' ] Type } .
```

Notes:

- **Prefix binding.** Reading left to right, each modifier wraps everything
  after it: `[3][2]int` is an array of 3 elements, each an `[2]int`
  (`len(x) == 3`, `len(x[0]) == 2`); `[]*T` is a dynamic array of pointers;
  `*[]T` is a pointer to a dynamic array; `*[3]T` a pointer to a `[3]T`.
  Parentheses never group types (`(*T)[]` is not a type).
- Because nothing follows a complete type, arrays of any element type are
  written directly: `[]map[string]int` (array of maps), `map[string][]int` (map
  to arrays), `[]func() int` (array of functions), and `func() []int` (a function
  returning an array).
- **Removed postfix syntax.** A `[` or `*` directly after a complete type
  (`int[]`, `T[N]`, `T*`, `int*[]`), or a bracket after `buffer<T>`
  (`buffer<T>[N]`), is rejected as a syntax error; use prefix syntax instead
  (`[]int`, `[N]T`, `*T`, `[]*T`, `buffer<T, N>`). `ocean fix` (§15) rewrites
  legacy postfix types to prefix syntax.
- **Angle-bracket closing.** When closing type parameters or arguments, `>>` splits into two
  `>`, `>=` into `>` and `=`, and `>>=` into `>`, `>`, and `=`.
- **Casts** (`->`) accept, without parentheses, a single-token type (`int`,
  `MyType`, `any`), `varint(n)`/`varuint(n)`, `buffer<…>`, or a
  bracket-prefixed array type (`x->[n]int`);
  a following `*` is multiplication. Every other target must be parenthesized:
  `x->(*int)`, `x->(pkg.T)`, `x->(Box<int>)`.

### 3.4 Expressions

Operator precedence, highest first. All binary operators are left-associative;
prefix operators, ternary and assignment are right-associative.

| Level | Operators | Notes |
|---|---|---|
| Postfix | `x.f` `x.(T)` `x[i]` `x[a:b]` `f(args)` `f<T>` `T{…}` `x->T` `x++` `x--` | applied left to right |
| Unary (prefix) | `-x` `!x` `~x` `*x` `&x` `++x` `--x` `try x` | §9.12 |
| 10 | `*` `/` `%` | |
| 9 | `+` `-` | |
| 8 | `<<` `>>` | |
| 7 | `<` `<=` `>` `>=` | |
| 6 | `==` `!=` | |
| 5 | `&` | |
| 4 | `^` | |
| 3 | `\|` | |
| 2 | `&&` | |
| 1 | `\|\|` | |
| ternary | `c ? a : b` | `a` may be a comma expression; `b` is a ternary |
| assignment | `=` `+=` `-=` `*=` `/=` `%=` `^=` `&=` `\|=` `<<=` `>>=` | right-assoc, is an expression |
| comma | `a, b` | |

Consequences:

- The cast `->` is postfix and binds tighter than prefix operators:
  `*p->float` is `*(p->float)`; `-x->int` is `-(x->int)`.
- `&`, `^`, `|` bind more loosely than comparisons (as in C):
  `x & 3 == 3` is `x & (3 == 3)`.
- `x = y = 4` assigns 4 to both.

```
UnaryExpr   = Primary | TryExpr | ( '-' | '!' | '~' | '*' | '&' | '++' | '--' ) UnaryExpr .
TryExpr     = 'try' UnaryExpr .
Primary     = Operand { Postfix } .
Operand     = literal | identifier | '_' | 'any' | 'null'
            | '(' Expr ')'
            | '.' identifier                     (* contextual enum variant, §6.10.1 *)
            | 'extern' '.' identifier
            | FuncLit | MatchExpr
            | CompositeLit                      (* untyped: { ... } *)
            | 'mixed' '[' ']' Type [ CompositeBody ]
            | 'interface' '{' InterfaceBody '}' [ CompositeBody ]
            | 'map' '[' Type ']' Type CompositeBody
            | ArrayType [ CompositeBody ]        (* []int{...}, [n]T allocation, [...]T{...} *)
            | 'buffer' '<' Type [ ',' BufferSize ] '>' [ CompositeBody ]
            | [ Attributes ] ( 'struct' | 'union' ) '{' { FieldDecl } '}' CompositeBody
            | 'sizeof' '(' ( Type | Expr ) ')'
            | ('zero' | 'new' | 'make') '(' Type ')' .
ArrayType   = '[' [ Dimension | '...' ] ']' Type .
Postfix     = '.' identifier
            | '.' '(' ( Type | '.' identifier ) [ CompositeBody ] ')'  (* assertion / extraction *)
            | '.' '(' 'type' ')'                      (* only in a type-switch header *)
            | '[' Expr ']' | '[' [ Expr ] ':' [ Expr ] ']'
            | TypeArgs                                (* see disambiguation *)
            | '(' [ Arg { ',' Arg } [ ',' ] ] ')'
            | CompositeBody                           (* after a NamedType or VariantRef *)
            | '->' CastTarget | '++' | '--' .
Arg         = AssignExpr [ '...' ] .                  (* only the last argument may be spread *)
CompositeBody = '{' [ Entry { ',' Entry } [ ',' ] ] '}' .
Entry       = AssignExpr [ ':' AssignExpr ] .        (* all keyed or all positional *)
FuncLit     = 'func' Params [ Results | Constraint ] Block .
```

**Type-argument disambiguation.** In an expression, `<` after an identifier or
member expression is tried as a type-argument list. It is accepted as type
arguments only if the tokens parse as a comma-separated list of types closed by
`>` (nested type arguments may split `>>`, `>=`, or `>>=`, but the outer closing
`>` must not leave a pending split token) **and** the following token is one of
`( { [ ; , ) ] } . => ` or end of input. Otherwise `<` is the less-than operator.

**Array types in expressions.** An operand that starts with `[` is a type. With
a literal body it is a typed composite literal (`[]int{1, 2}`, `[3]int{1}`,
`[...]int{1, 2}`, `[]*Node{&n}`). Without a body, `[n]T` allocates a new dynamic
array of `n` zero-valued elements (`n` evaluated once). Neither `[]T` nor
`[...]T` alone is an allocation expression: `[]T` is a complete type (valid
without a body as a `sizeof` operand), and `[...]T` needs a literal body to
supply its length (§6.5). Likewise a bodyless `buffer<T, n>` expression inside
a function body (§13.2) allocates a block-scoped runtime-sized buffer view of
`n` zero-initialized elements—always yielding runtime-sized buffer type even
when `n` is a constant `N` (write `buffer<T, N>{…}` for a fixed-size
`buffer<T, N>` value, §6.8; bodyless `buffer<T, n>` allocations are rejected
outside a function body, §13.2)—and `buffer<T>{…}` / `buffer<const T>{…}` /
`buffer<T, N>{…}` are buffer literals. In `buffer<…>` only a buffer whose size
argument is present or that has a literal body is treated as a type in
expression position; a variable named `buffer` remains an ordinary value
(`buffer[1]`).

**`sizeof`.** Prefer the type form when the entire operand matches
`Type` (§3.3) and its type names resolve to types. Otherwise use the
expression form, as in `sizeof(x)` for a variable `x`. For this choice,
ignore parentheses enclosing the whole operand. Once a type is selected,
a type error does not trigger a retry as an expression.

In particular, `sizeof([2]int)` and `sizeof(([2]int))` both measure the
fixed array type. The same priority applies to `buffer<T, n>` (so
`sizeof(buffer<int, 4>)` is `4*sizeof(int)`, and `sizeof(buffer<int, 0>)` is
the compile-time error for a constant `buffer<T, 0>`, §8). Every
array dimension or buffer length written in a `sizeof` type operand
must be a constant length (§8). For a local variable `n`, both
`sizeof([n]int)` and `sizeof(buffer<int, n>)` are errors. A length
in this position cannot contain `try` (§8, §9.12). Neither form of `sizeof`
evaluates its operand.

In the expression form, use the static storage layout of the result.
A runtime-sized or length-erased array, a dynamic array and a
runtime-sized buffer each occupy one pointer-sized reference for
`sizeof`, including as fields or nested elements. This layout is fixed
for §8 even though the referenced contents can vary in length, unless
the `sizeof` operand contains `try` (§8).
For example, `sizeof(x)` for a local `x: [n]int` with nonconstant `n`
gives `sizeof(*int)`. A statically sized array includes its header and
elements (§6.5). A statically sized buffer includes its elements (§6.8).

With `p: buffer<int>` and `o: Optional<int>` in a function allowing
`try o`, both `sizeof(p -> [try o]int)` and
`sizeof(flag ? [try o]int : []int{})` give `sizeof(*int)`. Check the
cast, allocation and `try` statically. No length is evaluated, no
storage is allocated and no early return occurs (§9.1).

**`zero`, `new`, `make`.** `zero(T)` is always builtin syntax. `new(T)` is
builtin when the parenthesized content is a type. `make(T)` is builtin when `T`
begins with `[` or `map`. A variable named `zero` is still allowed elsewhere.

**Comma and simultaneous assignment.** In an expression list `a, b = x, y`, the
parser rewrites `targets , … = values , …` into a single simultaneous
assignment when every item before `=` is an identifier, `_`, index, member,
unary, or instantiation expression.

### 3.5 Statements

```
Statement  = Block | UseDecl | VarDecl ( ';' | TryElse ) | SimpleStmt ( ';' | TryElse )
           | IfStmt | ForStmt | SwitchStmt
           | MatchStmt | ReturnStmt | 'panic' AssignExpr ';' | 'return' 'panic' AssignExpr ';'
           | 'forward' 'panic' Statement | DeferStmt | LabeledStmt
           | 'break' [ identifier ] ';' | 'continue' [ identifier ] ';'
           | 'goto' identifier ';' | 'fallthrough' ';' | AsmStmt
           | '@' 'target' '(' TargetSelectors ')' '{' { Statement } '}'
           | [ Attributes ] ( TypeDecl | StructDecl | UnionDecl | EnumDecl | InterfaceDecl ) | ';' .
Block      = '{' { Statement } '}' .
SimpleStmt = Expr .
VarDecl    = Names ':' [ Type ] [ '=' AssignExpr { ',' AssignExpr } ]
           (* at least one of Type or '=' initializer; ':=' is ':' '=' *) .
TryElse    = 'else' [ '(' ( identifier | '_' ) ')' ] Statement .
Names      = ( identifier | '_' ) { ',' ( identifier | '_' ) } .
ReturnStmt = 'return' [ AssignExpr { ',' AssignExpr } ] ( ';' | before '}' ) .
DeferStmt  = 'defer' CallExpr ';' .
LabeledStmt = identifier ':' Statement .
```

- A `return` immediately followed by `}` needs no semicolon (`{ return }`,
  `{ return x }`).
- **Label vs. declaration.** `name : …` is a declaration if what follows the
  colon is `=` (i.e. `:=`) or a complete type followed by `;` or `=`.
  Otherwise it is a label. To label an ambiguous statement, use a block:
  `name: { … }`.
- `forward` is contextual: it is a keyword only when directly followed by `panic`.
- Named function declarations inside a function body parse but are rejected by
  the semantic checker (*unsupported*). Use a function literal assigned to a
  variable.
- `func` at statement start inside a function followed by `(` begins an
  expression statement (an immediately invoked literal).
- **`TryElse` attachment.** A `TryElse` clause is valid only when the preceding
  `VarDecl` or `SimpleStmt` has a single unparenthesized `TryExpr` as its sole
  initializer (`Names ':' [ Type ] '=' TryExpr TryElse`), as the sole right-hand
  side of a plain `=` or simultaneous `=` assignment (`Targets '=' TryExpr TryElse`),
  or as a standalone `try` statement (`TryExpr TryElse`). Parenthesized forms
  such as `(try o) else return;`, `x := (try o) else return;`, and
  `(x = try o) else return;`, as well as chained assignments
  `x = y = try o else return;`, are rejected. Inside `TryElse`, a `(` directly
  following `else` always begins the optional error-binding clause
  `'(' ( identifier | '_' ) ')'` (no valid diverging `Statement` begins with
  `(`). No trailing semicolon is required after `TryElse` because its
  `Statement` is already terminated by `;` or `}`. In
  `if (cond) x := try a else return;`, `else` attaches to `try a` (no `;`
  precedes `else`); in `if (cond) x := try a; else y();`, the `;` terminates
  the declaration so `else` attaches to `if`. A `use` declaration is rejected
  as the lone controlled statement of `TryElse`. See §9.12.4.

Remaining statement grammars are given in §10.

### 3.6 Attributes

```
Attributes    = Attribute { Attribute } .
Attribute     = TargetAttr
              | '@' identifier [ '(' AttributeArgs ')' ] .
TargetAttr    = '@' 'target' '(' TargetSelectors ')' .
AttributeArgs = TernaryExpr { ',' TernaryExpr } [ ',' ] .
```

Attributes attach compiler-checked metadata and modifiers to declarations,
fields, enum variants, grouping blocks, and specific type forms.

- **Lexical form.** No whitespace or comments may appear between `@` and the
  attribute name, and reserved keywords may not follow `@`. Empty parentheses
  (`@export()`) are syntax errors: omit `(...)` when an attribute takes no
  arguments.
- **Names and validation.** Attribute names are case-sensitive and live in a
  separate namespace from ordinary identifiers (`pack`, `align`, `export`,
  `target`, `thread_local`, etc. are ordinary identifiers everywhere outside
  `@...`). Unknown attributes, attributes on unsupported subjects, wrong
  argument counts or types, duplicate attributes (even with identical
  arguments, including stacking two `@target(...)` attributes on one subject),
  and conflicting attributes (such as `@export` with `@private`) are compile
  errors.
- **Order and arguments.** Attribute order has no semantic effect. Non-target
  arguments use `TernaryExpr` (so top-level commas separate arguments rather
  than forming a comma expression) and must evaluate at compile time:
  - String arguments (`@abi`, `@callconv`, `@symbol`, `@inline`, `@deprecated`)
    must be string literals.
  - Integer arguments (`@align(n)`) must be constant length expressions (§8)
    evaluating to a power of two from 1 through 4096, with no dependence on
    unresolved generic parameters and no layout cycle (such as
    `@align(sizeof(S))` on `S`).
  - `@target(...)` uses the dedicated `TargetSelectors` grammar (§4.8).
  Attribute syntax does not invoke functions or macros.
- **Attachment by position.** Attributes prefix the construct they modify.
  Newlines may separate attributes from their subject; a `;`, `}`, `)`, or EOF
  with no following subject is a syntax error.
  - On a struct/union field, attributes before the field name modify the
    **field** (`@align(16) first struct { x i32; };`), whereas attributes
    before the field's type modify the **type** (`second @align(16) struct { x i32; };`).
  - On a parameter, attributes before an anonymous record or `extern func` type
    modify that **type** (`func f(data @align(16) struct { x i32; })`).
  - Attributes on `type N T;` or `type Alias = T;` do not silently pass through
    to `T`: layout and ABI attributes (`@pack`, `@align`, `@abi`) are rejected
    on `type` definitions and aliases and must be written on the anonymous
    record type itself (`type V = @align(16) struct { x i32; };`).
  - Layout and ABI attributes are only valid on `struct`/`union` definitions
    (and `@pack`/`@align` on record fields); they are rejected on arbitrary
    types such as `@align(16) i32`, `@align(16) *T`, or `@align(16) ExistingType`.
  - Struct value parameters, enum record payload fields, interface
    `MethodSpec`s, and function literals (`FuncLit`) cannot themselves carry
    attributes (the *type* of a value parameter or payload field may still be
    an attributed anonymous record or `extern func` type, such as
    `struct S(c @pack struct { a u8; b u32; })`).
    Visibility (`@export`/`@private`) and `@deprecated` attributes are rejected
    on blank `_` fields and variables (individually or in a grouped declaration).
  - No attribute grouping blocks exist other than `@target(...) { ... }` (§4.8),
    which applies only when `{` directly follows a lone `@target(...)`.
- **Validation on excluded `@target` code.** Attribute syntax, attribute names,
  argument counts, duplicate attributes, and target selector validity are
  checked at parse time on all code regardless of build target. Semantic
  validation of other attributes on an excluded declaration (such as whether a
  `@callconv` is supported on the current target) runs only when the
  declaration is active.
- **Built-in attributes:**

  | Attribute | Valid subjects | Section |
  |---|---|---|
  | `@pack` | `struct`, `union`, record fields | §6.7.4 |
  | `@align(N)` | `struct`, `union`, record fields | §6.7.4 |
  | `@abi("vector" \| "transparent")` | `struct` (named or anonymous) | §6.7.4 |
  | `@export`, `@private` | Top-level decls (except `use`), methods, `extern`, `extern func`, named struct fields (both rejected on union/anonymous fields), enum variants | §4.5 |
  | `@target(selectors)` | `package`, top-level decls, imports, `{ ... }` blocks | §4.1, §4.8 |
  | `@callconv("...")` | `extern`, `extern func` decls and types | §6.13, §11.6, §11.9 |
  | `@symbol("...")` | `extern`, `extern func` | §11.6, §11.9 |
  | `@thread_local` | `extern` global variables | §11.6 |
  | `@inline("always" \| "never")` | Functions, methods, `extern func` | §11.1 |
  | `@deprecated`, `@deprecated("msg")` | Top-level decls (except `use`), methods, `extern`, `extern func`, named record fields, enum variants | §3.6 |
  | `@test` | Top-level functions in `_test.oc` files | §14 |

- **`@deprecated` / `@deprecated("msg")`.** Marks a declaration (other than
  `use`, §4.4.1), method, named
  record field, or enum variant as deprecated (rejected on anonymous-record
  fields, whose types are structurally interned). The optional argument must be
  a string literal. Every resolved source reference or callsite to a deprecated
  symbol—calls, type references, variable/constant reads or writes, address-of,
  aliases, type assertions, field accesses, keyed or positional composite
  literals, method calls, and patterns (§10.5.2, §10.9) or extractions—emits one standard
  compile-time warning pointing at the source use site (generic instantiations
  do not multiply warnings), including `"msg"` when provided. References inside
  the deprecated declaration's own body, inside another `@deprecated`
  declaration, or in a method's own receiver type for a deprecated receiver
  type do not emit a warning. `@deprecated` does not affect type identity or
  compilation success.

---

## 4. Packages, modules, and program structure

### 4.1 Packages and files

- A **package** is all `.oc` files in one directory (not subdirectories). A
  build location may be a directory or a `.oc` file; a file selects its
  containing directory.
- Every file in the directory must have the same package name. The package name
  must be an ASCII identifier (`[A-Za-z_][A-Za-z0-9_]*`).
- **File selection:**
  - Files ending `_test.oc` are excluded from ordinary builds (§14).
  - A file whose `package` declaration carries `@target(...)` (§4.8) is included
    only when its target selectors match the build target (for example,
    `@target(native) package foo;` or `@target(wasm) package foo;`). Only
    `@target(...)` is valid on `package` (any other attribute on `package` is a
    compile error on every target). Non-matching files are parsed for syntax,
    checked for matching package name and valid attribute/selector syntax, and
    excluded **before import loading** and name resolution. Files without
    `@target` on `package` are included on every target.
  - If a package has at least one non-test file and all of them are excluded on
    the current build target, building or importing that package on that target
    is a compile error (test-only directories with no non-test files remain
    valid for `ocean test` and `ocean check`); `ocean check --all-targets` and
    `./...` test discovery skip targets where a package has no active files.
  - Within a file, `@target` declarations, imports, and blocks (§4.8) select
    code per target.
  - Only regular files are read.
- Files are processed in byte-wise lexicographic order of path.
- Package-level declarations (functions, types, structs, enums, interfaces,
  global variables) are shared across all files of the package. Two package-level
  declarations with the same name (in any files) are an error.
- **Imports are file-scoped** (§4.4). `extern` declarations are package-wide
  (§11.6).
- A directory with no Ocean sources is an error.

### 4.2 Modules

A directory containing `ocean.mod` is a module root. The nearest enclosing
`ocean.mod` (searching upward) defines a package's module. Format (line based,
`//` or `#` comments, tokens may be quoted, `;` treated as whitespace):

```
module <module-path>
ocean <version>                       // accepted without version enforcement
require <module-path> <version>
require (
    <module-path> <version>
    ...
)
replace <module-path> [<version>] => <directory-or-module> [<version>]
replace (
    ...
)
link <library-or-file>...
link (
    <library-or-file>...
)
```

The root module’s `replace` directives apply throughout the dependency graph.
Dependencies’ `replace` directives are ignored.

A module path consists of `/`-separated non-empty segments of
`[A-Za-z0-9._~-]`, excluding `.` and `..` segments.

`link` adds inputs to the final link of every executable that uses a package
of the module (directly or through dependencies). Each word is either:

- a **file in the module**: a word containing `/` or ending in `.o`, `.obj`,
  `.a`, `.lib`, `.so` (or `.so.N`), `.dylib`, `.bc`, or `.ll`, relative to the
  module root (`link libs/ray.o`). It must exist and stay inside the module
  (no absolute paths, `..` segments, or symlinks leading out); or
- a **library name** of letters, digits, `_`, `-`, `+`, and `.`, linked as
  `-l<name>` (`link raylib`).

Linker options (anything beginning with `-`) are rejected, so a dependency can
add libraries and its own files but cannot otherwise change how the program is
linked; options for one build go on the command line (`-ldflags "-lname -Ldir"`,
§15).
Inputs are passed after the program's object, so that every package's
libraries come before those of each package it depends on, as a one-pass
static link requires: walking the packages from dependents to dependencies,
each places its module's inputs (once for consecutive packages of one
module). A module whose packages sit on both sides of another module in the
import graph (one of its packages imports that module, which imports another
of its packages, or two of its packages are imported at different depths)
therefore has its libraries listed more than once, around that module's. A
library a module's `link` directives name again is listed again there
(`link support consumer support`, for a `consumer` that needs `support`).
A library repeated with nothing in between is listed once, and an object file
(`.o`, `.obj`, `.bc`, `.ll`), which the linker includes whole wherever it is
listed, appears only at its first position. Library builds (§4.6) ignore `link`: the program that
links the library links them.

### 4.3 Import resolution

An import path `P` from a package in module `M` resolves to the first of:

1. If `P` equals or begins with `M`'s module name followed by `/`: the corresponding
   directory under `M`'s root.
2. If `M.root/P` is a directory: that directory (module-relative import).
3. The standard library: `$OCEAN_SRC/P` if `OCEAN_SRC` is set, otherwise
   `<compiler-executable-dir>/../src/P` if that directory exists, otherwise
   `/usr/local/lib/ocean/src/P`.
4. An external module: the longest `require`/`replace` entry in `ocean.mod` that is
   a prefix of `P` (or, if none matches and the first segment of `P` contains
   `.`, the first up to three `/`-separated segments at version `latest`).
   Unknown external modules are **not** automatically fetched
   during compilation (`build`, `check`, or `test`); declare and fetch remote
   dependencies explicitly via `ocean fetch` (§15). A `replace` to a path
   starting with `.` or `/` uses that local directory (relative to the module
   root); otherwise the module is resolved from
   `<cache-root>/<module>@<version|latest>` (where `<cache-root>` is
   `$OCEAN_MOD_CACHE`, or `$HOME/.cache/ocean/modules`, or
   `$LOCALAPPDATA/.cache/ocean/modules` on Windows; failing if none is set
   rather than falling back to `/tmp`) and verified
   against the root project's `ocean.sum` (deterministic SHA-256 checksum over
   the sorted relative file paths and file contents, excluding `.git/`).
   A slash in a version is encoded as `%2F` in the cache directory name.
   Compilation refuses to run if any external dependency is missing from the cache, absent from
   `ocean.sum`, or modified since download. The fetched module must contain
   `ocean.mod` declaring the expected name (unless replaced).

Otherwise resolution fails. **Import cycles are errors.**

### 4.4 Import bindings

- All active imports bind throughout the file, regardless of position
  and subject to ordinary shadowing. In particular, `use math.Sqrt;`
  may precede `import "math";`. A `use` binding itself begins only after
  its declaration (§4.4.1).
- The import name defaults to the imported package's declared name; when the
  imported directory is itself a module root, the default is the last segment of
  the import path.
- `import h "path"` / `import "path" as h` binds the name `h`.
- `import . "path"` makes the package's **exported** names (except externs, §4.5) usable unqualified in
  this file. If two dot imports provide the same name it is an error ("ambiguous").
  Names declared in the current package take precedence over dot-imported names.
- `import _ "path"` loads the package (it is initialized) without binding a name.
- Duplicate import names in one file are errors; an import name equal to a
  package-level declaration name is an error.
- A qualified reference is `name.Member` (expression) or `name.Type` (type). A
  local variable with the same name as an import shadows the import.

#### 4.4.1 Bringing names into scope with `use`

```
UseDecl   = 'use' UseSource '.' ( UseItem | '{' UseItem { ',' UseItem } [ ',' ] '}' | '*' ) ';' .
UseSource = identifier [ '.' identifier ] [ TypeArgs ] .
UseItem   = identifier [ 'as' identifier ] .
```

At the start of a top-level declaration or statement, `use` followed by
an identifier introduces this form. Elsewhere `use` is an ordinary
identifier, as in `struct Options { use bool; }`. The last dot before the
item, group or star separates it from the source.

```ocean
import "math";
use math.{Sin, Cos as cosine};

func length(x, y float) float {
    use math.Sqrt;
    return Sqrt(x*x + y*y);
}

func wave(x float) float {
    use math.*;
    return Sin(x) + cosine(x) + math.Cos(x);
}
```

- Resolve the source once in the environment immediately before the
  declaration. It must name a bound package import (without type arguments)
  or an accessible enum type, optionally package-qualified. A package
  supplies the declarations accessible as `pkg.name`, including exported
  externs. An enum supplies its accessible variants. For example,
  `use graphics.Color.{Red, Blue};`
  makes `Red` denote `graphics.Color.Red`. Methods, fields and the package's
  own import and `use` bindings are never members of these sets.
- A single item or group binds each selected member under its name or its
  `as` name. Missing and inaccessible members are errors. A star selects
  every eligible member under its own name, without recursion. There is no
  wildcard alias, exclusion, or mixing of a star with named items. Apply
  target filtering (§4.8) before determining the set.
- Bindings take effect together immediately after the semicolon through
  the end of the enclosing file or block (§5.1). At file scope the only
  permitted attribute is `@target`. In a function, use a statement list
  (including an active `@target` block), never a header or a lone controlled
  statement. A binding introduces no runtime action, package dependency,
  initialization, storage, or re-export. Original qualified names remain
  usable under the usual shadowing rules.
- Apply the same duplicate-name rules to single, grouped and wildcard
  bindings. Reject duplicate bound names in one scope even for the same
  declaration or unused names. At file scope also reject collisions with
  imports (including dot-imported names) or package declarations. In a
  block the bindings can shadow outer names. For example, `use math.*;`
  and `use math.Sin;` in the same block conflict, while `use math.Sin as s;`
  can coexist with the star if `s` is free. Ordinary restrictions on
  declared names (§2.3) apply to the bound name for its kind.
- A binding denotes the selected declaration, with its original identity,
  mutability, calling convention and visibility. Use sites have the semantics
  of qualified references even if the source name is subsequently shadowed.
  A variant selected from a generic enum retains its qualifier, including
  any explicit arguments. When the source names a generic enum without
  arguments, retain the bare qualifier even if all parameters have defaults.
  Select the specialization at each reference, first from context (§6.10.1)
  and otherwise from defaults (§6.15). An explicit list, or an alias of
  an already specialized type, fixes the specialization at the declaration.
  Explicit selections and subsequent references count
  separately for deprecation (§3.6). A star itself does not reference each
  member for warnings.

### 4.5 Exports and visibility

Visibility is determined by explicit `@export` / `@private` attributes, falling
back to the default capitalization (or `extern`) rule:

1. `@export` explicitly makes the declaration accessible from other packages.
2. `@private` explicitly makes the declaration package-private (accessible only
   within its declaring package).
3. With neither attribute, the default applies:
   - Top-level functions, global variables, types, structs, unions, enums,
     interfaces, methods, and enum variants are exported iff their first code
     point is a Unicode uppercase letter (§2.2).
   - `extern` declarations (§11.6) and `extern func` definitions (§11.9) are
     package-private by default regardless of capitalization.
   - Struct and union fields are exported by default (accessible from any
     package) unless marked `@private`. Enum record payload fields are not
     access-controlled and are accessible wherever their variant is.
4. Combining `@export` and `@private` on the same declaration is a compile error.

- **Valid subjects.** `@export` and `@private` may be attached to package-level
  functions, types, structs, unions, enums, interfaces, variables, constants,
  method declarations, `extern` declarations, `extern func` definitions, enum
  variants, and named struct fields. Both `@export` and `@private` are rejected on **union
  fields** (whose overlapping members share storage) and on **anonymous-record
  fields** (keeping anonymous structural identity and C mirror matching
  package-independent).
  Both are rejected on `use` declarations (§4.4.1), interface method
  signatures (§6.11), local variables, local type declarations, parameters,
  results, and blank `_` declarations. On grouped declarations
  (`@private a, b: int;` for variables or `@private a, b int;` for fields), the
  attribute applies to every declared name.
- **No propagation.** Exporting a container (such as `@export struct conn { ... }`)
  does not automatically export its lowercase methods or `@private` fields;
  making a container `@private` does not change its fields' own visibility rules
  (though external packages cannot name the private type directly). A defined
  type `type N pkg.T;` does not transfer ownership of `pkg.T`'s `@private`
  fields to the defining package of `N`.
- **Linker visibility is separate.** `@export` and `@private` control Ocean
  package visibility only; they never change C/object-file symbol linkage (a
  `@private extern func` still defines its global C symbol and library entry
  point, §11.9).
- **Exported `extern` / `extern func`.** An `@export extern` declaration or
  `@export extern func` definition is accessible from other packages as
  `pkg.name` or a `use` binding for it (§4.4.1), whatever its capitalization.
  A dot import excludes both kinds of extern.
  The declaring package always uses `extern.name`. Ocean visibility does
  not affect access through the C symbol from C or other `extern` declarations.
- **Private struct fields.** A field marked `@private` on a named struct is
  accessible only within the package that defines the struct:
  - External packages cannot read, write, or take the address of a `@private`
    field.
  - External packages cannot name a `@private` field in a keyed composite
    literal, nor construct a struct containing any `@private` field using a
    positional composite literal (whether typed or untyped `{...}`, including
    inside `case`, `==`, map keys, or nested literals). Empty literals `S{}`
    (subject to value-parameter rules, §6.7) and keyed literals that omit
    private fields are permitted; omitted private fields follow §9.6
    (ordinary fields are zero-initialized, and omitted private array fields
    whose type has runtime dimensions at any depth—such as `[n]int` or
    `[2][n]int`—evaluate their declared runtime dimensions; note that
    `t == S{Public: 1}` compares `t`'s private fields against those values).
  - Value conversions `x -> T` cannot bypass `@private` (§7.5), and a `union`
    cannot declare a field whose type (at any nesting depth) contains a
    `@private` field inaccessible to the union's declaring package (§6.7.2);
    raw pointer casts (`*T -> *U`) remain unchecked unsafe memory casts.
  - Private fields still participate in memory layout, size, alignment, copying,
    ownership, equality, and hashing.
  - **Reflection and JSON.** Reflection is an explicit inspection exception to
    `@private`: `reflect.Field` carries an `Exported bool` flag and
    `reflect.Fields` continues to report all fields and their values (including
    `@private` fields, with `Exported: false`). `encoding/json` serializes a
    field iff `field.Exported` is true and the field name begins with an
    uppercase letter (`@private` excludes an uppercase field from JSON, while
    `@export` on a lowercase struct field does not override `encoding/json`'s
    uppercase convention).
- **Unexported enum variants.** Outside the declaring package an inaccessible
  variant cannot be selected, constructed, brought into scope, extracted,
  tested or named in a pattern. This includes lowercase variants without
  `@export`. A match on such an enum needs a default for exhaustiveness
  (§10.9). `zero(E)` still yields variant 0 even if it is private.
- Referencing an unexported or nonexistent member is a compile error.
- The built-in `Error`, `Result` and `Optional` types and all their variants
  and methods are public regardless of capitalization.

### 4.6 Program kinds

- If the root package is named `main`, the build is an **executable**; the
  package must declare `func main()` or `func main() int` (any other result type
  is rejected). A `main` function in an imported package is an ordinary function.
- Any other root package builds a **library** object; it cannot be `run`.
  A library's C entry points are its `extern func` definitions (§11.9).

### 4.7 Built-in names and shadowing

The universe scope contains `Error`, `Result` and `Optional` (§6.12). Ordinary
declarations can shadow those names (§5.1). References in built-in declarations
always resolve in the universe scope. Rules specific to a built-in type
follow its identity through aliases. A new definition or a same-named
declaration does not acquire these rules.

### 4.8 Conditional compilation (`@target`)

```
TargetSelectors = TargetSelector { ',' TargetSelector } [ ',' ] .
TargetSelector  = [ '!' ] ( Arch [ '/' Platform ] | Platform | 'native' ) .
Arch            = 'x86_64' | 'aarch64' | 'riscv64' | 'wasm' .
Platform        = 'linux' | 'macos' | 'windows' | 'js' .
```

```ocean
@target(native)
package os;

@target(linux)
extern *i32 __errno_location();

@target(macos)
extern *i32 __error();

@target(aarch64/linux, riscv64) {
    pageSize := 65536;
}

@target(!windows) {
    sep := '/';
}
```

`@target(selectors)` selects code for some build targets only. It may be
attached to:
- the `package` declaration (selecting the entire file, §4.1),
- any top-level declaration or `import` declaration, or
- a grouping block `@target(selectors) { ... }` (at file scope holding
  declarations and imports, or inside a function body holding statements).

`@target` is not valid on individual struct/union fields, enum variants, or
function parameters.

It applies when some positive selector matches the build target (or it has none)
and no negated selector does: `@target(linux, macos, !aarch64)` is (Linux or
macOS) and not AArch64. `Arch/Platform` matches that exact target (as in `asm`,
§10.13) and must be a supported one; `native` matches every non-Wasm target.
Unknown selectors are errors.

- Code that does not apply is parsed (it must be syntactically valid, and its
  attribute syntax, attribute names, argument counts, duplicates, and target
  selectors are validated at parse time) and then dropped **before import
  loading**, name resolution, and target-dependent semantic validation (so an
  excluded `import` or `_` import is not loaded or initialized, and a
  target-specific `@callconv` on an excluded declaration is not rejected on
  other targets).
- Grouping blocks open **no scope**: the contents of an applying block belong to
  the enclosing file or statement list, as if written there. Two blocks or
  declarations that never both apply may declare the same name. When a
  `@target(...) { ... }` block is used as the single body of `if`, `for`, and
  similar statements, its condition still applies: if it matches, its statements
  form the body block; if it does not match, it behaves as an empty block `{}`.
- `@target` blocks and declarations nest: an inner construct applies only when
  both outer and inner `@target` conditions match. Stacking two `@target(...)`
  attributes on the same declaration is a duplicate-attribute error (use a
  combined selector such as `x86_64/linux` or nested `@target` blocks instead).
- `ocean check --all-targets` checks the package once per supported target
  (§15), skipping targets where all files of the package are excluded (note that
  contradictory selectors such as `@target(linux, !linux)` are never active on
  any target).

---

## 5. Declarations and scope

### 5.1 Scopes

Scopes nest: universe → package → file (imports and file-level `use`) → function →
blocks. A block is introduced by `{…}`, and also implicitly by `if`, `for`,
`switch`, `match`, each `case`/match arm, each `try ... else` clause (§9.12.4),
and each function body.

- Within one scope, two declarations with the same name are an error
  ("duplicate declaration"). An inner scope may shadow outer names.
- `_` declares nothing.
- **Order within a block.** Structs, type declarations, enums, and
  interfaces declared in a block are visible throughout that block (they are
  pre-declared). Variables are visible only after their declaration.
- **Package scope.** All package-level names are visible throughout the package
  regardless of order. Global variables may reference each other in any order
  (see §13.2 for runtime values). If a global's type cannot be inferred because
  of circular inference, it is an error; give it an explicit type.
- Function parameters, named results, and the receiver share the function scope;
  duplicates among them are errors.

### 5.2 Predeclared value-like identifiers

`true` and `false` (type `bool`) and the builtin functions `len`, `free`,
`delete`, `recover` are predeclared in universe scope and recognized only when
no user declaration of that name is in scope; a local variable named `len` (or
`true`) shadows the predeclared name.

### 5.3 Variable declarations

```
x := expr;                 // inferred type
x: T;                      // zero-initialized (§7.6)
x: T = expr;
a, b := e1, e2;            // one initializer per name
a, b := f();               // one multi-result call supplies all
v, ok := m[k];             // checked forms (§9.4, §9.8)
_, y := f();
```

- With no initializer, the variable holds the zero value of `T`.
- Inference rules: an untyped integer literal infers `int`; a float literal
  `float`; a string literal `string`; an untyped composite literal infers a
  fixed array (§9.6); `null` cannot be inferred and requires an explicit
  nullable type (`Optional<T>` or interface, including `any` and boxed
  type-list interfaces).
- Declaring a variable directly with type `array<T>`, unsized `buffer<T>`, or a
  struct with value parameters (§6.7) without an initializer is an error (a
  type-parameter variable `x: T;` is permitted and initializes to `zero(T)`,
  §7.6). A variable declared explicitly with a runtime-sized buffer type
  (`x: buffer<T, n>;`) cannot have an initializer (inferred declarations from
  runtime-sized buffer expressions such as `v := p->buffer<T, n>;` or
  `w := buffer<T, n>;` are permitted, §6.8).
- `void` is never a variable type.

---

## 6. Types

### 6.1 Overview

| Category | Spelling |
|---|---|
| Signed integers | `i8`, `i16`, `i32`, `int` (= `i64`) |
| Unsigned integers | `u8`, `u16`, `u32`, `uint` (= `u64`) |
| Parameterized integers | `varint(n)` (signed), `varuint(n)` (unsigned), 1 ≤ n ≤ 8,388,608 |
| Floating point | `f16`, `bf16`, `f32`, `float` (= `f64`), `f80` (x86 only), `f128` |
| Complex | `complex<T>` for each float type but `bf16`; `complex64`, `complex128` (§6.2.2) |
| Boolean | `bool` |
| String | `string` |
| No value | `void` (only as an extern result or `*void`) |
| Dynamic interface | `any` (= `interface{}`) |
| Pointer | `*T` (arrays of pointers: `[]*T`, `[N]*T`) |
| Fixed array | `[N]T`, `[n]T` (runtime length), `[...]T` (literals only) |
| Length-erased array | `array<T>` |
| Dynamic array | `[]T`, `mixed []I` |
| Raw buffer | `buffer<T, N>`, `buffer<T, n>`, `buffer<T>` (unsized), `buffer` (family) |
| Map | `map[K]V` |
| Struct | `struct Name<…>(…) {…}` declarations |
| Enum | `enum Name<…> {…}` declarations |
| Interface | `interface Name<…> {…}` declarations, `interface {…}` literals |
| Function | `func(P…) R`, `func(P…) (R1, R2)` |
| Defined/alias | `type N T`, `type N = T` |

`i64`/`int`, `u64`/`uint`, and `f64`/`float` are identical pairs. The table
above is the complete set of built-in scalar types; there are no `byte`
or `rune` types (those names are ordinary identifiers, and a program may
declare them, e.g. `type byte = u8;`). Using an undeclared `byte` or `rune` as
a type is an "unresolved type" error.

Structs cannot be indexed.

### 6.2 Numeric types

- Integers are two's complement with the stated width. `bool` is 1 bit of
  information.
- `float` is IEEE-754 binary64; `f32` binary32; `f16` binary16 (C's
  `_Float16`); `bf16` bfloat16 (C's `__bf16`: binary32's sign and 8-bit
  exponent with a 7-bit fraction). `f16` and `bf16` occupy 2 bytes, aligned
  to 2.
- `f128` is IEEE-754 binary128 (C's `_Float128`, and `long double` on AArch64
  Linux, RISC-V and WebAssembly), on every target. `f80` is the x87 80-bit
  extended format (C's `long double` on x86-64, MinGW included: a 64-bit
  significand with an explicit integer bit and binary128's exponent range),
  only on x86 targets: naming it elsewhere is a compile error. Both occupy 16
  bytes, aligned to 16 (`f80` uses 10 of them). Their arithmetic is native
  where the hardware has it (x87 for `f80`) and otherwise calls the C
  toolchain's soft-float routines (compiler-rt or libgcc, such as `__addtf3`),
  which a WebAssembly host must supply.
- When both operands are `f16` or both are `bf16`, arithmetic is done in
  `f32` and each result is rounded back to the operand type. Comparisons
  compare the exact values.
- Mixing float types in an operation gives the wider type (`f16` with `f32`
  is `f32`, `float` with `f80` is `f80`, `f80` with `f128` is `f128`); `f16`
  with `bf16` gives `f32`, which holds both exactly. Type an untyped
  floating literal by §7.4 before applying these rules.
- Arithmetic on integers **wraps** modulo 2ⁿ of the operation's type.

#### 6.2.1 Parameterized integers: `varint(n)` and `varuint(n)`

`varint(n)` is a signed two's-complement integer of exactly `n` bits, including
the sign bit, with range −2ⁿ⁻¹ through 2ⁿ⁻¹−1. `varuint(n)` is unsigned, with
range 0 through 2ⁿ−1. The width `n` must be an integer literal from 1 through
8,388,608; a name, constant expression, or out-of-range width is a syntax error.

```
small: varint(4) = -3;
counter: varuint(256) = 0;
mask := 0xff->varuint(12);
```

- **Identity.** Each width and signedness is its own built-in type.
  `varint(32)` is not identical to `i32`, and `varint(64)` is not identical to
  `int`. They interconvert implicitly by the ordinary integer widening rules
  (§7.2): `varint(32)` and `i32` are mutually assignable, as are `varint(64)` and
  `int`, `i8` is assignable to `varint(8)`, and `varuint(8)` to `varint(9)`.
- **Named types.** `type nibble varint(4);` defines a distinct type, converted
  with `3->nibble` and `x->int`. Untyped literals do not convert to it
  (§7.2). An alias `type nibble = varint(4);` is identical to `varint(4)`.
- **Storage.** A value occupies the target ABI's allocation size and alignment
  for an `n`-bit integer, which is always whole bytes. On x86-64,
  `sizeof(varint(1))` and `sizeof(varint(4))` are 1, `sizeof(varint(12))` is 2,
  `sizeof(varint(24))` is 4, `sizeof(varint(65))` is 16, and
  `sizeof(varuint(256))` is 32.
- **Arithmetic** wraps at the type's width: a `varint(4)` holding 7 becomes −8
  after `++`, and a `varuint(4)` holding 15 becomes 0. `varuint` division,
  remainder, comparison, and `>>` are unsigned. Result types are given in §9.2.
- **Conversions.** Widening sign-extends `varint` and zero-extends `varuint`.
  Narrowing requires `->` and truncates to the low `n` bits
  (`300->varint(8)` is 44). Signed to unsigned always requires a cast.
- **Containers.** Parameterized integers may be array, dynamic-array, pointer,
  map, and buffer elements (`[3]varint(4)`, `[]varuint(8)`, `*varint(12)`), and
  struct fields, including bitfields (§6.7.1).
- **Boxing.** Boxing in `any` preserves the exact type, so `boxed.(varuint(128))`
  recovers it, and boxed values are copied with the box. A type guard for a
  parameterized integer must name an exact width, such as `case varuint(128):`.

#### 6.2.2 Complex numbers: `complex<T>`

`complex<T>` is a complex number whose real and imaginary parts are of float
type `T`: `f16`, `f32`, `float`, `f80` (x86 only) or `f128` (not `bf16`, which
C has no complex form of). `complex64` is `complex<f32>` and `complex128` is
`complex<float>`. It is the builtin struct `struct complex<T> { re T; im T; }`,
so it is laid out as two `T`s (`complex128` is 16 bytes, aligned to 8), and
copies, zero values (`0 + 0i`), boxing, type assertions, map keys and C
interop work as for that struct; the fields `re` and `im` are visible.

```ocean
a := complex(1.0, 2.0);          // complex128: 1 + 2i
b: complex64 = complex(0.5, -1.0);
c := a * a / complex(0.0, 1.0);  // complex(re, im) beside a complex takes its type
r := real(c); i := imag(c);      // float parts
z: complex128 = 2.5;             // a real literal is the real part: 2.5 + 0i
w := b -> complex128;            // part by part; also from a real number
```

- `complex(re, im)` builds one: both parts take the destination's part type,
  or a typed part's type (the wider of two float types), or `float`.
  `real(z)` and `imag(z)` give the parts.
- `+`, `-`, `*`, `/` and unary `-` work on two operands of the same complex
  type, or one complex and one value of its part type (or an untyped literal),
  which is promoted with a zero imaginary part. `==` and `!=` compare both
  parts as floats (a NaN part is unequal; `-0.0` equals `0.0`); complex
  numbers are not ordered, and `%` and bit operators do not apply.
- Arithmetic is done part by part in `T` (in `f32` for `complex<f16>`, each
  result rounded back): the textbook product, and power-of-two prescaled Smith's
  quotient, which avoids overflow and subnormal underflow on finite quotients
  without extra rounding on ordinary values. Unlike C's Annex G, a NaN result is
  not recovered as an infinity.
- `x -> (complex<U>)` converts a complex number part by part, or a real number
  with a zero imaginary part; a typed real value is not converted implicitly.
- Through extern functions (§11.6) `complex<T>` is C's `T _Complex`
  (`float _Complex`, `double _Complex`, and `long double _Complex` as
  `complex<f80>` on x86-64 or `complex<f128>` on AArch64 Linux, RISC-V and
  WebAssembly), passed and returned as Clang does on every target.

### 6.3 Strings

`string` is an immutable sequence of bytes. It is a heap-backed dynamic array
of `i8` (§6.6) whose capacity always equals its length.

- `len(s)`, `s.length`, `s.capacity`, `s.size` all give the byte count.
- `s[i]` reads the byte at `i` as an `i8` (signed), with bounds checking.
- Strings cannot be mutated: element assignment, `&s[i]`, `s.data = …`,
  `&s.data`, `append`, `prepend`, `add`, `remove`, `pop`, and compound
  assignments other than `=` and `+=` are errors. `s.data` has raw type
  `buffer<i8>`, or `buffer<const i8>` when the string is immutable storage or
  reached through a read-only path (`*const T`, `buffer<const T>`,
  value-parameter field, enum payload; §6.4, §6.7, §6.10, §6.16), except that
  `.data` passed directly as an `extern` argument is `buffer<i8>` (an isolated
  copy, §11.6). Writing through `s.data` into the string's own storage is
  undefined behavior (§13.4); a C callee may write into the isolated copy it
  receives when `.data` is passed directly as an `extern` argument (§11.6).
- Reassignment and `+=` produce a new independent string.
- The built-in value method `String() string` returns the receiver unchanged,
  including embedded NULs. It participates in ordinary method lookup,
  interface satisfaction, generic constraints and dynamic dispatch. Thus
  `string` implements `Error` (§6.12). Aliases share this method. A distinct
  type defined over `string` and the type `[]i8` do not inherit it.
- `string` and `[]i8` are mutually assignable and convertible; conversion copies
  bytes (a mutable copy never aliases the string).
- Comparisons: see §9.3.

### 6.4 Pointers

`*T` points to a value of type `T`. `*void` is an untyped address.

- Pointers are **non-owning** (§12).
- `ip: *int = 5;` initializes a pointer to address `0x5`. An integer
  initializer in a declaration with an explicit pointer type supplies the
  address. An explicit cast can also supply an address, as in
  `ip := 5->(*int);`. Neither form allocates storage. Subsequent assignments
  and function arguments require an explicit cast for integer addresses.
- For a pointer `p` to a sized type and an integer `n`, `p + n`, `n + p`,
  and `p - n` offset the address by whole elements and preserve the pointer
  type. `p += n`, `p -= n`, `++`, and `--` update the pointer in place.
  Pointer arithmetic does not check bounds.
- Subtracting two pointers of identical type into the same array, including its
  one-past-the-end address, gives their signed difference in elements as an
  `int`. The element size must be nonzero. Only dereference pointers to live
  elements.
- Raw pointers (`*T` and `*void`) are **non-nullable**: `null` is not
  assignable to or comparable with `*T` (use `Optional<*T>`, §6.12). Pointers
  compare with `==`/`!=`.
- An uninitialized pointer (or `zero(*T)`) is the **zero address** (`0x0`),
  which is a valid machine address (e.g. on microprocessors and flat-memory
  targets) and corresponds to C `NULL` when passed to `extern` functions.
- Mutable `*T`, mutable unsized `buffer<T>`, and `extern func` types (§6.13)
  convert implicitly to `*void` in assignment, arguments, returns, comparisons,
  and ternaries; the reverse requires a cast. This does not apply through more
  levels of indirection (`**T` ↛ `**void`).
- Pointers or buffers whose pointee/element type (ignoring `const`, and
  following defined types to their underlying type) is `string` (`*string`,
  `*const string`, `buffer<string>`, `buffer<const string>`,
  `buffer<string, M>`, `buffer<string, m>`, or pointers/buffers to a defined
  type over `string`) and pointers or buffers whose pointee/element type
  (ignoring `const`, and following defined types to their underlying type) is
  any other non-`void` type (whether mutable or `const`, such as `*[]i8`,
  `*const []i8`, `*i8`, `*const i8`, `buffer<i8>`, `buffer<const i8>`,
  `buffer<i8, N>`, `buffer<i8, n>`) are not inter-convertible in either
  direction even with a cast (casting through `*void` or `*const void` is
  unaffected).
- Member access through a pointer auto-dereferences: `p.field`, `p.method()`.

**Read-only pointers.** `*const T` points to a `T` that cannot be changed
through it, and `buffer<const T>` is an unsized buffer of such elements; they
are C's `const T *`. The pointee is read-only through them, not immutable:
other paths may still change it, and reads see the current value.

- Through a `*const T` or `buffer<const T>`, nothing can be assigned,
  incremented, copied into (`.data = {...}`), appended to, or freed, and
  pointer-receiver methods cannot be called: `p.x = 1`, `*p = v`, `b[i] = v`,
  `p.arr[0] = 1`, `p.bump()` and `free(p)` are compile errors. Reading,
  dereferencing to a copy (`v := *p;` is a mutable `T`), value-receiver
  methods, slicing, and pointer arithmetic (which keeps the type) are allowed.
- What the pointee holds by value is read-only too (`&p.x` is a `*const int`),
  but const is shallow (§6.16): a pointer field `p.q` is an ordinary `*U`.
  Member access follows the last pointer of a chain, so given `pp **const S`,
  `pp.x` is read-only, and given `pp *const *S` it is not (only `*pp` is).
  Likewise, `.data` of an array, dynamic array, or string accessed through a
  `*const T` or `buffer<const T>` (such as `p.data`, `p.arr.data`, `p.xs.data`,
  or `b[i].arr.data`) has read-only type `buffer<const E>` (except that a
  string's `.data` passed directly as an argument of an `extern` call is
  `buffer<i8>`, since the call receives an isolated copy, §11.6).
  An addressable sized buffer accessed through a `*const T` or `buffer<const T>`
  (such as `p.buf` for `p: *const Holder`; non-addressable map entries such as
  `p.m["k"]` cannot decay or form address casts per §6.8/§7.5 and follow §6.8's
  call-scoped temporary copy rule when passed to `buffer<U, N>` parameters) is
  read-only storage: it converts implicitly
  only to `buffer<const U>` (not to mutable `buffer<U>`), cannot be cast
  directly with `->` to a mutable pointer, buffer view, or `extern func` type
  (unsized `buffer<V>`, fixed `buffer<V, N>`, runtime-sized `buffer<V, n>`,
  `*V`, `*void`, or `extern func(...) ...`; read-only reinterpretation such as
  `buffer<const V>`, `*const V`, `*const void`, integer address casts, and
  non-aliasing value/copy conversions such as same-type identity casts
  (`-> buffer<U, N>`), defined-type buffer copies, or `-> [N]V` / `-> [n]V`
  array copies are permitted under §7.5; dropping const via pointer/buffer
  reinterpretation to obtain a mutable pointer, buffer view, or `extern func`
  requires casting through a read-only pointer/buffer first per the next
  bullet, though unchecked integer address round trips remain permitted under
  §7.5), and cannot be passed directly to any Ocean or C parameter of
  sized `buffer<U, N>` type or as a C variadic argument (§11.6), since either
  passes a mutable pointer to the caller's storage (§6.8); copy it to a mutable
  local first (or pass `b -> buffer<const U>` to a C variadic; `&b` is allowed
  only for `const` and `*const` storage, not value-parameter or enum-payload
  fields, §11.6).
- `*T` converts implicitly to `*const T`, `buffer<T>` (or an addressable sized
  buffer, including a fixed buffer in an addressable struct's value-parameter
  field or enum payload, §6.7, §6.10, an aliasing `p->buffer<T, N>` cast view,
  or a runtime-sized `buffer<T, n>` / `buffer<T>{…}` literal, §6.8) to
  `buffer<const T>`, and any pointer, unsized buffer, or `extern func` type to
  `*const void`; a read-only pointer or unsized buffer converts to `*void`, `*T`, a mutable
  buffer, or an `extern func` type only with an explicit cast (`p -> (*T)`),
  which drops const. As with `*void`, this applies to one level
  of indirection only (`**T` ↛ `**const T`). Pointers or unsized buffers that
  differ only in const compare with `==`/`!=` (§9.3).
- `*const T` is a distinct type: boxed in `any`, it asserts as `*const T`, not
  `*T`. It has only `T`'s value methods, so it implements an interface only
  through those.
- A sized buffer cannot have a `const` element: `buffer<const T, N>` and
  `buffer<const T, n>` are errors (for immutable storage use a `const` global
  `buffer<T, N>`, §6.16; for read-only access use `buffer<const T>`;
  `p->buffer<T, N>` / `p->buffer<T, n>` from a read-only pointer or unsized
  buffer (`*const U`, `*const void`, `buffer<const U>`) drops `const` (§7.5),
  and pointer/buffer reinterpretation from a read-only fixed buffer requires
  casting to one of these first), and in pointer/buffer types
  `const` appears only right after `*` or as `buffer<const T>`'s element
  (`[]const T` and `const const T` are errors; for `const` globals and
  `extern const` variables see §6.16 and §11.6).
- The address of immutable storage (§6.16) is read-only: `&Limit` is a
  `*const T`, and `Limit.data` of a const array, dynamic array, or string is a
  `buffer<const T>` (except that a string's `.data` passed directly as an
  `extern` argument is `buffer<i8>`, §11.6).

### 6.5 Fixed arrays: `[N]T`, `[n]T`, `array<T>`

An array is a value holding a fixed number of elements, preceded (in memory) by
an immutable `int` header holding the **payload size in bytes**.

- `[N]T` with `N` a constant length (§8) has a static length that is part of the
  type. `N` must be nonnegative.
- `x: [n]T` with a runtime `n` declares an array whose length is tracked at
  runtime. Without an initializer, `n` is evaluated once and `x` is allocated
  with `n` zero-valued elements; when initialized or reassigned, its runtime
  dimension accepts any `[N]T`, `[m]T`, `array<T>`, or untyped composite
  literal and adopts the supplied length (§7.2, §8, §9.6).
- `[...]T{e1, …}` infers `N` from the number of entries (only valid with a literal body).
- `array<T>` is an array of `T` whose length is not part of the static type. It
  is valid for parameters, results, and variables initialized from an existing
  array. It cannot construct values: `array<T>{…}`, `zero(array<T>)`,
  `new(array<T>)`, and a variable declared directly with type `array<T>`
  without an initializer (§5.3) are errors (implicit zero values of `array<T>`
  produce a length-`0` array, §7.6). Bare
  `array` is not a type.
- Operations: `len(a)` (element count = `a.size / sizeof(T)`), `a.size`
  (read-only, bytes), `a.data` (§6.8), checked indexing, two-value indexing
  (§9.4), slicing, `range`, `==`/`!=`, and `+` (§9.3).
- For constant `N`, `sizeof([N]T) = 8 + N*sizeof(T)` plus alignment,
  including the header. For runtime-sized and length-erased array
  expressions see §3.4.
  Static type layout sizes must not overflow signed pointer width (`isize::MAX`:
  `INT64_MAX` / `2^63 - 1` on 64-bit targets, `INT32_MAX` / `2^31 - 1` (2 GiB)
  on 32-bit/`wasm32`); larger static types are compile errors.
- Empty structs occupy one byte (or their explicit record `@align(n)` when
  over-aligned, §6.7.4) so array lengths remain recoverable and elements remain
  aligned.
- Array values have **value semantics**: assignment, argument passing, and
  returns copy all elements deeply (§12).
- `a.data = …` copies into the existing payload (§10.3); compound assignment to
  `.data` is an error; `&a.data` is an error; `.size` cannot be assigned or have
  its address taken.

### 6.6 Dynamic arrays: `[]T`

A dynamic array has a header (length, capacity, data pointer) and heap-allocated
elements. It can grow.

- Construct with `make([]T)` (empty), a literal `[]T{…}` or `{…}` in a `[]T`
  context, an uninitialized declaration `x: []T` (empty), `zero([]T)` (empty),
  slicing, or the expression `[count]T` (a dynamic array of `count`
  zero-valued elements).
- Fields: `.length`, `.capacity` (read-only `int`), `.size` (payload bytes),
  `.data` (a `buffer<T>` view of the elements, or `buffer<const T>` on immutable
  or read-only storage, §6.4, §6.16).
- Methods (not available on strings):

  | Method | Effect |
  |---|---|
  | `append(v…)` | add values at the end |
  | `prepend(v…)` | add values at the beginning |
  | `add(i, v…)` | insert values before index `i` |
  | `remove(i) T` | remove and return element `i`; later elements shift left |
  | `pop() T` | remove and return the last element |
  | `array() array<T>` | independent fixed-array copy of current elements |
  | `contains(v) bool` | whether any element `== v` (Ocean equality, §9.3) |

  The last argument of `append`/`prepend`/`add` may be spread with `...` (an
  array or dynamic array). Invalid `remove` indices and `pop` on an empty array
  are runtime bounds errors. `array()` also works on strings, yielding a mutable
  `array<i8>`.
- A mutation method requires a writable (non-immutable) dynamic array.
- `free(d)` requires writable storage and clears the variable after releasing its
  value. Using a local variable after freeing it and before reassigning it is a
  compile error. A closure cannot free a captured array or string variable.
- **`mixed []I`** (where `I` is an interface or `any`) allows elements of
  different concrete types, each satisfying `I`. A non-mixed `[]I` is
  **homogeneous**: all elements must have the same concrete type (checked at
  compile time for literals and at runtime otherwise). `mixed` is only valid
  before a dynamic array type `[]I` whose element is an interface.
- **Parameter-dependent dynamic arrays.** When `map[K]V.keys()` / `.values()`
  (§6.9), a variadic parameter `...T` (§9.7), or slicing a
  fixed/runtime-sized/length-erased array or typed buffer (`[N]T`, `[n]T`,
  `array<T>`, `buffer<T, N>`, `buffer<T, n>`, `buffer<T>`, `buffer<const T>`,
  §9.5) has an element type `T` that is a type parameter whose constraint
  admits interface types, the dynamic array specializes to `mixed []I` when `T`
  is instantiated with an interface `I` and to `[]C` when `T` is instantiated
  with a concrete type `C`. In the generic body, this type is **distinct from**
  (not identical to) homogeneous `[]T`:
  - It supports all dynamic-array fields, methods, indexing, slicing (which
    preserves this parameter-dependent type), `len`, `free`, `for range`,
    `==`/`!=` (with `[]T`, fixed/runtime-sized arrays of `T`, or itself),
    `+`/`+=` when the parameter-dependent array is the target `A` (§9.3.3,
    accepting any operand assignable to its element type `T` or to its
    parameter-dependent dynamic-array type under the rule below; whenever
    `A = h` is a homogeneous dynamic array `[]E` and the other operand is a
    parameter-dependent dynamic array `xs`—across `h + xs`, `xs + h` when
    `A = h` is tried after `A = xs` fails, and `h += xs`—choosing `A = h`
    never falls back from concatenation to one-element append/prepend when
    §9.3.3 rule 3 prefers concatenation, and `h + xs` does not fall back to
    `A = xs`, so `[]T + xs`, `[]U + xs`, `[]any + xs`, `xs + []any`, and
    `[]any += xs` are compile-time errors whereas `[](mixed []any) + xs`,
    `xs + [](mixed []any)`, and `[](mixed []any) += xs` add one element), and
    spreading (`xs...`) into any
    variadic parameter or `append`/`prepend`/`add` receiver whose
    dynamic-array type (a `mixed []I` or parameter-dependent dynamic array,
    never a homogeneous `[]D`) `xs` is assignable to under the rule below.
  - Homogeneous `[]T` is assignable to it (safely widening `[]I` to `mixed []I`
    at interface instantiations without runtime checks). Destinationless
    ternaries (§9.11) and match expressions (§10.9.3) follow their ordinary
    first-branch/first-arm rules (so `cond ? xs : h` and
    `match (s) { .Left => xs, .Right => h }` succeed with the
    parameter-dependent type, while `[]T`-first forms are rejected unless an
    outer assignment destination applies).
  - It is **not** implicitly assignable to homogeneous `[]T` (since
    `mixed []I → []I` would introduce a trapping runtime homogeneity check at
    interface instantiations, §6.15, §7.2 rule 10); it is assignable to a
    destination `D` iff every admitted substitution (`[]C` for concrete `C`,
    `mixed []I` for interface `I`) is assignable to `D` without introducing a
    runtime homogeneity check—and, when `D` is `mixed []L` for a boxed
    type-list interface `L`, element conversion from `T` to `L` follows §7.3's
    generic-body rule (direct membership or one uniform widening target chosen
    once in the generic body, as in §7.2)—for example `any`, `Empty`,
    `mixed []any`, or `mixed []I` when `T` statically satisfies `I` as a
    constraint. Explicit casts `xs -> []T` follow §7.5 (identity for concrete
    `C`, homogeneity check for interface `I`).
  - If `T`'s constraint admits only concrete types, all of these forms have
    exact static type `[]T`.

### 6.7 Structs

```
StructDecl  = 'struct' identifier [ TypeParams ] [ ValueParams ] '{' { FieldDecl } '}' .
ValueParams = '(' [ ValueGroup { ',' ValueGroup } [ ',' ] ] ')' .
ValueGroup  = identifier { ',' identifier } Constraint .
FieldDecl   = [ Attributes ] FieldName { ',' FieldName } Type [ ':' int_lit ] ';' .
FieldName   = identifier | '_' .
```

- Fields are `name Type;`; grouped names share a type (`x, y int;`).
- **Blank fields** `_ T;` are padding: they take storage and alignment like any
  field, but have no name. A struct or union may have any number of them.
  Nothing can name a blank field, so it is never read or written; it is
  zeroed with its struct, copied bytewise with it, and ignored by equality,
  hashing, printing, and reflection. Positional literals skip blank fields
  (`S{1, 2}` sets the first two named fields), and a keyed literal cannot
  name one. A blank bitfield is padding bits (§6.7.4). A blank field that is
  not a bitfield must be plain data (§6.7.2: scalars, pointers, buffers, and
  structs or unions of them).
- **Value parameters** `struct Config(size int, tag string) { value int; }`
  declare immutable fields placed **before** the body fields, in parameter
  order. The full field order is value parameters then body fields. Value
  parameters must be named and not variadic; they must not duplicate type
  parameters or body fields.
- Value-parameter fields follow §6.16's shallow immutability rules, except that
  taking `&` of a value-parameter field or any inline part of it (`&s.vp`,
  `&s.vp.nested`, `&s.vp[0]`) is a compile-time error (§9.9): neither the field
  nor any part held inline by value (nested fields,
  array/dynamic-array/fixed-buffer elements, `.data = ...`, mutation methods,
  `delete`, `free`, or pointer-receiver methods) may be modified; `.data` of an
  array, dynamic array, or string held in such a field has read-only type
  `buffer<const T>` (with §11.6's extern-string copy exception); and when a
  fixed `buffer<T, N>` expression in such a field is itself addressable (not an
  rvalue, map entry such as `c.m["k"]`, or unaddressable packed field), it
  obeys §6.16's read-only sized-buffer rules (converting implicitly only to
  `buffer<const T>`, permitting read-only casts and integer address casts, and
  disallowing direct mutable pointer, buffer-view, or `extern func` casts,
  borrowing `buffer<T, N>` parameters, and C variadic arguments). Elements reachable through a pointer (`*T`) or
  unsized `buffer<T>` held in such a field remain writable.
- Every literal of a struct with value parameters must initialize all value
  parameters; a variable declaration naming such a struct directly requires an
  initializer (a type-parameter variable `x: T;` initializes to `zero(T)`,
  §5.3, §7.6).
- Value-embedding type cycles (through structs, enums, tuples, fixed arrays,
  sized buffers, or defined-type aliases) are rejected; recursion must go
  through pointers, dynamic arrays, maps, or interfaces. The compiler reports
  an error if recursively expanding generic payloads exceed its expansion
  limit. Pointer fields defer validation of the pointee layout until code uses it.
- Runtime-sized buffers cannot be fields.
- Struct values are copied by value (deeply for owned contents, §12).
- A **C-compatible** struct can be passed and returned by value through `extern`
  functions (§11.6, §11.9). Enums cannot.
- Fields are laid out in order, each at the next offset that is a multiple of
  its alignment, and the size is rounded up to the struct's alignment (the
  largest field alignment, or the record's explicit `@align(n)` if larger), as
  in C. `@pack`, `@align(n)`, and `@abi(...)` change layout and passing
  (§6.7.4).

#### 6.7.1 Bitfields

A field declared `name T : size;` is a **bitfield** that stores only `size` bits.

```
struct Flags { low uint : 4; high uint : 4; ready bool : 1; }
```

- `size` is an integer literal from 1 through 64 (a syntax error otherwise) and
  must not exceed the bit width of `T` (`bitfield size exceeds its type width`).
  This 64-bit limit applies even when `T` is a wider parameterized integer.
- `T` must be an integer type, a parameterized integer, a defined type or alias
  of one, or `bool` with size 1. Other types, including `any`, are rejected
  (`bitfield requires an integer or bool type`). A struct type parameter may be
  a bitfield type; each instantiation must satisfy these rules.
- Enum record payloads cannot declare bitfields
  (`Bitfields are not supported in enum payloads`).
- Grouped names share the size: in `a, b u8 : 3;` each field has 3 bits.
- **Packing.** Consecutive bitfields are packed in declaration order, starting at
  the least significant bit, into one storage unit, until the next bitfield would
  take the unit past 64 bits. That field starts a new unit, and an ordinary field
  ends the unit. A unit is an integer of the unit's total bits rounded up to whole
  bytes, laid out with that integer's ABI size and alignment. On x86-64, `Flags`
  above has size 2, `struct { a u8 : 4; b u8 : 4; }` has size 1,
  `struct { a u64 : 32; b u64 : 32; }` has size 8, and
  `struct { a u64 : 40; b u64 : 40; }` uses two units and has size 16.
- **Reads** produce a value of type `T`. Signed fields sign-extend from the
  field width, so storing 5 in an `int : 3` field reads back −3.
- **Writes** truncate to the field width and leave neighboring fields unchanged.
  The value of an assignment, compound assignment, or prefix `++`/`--` on a
  bitfield is the stored (truncated, re-extended) value: for `x int : 3` holding
  3, `++s.x` is −4.
- A bitfield is not addressable: `&s.field` is an error, and so is calling a
  pointer-receiver method on a bitfield, which would take its address implicitly.
- **Warning.** When `T` is written directly as `varint(n)` or `varuint(n)` and
  `size < n`, the compiler warns (`bitfield size 5 is smaller than explicit
  varint(6)`) and compiles the field. Named types and aliases are exempt:
  `type nibble varint(4); struct P { low nibble : 3; }` compiles silently.

#### 6.7.2 Unions

```
UnionDecl = 'union' identifier '{' { FieldDecl } '}' .
```

A **union** is a C-style untagged union: a struct type whose fields all share
storage starting at offset 0.

```
union intOrFloat {
    integer int;    // 64-bit int
    floating float; // 64-bit float
}

x := intOrFloat{floating: 1.0};
bits := x.integer;  // 4607182418800017408: the same 8 bytes read as an int
```

- **Layout.** The union's alignment is the maximum of its field alignments and
  any record-level `@align(n)` (§6.7.4), and its size is that of the largest
  field rounded up to the union's alignment, as in C. On a `@pack union` (with
  no stricter `@align(n)`), alignment is 1, size is the largest field size with
  no tail padding, and fields whose natural alignment exceeds the union's
  alignment are not addressable (§6.7.4).
  Writing a field changes the bytes every other field reads; reading a field
  reinterprets whatever bytes are there. Ocean does not record which field was
  last written. To know which field is meaningful, keep a separate tag, or use
  an enum (§6.10).
- **Fields must be plain data:** `bool`, numeric types (including
  parameterized integers), pointers (including extern func types), unsized
  `buffer<T>`, sized `buffer<T, N>` of plain data, and structs or unions whose
  fields are all plain data. Strings, dynamic arrays, maps, interfaces, `any`,
  type-list unions, function values, enums, and runtime-sized arrays own or
  track data that a union could not copy or release correctly, so they are
  rejected (`union field s has type string, which owns or tracks data; …`).
  Fixed arrays `[N]T` carry a length header, so they are rejected too; use
  `buffer<T, N>`. A union field's type (at any nesting depth) also must not
  contain a `@private` field inaccessible to the union's declaring package
  (§4.5). A union owns nothing and is copied bytewise.
- Unions cannot have type parameters, value parameters, or bitfields (syntax
  errors), and need at least one field (`union U has no fields`).
- **Literals** initialize at most one field: `intOrFloat{floating: 1.0}`, or
  positionally the first field, `intOrFloat{3}`. The union's other bytes are
  zero. `intOrFloat{integer: 1, floating: 2.0}` is an error (`a union literal
  initializes at most one field`). The zero value is all zero bytes.
- Unions otherwise behave like structs: field access through values and
  pointers, `&u.field`, value and pointer receiver methods, struct fields,
  collection elements, boxing in `any`, and reflection, which reports every
  field (each reading the shared bytes).
- **Equality and hashing** compare the union's bytes (`memcmp`), since no single
  field is meaningful in general. Bytes beyond the field last written keep their
  earlier contents, so two unions holding the same narrower field compare equal
  only if those bytes match too.
- A union whose fields are C-compatible can be passed and returned by value
  through `extern` functions (§11.6, §11.9), as C passes a union of the same
  fields.

#### 6.7.3 Anonymous structs and unions

`struct { FieldDecl... }` and `union { FieldDecl... }` are anonymous types,
usable anywhere a type is: variables, parameters, results, fields (nested
members, as in C), elements, pointers, `sizeof`, and composite literals.

```ocean
v := struct { a int; b string; }{a: 1, b: "x"};
w: struct { a int; b string; } = {a: 2, b: "y"};
w = v;                                   // the same type
struct Outer { tag int; val union { i i32; f f32; }; }
```

- Identity is structural: two anonymous types are identical when both are
  structs or both unions with the same normalized record layout/ABI attributes
  (`@pack`, explicit `@align(n)` by presence and evaluated value even when
  `n <= natural_align`, `@abi(...)`), the same field names, identical field
  types, bitfield widths, and normalized field `@pack`/`@align(n)` attributes
  in the same order, wherever they are written (in any package). Normalized
  means attribute order does not matter and constant arguments are compared by
  evaluated value (`@align(8 + 8)` ≡ `@align(16)`). They are never identical to
  a named struct.
- Fields follow the rules of named structs and unions (§6.7, §6.7.2), except
  that anonymous types have no type or value parameters of their own, and
  array lengths in their fields must be constant lengths (§8): `[1 + 1]int`
  is allowed, a runtime length is not.
- Fields may mention type parameters of an enclosing generic declaration:
  `func pair<T>(a, b T) struct { first T; second T; }`. Each instantiation
  gives the anonymous type of the substituted fields, so `pair<int>` returns
  exactly `struct { first int; second int; }`, identical to that type written
  anywhere else (and boxed values of it assert to it).
- They have no methods; they are C-compatible (§11.6) under the same rules as
  named structs.

#### 6.7.4 Layout and ABI attributes (`@pack`, `@align`, `@abi`)

```ocean
struct Header {
    tag u8;
    @pack length u32;
    @align(16) data buffer<u8, 16>;
    @pack @align(2) flags u32;
}

@pack struct Wire { kind u8; id u64; }                 // size 9, alignment 1
@pack @align(16) struct Packet { tag u8; value u32; }  // size 16, alignment 16; value at offset 1
@abi("vector") struct Vec4 { x, y, z, w f32; }         // size 16, alignment 16; passed as <4 x f32>
```

- **`@pack` on a field** (`@pack name T;`) gives the field placement alignment
  1: it starts right after the previous field, with no padding. In `Header`,
  `length` is at offset 1.
- **`@align(n)` on a field** (`@align(n) name T;`) raises the field's placement
  alignment to at least `n`. `n` is a constant integer expression, a power of
  two from 1 through 4096 (arguments depending on unresolved generic type or
  value parameters are rejected). `@pack @align(n)` sets the field's placement
  alignment to exactly `n`.
- **`@pack` on a `struct` or `union`** (named or anonymous) applies packing to
  its immediate body fields (value parameters cannot be packed or aligned).
  Packing is equivalent to writing `@pack` on each immediate field—so inside
  `@pack struct S { @align(8) x f128; }`, `x` gets placement alignment **exactly
  8** (below `f128`'s natural 16). Packing is not recursive: a nested record
  keeps its own internal layout. A packed struct with no `@align(n)` field, no
  record `@align(n)`, and no value parameters has alignment 1 and no padding
  at all.
- **`@align(n)` on a `struct` or `union`** (named or anonymous) raises the
  record's overall alignment to at least `n` without moving its internal field
  offsets, and rounds the record's size up to that resulting alignment. This is
  distinct from aligning the first field (which also affects C ABI
  classification on targets such as AArch64). An `@align(n)` smaller than the
  record's natural alignment is valid and does not lower it. For example, in
  `@pack @align(16) struct Packet { tag u8; value u32; }`, `Packet` has
  alignment 16 and size 16, while `value` remains unaligned at offset 1 (so
  `&packet.value` is still a compile error).
- **Field vs. type attachment.** On a field with an anonymous record type,
  `@align(16) first struct { x i32; };` aligns the *field* inside the enclosing
  struct, whereas `second @align(16) struct { x i32; };` aligns the *anonymous
  struct type* itself (following the type into arrays, allocations, parameters,
  and other records).
- A struct's alignment is the maximum of its field alignments and its own
  record `@align(n)` (and vector alignment for `@abi("vector")`), and its size
  is rounded up to it, so `@align(n)` aligns every variable, element, and
  allocation of the struct. These match GCC and Clang's `packed` and
  `aligned(n)` attributes on members and structs.
- Heap allocations (`new`, dynamic arrays, maps, boxed values, closure
  environments) are aligned to 16, or to the allocated type's alignment when
  that is larger. Only allocations that actually hold over-aligned types pay
  for the larger alignment; ordinary strings and structs remain 16-byte
  aligned, and Ocean's `free` is compatible with C's `free` for allocations
  aligned up to 16 bytes (over-aligned allocations above 16 bytes must be freed
  with Ocean's `free`, or `_aligned_free` on Windows).
- Field attributes apply to every name in a grouped declaration
  (`@pack a, b u16;`). Value parameters cannot be packed or aligned.
- **Bitfields.** `@pack` and `@align(n)` on a bitfield apply to its storage
  unit (§6.7.1), which takes the modifiers of all its bitfields (when multiple
  bitfields in one unit specify `@align(n)`, the unit uses the maximum `n`): a
  packed unit occupies exactly its bits rounded up to whole bytes and has
  alignment 1 (starting right after the previous field), or exact alignment `n`
  when `@align(n)` is also given (starting at the next multiple of `n`);
  `@align(n)` alone raises the unit's alignment to at least `n`. In
  `struct { c u8; @pack a i32 : 20; }`, `a`'s unit is the 3 bytes at
  offset 1. A blank bitfield `_ T : n` is `n` padding bits in the unit:
  `struct { @pack @align(4) a i32 : 30; @pack _ u8 : 2; @pack b i32 : 4; }`
  puts `b` at bit 32, as C does when a bitfield would straddle its type.
- **A packed field may have any type**, owned ones (strings, arrays, dynamic
  arrays, maps, interfaces, function values, enums) and type parameters
  included. Copies, zero values, releasing, equality, hashing, boxing and
  reflection reach a field below its alignment through an aligned copy, as do
  `append` and the other dynamic-array methods, map writes, `delete` and
  `free` on it, so the runtime never touches a misaligned owned value. A
  deferred `delete`, `free`, or dynamic-array method on it is an error (the
  deferred call would keep its misaligned address); copy the value to a
  local first. A deferred value-receiver method call `defer s.packedField.m()`
  is permitted and copies the field through an aligned temporary.
- A field whose guaranteed alignment `gcd(record_align, field_offset)` (where
  `gcd(a, 0) = a`) is strictly less than its type's alignment (including any
  record-level `@align(n)` or `@abi("vector")` alignment), and everything
  stored in it, is **not addressable**. (For example, in
  `@pack struct S { a u64; }` or `@pack union U { a u64; }`, `a` is at offset 0
  but `record_align == 1 < 8`, so `&s.a` is a compile error; in
  `@pack @align(16) struct P { a u64; b u32; }`, `gcd(16, 0) = 16 >= 8` so `a`
  is addressable while `b` at offset 8 has `gcd(16, 8) = 8 >= 4` and is also
  addressable, whereas a `u32` at offset 1 has `gcd(16, 1) = 1 < 4` and is not.)
  These are compile errors:
  - `&s.field`, or `&` of anything stored in such a field;
  - calling a pointer-receiver method on such a field;
  - passing a sized buffer stored in it on an addressable record to a sized
    buffer parameter or as a C variadic argument (§11.6) (which borrows its
    storage, below; packed fields of non-addressable rvalues and map entries
    such as `P{}.buf`, `makeP().buf`, or `mp["k"].buf` copy into an aligned
    call-scoped temporary per §6.8),
    converting or casting it to any pointer, aliasing buffer view,
    `extern func` type, integer address, or buffer-to-array copy (`buffer<V>`,
    `buffer<const V>`, `buffer<V, N>`, `buffer<V, n>`, `*V`, `*const V`,
    `*void`, `*const void`, `extern func(...) ...`, an integer type, or
    `[N]V` / `[n]V`, §7.5; non-aliasing value copies such as copying `s.buf`
    to a local, same-type identity casts `-> buffer<U, N>`, or defined-type
    buffer copies remain allowed),
    or taking the `.data` view of a fixed array stored in it (direct indexing
    `s.arr.data[i]` and `.data = ...` copy assignment remain allowed).

  Reading, writing, compound assignment, and `++`/`--` work directly. A
  pointer to the whole struct is fine.
- **`@abi("...")` on a `struct`** (named or anonymous, including generic
  structs validated per instantiation as with bitfields in §6.7.1) overrides
  how values of the struct are passed and returned across **both Ocean-to-Ocean
  calls and foreign/C (`extern` / `@callconv`) calls**. Explicit record ABI
  information is preserved even when layout is unchanged and participates in
  anonymous-record identity and C mirror matching (§11.6). Supported modes:
  - **`@abi("vector")`**: valid on `struct` only (rejected on `union`,
    incompatible with `@pack`, field `@align(n)`, bitfields, blank fields,
    value parameters, and any internal padding). Every field must have the same
    primitive numeric scalar type (`i8`/`u8` through `i64`/`u64`, `f16`,
    `bf16`, `f32`, or `f64`), with a power-of-two lane count `N >= 2`, total
    byte size `S = N * sizeof(lane)` equal to 8, 16, 32, or 64 bytes, and no
    record `@align(n)` that inflates `sizeof(struct)` beyond `S`. The struct
    keeps ordinary named fields (`v.x`, `v.y`, …) and has Clang's target
    alignment for `T __attribute__((vector_size(S)))` (`min(S, 16)` on AArch64
    and `x86_64` macOS; `S` on `x86_64` Linux/Windows, `riscv64`, and
    `wasm32`), unless a larger explicit record `@align(n)` up to `S` is given.
    Across foreign/C boundaries (§11.6), it is passed and returned identically
    to Clang's `T __attribute__((vector_size(S)))` on the target (under the
    target's baseline CPU features; target-forbidden lane types such as
    `f16`/`bf16` on Wasm are rejected in C FFI). Nested
    `@abi("vector")` fields preserve vector classification at any depth inside
    outer structs, unions, and `buffer<V, N>` (for example, forming HVAs on
    AArch64 and single-XMM eightbytes on x86-64). Ocean-to-Ocean calls use the
    same vector passing classification (internal IR lowering is an
    implementation detail).
  - **`@abi("transparent")`**: valid on `struct` only (rejected on `union`,
    incompatible with `@pack`, bitfields, blank fields, value parameters, field
    `@align(n)`, fields whose underlying type is a sized `buffer<T, N>`—since
    `buffer<T, N>` borrows by address rather than passing by value (§6.8) and
    defined types over `buffer<T, N>` have no C by-value array ABI (§11.6,
    §11.9)—and any record `@align(n)` that differs from the inner field's
    alignment). The struct must have **exactly one field**.
    It has the same size and alignment as that field and is passed and returned
    identically to that field's type across both Ocean-to-Ocean and foreign/C
    calls (applying recursively if that field is itself `@abi("transparent")`
    or `@abi("vector")`). In foreign/C signatures (§11.6, §11.9), the single
    inner field must itself be a C-passable by-value type.
- Structs with `@pack`, `@align(n)`, or `@abi(...)` can be passed and returned
  by value through `extern` functions (§11.6) according to their layout and ABI
  classification.
- Packed, explicitly aligned, and `@abi`-qualified anonymous types differ from
  unmodified ones: `@pack struct { a u8; b i32; }` is not
  `struct { a u8; b i32; }`, and `@abi("vector") struct { x, y, z, w f32; }` is
  not `struct { x, y, z, w f32; }`.

### 6.8 Raw buffers

Buffers are unchecked contiguous storage, used mainly for C interop.

- `buffer<T, N>` — fixed-size inline storage of `N > 0` elements (constant `N`).
- `x: buffer<T, n>` — runtime-sized **block-scoped** stack storage, evaluated
  once and live until the end of the enclosing block (or until function exit in
  a function containing `defer`, §12; repeated evaluations inside
  a block or loop do not invalidate earlier live buffers in that block); elements
  are zero-initialized (§7.6, and any owned elements are released with the
  backing storage at block/function exit, §12); an
  explicit initializer (`x: buffer<T, n> = …`) is not allowed; not allowed for
  globals or in type declarations, cannot have its address taken with `&` (§9.9),
  and cannot be captured by a closure (§11.8; capture an unsized view instead). A runtime-sized buffer value (from
  `x: buffer<T, n>;`, a bodyless `buffer<T, n>` allocation expression—which
  always produces a runtime-sized buffer view of `n` zero-initialized elements
  even when `n` is a constant `N` (write `buffer<T, N>{}` for a fixed-size
  `buffer<T, N>` value)—or a nonconstant
  cast `p->buffer<T, n>`) carries its base address and runtime length: binding
  it with `:=` (e.g. `v := p->buffer<T, n>;`, `w := buffer<T, n>;`,
  `x := flag ? a : b;`) or reassigning a runtime-sized buffer variable
  (`a = b;`) copies the address (aliasing the storage) and adopts the source's
  runtime length (updating `len(a)`, making `a == b` true, and warning if
  assigning a narrower-scoped stack buffer to an outer-scope variable). Unlike
  constant `buffer<T, 0>` (which is a compile-time error, §8), a runtime length
  `n == 0` in `x: buffer<T, n>;`, a bodyless `buffer<T, n>` expression, or
  `p->buffer<T, n>` is permitted and yields a valid length-`0` buffer view (a
  negative runtime length stops the program with a runtime error, §8); for a
  length-`0` `buffer<T, n>` allocation its base address is unspecified (not
  guaranteed to equal `0x0`, and must not be dereferenced), while
  `p->buffer<T, n>` preserves `p`'s address. Untyped `{…}` composite literals
  are rejected for runtime-sized buffer destinations (§9.6).
- `buffer<T>` — an unsized raw pointer to elements, with no length. As a
  constraint or type-switch case it also matches buffers of element `T` of any
  size. A variable declared directly with an unsized buffer type requires
  an initializer (an existing buffer, an extern result, or an unsized buffer
  literal—typed `buffer<T>{…}` / `buffer<const T>{…}` or untyped `{…}`—which
  allocates block-scoped stack storage when evaluated inside a function body
  including function literals, or process-lifetime storage when evaluated
  directly during package-level global initialization, and is rejected when
  evaluated directly in an enum fixed-variant payload, §6.10, §12, §13.2; a
  type-parameter variable `x: T;` initializes to `zero(T)`, §5.3, §7.6). Unsized `buffer<T>` is **non-nullable** (`null` is neither
  assignable to nor comparable with `buffer<T>`; use `Optional<buffer<T>>`, and
  `zero(buffer<T>)` is address `0x0`).
- Buffers behave as indexable `*T` (for example, `*buffer<T>` is an indexable
  `**T`).
- Returning a stack-allocated buffer (`buffer<T, N>`, `buffer<T, n>`, or an
  unsized buffer literal—typed `buffer<T>{…}` / `buffer<const T>{…}` or untyped
  `{…}` with an unsized-buffer destination—evaluated inside a function body) as
  an unsized buffer view (`buffer<T>` or
  `buffer<const T>`, including via a buffer-to-buffer cast, ternary, match
  expression, or bare `return;` with a named result) emits a compiler
  **warning** (returning a fixed `buffer<T, N>` by value copies its `N`
  elements and does not warn); assigning a stack buffer view to an outer-scope
  local or a package-level global also warns. Returning a heap-allocated
  buffer, a stack buffer cast to `*T` (`return buf -> (*T);`), or its address
  (`return &buf;` of type `*buffer<T, N>` for a fixed buffer or `*buffer<T>`
  for an unsized buffer; `&` on a runtime-sized buffer is rejected, §9.9) does
  **not** warn.
- `buffer` — the family of all buffers; only usable as a constraint or
  parameter type; must be narrowed (type switch) before indexing.
- Indexing a buffer is **not** bounds-checked. Buffers have no members.
- `len(b)` works on any sized buffer expression with known length
  (`buffer<T, N>`, runtime-sized `buffer<T, n>` locals or allocations, and
  sized cast views `p->buffer<T, n>`), except that calling `len(b)` directly
  on a buffer parameter `b` is rejected (even when `b` has type `buffer<T, N>`,
  or is a parameter declared with a type parameter `T` whose constraint admits
  a buffer type).
- Passing an addressable mutable fixed buffer, an aliasing `p->buffer<T, N>` cast
  view, a runtime-sized `buffer<T, n>`, or a `buffer<T>{…}` literal to an
  unsized `buffer<T>` parameter passes its address, erasing its length
  (addressable read-only fixed buffers convert only to `buffer<const T>`, §7.2
  rule 11; non-addressable fixed-buffer rvalues, map entries, and unaddressable
  packed fields are rejected, §6.7.4, §6.9, §9.9). A sized cast `p->buffer<T, N>` (with constant
  `N`, §8, where not every admitted substitution targeting `buffer<T, N>` has
  `p`'s underlying type identical to `buffer<T, N>`, §6.15, §7.5) has
  fixed-buffer type `buffer<T, N>` and aliases `p`'s storage (behaving like a
  borrowed `buffer<T, N>` parameter: element writes such as
  `(p->buffer<T, N>)[i] = v` and passing to a `buffer<T, N>` parameter mutate
  `p`'s storage, decaying to `buffer<T>` aliases `p`, and assigning to a
  `buffer<T, N>` variable, return, or box copies `N` elements; such an aliasing
  view counts as addressable non-`const` fixed-buffer storage for §7.2 rule 11
  and §7.5 bullets 3, 5, 6, and 7 because it designates `p`'s storage; if every
  admitted substitution targeting `buffer<T, N>` has `p`'s underlying type
  identical to `buffer<T, N>`, the cast is a non-aliasing value copy under
  §7.5 bullet 1), while `p->buffer<T, n>` (with nonconstant `n`)
  produces a runtime-sized buffer view of type `buffer<T, n>` aliasing `p` with
  length `n`. A runtime-sized cast view `p->buffer<T, n>` (from any valid
  source), or a fixed-buffer cast view `p->buffer<T, N>` formed from a pointer,
  `extern func`, unsized buffer, or runtime-sized buffer, starts a new stable
  storage location; a fixed-buffer cast view `p->buffer<T, N>` formed from a
  fixed buffer `buffer<U, M>` inherits `p`'s stability classification
  (§9.1, §11.3).
- Passing an addressable non-`const` `buffer<T, N>` (or an aliasing
  `p->buffer<T, N>` cast view, §7.5) to a sized `buffer<T, N>` parameter
  borrows its storage: the caller retains ownership and element writes through
  the parameter affect that storage. Passing a non-addressable fixed-buffer
  rvalue (including `buffer<T, N>{…}` / untyped `{…}` literals, same-type
  identity casts, packed fields of rvalues such as `P{}.buf` or `makeP().buf`,
  and non-addressable value-parameter or enum-payload rvalues such as
  `Config{…}.buf` or `e.(E.Rec).buf`) or map entry (such as `m["k"]`,
  `m["k"].buf`, `mp["k"].buf`, or a `const` map entry `CM["k"]`) copies the `N`
  elements into an aligned call-scoped temporary (so callee writes do not
  affect the original storage, §6.9, §9.9, matching §11.3's defer copy rule;
  runtime-sized `buffer<T, n>` and unsized `buffer<T>` / `buffer<T>{…}` are
  distinct types and rejected by §7.1/§7.2, unaddressable packed fields of
  addressable records are rejected by §6.7.4, and addressable `const`,
  `*const`, value-parameter, and enum-payload fixed buffers are rejected by
  §6.4, §6.7, §6.10, §6.16). The parameter retains its static type
  `buffer<T, N>` for type checking, `sizeof`, equality (§9.3), slicing (§9.5),
  `for range` (§10.6), and copying to locals (only direct `len(b)` on the
  parameter is rejected above). Assigning to the whole parameter (`b = expr`)
  copies `N` elements into the borrowed caller storage (or into the call-scoped
  temporary when called with a non-addressable fixed-buffer rvalue or map
  entry). A parameter whose type specializes to `buffer<U, N>` (from a
  type-parameter declaration `x: T`) borrows caller storage in the same way (so
  whole-parameter assignment writes through to the caller's buffer, any call
  site passing an argument of fixed-buffer type `buffer<U, N>` enforces the
  same `const`/packed restrictions of §6.4, §6.7, §6.7.4, §6.10, and
  §6.16—whether the parameter's substituted type is `buffer<U, N>` or a type
  parameter constrained to `buffer<U, N>`—and direct `len(x)` is rejected in
  the generic body whenever `T`'s constraint admits a buffer type). Inside a
  generic body, however, when an argument of type-parameter type `T` (not
  concrete `buffer<U, N>`) denotes read-only storage (`const`, `*const`,
  value-parameter, or enum-payload) or any storage reached inline through a
  `@pack` field or `@pack` struct/union (including field-level `@pack` on a
  non-`@pack` record, nested inline fields such as `o.inner.val`, and
  fixed-array or fixed-buffer elements such as `o.arr[0]`), the call is
  classified by the parameter's **substituted type at the call site in the
  enclosing generic body** (after substituting any callee or receiver type
  arguments):
  - When that substituted parameter type is a type parameter in scope of the
    enclosing generic body (`T` itself or another type parameter `U` in scope,
    as in `mutate<T>(*p)`, `sT.Put(*p)`, `<T buffer<i32, 4>, U buffer<i32, 4>>`
    calls passing `T` to `func(U)`, indirect `func(U)` calls, and `defer`
    calls), any `buffer<E, N>` specialization copies the `N`
    elements into an aligned call-scoped temporary (or into an aligned
    temporary at defer registration for `defer` calls, §11.3) rather than
    borrowing the caller's storage (preserving §6.15 universal generic checking
    without mutating read-only storage or forming misaligned aliases).
  - Conversely, when that substituted parameter type is a fixed buffer
    `buffer<E, N>` (which is assignable only when `T`'s constraint admits only
    `buffer<E, N>`, including direct calls like `takeBuf(*p)`, specialized
    generic calls like `mutate<buffer<i32, 4>>(*p)`, method calls on
    specialized receivers like `s.Put(*p)` for `s: Sink<buffer<i32, 4>>`,
    indirect `func(buffer<i32, 4>)` calls, and `defer` calls), the call
    enforces the ordinary fixed-buffer restrictions of §6.4, §6.7, §6.7.4,
    §6.10, and §6.16 directly in the generic body (rejecting addressable
    read-only or packed storage).
- A defined type whose underlying type is a fixed buffer (`type MyBuf buffer<T, N>;`,
  §6.14) is an ordinary value type: parameters and value receivers of type
  `MyBuf` pass by value copy (never borrowing caller storage, so `len(m)` is
  permitted on `MyBuf` parameters, `const`/packed borrowing restrictions do not
  apply, and value-receiver methods on `const MyBuf` follow §6.16 and §9.7).
  Because C has no by-value array parameter or return ABI, a defined type over
  a fixed buffer is rejected as an `extern` function parameter or result, as
  an `extern func` parameter or result (including `extern func` types), as a C
  variadic argument, and as the single field of an `@abi("transparent")` struct
  (§6.7.4, §11.6, §11.9); it remains valid as a field of a non-transparent
  C-compatible struct or union (C's `T field[N]`) and as an `extern` global
  variable (C's `extern T name[N]`). To pass one across a C boundary, pass a
  pointer (`*MyBuf` / `*const MyBuf`), wrap it in a non-transparent struct,
  cast its address (`(&m) -> buffer<T>` or `(&m) -> buffer<const T>`, §7.5), or
  copy it to a `buffer<T, N>` (`m -> buffer<T, N>`, passing a call-scoped copy
  to a `buffer<T, N>` parameter or storing into an addressable local
  `buffer<T, N>`).
- Assigning or `:=`-binding an unsized or runtime-sized buffer copies the
  pointer (aliasing; a runtime-sized destination also adopts the runtime
  length); passing either to an unsized buffer parameter or as a C variadic
  argument passes only its address (§7.2, §11.6).
- Element types must have a fixed storage size.
- An array's `.data` has type `buffer<T>` (or `buffer<const T>` on immutable or
  read-only storage, §6.4, §6.16).

### 6.9 Maps

`map[K]V` is a built-in hash map. `K` and `V` are any storage types except `void`.

- Construction: `map[K]V{k: v, …}`, contextual `{k: v}`, `make(map[K]V)`,
  `zero(map[K]V)`, or an uninitialized declaration (empty map). Map literals
  require `key: value` entries.
- In `m[k]` and `delete(m, k)`, the key has assignment destination `K`
  (§7.2). This applies to ordinary and two-value reads, assignment targets,
  compound assignments and deletions. With `counts: map[Color]int`,
  both `counts[.Red] = 1;` and `delete(counts, .Blue);` resolve the variant
  in `Color` (§6.10.1). Convert the key before hashing and comparison.
- `m[k]` reads; if `k` is absent this **panics** ("map key does not exist").
- `v, ok := m[k]` returns the value and `true`, or the zero value of `V` (§7.6)
  and `false`. Reads never insert.
- `m[k] = v` inserts or replaces; compound assignment `m[k] += 1` is allowed.
- `len(m)` is the number of entries. `delete(m, k)` removes `k` if present
  (absent keys are ignored); `m` must be writable.
- `for (k, v := range m)` iterates a snapshot in unspecified order; a single
  binding receives keys.
- `m.keys() []K` and `m.values() []V` return new dynamic arrays holding deep
  copies of every key or value, in unspecified order. Called on the same
  unmodified map, both use the same order, so `keys()[i]` maps to `values()[i]`.
  An empty map yields empty arrays. When `K` (or `V`) is an interface type the
  result is `mixed []K` (or `mixed []V`), since map interface sides always permit
  mixed concrete types. When `K` (or `V`) is a type parameter whose constraint
  admits interface types, the result is a parameter-dependent dynamic array
  (§6.6). They take no arguments and also work through `*map[K]V`.
- `&m[k]` is an error.
- Keys use Ocean equality (§9.3): strings and aggregates by content, pointers by
  address, boxed numbers numerically (so `1` and `1.0` are the same key in a
  `map[any]V`); `+0.0 == -0.0`; NaN never matches.
- Interface key/value types always permit mixed concrete types; there is no
  `mixed` modifier for maps.
- Map types are invariant. Assignment between map types requires identical
  map types. Boxing or wrapping a whole map follows §7.2.
- Map copies are deep; map equality compares entries regardless of order.

### 6.10 Enums

```
EnumDecl   = 'enum' identifier [ '<' TypeParamList '>' ] '{' [ Variant { ',' Variant } [ ',' ] ] '}' .
Variant    = [ Attributes ] ( identifier                                    (* unit *)
                            | identifier '(' Type { ',' Type } ')'          (* tuple *)
                            | identifier '{' Field { (',' | ';') Field } [ ',' | ';' ] '}'   (* record *)
                            | identifier ':' '=' AssignExpr                   (* fixed value, inferred type *)
                            | identifier ':' Type '=' AssignExpr            (* fixed value, explicit type *)
                            | identifier '=' AssignExpr ) .                 (* fixed value *)
Field      = identifier { ',' identifier } Type .
```

- Enums are nominal tagged unions. Variant names are scoped to the enum; names
  must be unique within an enum. Generic enums must use `<…>` (not `[…]`).
- Each variant's tag is its zero-based declaration index.
- **Construction:**
  - unit: `E.V` (also `E<T>.V`)
  - tuple: `E.V(a, b)` (argument count must match; spread not allowed)
  - record: `E.V{x: 1, y: 2}` (or positional; all fields must be initialized)
  - fixed: `E.V` (the variant's fixed payload is evaluated on construction;
    unsized buffer literals and bodyless `buffer<T, n>` allocations evaluated
    directly in a fixed-payload expression—including for enums declared inside a
    function body, but not inside a function literal nested in the payload—are
    rejected, §6.8, §9.6, §12, §13.2)
  - A bare generic enum qualifier uses the matching expected specialization
    when available (e.g. `return Result.value(42);`). In an optional
    assignment destination, check for a matching qualifier as in §7.2.1
    before applying defaults (§6.15).
  - A tuple or record variant without construction is valid only as a
    selector (comparison, switch case, extraction, pattern or `use` item).
- **Selector comparison.** Comparing an enum value with a bare variant
  selector (`e == E.V`, `e != .V`, either operand order) compares tags only.
  No payload is constructed or evaluated for the selector, even for a fixed
  variant. Two bare selectors of the same specialization compare by tag.
  Comparing two constructed or stored values compares tag and payload.
  Different enum types or specializations are incompatible. See §10.5.2
  for binding patterns in `if` conditions.
- **Variant extraction calls.** For any value `e` whose type after alias
  resolution and automatic pointer dereference (following any number of `*T` or
  `*const T` indirections; dereferencing `0x0` is undefined behavior, §13.4) is
  a statically known concrete or parameterized enum type `E` (such as `Event`
  or `Box<T>`, excluding unspecialized families, interfaces, and type parameters
  even when constrained to a single enum type, matching §6.10.1), and any
  visible variant `V` of `E` (§4.5), calling `e.V()` extracts the variant
  payload (or tests the tag for a unit variant):
  - `e.V()` takes no type arguments and no call arguments; referencing `e.V`
    without `()` is a compile-time error. A `@deprecated` variant emits the
    standard deprecation warning (§3.6).
  - Variant extraction calls are **not** methods and do **not** satisfy
    interface method requirements (only built-in `Result<V, E>.error()` is a
    method and may satisfy an interface, §6.12).
  - **Unit variant** → returns `bool` (`true` iff `e` holds `V`; never panics).
  - **Single-field tuple or fixed variant** → returns a copy of the payload (`T`).
  - **Multi-field tuple variant** → returns a multi-value `(T1, …, TN)`, usable
    in all multi-result contexts: multi-value declarations (`a, b := e.V()`),
    simultaneous assignments (`a, b = e.V()`), multi-value returns
    (`return e.V()`), single-argument call forwarding (`g(e.V())`, §9.7), or
    discarded in an expression statement (`e.V();`); use `_` to discard unwanted
    bindings.
  - **Record variant** → returns a non-addressable copy of the immutable payload
    record (fields accessible by name, e.g. `c := e.Click(); c.x, c.y`; store
    the extracted record in an addressable local `c := e.V()` when addressable
    storage is required).
  - **Wrong-variant panic.** For any non-unit variant, evaluating `e.V()`
    outside conditional unpacking (`if`/`for`, §10.5.1, §10.6) and
    unparenthesized `try e.V()` (§9.12) when `e` does not hold `V` behaves like
    a callee executing `return panic` (matching `Result.error()` and `unwrap()`
    in §6.12, §11.5): the recoverable panic is attributed to the `e.V()` call
    site in the enclosing function `f`, runs `f`'s defers (which may
    `recover()`), and is forwarded to `f`'s caller (skipping `f`'s defers) only
    when lexically inside `forward panic`. Evaluate `e` once.
  - **`defer e.V();`** is allowed as a `CallExpr` (§11.3): `e` is evaluated
    (and dereferenced, if a pointer) and copied at defer registration like a
    value-receiver method, any extracted payload is discarded, and a wrong
    variant raises a recoverable panic when the deferred call executes (unit
    variants never panic).
  - For non-panicking conditional extraction, use `if (v := e.V())` (§10.5.1),
    `for (v := e.V())` (§10.6), `try e.V() [else ...]` (§9.12), or `match`
    (§10.9).
  - Built-in `Result<V, E>.error()` (§6.12) retains its method signature and
    exact panic message, and also participates as a variant extraction call in
    `if`, `for`, and `try` when the receiver's type after alias resolution and
    automatic pointer dereference (following any number of `*T` or `*const T`
    indirections) is statically known `Result<V, E>` (excluding interfaces and
    type parameters, even when constrained to `Result<V, E>`).
- **Legacy extraction `e.(E.V)` (deprecated, scheduled for removal in v0.9.0).**
  `e.(E.V)`, `e.(.V)`, and `e.(E.V{...})` emit a deprecation warning and remain
  supported until v0.9.0; prefer `e.V()`. `e.(E.V)` produces a non-addressable
  extracted value copy (so payload fields of an inline extraction `e.(E.V).f`
  are non-addressable rvalues; store the extracted record in an addressable
  local `r := e.(E.V)` when addressable storage is required):
  - tuple with one field → that field; with several → a multi-value, unpacked
    as `a, b := e.(E.V)` (use `_` to discard);
  - record → the whole payload record (immutable fields, accessible by name);
    `x, y := e.(E.V{y, x})` binds by field name (order of names on the left
    determines binding; `alias = field` renames);
  - fixed → the fixed value; unit → error.
  - If `e` does not hold `V`, the program **traps** (abnormal termination, no
    diagnostic).
  - `E.V` without type arguments infers the specialization from `e`; explicit
    type arguments must match.
- Payload fields are immutable under the same shallow immutability rules as
  §6.16, except that taking `&` of a payload field or any inline part of it
  (`&r.f`, `&r.f.nested`, `&r.buf[0]`) is a compile-time error (§9.9): neither
  the field nor any part held inline by value (nested fields,
  array/dynamic-array/fixed-buffer elements, `.data` which yields
  `buffer<const T>`, with §11.6's extern-string copy exception, §6.3) may be
  modified; when a fixed `buffer<T, N>` expression in
  such a field is itself addressable (for example `r.buf` on a local
  `r := e.(E.V)`, as opposed to an inline rvalue `e.(E.V).buf`, a map entry
  such as `r.m["k"]`, or an unaddressable packed field), it obeys §6.16's
  read-only sized-buffer rules (converting implicitly only to `buffer<const T>`, permitting read-only casts
  and integer address casts, and disallowing direct mutable pointer,
  buffer-view, or `extern func` casts, borrowing `buffer<T, N>` parameters, and
  C variadic arguments). Elements reachable through a
  pointer (`*T`) or unsized `buffer<T>` held in a payload field remain
  writable.
- **Methods** may be declared on enums (value or pointer receivers), including
  generic receivers such as `func (b Box<T>) Get() T` for an enum `Box<T>`.
  A user-declared method name must not equal a variant name or any record
  payload field name. Enum methods are called on values; `E.m(v)` is not valid.
- `zero(E)` and an uninitialized enum variable hold variant 0 with a zero
  payload. For an empty enum the zero value has no corresponding variant,
  compares equal to itself and can only select a default arm (§10.9).
- Enum type switches are rejected; use `match` (§10.9).

#### 6.10.1 Contextual variants

A leading dot in operand or pattern position selects a variant of a known
enum type. `.V`, `.V(args)` and `.V{entries}` have exactly the meaning of
the corresponding fully qualified forms. A dot following a primary remains
a postfix selector. Lookup is confined to the expected enum, regardless of
local declarations or `use` bindings. No search across enums is performed.

- A typed initializer, assignment target, parameter, result position, or
  typed composite slot supplies its expected type. Map keys include
  indexing and deletion operands as well as literal keys (§6.9).
  A constructor supplies the specialized types of its payload slots,
  so `return .error(.InvalidPath);` works for `Result<File, FileError>`
  when `FileError` implements `Error` and declares a visible unit variant
  `InvalidPath`. Parentheses preserve context.
- Distinguish an **assignment destination** (§7.2) from an enum supplied
  for **variant lookup alone**. In `==` and `!=`, a non-deferring
  independently typed enum operand supplies its enum to a default-deferring
  sibling operand (classified below) for lookup alone. This resolves
  omitted qualifiers or arguments without making either operand assignable
  to the other or inserting an optional wrapper. If both operands require
  such context the comparison is invalid.
- A value switch supplies a destination to ordinary case expressions and
  a lookup type to bare selectors (§10.7). A match subject, extraction
  operand or binding test subject supplies the lookup type for its variant
  references (§10.9, §10.5.2). For example, `e.(.V)` is the same trapping
  extraction as `e.(E.V)`.
- A ternary with an enum assignment destination passes it to both result
  branches; with an outer lookup type alone, it supplies that lookup type
  to its type-determining branch (§9.11). Without an outer assignment
  destination or expected enum, an independently typed enum second branch
  can supply the first branch with a lookup type, while the inferred type
  of the first branch supplies an assignment destination to the second
  branch (§9.11). Apply §9.11 for branch conversions. A lookup type on a
  match expression can resolve variants in its first arm (§10.9.3).
  Neither form turns lookup alone into an assignment destination. Context
  does not flow backwards through a call, field access, cast or other
  operation to infer its operand's enum.
- The enum and its arguments must be known statically after alias resolution
  and default expansion. Arguments may themselves be in-scope type
  parameters. An interface, an unspecialized family or a type parameter
  alone supplies no enum. `x := .Red;` and `.Red == .Blue` are errors.
  A leading dot in an optional destination selects only from `Optional`
  itself. For `Optional<Color>`, use `Color.Red` or `.value(.Red)` to wrap
  a color. Bare `.Red` is invalid there.
- The same context can supply the entire omitted argument list of a
  matching named enum qualifier. An explicit list is completed by §6.15
  and must agree with the subject in a pattern, comparison or extraction.
  Thus for `r: Result<int, FileError>`, `r == Result.error` is valid while
  `r == Result<int>.error` compares incompatible specializations.
- For **sibling lookup** (`==`, `!=` and ternaries without an outer
  assignment destination or expected enum), an expression **defers
  type-parameter defaults** when it is a leading-dot variant, a bare
  generic enum qualifier (or bare `use`-bound variant, §4.4.1), a
  parenthesized default-deferring expression, a ternary `c ? a : b` that
  has no non-deferring concrete enum branch and whose type-determining
  branch is default-deferring (either `a` is default-deferring, or `a` is
  `null` or an untyped composite literal `{…}` and `b` is
  default-deferring), or a `match` expression whose first arm's result
  expression is default-deferring.
  A default-deferring operand or branch yields to a sibling that
  independently has a non-deferring concrete enum type, regardless of
  operand order (passing that enum as an outer lookup type into
  parentheses, ternaries and `match` first arms). Sibling lookup supplies
  an outer lookup type **only** to default-deferring expressions—for
  example, with `c: Color` and `o: Optional<Color>`, `flag ? .none : c`
  has a non-deferring enum branch `c` and does not yield to `o` in
  `(flag ? .none : c) == o` (whereas `flag ? .none : .value(c)` does, and
  `flag ? .none : c` still works under an `Optional<Color>` assignment
  destination). Fall back to defaults (§6.15) only when neither side
  supplies a non-deferring concrete enum type; if one side defaults to a
  concrete enum type, that type supplies an outer lookup type to a
  default-deferring sibling that cannot infer a type on its own
  (propagating into parentheses, ternaries and `match` first arms as
  above). For example, given `enum Box<T = int> { Empty, Full(T) }` and
  `b: Box<string>`, `b == Box.Empty`, `Box.Empty == b`,
  `flag ? Box.Empty : b`, `(flag ? Box.Empty : .Full("hi")) == b` and
  `match (b) { _ => Box.Empty } == b` all specialize `Box.Empty` to
  `Box<string>`, while `Box.Empty == Box.Full(1)`, `Box.Empty == .Full(1)`,
  `Box.Empty == (flag ? .Empty : .Full(1))` and
  `Box.Empty == match (Box.Empty) { _ => .Full(1) }` all use the default
  `Box<int>`.
- Visibility and deprecation rules apply to every spelling. A contextual
  reference must select an accessible variant, even when the type is
  obtained from another package's return value.

```ocean
enum Color { Red, Green, Blue }
func choose(flag bool) Color {
    c: Color = .Red;
    if (flag) c = .Blue;
    return c == .Red ? .Green : c;
}
```

### 6.11 Interfaces

```
InterfaceDecl = 'interface' identifier [ TypeParams ] '{' InterfaceBody '}' .
InterfaceBody = { MethodSpec } | Constraint [ ';' ] .
MethodSpec    = [ 'func' ] identifier [ TypeParams ] Params [ Results | Constraint ] ';' .
```

An interface body contains **either** method signatures **or** exactly one
type list; mixing them is an error.

- Method signatures have an implied receiver. Parameter names are optional
  (but named/unnamed may not be mixed). Methods may have constrained type
  parameters. Duplicate method names are errors.
- **Interface method names.** An exported signature is identified by its
  spelling. An unexported signature (§4.5) is identified by its spelling
  and declaring package. Only that package may select it through the
  interface or a parameter constrained by it. Embedding and aliasing
  preserve these names. Use them when comparing interfaces for identity,
  satisfaction and widening. Thus `interface { code() int; }` declared in
  two different packages gives two distinct types. Neither statically
  satisfies the other.
- `any` ≡ `interface{}`.
- **Method satisfaction:** a type `S` (struct, enum, defined type, or `string`) or `*S`
  satisfies a method interface if, for every required method, `S` declares a
  visible method with the same spelling, the same number of type
  parameters with equivalent constraints (defaults are ignored for
  satisfaction), the same number of parameters and results, the same
  variadic flag, and identical
  parameter/result types (names ignored). A method with a
  **pointer receiver** is satisfied only by a `*S` value; value-receiver methods
  are satisfied by both `S` and `*S`.
- **Visibility at satisfaction.** A private concrete method (§4.5) can
  establish satisfaction only in its declaring package. Check this when
  boxing a concrete value, checking a concrete type argument in the
  instantiating package, or inspecting the dynamic type (assertions,
  type switches and conversions requiring a runtime check). Runtime
  method tables retain visibility. On a non-null value an implicit
  interface assignment or narrowing cast that fails its dynamic
  conformance check traps (§7.5). For example, a package's `code() int`
  requirement can be met by another package's `@export` method of that
  spelling. An interface from that other package promising its own private
  `code` requires a dynamic check on assignment. If the implementation is
  private to that other package, the check fails here.
- **Static interface widening.** When the source interface already
  guarantees all methods of the destination, assignment or a cast between
  these method interfaces preserves the established implementations,
  including across package boundaries. No new check of the concrete
  methods occurs. Dispatch through the resulting interface is permitted.
  For instance, a package may supply an interface with `String() string`
  and `Code() int` backed by a private concrete `String`. A caller can
  widen that interface to `Error`, including in `try` (§9.12.2). This gives
  the caller no direct access to the concrete method. Conversion from
  `any` to `Error` still requires a fresh dynamic check.
- For static method satisfaction an interface supplies the methods its
  signature guarantees, including inherited methods. A type parameter
  supplies the methods guaranteed by its constraint. In particular
  `Error` satisfies itself and `any` does not satisfy `Error`. Permissive
  interface assignments requiring runtime checks (§7.2) do not establish
  constraint satisfaction.
- A **method-only interface** is an interface whose body contains only
  method signatures (including `any`), or—after type-argument substitution for
  a generic or parameterized interface such as `interface Wrap<X> { X }` or
  `interface { T }`—recursively a single-term non-`~` type list naming a
  method-only interface (which embeds it and inherits its methods, e.g.
  `interface Sub { Error }`, `Wrap<Error>`, `Wrap<any>`). Every other type-list
  interface—any multi-term union (whether its terms are concrete types or
  interfaces), single-term concrete type (such as `interface Single { MyErr }`
  or `Wrap<MyErr>`), single-term boxed type-list interface (such as `Wrap<Num>`),
  `~T` term or family—is a **boxed type-list interface** satisfied by any
  type in its list (§7.3). Inside a generic body, a single-term interface
  naming a type parameter `T` (`Wrap<T>` or `interface { T }`) is checked
  universally across every kind produced by `T`'s admitted substitutions (for
  example, `Wrap<T>` is guaranteed to be a boxed type-list interface only when
  `T`'s constraint admits no method-only interfaces). Every boxed type-list interface contributes no
  methods for direct method calls, static interface widening, constraint
  satisfaction or `try` error propagation (§9.12.2), even when every term
  has a method with the same signature. The same holds for a type
  parameter constrained by a multi-term union (directly or through a named
  interface), a `~T` term or a family. For example, neither `E1 | E2`,
  `Error | SubError`, `Single`, nor a parameter bounded only by `E1 | E2`
  supplies `String() string` for the `Error` constraint (ordinary
  assignment to a method-only interface still follows §7.2 rule 4 and
  preserves already-established implementations from its method-only
  interface terms without a fresh runtime visibility check). By contrast, a type parameter whose expanded constraint (§7.3) is a single
  exact concrete type (such as `T MyErr` or `T Single` for
  `interface Single { MyErr }`) provides that concrete type's own methods.
- **Interface cycles.** An interface must not directly or transitively appear
  as a type-list term of itself (with or without `~`, including through aliases
  or generic instantiations, bounded by the compiler's generic expansion limit
  as in §6.7). For example, `interface A { B }; interface B { A };`,
  `interface Loop { Loop | int }`, and
  `interface GenLoop<X> { GenLoop<*X> | int }` are compile-time errors.
  Self-reference inside method signatures (such as
  `interface Node { Next() Node; }`) is allowed.
- Interface values (including `any`) are **boxed**: they hold a concrete value
  and its dynamic type. Their zero value is `null`. Calling a method on a null
  interface panics ("method call on null interface").
- Method calls on interface values dispatch to the concrete receiver.
  Complete method arguments using the static interface signature before
  dispatch, even if the implementation declares different defaults.
  For a receiver of type parameter `T`, use the signature provided by
  `T`'s constraint. If `I` declares `F<U = int>(x U) U`, then in
  `func g<T I>(x T) int { return x.F(1); }` the call selects `F<int>`
  even when the concrete method declares no default.
- Uninstantiated generic interfaces cannot be satisfied as value types
  (instantiated generic interfaces such as `Reader<int>` can).

### 6.12 Built-in `Error`, `Result` and `Optional`

The universe provides these types and method signatures. All variants and
methods shown here are public, including lowercase names.

```ocean
interface Error {
    String() string;
}

enum Result<V, E Error = string> { value(V), error(E) }
func (r Result<V, E>) hasError() bool
func (r Result<V, E>) error() E
func (r Result<V, E>) unwrap() V
func (r Result<V, E>) unwrapOrElse(fallback V) V
func (r Result<V, E>) unwrapOrZero() V

enum Optional<T> { none, value(T) }
func (o Optional<T>) hasValue() bool
func (o Optional<T>) unwrap() T
```

- `Result<V>` and `Result<V, string>` are identical (§6.15). Only `E` is
  constrained by `Error`. A string argument works directly with the default
  error type and boxes normally for `Result<V, Error>` (§6.3). For any
  other `E`, apply the usual argument rules. There is no automatic conversion
  of arbitrary messages to user-defined errors or of errors to strings.
- The zero value of `Result<V, E>` is `value` with a zero payload.
  `hasError()` tests the tag, including when an error payload is a null
  interface. `error()` returns that payload unchanged or, on success, executes
  `return panic "Result.error() called on a value result";`. This built-in
  method alone shares a variant name; `Result<V, E>.error(e)` constructs a
  variant and `r.error()` invokes the method (and also participates as a variant
  extraction call in `if`, `for`, and `try`, §6.10, §9.12, §10.5, §10.6). The
  remaining variants (`r.value()`, `o.value()`, `o.none()`) are ordinary enum
  variant extraction calls (§6.10).
- All three result unwrapping methods return the payload on success. On
  failure `unwrap()` executes `return panic e.String();`, calling the error
  method once. A panic evaluating that call, including dispatch on a null
  interface, follows ordinary call rules (§11.4). `unwrapOrElse` returns its
  eagerly evaluated argument and `unwrapOrZero` returns the zero value of
  `V`. Neither calls `String`.
- The zero optional is `none`. `hasValue()` tests for `value`. `unwrap()`
  returns that payload or executes
  `return panic "Optional.unwrap() called on none";`. All the above
  `return panic` statements attribute the failure to the caller (§11.5).
- `o == null` tests for `none`. Implicit wrapping and the distinction between
  absence and a present null payload are defined in §7.2.1.

For example, `r := Result<int>.error("failed");` gives `r.error()` type
`string` and `r.error().String()` yields `"failed"`. With
`r := Result<int, Error>.error("failed");`, the method returns an
`Error` containing the string and the same call yields `"failed"`.
`Result<int, int>` violates the constraint even for a success variant.

### 6.13 Function types

Function types begin with `func`, followed by the parameter list and optional
results. Write `func(P1, P2) R` for one result, `func(P) (R1, R2)` for multiple
results, or `func()` for no parameters or results. Parenthesize a boxed
type-list result in a function type (`func(P) (int | float)`) so `|` binds to
an enclosing type list rather than the result. Parameter names are permitted
and ignored for identity. A final `...T` marks a variadic parameter.

- Two function types are identical when they have the same number of
  parameters and results, the same variadic flag, and identical parameter and
  result types.
- Function values are closures (§11.8) and owned values (§12). An
  uninitialized function variable panics if called. Function values cannot be
  passed to C as function pointers; extern func types are.
- **`[@callconv("...")] extern func(P) R`** is a foreign function pointer: a
  plain code address (pointer sized, no environment, not owned) called with the
  specified calling convention (defaulting to `"c"`, the target platform's C
  ABI). Its parameters and result follow the `extern func` rules (§11.9): C ABI
  scalars, pointers, unsized buffers, extern func types, or C-compatible
  structs; at most one result, written `void` or omitted for none
  (`extern func(*void) void`, which keeps a following C-style parameter name
  unambiguous—in an `ExternParam`, a type token after `extern func(...)` is
  parsed greedily as its result type unless `void` is written); not variadic.
  - `@callconv("...")` takes a string literal naming the calling convention:
    - `"c"` is the target platform's C ABI and is supported on every target.
    - On 64-bit targets (`x86_64`, `aarch64`, `riscv64`), the legacy 32-bit x86
      conventions ignored by Clang (`"stdcall"`, `"cdecl"`, `"fastcall"`,
      `"thiscall"`) are accepted as aliases of `"c"` and normalize to `"c"` for
      type identity and call lowering.
    - Any other convention name is rejected as a compile error unless
      explicitly implemented for the target (unsupported conventions never
      silently fall back to `"c"`).
    - `@callconv` is valid only on `extern` declarations, `extern func`
      definitions, and `extern func` types (not ordinary Ocean `func` types or
      definitions). Variadic `extern` declarations must use `"c"`.
  - Values come from `&extern.name` (§11.9), from C (results, struct fields,
    globals), and from `->` conversion of a raw pointer, buffer, or integer.
  - For `->` it is a raw pointer (§7.5): it converts to and from any pointer
    type, buffer (subject to §7.5's fixed-buffer addressability, read-only, and
    packed-field rules for `buffer -> extern func`, and producing an aliasing
    view for `extern func -> buffer<T, N>` / `buffer<T, n>`), or integer,
    reinterpreting the code address as a C cast does (`f -> (*u8)` to read code
    bytes, `p -> (extern func(i32) i32)`; a multi-token cast type is
    parenthesized). Neither assignment nor `->`
    generates an ABI adapter between incompatible calling conventions. Using
    the result as a pointer of another type is unchecked: `f -> (*[]int)`
    compiles, and using it reads code as an array.
  - Calling one, `f(args)`, passes the arguments under its calling convention
    (§11.6). Calling a zero-valued (`0x0`) `extern func` panics like an
    uninitialized function value. It cannot be dereferenced, and cannot be
    called directly in `defer`.
  - Identity: the same parameter and result types, both extern, and the same
    normalized calling convention (`extern func(i32) i32` ≡
    `@callconv("c") extern func(i32) i32`). Like raw pointers (§6.4) and unsized
    buffers (§6.8), an `extern func` type is **non-nullable** (`null` is neither
    assignable to nor comparable with it; use `Optional<extern func(P) R>`); its
    zero value is the zero address (`0x0`, §7.6). It converts implicitly to
    `*void` and `*const void` (§7.2), compares with `==` and `!=`, and is
    distinct from the closure type `func(P) R`.
- A pointer to a function type, such as `new(func(int) string)`, is callable
  without an explicit dereference (§9.7, §11.8).
- A generic function used as a value must have a complete specialization,
  whether supplied explicitly (`f<int>`) or by defaults (§6.15).
- Equality compares identity: a closure equals its copies (escaping copies
  included); separately created closures are not equal, even when one was
  released before the other was created, and a named function equals itself.

### 6.14 Type declarations

```
TypeDecl = 'type' identifier [ '=' ] Type ';'
         | 'type' identifier [ Attributes ] ( 'struct' | 'union' ) '{' { FieldDecl } '}' [ ';' ] .
```

- `type Name struct { ... }` (and `type Name union { ... }`) takes precedence
  over `type Name Type;` (so `type Name @pack struct { ... };` always declares
  the named record, never a defined type wrapping an anonymous record) and
  declares exactly what `struct Name { ... }` (`union Name { ... }`) does
  (§6.7); it cannot take type or value parameters. Declaration attributes
  (`@export`, `@private`, `@target`, `@deprecated`) go before `type`;
  layout/ABI attributes (`@pack`, `@align`, `@abi`) go before `struct` or
  `union` and are rejected before `type` on all `TypeDecl` forms.
  `type Name = struct { ... };` is an alias of an anonymous struct type
  (§6.7.3). Layout/ABI attributes on `type Name T;` or `type Name = T;` are
  rejected on the `type` declaration itself and must be attached to an
  anonymous record type on the right-hand side (`type Name = @align(16) struct { ... };`, §3.6).

- `type N T` (**definition**) creates a new type with `T`'s representation and
  operations but a distinct identity. Shared representation alone never
  permits implicit assignment between `N` and `T` or another definition.
  Use `->` for representation conversion (§7.5). Independent conversions
  such as interface boxing and optional wrapping (§7.2) can still store
  `N` as a payload without erasing its identity. Methods are not inherited
  from `T`.
  Untyped literals do not implicitly convert to a defined type (write `1->N`).
  Arithmetic between two values of the same numeric definition yields that type.
  A defined type over a fixed buffer (`type MyBuf buffer<T, N>;`) passes by
  value copy rather than borrowing caller storage (§6.8).
- `type N = T` (**alias**) is another name for exactly `T` (shares methods,
  identity, everything). Generic arguments may be applied through an alias to a
  generic struct.
- `void` cannot underlie a definition. Runtime-sized buffers and runtime-sized
  arrays `[n]T` cannot be used in type declarations. Cyclic aliases and cyclic
  definitions not broken by indirection (pointer, array, map, etc.) are errors.
- Type declarations may appear in function bodies (block-scoped).

### 6.15 Generics

```
TypeParams    = '<' TypeParamList '>' | '[' TypeParamList ']' .
TypeParamList = TypeParam { ',' TypeParam } [ ',' ] .
TypeParam     = identifier [ Constraint ] [ '=' Type ] .
```

- Functions, methods (including interface methods), structs, enums, and
  interfaces may declare type parameters. Use angle brackets for enums
  (§6.10). The other declarations also accept square brackets. Arguments
  at use sites always take angle brackets (§3.3). Names in a list must be
  distinct. A trailing comma introduces no parameter.
- Each constraint applies **only to the immediately preceding name**. An
  omitted constraint means `any`. In `<T, U G>` only `U` must satisfy `G`.
  To preserve the former grouped meaning write `<T G, U G>`. This change
  affects neither value parameter groups nor field or result groups.
- Resolve constraints and defaults in the declaration's lexical environment,
  including any enclosing type parameters. All names in this parameter list
  shadow outer names throughout the list. A **constraint** may refer to
  later parameters. For `<T U, U>`, check `T` against the supplied type for
  `U` even if an outer type is named `U`. Reject cycles of parameter bounds
  through aliases or type-list terms, including `<T T>` and `<T U, U T>`.
  An occurrence inside a constructed type such as `Comparable<T>` does
  not by itself create such a cycle.
- A **default** may refer to earlier parameters in its list only. Reject
  self and forward references even if an outer name has the same spelling.
  Reject cyclic default expansion, including cycles through other
  declarations or aliases. After the first default all parameters must have
  defaults.
- Validate each default at declaration, even when unused. For each possible
  cut between supplied and omitted arguments, complete the entire omitted
  suffix using its defaults. Each default must be a valid type argument
  satisfying its substituted constraint for every admissible supplied
  prefix. In particular, a later parameter mentioned in that constraint
  will also have its default when this argument is omitted.
- **Valid type arguments.** Every type argument instantiating a generic
  declaration (or written as a default) must be a complete value type—not
  `void`, `const T` (§6.16), `[...]T`, a runtime-sized array `[n]T`, a
  runtime-sized buffer `buffer<T, n>`, or a family (`array<T>`, bare `buffer`,
  or a bare generic struct/enum/interface with required parameters; families
  appear as type arguments only inside family constraints such as `Box<Box>`,
  §7.3).
- **Application.** Supply a positional prefix, then substitute trailing
  defaults left to right into subsequent defaults. Substitute the completed
  list into all constraints before checking them.
  For `<T, U = T, V = []U>`, supplying `int` yields `int, int, []int`.
  Check the completed list at the use site, including method visibility.
  Missing required arguments, extra arguments, holes, and empty `<>` are
  errors. A trailing comma supplies no argument. Completion precedes
  identity, method lookup, satisfaction, and specialization. Omission
  substitutes the resolved types, never their source spellings. A default
  may name a private type visible where declared. Another package can
  omit that argument without permission to name the type, but gains no
  access to its private members. Check satisfaction in the instantiating
  package (§6.11). A deprecated name in a default is a reference at the
  declaration, with no new reference when the default is applied (§3.6).
- These rules cover type references, literals, function values, calls and
  method calls. Omitting the entire list applies all defaults when all
  parameters have them. Otherwise a bare name retains its family meaning
  where allowed (§7.3), and is invalid where a specialization is required.
  For a bare enum qualifier (§6.10.1), a variant selected by `use` (§4.4.1)
  or an enum name as a default pattern (§10.9.1), apply contextual
  specialization before defaults. An explicit list always uses defaults
  for omitted slots.
  There is no inference from call arguments, payloads, or function signatures.
- **Receiver type parameters** declare fresh names for every position, even
  defaulted ones. In `func (b *Box<T>) m()`, `T` inherits the corresponding
  receiver constraint. Receiver arguments must be fresh identifiers, distinct
  from existing type names and from method type parameters. Constraints,
  defaults, and partial lists are invalid in the receiver itself.
- Each distinct list of resolved type arguments produces a separate
  specialization (monomorphization). A boxed type-list interface value
  type cannot instantiate a type parameter constrained by a type list,
  concrete type, `~T` term or family (§7.3); however, for any type-parameter
  term `A` produced by recursively expanding type-list interfaces in the
  declared constraint **before** substituting `A = L` (where `A` itself was
  validly instantiated with `L`, as in `struct Pair<T Empty, U T = T>`,
  `struct Triple<T, U T = T, V U = U>`, or a generic type-list interface such
  as `interface Wrap<X> { X }` or `interface OrString<X> { X | string }`),
  substituting `L` for `A` matches `L` identically (in addition to `L`'s
  members), preserving reflexivity (`T` satisfies `T` and `OrString<T>`).
- Generic bodies are checked once, universally: every operation must be valid
  for every type the constraint admits (§9.2). `==`/`!=` are always available.
  Resolve names, complete omitted arguments, choose implicit conversions,
  array/string `+` interpretations (§9.3.3) and explicit casts to optionals,
  boxed type lists, or fixed buffers (§7.5), and select `try` rules **in the generic body** using the declared
  static types. Specialization substitutes types into those decisions. It
  cannot introduce or remove a conversion or change which return rule
  applies because two types now coincide.

For example, `Pair<int>` below denotes `Pair<int, int>`. The call
`identity(1)` uses the declared default even if its result is assigned to
`any`. The call `identity("x")` fails because the parameter then has type
`int`. Write `identity<string>("x")` to select another specialization.

```ocean
struct Pair<T, U = T> { Left T; Right U; }
func identity<T = int>(x T) T { return x; }
```

Declarations with `<T = int, U>`, `<T = U, U = int>` or `<T Error = int>`
are invalid, respectively for a missing trailing default, a forward
reference and an unsatisfied constraint.

### 6.16 `const`

`const T` as the type of a global variable (`Limit: const int = 10;`) makes
the variable immutable. It is only allowed there and in `extern` variables
(§11.6); a local variable, parameter, struct field, element, map, result,
type argument, or cast type cannot be `const T` (ordinary parameters and locals
are copies, so const would protect nothing the caller can see; for borrowed
`buffer<T, N>` parameters see §6.8); as a pointee it
makes a read-only pointer, `*const T` or `buffer<const T>` (§6.4). An
Ocean-defined `const` global requires an initializer (`extern const T name;`
does not, §11.6). `p: const *T` is an immutable pointer
variable; what it points to is not const (that is `*const T`, §6.4).

Immutable storage is a const variable and any part of it held by
value: a struct field, an element of an array, dynamic array, sized buffer, or
`array.data` indexed directly, or a map entry. It cannot be assigned,
incremented, appended to, removed from, deleted from (`delete`), released
(`free`), copied into (`xs.data = {...}`), used as an `asm` operand, or
borrowed by a pointer-receiver method (`s.bump()` with `func (p *P) bump()`).
Value-receiver methods and reading are allowed.

Pointers to immutable storage are read-only (§6.4): its address (`&Limit`,
`&s.arr[1]`, `&extern.name` of a const extern variable) is a `*const T`, and
`xs.data` of a const array, string, or dynamic array is a `buffer<const T>`,
except that a const string's `.data` passed directly as an argument of an
extern call is a `buffer<i8>`, since the call receives an isolated copy
(§11.6). A const sized buffer converts implicitly only to `buffer<const T>`, and cannot
be cast directly with `->` to a mutable pointer, buffer view, or `extern func`
type (unsized `buffer<U>`, fixed `buffer<U, N>`, runtime-sized `buffer<U, n>`,
`*U`, `*void`, or `extern func(...) ...`; read-only casts such as
`buffer<const U>`, `*const U`, `*const void`, integer address casts, and
non-aliasing value/copy conversions such as same-type identity casts
(`-> buffer<T, N>`), defined-type buffer copies, or `-> [N]U` / `-> [n]U` array
copies follow §6.4 and §7.5; dropping const via pointer/buffer
reinterpretation to obtain a mutable pointer, buffer view, or `extern func`
requires casting through a read-only pointer/buffer first, §6.4, though
unchecked integer address round trips remain permitted under §7.5); nor may an
addressable const sized buffer be passed to any Ocean or C parameter of sized
`buffer<T, N>` type or as a C variadic argument (§11.6) (which borrows the
caller's storage and may write through it, §6.8; copy it to a mutable local
first, or pass a read-only pointer/buffer such as `b -> buffer<const T>` or
`&b` to a C variadic—non-addressable `const` map entries such as `CM["k"]`
follow §6.8's call-scoped temporary copy rule).
Const does not reach through pointers: given `s: const S` with a field
`q *int`, `*s.q = 1` is allowed.

Reading a const variable gives an ordinary value: `n := Limit;` declares a
mutable `int`, since assignment copies (§12).

---

## 7. Type relations

### 7.1 Identity

Types are identical if they are the same named declaration with identical type
arguments; or structurally equal composite types (same kind, identical
elements, same lengths/sizes, same `mixed` flag, same normalized calling
convention for `extern func` types, and for anonymous records the same
normalized `@pack`, explicit record `@align(n)`, `@abi(...)`, and field
`@pack`/`@align(n)`); or the same built-in type (treating `i64`≡`int`,
`u64`≡`uint`, `f64`≡`float`). All runtime-sized array types with identical
element types are identical to each other regardless of their runtime length
expressions (so `[n]T` and `[m]T` are identical, and `*[n]T` and `*[m]T` are
identical), while remaining distinct from fixed `[N]T` and length-erased
`array<T>` (so `*[n]T` is not implicitly assignable to `*array<T>`; use an
explicit pointer cast `p -> (*array<T>)`, §7.5). Likewise, all runtime-sized
buffer types with identical element types are identical to each other
regardless of their runtime length expressions (so `buffer<T, n>` and
`buffer<T, m>` are identical), while remaining distinct from fixed
`buffer<T, N>` and unsized `buffer<T>`. Defined types are identical only to themselves.
An empty `interface{}` is identical to `any`.

For anonymous method interfaces, compare the method sets by name
(including the package for unexported names) and signature (§6.11),
ignoring method order and renaming method type
parameters positionally. **Identity** additionally requires defaults
at the same positions with identical resolved types after this renaming.
Satisfaction and identity are separate checks. For example,
`interface { F<T = int>() T; }` and `interface { F<T = string>() T; }`
satisfy each other but are distinct types. They cannot share a payload
binding across alternative patterns (§10.9.1). Calls through either
interface use its own defaults.

Anonymous boxed type-list interfaces (`interface { ... }`, §6.11) and inline
boxed type lists (`T1 | T2`, §7.3, including synthesized boxed type-list
results) are identical to each other iff, after recursively expanding any
non-`~` boxed type-list interface terms in source order (without expanding
type parameters into their constraints, deduplicating, or reordering), they
have the same number of terms and identical term types and `~` flags at every
position. Named boxed type-list interfaces follow the named-declaration rule
above and remain distinct from anonymous/inline lists and from other named
declarations with the same terms (while an anonymous `interface { Num }`
expands `Num` and is therefore identical to `interface { i16 | i32 }` and
`i16 | i32` when `interface Num { i16 | i32 }`). Single-term `interface { M }`
naming a method-only interface `M` is an anonymous method interface (§6.11)
and follows the method-interface rule above.

### 7.2 Assignability (implicit conversion)

A value of type `A` is assignable to destination `D` (in declarations,
assignments, arguments, returns, composite elements, map keys, switch
cases, contextually typed ternary branches (§9.11), match arm results
and the element or collection selected in §9.3.3) under any of the rules
below.
Resolve aliases first. In numeric and collection rules a distinct definition
does not stand for its underlying type (§6.14).

1. `A` and `D` are identical, or
2. both are integer types and every value of `A` fits in `D`: same signedness
   with `width(D) ≥ width(A)`, or `A` unsigned, `D` signed and
   `width(D) > width(A)` (e.g. `u8`→`i16`, `i8`→`i32`; not `int`→`i8`, not
   `u64`→`int`, not signed→unsigned), or
3. both are float types and every value of `A` is a value of `D`: `f16` and
   `bf16` to `f32`, `float`, `f80` and `f128`, `f32` to `float`, `f80` and
   `f128`, `float` to `f80` and `f128`, and `f80` to `f128` (`f16` and `bf16`
   do not convert implicitly to each other), or
4. `D` is an empty method-only interface (including `any`), or `D` is a
   non-empty method-only interface `A` satisfies (where a boxed type-list
   source `A` satisfies `D` iff every expanded term of `A` is an exact non-`~`
   term statically satisfying `D` in the converting package; this preserves
   already-established implementations from `A`'s method-only interface terms
   without a fresh runtime visibility check, §6.11), or `A` is itself a
   method-only interface/`any` and `D` is a method-only interface (checked at
   runtime if `A` does not statically widen to `D`, §6.11), or
5. `A` is `null` and the underlying type of `D` is an interface
   (including `any` and boxed type-list interfaces), or
6. `D` is `*void` and `A` is a mutable pointer, mutable unsized buffer, or
   `extern func` type (§6.13); or `D` is `*const void` and `A` is any pointer
   (mutable or `const`), unsized buffer (mutable or `const`), or `extern func`
   type; or `A` is `*T` and `D` is `*const T`, or `A` is `buffer<T>` and `D` is
   `buffer<const T>` (§6.4), or
7. `D` is a boxed type-list interface `A` belongs to (§7.3), or
8. `D` is a generic family (e.g. `Box` with a required parameter, `buffer`,
   `buffer<T>`, `array<T>`) that `A` belongs to (§7.3; `mixed []I` follows
   rule 10; sized-to-unsized `buffer<T, N>` / `buffer<T, n>` conversions remain
   subject to rule 11's addressability and read-only restrictions), or
9. `A` and `D` are `string` and `[]i8` (either direction; copies), or
10. buffers and fixed arrays of the same kind with identical element types and
    equal static lengths (or recursive length erasure to `array<…>` from fixed
    or runtime-sized dimensions, such as `[2][2]int` → `array<array<int>>`,
    `[2][n]int` → `array<array<int>>`, and `[N]T` / `[n]T` → `array<any>`); or dynamic arrays where either:
    `[]C` → `[]I` / `mixed []I` (when `I` is any interface—method-only or
    boxed type-list, including `any`—`C` is not an interface, and `C` is
    assignable to `I` under rule 4 or §7.3); or `[]I1` / `mixed []I1` →
    `[]I2` / `mixed []I2` when either (a) `I2` is a method-only interface
    and `I1` is a method-only interface or a boxed type-list interface
    assignable to `I2` under rule 4 (performing a per-element runtime
    conformance check whenever `I1` is a method-only interface that does
    not statically widen to `I2`, §6.11), or (b) `I2` is a boxed type-list
    interface and `I1` (method-only or boxed type-list) belongs to `I2`
    under §7.3 (direct membership for method-only `I1`, or set inclusion
    for boxed type-list `I1`). Whenever a `mixed []I1` source converts to a
    homogeneous `[]I2` destination, a runtime homogeneity check verifies
    that all elements share one concrete dynamic type (trapping on
    mismatch, §6.6, §13.4). (`[]i8` is **not** assignable to `[]i32`, and
    `[]any` or `[]Big` does not convert to `[]Small` when `Small` is a
    boxed type-list interface not covering its terms.)
11. A fixed or runtime-sized array (`[N]T` or `[n]T`) is assignable to
    `array<T>` (including recursively across nested array dimensions). Any
    destination whose type has runtime array dimensions (including local
    variables, struct fields, pointer dereferences `*p`, indexed array
    elements `cells[i]`, and expression destinations such as ternary/match
    branches) accepts the array shapes specified in §8, adopting the supplied
    length at each runtime dimension. An unsized-buffer destination (`buffer<T>`
    or `buffer<const T>`) accepts a sized buffer with identical element type `T`
    by address: an addressable mutable fixed buffer `buffer<T, N>`, an aliasing
    `p->buffer<T, N>` cast view (§6.8), a runtime-sized `buffer<T, n>`, or a
    `buffer<T>{…}` literal converts to `buffer<T>` or `buffer<const T>`, while
    an addressable read-only fixed buffer (`const`, reached through `*const`/`buffer<const T>`, value-parameter
    field, or enum payload, §6.4, §6.7, §6.10, §6.16) converts only to
    `buffer<const T>`; non-addressable fixed-buffer rvalues, map entries, and
    unaddressable packed fields are rejected (§6.7.4, §6.8, §6.9, §9.9).
12. `D` is a built-in optional or a type parameter guaranteed to be one,
    and the conversion is permitted by §7.2.1.

**Type parameters.** When `A` or `D` contains a type parameter and rule 12
does not apply, `A` is assignable to `D` iff every admitted substitution
pair `(a, d)` — choosing one identical admitted type (including any
admitted interface type) for occurrences of the
same type parameter, and respecting `~T` so distinct defined types never
satisfy an exact or mismatched underlying type — is assignable under rules
1–11 (and §6.4 for adding `const` on pointers and buffers, with no optional
conversion; for boxed type-list destinations—and for dynamic-array conversions
under rule 10 into `[]I` or `mixed []I` where `I` is a boxed type-list
interface—element conversion into the boxed type list uses §7.3's generic-body
rule, selecting direct membership or one uniform widening target once in the
generic body rather than choosing a different target per substitution; ordinary
assignment to a method interface under rules 4 and 10 checks every
admitted substitution, so `T E1 | E2` is assignable to `Error` when both
`E1` and `E2` satisfy `Error`, even though `T` contributes no methods for
direct calls, constraints or `try` propagation under §6.11). For
example, with `T i8 | i16`, `T` is assignable to `int`
(rule 2); with `U float | f128`, `float` is assignable to `U` (rules 1 and
3); with `V i8`, `i8` is assignable to `V` (rule 1). A method-interface
constraint term such as `any` or `Error` admits arbitrary implementing
types rather than only the boxed interface type itself, so `float` is not
assignable to `U f128 | any`. With `T ~int`, neither
`T → int` nor `int → T` holds because `~int` admits defined types. A type
parameter `D` admitting both optional and non-optional types rejects `null`
(§7.2.1).

Converting an already-typed `float` (`f64`) value to `f32` requires an
explicit cast. A literal can take the destination type, as in
`small: f32 = 1.5;`.

Boxing a value in `any` preserves its concrete type, including the identity
of a defined type. For example, given `type Count int;`, assigning
`boxed: any = 5->Count;` stores a `Count` that can be recovered with
`boxed.(Count)`.

Integer and character **literal** values (including optionally negated
integer literals) are additionally assignable to any built-in integer type
whose range contains the value, to any built-in floating type (they become
float literals), and to any built-in `complex<U>` type (converting to its
floating part type `U` with a zero imaginary part, §6.2.2). Literals out
of range for an integer type are an error ("integer literal is out of
range"). An integer or character literal of any width becomes a float (or
complex real part) rounded once, to nearest-even, directly to the
destination floating width. A literal too large for that width becomes
infinity with a warning ("integer literal is out of range for
`f16`/`bf16`/`f32`/`f64` and becomes infinity; cast it with `->f64` if
that is intended"); this also applies to an explicit `->f32` cast (or
complex cast with non-`f64` part type). An explicit `->f64` (or `->float`
or `->complex128`) cast suppresses the warning. An untyped literal does
not convert to a defined type.

An `any` value is **not** implicitly assignable to an array, dynamic array, or
map destination; use an assertion.

#### 7.2.1 Implicit optional wrapping

Where a value must be assignable to `Optional<T>`, including a function
result, apply the following rules in order.

1. A literal `null` denotes `none`. An expression already of the destination
   type retains its tag and payload. Resolve a leading dot or a bare
   qualifier naming the built-in optional against that outer optional
   only (§6.10.1). Check contextual ternaries and matches against the
   destination (§9.11, §10.9.3) before considering a wrapper.
2. Otherwise check the source as a single argument to
   `Optional<T>.value`, using `T` for literal typing and ordinary implicit
   conversions. For a bare generic qualifier naming a different enum,
   take the specialization from `T` if it names that enum, otherwise
   apply §6.15. The same rule applies to the qualifier retained by a
   `use` binding. Look through at most this one optional layer. Disable
   further implicit wrapping for that same argument.
   Success constructs one present value, evaluating the source once.
   Failure is a compile-time error. A typed null interface, for instance,
   can be a present interface value.

For an `Optional<Result<int>>` return type, `return Result.error("bad");`
constructs a present `Result<int, string>` holding an error. So does
`return error("bad");` after `use Result.error;`. A leading dot still
selects from the outer optional, so `return .error("bad");` is invalid.
The explicit form is `return .value(.error("bad"));`.

Apply these rules independently at each destination, including each
parameter, field and explicit payload slot. No wrapping is inferred in
the absence of a destination. Only the selected branch or arm is converted
at runtime. This rule does not unwrap or map an optional,
change equality or constraint satisfaction, or insert a `Result` constructor.

```ocean
n: Optional<int> = 3;                  // value(3)
a: Optional<int> = null;               // none
b: Optional<Optional<int>> = a;        // value(none)
c: Optional<Optional<int>> = null;     // none
d: Optional<Optional<int>> = .value(3); // value(value(3))
e: Optional<any> = .value(null);       // present null interface
```

In generic code (§6.15), select one rule for every admitted substitution.
Preserve the tag by identity when the constraints guarantee the exact
destination type, as in `func keep<T Optional<int>>(x T) Optional<int>
{ return x; }`. Otherwise wrapping requires that the argument conversion
to the payload type be valid for every substitution. If neither rule
works uniformly, reject the assignment. In particular, a parameter of
type `T` with `T Optional<int> | int` cannot be returned as `Optional<int>`.

For **assignment to a type parameter** `D`, apply these optional rules
only if every admitted `D` is a built-in optional after alias resolution.
Check the same choice (identity, absence or one wrapper) against every
admitted source and destination pair, respecting shared parameters.
For wrapping, determine numeric literal typing once over the full
set of possible payload types (§7.4), then check the conversion against
each corresponding payload type. For example, returning `Optional<int>` as
`D Optional<int> | Optional<Optional<int>>` is invalid. Identity alone
cannot handle the second destination and wrapping cannot handle the
first. If `D` also admits non-optionals, only ordinary rules that work
uniformly without optional conversions apply, such as returning a value
already of type `D`. In particular, converting `null` to `none` belongs
only to rule 12 of §7.2. A parameter admitting both optional and
non-optional types cannot accept `null` by combining rules 5 and 12.

A type parameter supplies no enum lookup context (§6.10.1) or composite
literal type (§9.6), even with a single exact optional constraint.
Type `{…}` standalone before checking its conversion to `D`.
For example, in `func makeOpt<D Optional<[]int>>() D`, returning
`{1, 2}` fails because the inferred `[2]int` cannot supply `[]int`.
Returning `[]int{1, 2}` succeeds. These assignment rules do not change
the declared result signature used for `try` (§9.12).

For `func wrap<T>(x T) Optional<any> { return x; }`, the constraint does
not guarantee identity, but every `T` can be boxed in `any`. Thus
`wrap<Optional<any>>(null)` returns a present value containing a boxed
absent optional. The same wrapping occurs in
`func put<U, D Optional<any>>(x U) D { return x; }` even when `U` and
`D` are both instantiated with `Optional<any>`.

Initializing `Optional<Optional<int>>` directly with `3` would require
two implicit wrappers and is invalid. A bare `return;` never supplies a
value for implicit wrapping (§10.10).

### 7.3 Constraints, type lists, and families

A constraint is a union of terms `T1 | T2 | ~T3`.

- An exact term `T` matches `T` and its aliases, preserving integer width and
  defined-type identity (`int | float` does not admit `i8` or `type ID int`).
- `~T` matches any type whose underlying representation is identical to `T`'s,
  including defined types (`~int` admits `type ID int`, not `i32`).
- A term naming a type-list interface expands to its terms; a term naming a
  method interface requires satisfying that interface.
- **Families** (directional; a family value does not satisfy a concrete type):
  - A bare generic struct or enum name with required parameters admits
    every specialization. For `Box<T>`, `Box<int>` admits only that one
    specialization and `Box<Box>` admits `Box<Box<int>>`, etc. For
    `Box<T = int>`, bare `Box` denotes `Box<int>` even in a constraint.
  - `buffer` admits any buffer; `buffer<T>` admits buffers of element `T` of any length.
  - `array<T>` admits arrays of `T` of any length; `array<any>` any array. Not
    dynamic arrays or buffers.
  - `mixed []I` as a constraint admits `mixed []I`, homogeneous `[]I`, and
    any dynamic array `[]E` or `mixed []E` whose element type `E` statically
    satisfies `I` as a constraint (without runtime conformance checks,
    boxed type-list rule-4 conversions into non-empty method-only `I`, or
    numeric widening).
- Type arguments do not undergo numeric conversion: `Box<i8>` does not satisfy `Box<int>`.
- A type list may be used directly as a parameter or result type
  (`func f(x, y int | float) int | float`). Such a value is boxed; operations
  dispatch on its runtime type. These rules also govern binary operations
  where one operand is a boxed type-list value and the other is or contains
  a type parameter (§9.2), except that `+` and `+=` where either operand's
  static type is a fixed or dynamic array (including parameterized array
  types such as `[]T` or `[N]T`) or `string` always follow §9.3.3 without
  falling through to runtime type-list dispatch. Comparisons have type `bool`. The static type
  of any other operation is the §9.2 result when that result is identical for
  every admitted pair of members (so
  for `a varuint(4) | varuint(8)` and `b varuint(16)`, `a + b` is `varuint(16)`);
  when the pairs disagree, the result is a boxed type list of the distinct
  pair results, so every runtime value is one of its terms
  (`varuint(4) | varint(8)` plus `varuint(16)` has type `varuint(16)|varint(17)`:
  a `varuint(4)` operand gives a `varuint(16)`, a `varint(8)` operand a
  `varint(17)`). When the distinct pair results are unbounded (for example from
  a `~T` or family term) or include a type that cannot appear as a type-list
  term (such as a runtime-sized array `[n]T` or a parameter-dependent dynamic
  array, §6.6), the result is `any`. When at least one operand is a
  boxed type-list value and either operand's static type is or contains a
  type parameter, check validity across all admitted substitutions (binding
  every occurrence of the same type parameter to one identical admitted
  type, including any admitted interface type) and choose the non-comparison
  static result type in this order:
  (1) one identical parameter-free concrete type if every admitted
  substitution produces that concrete type; (2) the non-boxed operand's
  declared static type if only one operand is a boxed type-list value and,
  for every admitted substitution of the type parameters, every runtime
  member of the boxed operand produces that same substituted type (yielding
  unboxed `*T` for `p + n` with `p: *T`, `n: i32 | int`, and `T` for
  `x + u` with `T i16 | i32`, `x: T`, `u: i8 | i16`); (3) otherwise, a
  boxed type list of the distinct pair results across all admitted
  substitutions, or `any` if that set is unbounded or includes a type that
  cannot appear as a type-list term (such as a runtime-sized array `[n]T` or a
  parameter-dependent dynamic array, §6.6). In either case, order the terms
  of a synthesized boxed type list deterministically by iterating the left
  operand's expanded terms in source order as the outer loop and the right
  operand's expanded terms in source order as the inner loop (expanding
  each type parameter by its declared constraint terms in source order and
  skipping pairs with conflicting substitutions for the same type
  parameter), keeping each distinct pair result at its first occurrence.
  When assigning a typed value `A` that is not itself a boxed type-list
  value to a boxed type-list destination `D` (expanding named type-list
  interfaces in source order without expanding type parameters into
  separate terms): (1) direct membership takes precedence over numeric
  widening—if `A` (or every admitted type of `A`) is directly accepted by
  `D`'s terms without numeric widening across all admitted substitutions
  (respecting shared type parameters and `~T`), box `A` as its own concrete
  type (so assigning `i8` to `int | i8` boxes `i8`); (2) otherwise, choose
  numeric widening once in the generic body (§6.15) to the first exact
  (non-`~`) listed term `U` of `D` (either a concrete built-in integer or
  floating type, or a type parameter admitting only built-in integer or
  floating types) such that every admitted substitution pair `(a, u)` is
  either identical or widens between built-in integer types or between
  built-in floating types (rules 1, 2 or 3 of §7.2; e.g. an `i8` value to
  `int`; `f32` to `float`; `T f16 | f32` to `f32 | float` selects `f32`,
  and `f32` to `T | f128` with `T f32 | float` selects `T`; `i8` to
  `T | int` with `T u8 | i16` or `T i8 | string` widens to `int` even when
  `T` is `i16` or `i8`, whereas `T i16 | i32` widens to `T`, and
  `T i8 | f32` to `i16 | float` is rejected because no single term accepts
  both). Assigning one boxed type-list value to another follows the
  set-inclusion rule below without numeric widening, preserving its
  runtime dynamic type (so `f16 | f32` is not implicitly assignable to
  `f32 | float`). For untyped numeric and character literals see §7.4.
- A set fits another set only if every term of the first is covered by the
  second. This applies to boxed type-list assignability (§7.2 rule 7),
  widening union conversions (§7.5) and one type parameter's constraint
  satisfying another type parameter's constraint (§6.15); narrowing
  `Union → Union` and numeric union conversions follow §7.5. A boxed
  type-list interface value type itself cannot instantiate a type parameter
  constrained by a type list, concrete type, `~T` term or family—it can
  instantiate only an unconstrained type parameter (or empty method-only
  interface constraint such as `any`, §6.11), or a constraint whose
  expansion (recursively expanding type-list interfaces in the declared
  constraint **before** substituting type arguments) yields a type-parameter
  term `A` whose substituted type is that same boxed type-list interface
  (§6.15).

### 7.4 Untyped literals and default types

Integer literals and character literals are untyped: they take the type demanded
by context when the value fits (§7.2), and otherwise default to `int` (or the
`uint`, `varuint(k)`, or `varint(k)` type given in §2.5 when the value is
outside the `int` range). For example, `y: i8 = -2;` and `z: u32 = 531;` use
the stated integer types. In a non-assigning binary operation with a typed
built-in integer or floating operand (or a built-in `complex<U>` operand in
`+`, `-`, `*` or `/`, §6.2.2), a direct integer or character literal takes
the other operand's type if it fits (§7.2), and otherwise takes its default
type (§2.5). When the other operand is a type parameter `T`, choose this
rule once in the generic body (§6.15): `T` supplies `T` if every type
admitted by `T` is a built-in integer or floating type (or also a built-in
`complex<U>` type in `+`, `-`, `*` or `/`) accepting that literal (§6.2.2,
§7.2); otherwise determine the literal's default type once before checking
the binary operation for every admitted type of `T` (§9.2). Thus with
`T i8 | i16` and `x: T`, `x + 10` types `10` as `T` (producing `T`),
whereas `x + 128` defaults `128` to `int` once (producing `int` even when
`T` is `i16`). With `T u8 | f32`, `x + 1` types `1` as `T`.

For a **boxed type-list destination** (§7.3, including named type-list
interfaces and `Optional<L>` payloads where `L` is a boxed type list,
§7.2.1), inspect its expanded terms in source order (expanding named
type-list interfaces without expanding a type parameter into its separate
constraint terms):

- An integer or character literal takes the first exact (non-`~`) listed
  term that is a built-in integer, floating or `complex<U>` type accepting
  that literal (§6.2.2, §7.2), or a type parameter `T` (or parameterized
  `complex<V>`) whose every admitted type is a built-in integer,
  floating or `complex<U>` type accepting that literal (using the selected
  type at specialization). If no exact term matches, determine its default
  type once (§2.5) and check §7.2/§7.3 assignability.
- A floating literal takes the first exact (non-`~`) listed term that is a
  built-in floating or `complex<U>` type (rounding and range-checking
  directly at its precision, or `U` for `complex<U>`, §2.6, §6.2.2), or a
  type parameter `T` (or parameterized `complex<V>`) whose every admitted
  type is a built-in floating or `complex<U>` type (checking
  range across all admitted types in the generic body and rounding at
  specialization). If no exact term matches, default the literal to
  `float` once and check §7.2/§7.3 assignability.
- In non-assigning binary operations, compound assignments (§9.2) and
  non-optional casts (§7.5), a boxed type-list target or operand does not
  supply its term types to a direct numeric or character literal: the
  literal takes its default type (§2.5 or `float`) before §7.3, §7.5 or
  §9.2 checks the operation.

When assigning a direct numeric literal to a type parameter `T` (including
a compound assignment target, §9.2), use the set of all types admitted by
`T` as the possible destinations. When assigning or casting a direct
numeric literal to `Optional<T>` (where `T` is a type parameter) or to a
type parameter guaranteed to be a built-in optional (§7.2.1, §7.5), use
the set of all admitted payload types as the possible destinations. (For
any other `Optional<U>` where `U` is not a bare type parameter—including
concrete types, parameterized `complex<V>` and boxed type lists—apply the
assignment rules for `U` directly, without further implicit wrapping,
§7.2.1.)

- An integer or character literal takes the selected destination type when
  every possible destination is a built-in integer, floating or
  `complex<U>` type accepting that literal (§6.2.2, §7.2). Otherwise
  determine its default type once.
- A floating literal takes the selected destination type when every
  possible destination is a built-in floating or `complex<U>` type. Check
  range for all of them (against `U` for `complex<U>`). Otherwise default
  the literal to `float` once.
- In either default case check the resulting typed value for ordinary
  assignment to every possible destination (without further implicit
  optional wrapping when checking optional payloads, §7.2.1). For
  `T u8 | string`, assigning `100` to `T` or `Optional<T>` defaults `100`
  to `int` and fails. For `Optional<complex<f128>>`, `0.1` rounds
  directly to `f128` as the real part. For `D Optional<f32> | Optional<f128>`,
  `0.1` uses the selected precision. For `D Optional<f128> | Optional<any>`,
  it defaults to `float` and is widened or boxed. Replacing `f128` in the
  latter constraint with `f32` makes the conversion invalid.

For a floating-point literal, including an optionally negated literal
inside parentheses, select the type before rounding or checking range.
In every context below, including generic specialization, apply the
selected type's rounding procedure (§2.6). Parentheses preserve these
contexts.

- In an assignment destination (§7.2), use the expected built-in floating
  type (`f16`, `bf16`, `f32`, `float`, `f80` or `f128`, subject to §6.2),
  the real part type `U` of a built-in `complex<U>` destination
  (promoting with a zero imaginary part, §6.2.2, including when `U` is a
  type parameter), or the first matching exact listed floating,
  `complex<U>` or floating/complex-constrained type-parameter term of a
  boxed type-list destination (§7.3).
  This includes map keys, switch cases, match arms and optional payloads,
  including the payload conversion in §7.5 case 3. Thus `m[0.1]` for
  `map[f128]int` rounds the key directly to binary128, and `0.1` assigned
  to `f16 | f32` rounds directly to `f16`. If a destination
  type parameter admits only built-in floating or `complex<U>` types,
  check range for all of them and use the selected type at specialization.
  For example, returning `1.00048828125000000001` as `Optional<T>` with
  `T f16 | f32` gives a present `1.0` for `f16`. The intermediate binary64
  value is exactly halfway between adjacent binary16 values.
  A defined floating or complex type still requires explicit conversion (§6.14).
- As the direct operand of a cast to a concrete floating type or a
  `complex<U>` type (where `U` is a concrete floating type or a type
  parameter admitting only valid complex part types, §6.2.2), use the
  precision of the target (or its real part type `U`, checking range for
  every admitted type of `U` and rounding at specialization), following
  aliases and definitions to the underlying type. For `type Wide f128;`,
  `0.1 -> Wide` rounds directly to binary128, and for `T f16 | f32`,
  `1.00048828125000000001 -> (complex<T>)` rounds directly to `f16` when
  `T` is `f16`. Both `(-0.1) -> f128` and `-0.1 -> f128` give the same
  result (§3.4). With `type Narrow f32;`, `1e300 -> Narrow` is out of
  range.
- A direct cast to a type parameter, as in `0.1 -> T`, follows the
  optional cast rules (§7.5) if the parameter guarantees a built-in
  optional. Otherwise it first types the literal as `float` and then
  performs the cast, even if the constraint admits only floating types.
  For `T f32 | f128`, the `f128` specialization therefore widens a
  binary64 value. A direct return of
  `0.1` to a result of type `T` uses the assignment rule above.
- For a direct floating literal on the right of a compound assignment
  (§9.2), apply the same literal typing, range and rounding rules as for
  assignment to the target, except that a boxed type-list target does not
  supply its term types (the literal defaults to `float`). This includes
  type parameters admitting only built-in floating or `complex<U>` types.
  For instance, `x += 0.5;` is valid for `x: T` with `T f32 | f128`.
- In non-assigning numeric binary operations, including comparisons,
  a typed built-in floating operand supplies its type to a direct
  floating literal on the other side. In `+`, `-`, `*` and `/`, a
  built-in `complex<U>` operand likewise supplies its real part type `U`
  and promotes the literal with a zero imaginary part (§6.2.2). A type
  parameter `T` supplies `T` if it admits only built-in floating types,
  or only built-in floating and `complex<U>` types in `+`, `-`, `*` and
  `/`. Choose this rule in the generic body, check range for every
  admitted type and apply §2.6 at specialization (§6.15). Thus for `x: T`
  with `T f32 | f128`, `x == 0.1` compares at the precision of `T`,
  and `x + 1e400` fails the range check for `f32`. With `T f80 | f128`
  on an x86 target, `x + 1e400` is valid.
- In the absence of these contexts the literal defaults to `float`.

String literals are `string`.

### 7.5 Explicit conversions (`x->T`)

For a built-in optional destination, including a type parameter admitting
only built-in optionals, use **Casts to an optional** below. Select one
case for all possible destinations in the generic body (§6.15). For a
parameter admitting both optional and non-optional types, require one
ordinary rule valid uniformly without using optional wrapping or
constructing `none`. Specialization cannot switch rules. For instance,
given `type N Optional<any>;`, a cast from `N` to `D` with
`D Optional<any>` preserves the tag by case 2. With
`D Optional<any> | any` the cast is invalid. Representation conversion
cannot handle every destination.

For destinations outside **Casts to an optional**, first type a direct
untyped numeric or character literal operand (preserving parentheses and
unary `-`, §7.2, §7.4) by following aliases and definitions of `T` to its
underlying type `U`:

- an integer or character literal takes `U` when `U` is a concrete built-in
  integer type accepting it (§7.2), converts directly to `U` when `U` is a
  concrete built-in floating type (§7.2), or produces a value of type `U`
  (`complex<V>`) with the literal converted directly to `V` as the real
  part and zero imaginary part when `U` is a built-in `complex<V>` type
  (§6.2.2, including when `V` is a type parameter);
- a floating literal takes `U` directly when `U` is a concrete built-in
  floating type, or produces a value of type `U` (`complex<V>`) with the
  literal rounded directly to `V` as the real part (checking range across
  all admitted types of `V`, §7.4) and zero imaginary part when `U` is a
  built-in `complex<V>` type (including when `V` is a type parameter);
- for every other non-optional target (including an integer target too
  narrow for the literal such as `300 -> u8`, boxed type lists, interfaces
  and `any`, non-optional type parameters, and pointers), default the
  literal once (§2.5 or `float`) before checking convertibility below. For
  example, `100 -> SmallInt` and `0.1 -> SmallFloat` fail for
  `SmallInt { i8 | i16 }` and `SmallFloat { f16 | f32 }`, while
  `100 -> SmallAny` (`i8 | any`) boxes `int` and `0.1 -> SmallFloatAny`
  (`f16 | any`) boxes `float`.

The ordinary rules allow `x->T` when any of the following hold:

- `x` is assignable to `T` (excluding casts whose target has a runtime array
  length `[n]U` or runtime buffer length `buffer<U, n>`, and fixed-buffer
  targets governed by bullet 6 below), or their underlying
  representations are compatible
  (this covers conversion between a defined type and its underlying type, and
  between layout-equivalent definitions; casts targeting a fixed buffer
  `buffer<U, N>`—except where bullet 6 selects bullet 1's identical-underlying-type
  copy—or a runtime-sized `buffer<U, n>` / `[n]U` are governed exclusively by
  bullets 6 and 7 below), **except** that layout-equivalent
  struct/union conversions between distinct types are rejected whenever either
  source or destination (at any nesting depth through value records, fixed
  arrays, or sized buffers) contains a `@private` field inaccessible to the
  converting package (converting directly between a defined type `type D S;`
  and its identical underlying type `S` remains allowed);
- both are real numeric (integer or floating) or `bool`:
  - int → int: truncate or sign/zero-extend according to the **source** signedness;
  - float → int: truncate toward zero, **saturating** on `NaN` (yields `0`),
    `±Inf`, and out-of-range values to the destination type's minimum/maximum;
  - int → float: nearest representable value;
  - float → float: round to nearest;
  - real → `bool`: `true` iff the value is nonzero;
  - `bool` → real: 0 or 1;
- real or complex → `complex<V>` (following definitions to the underlying
  type, §6.2.2): part by part, or with a zero imaginary part (`complex<V>`
  does not convert to real types or to/from `bool`);
- both are raw pointers or buffers, where the destination is a raw pointer,
  unsized buffer (`buffer<U>` / `buffer<const U>`), or `extern func` type
  (sized buffer targets `buffer<U, N>` and `buffer<U, n>` are governed
  exclusively by bullet 7 below):
  reinterpretation of address (except between any pointer or buffer whose
  pointee/element type, ignoring `const` and following defined types to their
  underlying type, is `string`—`*string`, `*const string`, `buffer<string>`,
  `buffer<const string>`, `buffer<string, M>`, `buffer<string, m>`, or
  defined-type equivalents—and any pointer or buffer whose pointee/element type
  is another non-`void` type, whether mutable or `const`, such as `*[]i8`,
  `*const []i8`, `*i8`, `*const i8`, `buffer<i8>`, or `buffer<const i8>`, in
  either direction). Extern func types
  (§6.13) count as raw pointers, so `f -> (*T)` and `p -> (extern func(P) R)`
  convert directly, without going through `*void`. Casting a fixed buffer
  `buffer<U, M>` to a pointer, unsized buffer, or `extern func` requires an
  addressable fixed buffer (rejecting non-addressable rvalues, map entries, and
  unaddressable packed fields, §6.7.4, §6.9, §9.9; `const`, `*const`,
  value-parameter, and enum-payload fixed buffers inside addressable storage
  follow §6.4, §6.7, §6.10, and §6.16; defined types over fixed buffers such as
  `type MyBuf buffer<U, M>;` are ordinary value types, §6.8, and do not convert
  directly under this rule—take `&m` first or convert to `buffer<U, M>` via
  bullet 1);
- both are fixed arrays (`[M]T → [N]U`, e.g. `[8]i32 → [4]i64`) that are not
  already assignable under bullet 1: permitted only
  when both element types are **plain data** (§6.7.2, excluding owned types,
  interfaces, and enums), neither element type (at any nesting
  depth) contains a `@private` field inaccessible to the converting package, and
  total payload byte sizes are equal (`M * sizeof(T) == N * sizeof(U)`);
  mismatched payload byte sizes and cross-element `array<T> → array<U>` casts
  (other than assignable conversions such as `array<T> → array<any>`) are
  compile errors;
- pointer/buffer/extern func → integer (address conversion; converting a fixed
  buffer `buffer<U, M>` to an integer requires an addressable fixed buffer,
  rejecting non-addressable rvalues, map entries, and unaddressable packed
  fields, §6.7.4, §6.9, §9.9, while addressable `const`, `*const`,
  value-parameter, and enum-payload fixed buffers remain permitted, §6.4,
  §6.7, §6.10, §6.16; defined types over fixed buffers are ordinary value types
  and do not convert directly under this rule—take `&m` first); and integer →
  raw pointer (`*T`, `*const T`, `*void`,
  `*const void`), unsized buffer (`buffer<T>`, `buffer<const T>`), or
  `extern func` (sized buffer targets `buffer<T, N>` and `buffer<T, n>` are not
  directly reachable from an integer—cast through a pointer or unsized buffer
  first);
- For any cast whose target is (or admits) a fixed buffer `buffer<T, N>`
  (constant `N`, §8), examine the admitted substitutions where the target is a
  fixed buffer `buffer<T, N>`, choosing between bullet 1 (non-aliasing
  value/underlying-type copy) and this bullet (aliasing buffer view) **once in
  the generic body** (§6.15): bullet 1 applies iff every such substitution has
  `p`'s **underlying type** (following aliases and definitions) identical to
  that target `buffer<T, N>` (uniformly covering `T -> T`,
  `buffer<T, N> -> buffer<T, N>`, `MyBuf -> buffer<u8, 4>`,
  `T ~buffer<u8, 4> -> buffer<u8, 4>`, and mixed targets such as `C -> D` for
  `D buffer<u8, 4> | *const u8` where bullet 3 handles `*const u8`), in which
  case those substitutions perform non-aliasing value/underlying-type copies.
  Otherwise, this bullet applies iff every such substitution has a valid
  aliasing-view source (rejecting mixed constraints such as `T MyBuf | *u8`),
  producing a `buffer<T, N>` aliasing `p`'s storage uniformly across all
  fixed-buffer-target instantiations—including when generic type parameters
  happen to coincide at specialization (such as `T = U = u8` in
  `x -> buffer<U, 4>` or `A = buffer<u8, 4>` in `x -> buffer<u8, 4>`)—borrowing
  `p` like a `buffer<T, N>` parameter and copying `N` elements only when stored
  into a `buffer<T, N>` value (§6.8, §11.3). Likewise, `p->buffer<T, n>`
  (nonconstant `n`) produces a runtime-sized `buffer<T, n>` view aliasing `p`
  with length `n`. Valid sources `p` for these aliasing buffer-view casts are
  raw pointers (`*U`, `*void`, or read-only `*const U` / `*const void` dropping
  const per §6.4), `extern func` types (§6.13), unsized buffers (`buffer<U>`,
  or `buffer<const U>` dropping const per §6.4), runtime-sized buffers
  (`buffer<U, m>`), and addressable
  non-`const` fixed buffers (`buffer<U, M>`; whenever a generic source's
  constraint admits a fixed buffer, `p` must be addressable non-`const` storage
  in the generic body; non-addressable fixed-buffer rvalues and map entries are
  rejected, and `const`, `*const`, value-parameter, enum-payload, and
  unaddressable packed fixed buffers follow §6.4, §6.7, §6.7.4, §6.10, and
  §6.16). As in §6.4 and bullet 3, aliasing buffer-view casts cannot
  inter-convert in either direction between any pointer or buffer whose
  pointee/element type (ignoring `const`, and following defined types to their
  underlying type) is `string` (`*string`, `*const string`, `buffer<string>`,
  `buffer<const string>`, `buffer<string, M>`, `buffer<string, m>`, or
  defined-type equivalents) and any pointer or buffer whose pointee/element
  type is another non-`void` type, whether mutable or `const` (for example
  `*string -> buffer<i8, 4>`, `buffer<string> -> buffer<i8, 16>`,
  `*const []i8 -> buffer<string, 1>`, and `buffer<const i8> -> buffer<string, n>`
  are all rejected). Converting to a defined type whose underlying type is a fixed buffer
  follows bullet 1's underlying-type copy rule rather than forming an aliasing
  view;
- `p->[N]T` (constant `N`) and `p->[n]T` (nonconstant `n`) accept any typed
  buffer `p` (unsized, read-only, runtime-sized, or an addressable fixed
  buffer—including addressable `const`, `*const`, value-parameter, and
  enum-payload fixed buffers, §6.4, §6.7, §6.10, §6.16; non-addressable
  fixed-buffer rvalues, map entries, and unaddressable packed fields are
  rejected as in bullets 3 and 6, §6.7.4, §6.9, §9.9, and non-buffer sources
  such as arrays cannot be cast to a runtime-sized `[n]T`
  target despite being assignable to `[n]T` destinations—use `a -> (array<T>)`
  or assign to a `[n]T` variable instead)
  and construct a new headered array value (`[N]T` or `[n]T`, §6.5) by copying
  `N` or `n` elements from `p`'s storage (`T` must not contain runtime lengths,
  §8; when the count is `0`, no reads are performed and `0x0` is permitted; when
  the count is positive and `p` is `0x0`, the cast **traps**, §13.4): when `p`'s
  element type (ignoring only the outer `buffer<const T>` view qualifier) is
  identical to `T`, owned
  elements are copied **deeply** (§12, matching `arr.data = p` in §10.3 and
  slicing in §9.5); when `p`'s element type differs from `T` (cross-element
  reinterpretation), both element types must be **plain data** (§6.7.2,
  excluding owned types, interfaces, and enums) with no inaccessible `@private`
  fields (compile-time error otherwise), and the cast copies `N` or `n`
  elements reinterpreted from `p`'s base address as `T` (unchecked as with raw
  buffer casts).

**Casts to an optional.** For a destination `Optional<U>`, keep a direct
`null` or numeric literal untyped until case 3, including character
literals and optionally negated numbers (§7.4). Parentheses preserve
literal status. Type every other operand independently of the cast.
In particular, type a ternary or match without an outer destination
(§9.11, §10.9.3) and an untyped composite literal standalone (§9.6).
The cast supplies no enum lookup context (§6.10.1), so
`.none -> (Optional<int>)` is invalid. After resolving aliases, select
the first applicable case.

1. Identity preserves the tag and payload.
2. If the source has the destination as its underlying type (following
   all intervening definitions), convert the representation and preserve
   the tag and payload. This case includes identity when checking a
   constraint covering both the optional and types defined over it.
3. A direct `null` gives `none`. Otherwise wrap the source as one
   argument to `Optional<U>.value` (§7.2.1). For remaining literals use
   §7.4 with the full set of possible payload types before defaulting
   or rounding. Require an implicit
   conversion to `U` valid for every admitted substitution, with no
   further implicit wrapping. Keep an already typed operand's type
   when determining that conversion.
4. Otherwise the cast is a compile-time error.

Thus `255 -> (Optional<u8>)` holds a present `u8` and
`1e400 -> (Optional<f128>)` rounds directly to `f128`.
`{1, 2} -> (Optional<[]int>)` fails because the standalone literal
has type `[2]int`, which is not assignable to `[]int`.

With `a: any`, `(c ? null : a) -> (Optional<any>)` wraps an `any`
value even when `c` is true. The result then holds a present null
interface. In `o: Optional<any> = c ? null : a;`, the destination
applies to each branch, so the true branch produces `none`.

For example, given `type N Optional<any>; x: N;`, assignment
`o: Optional<any> = x;` wraps the boxed `N` as a present value.
The cast `x->(Optional<any>)` preserves the absent tag of the zero value.

For generic code, select the first case guaranteed for **all** admitted
substitutions at the point of the cast (§6.15). Rechecking the selected
conversion at instantiation does not repeat the choice. For example, in
`func f<T>(x T) Optional<any> { return x->(Optional<any>); }` the cast
wraps even when `T` is instantiated with `N` or `Optional<any>`. With
`T ~Optional<any>` the constraint instead guarantees tag-preserving
representation conversion, including identity for the optional itself.
With `type M Optional<int>;` and `T M | int`, casting `x: T` to
`Optional<int>` is invalid. The first alternative would require a
representation conversion and the second wrapping. No case covers both.

For interfaces and boxed type lists:
- Unboxing an `any`/interface value to a concrete type (`int`, `float`, `bool`,
  `string`, structs, etc.)—or converting between a method-only interface and
  a non-assignable boxed type-list interface (such as `any` to `Num` or
  `Error | int` to `Error`)—must use type assertions `x.(T)` or type switches
  `x.(type)` (§9.8, §10.8), **not** `->` casts (e.g. `x->int` and `a->Num`
  are invalid).
- `->` is permitted for boxing/widening (`x` assignable to `T` under §7.2
  rules 4 or 7), **narrowing method-only interface casts (`wide → Narrow`,
  both method-only interfaces, preserving `null` pass-through and trapping if
  a non-null dynamic type does not satisfy `Narrow`)**, **boxed type-list
  casts (`Union → Union`, both boxed type-list interfaces, preserving `null`
  pass-through and trapping on narrowing if a non-null dynamic value is not a
  member of the target list)**, and **numeric union conversions** (from a
  boxed type-list interface whose every expanded term has an underlying
  built-in integer, floating or `bool` type to a destination whose underlying
  type is a concrete built-in integer, floating or `bool` type, converting
  the runtime value under the real-numeric/`bool` rules above and trapping on
  `null`; `complex<V>` is excluded).
- Inside generic bodies, `x -> T` is valid only when convertibility holds for
  all types admitted by the type parameters' constraints (including admitted
  interface types, §9.2), and is re-verified at instantiation. When a generic
  cast converts a non-boxed value into a boxed type-list interface `L`, or
  converts a dynamic array (`[]E` or a parameter-dependent dynamic array, §6.6)
  into `[]L` or `mixed []L`, element conversion into `L` uses §7.3's
  generic-body rule (direct membership or one uniform widening target selected
  once in the generic body, §6.15, §7.2) rather than selecting a different
  target per substitution.

### 7.6 Zero values

| Type | Zero value |
|---|---|
| numeric | `0` |
| `bool` | `false` |
| `string` | `""` |
| `[]T` | empty dynamic array |
| `[N]T` | `N` zero elements |
| `buffer<T, N>` | `N` zero elements |
| `map[K]V` | empty map |
| pointer, `*void`, unsized `buffer<T>`, `extern func` | zero address (`0x0`) |
| interface, `any` | `null` |
| struct | every field (including value parameters) zero |
| enum | variant 0 with zero payload (`Optional` → `none`), or the empty enum value (§6.10) |
| function (`func`) | uninitialized (calling it panics) |

`zero(T)` produces this value. In the zero value of a struct with value
parameters (§6.7), value parameters and ordinary fields are zeroed; for any
array field with runtime dimensions, each runtime dimension has length `0`
without evaluating its declared runtime length expressions, while each static
dimension keeps its declared length `N` with zero-initialized elements
(matching §8's zero-padding rule and keeping §13.1 step 1 global
zero-initialization side-effect-free and non-trapping). `zero(T)` is rejected for `void`, `any` (the literal type `any`; a type
parameter is fine), bare `buffer`, `array<T>` (the literal type `array<T>`; a
type parameter instantiated with `array<E>` yields the length-`0` zero value
below), bare generic families,
arrays with runtime dimensions at any depth (such as `[n]T` or `[2][n]int`),
and runtime-sized buffers. Whenever the language
requires an implicit zero value for `array<E>` or a type containing length-erased
or runtime array dimensions—including uninitialized type-parameter variables
`x: T;` (§5.3), named function results (§11.1),
fallthrough returns (§10.10), returns after `recover()` (§11.4), failed
two-value index or map reads `v, ok := x[i]` (§9.4), failed two-value type
assertions `v, ok := x.(T)` (§9.8), omitted struct fields of `array<E>` type,
nested collection elements, and global zero-initialization (excluding
uninitialized locals and `new(...)` allocations whose array type has runtime
dimensions at any depth—such as `x: [2][n]int;` or `new([2][n]int)`—omitted
array fields with runtime dimensions at any depth in struct literals, and padded
typed array literals that allocate from evaluated runtime length expressions
under §6.5, §8, §9.6, and §9.10)—each length-erased or
runtime dimension has length `0` without evaluating declared runtime length
expressions, while each static dimension keeps its declared length `N` with
zero-initialized elements.

---

## 8. Constant expressions

Array dimensions in types are `TernaryExpr` expressions and buffer sizes are
`AdditiveExpr` expressions (§3.3). A **constant length** is an integer
literal (excluding character literals), a `const` global of integer type
whose initializer is a constant length (`N`, or `pkg.N` from another
package), `sizeof(T)` or `sizeof(expr)` of a type with a fixed layout and no
type parameters (`buffer<u8, sizeof(Header)>`; including `sizeof(x)` for a
runtime-sized array or buffer variable `x`, which has fixed pointer-based
storage size and does not evaluate `x`, §3.4, §6.5, §9.10; runtime-length type
operands such as `sizeof([n]T)` and `sizeof(buffer<T, n>)` are errors, §3.4), a
cast of a constant length
to an integer type, which wraps to that type (`[2 -> I]T`; `(300 -> u8)` is
44), or unary `-`/`~` and binary `+ - * / % << >> & | ^` on constant
lengths (`[N * 2 + 1]T`); it is a
compile-time length (`[0]T` is allowed; `buffer<T, 0>` is an error). A type
cannot contain its own size: `struct S { b buffer<u8, sizeof(S)>; }` is an
error. A struct's value parameter is never constant, even when a `const`
global has its name. An expression containing `try` is never a constant
length, even inside `sizeof` (§9.12). Any other expression (including `sizeof`
of a type parameter) must have integer type and (except when skipped in
destination dimensions below or inside an unevaluated `sizeof` operand, §3.4,
§9.10) is evaluated at runtime (once, in source order, for an uninitialized
local variable's type, an omitted array field whose type has runtime dimensions
at any depth in a struct literal after evaluating explicit entries including
value parameters, the literal's own omitted elements at the outermost static
dimension of an explicitly typed array literal with inner runtime dimensions
after evaluating its explicit entries (§9.6; except as the top-level source
literal of `.data` copy assignment, §10.3), an allocation including
`new([n]T)`, or a cast after evaluating the source; a failed `try` in a length
skips the allocation/view creation and any remaining length or initializer
expressions, §9.12); in declared storage types, runtime lengths are permitted
only as dimensions of an array type (possibly nested, such as `[n]T`,
`[2][n]T`, or `[r][c]T`) or a local `buffer<T, n>`, and only for local
variables and for array fields of structs with value parameters (§6.7).
Globals, other struct fields, type declarations, and the type form of `sizeof`
(§3.4) require constant lengths. A runtime length can also occur as the
outermost count of a dynamic-array allocation `[n]T` (§3.4, where `T` itself
must not contain runtime lengths—use `new([n][m]T)` or a local `x: [n][m]T;`
instead), as the size of `buffer<T, n>` inside a function body (§3.4, §13.2),
as an array dimension in `new([n]T)` / `new([2][n]int)` (§9.10), as a
dimension of an explicitly typed array literal (such as `[2][n]int{row}`,
§9.6), or as the outermost length of a buffer/pointer cast that supplies a
length (`p->[n]T` or `p->buffer<T, n>`, where `p` must be a valid buffer or
pointer source per §7.5 and `T` itself must not contain runtime lengths). In
written type syntax (declarations, fields, parameters, results, type arguments,
`sizeof` type operands, and element/key/value/pointee positions), runtime
lengths nested inside other compound types (such as `*[n]T`, `[][n]T`,
`map[K][n]T`, or `func([n]T)`) are rejected (use `*array<T>`, `[]array<T>`,
etc. instead); expressions such as `&x` (for `x: [n]T`) and `new([n]T)` still
produce values of type `*[n]T` that may be bound with `:=`, dereferenced, or
cast to `*array<T>` (§7.1, §7.5); `new([n]T)` results may also be passed to
`free` (`free(&x)` remains a compile error, §9.10, §12).
Negative constant counts are compile-time errors for arrays and buffers
(including a bodyless `buffer<T, N>` with negative constant `N`, and constant
`buffer<T, 0>` in a type or literal; a bodyless `buffer<T, 0>` expression inside
a function body is runtime-sized and allowed, §3.4, §13.2). A negative runtime
length stops the program with a runtime error naming the length; a runtime
length of `0` produces a valid length-`0` array or buffer view (§6.8).

For **any destination whose type has runtime array dimensions** (including
initialized or reassigned local variables, struct fields, pointer dereferences
`*p`, indexed array elements `cells[i]`, and expression destinations such as
ternary/match branches), skip the declared runtime length expressions (so any
side effects in a skipped runtime length do not execute at runtime, though the
expression is still type-checked). Check each dimension from the outside in,
recursively through nested array elements.

- A runtime dimension accepts a statically sized `[N]T`, runtime-sized
  `[m]T` or length-erased `array<T>` source, preserving the supplied
  length at that dimension (and replacing the variable's previous runtime
  length on reassignment). A static dimension requires the same static
  length. A dynamic array `[]T` cannot supply either dimension.
- For an untyped literal, use its entry count at a runtime dimension and
  the declared length at a static one (§9.6). Check each entry against
  the corresponding element destination. If zero padding at a static
  dimension leaves a runtime dimension unspecified, its length is zero.
  (By contrast, in an **explicitly typed** array literal with runtime
  dimensions such as `[n]int{1, 2}` or `[2][n]int{row}`, an outer runtime
  dimension takes the entry count and its length expression is skipped—still
  type-checked—while any declared inner runtime length(s) are evaluated once per
  literal in source order after the explicit entries only if the literal's own
  outermost dimension is static and has fewer entries than its declared length,
  allocating zero-initialized elements for each of the literal's own padded
  slots; padding inside nested untyped `{…}` entries follows the untyped rule
  above, giving unspecified runtime dimensions length `0`, §9.6; as the
  top-level source literal of `.data` copy assignment, padding follows §10.3.)
- The innermost element types of supplied arrays must be identical.
  Individual literal entries use ordinary assignment conversions.
  For example, a field or local `cells [r][c]int` accepts both `[1][2]int{{1, 2}}`
  and `{{1, 2}}`. Both supply one row of length two, independently of
  the values of `r` and `c`.

`zero` is evaluated at compile time where applicable, but is not accepted
as a constant length.

---

## 9. Expressions

### 9.1 Evaluation order

- Evaluate binary operands once each, left to right, retaining the left
  value before evaluating the right. Short-circuit operators can skip
  their right operand. For assignment, apply §10.2's target and value
  evaluation rules instead.
- `&&` skips its right operand on false and `||` on true.
- Evaluate and retain the callee once before evaluating any arguments.
  For a method, capture the receiver as specified in §9.7 at this point.
  For a function value, retain its environment (§11.8). Evaluate arguments left to
  right, copying array arguments as they are evaluated. This order also
  applies at defer registration (§11.3). A failure in the callee or receiver
  skips every argument. For instance, `(try f)(i++);` leaves `i` unchanged
  if `f` is an absent optional function. An uninitialized function value (`func`),
  a zero-valued (`0x0`) `extern func` value, or a `null` interface receiver
  causes a panic during callee evaluation (§13.4), before any arguments run.
  For an allowed deferred call this check occurs at registration, and failure
  registers nothing. A call through an `extern func` value cannot be
  deferred (§6.13).
- For an indexed read, including a two-value read (§9.4), evaluate and retain
  the base value before evaluating the index or key: for arrays, dynamic
  arrays, strings, and maps, the base value is retained as a snapshot (as `for
  range` does, §10.6), so mutating, reallocating, reassigning, or freeing the
  base while evaluating the index/key cannot affect the read (bounds checks and
  lookups operate on that snapshot). For example, given `xs := []int{1, 2};`,
  if `replace(&xs)` replaces `xs` and returns `1`, the read
  `xs[replace(&xs)]` yields `2`. For storage locations see §9.7, §9.9 and §10.2.
- For an indexed read of an unsized buffer, a runtime-sized buffer, or a fixed
  buffer in stable storage (§11.3), retain the base address (computing the
  storage address of a stable fixed-buffer base directly—evaluating
  subexpressions left to right and bounds-checking any statically sized
  fixed-array indices—without snapshotting intermediate fixed arrays, so the
  read sees element writes made while evaluating the index). For any other
  fixed buffer, retain its contents before evaluating the index. For example,
  if `xs` is a dynamic array of fixed buffers, `xs[0][replace(&xs)]` reads from
  the original buffer even if `replace` reallocates `xs`.
- For a slice, evaluate the base, lower bound and upper bound in that order, skipping
  omitted bounds. Evaluate each once and retain the base value (§12)
  before evaluating the bounds. For a constant- or runtime-sized buffer,
  retain its length and contents at that point. An unsized buffer retains
  only its address. Apply §9.5 after evaluating the bounds. If `try`
  returns while evaluating the lower bound, the upper bound and the
  slice do not run.
- For example, let `b: buffer<int, 2> = {1, 2};` and let `poke()` set
  `b[1]` to `9` and return `1`. Starting each expression with the initial
  contents, `b[poke()]` reads `9` and `b[poke():2]` produces `[]int{2}`.
  In both cases `b[1]` is `9` afterwards.
- Evaluate composite and variant initializers in source order, a map key
  before its value. Field declaration order does not reorder expressions.
- Complete each implicit conversion and retain the converted value as
  part of evaluating that expression, before moving on to the next one.
  For one call supplying several values, convert them in result order
  after the call. This applies equally to arguments, initializers,
  simultaneous assignment and return. Delaying the stores does not delay
  conversion failures. Thus in `return a, try o;`, if converting `a` to the
  first result type traps, `o` is never evaluated.
- `sizeof(expr)` does not evaluate `expr`.
- The ternary evaluates the condition, then exactly one branch.
- A `match` evaluates its subject once and evaluates only the selected
  arm, if any (§10.9).

### 9.2 Arithmetic and bitwise operators

| Operators | Operand types | Result |
|---|---|---|
| `+ - * /` | numeric | see below |
| `%` `<<` `>>` `&` `\|` `^` | integer only | see below |
| unary `-` | numeric | operand type |
| unary `~` | integer | operand type |
| `+` | `string`, `string` | new concatenated `string` |
| `+` | pointer and integer, in either order | pointer type (§6.4) |
| `-` | pointer and integer | pointer type (§6.4) |
| `-` | pointers of identical type | `int` (§6.4) |
| `+` | arrays / dynamic arrays | §9.3.3 |

**Result type of numeric binary operators** (non-assigning):

- With one floating operand, convert the integer operand to the floating
  type and use that result type. With two floating operands, use their
  common type if identical or the wider type from §6.2, including `f32`
  for the combination of `f16` and `bf16`.
- Both integers of the identical type: that type (`varint(4) + varint(4)` is
  `varint(4)`).
- Same signedness, different widths: the wider operand's type (`i32 + i16` is
  `i32`, `u16 + u8` is `u16`, `varint(4) + varint(8)` is `varint(8)`).
- Same signedness and width but distinct types (only a parameterized integer
  and the fixed type of that width): the fixed type (`varint(32) + i32` is
  `i32`, `varuint(8) + u8` is `u8`).
- Mixed signedness: a signed result of the wider operand's width
  (`i64 + u64` is `i64`, `i8 + u32` is `i32`, `i32 + u16` is `i32`). Only when
  **both** operands are parameterized integers does the result grow to hold
  both ranges, with `max(signed width, unsigned width + 1)` bits
  (`varint(64) + varuint(64)` is `varint(65)`, `varint(64) + varuint(63)` is
  `varint(64)`, `varint(100) + varuint(128)` is `varint(129)`); it is an error
  if that exceeds 8,388,608 bits. The signed operand keeps its own type when it
  already has the result width; otherwise the result is the fixed type of that
  width when it is 8, 16, 32, or 64 bits, and `varint(w)` otherwise
  (`i8 + varuint(12)` is `varint(12)`, `varint(4) + varuint(7)` is `i8`).
- Results wrap at their width: `u16` 65535 + `u8` 1 is 0, and an `i64 + u64`
  result reinterprets the unsigned operand's bits as signed.
- These rules also apply to `==`/`!=` and ordering comparisons, which compare
  in the result type: an `i64` holding −1 equals a `u64` holding
  18446744073709551615, and is not less than it.
- Defined numeric types: both operands must be the identical defined type; the
  result has that type.

Semantics:

- Integer `+ - *` (and `++`/`--`) **wrap** at their width (e.g.,
  `i64(2^63 - 1)++` wraps to `INT64_MIN`). `/` truncates toward zero; `%` has
  the sign of the dividend; unsigned types use unsigned division/remainder.
- Integer division or remainder by `0` raises a **recoverable panic** (§13.4).
  Signed `INT_MIN / -1` wraps to `INT_MIN`, and `INT_MIN % -1` yields `0`.
- Shifts (`<<`, `>>`) by a **negative** count raise a **recoverable panic**
  (§13.4); shifts by a count `≥` the operand width yield `0`.
- `>>` is arithmetic for signed types and logical for unsigned types.
- Float operations follow IEEE-754 (`%`, bit operators, and `~` are not
  defined on floats).
- `bool` supports only `!`, `&&`, `||`, `==`, `!=`.

**Compound assignment** `x op= y` evaluates `x` once. First type a direct
numeric literal `y` against the numeric target type when assignable
(§7.2, §7.4; for a boxed type-list target, `y` defaults per §7.4 before
checking `x op y`). Thus `x: u8; x += 1;` and `a: f32; a += 1.5;` are valid.
Subject to the collection and pointer rules below, it is valid exactly when
`x op y` is valid and its result type is assignable to `x`'s type (§7.2); the
result is stored in `x`. So `x: i32` accepts `x += y` for `y: i16` (`i32 + i16`
is `i32`), and `x: u16` accepts `x += y` for `y: u8`, but `x: u8` rejects
`x += y` for `y: u16` (`u8 + u16` is `u16`), as does `x: varint(64)` with
`y: varuint(64)` (the result is `varint(65)`) and `x: f32` with `y: float`.
String, array, and pointer compound assignments follow §6.3, §9.3.3, and §6.4.

**Increment/decrement** `x++`, `x--`, `++x`, `--x` require a writable numeric
or arithmetic-capable pointer operand (§6.4). Postfix forms yield the old
value, and prefix forms yield the new value.

**In generic/interface bodies**, an operator is permitted only if it is valid for
every type the operands' constraints admit: `int | float` allows arithmetic and
ordering; integer-only operators need integer-only lists; `any` allows only
equality. Every occurrence of the same type parameter across both operands
(including inside compound types such as `complex<V>` and `*T`) shares one
identical admitted type (including any admitted interface type); distinct
type parameters and interface/type-list
parameters may differ, so the operation must be valid for all admitted
substitutions (and distinct operands involving a `~T` constraint cannot mix,
because distinct defined types are incompatible).

For a **non-comparison binary operation involving a type parameter** (where
at least one operand's static type is or contains a type parameter, other
than §9.3.3 array/string `+` where an operand's static type is a fixed or
dynamic array or `string`, and where neither operand is a boxed type-list
value, §7.3), all admitted substitutions
must also determine one static result type in the generic body, chosen in
this order:

1. the shared static type when both operands have the same static type and
   every admitted substitution produces that same substituted type;
2. one identical parameter-free concrete type when every admitted substitution
   produces that same concrete type;
3. the left operand's declared static type when every admitted substitution
   produces that substituted type;
4. the right operand's declared static type when every admitted substitution
   produces that substituted type.

Otherwise the operation is a compile-time error. For example, with
`T i8 | i16` and `x: T`, `x + 128` produces `int` (rule 2), and with
`T i16 | i32` and `y: i8`, `x + y` produces `T` (rule 3); likewise
`z * s` and `s * z` for `z: complex<V>`, `s: V` (`V f32 | f128`) produce
`complex<V>`, and `p + n` for `p: *T`, `n: I` (`I i32 | int`) produces `*T`.
With `T u8 | f32`, `x + -1` is an error because `u8 + int` yields `int`
while `f32 + int` yields `f32`; with `T i8 | varint(128)`, `x + 128` is an
error because `i8 + int` yields `int` while `varint(128) + int` yields
`varint(128)`. Outside §9.3.3 array/string `+` where an operand's static
type is a fixed or dynamic array or `string`, if either operand is a boxed
type-list value—even when the other is or contains a type parameter—§7.3
applies instead.

### 9.3 Comparison operators

All comparisons produce `bool`.

**Ordering** `< <= > >=`: numbers (numeric rules above; floats: IEEE, NaN
unordered) and strings. String ordering is lexicographic by **unsigned byte
value**, including embedded NULs; a proper prefix orders first. No locale or
Unicode normalization.

**Equality** `== !=` is defined for every type, including unconstrained type
parameters:

- numbers: numeric equality after the usual conversions; `+0.0 == -0.0`; NaN ≠ NaN.
- strings and `[]i8`: content equality.
- structs: field-by-field recursive equality (padding ignored).
- unions (§6.7.2): bytewise equality of their storage.
- arrays / dynamic arrays / fixed buffers (`buffer<T, N>`, including
  constant-length casts `p->buffer<T, N>`): equal length and
  element-wise equal (capacity and address ignored). Fixed, runtime-sized, and
  dynamic arrays with matching element types are comparable; different lengths
  compare unequal. Fixed buffers with matching element types are comparable;
  different static lengths compare unequal.
- unsized buffers (`buffer<T>`, `buffer<const T>`), runtime-sized buffers
  (`buffer<T, n>`, including nonconstant-length casts `p->buffer<T, n>`),
  pointers (`*T`, `*const T`, `*void`, `*const void`), and `extern func` values
  (§6.13): address equality (pointees are not compared; pointers or unsized
  buffers differing only in `const` compare by address, §6.4). Comparing a
  fixed buffer `buffer<T, N>` with an unsized or runtime-sized buffer of
  matching element type compares unequal.
- enums: tag and payload for values, tag only against a bare variant
  selector (§6.10). In `if`, classify binding tests first (§10.5.2).
- maps: same set of entries.
- Ocean function values (`func`): closure identity (`extern func` values
  compare by code address above).
- `any`/interface values: compare by dynamic type; different dynamic types are
  unequal, except that boxed numbers compare by exact mathematical value
  (`1 == 1.0`, and an `int` 5 equals a `uint` 5). Unlike concrete operands, boxed
  integers of mixed signedness are not reinterpreted: a boxed `i8` −1 is not
  equal to a boxed `u8` 255, although `i8` −1 `==` `u8` 255 is `true` for
  concrete operands (§9.2). This keeps boxed equality transitive and consistent
  with `map[any]` key hashing.
- `null`: compared with interfaces (including `any` and boxed type-list
  interfaces) and `Optional`.
- `*void` and `*const void` may be compared (by address equality) with any
  pointer (`*T`, `*const T`, `*void`, `*const void`), unsized buffer
  (`buffer<T>`, `buffer<const T>`), or `extern func` type.

Operand types must otherwise be compatible (e.g. comparing a struct with an
unrelated struct is an error).

#### 9.3.3 Array and string concatenation

- For a string result in `s + e`, `e + s` or `s += e`, require `s` to
  have type `string` independently. Type `e` independently too, except
  that a direct integer or character literal can take type `i8` (§7.4).
  Concatenate if `e` has type `string` (or is a type parameter admitting
  only `string`) or add one byte if its value is assignable to `i8` (§7.2).
  Both operations yield `string`. These are the only choices for a string
  target of `+=`. For binary `+`, if neither works, the string can still
  be an operand of array addition below.
- In particular, a string operand gives a ternary or match no assignment
  destination. With `s: string` and `b: []i8`, `s + (c ? "x" : b)` works
  because the ternary itself converts `b` to `string` (§9.11).
  `s + 'a'` works, but `s + (c ? 'a' : 'b')` fails because the ternary
  has type `int`.
- `A + B` where both are dynamic arrays of the same type: new dynamic array of
  all elements of `A` followed by `B`.
- When `e` is selected as an element by the rules below, `A + e` appends
  one element and `e + A` prepends one.
  For `[][]int + []int` the right side is one element.
- For fixed arrays, `[N]T + [M]T` produces `[N+M]T`. Adding one element
  to either end of `[N]T` produces `[N+1]T`. If a length is not static
  the result is `array<T>` (§6.5).
- For a writable dynamic array, `A += B` / `A += e` replaces `A` with the
  concatenation. `+=` cannot widen the element type to `any`. When `+` is used
  on fixed arrays, it constructs a bigger fixed array. Using `+=` on `[N]T`,
  `[n]T`, or `array<T>` is a compile error.
- Binary `+` leaves both operands unchanged. Elements are copied by value.
  Two raw buffers cannot be added.

**Choosing an array or an element.** Given a fixed or dynamic array
`A` with element type `T`, select an interpretation for the other operand
`e` in `A + e` or `e + A`. For `+=` only the dynamic array target can be
`A`. For binary `+`, consider arrays that can be typed without the other
operand. If both operands qualify, try as `A` the one that is not an
untyped composite literal when exactly one is such a literal. In all
other ties, try the left first. Try the other candidate only if the
first permits no interpretation.

A `string` is never the array `A`. When testing **concatenation**,
neither `+` nor `+=` converts between `string` and `[]i8` implicitly.
This restriction extends to branches and arms checked against a
concatenation destination. It leaves conversions internal to an
independently typed operand unchanged. Thus `b + (c ? b : s)` works,
but `s + b`, `b + s`, `s += b` and `b += s` are errors. Use
`s + (b -> string)` for a string result or `(s -> []i8) + b` for a
mutable byte array. Adding **one element** uses all ordinary assignment
conversions. For example, `[][]i8{} + s` appends a byte array and
`[]string{} + b` appends a string.

1. Concatenate if `e` independently has the same dynamic array type as
   `A`, or both are fixed arrays with identical element types, regardless
   of their lengths. This rule excludes an untyped composite literal
   `e`, even if it could be typed standalone.
2. Otherwise try these assignment destinations for `e`:
   - **One element.** Use `T`, including for contextual variants,
     implicit optional wrapping and numeric literals.
   - **Concatenation.** For dynamic `A`, use the type of `A`. For fixed
     `A`, this second rule permits concatenation only when `e` is an
     untyped composite literal. Use `[M]T` where `M` is the literal's
     own entry count, independent of the length of `A`.
3. Prefer one element when `T` is a struct, C-style `union` (§6.7.2), array,
   buffer or map, or one optional layer around such a type. Otherwise prefer
   concatenation.
   Use the first applicable destination for which the whole operand is
   well-typed and assignable, including every ternary branch or match arm.
   Make the choice at compile time. Only the chosen interpretation
   contributes diagnostics or runtime evaluation. Reject the operation if
   no interpretation works for either permitted choice of `A`.

When either operand's static type in `+` or `+=` is a fixed or dynamic
array (including parameterized array types such as `[]T` or `[N]T`) or
`string` (as opposed to a type parameter or boxed type list), select the
§9.3.3 interpretation (string concatenation, byte append, array
concatenation or one-element append) **once** using the declared static
types and §7.2 assignability (§6.15); specialization never switches
between element append and concatenation (or between string concatenation
and byte append), and these operations do not fall through to §9.2's
type-parameter rules or §7.3's runtime type-list dispatch. For example, in
`func push<T>(xs mixed []any, x T) mixed []any { return xs + x; }`, `T` is assignable
to `any` but not `mixed []any`, so `push<[]any>(mixed []any{1}, []any{2, 3})` appends
one element (`len == 2`), and likewise `xs + u` with `u: []any | int`
appends one boxed element; `func pushT<T>(xs []T, x T) []T { return xs + x; }`
appends one element and `[2]T + [3]T` produces `[5]T`;
`func add<T []int | int>(xs []int, x T) []int { return xs + x; }`,
`func cat<T string | i8>(s string, x T) string { return s + x; }`, and the
same forms with boxed `[]int | int` or `string | i8` are compile-time
errors. Only `+` where neither operand's static type is a fixed or dynamic
array or `string` (such as `a + b` for `T string | []int` or boxed
type-list operands) uses §9.2's type-parameter rules or §7.3's boxed
type-list dispatch.

For `colors: [2]Color`, `colors + .Red` appends one color. With
`a: [2]Optional<int>`, both `a + 3` and `a + {3}` produce a
`[3]Optional<int>` ending in a present `3`. Given a struct `P` with two
`int` fields, `[1]Optional<P>{.none} + {1, 2}` appends one present `P`.

For example, with `xs: []Optional<[]int>`, `xs += flag ? {} : {};`
appends one present empty array. To concatenate zero elements write
`xs += []Optional<[]int>{};`. With `ys: []int`, `ys += {1, 2};`
concatenates two integers.

### 9.4 Indexing

- Arrays, dynamic arrays, and strings: `x[i]` with integer `i`; checked at
  runtime (`0 ≤ i < len(x)`), including for writes, compound assignments, and
  increments. An out-of-range index is a fatal runtime error (§13.4).
- Two-value form `v, ok := x[i]` (or `v, ok = x[i]`) on arrays, dynamic arrays,
  and maps: no trap; on failure `v` is the zero value of the element/value type
  (§7.6, including implicit length-`0` dimensions for `array<E>` or
  runtime-sized element types) and `ok` is `false`.
- Buffers: unchecked; `.data[i]` is unchecked.
- Maps: §6.9.
- Strings cannot be indexed for writing.

### 9.5 Slicing

`x[a:b]`, `x[:b]`, `x[a:]`, `x[:]` on arrays, dynamic arrays, strings, and typed
buffers. Omitted `a` is 0; omitted `b` is the length. Bounds must satisfy
`0 ≤ a ≤ b ≤ len` (runtime bounds error otherwise). The result is a **new**
dynamic array (or a new string for strings, sliced by byte) owning copies of the
selected elements; it never aliases the source:
- Slicing a dynamic array preserves its dynamic-array type (homogeneous `[]T`
  yields `[]T`, `mixed []I` yields `mixed []I`, and a parameter-dependent
  dynamic array yields the same parameter-dependent dynamic array, §6.6).
- Slicing a fixed array `[N]E`, runtime-sized array `[n]E`, length-erased
  `array<E>`, or typed buffer (`buffer<E, N>`, `buffer<E, n>`, `buffer<E>`,
  `buffer<const E>`) yields `mixed []I` when `E` is an interface type `I`, a
  parameter-dependent dynamic array (§6.6) when `E` is a type parameter whose
  constraint admits interface types, and `[]E` otherwise.

Slicing an unsized buffer requires an explicit end bound and is unchecked.
Slicing maps is invalid.

### 9.6 Composite literals

```
T{e1, e2, …}         positional
T{name: e, …}        keyed (structs, maps)
{…}                  untyped: takes its type from context
[]T{…}, [N]T{…}      array literals
[...]T{…}            fixed array with inferred length
buffer<T>{…}, buffer<T, N>{…}
mixed []I{…}, []interface{…}{…}, map[K]V{…}
```

- A literal prefix must name an array, buffer (fixed `buffer<T, N>` or unsized
  `buffer<T>` / `buffer<const T>`; buffer literals with nonconstant sizes such
  as `buffer<T, n>{…}` are rejected—use a bodyless `buffer<T, n>` allocation
  expression inside a function, §3.4, §6.8), dynamic array, `string`, map, or
  struct type (`[]int{…}`, `[3]int{…}`, `buffer<int, 4>{…}`, `buffer<int>{…}`,
  `Box<int>{…}`, `pkg.T{…}`). Enum record construction uses `E.V{…}` or its
  §6.10.1 shorthand.
- **Untyped `{…}`** takes its type from the destination wherever one is known:
  variable declarations with an explicit type and assignments (`x: T = {…}`,
  `x = {…}`), fixed enum variants with an explicit type, elements and fields of
  another literal, `.data` sources, function, method, and variant arguments
  (`draw({1, 2})`, `ps.append({x: 1})`, `E.V({1, 2})`), `return` values,
  `switch` cases (`case {1, 2}:` against a struct), map keys (`m[{1, 2}]`,
  `delete(m, {1, 2})`), match arms with an assignment destination (§10.9.3),
  ternary branches with an assignment destination (§9.11), and, absent
  such a destination, an operand whose other operand is typed
  (`p == {1, 2}`, `cond ? p : {0, 0}`). For array `+` and `+=`, first
  choose the destination by §9.3.3. In an equality comparison with a
  fixed array of `T`, the literal has element type `T` and is sized
  by its own entries (`a == {1}`).
- When the declared destination is `Optional<T>` after alias resolution,
  type an untyped composite literal as the argument of
  `Optional<T>.value` (§7.2.1). This does not apply when the destination
  itself is a type parameter constrained to optionals. Use `T` as the
  literal destination once, without peeling a second optional. Thus
  `xs: Optional<[]int> = {1, 2};` holds a present dynamic array.
  Comparing `xs == {1, 2}` does not provide this conversion.
- The effective destination for `{…}` must be a struct, C-style `union`
  (§6.7.2), fixed or runtime-sized array (§8; length-erased `array<T>` cannot
  construct values directly, §6.5), buffer (fixed `buffer<T, N>` or unsized
  `buffer<T>` / `buffer<const T>`, subject to §6.8 and §6.10; runtime-sized
  `buffer<T, n>` destinations are rejected), dynamic array, or map. With
  an interface or type parameter as destination, or without a destination as in
  `x := {…}`, type the literal **standalone** as a fixed array `[n]E`
  (`n` is the entry count, `E` the inferred type of the first entry).
  Then check it against the destination, if any.
- `{}` cannot be typed standalone; `{null, …}` needs an explicit type unless
  a destination gives it one.
- Keyed and positional entries cannot be mixed.
- **Arrays/dynamic arrays:** positional only; for `[]T` and runtime-sized
  `[n]T` (§8) the length is the entry count (for `[n]T{…}`, the outer runtime
  length expression is skipped). For `[N]T` / `buffer<T, N>`, fewer
  entries pad with zero values (for an explicitly typed array literal with inner
  runtime dimensions such as `[2][n]int{row}`, the literal's own omitted entries
  at its outermost static dimension use the declared inner runtime length(s),
  evaluated once per literal in source order after the explicit entries and only
  when such padding occurs, whereas padding inside nested untyped `{…}` entries
  leaves unspecified runtime dimensions with length `0`, §8; for a top-level
  `.data` copy-assignment source literal see §10.3); more entries are
  an error.
- **Unsized buffer destination:** allocates block-scoped stack storage when
  evaluated inside a function body (including function literals), or
  process-lifetime storage when evaluated directly during package-level global
  initialization; rejected when evaluated directly in an enum fixed-variant
  payload (§6.8, §6.10, §12, §13.2).
- **Structs:** positional entries fill fields in full field order (value
  parameters first); keyed entries name fields; unmentioned ordinary fields are
  zero, and unmentioned array fields whose type has runtime dimensions at any
  depth (such as `[n]int` or `[2][n]int`) evaluate their declared
  runtime length expressions once in source order using the initialized value
  parameters and allocate zero-initialized elements (§8; unlike `zero(S)`,
  which gives length `0` without evaluating runtime lengths, §7.6);
  duplicate fields, unknown fields, and too many entries are errors; all value
  parameters must be provided. Generic structs need a concrete
  specialization after default expansion.
- **Maps:** every entry must be `key: value`.
- Homogeneous interface arrays (`[]I`, not `mixed`) require every element to
  have the same concrete type.
- Allocating a non-empty interface array by count (`[n]I`, where `I` is not
  `any`) is an error when `I` is written directly as an interface type; use a
  literal. For a type parameter `T`, `[n]T` is permitted and allocates `n`
  elements initialized to `zero(T)` (§7.6).

### 9.7 Calls

- `f(args)` where `f` has a function type, or is a pointer `*F` to a function
  type `F` (which calls `*f`; only one level of pointer is followed). Argument
  count must equal the number of parameters (for variadic functions: at least
  the fixed count). Function-valued arguments are copied as escapes (§11.8).
- A single multi-result call may supply all arguments: `g(f())`.
- **Variadic** `...T` parameter: extra arguments are collected into a new array
  of `T` (empty if none). The final argument may be spread with `xs...` (an array
  or dynamic array; not a buffer, not a multi-value call). If only the spread is
  given, the callee receives an independent copy; with preceding extra items, a
  fresh array of those items followed by the spread elements is built. A `...any`
  (or `...I` with interface `I`) parameter has type `mixed []any` (`mixed []I`).
  When `T` is a type parameter whose constraint admits interface types, the
  parameter has a parameter-dependent dynamic array type (§6.6).
- **Method calls** `x.m(args)` allow a value or pointer `x`. Generic method
  arguments follow §6.15. Capture a value receiver by copying it before
  evaluating the arguments, dereferencing a pointer if necessary. For a
  pointer receiver with a pointer operand, capture the pointer value.
  Explicit pointers remain non-owning (§12).
- **Implicit receiver address.** For a pointer receiver with a non-pointer
  operand, require mutable, addressable storage. Capture the location
  as for an assignment target (§10.2), evaluating bases, pointer values
  and indices once. Additionally, resolve the location and check bounds
  (§9.4) before evaluating the arguments.
  At invocation, resolve the location in the current storage, rechecking
  indexed bounds, and take its address. For example, in
  `xs[i].bump(grow(&xs))`, if `grow` reallocates the array, `bump` receives
  the element in the new storage at the original index. If that index is
  now out of range, the bounds error occurs before the method body runs.
- Bound method values (`f := x.m`) are unsupported.
- Specialized generic functions (`f<int>`) may be used as function values
  (§6.13); generic methods can only be called directly.
- **Extern calls** use `extern.name(args)` in the declaring package and
  `pkg.name(args)` or a `use` binding in an importing package (§11.6).

### 9.8 Type assertions

`x.(T)` where `x` is `any`, an interface, a type-list value, or a family value:

- Single-value form yields `x`'s dynamic value as `T`; if the dynamic type does
  not match, the program **traps** (abnormal termination; no diagnostic message).
- Two-value form `v, ok := x.(T)` (also in `=` assignments and `if`/`switch`
  initializers): never traps; on failure `v` is the zero value of `T` (§7.6,
  including implicit length-`0` dimensions for `array<E>`), `ok = false`.
- `T` may be a concrete type, an interface (checks satisfaction), `[]any`
  (matches homogeneous arrays), `mixed []any` (matches any array), or `mixed []I`
  (checks each element).
- Defined types keep their identity in boxes; an alias matches its target.
- On enums, `x.(E.V)` and `x.(.V)` are **deprecated** (scheduled for removal in
  v0.9.0; §6.10). Prefer `x.V()` for panicking extraction, or `if (v := x.V())`
  (§10.5), `for (v := x.V())` (§10.6), `try x.V() [else ...]` (§9.12), or
  `match` (§10.9) for conditional extraction.

### 9.9 Address-of and dereference

- `&x` for addressable `x` gives `*T`. Not allowed: map entries, `arr.data`,
  runtime-sized buffer (`buffer<T, n>`) variables (cast or decay to an unsized
  buffer to access elements, §6.8),
  immutable value-parameter fields and enum payload fields (and inline parts of
  them, §6.7, §6.10; read-only `buffer<const T>` decay and read-only/integer
  casts of a fixed buffer inside an addressable struct's value-parameter field
  or an addressable enum payload record remain governed by §6.7/§6.10/§6.16),
  bitfields (§6.7.1), string elements.
  Capture a location as in §10.2 and resolve it, including bounds checks,
  when taking the address. The resulting pointer does not track later
  replacements of the collection (§12).
- `*p` requires a typed pointer; `*void` must be cast first.

### 9.10 Built-in functions and forms

| Form | Meaning |
|---|---|
| `len(x)` | element count of array, dynamic array, string, map, or sized buffer expression (except calling `len` directly on a buffer parameter, §6.8); `int` |
| `sizeof(T)` / `sizeof(expr)` | storage size in bytes (`int`), target layout with padding (bounded by `isize::MAX`). Use §3.4 for type selection and reference sizes. The operand and any length expressions are not evaluated. `void` is an error. |
| `zero(T)` | zero value (§7.6) |
| `new(T)` | allocate zeroed heap storage, initialize to the zero value of `T` (§7.6; for arrays with runtime dimensions at any depth such as `[n]T` or `[2][n]int`, evaluate runtime lengths once in source order per §8 and allocate/zero the elements; runtime lengths inside non-array compound types such as `new([][n]int)` are rejected per §8), return `*T` (released with `free(p)`); each call returns a distinct allocation; `void`, the literal types `array<T>` and unsized `buffer<T>` (a type parameter instantiated with `array<E>` or unsized `buffer<E>` allocates the §7.6 zero value: a length-`0` array or a `0x0` buffer), runtime-sized/bare buffers, `[...]T`, and bare generic families are rejected; allocation failure traps |
| `make([]T)`, `make(map[K]V)` | empty dynamic array / map; other types rejected |
| `free(x)` | release a dynamic array/string's storage, or a pointer's allocation (after releasing the pointee's owned contents, including a heap closure's environment, without following nested pointers); rejects `free(&local)` and `free(&global)`; exactly one argument |
| `delete(m, k)` | remove map entry |
| `recover()` | §11.4; returns `any`; no arguments |
| `complex(re, im)`, `real(z)`, `imag(z)` | build a `complex<T>` from two float parts; its real or imaginary part (§6.2.2) |
| `[n]T` (expression) | new dynamic array of `n` zero elements (`n ≥ 0`, evaluated once) |
| `buffer<T, n>` (expression) | inside a function body (§13.2), new block-scoped runtime-sized buffer view of `n` zero-initialized elements (always runtime-sized even for constant `n`, §6.8; rejected outside a function body, §13.2) |

### 9.11 Ternary

In `c ? a : b`, `c` must be `bool`. Check both branches, but evaluate
only the selected branch. Each must supply one value.

- With an assignment destination (§7.2), check each branch independently
  for assignment to that type, just as for a match expression (§10.9.3).
  The expression has the destination type. For example, both literals
  in `xs: []int = c ? {1, 2} : {3};` denote dynamic arrays. In
  `n: Optional<int> = c ? 3 : .none;`, only the first branch wraps a value.

Without an outer assignment destination, use the first applicable rule
below, applying any outer expected enum (§6.10.1) as a lookup type only
where stated. A lookup type alone does not count as a destination. Type
inference does not evaluate either branch.

1. If `a` is the literal `null`, infer `b` independently of `a` (using any
   outer lookup type). Its type must accept `null` and is the result type.
   Two literal nulls are invalid.
2. If one branch independently has void pointer type and both branches
   independently convert implicitly to a common void pointer under §6.4,
   the result is that void pointer (read-only if either branch requires it).
3. If only `a` is an untyped composite literal and `b` has a type
   determined independently of `a` (using any outer lookup type), use that
   type as the assignment destination of `a` and as the result type. This
   includes optional wrapping (§7.2.1). Two untyped composite literals
   always proceed to rule 6, even when one or both could be typed
   standalone (§9.6).
4. If both `a` and `b` are direct untyped numeric or character literals
   (preserving parentheses and unary `-` on numbers, §7.4), type both as
   `float` if either is a floating literal; otherwise default each per §2.5
   and use their identical type or §9.2 numeric result type (rejecting if
   the result exceeds 8,388,608 bits), converting each defaulted branch to
   that result type using §9.2's integer widening and mixed-signedness
   bit-reinterpretation rules rather than §7.2 assignability. Thus
   `false ? 1 : 18446744073709551615` has type `int` and value `-1`.
5. If only `a` is a direct untyped numeric or character literal and `b`
   independently has a built-in integer, floating or `complex<U>` type (or
   a type parameter admitting only such types), use `b`'s type as the
   assignment destination of `a` (§7.4) and as the result type.
6. Otherwise infer `a` as for a variable initializer (§5.3), using any outer
   lookup type or, when there is none, sibling enum lookup from `b`
   (§6.10.1). Its type is the result type and becomes the assignment
   destination of `b`—replacing any outer lookup type—**before** defaulting
   bare generic enum qualifiers (including bare `use`-bound variants,
   §4.4.1) or literals in `b` (including §7.2.1 optional wrapping). Reject
   a branch that cannot be typed or converted.

For example, given `f: f32` and `z: complex128`, both `c ? f : 1.5` and
`c ? 1.5 : f` have type `f32`, `c ? 1.0 : z` has type `complex128`, and
`c ? 1 : 2.5` has type `float`. Given `o: Optional<[]int>`, both
`c ? o : {1, 2}` and `c ? {1, 2} : o` have type `Optional<[]int>`.
Evaluating the literal branch constructs a present dynamic array. Given
`r: Optional<Result<int>>`, `c ? r : Result.value(1)` checks
`Result.value(1)` against destination `Optional<Result<int, string>>` and
wraps it (§7.2.1). With no destination, `c ? {1, 2} : {3}` infers `[2]int` and pads the second branch
with a zero. Reversing these branches is an error because two entries
cannot fit in the inferred `[1]int`.

### 9.12 `try`

`try` is a prefix expression. Postfix operations bind more tightly:
`try f().g()` applies to the result of `g`, while `(try f()).g()` calls
`g` on the successful payload. `try f();` discards that payload on success.

Check each `try` in the **innermost function body**, including a method or
function literal. It is invalid outside a function body, in attributes
and in enum declarations. In type syntax, allow `try` only in a runtime
length (§8) of a local variable, an allocation (`[n]T` or `buffer<T, n>`)
or a cast (`p -> [n]T` or `p -> buffer<T, n>`). Because any expression
containing `try` is nonconstant (§8), lengths such as `sizeof(try o)` or
`sizeof(p -> [try o]int)` are runtime lengths: valid in those three
positions, and rejected wherever a constant length is required (such as
`type`, `sizeof(Type)` or a composite literal). For example, with
`n: Optional<int>` in a function with no results, `xs: [try n]int;`
returns on absence before allocating `xs`. In a function returning
`Optional<[]int>`, `return [try n]int;` returns `none` on absence and
wraps the newly allocated dynamic array on success.

The operand must be one of:

1. An **unparenthesized** enum variant extraction call `e.V()` (§6.10, including
   built-in `r.error()` on `Result<V, E>`). Enclosing the call in parentheses
   (`try (e.V())`) evaluates `e.V()` as an ordinary panicking extraction first
   and then applies `try` to its result. Thus for
   `enum W { Opt(Optional<int>), Empty }`, `try w.Opt()` attempts to unpack
   `.Opt` (yielding `Optional<int>` on match), whereas `try (w.Opt())` panics on
   `.Empty` and unwraps the inner `Optional<int>`.
2. An expression independently yielding one value of the built-in
   `Optional<T>` or `Result<V, E>` after alias resolution.

A lookalike enum (without a `.V()` call), a family, an interface containing a
boxed result, and a multiple-result non-variant call are invalid. Never infer a
wrapper from the expected payload type or insert one around the operand.

Evaluate the operand once (for `e.V()`, evaluate the receiver `e` once). On
success (`value` for `Optional`/`Result`, or matching tag `V` for `e.V()`),
yield the payload by value (§12)—of type `T`, `V`, or the variant's extracted
type respectively (`bool` `true` for a unit variant; a multi-value `(T1, …, TN)`
for a multi-field tuple variant, usable in all multi-result contexts—`VarDecl`,
simultaneous assignment, `return try e.V()`, single-argument call forwarding
`g(try e.V())` per §9.7—or discarded in a standalone `try e.V();` or
`try e.V() else ...` statement). On failure, if an `else`
clause is attached (§9.12.4) execute it; otherwise the following rules determine
an ordinary early return from that function. Validate them statically even
for a constant success, an unevaluated operand of `sizeof` or an unreachable
branch. In generic code the rules must hold for every admitted substitution.

#### 9.12.1 Optional absence and enum variant mismatch

For `Optional` `none` or a wrong-variant `e.V()` (without an `else` clause),
apply the first matching row. The optional's element type in the signature need
not be the operand's element type. Use the signature as declared (§6.15). A
single named result `(r T)` preserves `r` even when instantiated with
`T = Optional<int>`. A declared `(r Optional<T>)` instead returns `.none`.

| Enclosing results | Effect |
|---|---|
| Exactly one `Optional<U>`, named or unnamed | `return .none;`, replacing any current named value |
| No results | `return;` |
| All results named, any other signature | `return;`, preserving their current values |
| Any remaining signature | Compile-time error |

```ocean
func positive(n Optional<int>) Optional<bool> {
    return (try n) > 0;
}

func lookup(n Optional<int>) (value int, found bool) {
    value = -1;
    value = try n;
    return value, true;
}

func area(e WebEvent) Optional<int> {
    w, h, _ := try e.Resize();
    return w * h;
}
```

On absence, `positive` returns `none` and `lookup` returns `-1, false`.
Changing the latter signature to unnamed `(int, bool)` precludes `try n`.
A single unnamed `int` or `Result` result also precludes it.

#### 9.12.2 Result errors

For `error(e)`, the enclosing function must have **exactly one** result,
named or unnamed, of built-in type `Result<W, F>`. Require a statically
safe implicit conversion from `E` to `F` (§7.2). Identity, boxing a
satisfying concrete error into an interface, and widening an interface
whose static method set guarantees satisfaction are valid. Widening
retains the source interface's established methods (§6.11). Apply §6.11
to the source and destination, including the rules for boxed type-list bounds.
No conversion that needs a runtime conformance check, assertion or explicit
cast qualifies. A destination type parameter must be valid for every
substitution, even when both parameters have the same constraint.

Return the equivalent of `return .error(e);` with that conversion. Preserve
the dynamic error type on interface conversion. Do not call `String()`,
manufacture a new message, convert a success payload to `W`, or propagate
into a different wrapper. Named results confer no additional permission
for `Result` propagation.

```ocean
enum ParseError { Invalid }
func (e ParseError) String() string { return "invalid input"; }

func checked(r Result<int, ParseError>) Result<bool, Error> {
    n := try r;
    return .value(n > 0);
}
```

Here `ParseError` implements `Error`. Changing the return type to
`Result<bool>` would require an implicit conversion to `string` and is
invalid. The reverse direction from `Error` to `ParseError` would require
an assertion and is also invalid.

#### 9.12.3 Control flow

Only an evaluated `try` can fail (§9.1). Failure abandons the surrounding
expression and statement. Earlier side effects remain, later operands are
skipped, and no pending store, call or defer registration waiting on that
value takes place. This includes failure in a target expression of a
simultaneous assignment (§10.2). Return expressions and initializer lists
evaluate and convert left to right (§9.1). Finish all explicit result
expressions and their conversions before assigning any named result slots.

For `try` without `else`, apply normal return-value copying, registered defers
(including changes to named results), and scope cleanup (§10.10, §11.3, §12).
The failure is neither a panic nor a trap; it does not initiate unwinding via
`panic` or activate `forward panic`. Reachability analysis retains a success
path past `try` (and past `try ... else`) itself.

#### 9.12.4 `try ... else`

```
TryElse = 'else' [ '(' ( identifier | '_' ) ')' ] Statement .
```

A `TryElse` clause may attach to a `try` expression that is:

- the sole initializer of a local variable declaration
  (`Names ':' [ Type ] '=' TryExpr TryElse`),
- the sole right-hand side of a plain `=` or simultaneous `=` assignment
  (`Targets '=' TryExpr TryElse`), or
- a standalone expression statement (`TryExpr TryElse`).

It is not allowed on compound assignments (`+=`, etc.), in multi-value
expression lists (`a, b := 1, try x else return;`), inside subexpressions, in
`if`/`for`/`switch` headers, in `defer` or `return`, in `sizeof`, in runtime
array/buffer lengths, or outside a function body.

```ocean
c := try event.Click() else return 0;
w, h, _ := try event.Resize() else {
    log("unexpected");
    return 0;
}
n := try parseCount(text) else (err) {
    log(err);
    return -1;
}
```

- **No enclosing-signature restriction.** When `TryElse` is present, the
  enclosing function's return signature is unconstrained for the top-level
  `try` to which `TryElse` attaches (the rules of §9.12.1 and §9.12.2 do not
  apply to that `try`). Any nested `try` without `else` inside the operand
  (`try f(try o) else return;`, `try try r else (err) { return; }`),
  assignment target (`a[try o] = try p else return;`), or `else` body still
  executes an ordinary early return under §9.12.1–§9.12.2 and still constrains
  the enclosing function's return signature, never jumping to the outer `else`.
- **Optional error binding `( identifier | '_' )`.** Permitted **only** when
  the `try` operand is a direct `Result<V, E>` expression (not `Optional<T>`,
  and not an enum variant extraction call `e.V()`, including `r.value()` or
  `r.error()`). The `else` clause introduces an implicit scope (§5.1) enclosing
  its `Statement`; a named binding declares a fresh local of type `E` in that
  scope (so an inner `{ ... }` block may shadow it), initialized by copying the
  failed `Result`'s error payload (§12) and released when leaving the `else`
  clause. `_` discards the error payload without introducing a name.
- **Divergence requirement.** Control must not be able to reach the end of the
  `else` `Statement`—checked by the same structural reachability rules as
  §10.10, except that `break`, `continue`, and `goto` count as diverging only
  when their target lies **outside** the `else` `Statement`. Thus a `break`
  targeting a loop, `switch`, or `match` nested inside `else` is non-diverging,
  and a `goto` to a label declared inside `else` is treated as non-diverging
  (so `else { goto L; L: return; }` diverges because the block ends in
  `return;`, whereas `else { goto L; L: ; }` and backward-`goto` loops such as
  `else { L: goto L; }` are rejected). `break` and `continue` targeting outside
  `else` target the enclosing loop, `switch`, or `match` normally and
  participate in enclosing loop reachability (§10.10).
- **Scope, `goto`, and evaluation order.** On failure, any temporary owned
  storage of the failed operand (other than a bound `Result` error value) is
  released before or upon leaving `else`. In a `VarDecl`, the declared
  variables are **not** initialized on failure and are **not** in scope inside
  the `else` statement (outer names remain visible there); for §10.11's
  jump-over-declaration rule, those variables count as declared **after**
  `TryElse`, so a `goto` inside a `VarDecl`'s `TryElse` cannot jump forward to
  a label in the same block where those variables are in scope (only backward
  before the `VarDecl`, or to an enclosing block where they are not in scope).
  `goto` cannot jump into a `TryElse` statement (§10.11). In a plain or
  simultaneous assignment, no store occurs on failure; target evaluation order
  follows §10.2 (in single assignment `a[i()] = try o else return;`, `i()` runs
  before `try o`; in simultaneous assignment `a[i()], b = try e.V() else return;`,
  `try e.V()` runs in Phase 1 before `i()`).

---

## 10. Statements

### 10.1 Expression statements

Any expression may be a statement. Calls to functions returning values may
discard the results.

### 10.2 Assignment

- `x = e` requires `x` writable: a variable, a field of a writable struct, a
  checked index, a mutable buffer index or writable `arr.data[i]`, a map entry,
  a dereference, or `arr.data`. Immutable targets:
  value-parameter fields (also via `&`), enum payload fields, `.size`,
  `.length`, `.capacity`, string elements (`s[i]`).
- **Single assignment.** First evaluate the target, including base,
  pointer, index and map key expressions, once in source order. Retain
  the target as described below. For compound assignment also read and
  retain its old value. Then evaluate the right operand and perform the
  store. This order also applies to `.data` copying (§10.3). In
  `a[index()] = try o;`, `index()` runs even if `o` is absent. A failed
  `try` in the target skips the right operand. Failure on either side skips
  the store.
- **Simultaneous assignment** `a, b = e1, e2` proceeds in three phases.
  First evaluate, convert and retain the right-hand values left to right
  (§9.1). A single multi-result call can supply them all. Counts must match. Then evaluate
  the targets left to right, capturing each base, pointer, index and map
  key expression once. Finally perform the stores left to right. `_`
  discards its value. A failure of `try` in either of the first two phases
  prevents every store of this assignment. Side effects of evaluations
  already performed remain visible.
- In both forms a captured variable designates its storage, a dereference uses its
  captured pointer, and a field or indexed target uses its captured base
  location and index or key. Capture alone does no collection lookup
  or bounds check. An expression needed to compute a pointer, index or
  key is still a read and follows §9.1. Resolve the location in the current
  collection at each store, checking bounds and looking up intermediate
  map entries then. A final map entry can be inserted (§6.9). Compound
  assignment also resolves and checks the location when reading the old
  value, before evaluating the right operand. A missing map entry on
  that read panics.
- For an empty dynamic array `xs`, `xs[0] = try o;` with an absent optional
  returns without a bounds check. In `xs[0] += try o;` the old-value read
  fails before reaching `try`. In `xs, xs[0] = []int{9}, 42;` the second
  store uses the replacement array and succeeds. More generally, `x, y = y, x` swaps the values, `i, a[i] = 1, 2` uses the old
  index, and `r, a[try o] = 1, 2` leaves `r` unchanged on absence.
- Assignment is an expression whose value is the stored value, with the
  destination's type: with `x: varint(16)` and `y: varint(8)`, `z := (x = y)`
  makes `z` a `varint(16)`. A bitfield destination yields its truncated value
  (§6.7.1).
- Replacing an owned value (array, dynamic array, string, map, function value,
  struct with owned fields) copies the new value before releasing the old (self-assignment
  is safe).

### 10.3 `.data` copy assignment

`arr.data = src` (arrays and dynamic arrays) copies into the existing elements
without changing length. The destination location (`arr`) is evaluated once
before `src`; its current storage and `len(arr)` are obtained after evaluating
`src` and before checking bounds or copying:

- If `src` is a literal, it must be an untyped positional `{…}` literal (entries
  checked against `arr`'s element type via assignment conversion, §7.2) or a
  typed positional array, dynamic-array, or buffer literal (`[]T{…}`, `[N]T{…}`,
  `[n]T{…}`, `[...]T{…}`, `buffer<T>{…}`, `buffer<const T>{…}`,
  `buffer<T, N>{…}`) whose element type is identical to `arr`'s element type
  (ignoring only the outer `buffer<const T>` view qualifier; qualifiers inside
  `T` are preserved). All explicit entries are evaluated first, then copied
  (only explicit entries count toward `len(arr)`, not a typed literal's declared
  length, and any runtime length expressions in the source typed literal's own
  type are type-checked but not evaluated for padding); fewer entries than `len(arr)` pad remaining
  slots with §7.6 zero values; more entries than `M` for a statically sized
  `[M]T` destination (or than `N` for a typed `[N]T{…}` / `buffer<T, N>{…}`
  literal, §9.6) is a compile-time error, while more entries than `len(arr)` for
  a runtime-sized `[m]T`, `array<T>`, or `[]T` destination is a fatal runtime
  error (§13.4).
- Otherwise, `src` must be a non-literal buffer expression assignable to
  `buffer<const T>` (where `T` is `arr`'s element type, §7.2 rules 1, 6, and
  11—accepting unsized buffers, runtime-sized buffers, aliasing `p->buffer<T, N>`
  cast views, and addressable fixed buffers including read-only ones; for
  fixed-buffer sources requiring decay, non-addressable rvalues, map entries,
  and unaddressable packed fields are rejected, §6.7.4, §6.8, §6.9, §9.9). If
  `src` is a sized buffer (`buffer<T, N>` or `buffer<T, n>`) whose length is
  less than `len(arr)`, the assignment **traps** before copying (§13.4); if
  `len(arr) == 0`, no reads are performed (`0x0` is permitted); if `len(arr) > 0`
  and `src` is `0x0`, the assignment **traps** before copying (§13.4); otherwise
  exactly `len(arr)` elements are read from `src` (other invalid non-null
  addresses are undefined behavior, §13.4).
- Copy assignment is overlap-safe: for owned element types, source elements are
  deep-copied (§12) before overwritten elements of `arr` are destroyed.
- It must stand alone (not part of a simultaneous assignment); compound forms
  are errors.

### 10.4 Blocks

`{ … }` creates a scope. Leaving a block (normally or via `break`, `continue`,
`goto`, `return`, or panic) releases block-scoped owned storage (§12).

### 10.5 `if`

```
IfStmt     = 'if' '(' ( SimpleStmtOrDecl ';' Expr
                      | UnpackDecl [ ';' Expr ]
                      | Expr ) ')' Statement [ 'else' Statement ] .
UnpackDecl = Names ':' [ Type ] '=' EnumExtractCall .
```

Parentheses are required. The condition (when present) must be `bool` and may
include legacy binding tests (§10.5.2). For an ordinary `SimpleStmtOrDecl ';'
Expr`, the initializer's declarations are scoped to the whole `if`/`else`.
`else` binds to the nearest `if`.

#### 10.5.1 Conditional enum unpacking in `if`

When an `if` header begins with a variable declaration (`Names ':' [ Type ] '='
Expr`) whose sole right-hand side is an **unparenthesized** non-unit enum
variant extraction call `e.V()` (§6.10, including `r.error()` on `Result<V, E>`),
the `if` performs a non-panicking conditional unpack, with or without a trailing
`; Expr` guard condition:

```ocean
if (c := event.Click()) {
    return c.x + c.y;
}
if (w, h, _ := event.Resize(); h > 0) {
    return w;
}
if (err := res.error()) {
    log(err);
}
```

- A unit variant without `; Expr` (`if (b := event.Close())`) is a
  compile-time error; use `if (event.Close())` directly (§6.10). With `; Expr`
  (`if (b := event.Close(); b)`), it is an ordinary `SimpleStmtOrDecl ';' Expr`
  (not `UnpackDecl`), so `event.Close()` evaluates normally to `bool` and `b`
  is scoped to both `if` and `else`.
- A variable declaration without `; Expr` whose right-hand side is not an
  unparenthesized non-unit enum variant extraction call (such as `if (x := 1)`)
  is a compile-time error.
- Parenthesizing the call (`if (c := (event.Click()); c.x > 0)`) disables
  conditional unpacking and evaluates `event.Click()` as an ordinary panicking
  initializer (and is rejected without `; Expr`).
- **Evaluation and cleanup.** Evaluate `e` once. If `e` does not hold `V`,
  release any temporary owned storage of `e` without extracting or panicking,
  skip any `; Expr` guard and the true branch, and execute the `else` branch if
  present. If `e` holds `V`, copy and convert the payload into the declared
  bindings (applying ordinary `VarDecl` type/assignability rules, §5.3, §7.2)
  and release any temporary owned storage of `e` (including discarded `_` tuple
  fields) immediately before evaluating any `; Expr` guard or entering the true
  branch. If the guard is `false`, leave the binding scope (releasing owned
  bindings) before entering `else`.
- **Scope.** Unlike an ordinary `if` initializer, `UnpackDecl` bindings are
  scoped only to the optional `; Expr` guard and the true branch—never to the
  `else` branch or enclosing scope. A conditional enum unpack `if` is never
  treated as unconditionally `true` by reachability analysis even when its guard
  is literal `true` (§10.10).

#### 10.5.2 Binding enum payloads with `==` (deprecated, scheduled for removal in v0.9.0)

> **Deprecated:** Binding enum payloads with `==` in `if` conditions emits a
> deprecation warning and is scheduled for removal in **v0.9.0**. Use
> `if (v := e.V())` (§10.5.1) or `match` (§10.9) instead.

In an `if` condition, a positive equality test can introduce bindings
using the same payload patterns as `match` (§10.9.1).

```
BindingTest = Expr '==' VariantRef PayloadPattern .
```

Here `Expr` is the left operand determined by the ordinary precedence
and associativity of `==` (§3.4). This production classifies a comparison
in the positions below. It introduces no new precedence level.

```ocean
enum WebEvent {
    ClickEvent { x, y int },
    Resize(int, int, int),
    Key(int),
    Close,
}

func horizontal(event WebEvent) int {
    if (event == WebEvent.ClickEvent{cx = x, y}) {
        return cx + y;
    }
    if (event == .Resize(width, height, scale) && height > 0) {
        return width * scale;
    }
    if (event == .Key(code)) return code;
    return 0;
}
```

- Start at the condition root, stripping parentheses around whole tests
  and recursively splitting top-level `&&` operands. In each resulting
  term of the form `subject == rhs`, recognize a binding test when the
  **entire unparenthesized right operand** fits the variant and payload
  part of `BindingTest`. The reference must be a leading-dot variant, a
  selector on an enum type (including a package-qualified type), or a
  `use` binding for a variant. Ordinary function and method calls remain
  expressions. `.ClickEvent{cx = x, y}` and the qualified pattern above
  are equivalent. A record pattern can follow a fully qualified generic
  selector, as in `if (b == lib.Box<int>.Full{val})`.
- **Boolean operands.** If any positional entry in parentheses or braces
  is the bare spelling `true` or `false`, classify the entire right operand
  as an expression. This syntactic exception applies even if the name is
  shadowed. Resolve it as an ordinary expression under §5.2. Thus
  `if (o == .value(true))` compares the payload to `true` and does not
  match `.value(false)` when the built-ins are in scope. To bind a record
  field named `true` use `{flag = true}`. Only `if` admits a constructor
  comparison here. A match arm must instead be a valid pattern (§10.9.1).
- Recognize this syntax before checking payload names as expressions.
  In a binding test, binding names declare locals even if an outer name
  already exists. `cx = x` selects field `x` without reading a variable
  or performing an assignment. A malformed pattern (wrong arity, repeated
  name, unknown field or mismatched enum) is an error once recognized.
  Never retry it as a constructor.
- Evaluate the subject once, with no type inferred from the pattern. On
  a matching tag, initialize the bindings and yield `true`. A different
  tag yields `false` without extracting anything or trapping. The new
  locals share a scope nested inside the implicit `if` scope. Each is
  visible in subsequent `&&` terms and the true branch, never in its own
  subject, the `else` branch or after the `if`. Duplicate names across
  terms are errors. If a later term fails, leave the binding scope before
  entering `else`. Normal short-circuit and block cleanup rules apply.
- All other comparisons have their ordinary meaning (§9.3). In particular,
  `!=`, negation of a test, tests under `||`, patterns on the left, and
  comparisons outside an `if` condition introduce no bindings. A bare
  selector (`event == .Key`) still tests only the tag.
- To compare a constructed value containing an existing variable, put
  parentheses **around the constructor**. In `if (event == (.Key(k)))`
  the payload must equal the existing `k`. In `if ((event == .Key(k)))`
  the test binds a new `k`. This distinction also applies to qualified
  constructors in older programs. A literal argument (`.Key(13)`) or a
  keyed initializer (`.ClickEvent{x: a, y: b}`) does not fit the pattern
  grammar and remains a value comparison.

### 10.6 `for`

```
ForStmt   = 'for' '(' ForHeader ')' Statement .
ForHeader = [ Init ] ';' [ 'defer' ] [ Expr ] ';' [ Expr ]     (* three-clause *)
          | UnpackDecl [ ';' Expr ]                            (* conditional enum unpack *)
          | Expr                                               (* condition only *)
          | 'defer' Expr                                       (* do-while *)
          | Names ':' '=' 'range' Expr .                       (* 1 or 2 names *)
```

- **Conditional enum unpack** (`for (v := e.V())` or
  `for (w, h, _ := e.V(); cond)`): uses the same `UnpackDecl` rules as §10.5.1
  (sole RHS is an unparenthesized non-unit enum variant extraction call; unit
  variants and non-variant declarations without a third clause are compile-time
  errors; `defer` is not permitted in this form). Before each iteration, `e` is
  evaluated once; if its tag does not match `V`, any temporary owned storage of
  `e` is released and the loop terminates. On a match, fresh per-iteration
  storage is allocated for the bindings (closures capture per-iteration
  variables, just like range bindings and loop-body locals), initialized from
  the payload, and any temporary owned storage of `e` (including discarded `_`
  tuple fields) is released immediately before evaluating any `; Expr` guard or
  entering the body. If the guard is `false`, the bindings are released and the
  loop terminates. Otherwise the body runs, and on normal completion or
  `continue` the bindings are released before the next iteration.
  Unit-variant loops use the ordinary condition-only form (`for (e.Close())`).
  A conditional enum unpack loop is never treated as an infinite loop by
  reachability analysis (§10.10).
- Three-clause: `Init` runs once; the condition (absent = `true`) is checked
  before each iteration; the post expression runs after each iteration
  (including after `continue`).
- `defer` before the condition skips **only the first** check: the body always
  runs at least once (`for (defer c) body` is a do-while).
- **Range** over arrays, dynamic arrays, strings, and sized buffer expressions
  (`buffer<T, N>` and runtime-sized `buffer<T, n>`, including `p->buffer<T, n>`
  cast views and `buffer<T, N>` parameters, §6.8): `for (i, v := range x)` binds
  the index (`int`) and a copy of the element (`i8` for strings); one binding
  receives only the index. Over maps: key, value (or key only). The range
  expression is evaluated once. Arrays, dynamic arrays, strings, maps, and
  fixed-size buffers (`buffer<T, N>`) iterate over a snapshot of the collection,
  so mutating, resizing, or freeing the original collection during the loop does
  not invalidate traversal. Runtime-sized buffers (`buffer<T, n>`, including
  `p->buffer<T, n>` cast views) are live views over their backing storage: their
  base address and length are captured once at loop entry, and element mutations
  through the backing storage are visible to later iterations (freeing the
  backing storage during the loop is invalid). The bindings are reset each
  iteration (assigning to the index does not affect traversal).
- Variables declared in the loop body and range bindings are fresh per
  iteration (closures capture per-iteration storage); a variable declared in
  `Init` is shared across iterations.
- `continue` applies to the innermost loop or the labeled loop.
  A `break` may instead target a nested switch or match statement (§10.11).

### 10.7 `switch` (value and condition)

```
SwitchStmt = 'switch' [ '(' [ SimpleStmtOrDecl ';' ] [ Expr ] ')' ] '{' { Clause } '}' .
Clause     = ( 'case' Expr { ',' Expr } | 'default' ) ':' { Statement } .
```

- With a value: each ordinary case expression must be assignable to the
  value's type. Apply its conversion before comparison. Cases are tested
  in source order with `==` and the first match runs.
  A bare variant selector for an enum subject tests only its tag (§6.10),
  without constructing a value or binding any names.
- Without a value (`switch { … }` or `switch () {…}`/`switch (init;) {…}`), each
  case is a `bool` condition.
- `default` (at most one) runs only if no case matches, wherever it appears.
- There is **no implicit fallthrough**. `fallthrough;` must be the last
  statement of a non-final clause (directly in the clause, not nested); it
  transfers control into the next clause's body without testing it.
- `break` exits the switch. Each clause has its own scope.

### 10.8 Type switch

```
switch ( [ Init ';' ] [ identifier ':' '=' ] Expr '.' '(' 'type' ')' ) {
    case Constraint { ',' Constraint } : …
    default: …
}
```

- `x.(type)` is only valid in a switch header.
- Cases are type constraints (§7.3), tested in source order; the first that
  matches the dynamic type runs. `case any:` matches everything.
- With a binding, in a case with a single type term `T` (including a named or
  anonymous boxed type-list interface such as `Num` or `interface { i16 | i32 }`,
  or a type parameter `T` across all instantiations) or a single `~T` term, the
  binding has type `T`; with several comma-separated types (`A, B`), an inline
  multi-term type list (`A | B`), or `default`, the binding is `any`.
- `fallthrough` is not allowed. Enum subjects are rejected (use `match`).
- A `case buffer<int>:` binding is an indexable view of the boxed snapshot.

### 10.9 `match`

```
MatchStmt   = 'match' '(' Expr ')' '{' { ArmHead '=>' Statement [ ';' ] } '}' .
MatchExpr   = 'match' '(' Expr ')' '{' ValueArm { ',' ValueArm } [ ',' ] '}' .
ValueArm    = ArmHead '=>' AssignExpr .
ArmHead     = Pattern { '|' Pattern } | '_' | EnumRef .
Pattern     = VariantRef [ PayloadPattern ] .
VariantRef  = [ EnumRef ] '.' identifier | identifier .
EnumRef     = identifier [ '.' identifier ] [ TypeArgs ] .
PayloadPattern = '(' Binding { ',' Binding } [ ',' ] ')'
               | '{' RecBinding { ',' RecBinding } [ ',' ] '}' .
Binding     = identifier | '_' .
RecBinding  = identifier [ '=' identifier ] .   (* local name = field name *)
```

At the start of a statement, `match` introduces a statement. In operand
position it introduces an expression (§3.4). Parenthesize a match expression
to start an expression statement with it. Arm syntax follows this choice
even for a single arm. In a value arm, `{…}` is a composite literal and
an unparenthesized comma after the arm value separates arms.

#### 10.9.1 Patterns and bindings

The subject must have a statically known enum type, with type arguments
fixed as in §6.10.1. Evaluate it once and retain its value until selection
and binding finish. Resolve qualified, leading-dot and `use`-bound variant
references against the same specialization. A lone identifier can denote
a variant only via a variant binding (§4.4.1). Resolve a name that could
also denote an enum type by ordinary name lookup. A reference to the
subject's type alone denotes the legacy default, never a binding. A bare
generic enum name there takes the subject's specialization, even when
every parameter has a default. Explicit arguments after completion must
match the subject exactly.
For instance, `lib.Color =>` is a default when `lib` names a package
and `Color` is the subject type, whereas `Color.Red =>` selects a variant
when `Color` names the enum.

- Match by tag. A variant without a payload pattern ignores all its fields.
  A unit variant accepts no payload pattern. A tuple pattern must supply
  one binding per position, including `_` for each discarded position.
  A discard introduces no name and can occur more than once, as in
  `.V(_, _)`. A fixed variant takes one binding for its stored value.
- A record pattern selects a nonempty subset of fields, in any order.
  `{cx = x, y}` binds `cx` to the field `x` and `y` to the field `y`.
  Omit unwanted fields. A record pattern cannot contain a discard.
  Unknown or repeated fields, repeated local names, an incorrect payload
  form or arity, and nested patterns are errors.
- The spellings `true` and `false` cannot be binding names in a payload
  pattern, even when shadowed. Fields of those names require aliases.
  In a match arm `.value(false)` is an error. Use `.value(flag)` and test
  `flag` in the arm body. For comparisons in `if` see §10.5.2.
- Each named binding is a fresh local initialized by copying the selected
  payload component with its declared, specialized type (§12). Assigning
  to a local does not write back to the payload. The arm's implicit scope
  encloses just its body. Usual shadowing, capture, and cleanup rules apply.
- `|` separates alternatives only in an arm head. All alternatives must
  bind the same set of names with identical types (§7.1), independently of
  position or field order. Discards do not participate. Initialize the
  shared bindings only from the selected alternative. Thus
  `.Down(x, y) | .Up(x, y)` is valid for identical coordinate types, but
  `.Down(x, y) | .Leave` is invalid.

#### 10.9.2 Selection and coverage

Each tag may occur at most once in the entire match, including within
one arm and across different spellings of the same variant. The default
is `_ =>` or the existing `EnumRef =>` for the subject type. At most one
default is allowed. It stands alone, binds nothing, and runs only if no
variant matches, regardless of its position. A redundant default is allowed.

A match is exhaustive if it has a default or covers every declared variant
of a nonempty enum. Count inaccessible variants too (§4.5). Report
missing inaccessible variants collectively, without listing their names.
Check every arm even if unreachable.

- **Statement.** Incomplete coverage produces a warning. An unmatched
  value executes no arm. There is no fallthrough. A `break` targeting this
  match exits it. For §10.10 an exhaustive statement cannot reach its end
  if every selectable arm transfers control away and no reachable `break`
  targets the match.
- **Expression.** Incomplete coverage is a compile-time error. Exactly one
  arm supplies the value on normal completion. A match expression introduces
  no jump target. A statement block, a return statement, a void call or a
  multi-value result cannot supply an arm value.

#### 10.9.3 Type of a match expression

With an assignment destination, check each arm independently for
assignment to that type, including contextual variants, literals and
optional wrapping. The expression has the destination type.

Otherwise resolve any available variant lookup context (§6.10.1) in the
first arm in source order, infer its type as for `x := expr;` (§5.3), then
use that type as the assignment destination of all remaining arms. A
first arm with an unresolved variant or untyped `null` is an error.
There is no search for a common supertype. For `o: Optional<int>`,
`o == match (o) { _ => .value(1) }` compares two optionals, while
`o == match (o) { _ => 1 }` fails because the match has type `int`.

The selected value undergoes the assignment conversion and copy before
arm storage is released. The result is not a writable location.

```ocean
enum Input { Down(int, int), Up(int, int), Leave }

func firstCoordinate(event Input) Optional<int> {
    return match (event) {
        .Down(x, _) | .Up(x, _) => x,
        .Leave => .none,
    };
}

func isDown(event Input) bool {
    match (event) {
        .Down => return true;
        _ => return false;
    }
}
```

### 10.10 `return`

- `return;` in a function without results, or with **named** results (returns
  their current values).
- `return e1, …, en;` with exactly one value per result (or one multi-result
  call).
- Evaluate, convert and copy return values in §9.1 order before deferred
  calls run.
  A failure of `try` supplies its own return as specified in §9.12.
- If a value-returning function can reach the end of its body, the compiler
  issues a **warning** and the function returns zero values (named results:
  their current values) on that path. Reachability analysis treats `return`,
  `panic`, `return panic`, `goto`, blocks, labeled statements, `forward panic`,
  active `@target(...) { … }` blocks, infinite `for` loops (no condition,
  literal `true`, or `for (defer true)`, excluding conditional enum unpack loops
  §10.6), `switch` with `default` (including clauses ending in `fallthrough`
  into a terminating clause), and exhaustive `match`/type switches (`case any`)
  precisely. A block (or active `@target(...) { … }` block or `switch` clause)
  terminates iff its **last non-empty statement** terminates—ignoring trailing
  empty `;` statements and inactive `@target` blocks, while treating a labeled
  empty statement (`L: ;`) as a labeled statement (not empty). For ordinary
  `if`, literal `if (true)`/`if (false)` are treated
  literally; for a conditional enum unpack `if` (§10.5.1), the true branch is
  never treated as unconditionally taken (even with guard `true`), while a
  literal guard `false` makes the true branch unreachable. A `break` inside a
  `try ... else` statement (§9.12.4) counts as breaking out of its target loop,
  `switch`, or `match`.

### 10.11 `goto` and labels

- `Label: Statement`. Labels are function-local and must be unique per function.
- `goto L;` may jump forward or backward to a label in the **same or an
  enclosing** block. It may not jump into a nested block, loop body, `try ... else`
  clause (§9.12.4), or other branch, and may not jump forward over a variable
  declaration that would be in scope at the label (for a `VarDecl` with
  `TryElse`, its declared variables count as declared after `TryElse`, §9.12.4).
- A labeled `break L` may target an enclosing loop, switch or match
  statement. An unlabeled `break` exits the innermost such statement.
  `continue` requires an enclosing loop and can target only a loop.

### 10.12 `panic`, `return panic`, `forward panic`, `defer`

See §11.3–§11.5.

### 10.13 `asm`

```
AsmStmt = 'asm' Arch [ '/' Platform ] '{' raw-body '}' [ ';' ] .
Arch     = 'x86_64' | 'aarch64' | 'riscv64' | 'wasm' .
Platform = 'linux' | 'macos' | 'windows' .
```

- Only inside function bodies. Unknown selectors are errors (`wasm/js` is invalid).
- A block whose architecture (and platform, if given) does not match the build
  target is omitted without being assembled. Matching blocks execute in source order.
- `${name}` (outside asm strings/comments) refers to a mutable local or global
  scalar variable (integer, float, `bool`), pointer, or unsized `buffer<T>` as a
  **memory operand** of its storage width. Repeated uses share one operand. At most 4 distinct operands
  for `aarch64` and `riscv64`; none for `wasm`; unlimited for `x86_64`.
- On x86-64, interpolated operands are staged in stack slots. If the block
  changes an operand variable's original storage through an alias, that change
  takes precedence over writes to its interpolated slot.
- x86-64 uses Intel syntax. The block is treated as clobbering general and
  vector registers, flags, and memory. It must not return, branch out, or unwind,
  and must restore the stack pointer. Reserved registers: x86-64 `rbp`; AArch64
  `x18`, `x29`, and `x9`–`x15` when operands are used; RISC-V `gp`, `tp`, `s0`,
  and `t3`–`t6` when operands are used.

---

## 11. Functions

### 11.1 Declarations

```
FuncDecl   = 'func' identifier [ TypeParams ] Params [ Results | Constraint ] Block .
MethodDecl = 'func' '(' identifier Type ')' identifier [ TypeParams ] Params [ Results | Constraint ] Block .
Params     = '(' [ ParamGroup { ',' ParamGroup } ] ')' .
ParamGroup = identifier { ',' identifier } [ '...' ] Constraint   (* named: name(s) then type *)
           | [ '...' ] Constraint .                               (* unnamed *)
Results    = '(' [ ResultGroup { ',' ResultGroup } [ ',' ] ] ')' .
ResultGroup = identifier { ',' identifier } Constraint             (* named *)
            | Constraint .                                         (* unnamed *)
```

- Parameters are **name-first**: `func f(a, b int, s string)`. Grouped names
  share a type. All parameters are named or all unnamed.
- A single result may be written without parentheses (and may be a type list:
  `int | float`). Multiple results require parentheses: `(int, bool)`.
- Named results also put names before the type, as in `(total, count int)`.
  All results are named or all unnamed. Named results are zero-initialized
  locals.
- Only the last parameter may be variadic (`name ...T`, exactly one name).
  Results cannot be variadic.
- Parameter, result, and receiver names must be distinct.
- Functions with results must return on every path (else warning + zero values).
- `extern func` declares a function exported under its exact name (or `@symbol`
  name) for C callers (§11.9); it cannot have type parameters.
- **`@inline("always" | "never")`** on a function, method, or `extern func`
  definition overrides the optimizer's inlining heuristic (bare `@inline` with
  no argument is a compile error):
  - `@inline("always")` directs the compiler to inline calls whenever
    technically possible (bypassing profitability heuristics), though recursive
    calls, functions containing `defer` or `asm` blocks, unresolved indirect
    calls, and taking the function's address may prevent inlining or require an
    out-of-line body. On an `extern func`, `@inline("always")` still emits the
    exported C symbol and preserves library initialization checks (§11.9).
  - `@inline("never")` prevents the inliner from copying the body into callers
    (other optimizations such as dead-call elimination may still apply).
  - `@inline` applies to definitions (not function types, function literals, or
    bodyless `extern` declarations), is inherited by generic specializations,
    and does not affect type identity or calling conventions.

### 11.2 Methods

- The receiver is `(name T)` or `(name *T)` where `T` is a struct,
  enum, or defined type declared **in the same package**, optionally with fresh
  type-parameter names `T<A, B>`.
- A method name must be unique for its receiver type (value and pointer receivers
  share one method set), must not equal a struct field name, and for enums must
  not equal a variant or payload field name.
- Aliases share their target's methods; definitions do not inherit.

### 11.3 `defer`

`defer f(args);` requires a call expression. Evaluate the callee and
arguments immediately in §9.1 order. Retain a closure callee with its
existing environment (§11.8). For an implicit receiver address, capture
and resolve the location at registration, checking bounds before any
argument runs. Resolve the captured location and check bounds again
when the deferred call runs (§9.7), without reevaluating any index.
The call runs when the enclosing **function** returns, in reverse
registration order (including defers registered in loops). Deferred calls run
after return values are evaluated and can modify named results (directly via a
closure or through pointers). A deferred call to a method on an interface
dispatches dynamically. A fixed buffer (`buffer<T, N>`) passed to a sized buffer
parameter (of an Ocean or a C function) or as a C variadic argument (§11.6) is
borrowed as in an immediate call when it is in stable storage (except that
inside a generic body, passing read-only or packed storage of type-parameter
type to a parameter whose substituted type at the call site is a type parameter
in scope of the enclosing generic body, or as a C variadic argument, is copied
into an aligned temporary at defer registration at `buffer<E, N>`
specializations, whereas a parameter whose substituted type is `buffer<E, N>`
enforces the ordinary fixed-buffer restrictions directly, §6.8). The call reads
and writes that storage when it runs. Copy any other fixed-buffer argument
passed to a sized-buffer parameter or directly as a C variadic argument at
registration. A fixed buffer passed to an unsized buffer parameter (`buffer<T>`
or `buffer<const T>`, §6.8, §7.2 rule 11), or a runtime-sized buffer
(`buffer<T, n>`) passed to an unsized buffer parameter or as a C variadic
argument (§11.6), captures its element pointer at defer registration.

For this rule and indexed reads (§9.1), classify **stable storage**
statically by the expression used to reach it. Ignore parentheses.

- A variable is stable. Dereferencing a pointer, forming a runtime-sized buffer
  cast view (`p->buffer<T, n>`, §6.8), or forming a fixed-buffer cast view
  (`p->buffer<T, N>`, §6.8) from a pointer, `extern func`, unsized buffer, or
  runtime-sized buffer starts a new stable location regardless of how the
  pointer or buffer was obtained. This includes implicit pointer dereferences
  for member access (§6.4) and indexing through an unsized or runtime-sized
  buffer view (§6.8).
- An inline field, an element of a statically sized fixed array, an element of
  a fixed buffer `buffer<T, N>`, or a fixed-buffer cast view `p->buffer<T, N>`
  formed from a fixed buffer `buffer<U, M>` inherits the base
  location's classification.
- Indexing a dynamic array, a runtime-sized or length-erased array,
  or a map gives an unstable location even when the collection is
  reached through a pointer. Other expressions, including temporaries,
  are unstable unless a subsequent dereference starts a stable location.

For a dynamic array `xs` of fixed buffers and `p := &xs[0];`, the expression
`xs[0]` is unstable and `*p` is stable: `defer takeBuf(*p);` borrows `*p` and
sees later writes through `xs[0]`, whereas `defer takeBuf(xs[0]);` copies at
registration, and `(*p)[poke()]` sees an element write made by `poke()` through
`xs[0]`. The pointer must remain valid until the access or deferred call runs
(§12). This classification does not extend the lifetime of the pointee.

### 11.4 `panic` and `recover`

- `panic e;` where `e` is a `string`. It starts unwinding: the current function's
  deferred calls run, then the caller's, and so on.
- `recover()` returns `any`. When called **directly** inside a deferred function
  while a panic is unwinding, it returns the panic message as a boxed `string`
  and stops the panic; the panicking function then finishes its remaining
  deferred calls and returns its named results' current values (or zero values),
  and execution continues in its caller. In every other context (not deferred,
  called from a helper, no panic in progress, or a second call) it returns
  `null`. `defer recover();` does not recover.
- A panic raised inside a deferred call starts a new unwinding from there.
  During `threads.Return()` or `threads.Kill()`, a deferred call can recover its
  own panic. Thread termination continues after recovery.
- An unrecovered panic prints the diagnostic (§13.4) and exits with status 1.
- Runtime errors that are reported as panics (integer division/remainder by
  zero, negative shift counts, map missing key, null-interface method call,
  `unwrap` failures) are recoverable; traps (§13.4) are not.

### 11.5 `return panic` and `forward panic`

- `return panic e;` raises a panic attributed to the **call site** in the
  caller (in `main`, to the statement itself). Outside `main`, it **skips** the
  current function's deferred calls; in `main`, deferred calls run and may
  recover. Usable in functions of any result signature.
- `forward panic Statement` — calls inside the statement (lexically, including
  conditions, arguments, and nested blocks) that fail with a `return panic`
  re-attribute the failure one level further out, to this function's caller, and
  skip this function's deferred calls. Chained forwarding moves the reported
  location outward until a non-forwarding caller is reached. Ordinary `panic`
  statements and other runtime errors are not affected by forwarding, even inside
  a `forward panic` block. Declarations inside a forwarded single statement
  remain visible in the enclosing scope.
- The first non-forwarding caller runs its deferred calls and can `recover`.
- The runtime releases callees, owned arguments and receivers retained by skipped
  deferred calls.

### 11.6 `extern` functions

```
ExternDecl = 'extern' ( Type | 'void' ) identifier
             '(' [ 'void' | ExternParam { ',' ExternParam } [ ',' '...' ] ] ')' ';'
           | 'extern' Type identifier ';' .   (* a C global variable *)
ExternParam = Type [ identifier | '_' ] .
```

Attributes may prefix `ExternDecl` (§3.2, §3.6): `@export`, `@private`,
`@target(...)`, `@deprecated[(msg)]`, `@symbol("...")`, `@callconv("...")`
(functions only), and `@thread_local` (variables only).

- **C symbol names (`@symbol`).** A declaration binds the C symbol of its name
  unless a `@symbol("name")` attribute names the symbol, as C's asm labels do:
  `@symbol("__isoc99_scanf") extern i32 scanf(buffer<i8> fmt, ...);` is called
  as `extern.scanf` but links to `__isoc99_scanf`. The label is the
  assembler-level name, used exactly: the target's C symbol prefix is not
  added, so on macOS x86-64 `@symbol("_stat$INODE64")` names the symbol that
  C's `stat` there binds. It is a non-empty string of letters, digits, `_`,
  `$`, `.` and `@`, and must not begin with a target assembler-local prefix
  (`.L` on ELF/COFF/WebAssembly; `L` or `l` on macOS/Mach-O). Every
  redeclaration of the name in its package must bind
  the same C symbol: an omitted `@symbol` and a `@symbol` naming the symbol the
  bare name binds on the target (`extern i32 abs(i32);` and
  `@symbol("abs") extern i32 abs(i32);` on Linux) are the same declaration.
  Agreement between declarations (below) is by C symbol: two declarations of
  different names that bind one symbol must agree, and `extern T f();` and
  `@symbol("f") extern T g();` (`@symbol("_f")` on macOS) are declarations of
  one symbol.

- **Calling conventions (`@callconv`).** An `extern` function defaults to
  `@callconv("c")`. All declarations of the same C symbol must agree on their
  calling convention. `@callconv` is rejected on `extern` variables.

- **Extern variables.** `extern T name;` declares a C global variable, used
  as `extern.name`: read, assigned, and addressed (`&extern.name` is `*T`)
  like an Ocean variable, with no ownership. `extern const T name;` declares
  one Ocean cannot assign or take a mutable address of: `&extern.name` is a
  `*const T` (§6.4). `T` must be a C type: a C ABI
  scalar, pointer (including an unsized `buffer<T>`, C's `T *`), extern func
  type, sized `buffer<E, N>` (or a defined type over one, C's `E name[N]`,
  where `E` is recursively a valid C extern-variable type), or
  C-compatible struct.
  Since a variable shares C's storage rather than passing a copy, its struct
  (or array element) may also have bitfields. They keep Ocean's layout
  (§6.7.1), which sizes a storage unit by its bits rather than by the
  declared type, so it matches C's only where each bitfield is placed as C
  places it on the target; `ocean cgen` does so with `@pack`, `@align(n)` and
  blank fields, but a hand-written struct is not checked against C
  (`flags u32 : 3` is one byte where C's `unsigned flags : 3` is four).
  `extern.name(args)` calls through a variable of extern func type.
  `@thread_local extern T name;` declares a C thread-local variable
  (`_Thread_local`): each thread reads, writes and addresses its own
  instance (`&extern.name` captures the evaluating thread's instance address,
  which is valid only while that thread is alive), and every declaration of
  the same C symbol (including across `@symbol` aliases) must agree on
  `@thread_local`. `@thread_local` is rejected on `extern` functions. Variables
  that C defines as macros (`errno`, and `stdin` on macOS) are not reachable
  this way (`ocean cgen` translates them as accessor functions); active `extern`
  global variables (with or without `@thread_local`) are compile errors when
  targeting WebAssembly.

- C-style order: result type, name, then `type [name]` parameters.
  `()` and `(void)` mean no parameters. Only at file scope.
- Externs are **package-wide**: a declaration in any file of the package is
  visible as `extern.name` in all of its files. The same name may be declared
  again (in the same or another file) only with the same types and compatible
  attributes (`@callconv`, `@thread_local`, `@symbol`, and effective
  `@export`/`@private` visibility); conflicting redeclarations are errors. If
  any active `extern` redeclaration of a name carries `@deprecated`, uses of
  `extern.name` emit one deprecation warning (using the message of the first
  active deprecated declaration in lexicographic file and source order).
  Declarations binding one C symbol under different Ocean names (whether in the
  same package or across packages) or in different packages must agree at the C
  level: raw data pointer-like types (`*T`, `*const T`, `*void`, `*const void`,
  unsized buffers `buffer<T>` / `buffer<const T>`, and sized `buffer<T, N>`
  function parameters) are compatible with each other; an `extern func` type is
  compatible with `*void` and `*const void`,
  and any pair of `extern func` types must agree on normalized calling
  convention and C-level compatibility of their parameter and result types;
  `@thread_local` must agree on variables; and other types must be identical or
  **mirrors**, identical definitions in each package
  (`struct Tm { a i32; b i64; }` declared in both): the same name and kind
  (struct or union, `@pack`, record `@align(n)`, `@abi(...)`), and fields with
  the same names, bitfield widths, `@pack`/`@align(n)`, and identical or
  mirrored types (field `@private`/`@export` visibility does not affect C
  mirror matching).
- **`@export extern`.** `@export` before `extern` makes the declaration a member
  of the package under its declared name, whatever its case: other packages call,
  read, assign and address it as `pkg.name` or via `use` (§4.4.1) exactly
  as the declaring package uses `extern.name`. For example, after
  `use clib.{abs, opterr, qsort as sort};`, `abs(-1)`, `opterr = 0` and
  `&sort` denote `clib.abs(-1)`, `clib.opterr = 0` and `&clib.qsort`.
  An exported extern's name must not collide with another package-level
  declaration (§4.1). Inside its own package it is still only `extern.name`:
  it does not shadow anything, so `@export extern void free(*void p);` leaves
  the builtin `free` usable there. Without `@export`, externs are never visible
  to other packages.
- The declaring package must call an extern as `extern.name(args)`.
  A bare identifier there cannot refer to that extern. The same rule
  applies to `extern func` definitions (§11.9).
- Types must match the C ABI by hand (C `int` is `i32`; Ocean `int` is 64-bit).
  Use `buffer<i8>` for `char *`, `*void` for `void *`, and their read-only
  forms (`buffer<const i8>`, `*const void`, `*const T`) for `const char *`,
  `const void *` and `const T *` (§6.4). While a sized `buffer<T, N>` `extern`
  parameter borrows caller storage as a C pointer `T *` (§6.8, §11.3), neither
  `buffer<T, N>` nor a defined type over `buffer<T, N>` may be an `extern`
  function result, and a defined type over `buffer<T, N>` (which passes by
  value copy in Ocean, §6.8) is also rejected as an `extern` function parameter
  and as a C variadic argument (pass `*MyBuf`/`*const MyBuf`, wrap it in a
  non-transparent struct, cast `(&m) -> buffer<T>` or `(&m) -> buffer<const T>`,
  or copy it to a `buffer<T, N>`).
- An extern parameter or result may be `varint(n)` or `varuint(n)` (directly or
  through a defined type or alias) only when `n` is 8, 16, 32, 64, or 128; the
  first four are passed exactly like `i8`…`int` and `u8`…`uint`, including in
  calls whose arguments are expanded at run time, and `varint(128)` and
  `varuint(128)` exactly like C's `__int128` and `unsigned __int128` (on
  Windows x86-64, through a pointer to a copy, and returned in XMM0), except
  in a call whose arguments are expanded at run time, where a 128-bit
  parameter or result is an error (libffi has 128-bit integers only in some
  versions). Any other
  width is an error in the declaration itself ("C has no 6-bit integer
  type: …"), because C has no integer of that width.
  Declare a C-sized parameter and cast the value with `->`.
- `f80` and `f128` are passed like C's `long double` on x86-64 and
  `_Float128` (`__float128`): directly on x86-64 Linux and macOS, AArch64,
  RISC-V and WebAssembly, and through a pointer to a copy (results through
  sret) on Windows x86-64, as MinGW passes them; as variadic arguments they
  are not promoted (`printf("%Lf", x)` takes an `f80` on x86-64). Structs
  and unions holding either (or `complex<f80>`/`complex<f128>`) pass by value
  as Clang passes the same C aggregates of `long double` or `__float128` on
  the target, on every target that has the C type (`f80` on x86-64; `f128`
  everywhere but macOS and Windows on ARM64, where they are errors). Where
  GCC differs, Ocean matches Clang: an x86-64 SysV union of an `f128` and
  members that make both eightbytes SSE (`union { q f128; d buffer<f64, 2>; }`)
  has its low eightbyte in an integer register, as Clang passes it, where GCC
  uses two SSE registers. Neither
  can be passed, alone or in a struct, in a call whose arguments are
  expanded at run time (libffi has no such types).
- `f16` and `bf16` are passed like C's `_Float16` and `__bf16`, also as
  variadic arguments, where they are not promoted. libffi has no 16-bit
  floats, so they cannot be passed in calls whose arguments are expanded at
  run time (a compile error for a parameter or result, a panic for an
  expanded element). C has neither type on WebAssembly, so there they cannot
  appear in an extern declaration, an `extern func`, an extern func type or
  an extern variable (an error), nor can `f128` (or `complex<f128>`) on macOS
  and Windows on ARM64, where C has no binary128 type.
- libffi lays a struct out naturally from its members, so in a call whose
  arguments are expanded at run time a fixed parameter or result that is a
  union, or a struct holding one or laid out otherwise (`@pack`, `@align(n)`,
  `@abi(...)`, or blank fields off the natural offsets), at any depth, is a
  compile error; an expanded element of such a type panics.
- Passing an integer wider than 64 bits to an extern, other than to a 128-bit
  parameter, including as a variadic argument, is an error ("integers wider
  than 64 bits require an explicit narrowing cast for C interoperability"),
  and a panic for such an element of arguments expanded at run time.
  Narrow it with `->`, or pass a pointer to its storage.
- **Structs by value.** A parameter or the result may be a C-compatible struct,
  passed exactly as C passes the struct with the same fields in the same order
  on the build target (in registers, in stack memory, or through a pointer to a
  copy, as that target's C ABI requires). A struct is C-compatible when it has
  at least one field and every field is
  - `bool`, a float, an 8, 16, 32, 64 or 128-bit integer (including `varint(n)` and
    `varuint(n)` of those widths), a pointer, an `extern func` type (§6.13), or
    an unsized `buffer<T>`;
  - a sized buffer `buffer<T, N>` (or a defined type over one) of any
    C-compatible field type (a C array `T[N]`, including C-compatible structs,
    unions, and `@abi("vector")` structs); or
  - a C-compatible struct or union (§6.7.2).

  Its Ocean layout is then exactly C's layout of the same fields: natural, or
  with `@pack` and `@align(n)` (§6.7.4) where C has `packed` and `aligned`
  attributes. Blank fields (§6.7) are padding, as unnamed bytes are in C, so
  `struct { a u8; _ buffer<u8, 3>; b i32; }` passes as C's
  `struct { char a; int b; }` does; where a target's convention depends on
  alignment, Ocean classifies aggregates as Clang does for the target (for
  example: on x86-64 SysV a field whose offset is not a multiple of its type's
  natural alignment passes the struct in memory; on AArch64 Linux a 16-aligned
  integer-classified struct of at most 16 bytes uses an aligned register pair
  when field alignment raises it, and the next two registers when only record
  `@align(n)` raises it; on Apple ARM64 neither uses an aligned pair; on
  Windows ARM64 and RISC-V variadics both do). Bitfields, fixed arrays
  `[N]T` (which are not laid out like C arrays; use `buffer<T, N>`), strings,
  dynamic arrays, maps, interfaces, Ocean function values, enums, and empty
  structs are rejected, naming the offending field. Structs with value parameters
  (§6.7) are rejected too, at any depth: value parameters are immutable, and
  a C function could change them. A struct owns nothing, so it is
  copied bytewise into and out of the call. Generic struct instances qualify
  when their fields do.
- Enums cannot be passed or returned by value; pass a pointer.
- A variadic extern (`, ...`) may have struct parameters and a struct result,
  and a C-compatible struct may be a C variadic argument, passed as C passes
  one there (on RISC-V variadic structs use integer registers; on Windows on
  ARM64 plain structs of a variadic function use integer registers, and
  `@abi("vector")` structs are rejected as C variadic arguments on Windows on
  ARM64; `@abi("transparent")` structs unwrap to their inner field's type
  before C default argument promotions).
- `string.data` / `array.data` may be passed as a buffer argument. For strings,
  the callee receives an isolated NUL-terminated temporary copy, valid only
  during the call (a deferred call snapshots the string at registration and
  passes the isolated copy when the `defer` runs), so a const or read-only
  string's `.data` may be passed too.
- **C variadics** (`, ...`): require at least one fixed parameter. Extra
  arguments must be scalars, pointers, `extern func` types (§6.13, passed as
  raw code pointers), buffers (excluding defined types over
  fixed buffers, which are compile errors when passed statically—directly or as
  a typed array spread—and panic at the call if encountered at run time inside
  an `any`, type-list union, or boxed spread), strings, C-compatible structs,
  interfaces (`any`), or type-list unions, and follow C's default argument
  promotions: `bool` and integers narrower than 32 bits become `i32`, with
  `varint(n)` sign-extended and `varuint(n)` zero-extended; other parameterized
  widths up to 64 bits widen to the next of 32 or 64 bits (so `varint(40)` is
  passed as a 64-bit integer, read with `%lld`); and `f32` becomes `double`. A
  final array spread (of any fixed `[N]T`, runtime-sized `[n]T`, length-erased
  `array<T>`, or dynamic `[]T` array, including `...any` packs) expands its
  elements at run time. A struct among elements
  expanded at run time passes as C passes a struct of the same members laid
  out naturally; one with bitfields, value parameters, fields with no C
  equivalent, union members, or fields off their natural offsets (`@pack`,
  `@align(n)`, `@abi(...)`, blank padding elsewhere) panics at the call.
  Unsized and runtime-sized buffers pass their element pointer `T *`. A fixed
  buffer `buffer<T, N>` passed directly as a C variadic argument passes a `T *`
  pointer to its elements under the same borrowing, temporary-copy,
  defer-registration, and read-only/packed restriction rules as a
  `buffer<T, N>` `extern` parameter (§6.4, §6.7, §6.7.4, §6.8, §6.10, §6.16,
  §11.3): in an immediate call, addressable non-`const` storage (or an aliasing
  `p->buffer<T, N>` cast view) is borrowed—while in a `defer` call it is
  borrowed only when in stable storage and otherwise (including elements of
  dynamic, runtime-sized, or length-erased arrays and aliasing `p->buffer<T, N>`
  views inheriting instability) copied into an aligned registration-time
  temporary (§11.3); non-addressable fixed-buffer rvalues and map entries
  copy into an aligned call-scoped temporary (or registration-time temporary
  for `defer`); unaddressable packed fields of addressable records (copy to a
  mutable local) and addressable read-only fixed buffers (`const`, `*const`,
  value-parameter, enum-payload: copy to a mutable local, pass
  `b -> buffer<const T>`, or—for `const` and `*const` storage, not
  value-parameter or enum-payload fields—pass `&b`) are compile errors; and
  inside a generic
  body read-only or packed storage of type-parameter type `T` copies into an
  aligned call-scoped/defer-registration temporary at `buffer<U, N>`
  specializations. A `buffer<T, N>` passed via a boxed `any` argument, a
  type-list union argument, or any array spread (typed or boxed, whether
  mutable or read-only, including `[N]buffer<T, M>...`, `[n]buffer<T, M>...`,
  `array<buffer<T, M>>...`, and `[]buffer<T, M>...`) is never borrowed from the
  source container; each such element passes a `T *` pointer to an aligned
  call-scoped copy (or registration-time copy for `defer`) of its `N`
  elements.

### 11.7 Entry point

`func main()` or `func main() int`, no parameters. The process exit status is
main's result (or 0). Program arguments are obtained through the standard
library (`os`).

### 11.8 Function literals and closures

- `func(params) results { body }` — cannot declare type parameters but may use
  enclosing type parameters.
- A function value is a code pointer plus an **environment** that holds the
  enclosing local variables (including parameters and named results) its body
  refers to. A literal that captures nothing has no environment. Capturing a
  runtime-sized buffer (`buffer<T, n>`) variable is a compile-time error
  (capture an unsized buffer view instead, §6.8). Function
  values are owned values (§12): like dynamic arrays and strings, each one owns
  its environment's heap storage, and that storage is released with it.
- **Local closures share the enclosing function's variables.** While a closure
  stays inside the function that created it, it uses that function's variables
  directly: the function and the closure see each other's writes. A closure
  stays local when it is
  - stored by `:=`, a declaration, or `=` into a local variable of the
    creating function, directly from a literal or from another such variable
    (`f := func() { … };`, `g := f;`), when that variable cannot outlive what
    the closure shares (the block rule, below);
  - called immediately (`func() { … }()`); or
  - the callee of `defer` (`defer func() { … }();`, `defer f();`, §11.3).

  Calling a function value never copies it.
- **Escaping closures own copies.** Every other transfer of a function value
  copies it: passing it as an argument, returning it, storing it in a struct
  field, array, dynamic-array or map element, enum payload, global, or through
  a pointer (`*p = f`), boxing it in an interface, producing it from a
  ternary or match expression, capturing it in an escaping closure, and
  assigning it from a nested closure to a variable of an enclosing function.
  The copy owns a new environment holding **deep copies** (§12) of the
  captured variables' current values. Its writes affect only its own
  environment and persist across its calls; the enclosing function does not see them, and the copy does not see
  the enclosing function's later writes. Copying an escaped closure copies its
  environment again.

  ```
  func counter() func() int {
      n := 0;
      return func() int { n++; return n; };   // escapes: owns a copy of n
  }

  func main() {
      x := 0;
      inc := func() { x++; };                  // local: shares x
      inc(); inc();                            // x == 2
      apply(inc);                              // apply's copy increments its own x
      // x is still 2
      c := counter();
      c(); c();                                // 1, 2: state persists in c's environment
      d := c;                                  // d copies c's environment (n == 2)
  }
  ```

  To share state with an escaping closure, capture a pointer
  (`p := &x; spawn(func() { *p = 1; });`). The pointee must outlive the
  closure's use of it.
- **The block rule.** A captured variable is released at the end of its block,
  like any other local. Storing a local closure into a variable declared in an
  outer block would outlive it, so such a store is an escaping copy instead.
  The store shares only when the target variable is declared in the same
  block as, or a block nested inside, every variable it would share: for a
  literal, each variable the literal captures; for another local function
  variable, that source variable. Parameters, named results, and variables
  captured from an enclosing function count as belonging to the function's
  outermost block. Inside the block, the closure stored outward works on its
  own copy: it no longer sees or changes the block's variables, and it keeps
  that copy (and its state) after the block ends. A closure that captures
  both inner and outer variables is copied as a whole, outer variables
  included.

  ```
  total := 0;
  f: func() int;
  {
      x := 0;
      f = func() int { x++; return x; };      // f is outside x's block: copies x
      f(); f();                                // x is still 0
      g := func() { total++; };                // g is inside total's block: shares
      g();                                     // total == 1
  }
  f();                                         // 3: f kept its own x
  ```

  In a function that contains `defer`, deferred calls run at exit and may
  still reach a block's variables, so these are kept until the function
  returns instead of being released at the end of their block: captured
  variables (deferred closures share them), variables whose address is taken
  (`&x`, a pointer-receiver method called on `x`, an `x.data` view of its
  storage, or a fixed-buffer decay to `buffer<T>` / `buffer<const T>`,
  pointer/aliasing-buffer-view/integer cast per §7.5, or borrow by a
  `buffer<T, N>` parameter or C variadic argument per §6.8/§11.6), variables
  that root the receiver or an argument of a `defer` statement (such as
  `defer free(s);` or `defer xs.append(v);`), runtime-sized buffers, and
  block-scoped unsized buffer literals (§12). Every other variable is
  released at the end of its block, as in a function without `defer`. Each
  execution of a declaration of a kept variable (for example, in each loop
  iteration) creates a new variable.
- A call through a function value (including a call through `*F`) retains
  the selected function and its environment from callee evaluation (§9.1)
  until the call returns or unwinds. In `handler(reinstall())`, replacing
  `handler` inside `reinstall` leaves the original callee alive for this
  call. The same holds for replacement inside the call itself. If argument
  evaluation abandons the call, including on a failed `try`, release the
  retained callee. A registered defer retains it until the deferred call
  finishes, unwinds or is skipped (§11.5).
- When an escaping copy is made of a closure that captures itself (directly or
  through other captured closures), such as a recursive local closure
  `fib = func(n int) int { … fib(n - 1) … };`, the copy's self-references
  refer to the copy. A closure that escapes before a variable it captures is
  assigned copies the variable's value at that moment: a recursive closure
  passed directly as an argument sees an uninitialized `fib`.
- **Heap closures.** `new(F)` for a function type `F` returns a `*F` to a
  heap slot holding an uninitialized function value. Storing into it
  (`*p = func() { … };`) copies the closure as an escape. A `*F` is callable
  without dereferencing: `p(args)` calls `*p`. Like any `new` allocation, the
  slot and the closure it holds are not released automatically: `free(p)`
  releases the slot's reference to the environment and then the slot. An
  environment retained for a call survives this release. A heap closure
  that is never freed leaks. Copying `p` copies only the address.
- A thread started with a closure (`threads.Spawn`) receives an escaping copy
  that is released when the thread finishes.

---

### 11.9 `extern func` definitions

```
ExternFuncDecl = 'extern' 'func' identifier Params [ Results | Type ] Block .
```

Attributes may prefix `ExternFuncDecl` (§3.2, §3.6): `@export`, `@private`,
`@target(...)`, `@callconv("...")`, `@symbol("...")`, `@inline(...)`, and
`@deprecated[(msg)]`.

```ocean
extern func exported(arg i32) float {
    return arg->float / 2;
}
```

An `extern func` is an ordinary Ocean function body whose assembler-level
symbol in the generated object file is its declared name (with the target's C
symbol prefix, such as leading `_` on macOS) or its verbatim `@symbol("...")`
name (following the same assembler-level semantics, character-set rules, and
target assembler-local prefix bans as §11.6, and additionally rejecting a
leading `.`—which collides with assembler section/directive names such as
`.text`—and `@`, which invokes ELF symbol-versioning syntax on defined
symbols), with the C calling convention (or its `@callconv` convention),
instead of Ocean's mangled
`ocean.__pkg<N>_<name>` form: the function itself is compiled under that
symbol, with no separate wrapper and no hidden environment parameter. It is how
a library (§4.6) or executable provides functions to C and other languages
through a foreign ABI.

- Only at file scope. It cannot be a method, generic, variadic, or marked
  `@test` (§14).
- In its own package call it as `extern.name(args)`, including in `defer`.
  This requires no separate `extern` declaration. A bare call to that
  definition in its own package is an error. In any package a reference
  to the definition cannot serve directly as an Ocean function value.
  Use a function literal to wrap the call or take a C function pointer.
- **C function pointers.** `&extern.name` is the address of the C symbol, of
  the extern func type with its signature and calling convention (§6.13)—with
  any sized `buffer<T, N>` parameter of an `extern` declaration decayed to
  unsized `buffer<T>`, matching C's array-parameter decay to `T *` (§11.6)—for
  passing to C as a callback (for example a `qsort` comparator or a
  `pthread_create` start routine); it converts implicitly to `*void` and
  `*const void`. For a C variadic extern it has type `*void`. It names the same symbol
  `extern.name(...)` calls: an extern func of this package, or the package's
  `extern` declaration (§11.6), so it also gives the address of a C function. C
  may call it from any thread, including threads C created: such a call runs
  ordinary Ocean code (allocation, `defer`, `recover`), but that thread is not
  an Ocean thread, so the `threads` APIs that need the calling thread's ID
  panic there.
- It is a package-level declaration (§4.1) and shares the package namespace.
  It is **not exported to other packages** (§4.5), even when capitalized,
  unless declared `@export extern func`. Other packages may then use
  `pkg.name(args)` and `&pkg.name`, or equivalently `f(args)` and `&f`
  after `use pkg.name as f;`. The calling convention is unchanged.
- At most one result. Each parameter and the result must be a C ABI scalar:
  `bool`, a float, an integer of 8, 16, 32, 64, or 128 bits (including `varint(n)`
  and `varuint(n)` of those widths), a pointer (including `*void`), an
  `extern func` type, or an unsized buffer (`buffer<T>`, received as a C
  pointer); or a C-compatible struct (§11.6), received and returned as C passes
  it. Strings, arrays, sized buffers (and defined types over them), maps, other
  structs, enums, interfaces, and function values are rejected; pass `.data`
  buffers, non-transparent structs, or pointers instead. `bool` and integers
  narrower than 32 bits are extended as C requires.
- Each `extern func` defines a global assembler-level symbol (the declared name
  with the target's C prefix, or `@symbol("...")` verbatim). Duplicate
  `extern func` definitions and `extern`↔`extern func` signature agreement
  compare by exact **assembler-level symbol** (so on macOS `extern func foo()`
  binds `_foo`, matching `extern ... foo();` and `@symbol("_foo") extern ...`,
  while `@symbol("foo") extern func bar()` binds the distinct symbol `foo`).
  The checker also rejects symbols whose C-level name (stripping a single
  leading `_` on macOS from the assembler-level symbol) clashes with:
  - `main` and `init`, and names beginning with `oc_`, `ocean_`, or `ocean.`
    (the Ocean runtime and mangling namespace);
  - names C reserves: those beginning with `__`, or with `_` and an uppercase
    letter;
  - C functions the compiler, LLVM, or the Ocean runtime use on any target
    (such as `exit`, `_setjmp`, `memcpy`, `malloc`, `free`, `getenv`, `write`,
    and the `pthread_*` functions); and
  - C functions declared with `extern` by a standard-library package in the
    program (for example `timespec_get` when `testing` is used).

  Clashes with other C code linked into the final program are not detected by
  the compiler. Defining a symbol that another object file also defines fails
  at link time, but a function of the same name in a shared library (such as
  the C library) is silently replaced for the whole program.
- An `extern` declaration (§11.6) binding the exact same assembler-level symbol
  in a user package refers to the definition and must have an identical,
  non-variadic signature and matching normalized `@callconv`; this is how
  another package can call it through the C symbol. On ELF, an `extern`
  declaration whose `@symbol` carries an `@...` version suffix matching an
  `extern func`'s base symbol must also agree in signature and `@callconv`
  (while keeping its verbatim versioned reference at link time).
- A library that defines any `extern func` runs package initialization
  (§13.1 steps 1–3) exactly once: from a load-time constructor (default
  priority), so it has completed before the host program's `main` starts or
  before `dlopen` returns for a shared object, or earlier from the first
  `extern func` that C calls before that constructor ran (from C's own
  load-time constructors). Each `extern func` of a library checks first
  whether initialization has finished (one atomic load); package initialization
  itself may call into the library's `extern func`s (they see the globals
  initialized so far), while a call from another thread that arrives before
  initialization finishes terminates the process with a fatal error.
  Executables are unaffected: `main` runs after initialization. A panic
  that reaches the outermost Ocean frame of a C call terminates the process
  as in `main`.
- On WebAssembly each `extern func` is also exported from the module under its
  effective symbol name (its declared name, or its `@symbol("...")` name);
  `"memory"` is reserved on WebAssembly and rejected as an `extern func` export
  name.

**Libraries called from C.** When C calls into an Ocean library, there is no
Ocean `main`:

- `os.Args()` holds the host program's command line where the platform
  makes it available to a library (glibc and other Linux C libraries, macOS,
  Windows); on WebAssembly it is empty.
- `threads.Return()` called from an `extern func` running on the C program's
  main thread ends the whole process (status 0); the C caller does not resume.
- The threads runtime treats the thread that runs the load-time constructor
  (normally the C program's main thread) as the main thread.
- Each library carries a private copy of the Ocean runtime: its object's only
  global symbols are its `extern func`s, so several Ocean libraries link into
  one C program, each with its own heap, globals and threads runtime (values
  pass between them only through C). The compiler merges the program and the
  runtime as LLVM bitcode with `llvm-link` and keeps only the extern funcs
  public with `opt` (the tools beside Clang, or on `PATH`); without them, an
  ELF library has its other symbols made local with `llvm-objcopy` (or
  `objcopy`), and other targets build as before, with a note that the library
  cannot share a C program with another Ocean library.
- An `extern func` in a dynamically linked *executable* is in its dynamic
  symbol table, so shared objects loaded at run time (and `dlsym`) find it.
  Other symbols of the executable are not exported.

Idiomatically, keep behavior in ordinary Ocean functions, usable from other
packages, and make `extern func`s thin wrappers around them:

```ocean
func Behavior(x, y i32) i32 { return x + y; }        // other packages use this

extern func wrapBehavior(x, y i32) i32 { return Behavior(x, y); }
extern func double(x i32) i32 { return Behavior(x, x); }

func quadruple(x i32) i32 { return extern.double(extern.double(x)); }
```

### 11.10 Translating C headers: `ocean cgen` (informative)

`ocean cgen [-o file.oc] [-p package] [--raw] [--targets list] [-I dir] [-D name[=value]] [-U name] header...`
writes Ocean source declaring a C library's interface, meant to be checked in.
Clang is the source of truth: declarations and types come from its AST, macros
from its preprocessor, and constant values and record layouts from probe
files Clang evaluates, so no C is parsed by hand. Like `ocean build`, it
refuses to write `-o` over a named header (as a path or found in an `-I` or
`-isystem` directory), including through a hard or symbolic link.

- **Which declarations.** Those in the named headers. A header path also
  covers the other headers in its directory; a system header named with a
  directory (`SDL2/SDL.h`) covers that directory; one named without
  (`zlib.h`) covers itself. A covered header also covers the `bits/` headers
  it includes, and a covered header with no declarations of its own (glibc's
  `poll.h` is only `#include <sys/poll.h>`) covers the headers it includes;
  names reserved to the C implementation (`__x`, `_X`) in headers covered
  this way are left out. Types they use from other headers are
  translated as needed: structs used only through pointers become opaque
  handles, and other typedefs resolve to their underlying types.
- **Types.** C integer and float types map by size on each target (`long` is
  `i32` on Windows and Wasm), plain `char` as `i8`, except that a `char`
  passed or returned by value on RISC-V, where it is unsigned and
  zero-extended, is `u8`; `char *` becomes `buffer<i8>`, `void *`
  `*void`, and a pointer to a const type (`const char *`, `const void *`,
  `const T *`, or through a typedef of a const type) the read-only
  `buffer<const i8>`, `*const void`, or `*const T` (§6.4), while a const
  pointer (`char *const`) does not make its pointee const; a const global
  (`extern const int x;`) becomes `@export extern const`; function pointers
  become extern func types; arrays `buffer<T, N>`; typedefs become aliases
  (`type T = U;`; any typedef with an explicit C `aligned` attribute that
  changes alignment from its target type—stricter or looser—carries a comment
  noting its C alignment, since Ocean `@align` applies only to records and
  fields and rounds record size up to alignment; a pointer to a type whose C
  alignment differs from its Ocean target type—stricter or looser, such as an
  over-aligned or under-aligned typedef or an array whose element type has
  altered alignment—is translated as `*void` / `*const void`, and a C global
  variable whose type or array element type is under-aligned is listed in the
  trailing comment instead, so Ocean never assumes stronger alignment than C
  guarantees on under-aligned storage; for over-aligned typedef pointers
  translated as `*void` / `*const void`, callers remain responsible for passing
  storage meeting the documented C alignment). Structs and unions with natural layout get their fields: a C
  union becomes an Ocean union (§6.7.2), and an unnamed union or struct
  declared in a field becomes an anonymous `union { ... }` or `struct { ... }`
  type (§6.7.3) in place (a C11 anonymous member is named `anon1`, `anon2`,
  ...); one that must be opaque gets a named type `Outer_member` instead. Fields are placed at the
  offsets Clang gives them: where `packed` and `aligned` attributes (or
  `#pragma pack`, `_Alignas`, or an aligned typedef) move a field or give a
  field a different alignment from its Ocean type (stricter, as required by
  AArch64 Linux §11.6, or looser, as with `#pragma pack(2)` at offset 0), that
  field gets `@pack` and/or `@align(n)` (§6.7.4); a record C aligns more
  strictly than its members gets record-level `@align(n)`; and blank
  `_ buffer<u8, N>` fields (§6.7) fill any other gap and reach the C size. A
  record C aligns to more than 4096 bytes carries a comment saying so (an Ocean
  variable of it may be less aligned than C expects). C11 anonymous members
  are laid out the same way from Clang's layout of the member itself.
  Records with bitfields get their fields too: each bitfield becomes a packed
  bitfield, the bits C skips (to keep a bitfield within its type, or after
  `: 0`) become blank padding bitfields, and the record's alignment goes on
  the record (`@align(4)`) or its first field (`@pack @align(4) a u32 : 3;`). cgen checks every bitfield's
  offset against Clang's layout of the record; a record Ocean cannot lay out
  the same way, a union with bitfields, or a member record with bitfields
  becomes a struct with the C size and an `_opaque` storage field (aligned
  with `@align(n)` up to 4096), and an anonymous member with bitfields gets a
  named opaque type (`Outer_anon1`). Records with bitfields are not passed by
  value. Records with `@pack`,
  `@align(n)` and blank fields pass by value as C passes them, so functions
  taking or returning them are translated; functions passing records with
  bitfields, opaque storage, a `long double` wider than `double`, or a C
  alignment above 4096 by value are not, nor ones passing a GNU empty struct
  (`struct E {}`, size 0 in C, which Ocean has no struct for: a record holding
  one is opaque storage).
- **Constants.** Enum constants and object-like macros whose value is an
  integer, float, or string constant become immutable package variables of
  the C type (`Z_OK: const i32 = 0;`, §6.16). An enum type becomes an alias
  of its C integer type as Clang lays it out on the target (`type E = u32;`
  for an enum with no negative values, `i32`, a 64-bit type for wide values,
  or a fixed underlying type such as `u8` for `enum E : unsigned char`), and
  its constants `A: const E = 0;`; constants of an anonymous enum get their
  own C type. String constants must be adjacent plain or `u8` literals. A
  wide string literal (`L"x"`, `u"x"`, `U"x"`) becomes a constant buffer of
  its NUL-terminated code units in the target's element type
  (`W: const buffer<i32, 2> = {120, 0};` for `wchar_t` on Linux; `u16` for
  `u"x"` and Windows `wchar_t`, `u32` for `U"x"`); copy it into a variable to
  pass it to C. A `long double` constant becomes one of the target's long
  double type (below); non-literal constants are listed in the trailing
  comment.
- **Function-like macros.** A macro whose body is one call of a translated
  function becomes an exported Ocean function that makes the call, its
  parameters taking the types of the parameters they are passed to:
  `#define deflateInit(strm, level) deflateInit_((strm), (level), ZLIB_VERSION, (int)sizeof(z_stream))`
  becomes `func DeflateInit(strm Z_streamp, level i32) i32 { return extern.deflateInit_(strm, level, ZLIB_VERSION.data, sizeof(Z_stream) -> i32); }`.
  The call's arguments may be macro parameters (each used where its type is
  known), numbers, string literals and string constants (passed as `.data`),
  `NULL` (`zero(T)`), other translated constants, and casts or `sizeof` of C
  types. Such a macro that cannot be translated (it calls a variadic
  function, passes an expression, or leaves a parameter without a type) is
  listed in the trailing comment; other function-like macros are not
  translated.
- **Function pointers and globals.** A function pointer becomes an extern func
  type (§6.13), or `*void` when variadic, not expressible, or of a calling
  convention cgen skips (below). A global variable
  becomes an `@export extern` variable (§11.6), used from other packages under
  its C name (`cstdio.stdout`), and a thread-local one an `@export
  @thread_local extern` variable (on WebAssembly, where C globals cannot be
  imported §11.6, global variables are listed in the trailing comment instead).
  A macro that stands for a variable, either
  dereferencing a call of a translated pointer-returning function without
  arguments (glibc's `#define errno (*__errno_location ())`) or naming a
  translated variable (macOS's `#define stdin __stdinp`), becomes an accessor
  returning a pointer to it, named after the macro with a `_ptr` suffix:
  `func Errno_ptr() *i32 { return extern.__errno_location(); }`.
  An array C gives no size (`extern int table[];`) becomes `buffer<T, 1>`,
  with a comment: index it past 0 (raw buffers are not bounds-checked),
  or view it as `(&extern.table) -> buffer<T>`.
- **Functions.** Each linkable function becomes an `@export extern`
  declaration (§11.6), called from other packages under its C name
  (`zlib.deflate(...)`); no wrappers are generated. Ocean calls C functions
  with the target's default convention, so a function whose calling-convention
  attribute changes how C calls it on the target (`ms_abi` off Windows,
  `sysv_abi` on Windows x86-64, `vectorcall`, `preserve_most`, ...) is not
  translated unless supported via `@callconv`; one that is the target's default
  or that Clang ignores there (`stdcall` on x86-64) is. A function or global
  that C binds to another symbol with an asm label (glibc's `scanf` is
  `__isoc99_scanf`) keeps it as `@symbol("...")` (if the C assembler label is
  rejected by `@symbol`, such as a target assembler-local prefix §11.6, the
  declaration is listed in the trailing comment instead). One whose C name is an Ocean
  keyword or type name (`match`, `string`, `u64`) is declared under that name
  with `_` appended (more until it is free: `match__` when C also has
  `match_`), with a `@symbol("...")` attribute naming its C symbol
  (`@symbol("_match")` on macOS). A `va_list` becomes the type
  Clang gives it on the target, which Ocean code receives from C and passes
  on (to `vsnprintf`, say) but cannot create: `buffer<u64, 3>` on x86-64
  (except Windows), where a `va_list` parameter is a `*void`; a 32-byte
  struct passed by value on AArch64 Linux; and `*void` elsewhere. Types and constants are
  capitalized to export them (`z_stream` becomes `Z_stream`), choosing names
  that do not collide with the exported C function and variable names.
  Typedef names are chosen before struct, union, and enum tags; a tag whose
  leading underscores would be stripped keeps them when the stripped name is
  taken (`typedef struct _XOM *XOM;` gives `struct _XOM` and
  `type XOM = *_XOM;`). Such a name is unexported, so when no typedef
  aliases the tag (directly or through pointers), it is prefixed with `S`
  instead (`struct _Foo` beside `typedef int Foo;` gives `struct S_Foo`).
  `--raw` keeps C names for types and constants and declares functions and
  globals with plain `extern` (not exported). Functions and globals named by
  an Ocean keyword or a predeclared type name (`u64`, `string`, ...) are
  declared under another name with `@symbol("...")` (see Functions); a record
  field named so (or `_`) gets `_` appended, more while another field of the
  record has that name (`match` beside `match_` becomes `match__`); and
  declarations using vector types are listed in a trailing comment instead.
- **Static and inline functions** defined in a header have no symbol to
  bind, so cgen compiles each for the target: a C wrapper taking every
  argument and the result through one array of pointers is compiled by
  Clang at `-O2` (with the function inlined into it), and its instructions,
  with the constants, strings and static data they use (each local symbol
  renamed for the function), become an `asm` block (§10.13) inside an
  exported Ocean function of the C function's name that calls them as a
  local subroutine: `static inline double scale(double x)` becomes
  `func Scale(x f64) f64` in `@target(x86_64/linux) { ... }` and the like. The
  block passes only the argument array, saves the registers Ocean's `asm`
  blocks keep (AArch64 `x9`–`x15`, RISC-V `t3`–`t6`), and aligns the stack
  (with Win64's shadow space). Variadic ones, and all of them on
  WebAssembly, are listed in the trailing comment. A function-local
  `static` keeps one instance per Ocean program. Each block carries its own
  copy of the static data it uses, so functions that share writable static
  storage (`static int count;` read by one and written by another) are
  listed instead, as is a function whose code calls a static function
  Clang did not inline into it, which no block would carry. `__int128` becomes `varint(128)` (`varuint(128)` unsigned),
  `_Float16` and `__fp16` become `f16`, and `__bf16` becomes `bf16`.
  `float _Complex`, `double _Complex` and `long double _Complex` become
  `complex64`, `complex128` and `complex<T>` of the target's long double
  (§6.2.2).
  `long double` becomes the target's: `f80` on x86-64 (MinGW included),
  `f128` on AArch64 Linux, RISC-V and WebAssembly, and `f64` on Windows on
  ARM64 and Apple ARM64; `_Float128` and `__float128` become `f128`. A
  `long double` macro constant (`3.14L`) becomes a constant of that type,
  copied at its precision, and a struct holding a `long double` wider than
  `double` stays usable only through pointers.
- **Targets.** Output is for the build target unless `--targets` lists
  targets (`x86_64-linux,aarch64-macos`, `native`, `all`, or `installed`,
  every target whose C headers are available): declarations that
  are the same everywhere are written once, and the rest go in target blocks
  (§4.8). Generated names are the same on every target: a name that collides
  on any target (with a C function, global, or typedef there) is renamed on
  all of them. Each target needs its C headers: the host's own, the managed
  target (`ocean target <name>`), `OCEAN_SYSROOT`, or a system cross
  toolchain. Only C headers are needed (a sysroot with just libc headers
  works). cgen refuses a target whose `<stdlib.h>` is not found, or is found
  only in the host's include directories, instead of letting Clang fall back
  to the host's headers. `OCEAN_SYSROOT` applies to every target and is
  checked the same way (`OCEAN_SYSROOT=/` gives the host's headers). On a
  Debian multiarch host, `libc6-dev:<arch>` provides a target's headers;
  Debian's `libc6-dev-<arch>-cross` headers under `/usr/<arch>-linux-gnu`
  are found beside `gcc-<arch>-linux-gnu`, or with
  `OCEAN_SYSROOT=/usr/<arch>-linux-gnu`, which the refusal suggests.

## 12. Memory and ownership

Ocean has no garbage collector and no reference counting; ownership is static.

- **Owned values**: arrays, dynamic arrays, strings, maps, interfaces (`any`,
  method interfaces, and type-list interfaces/unions, whose values are boxed,
  §6.11, §7.3), function values
  (their environments, §11.8), and any struct, enum payload, fixed buffer, or
  collection containing them. Assignment, initialization, argument passing,
  return, collection insertion, and boxing copy owned values **deeply**; the
  copy is independent of the source. Exceptions: a function value kept local to
  its creating function shares that function's variables (§11.8), and a fixed
  buffer (`buffer<T, N>`) borrowed by a sized-buffer parameter (§6.8) or passed
  directly as a C variadic argument (§11.6) is passed by address without copying
  or callee cleanup (boxed, spread, call-scoped, and defer-registration
  temporaries for fixed-buffer arguments are independent deep copies released
  when the call or deferred call finishes, §6.8, §11.3, §11.6).
- **Scope exit** (including early `return`, `break`, `continue`, and panic)
  releases owned values held by locals, parameters (excluding borrowed
  `buffer<T, N>` parameters, which remain owned by the caller), named results,
  and temporaries. Returned values are copied before the callee's cleanup. (Locals
  in blocks exited via `goto` are released at function exit or when
  overwritten. In a function containing `defer`, the locals deferred calls may
  still reach are released at function exit, §11.8.)
- **Pointers and unsized buffers are non-owning**: copying copies the address;
  scope exit never frees a pointee. Memory from `new` must be released with
  `free(p)` or it leaks. Calling `free(&local)` or `free(&global)` is a compile
  error. `free(p)` leaves the pointer value intact and invalidates all aliases
  to that allocation. The compiler does not track freed raw pointers.
- Accessing a released allocation or releasing the same allocation twice is
  undefined behavior. The programmer is responsible for avoiding both.
- Runtime `buffer<T, n>` allocations and unsized buffer literals (typed
  `buffer<T>{…}` / `buffer<const T>{…}` or untyped `{…}` with an unsized-buffer
  destination) evaluated inside a function body (including function literals,
  but excluding expressions evaluated directly in enum fixed-variant payloads,
  §6.10) are **block-scoped** stack views: elements of `buffer<T, n>` are
  zero-initialized (§6.8, §7.6), and the backing storage together with any owned
  elements it holds is released on block exit (or at function exit in a function
  containing `defer`; repeated evaluations in a loop do not invalidate earlier
  live views in the same block, and reassigning a runtime-sized buffer variable
  rebinds its view without releasing earlier block-scoped storage until block
  exit). An unsized buffer literal (typed `buffer<T>{…}` / `buffer<const T>{…}`
  or untyped `{…}` with an unsized-buffer destination) evaluated directly during
  package-level global initialization allocates process-lifetime storage, and
  any owned elements it holds live for the whole process (§13.2; unsized buffer
  literals and bodyless `buffer<T, n>` allocations evaluated directly in enum
  fixed-variant payloads—even for enums declared inside a function body—as well
  as bodyless `buffer<T, n>` allocations evaluated directly outside a function
  body, are rejected, §6.10). Returning a
  stack buffer (`buffer<T, N>`, `buffer<T, n>`, or an unsized buffer
  literal—typed `buffer<T>{…}` / `buffer<const T>{…}` or untyped `{…}` with an
  unsized-buffer destination—evaluated inside a function body) as an
  unsized buffer view (not returning a fixed `buffer<T, N>` by value copy) or
  assigning its view to an outer-scope local or a package-level global warns;
  returning a heap buffer,
  casting to `*T`, or returning `&buf` (`*buffer<T, N>` for a fixed buffer or
  `*buffer<T>` for an unsized buffer; `&` on a runtime-sized buffer is rejected,
  §9.9) does not warn.
- Variables captured by closures are released at the end of their block, or
  when their function returns if it contains `defer` (§11.8). An escaping closure's environment is released with the value that
  holds it: at scope exit, on reassignment, with its containing struct,
  collection or box, when its thread finishes, or by `free(p)` for a heap
  closure from `new(F)`.
- Global owned values live for the whole process.
- `free(x)` requires writable storage for a dynamic array or string and clears
  that storage after releasing its value.
- Mutating an array parameter affects only the callee's copy; use `*[]T`/`&a`
  for shared mutation. Assigning through `*array<T>` replaces the owned storage.

---

## 13. Program execution

### 13.1 Startup

1. Every package-level variable is set to its zero value.
2. Packages are initialized in dependency order: an imported package before its
   importers (each package once).
3. Within a package, files are processed in filename order, and each file's
   global initializers run in declaration order.
4. `main` is called.

### 13.2 Global initializers

A global referenced before its initializer runs observes its zero value (e.g.
`a := b * 2; b: int = 21;` leaves `a == 0`). Prefer explicit types for
forward-referenced globals. Runtime-sized buffer globals and bodyless
`buffer<T, n>` allocations evaluated directly outside a function body
(including package-level global initializers and enum fixed-variant payloads,
even for enums declared inside a function body, §3.4, §6.10) are rejected;
an unsized buffer literal (typed `buffer<T>{…}` / `buffer<const T>{…}` or
untyped `{…}` with an unsized-buffer destination) evaluated directly during
package-level global initialization allocates process-lifetime storage (§6.8,
§12), while one evaluated directly in an enum fixed-variant payload is rejected
(§6.10).

### 13.3 Termination

- Returning from `main` exits with its result (or 0) after waiting for worker
  threads (standard-library `threads`).
- An unrecovered panic or a fatal runtime error exits with status 1.
- Traps terminate abnormally (signal), with no Ocean diagnostic. On `wasm32`,
  fatal exits and `recover()` also trap (there is no `setjmp`/`longjmp`).

### 13.4 Runtime errors

| Condition | Behavior |
|---|---|
| Array/dynamic array/string index out of range; invalid slice bounds; `remove`/`pop` on invalid index/empty | fatal error, e.g. `Array index out of bounds: index I, length N`, with source location and call trace; exit 1 (not recoverable) |
| `.data` literal longer than a runtime-sized, `array<T>`, or `[]T` destination | fatal error `Array data literal too large: literal length L exceeds array length N` + location + trace; exit 1 |
| Calling an uninitialized function value or a zero-valued (`0x0`) `extern func` | `Panic: call of an uninitialized function`; recoverable |
| `panic`, `return panic`, `unwrap` failure, wrong-variant enum extraction call `e.V()` (§6.10) | `Panic: <message>` + location + call trace; recoverable |
| Missing map key on single-value read | `Panic: map key does not exist`; recoverable |
| Using a closed mutex or wait group, including a waiter woken by closing it | `Panic: synchronization object is closed`; recoverable |
| Method call on null interface | `Panic: method call on null interface`; recoverable |
| Integer division or remainder by zero | `Panic: ...`; recoverable |
| Negative shift count | `Panic: ...`; recoverable |
| Failed single-value type assertion; legacy enum extraction `e.(E.V)` of the wrong variant (deprecated, §6.10); narrowing interface cast failure; `.data` copy from an undersized non-literal sized buffer (§10.3); positive-length buffer-to-array cast (§7.5) or `.data` copy (§10.3) from address `0x0` | **trap** (abnormal termination) |
| Unchecked buffer access out of bounds, invalid pointer dereference, writing into a string's storage through `string.data` (not the isolated `extern`-argument copy, §11.6), C FFI misuse | undefined behavior |
| Runtime violation of homogeneous-array or interface conformance | trap/abort |

Diagnostic format (stderr): a header line, `  --> file:line:col`, the source line
with a caret, then `Call trace (most recent call first):` with `  at <function>
(file:line:col)` entries up to `main`. Source excerpts are embedded in the
executable. File paths are relative to the compiler's working directory.

---

## 14. Testing

- Test files end in `_test.oc`. They are compiled only by `ocean test` (executed)
  and `ocean check` / `build --check` / the language server (checked only), and
  only for the selected package (never for dependencies).
- A test file with the same package name joins the package (sees private
  declarations). A test file with package `<name>_test` forms an external test
  package that must import the package under test and sees only exports.
- Test functions: top-level functions in `_test.oc` files marked with `@test`
  (any valid function name except `init` and `main`), taking exactly one
  `*testing.T` parameter (the canonical standard-library `testing.T` type,
  aliases permitted), with no results, type parameters, receiver, or variadics.
  The test runner invokes `@test` functions regardless of capitalization
  (lowercase `@test` functions are supported; `@private` on `@test` is a
  compile error). Using `@test` outside a `_test.oc` file, on an `extern func`,
  or on a function with any other signature is a compile error. `testing` is a
  standard-library package.

---

## 15. Compilation targets and tools (informative)

- `ocean build [--check|--emit-llvm|--static|-s] [-ldflags flags] [-clangflags flags] [-o out] [--header|-h out.h] [location]`,
  `ocean run [--static|-s] [-ldflags flags] [-clangflags flags] [location] [args…] [-- literal args]`,
  `ocean check [--all-targets] [location]`, `ocean check --lsp`,
  `ocean test [locations…] [--json] [--outfile|-o path] [--jsonfile path] [--include-passed|-v] [--timeout dur] [-t n] [--single-threaded] [--notty]`,
  `ocean cgen [options] header...` (§11.10),
  `ocean mod init [name]`, `ocean fetch [<url>[@version]]`,
  `ocean clean --cache`, `ocean fix [locations…]`, `ocean migrate <version> [locations…]`, `ocean -v|--version`,
  `ocean target --list`, `ocean target --sets`,
  `ocean target [--force | --remove] [--<set>...] [<target>...]`.
  `-ldflags "-X importpath.name=value"` replaces a package-level initializer.
  Declare the target explicitly as `string` or initialize it with a string
  literal. When replaced, the original initializer is skipped.
  `-ldflags "-lname -Ldir"` (also `-l name`, `-L dir`) adds C libraries and
  library search directories to the final link of an executable, after the
  modules' `link` inputs (§4.2).
  `-clangflags "flags"` (also `--clangflags`) passes allowed optimization and
  code-generation flags to Clang during native compilation and linking
  (`-O0`–`-O3`/`-Os`/`-Oz`/`-Ofast`, `-march=`/`-mcpu=`/`-mtune=`/`-mfpu=`/`-mfloat-abi=`/`-m<feature>`,
  `-flto[=thin|full]`, `-ffp-contract=`, `-ffast-math`, `-f[no-]vectorize`,
  `-f[no-]slp-vectorize`, `-f[no-]unroll-loops`, `-f[no-]omit-frame-pointer`,
  `-f[no-]strict-aliasing`, `-f[no-]PIC`/`-f[no-]PIE`, and `-g[0-3]`).
- `ocean build --header out.h` (also `-h out.h`, `--header=out.h`) also writes
  a C header declaring the `extern func`s (§11.9) of the program's
  non-standard packages, with `<stdint.h>` and `<stdbool.h>` types (and
  `__int128` and `unsigned __int128` for 128-bit integers), `extern "C"`
  for C++, and a definition of each C-compatible struct or union they pass by
  value or through a pointer. Pointers to types C cannot spell are `void *`.
  A struct keeps its Ocean layout (§6.7.4): `@pack` and `@align(n)` become
  GCC/Clang record or member attributes (`__attribute__((packed))`,
  `__attribute__((aligned(n)))`, both for `@pack @align(n)`). An
  `@abi("vector")` struct is emitted as a
  `typedef T Name __attribute__((vector_size(S)));` (adding `, aligned(n)` when
  explicit record `@align(n)` exceeds Clang's default vector alignment on the
  target; because C/C++ typedefs share the ordinary identifier namespace with
  functions, `<stdint.h>`/`<stdbool.h>` macros and typedefs, predefined
  compiler macros (such as `linux` or `unix`), and C++ record tags, a vector
  typedef name that collides with any of those—including a C/C++ keyword, an
  emitted `extern func`, another typedef, a struct/union tag such as
  `ocean_anon*`, or a standard-header or predefined compiler macro/typedef—is
  disambiguated with its package prefix `pkg_Name` or a `_type` suffix,
  appending `_2`, `_3`, ... until unique), and an `@abi("transparent")` struct
  is emitted as its single inner field's C type (if unwrapping reaches the same
  `@abi("transparent")` struct recursively through a pointer, unsized buffer,
  or `extern func` parameter/result **without an intervening tagged record**—so
  the cycle is purely pointer-sized—the recursive occurrence is emitted as
  `const void *` for `*const` / `buffer<const ...>` or `void *` otherwise; if
  an intervening tagged record is present, emitting its tagged C record type
  already breaks the cycle with its exact by-value C ABI, except that a pointer
  to a sized `buffer<E, N>` (or a defined type over one) whose element type `E`
  is still incomplete inside that record definition falls back to `const void *`
  / `void *` because C forbids pointers to arrays of incomplete element types). Blank fields are
  padding to the calling convention (§11.6), but C has no unnamed members, so
  the header writes none for bytes C pads by itself (the next field's
  alignment, or tail padding to the struct's), and otherwise padding members
  named `_ocean_padN` of a type the target passes as padding: bytes, or on
  x86-64 float types inside an eightbyte of floats (raising the first member's
  alignment when a blank field set the struct's, and emitting record-level
  `__attribute__((aligned(n)))` for record-level `@align(n)`). When no such
  member is passed as Ocean passes the struct (on RISC-V a padding member is
  a field of its own; on x86-64 an eightbyte of padding alone takes no
  register), the struct keeps byte padding for use through pointers, and an
  `extern func` taking or returning it by value is left out with a comment
  saying why (likewise, any `extern func` or `extern func` pointer type using
  a non-`"c"` `@callconv` emits the matching Clang calling-convention attribute
  or is left out with a comment). Names become C
  identifiers: a non-ASCII byte becomes `_`, a field named with a C or C++
  keyword (including C23's and C++'s alternative operator names such as
  `and` and `not`), an emitted typedef, or a `<stdint.h>`/`<stdbool.h>` or
  predefined compiler macro/typedef gets `_` appended (repeating `_` until it
  no longer collides with any keyword, macro, or emitted typedef), and a
  parameter named with any of those is left unnamed. A field or parameter whose C name repeats an earlier
  one in the same struct or parameter list gets `_2`, `_3`, ... appended
  (rechecking against emitted typedefs and macros; `class` and `class_` become
  `class_` and `class__2`). The keywords include C's
  reserved spellings (`_Bool`, `_Atomic`, ...) and GNU's (`__int128`, ...).
  A function whose name C cannot spell (`double`, a `<stdint.h>`/`<stdbool.h>`
  or predefined compiler macro/typedef, or one with non-ASCII letters), that
  uses `@symbol("...")`, or whose C identifier collides with another emitted
  `extern func` (such as two packages defining the same Ocean name with
  distinct `@symbol`s) is declared under a unique valid C identifier (prefixed
  with its package name `pkg_name` or suffixed `_`, `_2`, `_3`, ... when
  disambiguating) with an assembler label naming its exact symbol
  (`__asm__("double")`, `"_double"` on macOS). A struct or union is tagged with
  its Ocean name, prefixed with its package name (`pkg_Name`) when another
  package's record already took it; if the resulting tag collides with a
  keyword, a `<stdint.h>`/`<stdbool.h>` or predefined compiler macro/typedef,
  or another emitted tag, `_` (or `_2`, `_3`, ...) is appended until it is
  unique and non-colliding; the built package names its structs first. An
  anonymous struct is defined in place as a field's type (unless referenced
  recursively, e.g. through an `@abi("transparent")` wrapper, in which case it
  uses its `ocean_anon*` tag everywhere including in field position), and
  tagged `ocean_anon` (`ocean_anon_2`, ...) elsewhere, such as in a parameter,
  where C++ allows no definition and two C spellings of it would be different
  types.
- `ocean check --all-targets` runs the checker and IR generation (but not
  Clang, so no target toolchains are needed) for the package and its tests once
  per supported target (skipping targets where all files of the package are
  excluded by `@target`), selecting each target's `@target` files,
  declarations, and blocks (§4.8), and prints `ok` or `FAIL` with diagnostics
  per target.
- `ocean fetch` downloads declared external dependencies into the module cache
  and updates `ocean.mod` and `ocean.sum` (§4.3).
- `ocean fix` rewrites removed postfix type syntax to prefix syntax in place
  (§3.3).
- `ocean migrate <version> [locations…]` migrates source files in place for
  breaking language changes introduced in `<version>` (when migrations are
  registered for that version).
- By default, compilation targets the host platform. Setting both `OCOS` and
  `OCARCH` selects an explicit target for `build` and `check`: Linux supports
  `x86_64`, `aarch64`, and `riscv64`; macOS and Windows support `x86_64` and
  `aarch64`; and `OCOS=js OCARCH=wasm` targets `wasm32-unknown-unknown`.
  Executing code via `run` or `test` is restricted to the host target.
- `ocean target` manages cross-compilation toolchains (`--list`, `--sets`,
  `--force`, `--remove`, and target-set flags such as `--all`, `--native`,
  `--linux`, `--macos`, `--windows`, `--x86_64`, `--aarch64`, `--riscv64`).
  `OCEAN_TARGET_DIR` overrides the default per-user storage location, and
  `OCEAN_MACOS_SDK` selects an external macOS SDK.
- Running `build --emit-llvm` with an explicit target (`OCOS` and `OCARCH` set)
  emits only the program's LLVM IR, without needing a target runtime. Producing
  or checking a full binary requires Clang, a compatible linker, and the target's
  headers and libraries. `OCEAN_CLANG` overrides the Clang executable, and
  `OCEAN_SYSROOT` specifies an optional native target sysroot.
- Additional environment variables: `OCEAN_SRC` (standard library root),
  `OCEAN_MOD_CACHE`, `OCEAN_BUILD_CACHE` (path or `off`), `OCEAN_OPT` (Clang
  optimization level, default `1`), `PKG_CONFIG_LIBDIR` (for cross-target
  `pkg-config`), `NO_COLOR`, and `CLICOLOR_FORCE`.

---

## 16. Implementation notes relevant to compatibility (informative)

- Struct layout follows the target C ABI (natural alignment and padding); value
  parameters are the first fields. `sizeof([]int)` (dynamic array) is the size
  of its header reference (8 on 64-bit targets, 4 on `wasm32`).
- `int` is 64-bit on every target, including Wasm (where pointers are 32-bit).
- Parameterized integers lower to LLVM `iN`. Very large widths can take
  substantial compile time and memory, and native code generation for them
  depends on the installed LLVM target.
