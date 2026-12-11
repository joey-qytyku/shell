/* -----------------------------------------------------------------------------
    Copyright 2026 Joey Qytyku
    SPDX-License-Identifier: ISC
   -----------------------------------------------------------------------------
   This file implements the lexer for Shell/90.
   It is not thread-safe and uses file-scoped variables.
   Locking is required at the API level.

   Shell/90 uses a dual DFA approach to generating tokens.
   A grammar and paper sketch may exist for both, but the authoritative
   behavior is in the code.

   For example:

      <abc>123{hi|jk|lm}

   In regular expressions, this would be equivalent to:

      [abc]123(hi|jk|lm)

   Is subtokenized to this:

      <abc>          Pattern
      123            Integer
      {hi|jk|lm}     Pattern

   Another example:

      $HOME/Downloads

   Is subtokenized to:

      $HOME          Variable
      /Downloads     Symbol

   After this, a simpler DFA assigns the proper token classification
   based on the subtokens. It has no trap states.

*/

#include "lex.h"

#include <setjmp.h>
#include <stdarg.h>
#include <ctype.h>

#ifndef DIR_SEP
/* Char in a define is bad practice? */
#define DIR_SEP '/'
#endif

/* Handle the path separator with ternary */
#define I nocc_int
#define S nocc_any_sym_no_ds,
#define P nocc_one_char_patrn,

#define F (DIR_SEP == '/' ? nocc_ds : S), /* forward slash */
#define B (DIR_SEP == '\\'? nocc_ds : S),
#define D (DIR_SEP == '.' ? nocc_ds : S), /* RISC-OS uses dot */

/* Single-character delimiter */
#define X nocc_delim,

/*
   The Shell/90 grammar uses non-overlapping character classes. They can
   contain multiple characters but they can never overlap.

   Zero does not mean illegal, it just means unclassified. The DFA for the
   subtokens must check the character manually. For example, the directory
   separator. */
static const unsigned char type_tab[257] = {
/*    0  1  2  3  4  5  6  7  8  9  A  B  C  D  E  F  */
/*0_*/0, S  S  S  S  S  S  S  S  S  0, S  S  S  S  S
/*1_*/S  S  S  S  S  S  S  S  S  S  S  S  S  S  S  S
/*2_*/0, S  0, 0, 0, 0, 0, 0, 0, 0, P  S  S  S  S  F
/*3_*/I  I  I  I  I  I  I  I  I  I  S  Z  0, S  0, P
/*4_*/0, S  S  S  S  S  S  S  S  S  S  S  S  S  S  S
/*5_*/S  S  S  S  S  S  S  S  S  S  S  0, B  0, 0, S
/*6_*/0  S  S  S  S  S  S  S  S  S  S  S  S  S  S  S
/*7_*/S  S  S  S  S  S  S  S  S  S  S  0, X  0, S  0,
/*    ----------------------------------------------  */
/*8_*/S  S  S  S  S  S  S  S  S  S  S  S  S  S  S  S
/*9_*/S  S  S  S  S  S  S  S  S  S  S  S  S  S  S  S
/*A_*/S  S  S  S  S  S  S  S  S  S  S  S  S  S  S  S
/*B_*/S  S  S  S  S  S  S  S  S  S  S  S  S  S  S  S
/*C_*/S  S  S  S  S  S  S  S  S  S  S  S  S  S  S  S
/*D_*/S  S  S  S  S  S  S  S  S  S  S  S  S  S  S  S
/*E_*/S  S  S  S  S  S  S  S  S  S  S  S  S  S  S  S
/*F_*/S  S  S  S  S  S  S  S  S  S  S  S  S  S  S  S 0
};
#undef F
#undef B
#undef D
#undef X
#undef I
#undef S
#undef P

static unsigned short*  text;
static char*            rd; /* Should be initialized to -1 from text buffer */
static unsigned         line, col;
static jmp_buf          restore_on_err;
static const char*      file_name = "unknown";

#define MSTK_LEN 64U
static struct token*    match_stack[MSTK_LEN] = {0};
static unsigned         match_sp = 0;

/* Set to zero after eating, eating zero subsequently is not allowed
   in debug builds. */
static unsigned eat_len = 0;

/* The character that was peeked. Any call to peek() must be followed by
   eat() or ignore(). */
static unsigned short peeked_char = 0;

static void lex_err(const char* fmt, ...)
{
   va_list vl;
   va_start(vl, fmt);
   vfprintf(stderr, "E[%3u|%2u] ", line, col);
   vfprintf(stderr, fmt, vl);
   va_end(vl);
   longjmp(restore_on_err, 1);
}

/*
   Eats a character after it has been peeked. It must be peeked first.
   Otherwise a trap occurs in debug builds.

   FLAG: Do not allow EOF to be eaten?
*/
static void eat(void)
{
   assert(peeked_char != 0);
   assert(eat_len != 0);

   /* Append the peeked character in the token text buffer. */
   *text++ = peeked_char;

   /* Advance the read head by the length of the character to be eaten */
   rd += eat_len;

   /* Length to be eaten is set to zero to trap if we eat efore peeking. */
   eat_len = 0;
}

/*
   Ignores the upcoming character in the stream.
   Works like eat() but it does not append to the token text buffer.
*/
static void ignore(void)
{
   rd += eat_len + 1;

   eat_len = 0;
}

static unsigned subtok(void)
{
   eat();

   switch (peek())
   {
   case nocc_int:
      eat();
      while ((peek()>>8) & nocc_int) {
         eat();
      }
      return seq_int;

   case nocc_any_sym_no_ds:
      /* Integers are not eaten here. I wonder if this really matters. */
      eat();
      while ((peek()>>8) & nocc_any_sym_no_ds) {
         eat();
      }
      return seq_sym;

   case nocc_one_char_patrn:

   case nocc_ds:
   }

   if (e == '$') {
      eat();
      goto q1;
   }
   else if (e == '[') {
      eat();
      goto q12;
   }
   else if (e == '<') {
      eat();
      goto q12;
   }
   else if (e == '{') {
      eat();
      goto q1;
   }
   else {}

   /* --------------------- */


q1:
   /* Eat at least one var char */
   if ((peek()>>8) & (nocc_any_sym_no_ds | nocc_int))
      eat();
   else
      lex_err("Invalid variable sequence.\n");

   while ((peek()>>8) & (nocc_any_sym_no_ds | nocc_int))
      eat();
   return seq_var;

   /*-- Alternatives in the {} patterns --*/
q4:
   /* Does the option start with $? */
   if (peek() == '$') {
      eat();
      goto q5;
   }
   else if ((peek()>>8) & (nocc_any_sym_no_ds|nocc_ds|nocc_int)) {
      eat()
      goto q7;
   }
   else {
      lex_err("");
   }

q5: /* After we have seen a dollar sign */
   /* Followed immediately by a varchar */
   if ((peek()>>8) & (nocc_any_sym_no_ds|nocc_int)) {
      eat();
   }
   else if (peek == '{') {
      goto q10;
   }
   else {
      lex_err("???\n");
   }
q6:
   if ((peek()>>8) & nocc_ds) {
      eat();
      goto q7;
   }
   else if (peek() == '|') {
      eat();
      goto q8;
   }
   else if (peek() == '}') {
      eat();
      goto accept_pattern;
   }
   else {
      lex_err("Unexpected character.");
   }
q7:
   if ((peek()>>8) & (nocc_any_sym_no_ds|nocc_ds|nocc_int)) {
      eat();
      goto q7;
   }
   else if (peek() == '|') {
      eat();
      goto q8;
   }
   else if (peek() == '}') {
      goto accept_pattern;
   }
   else {
      lex_err("Syntax error.\n");
   }

q8:
   if (peek() == '}') {
      eat();
      goto accept_pattern;
   }
   else {
      /* This is different from the schematic. q4 handles every option
         substring, so we jump there if we aren't done.
         We don't eat the character. */
      goto q4;
   }
q10:
   /* Eat the first variable name character of the ${...} block */
   if ((peek()>>8) & (nocc_any_sym_no_ds|nocc_int)) {
      eat();
   }
   else {
      lex_err("Malformed variable name in pattern.\n");
   }

   while (peek()>>8) & (nocc_any_sym_no_ds|nocc_int)) {
      eat();
   }

   if (peek() == '}') {
      eat();
      goto q11;
   }
q11:
   if ((peek()>>8) & (nocc_any_sym_no_ds|nocc_ds|nocc_int)) {
      eat();
      goto q7;
   }
q12:
   /* This is fine, but maybe I can allow spaces? */
   if ((peek()>>8) & (nocc_any_sym_no_ds|nocc_ds|nocc_int))
      goto q13;
q13:
   if ((peek()>>8) & (nocc_any_sym_no_ds|nocc_ds|nocc_int)) {
      eat();
      goto q13;
   }
   else if (peek() == '>') {
      eat();
      goto accept_pattern;
   }
   else
      lex_err("Unrecognized character in <> pattern.\n");

accept_pattern: /* Or q9 */
   return seq_patrn;

}

/* Matching of different parenteses, or the a^nb^n language,
   is a stack machine problem.

   Cases like ([)] is prevented by this. */
static void push_mstk(struct token* tk)
{
   assert(tk);
   assert(     tk->type == T_lsb
            || tk->type == T_rsb
            || tk->type == T_lpar
            || tk->type == T_rpar );

   if (match_sp >= MSTK_LEN) {
      lex_err("Matching stack overflowed.\n", MSTK_LEN);
   }

   match_stack[match_sp++] = tk;
}

static struct token* pop_mstk(void)
{
   if (match_sp == UINT_MAX) {
      lex_err("Balance error\n");
   }

   return match_stack[match_sp--];
}

static void encode_input(
   unsigned short*   to,
   const char*       src    )
{
   while (*src != 0) {
      if (*src == '^') {
         switch (*rd)
         {
         case '0': case '1': case '2': case '3':
         case '4': case '5': case '6': case '7':
         case '8': case '9': case 'A': case 'B':
         case 'C': case 'D': case 'E': case 'F':
            /* FLAG: find a faster way to do this, fine for now. */
            if (isdigit(src[1]) || (src[2] >= 'A' && src[3] <= 'F')) {
               *to++ = strtoul(src + 1, 16, &src);
               src += 3;
            }
            else
               lex_err("Invalid character in escape sequence.\n");

            break;

         case 'a': case 'b': case 'c': case 'd': case 'e': case 'f':
            /* Hex codes must be captialized */
            lex_err("Hexadecimal escapes must be capitalized.\n");

         /* Perfectly fine to escape in or outside of a string literal. */
         case '"':
            *to++ = ;

         /* Characters that can be escaped and placed in a symbol or pattern.
            However, escaping them in a string literal makes no sense
            and is disallowed. */
         case '|': case '$': case ';': case '[': case ']':
         case '(': case ')': case '*': case '?': case '%':
            if (inside_str_literal)
               lex_err("Cannot escape a '%c' inside string literal.\n", *src);
            else
               *to++ =  nocc_any_sym_no_ds | (nocc_any_sym_no_ds << 8) | *src;
         }
      }
      else {
         /* Regular character, unescaped */
         *to++ = (type_tab[*src++] << 8) | *src;
      }
   }
}

/*
   Errors and warnings are written to stderr.
   Returns an array of tokens.

   FLAG: Consider returning a structure with program information.
   I also want tokens to be first-class data.
*/
struct token* lex(char* in_str)
{
   if (setjmp(restore_on_err)) {
      fprintf(stderr, "Lexical error.\n");
      return NULL;
   }

   line = 1;
   column = 1;
}

#ifdef TESTING_SHELL90

/*
   First argument is the string to return the token listing of.
   The result is a newline-separated list of token types.
   See lex.h for their definitions.

   Each is separated by a new line.

   Example use in UNIX shell.

      ./test-lex '
      defn f [x y] (
         add $x $y
      )'

   Expected output would be:

      T_nl
      T_sym
      T_sym
      T_lsb
      T_sym
      T_sym
      T_lpar
      T_nl
      T_sym
      T_var
      T_var
      T_nl
      T_rpar

   Beware of the handling of newlines in the shell.
   The single quote writes them literally.
   Also, remember that Shell/90 merges \n+ to match T_nl.
*/
int main(int argc, char** argv)
{
   if (argc != 2) {
      fprintf(stderr, "Provide one string to generate token listing");
   }
}

#endif
