/*
 * UC 2020/21 project by Duarte Dias (2018293526) and Miguel Rabuge (2018293728).
 * New implementation by OpenAI Codex for the UC-Compiler repository.
 */
%option noyywrap noinput nounput never-interactive nodefault
%x COMMENT

%{
#include <stdio.h>
#include <string.h>

/* The first milestone must build from just this lex file. */
#ifdef LEX_ONLY
typedef struct { int line, col; } Loc;
static int show_tokens;
#define report(at, ...) do { \
    printf("Line %d, col %d: ", (at).line, (at).col); \
    printf(__VA_ARGS__); putchar('\n'); \
} while (0)
#define deliver(kind) return 1
#else
#include "uc.h"
#include "y.tab.h"
Token current_token;
extern bool show_tokens, lex_only;
#define report diagnostic
#define deliver(kind) do { \
    if (!lex_only) { \
        current_token = (Token){copy_text(yytext, yyleng), start}; \
        yylval.tok = current_token; \
    } \
    return kind; \
} while (0)
#endif

static Loc cursor = {1, 1}, start, comment;
#define YY_USER_ACTION start = cursor; cursor.col += yyleng;

#define simple(kind) do { \
    if (show_tokens) puts(#kind); \
    deliver(kind); \
} while (0)
#define valued(kind) do { \
    if (show_tokens) printf(#kind "(%s)\n", yytext); \
    deliver(kind); \
} while (0)
%}

newline     (\r\n|\r|\n)
reserved    auto|break|case|const|continue|default|do|enum|extern|float|for|goto|inline|long|register|restrict|signed|sizeof|static|struct|switch|typedef|union|unsigned|volatile|_Bool|_Complex|_Imaginary
exponent    [eE][+-]?[0-9]+
fraction    ([0-9]+"."[0-9]*|"."[0-9]+)
escape      \\([nt\\'\"]|[0-7]{1,3})
plain       [^'\\\r\n]
unit        ({plain}|\\[^\r\n])

%%
[ \t]+                    ;
"//"[^\r\n]*              ;
"/*"                      { comment = start; BEGIN(COMMENT); }
<COMMENT>"*/"             { BEGIN(INITIAL); }
<COMMENT>[^*\r\n]+        ;
<COMMENT>"*"              ;
<*>{newline}              { cursor.line++; cursor.col = 1; }
<COMMENT><<EOF>>          { report(comment, "unterminated comment"); BEGIN(INITIAL); }
<INITIAL><<EOF>>          {
#ifndef LEX_ONLY
                              current_token = (Token){"", cursor};
#endif
                              return 0;
                          }

"char"                    simple(CHAR);
"else"                    simple(ELSE);
"while"                   simple(WHILE);
"if"                      simple(IF);
"int"                     simple(INT);
"short"                   simple(SHORT);
"double"                  simple(DOUBLE);
"return"                  simple(RETURN);
"void"                    simple(VOID);
{reserved}|"["|"]"|"++"|"--"    valued(RESERVED);
[a-zA-Z_][a-zA-Z_0-9]*    valued(ID);

{fraction}{exponent}?|[0-9]+{exponent}    valued(REALLIT);
[0-9]+                    valued(INTLIT);
'({plain}|{escape})'      valued(CHRLIT);
'{unit}*'                 { report(start, "invalid char constant (%s)", yytext); }
'{unit}*\\?               { report(start, "unterminated char constant"); }

"&"                       simple(BITWISEAND);
"|"                       simple(BITWISEOR);
"^"                       simple(BITWISEXOR);
"&&"                      simple(AND);
"="                       simple(ASSIGN);
"*"                       simple(MUL);
","                       simple(COMMA);
"/"                       simple(DIV);
"=="                      simple(EQ);
">="                      simple(GE);
">"                       simple(GT);
"{"                       simple(LBRACE);
"<="                      simple(LE);
"("                       simple(LPAR);
"<"                       simple(LT);
"-"                       simple(MINUS);
"%"                       simple(MOD);
"!="                      simple(NE);
"!"                       simple(NOT);
"||"                      simple(OR);
"+"                       simple(PLUS);
"}"                       simple(RBRACE);
")"                       simple(RPAR);
";"                       simple(SEMI);
.                         { report(start, "illegal character (%s)", yytext); }
%%
#ifdef LEX_ONLY
int main(int argc, char **argv) {
    show_tokens = argc > 1 && strcmp(argv[1], "-l") == 0;
    while (yylex()) {}
    return yylex_destroy();
}
#endif
