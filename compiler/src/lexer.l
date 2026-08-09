%{
/* ============================================================
 *  lexer.l  —  PHASE 1 : Lexical Analysis  (flex)
 *  Recognises English and বাংলা keywords, বাংলা identifiers and
 *  বাংলা numerals, and records every token for the UI.
 * ============================================================ */
#include "ast.h"
#include "tokens.h"
#include "parser.tab.h"

int  yycolumn = 1;
static int utf8_len(const char *s);

#define TRACK() do { yylloc_line = yylineno; yylloc_col = yycolumn; \
                     yycolumn += utf8_len(yytext); } while (0)

int yylloc_line = 1, yylloc_col = 1;

#define YY_USER_ACTION  yylloc.first_line = yylloc.last_line = yylineno; \
                        yylloc.first_column = yylloc.last_column = yycolumn;
%}

%option noyywrap
%option yylineno
%option nounput noinput

BN      \xE0[\xA6-\xA7][\x80-\xBF]
BNDIG   \xE0\xA7[\xA6-\xAF]
DIG     ([0-9]|{BNDIG})
LETTER  ([A-Za-z_]|{BN})
ID      {LETTER}({LETTER}|{DIG})*

%%

[ \t\r]+            { yycolumn += yyleng; }
\n                  { yycolumn = 1; }
"//"[^\n]*          { /* line comment */ }
"/*"([^*]|\*+[^*/])*\*+"/"  { for (int i = 0; i < yyleng; i++) if (yytext[i]=='\n') yycolumn = 1; }

{DIG}+"."{DIG}+     { TRACK(); char *d = normalize_digits(yytext);
                      tok_add(yytext, "FLOAT_LITERAL", "", yylloc_line, yylloc_col);
                      yylval.fval = atof(d); free(d); return FLOAT_LIT; }

{DIG}+              { TRACK(); char *d = normalize_digits(yytext);
                      tok_add(yytext, "INT_LITERAL", "", yylloc_line, yylloc_col);
                      yylval.ival = atol(d); free(d); return INT_LIT; }

\"([^"\\\n]|\\.)*\" { TRACK();
                      tok_add(yytext, "STRING_LITERAL", "", yylloc_line, yylloc_col);
                      yytext[yyleng-1] = '\0';
                      yylval.sval = strdup(yytext + 1); return STRING_LIT; }

'([^'\\\n]|\\.)'    { TRACK();
                      tok_add(yytext, "CHAR_LITERAL", "", yylloc_line, yylloc_col);
                      char c = yytext[1];
                      if (c == '\\') {
                        switch (yytext[2]) {
                          case 'n': c = '\n'; break; case 't': c = '\t'; break;
                          case '0': c = '\0'; break; default: c = yytext[2];
                        }
                      }
                      yylval.ival = (long)c; return CHAR_LIT; }

{ID}                { TRACK();
                      const Keyword *k = kw_lookup(yytext);
                      if (k) {
                        int bn = strcmp(k->word, k->english) != 0;
                        tok_add(yytext, "KEYWORD", bn ? k->english : "",
                                yylloc_line, yylloc_col);
                        return k->token;
                      }
                      if (strlen(yytext) >= BHASHAC_IDENT_BYTES) {
                        diag_add("lexical", "error", yylloc_line, yylloc_col,
                                 "Identifier is too long (maximum 127 UTF-8 bytes)",
                                 "Identifier খুব দীর্ঘ (সর্বোচ্চ 127 UTF-8 bytes)");
                      }
                      tok_add(yytext, "IDENTIFIER", "", yylloc_line, yylloc_col);
                      yylval.sval = strdup(yytext);
                      return IDENT; }

"->"                { TRACK(); tok_add(yytext,"OPERATOR","member of pointer",yylloc_line,yylloc_col); return ARROW; }
"=="                { TRACK(); tok_add(yytext,"OPERATOR","equality",yylloc_line,yylloc_col); return EQ; }
"!="                { TRACK(); tok_add(yytext,"OPERATOR","inequality",yylloc_line,yylloc_col); return NE; }
"<="                { TRACK(); tok_add(yytext,"OPERATOR","relational",yylloc_line,yylloc_col); return LE; }
">="                { TRACK(); tok_add(yytext,"OPERATOR","relational",yylloc_line,yylloc_col); return GE; }
"&&"                { TRACK(); tok_add(yytext,"OPERATOR","logical and",yylloc_line,yylloc_col); return AND; }
"||"                { TRACK(); tok_add(yytext,"OPERATOR","logical or",yylloc_line,yylloc_col); return OR; }
"++"                { TRACK(); tok_add(yytext,"OPERATOR","increment",yylloc_line,yylloc_col); return INC; }
"--"                { TRACK(); tok_add(yytext,"OPERATOR","decrement",yylloc_line,yylloc_col); return DEC; }

[-+*/%<>=!&(){}\[\];,.] { TRACK();
                      tok_add(yytext,
                              strchr("(){}[];,.", yytext[0]) ? "PUNCTUATOR" : "OPERATOR",
                              "", yylloc_line, yylloc_col);
                      return yytext[0]; }

#[^\n]*             { /* preprocessor directives are accepted and ignored */
                      tok_add(yytext, "DIRECTIVE", "ignored", yylineno, yycolumn); }

.                   { TRACK();
                      char en[128], bn[160];
                      snprintf(en, sizeof en, "Illegal character '%s'", yytext);
                      snprintf(bn, sizeof bn, "অবৈধ অক্ষর '%s'", yytext);
                      diag_add("lexical", "error", yylloc_line, yylloc_col, en, bn);
                      tok_add(yytext, "UNKNOWN", "illegal", yylloc_line, yylloc_col); }

%%

/* count UTF-8 characters (not bytes) so বাংলা columns stay meaningful */
static int utf8_len(const char *s) {
  int n = 0;
  for (const unsigned char *p = (const unsigned char *)s; *p; p++)
    if ((*p & 0xC0) != 0x80) n++;
  return n;
}
