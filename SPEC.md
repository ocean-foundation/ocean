# The Ocean Programming Language — Specification

This document specifies the Ocean language as implemented by `ocean`, the
self-hosted compiler in `ocean-foundation/ocean`. It is written so that an
independent implementation can reproduce the same accepted programs, the same
rejected programs (in kind, not necessarily in diagnostic wording), and the same
observable runtime behavior.

**Authority.** Where this document and other prose (README, the
website, the editor skill) disagree, this document has final
authority of the official intended behavior of the Ocean language.
Ideally, this document should reflect the actualy behavior of the
`ocean` compiler.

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
type      union     varint    varuint
```

`varint` and `varuint` begin the parameterized integer types `varint(n)` and
`varuint(n)` (§6.2.1) and must always be followed by `(width)`.

**Not keywords** (they are ordinary identifiers that have special meaning only
in certain positions): `true`, `false`, `sizeof`, `zero`, `make`, `new`, `len`,
`free`, `delete`, `recover`, `forward`, `map`, `buffer`, `array`,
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
- Float literals default to `float` (binary64). When a context expects
  `f32`, the literal is rounded directly to binary32 (§7.4); when it expects
  `f16` or `bf16`, it is rounded to binary64 and then to the 16-bit format;
  when it expects `f80` or `f128`, it is rounded once, from its exact decimal
  (or binary) value, to that format, so `x: f128 = 0.1` is the binary128
  nearest to 0.1, not binary64's 0.1 widened.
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
                              | EnumDecl | InterfaceDecl )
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
BufferSize  = AdditiveExpr .                    (* operands with + - * / % only; parenthesize others *)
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
- **Angle-bracket closing.** When closing type arguments, `>>` splits into two
  `>`, `>=` into `>` and `=`, and `>>=` into `>`, `>`, and `=`.
- **Casts** (`->`) accept, without parentheses, a single-token type (`int`,
  `MyType`, `any`), `varint(n)`/`varuint(n)`, `buffer<…>`, or a
  bracket-prefixed array type (`x->[n]int`);
  a following `*` is multiplication. Every other target must be parenthesized:
  `x->(*int)`, `x->(pkg.T)`, `x->(Box<int>)`.

### 3.4 Expressions

Operator precedence, highest first. All binary operators are left-associative;
ternary and assignment are right-associative.

| Level | Operators | Notes |
|---|---|---|
| Postfix | `x.f` `x.(T)` `x[i]` `x[a:b]` `f(args)` `f<T>` `T{…}` `x->T` `x++` `x--` | applied left to right |
| Unary (prefix) | `-x` `!x` `~x` `*x` `&x` `++x` `--x` | |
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
Primary     = Operand { Postfix } .
Operand     = literal | identifier | '_' | 'any' | 'null'
            | '(' Expr ')'
            | 'extern' '.' identifier
            | FuncLit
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
            | '.' '(' Type [ CompositeBody ] ')'      (* assertion / extraction *)
            | '.' '(' 'type' ')'                      (* only in a type-switch header *)
            | '[' Expr ']' | '[' [ Expr ] ':' [ Expr ] ']'
            | TypeArgs                                (* see disambiguation *)
            | '(' [ Arg { ',' Arg } [ ',' ] ] ')'
            | CompositeBody                           (* only after a name, a.b, or x<…> *)
            | '->' CastTarget | '++' | '--' .
Arg         = AssignExpr [ '...' ] .                  (* only the last argument may be spread *)
CompositeBody = '{' [ Entry { ',' Entry } [ ',' ] ] '}' .
Entry       = AssignExpr [ ':' AssignExpr ] .        (* all keyed or all positional *)
FuncLit     = 'func' Params [ Results ] Block .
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
array of `n` zero-valued elements (`n` evaluated once); `[]T` without a body is
an error except as a `sizeof` operand, and `[...]T` without a body is always an
error. Likewise a bodyless
`buffer<T, n>` expression inside a function body (§13.2) allocates a block-scoped
runtime-sized buffer view of `n` zero-initialized elements—always yielding
runtime-sized buffer type even when `n` is a constant `N` (write
`buffer<T, N>{…}` for a fixed-size `buffer<T, N>` value, §6.8; bodyless
`buffer<T, n>` allocations are rejected outside a function body, §13.2)—and
`buffer<T>{…}` / `buffer<const T>{…}` / `buffer<T, N>{…}` are buffer literals. In `buffer<…>` only a buffer whose size
argument is present or that has a literal body is treated as a type in
expression position; a variable named `buffer` remains an ordinary value
(`buffer[1]`).

**`sizeof`.** `sizeof(T)` takes a type and `sizeof(expr)` takes a value
expression. A bodyless operand that would otherwise be an allocation expression
(a bracket-prefixed array type such as `[n]T`, or `buffer<T, n>`) resolves as a
type (so `sizeof(buffer<int, 4>)` is `4*sizeof(int)`, and
`sizeof(buffer<int, 0>)` is the compile-time error for a constant
`buffer<T, 0>`, §8). An identifier, qualified identifier, instantiation, or
`*X` operand is a type only when it names a type; otherwise it is a value
expression (`sizeof(x)`, `sizeof(*p)`). Length expressions inside a `sizeof`
operand are never evaluated.

**`zero`, `new`, `make`.** `zero(T)` is always builtin syntax. `new(T)` is
builtin when the parenthesized content is a type. `make(T)` is builtin when `T`
begins with `[` or `map`. A variable named `zero` is still allowed elsewhere.

**Comma and simultaneous assignment.** In an expression list `a, b = x, y`, the
parser rewrites `targets , … = values , …` into a single simultaneous
assignment when every item before `=` is an identifier, `_`, index, member,
unary, or instantiation expression.

### 3.5 Statements

```
Statement  = Block | VarDecl ';' | SimpleStmt ';' | IfStmt | ForStmt | SwitchStmt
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
  | `@export`, `@private` | Top-level decls, methods, `extern`, `extern func`, named struct fields (both rejected on union/anonymous fields), enum variants | §4.5 |
  | `@target(selectors)` | `package`, top-level decls, imports, `{ ... }` blocks | §4.1, §4.8 |
  | `@callconv("...")` | `extern`, `extern func` decls and types | §6.13, §11.6, §11.9 |
  | `@symbol("...")` | `extern`, `extern func` | §11.6, §11.9 |
  | `@thread_local` | `extern` global variables | §11.6 |
  | `@inline("always" \| "never")` | Functions, methods, `extern func` | §11.1 |
  | `@deprecated`, `@deprecated("msg")` | Top-level decls, methods, `extern`, `extern func`, named record fields, enum variants | §3.6 |
  | `@test` | Top-level functions in `_test.oc` files | §14 |

- **`@deprecated` / `@deprecated("msg")`.** Marks a declaration, method, named
  record field, or enum variant as deprecated (rejected on anonymous-record
  fields, whose types are structurally interned). The optional argument must be
  a string literal. Every resolved source reference or callsite to a deprecated
  symbol—calls, type references, variable/constant reads or writes, address-of,
  aliases, type assertions, field accesses, keyed or positional composite
  literals, method calls, and `match`/extraction patterns—emits one standard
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

- The import name defaults to the imported package's declared name; when the
  imported directory is itself a module root, the default is the last segment of
  the import path.
- `import h "path"` / `import "path" as h` binds the name `h`.
- `import . "path"` makes the package's **exported** names usable unqualified in
  this file. If two dot imports provide the same name it is an error ("ambiguous").
  Names declared in the current package take precedence over dot-imported names.
- `import _ "path"` loads the package (it is initialized) without binding a name.
- Duplicate import names in one file are errors; an import name equal to a
  package-level declaration name is an error.
- A qualified reference is `name.Member` (expression) or `name.Type` (type). A
  local variable with the same name as an import shadows the import.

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
  methods, `extern` declarations, `extern func` definitions, enum variants, and
  named struct fields. Both `@export` and `@private` are rejected on **union
  fields** (whose overlapping members share storage) and on **anonymous-record
  fields** (keeping anonymous structural identity and C mirror matching
  package-independent).
  Both are rejected on local variables, local type declarations, parameters,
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
  `pkg.name` (not through a dot import, §4.4), whatever its capitalization.
  Otherwise it is called/accessed only as `extern.name` within its own package
  (and through its C symbol from C or other `extern` declarations).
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
- **Private enum variants.** External packages cannot construct (`E.V`),
  compare (`e == E.V`), extract (`e.(E.V)`), or match (`E.V =>`) a `@private`
  variant. An external `match` (§10.9) on an enum with any `@private` variant
  is non-exhaustive without a default arm (`E =>`) and emits the standard
  non-exhaustive `match` warning. `zero(E)` still yields variant 0 even if
  variant 0 is `@private`.
- Referencing an unexported or nonexistent member is a compile error.
- The built-in `Result` and `Optional` types and all their variants and methods
  are accessible everywhere regardless of capitalization.

### 4.6 Program kinds

- If the root package is named `main`, the build is an **executable**; the
  package must declare `func main()` or `func main() int` (any other result type
  is rejected). A `main` function in an imported package is an ordinary function.
- Any other root package builds a **library** object; it cannot be `run`.
  A library's C entry points are its `extern func` definitions (§11.9).

### 4.7 Built-in names and shadowing

The universe scope contains `Result` and `Optional` (§6.12). A package that
declares its own top-level `Result` or `Optional` (type, struct, enum,
interface, or function) shadows the built-in for that package only.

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

Scopes nest: universe → package → file (imports, externs) → function →
blocks. A block is introduced by `{…}`, and also implicitly by `if`, `for`,
`switch`, `match`, each `case`/match arm, and each function body.

- Within one scope, two declarations with the same name are an error
  ("duplicate declaration"). An inner scope may shadow outer names.
- `_` declares nothing.
- **Order within a block.** Structs, type declarations, enums, and
  interfaces declared in a block are visible throughout that block (they are
  pre-declared). Variables are visible only after their declaration.
- **Package scope.** All top-level names are visible throughout the package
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
  nullable type (`Optional<T>`, interface, `any`, or union).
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
- Arithmetic on `f16` and `bf16` is done in `f32` and each result is rounded
  back to the operand type (correctly rounded, as `f32` holds every exact
  sum, difference, product and quotient of 16-bit values before rounding);
  comparisons compare the exact values.
- Mixing float types in an operation gives the wider type (`f16` with `f32`
  is `f32`, `float` with `f80` is `f80`, `f80` with `f128` is `f128`); `f16`
  with `bf16` gives `f32`, which holds both exactly. An untyped float literal
  beside an `f80` or `f128` operand takes that type (keeping its precision),
  while beside a narrower float it is a `float`.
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
- `sizeof([N]T) = 8 + N*sizeof(T)` plus alignment; the header is included.
  A runtime-sized array `[n]T` (and a runtime-sized `buffer<T, n>`, §6.8) has
  pointer-sized reference storage (so `sizeof([n]T)` and `sizeof(buffer<T, n>)`
  equal `sizeof(*void)`, and `sizeof([N][n]T)` is the 8-byte header plus `N`
  pointer-sized references; length expressions in `sizeof` are not evaluated).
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
  `buffer<const T>`, including via a buffer-to-buffer cast, ternary, or
  bare `return;` with a named result) emits a compiler **warning** (returning a
  fixed `buffer<T, N>` by value copies its `N` elements and does not warn);
  assigning a stack buffer view to an outer-scope local or a package-level
  global also warns. Returning a
  heap-allocated buffer, a stack buffer cast to `*T` (`return buf -> (*T);`), or
  its address (`return &buf;` of type `*buffer<T, N>` for a fixed buffer or
  `*buffer<T>` for an unsized buffer; `&` on a runtime-sized buffer is rejected,
  §9.9) does **not** warn.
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
  mixed concrete types. They take no arguments and also work through `*map[K]V`.
- `&m[k]` is an error.
- Keys use Ocean equality (§9.3): strings and aggregates by content, pointers by
  address, boxed numbers numerically (so `1` and `1.0` are the same key in a
  `map[any]V`); `+0.0 == -0.0`; NaN never matches.
- Interface key/value types always permit mixed concrete types; there is no
  `mixed` modifier for maps.
- Map types are invariant: `map[K]V` is assignable only to the identical map type.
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
  - Generic enums infer type arguments from context when a matching enum type is
    expected (e.g., `return Result.value(42);`); otherwise explicit type
    arguments are required (`Result<int>.value(42)`).
  - A tuple or record variant used without construction is an error, except as a
    comparison selector or pattern.
- **Selector comparison:** `e == E.V` / `e != E.V` tests only the tag. Comparing
  two enum *values* compares tag and payload. Comparing different enum types, or
  different specializations, is an error.
- **Extraction** `e.(E.V)` produces a non-addressable extracted value copy
  (so payload fields of an inline extraction `e.(E.V).f` are non-addressable
  rvalues; store the extracted record in an addressable local `r := e.(E.V)`
  when addressable storage is required):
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
  generic receivers `func (r Result<T>) m() T`. A method name must not equal a
  variant name or any record payload field name. Enum methods are called on
  values; `E.m(v)` is not valid.
- `zero(E)` and an uninitialized enum variable hold variant 0 with a zero payload.
- Enum type switches are rejected; use `match` (§10.9).

### 6.11 Interfaces

```
InterfaceDecl = 'interface' identifier [ TypeParams ] '{' InterfaceBody '}' .
InterfaceBody = { MethodSpec } | Constraint [ ';' ] .
MethodSpec    = [ 'func' ] identifier [ TypeParams ] Params [ Results | Type ] ';' .
```

An interface body contains **either** method signatures **or** exactly one
type list; mixing them is an error.

- Method signatures have an implied receiver. Parameter names are optional
  (but named/unnamed may not be mixed). Methods may have constrained type
  parameters. Duplicate method names are errors.
- `any` ≡ `interface{}`.
- **Method satisfaction:** a type `S` (struct, enum, or defined type) or `*S`
  satisfies a method interface if, for every required method, `S` declares a
  method with the same name, the same number of type parameters with equivalent
  constraints, the same number of parameters and results, the same variadic
  flag, and identical parameter/result types (names ignored). A method with a
  **pointer receiver** is satisfied only by a `*S` value; value-receiver methods
  are satisfied by both `S` and `*S`. A package-private method (by
  capitalization or `@private`, §4.5) satisfies an interface method only when
  the satisfaction check (implicit conversion, `->` cast, generic constraint
  satisfaction checked against the instantiating package §7.3, runtime `x.(I)`
  assertion, or type switch) occurs inside the method's declaring package;
  runtime method tables carry method visibility so cross-package checks cannot
  invoke private methods (if an implicit interface-to-interface assignment such
  as `i: p.I = anyVal` or a narrowing `->` cast fails this visibility check at
  runtime on a non-null value, it traps, §7.5).
- A type-list interface is satisfied by any type in its list (§7.3). A
  single-term type list naming another interface embeds it (methods are
  inherited); union terms contribute no methods.
- Interface values (including `any`) are **boxed**: they hold a concrete value
  and its dynamic type. Their zero value is `null`. Calling a method on a null
  interface panics ("method call on null interface").
- Method calls on interface values dispatch to the concrete receiver.
- Uninstantiated generic interfaces cannot be satisfied as value types
  (instantiated generic interfaces such as `Reader<int>` can).

### 6.12 Built-in `Result<T>` and `Optional<T>`

Both are available in every package without imports and behave exactly as if
declared as follows (with public lowercase variants/methods):

```ocean
enum Result<T> { value(T), error(string) }
func (r Result<T>) hasError() bool        // tag == error
func (r Result<T>) error() string         // error string; else return panic "Result.error() called on a value result"
func (r Result<T>) unwrap() T             // value; else return panic <error string>
func (r Result<T>) unwrapOrElse(fallback T) T   // value; else fallback (fallback always evaluated)
func (r Result<T>) unwrapOrZero() T       // value; else zero(T)

enum Optional<T> { none, value(T) }
func (o Optional<T>) hasValue() bool
func (o Optional<T>) unwrap() T           // value; else return panic "Optional.unwrap() called on none"
```

- For `Optional<T>`: `null` is assignable and converts to `none`; `o == null`
  tests for `none`; zero value is `none` (tag 0). `Optional<T>.value(null)` is a
  present value.
- `unwrap` uses `return panic` (§11.5), so the panic location is the caller's call site.
- The `error()` method intentionally shares its name with the `error` variant.

### 6.13 Function types

Function types begin with `func`, followed by the parameter list and optional
results. Write `func(P1, P2) R` for one result, `func(P) (R1, R2)` for multiple
results, or `func()` for no parameters or results. Parameter names are permitted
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
- Generic functions must be specialized (`f<int>`) before use as values.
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
  operations but a distinct identity. It is not assignable to/from `T` or other
  definitions; convert explicitly with `->`. Methods are not inherited from `T`.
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
TypeParams    = '<' TypeParamList '>' .
TypeParamList = TypeParamGroup { ',' TypeParamGroup } .
TypeParamGroup = identifier { ',' identifier } [ Constraint ] .
```

- Functions, methods, structs, enums, and interfaces may declare type parameters.
  Square brackets are not accepted for enums; for functions/structs/interfaces
  the parser accepts `[` as a start token but the canonical form is `<…>`.
- An omitted constraint means `any`; in a group like `<T, U any>` the constraint
  applies to all names in the group; `<T, U>` gives both `any`.
- **Explicit type arguments are required** for generic function calls
  (`f<int>(x)`), generic method calls (`b.pair<bool>(true)`), struct literals
  (`Box<int>{…}`), and enum construction (except that generic enum construction
  infers type arguments from a matching expected enum type, §6.10). There is no
  other type-argument inference.
- **Receiver type parameters**: in `func (b *Box<T>) m()`, `T` is a fresh name
  bound positionally to the receiver's type arguments, inheriting the struct's
  constraint. Receiver arguments must be fresh identifiers (not existing type
  names); their count must equal the struct's type-parameter count; method type
  parameters must use different names.
- Each distinct list of concrete type arguments produces a separate
  specialization (monomorphization).
- Generic bodies are checked once, universally: every operation must be valid
  for every type the constraint admits (§9.2). `==`/`!=` are always available.
  Explicit casts to fixed buffers (§7.5) are selected once in the generic body
  using the declared static types.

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

### 7.2 Assignability (implicit conversion)

A value of type `A` is assignable to destination `D` (in declarations,
assignments, arguments, returns, composite elements, `+=` operands) if:

1. `A` and `D` are identical (after alias resolution), or
2. both are integer types and every value of `A` fits in `D`: same signedness
   with `width(D) ≥ width(A)`, or `A` unsigned, `D` signed and
   `width(D) > width(A)` (e.g. `u8`→`i16`, `i8`→`i32`; not `int`→`i8`, not
   `u64`→`int`, not signed→unsigned), or
3. both are float types and every value of `A` is a value of `D`: `f16` and
   `bf16` to `f32`, `float`, `f80` and `f128`, `f32` to `float`, `f80` and
   `f128`, `float` to `f80` and `f128`, and `f80` to `f128` (`f16` and `bf16`
   do not convert implicitly to each other), or
4. `D` is `any`, or `D` is an interface `A` satisfies, or `A` is itself an
   interface/`any` and `D` is an interface, or
5. `A` is `null` and `D` (or its underlying type) is an interface, `any`,
   `Optional<T>`, or union, or
6. `D` is `*void` and `A` is a mutable pointer, mutable unsized buffer, or
   `extern func` type (§6.13); or `D` is `*const void` and `A` is any pointer
   (mutable or `const`), unsized buffer (mutable or `const`), or `extern func`
   type; or `A` is `*T` and `D` is `*const T`, or `A` is `buffer<T>` and `D` is
   `buffer<const T>` (§6.4), or
7. `D` is a type list / type-set interface `A` belongs to (§7.3), or
8. `D` is a generic family (bare generic struct name `Box`, `buffer`,
   `buffer<T>`, `array<T>`) that `A` belongs to (§7.3; sized-to-unsized
   `buffer<T, N>` / `buffer<T, n>` conversions remain subject to rule 11's
   addressability and read-only restrictions), or
9. `A` and `D` are `string` and `[]i8` (either direction; copies), or
10. buffers and fixed arrays of the same kind with identical element types and
    equal static lengths (or recursive length erasure to `array<…>` from fixed
    or runtime-sized dimensions, such as `[2][2]int` → `array<array<int>>`,
    `[2][n]int` → `array<array<int>>`, and `[N]T` / `[n]T` → `array<any>`); or dynamic arrays where either the
    element types are identical, `[]C` → `[]I` / `mixed []I` (when `C` satisfies
    `I`), `[]I1` → `[]I2` (interface element types), or `[]I` → `mixed []I`.
    (`[]i8` is **not** assignable to `[]i32`.)
11. A fixed or runtime-sized array (`[N]T` or `[n]T`) is assignable to
    `array<T>` (including recursively across nested array dimensions). Any
    destination whose type has runtime array dimensions (including local
    variables, struct fields, pointer dereferences `*p`, indexed array
    elements `cells[i]`, and expression destinations such as ternary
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

Converting an already-typed `float` (`f64`) value to `f32` requires an
explicit cast. A literal can take the destination type, as in
`small: f32 = 1.5;`.

Boxing a value in `any` preserves its concrete type, including the identity
of a defined type. For example, given `type Count int;`, assigning
`boxed: any = 5->Count;` stores a `Count` that can be recovered with
`boxed.(Count)`.

Integer **literal** values (an integer literal, optionally negated) are
additionally assignable to any integer type whose range contains the value, and
to any floating type (they become float literals). Literals out of range are an
error ("integer literal is out of range"). An integer literal of any width
becomes a float rounded once, to nearest-even, directly to the destination width.
A literal too large for that width becomes infinity with a warning ("integer
literal is out of range for `f16`/`bf16`/`f32`/`f64` and becomes infinity; cast it with
`->f64` if that is intended"); this also applies to an explicit `->f32` cast.
An explicit `->f64` (or `->float`) cast suppresses the warning. An untyped
literal does not convert to a defined type.

An `any` value is **not** implicitly assignable to an array, dynamic array, or
map destination; use an assertion.

### 7.3 Constraints, type lists, and families

A constraint is a union of terms `T1 | T2 | ~T3`.

- An exact term `T` matches `T` and its aliases, preserving integer width and
  defined-type identity (`int | float` does not admit `i8` or `type ID int`).
- `~T` matches any type whose underlying representation is identical to `T`'s,
  including defined types (`~int` admits `type ID int`, not `i32`).
- A term naming a type-list interface expands to its terms; a term naming a
  method interface requires satisfying that interface.
- **Families** (directional; a family value does not satisfy a concrete type):
  - A bare generic struct/enum name `Box` admits every specialization; `Box<int>`
    admits only that one; `Box<Box>` admits `Box<Box<int>>` etc.
  - `buffer` admits any buffer; `buffer<T>` admits buffers of element `T` of any length.
  - `array<T>` admits arrays of `T` of any length; `array<any>` any array. Not
    dynamic arrays or buffers.
  - `mixed []I` as a constraint admits `mixed []I`, homogeneous `[]I`, and `[]C`
    where `C` satisfies `I`.
- Type arguments do not undergo numeric conversion: `Box<i8>` does not satisfy `Box<int>`.
- A type list may be used directly as a parameter or result type
  (`func f(x, y int | float) int | float`). Such a value is boxed; operations
  dispatch on its runtime type. Comparisons have type `bool`. The static type
  of any other operation is the §9.2 result when that result is identical for
  every admitted pair of members (so
  for `a varuint(4) | varuint(8)` and `b varuint(16)`, `a + b` is `varuint(16)`);
  when the pairs disagree, the result is a boxed type list of the distinct
  pair results, so every runtime value is one of its terms
  (`varuint(4) | varint(8)` plus `varuint(16)` has type `varuint(16)|varint(17)`:
  a `varuint(4)` operand gives a `varuint(16)`, a `varint(8)` operand a
  `varint(17)`). A pair
  result that cannot be written as a type-list term (for example a defined
  type or an array) makes the result `any`. A narrower numeric argument is widened to the
  first listed term it fits (e.g. an `i8` literal/value to `int`; `f32` to `float`).
- A set fits another set only if every term of the first is covered by the second.

### 7.4 Untyped literals and default types

Integer literals and character literals are untyped: they take the type demanded
by context when the value fits (§7.2), and otherwise default to `int` (or the
`uint`, `varuint(k)`, or `varint(k)` type given in §2.5 when the value is
outside the `int` range). In a binary operation with a typed integer operand, the
literal takes the other operand's type if it fits. For example,
`y: i8 = -2;` and `z: u32 = 531;` use the stated integer types.

A floating-point literal, optionally negated, takes type `f32` (or `f16`,
`bf16`) in an initializer, assignment, compound assignment, argument, return,
or composite element that expects that type; one out of its range is an
error. Otherwise it defaults to `float`. String literals
are `string`.

### 7.5 Explicit conversions (`x->T`)

`x->T` is valid when any of the following hold:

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
- both are numeric or `bool`:
  - int → int: truncate or sign/zero-extend according to the **source** signedness;
  - float → int: truncate toward zero, **saturating** on `NaN` (yields `0`),
    `±Inf`, and out-of-range values to the destination type's minimum/maximum;
  - int → float: nearest representable value;
  - float → float: round to nearest;
  - number → `bool`: `true` iff the value is nonzero;
  - `bool` → number: 0 or 1;
- both are raw pointers or buffers, where the destination is a raw pointer,
  unsized buffer (`buffer<U>` / `buffer<const U>`), or `extern func` type
  (sized buffer targets `buffer<U, N>` and `buffer<U, n>` are governed
  exclusively by bullet 6 below):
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

For interfaces and unions:
- Unboxing an `any`/interface value to a concrete type (`int`, `float`, `bool`,
  `string`, structs, etc.) must use type assertions `x.(T)` or type switches
  `x.(type)` (§9.8, §10.8), **not** `->` casts (e.g. `x->int` is invalid).
- `->` is permitted for boxing/widening (`concrete → Iface`, `narrow → Wide`),
  **narrowing interface-to-interface casts (`wide → Narrow`, preserving `null`
  pass-through and trapping if a non-null dynamic type does not satisfy
  `Narrow`)**, narrowing `Union → Union` casts (runtime-checked), and numeric
  union conversions (`(int | float) → numeric`).
- Inside generic bodies, `x -> T` is valid only when convertibility holds for
  all concrete types admitted by the type parameters' constraints (§9.2), and is
  re-verified at instantiation.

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
| enum | variant 0 with zero payload (`Optional` → `none`) |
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
type parameters (`buffer<u8, sizeof(Header)>`; including `sizeof([n]T)`,
`sizeof([N][n]T)`, and `sizeof(buffer<T, n>)`, which have fixed pointer-based
storage size and do not evaluate `n`, §6.5, §9.10, usable wherever `n` is in
scope), a cast of a constant length
to an integer type, which wraps to that type (`[2 -> I]T`; `(300 -> u8)` is
44), or unary `-`/`~` and binary `+ - * / % << >> & | ^` on constant
lengths (`[N * 2 + 1]T`); it is a
compile-time length (`[0]T` is allowed; `buffer<T, 0>` is an error). A type
cannot contain its own size: `struct S { b buffer<u8, sizeof(S)>; }` is an
error. A struct's value parameter is never constant, even when a `const`
global has its name. Any other expression (including `sizeof` of a type
parameter) must have integer type and (except when skipped in destination
dimensions below or inside an unevaluated `sizeof` operand, §3.4, §9.10) is
evaluated at runtime (once, in source order, for an uninitialized
local variable's type, an omitted array field whose type has runtime dimensions
at any depth in a struct literal after evaluating explicit entries including
value parameters, the literal's own omitted elements at the outermost static
dimension of an explicitly typed array literal with inner runtime dimensions
after evaluating its explicit entries (§9.6; except as the top-level source
literal of `.data` copy assignment, §10.3), an allocation including
`new([n]T)`, or a cast after evaluating the source); in declared storage types,
runtime lengths are permitted only as dimensions of an array type (possibly
nested, such as `[n]T`, `[2][n]T`, or `[r][c]T`) or a local `buffer<T, n>`, and
only for local variables and for array fields of structs with value parameters
(§6.7). Globals, other struct fields, and type declarations require constant
lengths. A runtime length can also occur as the outermost count of a dynamic-array
allocation `[n]T` (§3.4, where `T` itself must not contain runtime lengths—use
`new([n][m]T)` or a local `x: [n][m]T;` instead), as the size of
`buffer<T, n>` inside a function body (§3.4, §13.2), as an array dimension in
`new([n]T)` / `new([2][n]int)`
(§9.10), as a dimension of an explicitly typed array literal (such as
`[2][n]int{row}`, §9.6), as the outermost length of a buffer/pointer cast
that supplies a length (`p->[n]T` or `p->buffer<T, n>`, where `p` must be a
valid buffer or pointer source per §7.5 and `T` itself must not contain runtime
lengths), or in a `sizeof` type operand (`sizeof([n]T)`, `sizeof([N][n]T)`, or
`sizeof(buffer<T, n>)`, where length expressions are type-checked as integer
expressions but never evaluated, §3.4, §6.5, §9.10). In written type syntax
(declarations, fields, parameters, results, type arguments, `sizeof` type
operands, and element/key/value/pointee positions), runtime lengths nested
inside other compound types (such as `*[n]T`, `[][n]T`, `map[K][n]T`, or
`func([n]T)`) are rejected (use `*array<T>`, `[]array<T>`, etc. instead);
expressions such as `&x` (for `x: [n]T`) and `new([n]T)` still produce values of
type `*[n]T` that may be bound with `:=`, dereferenced, or cast to `*array<T>`
(§7.1, §7.5); `new([n]T)` results may also be passed to `free` (`free(&x)`
remains a compile error, §9.10, §12).
Negative constant counts are compile-time errors for arrays and buffers (including
a bodyless `buffer<T, N>` with negative constant `N`, and constant `buffer<T, 0>`
in a type or literal; a bodyless `buffer<T, 0>` expression inside a function
body is runtime-sized and allowed, §3.4, §13.2). A negative runtime length stops the
program with a runtime error naming the length; a runtime length of `0`
produces a valid length-`0` array or buffer view (§6.8).

For **any destination whose type has runtime array dimensions** (including
initialized or reassigned local variables, struct fields, pointer dereferences
`*p`, indexed array elements `cells[i]`, and expression destinations such as
ternary branches), skip the declared runtime length expressions (so any side
effects in a skipped runtime length do not execute at
runtime, though the expression is still type-checked). Check each dimension
from the outside in, recursively through nested array elements.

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

- Operands of binary operators are evaluated left to right, each exactly once;
  the left value is captured before evaluating the right.
- `&&` and `||` short-circuit.
- The callee (and method receiver, if any) is evaluated before any arguments;
  calling an uninitialized function value (`func`), a zero-valued (`0x0`)
  `extern func` value, or a `null` interface receiver panics during callee
  evaluation (§13.4) before arguments run (for allowed deferred calls, this
  check happens at defer registration, §11.3; `extern func` values cannot be
  deferred, §6.13). Call arguments are evaluated left to right; array arguments
  are copied as they are evaluated.
- For an indexed read (including two-value reads, §9.4), the base is evaluated
  before the index or key: for arrays, dynamic arrays, strings, and maps, the
  base value is retained as a snapshot (as `for range` does, §10.6), so
  mutating, reallocating, reassigning, or freeing the base while evaluating the
  index/key cannot affect the read (bounds checks and lookups operate on that
  snapshot); for unsized buffers, runtime-sized buffers, and fixed buffers in
  stable storage (§11.3), the base address is retained (computing the storage
  address of a stable fixed-buffer base directly—evaluating subexpressions left
  to right and bounds-checking any statically sized fixed-array indices—without
  snapshotting intermediate fixed arrays, so the read sees element writes made
  while evaluating the index), while for unstable fixed buffers the contents are
  retained before evaluating the index.
- `sizeof(expr)` does not evaluate `expr`.
- The ternary evaluates the condition, then exactly one branch.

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

- If either operand is floating: the result is the floating type (if both are
  floating and differ, `float`). Integer operands are converted.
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

**Compound assignment** `x op= y` evaluates `x` once and is valid exactly when
`x op y` is valid and its result type is assignable to `x`'s type (§7.2); the
result is stored in `x`. So `x: i32` accepts `x += y` for `y: i16` (`i32 + i16`
is `i32`), and `x: u16` accepts `x += y` for `y: u8`, but `x: u8` rejects
`x += y` for `y: u16` (`u8 + u16` is `u16`), as does `x: varint(64)` with
`y: varuint(64)` (the result is `varint(65)`) and `x: f32` with `y: float`. A
literal operand takes `x`'s type when it fits, so `x: u8; x += 1` is valid.
String, array, and pointer compound assignments follow §6.3, §9.3.3, and §6.4.

**Increment/decrement** `x++`, `x--`, `++x`, `--x` require a writable numeric
or arithmetic-capable pointer operand (§6.4). Postfix forms yield the old
value, and prefix forms yield the new value.

**In generic/interface bodies**, an operator is permitted only if it is valid for
every type the operands' constraints admit: `int | float` allows arithmetic and
ordering; integer-only operators need integer-only lists; `any` allows only
equality. Operands typed by the same type parameter share one concrete type;
operands typed by an interface/type-list parameter may differ, so the operation
must be valid for all pairs.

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
- enums: tag and payload; against a selector `E.V`: tag only.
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
- `null`: compared with interfaces, `any`, `Optional`, and unions.
- `*void` and `*const void` may be compared (by address equality) with any
  pointer (`*T`, `*const T`, `*void`, `*const void`), unsized buffer
  (`buffer<T>`, `buffer<const T>`), or `extern func` type.

Operand types must otherwise be compatible (e.g. comparing a struct with an
unrelated struct is an error).

#### 9.3.3 Array and string concatenation

- `string + string` concatenates. A `string` may also be combined with one
  compatible byte value: `s + 'd'`, `'z' + s`.
- `A + B` where both are dynamic arrays of the same type: new dynamic array of
  all elements of `A` followed by `B`.
- `A + e` / `e + A` where `e` is compatible with the element type: append/prepend one element.
  For `[][]int + []int` the right side is one element.
- Fixed arrays: `[N]T + [M]T` is `[N+M]T` (or `array<T>` if a length is not static).
- For a writable dynamic array, `A += B` / `A += e` replaces `A` with the
  concatenation. `+=` cannot widen the element type to `any`. When `+` is used
  on fixed arrays, it constructs a bigger fixed array. Using `+=` on `[N]T`,
  `[n]T`, or `array<T>` is a compile error.
- Operands are unchanged; elements are copied by value. Two raw buffers cannot be added.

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
selected elements; it never aliases the source. Slicing an unsized buffer
requires an explicit end bound and is unchecked. Slicing maps is invalid.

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
  expression inside a function, §3.4, §6.8),
  dynamic array, `string`, map, or struct type (`[]int{…}`, `[3]int{…}`,
  `buffer<int, 4>{…}`, `buffer<int>{…}`, `Box<int>{…}`, `pkg.T{…}`). Enum record
  construction uses `E.V{…}`.
- **Untyped `{…}`** takes its type from the destination wherever one is known:
  variable declarations with an explicit type and assignments (`x: T = {…}`,
  `x = {…}`), fixed enum variants with an explicit type, elements and fields of
  another literal, `.data` sources, function, method, and variant arguments
  (`draw({1, 2})`, `ps.append({x: 1})`, `E.V({1, 2})`), `return` values,
  `switch` cases (`case {1, 2}:` against a struct), map keys (`m[{1, 2}]`,
  `delete(m, {1, 2})`), and an operand whose other operand is typed
  (`p == {1, 2}`, `cond ? p : {0, 0}`). Beside an array, `+` adds the literal as
  an element when the elements are structs, arrays, or maps (as `+=` does), and
  a literal beside a fixed array is a fixed array sized by its own entries
  (`a + {3}`, `a == {1}`). The destination must be a struct,
  union, fixed or runtime-sized array (§8; length-erased `array<T>` cannot
  construct values directly, §6.5), buffer (fixed `buffer<T, N>` or unsized
  `buffer<T>` / `buffer<const T>`, subject to §6.8 and §6.10; runtime-sized
  `buffer<T, n>` destinations are rejected),
  dynamic array, or map; with an interface or
  generic destination, and in inferred declarations (`x := {…}`), it is typed
  **standalone** as a fixed array `[n]E` (n = entry count, `E` = type of the
  first entry) and then checked against the destination.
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
  parameters must be provided. Generic structs need concrete type arguments.
- **Maps:** every entry must be `key: value`.
- Homogeneous interface arrays (`[]I`, not `mixed`) require every element to
  have the same concrete type.
- Allocating a non-empty interface array by count (`[n]I`, where `I` is not
  `any`) is an error; use a literal.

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
- **Method calls** `x.m(args)`: `x` may be a value or a pointer. For a pointer
  receiver, a non-pointer `x` must be addressable (variable, field, element,
  dereference) and mutable; its address is taken. For a value receiver, the
  receiver is copied (also through a pointer). Generic methods need explicit
  arguments: `x.m<int>(…)`.
- Bound method values (`f := x.m`) are unsupported.
- Specialized generic functions (`f<int>`) may be used as function values
  (§6.13); generic methods can only be called directly.
- **Extern calls** use `extern.name(args)` (§11.6).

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
- On enums `x.(E.V)` extracts the variant payload and traps on a mismatch
  (§6.10). Use `match` for conditional extraction.

### 9.9 Address-of and dereference

- `&x` for addressable `x` gives `*T`. Not allowed: map entries, `arr.data`,
  runtime-sized buffer (`buffer<T, n>`) variables (cast or decay to an unsized
  buffer to access elements, §6.8),
  immutable value-parameter fields and enum payload fields (and inline parts of
  them, §6.7, §6.10; read-only `buffer<const T>` decay and read-only/integer
  casts of a fixed buffer inside an addressable struct's value-parameter field
  or an addressable enum payload record remain governed by §6.7/§6.10/§6.16),
  bitfields (§6.7.1), string elements.
- `*p` requires a typed pointer; `*void` must be cast first.

### 9.10 Built-in functions and forms

| Form | Meaning |
|---|---|
| `len(x)` | element count of array, dynamic array, string, map, or sized buffer expression (except calling `len` directly on a buffer parameter, §6.8); `int` |
| `sizeof(T)` / `sizeof(expr)` | storage size in bytes (`int`), target layout with padding (bounded by `isize::MAX`; `[n]T` and `buffer<T, n>` have pointer-sized reference storage, §6.5); operand and any length expressions are not evaluated; `void` is an error |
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

`c ? a : b`: `c` must be `bool`. `b` must be assignable to `a`'s type (or, if
one operand is `*void` and the other converts implicitly to `*void` per §6.4 /
§7.2 rule 6, the result is `*void`; otherwise, if one operand is `*const void`
(or `*void`) and both operands convert implicitly to `*const void` per §6.4 /
§7.2 rule 6, the result is `*const void`; if `a` is `null`, `b` must have
a nullable type — `Optional<T>`, interface, `any`, or union — and the result
has `b`'s type).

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
- **Simultaneous assignment** `a, b = e1, e2` evaluates all right-hand values
  first, then assigns: `x, y = y, x` swaps. `_` discards. A single multi-result
  call may supply all values. Counts must match.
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
IfStmt = 'if' '(' [ SimpleStmtOrDecl ';' ] Expr ')' Statement [ 'else' Statement ] .
```

Parentheses are required. The condition must be `bool`. The optional
initializer's declarations are scoped to the whole `if`/`else`. `else` binds to
the nearest `if`.

### 10.6 `for`

```
ForStmt   = 'for' '(' ForHeader ')' Statement .
ForHeader = [ Init ] ';' [ 'defer' ] [ Expr ] ';' [ Expr ]     (* three-clause *)
          | Expr                                               (* condition only *)
          | 'defer' Expr                                       (* do-while *)
          | Names ':' '=' 'range' Expr .                       (* 1 or 2 names *)
```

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
- `break` / `continue` apply to the innermost loop, or to the labeled loop
  (`break L;`, `continue L;`).

### 10.7 `switch` (value and condition)

```
SwitchStmt = 'switch' [ '(' [ SimpleStmtOrDecl ';' ] [ Expr ] ')' ] '{' { Clause } '}' .
Clause     = ( 'case' Expr { ',' Expr } | 'default' ) ':' { Statement } .
```

- With a value: each case expression must be assignable to the value's type;
  cases are tested in source order with `==`; the first match runs.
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
- With a binding, in a case with a single type term `T` or `~T` the binding has
  type `T`; with several types, a union, or `default`, the binding is `any`.
- `fallthrough` is not allowed. Enum subjects are rejected (use `match`).
- A `case buffer<int>:` binding is an indexable view of the boxed snapshot.

### 10.9 `match`

```
MatchStmt = 'match' '(' Expr ')' '{' { Pattern '=>' Statement [ ';' ] } '}' .
Pattern   = EnumRef '.' identifier
          | EnumRef '.' identifier '(' Binding { ',' Binding } ')'
          | EnumRef '.' identifier '{' RecBinding { ',' RecBinding } '}'
          | EnumRef .                                      (* default arm *)
EnumRef   = identifier [ TypeArgs ] | qualified name .
Binding   = identifier | '_' .
RecBinding = identifier | identifier '=' identifier .     (* alias = field *)
```

- The subject must be an enum value; it is evaluated once.
- Each arm matches by tag. A tuple pattern must list exactly as many bindings as
  fields (`_` to skip); a fixed-value variant may also be bound with a
  single-element tuple pattern `E.V(x)`. A record pattern binds named fields
  (`field` or `alias = field`). A bare variant ignores the payload.
- Bindings are scoped to the arm.
- The bare enum name is the default arm (at most one; cannot bind).
- Duplicate variants are errors. Patterns must be of the same enum (and
  compatible type arguments). Missing variants with no default produce a
  **warning**, not an error; if no arm matches at runtime, nothing runs.
- There is no fallthrough between arms; `break` (including labeled `break L`)
  exits the `match`.

### 10.10 `return`

- `return;` in a function without results, or with **named** results (returns
  their current values).
- `return e1, …, en;` with exactly one value per result (or one multi-result
  call).
- Return expressions are evaluated (and copied) before deferred calls run.
- If a value-returning function can reach the end of its body, the compiler
  issues a **warning** and the function returns zero values (named results:
  their current values) on that path. Reachability analysis treats `return`,
  `panic`, `return panic`, infinite `for` loops (no condition or literal
  `true`), `goto`, and exhaustive `match`/type switches (`case any`) precisely,
  and treats `if (true)`/`if (false)` literally.

### 10.11 `goto` and labels

- `Label: Statement`. Labels are function-local and must be unique per function.
- `goto L;` may jump forward or backward to a label in the **same or an
  enclosing** block. It may not jump into a nested block, loop body, or other
  branch, and may not jump forward over a variable declaration that would be in
  scope at the label.
- Labeled loops/switches are targets for `break L` / `continue L`.
- `break` without a label requires an enclosing loop or switch; `continue`
  requires an enclosing loop.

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
FuncDecl   = 'func' identifier [ TypeParams ] Params [ Results | Type ] Block .
MethodDecl = 'func' '(' identifier Type ')' identifier [ TypeParams ] Params [ Results | Type ] Block .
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

`defer f(args);` — the operand must be a call expression. The callee and
arguments are evaluated immediately (with ordinary copy semantics, except that
a closure callee stays local and keeps sharing the function's variables,
§11.8); the call
runs when the enclosing **function** returns (not at block end), in reverse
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
registration. The pointer must remain valid until the deferred call runs (§12).
This classification does not extend the lifetime of the pointee.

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
- The runtime releases owned arguments and receivers captured by skipped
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
  read, assign and address it as `pkg.name` exactly as the declaring package
  uses `extern.name` (`clib.abs(-1)`, `clib.opterr = 0`, `&clib.qsort`).
  An exported extern's name must not collide with another package-level
  declaration (§4.1). Inside its own package it is still only `extern.name`:
  it does not shadow anything, so `@export extern void free(*void p);` leaves
  the builtin `free` usable there. Without `@export`, externs are never visible
  to other packages.
- They must be called as `extern.name(args)`; a bare `name(...)` is an error.
  The same applies to `extern func` definitions (§11.9).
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
  ternary, capturing it in an escaping closure, and assigning it from a nested
  closure to a variable of an enclosing function. The copy owns a new
  environment holding **deep copies** (§12) of the captured variables' current
  values. Its writes affect only its own environment and persist across its
  calls; the enclosing function does not see them, and the copy does not see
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
- A call through a function value keeps its environment alive until the call
  returns, even if the call overwrites the value it was called through
  (`h.cb = func() { h.cb = other; use(captured); };`): the old environment is
  released when that call finishes, or when a panic unwinds through it.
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
  releases the closure's environment and then the slot, and a heap closure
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
- Because it uses a foreign calling convention, it is **called only as
  `extern.name(args)`** (including in `defer`), like a declared extern
  (§11.6), so every foreign-convention call is explicit. In its own package
  `extern.name` resolves to it without an `extern` declaration. A bare
  `name(...)` call or using `name` as a function value is an error; wrap it
  in a function literal if an Ocean function value is needed.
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
  unless declared `@export extern func`; other packages then call it (and take
  its function pointer) as `pkg.name`, with its calling convention.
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
| `panic`, `return panic`, `unwrap` failure | `Panic: <message>` + location + call trace; recoverable |
| Missing map key on single-value read | `Panic: map key does not exist`; recoverable |
| Using a closed mutex or wait group, including a waiter woken by closing it | `Panic: synchronization object is closed`; recoverable |
| Method call on null interface | `Panic: method call on null interface`; recoverable |
| Integer division or remainder by zero | `Panic: ...`; recoverable |
| Negative shift count | `Panic: ...`; recoverable |
| Failed single-value type assertion; enum extraction of the wrong variant; narrowing interface cast failure; `.data` copy from an undersized non-literal sized buffer (§10.3); positive-length buffer-to-array cast (§7.5) or `.data` copy (§10.3) from address `0x0` | **trap** (abnormal termination) |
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

- `ocean build [--check|--emit-llvm|--static|-s] [-ldflags flags] [-o out] [--header|-h out.h] [location]`,
  `ocean run [--static|-s] [-ldflags flags] [location] [args…] [-- literal args]`,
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
