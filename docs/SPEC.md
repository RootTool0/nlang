# N language specification (work in progress)

This document records the concrete decisions made while implementing the
compiler. `README.md` remains the original design document; when something in
it is ambiguous, the decision is written down here.

## Lexical structure

Source files are UTF-8. A leading UTF-8 BOM is ignored. Line endings may be
`\n` or `\r\n`.

### Comments

```n
// line comment
/-
   block comment, may be nested with /- ... -/
-/
```

### Identifiers

An identifier starts with an ASCII letter, `_`, or any non-ASCII UTF-8 code
point. It continues with those characters and ASCII digits. Unicode
identifiers are preserved as written; mangling happens in the backend.

### Numbers

* Decimal: `0`, `42`, `1_000_000`
* Hexadecimal: `0xFF`, `0xdead_beef`
* Binary: `0b1010_0101`
* Octal: `0o755`
* Floating point: `3.14`, `1.0e-9`, `2e10`

A `.` is only part of a float when it is followed by a digit, so the range
syntax `0...10` tokenizes as `0`, `...`, `10`.

### Characters and strings

```n
'a'
'\n'
"Hello, World!"
"\x1b[H"
```

Supported escapes: `\n`, `\r`, `\t`, `\\`, `\'`, `\"`, `\0`, `\a`, `\b`,
`\f`, `\v`, `\xHH`, `\u{HH...}`.

### Keywords

`dot`, `var`, `class`, `stable`, `unstable`, `inline`, `const`, `object`,
`form`, `namespace`, `local`, `oper`, `private`, `public`, `return`, `if`,
`else`, `while`, `for`, `as`, `break`, `continue`, `true`, `false`, `static`,
`instance`, `later`, `auto`, `this`, `save`.

Type names (`int`, `float`, `bool`, `char`, `usize`, `ecode`, ...) are ordinary
identifiers resolved by the semantic stage, so user code may shadow them.

### Punctuation

```text
( ) { } [ ]
; , : :: . .. ... -> =>
@ ? + - * / % & | ^ ~ !
= == != < > <= >= && ||
+= -= *= /= %= &= |= ^=
<< >> <<= >>=
++ --
```

### Compiler functions

`@` starts a compiler function call. `@!name` is its critical (replace-all)
variant. The name is an identifier and is looked up in the compiler-function
registry.

## Grammar (implemented subset)

```text
module        := decl*
decl          := attributes* (var | function | class | object | form
                             | namespace | @compiler-call)
attributes    := stable | unstable | inline | const | local | static
               | private | public

var           := "var" var-item ("," var-item)* ";"?
var-item      := ("[" name ("," name)* "]" | name)
                 (":" | "->") type? ("=" expr)?
var-block     := "var" "{" (name (":" type)? "=" expr) ("," ...)* "}" ";"?

function      := ("dot" | "oper") name variant+ ";"?
variant       := params return? block?
return        := (":" | "->") (name ":")? type (":" type)*

class         := ("class" | "object") name ("@" name)? "{" member* "}" ";"?
member        := visibility-block | function | oper | var
visibility    := ("private" | "public") "{" member* "}"
form          := "form" name "{" (var) ("," | ";")* "}" ";?" 
namespace     := "namespace" name ("{" decl* "}")? ";"?

@extern       := "@extern" "{" decl* "}" ";"?
@compiler     := "@" "!"? name ("(" expr ("," expr)* ")")? ("=" expr)?
                 ("{" stmt* "}")? ";"?

stmt          := var | return | if | while | for | break | continue
               | block | expr ";"
for-range     := "for" "(" expr "..." ("<"|"<="|">"|">=")? expr "as" name ")" block
for-c         := "for" "(" (var | decl | expr) ";" expr ";" expr ")" block

expr          := assignment
assignment    := ternary (assign-op assignment)?
ternary       := logical-or ("?" expr ":" expr)?
logical-or    := logical-and ("||" logical-and)*
...           := + - * / % << >> comparisons & ^ | && ||
postfix       := primary ("(" args ")" | "[" expr "]" | "." name
                         | "=>" name | "?->" name | "++" | "--")*
```

Примечание о фактически поддерживаемых формах `range-for`:

* Синтаксис: `for (<start> ... <op>? <end> as <name>) { ... }`.
* Токен диапазона — строго `...` (три точки).
* `<op>` необязателен. Поддерживаются только операторы сравнения конца диапазона: `<`, `<=`, `>`, `>=`.
* Если `<op>` не указан, цикл трактуется как восходящий с условием `<` (верхняя граница не включается).
* Для `<` и `<=` шаг равен `+1`; для `>` и `>=` шаг равен `-1`.
* Переменная `<name>` объявляется в области видимости цикла и имеет тип `int` (границы приводятся к `int`/i32 на этапе кодогенерации).
* Поддерживается только целочисленный range-for; итерирование по массивам, срезам или пользовательским итераторам не реализовано.

The parser is deliberately permissive: an unknown top-level construct produces
a diagnostic and is skipped to the next declaration, so one bad declaration
does not hide the rest of the file.

## Semantic checks (M3)\n\n* Every module, class, namespace and function body has its own lexical scope.\n* Variables, functions, classes and namespaces are registered in the enclosing\n  scope; duplicate values in one scope are `Error [3:01:01]`.\n* Names are resolved lexically. An unknown name is `Error [3:02:01]`, except in\n  callee position where the symbol may be a compiler/stdlib builtin\n  (`err`, `now`, `len`, `kill`, ...).\n* Assignment to a `const` variable is `Error [3:02:02]`.\n* Numeric literals and arithmetic are typed `int`/`float`; comparisons produce\n  `bool`; `+` with a string operand produces `string`.\n* Parameter lists are limited to 256 slots, counting a variadic parameter as\n  its declared limit (`auto ..256` occupies 256). Overflow is\n  `Error [4:01:01]` from the ForwardCheck stage.\n* Custom operator bodies (`oper (this)/(int n)`) are deferred to M8, so they\n  are parsed but not name-checked yet.\n\n## Code generation (M4)

The backend lowers scalar N to an LLVM module for `x86_64-pc-windows-msvc`:

* functions (including recursion and direct calls) and `@extern` declarations;
* scalar locals and module globals of type `int`, `float`, `bool`, `char`,
  `string`/`char*`, pointers and opaque `auto`;
* arithmetic, comparisons, bitwise operators, short-circuit `&&`/`||`,
  `?:`, prefix/postfix `++`/`--` and compound assignments;
* `if`/`else`, `while`, C-style `for` and `a...b as x` ranges;
* `break`, `continue`, `return`;
* `sout` is lowered to the `int` returned by `main`.

Diagnostics from this stage are `Error [5:xx:xx]` while internal driver
failures (file I/O, linking, running) use `[6:xx:xx]`.

## Arrays (M6, partial)

* `T[n]` fixed-size arrays are lowered to LLVM `[n x T]`; `n` must be an
  integer literal. `T[]`, `T[*]`, slices and brackets are lowered to `T*`.
* `[a, b, ...]` initializer lists for fixed-size arrays store element-wise.
* `a[i]` loads an element; `a[i] = v` stores. Indexing a `char*` reads a byte.
* Overloads are not lowered yet; the first variant is used.

## Аргументы функций (статус)

* Lowering аргументов со значениями по умолчанию находится в процессе.
* Вариативные аргументы (`auto ..N`) и `save`-аргументы поддерживаются пока частично.

## Классы (M7, WIP)

* Для локальных объектов класса, размещённых на стеке, выполняется авто-вызов безаргументного `init()` (если он объявлен) — WIP.

## `@add`, пространства имён и `stdlib/bsc`

`@add("path/to/file")` (и блочная форма `@add("path/to/file");`) разрешается в
`nlang::loadIncludes`. Строка в UTF-8; порядок поиска:

1. относительно каталога файла, содержащего `@add`;
2. относительно текущего рабочего каталога;
3. каталог стандартной библиотеки (`stdlib/`, поставляется с компилятором).

Расширение `.n` можно опускать. Подключения дедуплицируются. Объявления из
подключённого файла объединяются в модуль; имена внутри `namespace x { ... }`
сводятся к `x::name`, что соответствует синтаксису вызова `x::name(...)`.
Внешние объявления сохраняют имя символа C для линковки.

Базовая стандартная библиотека находится в `stdlib/bsc` и реализована как
обычный код N поверх объявлений `@extern`. Текущее состояние — начальные
каркасы pure-N + `@extern` / привязки WinNT; полной совместимости или паритета
с целевым дизайном нет.

Добавленные/обновлённые модули (начальные каркасы):

* `io.n` (`namespace io`): поверхность вывода `out`, `outln`, `send`, `buffer`,
  `stream` (поверхность API `io`; реализация опирается на C runtime, например
  `_write`/`strlen`).
* `math.n`, `str.n`, `mem.n`, `bits.n`, `fs.n`, `proc.n`, `hmath.n`, `winapi.n`:
  начальные каркасы pure-N + `@extern`; `winapi.n` содержит привязки WinNT/WinAPI.
* `thread.n`, `async.n`, `bdata.n`, `macapi.n`, `lxapi.n`: частичные начальные
  каркасы (ограниченная/неполная реализация, API может меняться).

Ограничения: `thread`/`async`/`bdata`/`macapi`/`lxapi` — частичные; поведение и
состав API не финальны. Документируется текущее состояние реализации, а не
целевой полный объём stdlib.

`examples/hello.n` по-прежнему собирается и печатает `Hello, World!` через
`nlang examples/hello.n`.

## Known problems in the bundled examples\n\n`--check` intentionally reports two pre-existing example bugs:\n\n* `examples/us_class.n` stores its buffer in `dat` but reads `data`.\n* `examples/snake.n` uses `MAX_CELLS` inside `Terminal`, while the variable is\n  local to `main`.\n\nThese are kept as-is so the examples remain the original specification. The\nv0.1 target `examples/hello.n` passes `--check`.\n\n## Language relaxations

The original README syntax is the source of truth, but the following
relaxations are accepted:

* `;` after a closing `}` of a declaration is optional.
* `:` and `->` are interchangeable when introducing a type.
* Both `type name` and `name: type` parameter forms are accepted where the
  grammar does not conflict.

## FFI

External symbols are declared in an `@extern` block:

```n
@extern {
    dot _write(fd: int, buf: char*, len: usize) -> int;
};

@extern("kernel32") {
    dot ExitProcess(code: int) -> sout;
};
```

Without a library string the symbol is resolved by the linker from the default
runtime libraries.

## Type markers (WIP)

* `T*` - dynamic array of `T` (`char*` is the standard byte/string array).
* `T~` - pointer to `T` (accepted by the parser; lowered like a pointer).
* `T&` - lifetime/reference marker (used for out/inout parameters).
* `T[N]` - fixed array; `T[]` - slice; `[T]` - fixed-type marker.

Element-scaled indexing for non-`char` dynamic arrays is still WIP (indexing is byte-based today).
