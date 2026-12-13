/* Copyright 2026 Joey Qytyku */
/* SPDX-License-Identifier: ISC */

#ifndef S90_LEX
#define S90_LEX

/* Non-overlapping character class (NOCC). Usually named ch-* in grammar.
   Here they are called nocc. If there are alternatives between more than
   one of these classes, the DFA of the subtoken lexer will allow it.

   The idea is that there is one token type that they can ONLY create.
   It is critical that they never overlap, otherwise a table cannot be build.

   Anything else must be checked manually. That means the unescaped $ sign.
   */
   /* [0-9], can only create T_int. */
#define nocc_int 0x0100U

   /* Characters that can form a T_sym only, does not includ dir sep,
      also does not include numbers. Includes valid escaped characters.
      The body of a T_var or any variable subtoken (can be in pattern)
      is always this class.*/
#define nocc_any_sym_no_ds 0x0200U

   /* The following pattern characters: *%?
      They don't construct anything more like <> or {}. */
#define nocc_one_char_patrn 0x0400U

/* The directory separator */
#define nocc_ds 0x0800U

enum {
   seq_var,    /* $ followed by string */
   seq_patrn,  /* nocc_one_char_patrn or pattern subtoken */
   seq_int,    /* Sequence of nocc_int */
   seq_sym,    /* Sequence of nocc_any_sym_no_ds */
   seq_str     /* String literal. */
};

#define T_str    0U     /* Single quote "raw" string, always delimited */
#define T_sym    1U
#define T_bar    3U     /* | */
#define T_var    4U     /* $... */
#define T_patrn  5U
#define T_lpar   6U     /* ( */
#define T_rpar   7U     /* ) */
#define T_lsb    8U     /* [ */
#define T_rsb    9U     /* ] */
#define T_nl     10U    /* \n+ */
#define T_semi   11U    /* ; */
#define T_amp    12U    /* &  No assigned use */

/* Helper tokens, used to simplify error handling */
#define T_SOF    13U
#define T_EOF    14U

struct token {
   unsigned short type:4;
   unsigned short col:12;
   unsigned short line;
   unsigned       hash; /* Calculated using FNV-style method */
   unsigned       rel_off_or_match; /* relative */
};

struct program {
   struct token*     tokens;
   unsigned short*   token_text;
};

#endif /* S90_LEX */
