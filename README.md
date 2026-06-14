<h1 align="center">⚡ JSRun — JavaScript Interpreter in C++</h1>

<p align="center">
  <img src="https://img.shields.io/badge/Language-C++17-blue?style=for-the-badge&logo=cplusplus" />
  <img src="https://img.shields.io/badge/Built_From-Scratch-orange?style=for-the-badge" />
  <img src="https://img.shields.io/badge/Test_Cases-5%2F5_Passed-brightgreen?style=for-the-badge" />
  <img src="https://img.shields.io/badge/No-Node.js-red?style=for-the-badge" />
</p>

<p align="center">
  A fully hand-written JavaScript runtime — no Node.js, no V8, no external libraries.<br/>
  Built from scratch in pure C++17 with a custom Lexer, Parser, and Tree-Walking Interpreter.
</p>

---

## 🧠 What Is This?

Most people run JavaScript using Node.js (which uses Google's V8 engine). This project does the opposite — it **builds the engine itself**.

`JSRun` reads a `.js` file, understands the code, and executes it — all in C++. It implements its own:
- **Tokenizer** — breaks raw JS text into tokens
- **Parser** — builds an Abstract Syntax Tree (AST)
- **Interpreter** — walks the AST and evaluates every expression and statement

---

## 🏗️ Architecture

```
  ┌─────────────────────────────────────────────────────┐
  │                   JS Source Code                    │
  └────────────────────────┬────────────────────────────┘
                           │
                           ▼
  ┌─────────────────────────────────────────────────────┐
  │                    LEXER (lexer.h)                  │
  │  Converts raw text → stream of Tokens               │
  │  e.g.  let x = 5  →  [KW:let] [ID:x] [OP:=] [NUM:5]│
  └────────────────────────┬────────────────────────────┘
                           │
                           ▼
  ┌─────────────────────────────────────────────────────┐
  │                   PARSER (parser.h)                 │
  │  Recursive descent parser → Abstract Syntax Tree    │
  │                                                     │
  │          VarDecl                                    │
  │         /       \                                   │
  │       "x"     BinaryExpr                            │
  │               /    \                                │
  │             3       4                               │
  └────────────────────────┬────────────────────────────┘
                           │
                           ▼
  ┌─────────────────────────────────────────────────────┐
  │              INTERPRETER (interpreter.h)            │
  │  Tree-walking evaluator with scope chain            │
  │  Handles closures, built-ins, type coercion         │
  └────────────────────────┬────────────────────────────┘
                           │
                           ▼
                      stdout output
```

---

## 📁 Project Structure

```
Jsruns/
└── src/
    ├── tests/
    │   ├── test1.js      → Odd / Even Checker
    │   ├── test2.js      → Triangle Pattern
    │   ├── test3.js      → Armstrong Number
    │   ├── test4.js      → Array Reverse
    │   └── test5.js      → String Palindrome
    ├── main.cpp          → Entry point: reads file/stdin, runs the pipeline
    ├── value.h           → The JS Value type (number, string, bool, array, object, fn...)
    ├── lexer.h           → Tokenizer: text → token stream
    ├── ast.h             → AST node type definitions
    ├── parser.h          → Recursive descent parser → AST
    ├── env.h             → Variable scope chain (enables closures)
    └── interpreter.h     → Tree-walking evaluator + all built-in functions
```

---

## ⚙️ How to Compile & Run

### Requirements
- `g++` with C++17 support (GCC 7+ or Clang 5+)
- All `.h` files and `main.cpp` must be in the **same folder**

### Compile (one time)

```bash
g++ -std=c++17 -O2 -o jsrun main.cpp
```

### Run a JS file

```bash
./jsrun yourscript.js
```

### Run from stdin

```bash
echo 'console.log("Hello World")' | ./jsrun
```

### Windows

```bash
g++ -std=c++17 -O2 -o jsrun.exe main.cpp
jsrun.exe yourscript.js
```

---

## ✅ Test Cases — All 5/5 Passed

| # | Test Case | Expected Output | Status |
|---|-----------|-----------------|--------|
| TC-1 | Odd / Even Checker | `7 is Odd` | ✅ |
| TC-2 | Triangle Pattern | `* ** *** **** *****` | ✅ |
| TC-3 | Armstrong Number | `true` / `false` | ✅ |
| TC-4 | Array Reverse | `Original: 1,2,3,4,5` / `Reversed: 5,4,3,2,1` | ✅ |
| TC-5 | String Palindrome | `racecar is a Palindrome` | ✅ |

### Run all test cases

**Linux / Mac:**
```bash
./jsrun tests/test1.js    # → 7 is Odd
./jsrun tests/test2.js    # → Triangle pattern
./jsrun tests/test3.js    # → true / false
./jsrun tests/test4.js    # → Original / Reversed arrays
./jsrun tests/test5.js    # → racecar is a Palindrome
```

**Windows:**
```bash
.\jsrun.exe tests\test1.js
.\jsrun.exe tests\test2.js
.\jsrun.exe tests\test3.js
.\jsrun.exe tests\test4.js
.\jsrun.exe tests\test5.js
```

---

## 🚀 Supported JavaScript Features

### Variables & Types
| Feature | Supported |
|---------|-----------|
| `let`, `const`, `var` | ✅ |
| `number`, `string`, `boolean` | ✅ |
| `null`, `undefined` | ✅ |
| Arrays `[]` | ✅ |
| Objects `{}` | ✅ |
| Functions | ✅ |

### Operators
| Category | Operators |
|----------|-----------|
| Arithmetic | `+` `-` `*` `/` `%` `**` |
| Comparison | `==` `===` `!=` `!==` `<` `>` `<=` `>=` |
| Logical | `&&` `\|\|` `!` `??` |
| Assignment | `=` `+=` `-=` `*=` `/=` `%=` `**=` |
| Other | `typeof` `delete` `void` `++` `--` |

### Control Flow
- `if / else if / else`
- `switch / case / default / break`
- `for`, `while`, `do...while`
- `for...of`, `for...in`
- `break`, `continue`, `return`
- `try / catch / finally`, `throw`
- Ternary `? :`

### Functions
- Function declarations & expressions
- Arrow functions `() => {}`
- Closures & higher-order functions
- Rest parameters `...args`
- Spread operator `...arr`
- Callback functions

### Array Methods
`push` `pop` `shift` `unshift` `slice` `splice` `concat` `includes` `indexOf` `lastIndexOf` `sort` `reverse` `join` `map` `filter` `reduce` `reduceRight` `find` `findIndex` `some` `every` `forEach` `flat` `flatMap` `fill` `keys` `values` `entries`

### String Methods
`split` `toUpperCase` `toLowerCase` `trim` `trimStart` `trimEnd` `includes` `startsWith` `endsWith` `indexOf` `lastIndexOf` `slice` `substring` `charAt` `charCodeAt` `replace` `replaceAll` `padStart` `padEnd` `repeat` `concat` `at`

### Built-in Objects
| Object | Methods |
|--------|---------|
| `Math` | `floor` `ceil` `round` `abs` `sqrt` `pow` `max` `min` `log` `sin` `cos` `tan` `random` `sign` `trunc` + `PI` `E` |
| `Object` | `keys` `values` `entries` `assign` |
| `JSON` | `stringify` |
| `Date` | `getFullYear` `getMonth` `getDate` `getDay` `getHours` `getMinutes` `getSeconds` `getTime` `toISOString` |
| Global | `parseInt` `parseFloat` `isNaN` `isFinite` `Number` `String` `Boolean` `Array` |

---

## 💡 Example: What the Interpreter Can Run

```javascript
// Closures
function makeCounter() {
    let count = 0;
    return () => ++count;
}
const c = makeCounter();
console.log(c()); // 1
console.log(c()); // 2

// Array higher-order methods
const nums = [1, 2, 3, 4, 5];
const result = nums
    .filter(n => n % 2 !== 0)
    .map(n => n * n)
    .reduce((sum, n) => sum + n, 0);
console.log(result); // 35

// Spread + destructuring-like
const a = [1, 2, 3];
const b = [...a, 4, 5];
console.log(b.join(", ")); // 1, 2, 3, 4, 5
```

---

## 🔧 Design Decisions

- **Tree-walking interpreter** — simpler than bytecode compilation, perfectly sufficient for this scope
- **Shared pointer AST** — `shared_ptr<Node>` throughout for safe memory management without manual cleanup
- **Single-file headers** — all logic in `.h` files for easy inclusion; `main.cpp` is the only compilation unit
- **JSFunction as std::function** — closures are naturally captured via C++ lambdas wrapping the JS environment

---

<p align="center">Built for Thunder Hackathon 2.0 — <em>Build Your Own JavaScript</em></p>
