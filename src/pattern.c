/* SPDX-License-Identifier: ISC */
/* Copyright 2026 Joey Qytyku, Lela Saxton */

#include "shell.h"

#include <assert.h>
#include <stdio.h>

#if TESTING_PATTERN
   #undef  PATTERN_STAR
   #undef  PATTERN_LAB
   #undef  PATTERN_RAB
   #define PATTERN_STAR ((unsigned)'*')
   #define PATTERN_LAB  ((unsigned)'<')
   #define PATTERN_RAB  ((unsigned)'>')
#else
   #define PATTERN_STAR
   #define PATTERN_LAB
   #define PATTERN_RAB
#endif

static int match_pattern(const char* e, const char* t)
{
   /*
     Fundamental base cases:
     1. Anything matches to nothing
     2. nothing never matches to something
     3. Something cannot match to nothing
   */

   if (*e == '*' && e[1] == 0 && *t == 0)
      return 1;

   /*  This has to be checked last because having just one star
      left in the pattern means we do match. In other cases of there
      still being pattern characters left */
   if ((*e == 0 && *t != 0) || (*t == 0 && *e != 0))
      return 0;

   switch (*e)
   {
   case '<': /* Requires at least one option */
      {
         int found = 0;

         while (*++e != '>' && *e != '\0')
            if (*e == *t)
               found = 1;

         return found && *e == '>' && match_pattern(e + 1, t + 1);
      }

   case '*':
      {
         int matched = match_pattern(e + 1, t);

         if (matched)
            return 1;
         else
            return match_pattern(e, t + 1);
      }

   case '\0':
      return 1;

   default:
      if (*e != *t)
         return 0;
      else
         return match_pattern(e + 1, t + 1);
   }
}

/*
   I would prefer to move these to a script instead and have a test harness.
 */
static void test_match_pattern(void)
{
   unsigned tests = 0;
   /* Exact matches */
   /* '*' matching zero characters */
   assert(match_pattern("a*", "a") == 1);
   assert(match_pattern("*a", "a") == 1);
   assert(match_pattern("a*b", "ab") == 1);
   assert(match_pattern("a*b*c", "abc") == 1);

   assert(match_pattern("", "") == 1);
   assert(match_pattern("a", "a") == 1);
   assert(match_pattern("abc", "abc") == 1);
   assert(match_pattern("abcdef", "abcdef") == 1);

   /* Exact-match failures */
   assert(match_pattern("", "a") == 0);
   assert(match_pattern("a", "") == 0);
   assert(match_pattern("a", "b") == 0);
   assert(match_pattern("abc", "ab") == 0);
   assert(match_pattern("abc", "abcd") == 0);
   assert(match_pattern("abc", "abd") == 0);

   /* A single '*' */
   assert(match_pattern("*", "") == 1);
   assert(match_pattern("*", "a") == 1);
   assert(match_pattern("*", "abcdef") == 1);

   /* '*' matching one character */
   assert(match_pattern("a*c", "abc") == 1);
   assert(match_pattern("*b", "ab") == 1);
   assert(match_pattern("a*", "ab") == 1);

   /* '*' matching multiple characters */
   assert(match_pattern("a*f", "abcdef") == 1);
   assert(match_pattern("a*c*f", "abcdef") == 1);
   assert(match_pattern("*f", "abcdef") == 1);
   assert(match_pattern("a*", "abcdef") == 1);
   assert(match_pattern("*c*", "abcdef") == 1);
   assert(match_pattern("a*d*f", "abcdef") == 1);

   /* Leading '*' */
   assert(match_pattern("*abc", "abc") == 1);
   assert(match_pattern("*abc", "xabc") == 1);
   assert(match_pattern("*abc", "xyzabc") == 1);

   assert(match_pattern("*abc", "ab") == 0);
   assert(match_pattern("*abc", "abcd") == 0);
   assert(match_pattern("*abc", "xyzabd") == 0);

   /* Trailing '*' */
   assert(match_pattern("abc*", "abc") == 1);
   assert(match_pattern("abc*", "abcd") == 1);
   assert(match_pattern("abc*", "abcdef") == 1);

   assert(match_pattern("abc*", "ab") == 0);
   assert(match_pattern("abc*", "xabcd") == 0);

   /* '*' in the middle */
   assert(match_pattern("ab*ef", "abef") == 1);
   assert(match_pattern("ab*ef", "abcef") == 1);
   assert(match_pattern("ab*ef", "abcdef") == 1);
   assert(match_pattern("ab*ef", "abXYZef") == 1);

   assert(match_pattern("ab*ef", "abXYZeg") == 0);
   assert(match_pattern("ab*ef", "aXYZef") == 0);
   assert(match_pattern("ab*ef", "abXYZefe") == 0);

   /* Multiple '*' */
   assert(match_pattern("*a*b*c*", "abc") == 1);
   assert(match_pattern("*a*b*c*", "xxaYYbZZcqq") == 1);
   assert(match_pattern("a*b*c", "axybzzc") == 1);
   assert(match_pattern("a*b*c*d", "abcd") == 1);
   assert(match_pattern("a*b*c*d", "aXXbYYcZZd") == 1);

   assert(match_pattern("a*b*c", "acb") == 0);
   assert(match_pattern("a*b*c", "abx") == 0);
   assert(match_pattern("a*b*c*d", "aXXbYYdZZc") == 0);

   /* Backtracking-sensitive cases */
   assert(match_pattern("*a", "aaaa") == 1);
   assert(match_pattern("*ab", "aaab") == 1);
   assert(match_pattern("a*ab", "aaab") == 1);
   assert(match_pattern("a*a", "aaaa") == 1);
   assert(match_pattern("*a*a", "aaaa") == 1);
   assert(match_pattern("*ab*ab", "xxabyyab") == 1);
   assert(match_pattern("ab*bc", "abbc") == 1);
   assert(match_pattern("ab*bc", "abXYZbc") == 1);

   assert(match_pattern("a*ab", "aaaa") == 0);
   assert(match_pattern("*ab*ab", "xxabyyac") == 0);
   assert(match_pattern("ab*bc", "abXYZbd") == 0);

   /*
    * Cases where a greedy implementation must backtrack.
    *
    * '*' cannot simply consume the rest of the target permanently.
    */
   assert(match_pattern("*abc", "abcabc") == 1);
   assert(match_pattern("a*bc", "aXXbcYYbc") == 1);
   assert(match_pattern("*a*b", "aaab") == 1);
   assert(match_pattern("*aba", "ababa") == 1);
   assert(match_pattern("a*aba", "aXababa") == 1);

   /* Ordering matters */
   assert(match_pattern("*a*b*", "xxaxxbxx") == 1);
   assert(match_pattern("*b*a*", "xxaxxbxx") == 0);
   assert(match_pattern("a*c*b", "axcxxb") == 1);
   assert(match_pattern("a*c*b", "axbxxc") == 0);

   assert(match_pattern("*a*a*a*a*a", "aaaaaaaaaaaaaaaa") == 1);
   assert(match_pattern("*a*a*a*a*b", "aaaaaaaaaaaaaaaa") == 0);
   assert(match_pattern("a*a*a*a*a*b", "aaaaaaaaaaaaaaaa") == 0);

   /* Pattern longer than target, but '*' may erase parts */
   assert(match_pattern("a*b*c", "abc") == 1);
   assert(match_pattern("a*b*c*", "abc") == 1);
   assert(match_pattern("*a*b*c*", "abc") == 1);

   assert(match_pattern("a*b*c*d", "abc") == 0);
   assert(match_pattern("*a*b*c*d*", "abc") == 0);

   /* Literal characters around empty matches */
   assert(match_pattern("*a*", "a") == 1);
   assert(match_pattern("*a*", "") == 0);

   /* Case sensitivity, assuming matching is case-sensitive */
   assert(match_pattern("abc", "ABC") == 0);
   assert(match_pattern("A*", "abc") == 0);
   assert(match_pattern("*A*", "abc") == 0);
   assert(match_pattern("*A*", "abAc") == 1);

   /* '*' can match arbitrary characters, including spaces/punctuation */
   assert(match_pattern("*", "hello world") == 1);
   assert(match_pattern("hello*world", "hello world") == 1);
   assert(match_pattern("a*b", "a b") == 1);
   assert(match_pattern("a*b", "a-b") == 1);
   assert(match_pattern("a*b", "a.b") == 1);

   /* Complete-string matching: no implicit prefix/suffix wildcard */
   assert(match_pattern("abc", "xabc") == 0);
   assert(match_pattern("abc", "abcx") == 0);
   assert(match_pattern("abc", "xabcx") == 0);
   assert(match_pattern("bc", "abc") == 0);
   assert(match_pattern("ab", "abc") == 0);

   /* A few longer combinations */
   assert(match_pattern("the*quick*brown*fox",
                   "the quick brown fox") == 1);

   assert(match_pattern("the*quick*brown*fox",
                   "the very quick and very brown fox") == 1);

   assert(match_pattern("the*quick*brown*fox",
                   "the brown quick fox") == 0);

   assert(match_pattern("*quick*brown*",
                   "the quick brown fox") == 1);
}

int main(void)
{
   test_match_pattern();
   puts("PASS: all pattern-matching assertions");
   return 0;
}

/*
   1* in 1234

   > * in 234

*/
