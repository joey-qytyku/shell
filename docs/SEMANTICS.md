# Semantics

> Many of these features are not yet implemented, but are the intended semantics of the language.

## Expressions, tokens, values, functions

Shell/90 is token and expression based, and has a complicated set of rules about how they are evaluated. It is essentially like lisp but without required parentheses.

Shell/90 is based on one single function that recursively calls itself to evaluate the entire program.

The first token in an expression is the root. It can be a string, symbol, variable, or pattern, and it identifies the external command or function to execute. Everything else after that up until a delimiter (such as `;`, `|`, or new line) is an argument. That argument can be an expression root if it complies with the definition of one.

The root begins immediately in the file or after a delimiter other than `()` which starts a new subexpression.

Argument lists for external commands (not overloaded by the user) are terminated ONLY by a delimiter token, and each argument token is converted to a string and concatenated with space. The `()` substitution is an exception that allows inserting further expressions into the command line.

Variadic functions (that is, taking any number of arguments) have the same rules but they use normal expressions.

Regular functions or certain internal commands have a defined argument count so the expression executor knows where their argument list begins. Consider the following:

```
echo (add 10 10 10)
```

This succeeds but the subexpression does not result in 30, but 10. The evaluator runs `add 10 10` but it returns `10` because it is an expression root of one token.

The correct way to do this:
```
echo (add add 10 10 10)
# Equivalent to: (add (add 10 10) 10)
```

The resolution order is as follows:

- Internal command
- User-defined function
- External command in `$PATH`

> Built-in commands are special because they can directly process tokens as well as expression blocks.

## Block structure

The `()` is a code block. It evaluates to the stringified output of the last command it runs unless a `return` statement is used.

## Data types

The basic data types are strings, sign-magnitude integers, and lists.

## Internal commands

The following comparison commands take two expressions.
* `lt`:  `<`
* `lte`: `<=`
* `equ`: `==`
* `gt`:  `>`
* `gte`: `>=`

There is also arithmetic:
* add
* sub
* mul
* div
* mod

## Conditionals

Shell/90 uses built-in commands instead of keyword tokens.

The following are supported:
* `if`/`elif`/`else`
* `for`
* `while`
* `case`

Shell/90 uses redundant syntax and cannot have the dangling if problem.

### if-statements

```
if expr (
    ...
) elif expr (
    ...
) else (
    ...
)
```
