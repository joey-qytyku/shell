# Shell/90 grammar

> TODO: switch to EBNF style.

This is the conceptual token grammar of Shell/90. It is not meant to be used by lexer or parser generation software. The original BNF style is used because it has more equivalency to the implementation.

Shell/90 is based on classifying subtokens using a context free grammar. That means a DFA with a stack can process all of it. They are regular languages, but a pushdown automaton is more efficient.

## Terminals and Delimiters

These terminals are token characters that are encoded using ASCII codes
that are almost never used, some are actually prohibited in FAT and NTFS.

Shell/90 ignores vertical whitespace if not escaped. None of the rules match direct spaces.

```
<LPAR> ::= "\x0E" ;  '('
<RPAR> ::= "\x0F" ;  ')'
<LCBR> ::= "\x12" ;  '{'
<RCBR> ::= "\x14" ;  '}'

<DQ>   ::= "\x01" ;  '"'
<PIPE> ::= "\x05" ;  '|'
<STAR> ::= "\x16" ;  '*'
<LAB>  ::= "\x17" ;  '<'
<RAB>  ::= "\x18" ;  '>'
<QM>   ::= "\x19" ;  '?'
<SEMI> ::= "\x1A" ;  ';'
<EOF>  ::= "\x00"
<DOLLAR> ::= ; TODO
```

All unescaped whitespace

## Character classes

These rules are for single characters. The basic rules are the least strict ones and non-overlapping ones.

Chars that can only form `T_SYM`, note the minus. This is a regular definition, but is platform-dependent.

> This does not include integers.
> FLAG: DO THAT!
```
<ch-only-sym> ::= [\x20-\x7E\x80-xFF] - <ch-dirsep>
```

Characters that can only form `T_INT`:
```
<ch-only-int> ::= [0-9]
```

Characters that can form `T_INT` and `T_SYM` but never `T_PATRN`. It is called this because these characters can be in any T_SYM. Does not include path separators.
```
<ch-int-or-sym> ::= <ch-only-sym> | <ch-only-int>
```

Same as `<ch-any-sym>` but it can also include directory separators. This is the least strict character class that can be in a T_SYM.
```
<ch-any-sym-ds> ::= <ch-int> | <ch-sym> | <ch-ds>
```

```
<st-sym> ::= <ch-sym> | <ch-sym> <st-sym>
<st-int> ::= <ch-int> | <ch-int> <st-int>
```

Definition of a variable.
```
<st-var-body> ::= <ch-int-or-sym> | <ch-int-or-sym> <st-var-body>
<st-var>      ::= <DOLLAR> <st-var-body>
```

## Pattern subtoken sequences

A pattern subtoken is anything that automatically makes a non-terminal token a pattern.

### String alternations (`{}`)

It is currently possible to have a variable name or any symbol character. It does not matter what it would hypothetically tokenize to, since it just matches to a string or a variable substituted for one later.

For example: `abc{$def|ghi|jkl}mnop`.

Patterns cannot nest and concatenation subpatterns are not allowed either.

```
<alt-strs-opt>  ::= <ch-any-sym-ds> | <st-var>
<alt-strs-list> ::= <alt-strs-opt> | <alt-strs-list> <PIPE> <alt-strs-opt>
<alt-strs>      ::= <LCBR> <alt-strs-list> <RCBR>
```

### Single character alternations (`<>`)

Single-character alternations can have ranges using the `;` character. For example, to match regex `[a-zA-Z1-9]`: it is `<a;zA;Z1;9>`.

```
<alt-chars> ::= <LAB> <st-sym> <RAB>
<st-patrn>  ::= <pattern-strs> | <pattern-chars>
```

> Single-character delimiters are significant to the grammar, though. Not because they are delimiters in patterns, but because they can either be literal or not. By default, they should be non-literal. The grammar itself technically ignores whitespace except newlines.
