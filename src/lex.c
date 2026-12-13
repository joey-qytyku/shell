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

#include <stdarg.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>

#include <setjmp.h>
#include <assert.h>
#include <ctype.h>
#include <limits.h>

#ifndef DIR_SEP
/* Char in a define is bad practice? */
#define DIR_SEP '/'
#endif

/* Handle the path separator with ternary */
#define I (nocc_int>>8),
#define S (nocc_any_sym_no_ds>>8),
#define P (nocc_one_char_patrn>>8),

#define F (DIR_SEP == '/' ? nocc_ds : nocc_any_sym_no_ds>>8),
#define B (DIR_SEP == '\\'? nocc_ds : nocc_any_sym_no_ds>>8),
#define D (DIR_SEP == '.' ? nocc_ds : nocc_any_sym_no_ds>>8),

/* Single-character delimiter, REMOVE? */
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
/*3_*/I  I  I  I  I  I  I  I  I  I  S  0, 0, S  0, P
/*4_*/0, S  S  S  S  S  S  S  S  S  S  S  S  S  S  S
/*5_*/S  S  S  S  S  S  S  S  S  S  S  0, B  0, 0, S
/*6_*/0, S  S  S  S  S  S  S  S  S  S  S  S  S  S  S
/*7_*/S  S  S  S  S  S  S  S  S  S  S  0, 0, 0, S  0,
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

/* Where token text is stored, allocated in lex() */
static unsigned short* g_token_text_buff = 0;
static unsigned short* g_read_head = 0;

/* The character that was peeked. Any call to peek() must be followed by
   eat(). */
static unsigned short g_peeked_char = 0;

/* Updated by eat() */
static unsigned g_line;
static unsigned g_col;

/* Context to jump to in case of lexer error */
static jmp_buf g_restore_on_err;

#define MSTK_LEN 64U
static struct token* g_match_stack[MSTK_LEN] = {0};

/* The SP wraps back to -1U when stack is empty.
   We check for this BEFORE pop, and check that it isn't equal to MSTK_LEN
   before push. */
static unsigned g_match_sp = -1U;

/* FLAG: I should add 1 to the column, because eating only occurs
   if lexing is okay. */
static void lex_err(const char* fmt, ...)
{
   va_list vl;
   va_start(vl, fmt);
   fprintf(stderr, "E[%3u|%2u] ", g_line, g_col);
   vfprintf(stderr, fmt, vl);
   va_end(vl);
   longjmp(g_restore_on_err, 1);
}

/*
   Returns the character that is next to be examined.
   Can be called at any stage of the lexer once
   Characters must be peeked before eating.
   Globals modified:
   - g_peeked_char

   This function is idempotent. It does not affect line/col numbers at all.
   FLAG: Will column numbers be wrong?
*/
static unsigned short peek(void)
{
   g_peeked_char = *g_read_head;
}

/*
   Eats a character after it has been peeked. It must be peeked first.
   Otherwise a trap occurs in debug builds.
   Line and column are updated here.

   eating should not occur in a trap state or occur unconditionally.
*/
static void eat(void)
{
   assert(g_read_head);

   /* Disallow eating EOF, it should not happen normally */
   assert(g_peeked_char != 0);

   /* Disallow eating raw whitespace or newlines */
   assert(g_peeked_char == '\n');
   assert(g_peeked_char == ' ');

   /* Append the peeked character in the token text buffer. */
   *g_token_text_buff++ = g_peeked_char;

   /* Advance the read head, this is what peek() will return next */
   g_read_head++;
}

/*
   Ignores the upcoming character in the stream.
   Works like eat() but it does not append to the token text buffer.
   Used to ignore insignificant whitespace and single-char delims.
   Newlines are prohibited from being eaten.
   They must be encoded as symbols withing string literals or escapes.
*/
static void ignore(void)
{
   /* We cannot ignore EOF, obviously. It must be diagnosed when it occurs. */
   assert(g_peeked_char != 0);

   if (g_peeked_char == '\n') {
      g_line++;
      g_col = 0;
   }
   g_col++;

   g_read_head++;
   g_peeked_char = 0;
}

static unsigned subtok(void)
{
   #define XSIT_CHAR(LABEL, CHAR) \
      do {\
         if (peek() == (CHAR)) {\
            eat(); \
            goto LABEL; \
         } \
      } while (0)

   #define XSIT_NOCC(LABEL, NOCC_FLAGS) \
      do { \
         if ((peek()<<8) & (NOCC_FLAGS)) { \
            eat(); \
            goto LABEL; \
         } \
      } while(0)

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
      /* FLAG: I can introduce better syntax rules, maybe later. */
      eat()

   case nocc_ds:
      eat();
      return seq_sym;
   }

   XSIT_CHAR(q1,  '$');
   XSIT_CHAR(q12, '[');
   XSIT_CHAR(q12, '<');
   XSIT_CHAR(q1,  '{');

   if (peek() == '"') {
      assert(0);
      ignore(); /* Don't add to the token */
      // while ()
   }

   lex_err("Unexpected character '%c'.\n", peek() & 0xFF);

   /* --------------------- */
q1:
   XSIT_NOCC(q1a, nocc_any_sym_no_ds | nocc_int);
   lex_err("Invalid variable sequence.\n");
q1a:
   XSIT_NOCC(q1a, nocc_any_sym_no_ds | nocc_int);
   return seq_var;

   /*-- Alternatives in the {} patterns --*/
q4:
   /* Does the option start with $? */
   XSIT_CHAR(q5,'$');
   XSIT_NOCC(q7, nocc_any_sym_no_ds|nocc_ds|nocc_int);
   lex_err("TODO msg\n");

q5: /* After we have seen a dollar sign */
   /* Followed immediately by a varchar */
   XSIT_NOCC(q5a, nocc_any_sym_no_ds|nocc_int);
q5a:
   XSIT_CHAR(q10, '{');
   lex_err("Invalid variable substitution in {} pattern\n");
q6:
   XSIT_NOCC(q7, nocc_ds);
   XSIT_CHAR(q8, '|');
   XSIT_CHAR(accept_pattern, '}');
   lex_err("Unexpected character.");
q7:
   XSIT_NOCC(q7, nocc_any_sym_no_ds|nocc_ds|nocc_int);
   XSIT_CHAR(q8,'|');
   XSIT_CHAR(accept_pattern,'}');
   lex_err("Syntax error.\n");
q8:
   XSIT_CHAR(accept_pattern, '}');
   /* This is different from the schematic. q4 handles every option
      substring, so we jump there if we aren't done.
      We don't eat the character. */
   goto q4;
q10:
   XSIT_NOCC(q10a, nocc_any_sym_no_ds|nocc_int);
   lex_err("Malformed variable name in pattern.\n");
q10a:
   XSIT_NOCC(q10a, nocc_any_sym_no_ds|nocc_int);
   XSIT_CHAR(q11,'}');
q11:
   XSIT_NOCC(q7, nocc_any_sym_no_ds|nocc_ds|nocc_int);
q12:
   /* This is fine, but maybe I can allow spaces? */
   XSIT_NOCC(q13, nocc_any_sym_no_ds|nocc_ds|nocc_int);
q13:
   XSIT_NOCC(q13, nocc_any_sym_no_ds|nocc_ds|nocc_int);
   XSIT_CHAR(accept_pattern, '>');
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

   if (g_match_sp >= MSTK_LEN) {
      lex_err("Matching stack overflowed.\n", MSTK_LEN);
   }

   g_match_stack[g_match_sp++] = tk;
}

/*
   `expect_type` is the opening token type.
   For example, pop_mstk(T_lpar) means we expect to close a () block.

   `closing` is a pointer to the closing token in the token list.
*/
static void pop_mstk(unsigned expect_type, struct token* closing)
{
   struct token* match;

   /* If stack is empty, error. */
   if (g_match_sp == UINT_MAX) {
      lex_err("Balance error\n");
   }

   /* The closing ] or ) matches with top of the stack. */
   match = g_match_stack[g_match_sp];

   /* Set the relative offset in the opening ( or [  */
   match->rel_off_or_match = closing - match;

   /* Set it to NULL to pop */
   g_match_stack[g_match_sp] = NULL;
   g_match_sp--;

   if (match->type != expect_type) {
      lex_err("Incorrect closing character\n");
   }
}

static unsigned short* encode_input(const char* src, size_t sizeof_src)
{
   unsigned short* to = malloc(sizeof_src * 2);

   enum {
      NONE,
      IN_DQSTR,
      IN_SQSTR
   } str_lit_stat = NONE;

   while (*src != 0) {
      switch (*src)
      {
      case '^':
         /* NOTE: It is possible to escape any byte, even 0
            because it is encoded as a symbol. */
         src++;
         switch (*src)
         {
         case '0':
         case '1':
         case '2':
         case '3':
         case '4':
         case '5':
         case '6':
         case '7':
         case '8':
         case '9':
         case 'A':
         case 'B':
         case 'C':
         case 'D':
         case 'E':
         case 'F':
            /* FLAG: find a faster way to do this, fine for now. */
            if (isdigit(src[1]) || (src[2] >= 'A' && src[3] <= 'F')) {
               *to++ = (unsigned short)strtoul(src + 1, &src, 16);
            }
            else {
               lex_err("Invalid character in escape sequence.\n");
            }
            break;

         case 'a': case 'b': case 'c': case 'd': case 'e': case 'f':
            /* Hex codes must be captialized */
            lex_err("Hexadecimal escapes must be capitalized.\n");

         case '|': case '$': case ';': case '[': case ']':
         case '(': case ')': case '*': case '?': case '%':
            *to++ =  nocc_any_sym_no_ds | *src;
            break;
         case '^':
            *to++ = (nocc_any_sym_no_ds) | (unsigned)'^';
            break;

         default:
            lex_err("Unrecognized escape %c", *src & 0xFF);
         }
         break;

      case '"':
         /* Single quote literals can encode any number of these. */
         if (str_lit_stat == IN_SQSTR) {
            *to++ = (type_tab[*src++] << 8) | '"';
         }
         else if (str_lit_stat==IN_DQSTR) { /* Did we get the closing one? */
            str_lit_stat = NONE;
            *to++ = '"';
            src++;
         }
         else {
            str_lit_stat = IN_DQSTR;
            *to++ = '"';
            src++;
         }
         break;

      case '#':
         /* Skip comments until EOF or newline. */
         do src++;
         while (*src != 0 && *src != '\n');

      default:
         /* If not in a string literal, encode in the normal way.
            Otherwise, any character that is zero in table can be inserted
            as a symbol, including whitespace. */
         if (str_lit_stat == NONE) {
            *to++ = (type_tab[*src] << 8) | *src;
            src++;
         }
         else {
            *to++ = nocc_any_sym_no_ds | *src;
         }
      }
   }

   return to;
}

/* in_len includes nul term for EOF. */
struct program lex(char* in_str, size_t in_len)
{
   /* Encoded data is not the token text! It will contain things that are
      not kept in the tokens, like extraneous spaces quotation marks */
   unsigned short*   encoded_data   = encode_input(in_str, in_len);
   struct token*     tokens         = malloc(in_len * sizeof(struct token));
   struct program    prog           = { tokens, NULL };
   size_t t_ix;

   assert(in_str[in_len-1] == 0 && "EOF character not found in input.");

   /* Read head points to the start of file contents.
      It is moved forward */
   g_read_head = encoded_data;

   g_line = 1;
   g_col = 1;

   /* This is where we write token text. Value zero terminates tokens. */
   prog.token_text = g_token_text_buff = malloc((in_len + 1) * 2);

   if (setjmp(g_restore_on_err)) {
      struct program p = { 0 };
      fprintf(stderr, "Lexical error.\n");
      return p;
   }

   if (!(encoded_data && prog.tokens && prog.token_text))
      lex_err("Could not allocate memory.\n");

   encode_input(in_str, in_len);

   /* Allocate eenough space for all tokens in the input */
   tokens = malloc(sizeof(struct token) * (in_len + 1));

   /* First one is T_SOF. */
   tokens[0].type = T_SOF;

   /*
      - Iterate through the input
      - Match delimiters to their token type
      - Ignore whitespace
      - Otherwise, subtokenize
      (how do we know that we are done?)

      There are no longer any escape sequences in the text.
   */
   for (t_ix = 1;;) {
      unsigned short ch = peek();
      struct token next_tok;

      /* FLAG: We need to use the match stack for ()[] */

      switch (ch)
      {
      case 0:
         next_tok.type = T_EOF;
         break;
      case '[':
         next_tok.type = T_lsb;
         push_mstk(tokens + t_ix);
         break;
      case ']':
         next_tok.type = T_rsb;
         break;
      case '(':
         next_tok.type = T_lpar;
         break;
      case ')':
         next_tok.type = T_rpar;
         break;


      case ';': next_tok.type = T_semi;
         break;
      case ' ':
         ignore(); /* Insignificant whitespace is pruned out */
         break;

      case '\n':
         eat();
         next_tok.type = T_nl;

         while (peek() == '\n')
            ignore();
         break;

      default: ;
         // next_tok.type = tokenize();
      }

      tokens[t_ix].col = g_col;
      tokens[t_ix].line = g_line;

      t_ix++;

      if (next_tok.type == T_EOF)
         break;
   }

   free(encoded_data);
}

#ifdef TESTING_SHELL90

const char* tok2str(unsigned ttype)
{
   switch (ttype)
   {
   case T_str:    return "T_str";
   case T_sym:    return "T_sym";
   case T_bar:    return "T_bar";
   case T_var:    return "T_var";
   case T_patrn:  return "T_patrn";
   case T_lpar:   return "T_lpar";
   case T_rpar:   return "T_rpar";
   case T_lsb:    return "T_lsb";
   case T_rsb:    return "T_rsb";
   case T_nl:     return "T_nl";
   case T_semi:   return "T_semi";
   case T_amp:    return "T_amp";
   case T_SOF:    return "T_SOF";
   case T_EOF:    return "T_EOF";
   }
}

/*
   First argument is the string to return the token listing of.
   The result is a newline-separated list of token types.
   See lex.h for their definitions.

   Each is separated by a space

   Example use in UNIX shell.

      ./test-lex '
      defn f [x y] (
         add $x $y
      )'

   Expected output would be:

   T_nl T_sym T_sym T_lsb T_sym T_sym T_lpar T_nl T_sym T_var T_var T_nl T_rpar

   Beware of the handling of newlines in the shell.
   The single quote writes them literally.
   Also, remember that Shell/90 merges \n+ to match T_nl.
*/
int main(int argc, char** argv)
{
   if (argc != 2) {
      fprintf(stderr, "Provide one string to generate token listing");
   }

   {
      const struct program prog = lex(argv[1], strlen(argv[1])+1);
      struct token* t = prog.tokens;

      if (t == NULL) {
         return EXIT_FAILURE;
      }

      do {
         printf("%s ", tok2str(t->type));
         t++;
      } while (t->type != T_EOF);
   }

   return EXIT_SUCCESS;
}

#endif
