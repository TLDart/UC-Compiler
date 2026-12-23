%{
#include "uc.h"

int yylex(void);
void yyerror(const char *message);
extern Token current_token;

static Node *binary(Kind kind, Token op, Node *left, Node *right)
{
    Node *result = node(kind, op);
    append(result, left);
    return append(result, right);
}

static Node *variable(Node *type, Token name, Node *initializer)
{
    Node *decl = binary(Declaration, name, type, node(Id, name));
    return append(decl, initializer);
}

/* Empty statements disappear from lists, but required children keep their slot. */
static Node *required(Node *statement, Token keyword)
{
    return statement ? statement : node(Null, keyword);
}

static Node *conditional(Token keyword, Node *test, Node *yes, Node *no)
{
    Node *result = binary(If, keyword, test, required(yes, keyword));
    return append(result, required(no, keyword));
}
%}

%union {
    Token tok;
    Node *tree;
    struct { Node *first, *last; } list;
}

%token <tok> ID INTLIT CHRLIT REALLIT RESERVED
%token <tok> CHAR ELSE WHILE IF INT SHORT DOUBLE RETURN VOID
%token <tok> BITWISEAND BITWISEOR BITWISEXOR AND ASSIGN MUL COMMA DIV EQ GE GT
%token <tok> LBRACE LE LPAR LT MINUS MOD NE NOT OR PLUS RBRACE RPAR SEMI

%nonassoc IF
%nonassoc ELSE
%right ASSIGN
%left OR
%left AND
%left BITWISEOR
%left BITWISEXOR
%left BITWISEAND
%left EQ NE
%left LT GT LE GE
%left PLUS MINUS
%left MUL DIV MOD
%nonassoc NOT

%type <tree> program external header parameters parameter type initializer
%type <tree> body statement block optional_expression expression assignment arguments
%type <list> variables

%%

program
    : external         { root = $$ = append(node(Program, (Token){0}), $1); }
    | program external { $$ = append($1, $2); }
    ;

external
    : variables SEMI   { $$ = $1.first; }
    | header SEMI      { $$ = $1; }
    | header body RBRACE
        { $1->kind = FuncDefinition; $$ = append($1, $2); }
    | header body error RBRACE { $$ = NULL; }
    | error SEMI       { $$ = NULL; }
    ;

header
    : type ID LPAR parameters RPAR
        { $$ = append(binary(FuncDeclaration, $2, $1, node(Id, $2)), $4); }
    ;

parameters
    : parameter                  { $$ = append(node(ParamList, $1->token), $1); }
    | parameters COMMA parameter { $$ = append($1, $3); }
    ;

parameter
    : type    { $$ = append(node(ParamDeclaration, $1->token), $1); }
    | type ID { $$ = binary(ParamDeclaration, $1->token, $1, node(Id, $2)); }
    ;

type
    : CHAR   { $$ = node(Char, $1); }
    | SHORT  { $$ = node(Short, $1); }
    | INT    { $$ = node(Int, $1); }
    | DOUBLE { $$ = node(Double, $1); }
    | VOID   { $$ = node(Void, $1); }
    ;

/* Split a grouped declaration into siblings. Each owns a distinct type node. */
variables
    : type ID initializer
        { $$.first = $$.last = variable($1, $2, $3); }
    | variables COMMA ID initializer
        {
            Node *type = $1.first->child;
            $$.first = $1.first;
            $$.last = $1.last->next = variable(node(type->kind, type->token), $3, $4);
        }
    ;

initializer
    : /* empty */       { $$ = NULL; }
    | ASSIGN assignment { $$ = $2; }
    ;

/* Only the outermost braces of a function allow declarations. */
body
    : LBRACE              { $$ = node(FuncBody, $1); }
    | body variables SEMI { $$ = append($1, $2.first); }
    | body statement      { $$ = append($1, $2); }
    ;

block
    : LBRACE          { $$ = node(StatList, $1); }
    | block statement { $$ = append($1, $2); }
    ;

statement
    : optional_expression SEMI           { $$ = $1; }
    | block RBRACE
        { $$ = $1->child == $1->last ? $1->child : $1; }
    | IF LPAR expression RPAR statement %prec IF
        { $$ = conditional($1, $3, $5, NULL); }
    | IF LPAR expression RPAR statement ELSE statement
        { $$ = conditional($1, $3, $5, $7); }
    | WHILE LPAR expression RPAR statement
        { $$ = binary(While, $1, $3, required($5, $1)); }
    | RETURN optional_expression SEMI
        { $$ = append(node(Return, $1), required($2, $1)); }
    | error SEMI         { $$ = NULL; }
    | block error RBRACE { $$ = NULL; }
    ;

optional_expression
    : /* empty */ { $$ = NULL; }
    | expression  { $$ = $1; }
    ;

/* Commas separate arguments and declarators unless protected by parentheses. */
expression
    : assignment                  { $$ = $1; }
    | expression COMMA assignment { $$ = binary(Comma, $2, $1, $3); }
    ;

assignment
    : assignment ASSIGN assignment     { $$ = binary(Store, $2, $1, $3); }
    | assignment OR assignment         { $$ = binary(Or, $2, $1, $3); }
    | assignment AND assignment        { $$ = binary(And, $2, $1, $3); }
    | assignment BITWISEOR assignment  { $$ = binary(BitWiseOr, $2, $1, $3); }
    | assignment BITWISEXOR assignment { $$ = binary(BitWiseXor, $2, $1, $3); }
    | assignment BITWISEAND assignment { $$ = binary(BitWiseAnd, $2, $1, $3); }
    | assignment EQ assignment         { $$ = binary(Eq, $2, $1, $3); }
    | assignment NE assignment         { $$ = binary(Ne, $2, $1, $3); }
    | assignment LT assignment         { $$ = binary(Lt, $2, $1, $3); }
    | assignment GT assignment         { $$ = binary(Gt, $2, $1, $3); }
    | assignment LE assignment         { $$ = binary(Le, $2, $1, $3); }
    | assignment GE assignment         { $$ = binary(Ge, $2, $1, $3); }
    | assignment PLUS assignment       { $$ = binary(Add, $2, $1, $3); }
    | assignment MINUS assignment      { $$ = binary(Sub, $2, $1, $3); }
    | assignment MUL assignment        { $$ = binary(Mul, $2, $1, $3); }
    | assignment DIV assignment        { $$ = binary(Div, $2, $1, $3); }
    | assignment MOD assignment        { $$ = binary(Mod, $2, $1, $3); }
    | PLUS assignment %prec NOT        { $$ = append(node(Plus, $1), $2); }
    | MINUS assignment %prec NOT       { $$ = append(node(Minus, $1), $2); }
    | NOT assignment                   { $$ = append(node(Not, $1), $2); }
    | ID                               { $$ = node(Id, $1); }
    | INTLIT                           { $$ = node(IntLit, $1); }
    | REALLIT                          { $$ = node(RealLit, $1); }
    | CHRLIT                           { $$ = node(ChrLit, $1); }
    | LPAR expression RPAR             { $$ = $2; }
    | ID LPAR RPAR                     { $$ = append(node(Call, $1), node(Id, $1)); }
    | arguments RPAR                   { $$ = $1; }
    | ID LPAR error RPAR               { $$ = NULL; }
    | LPAR error RPAR                  { $$ = NULL; }
    ;

arguments
    : ID LPAR assignment         { $$ = binary(Call, $1, node(Id, $1), $3); }
    | arguments COMMA assignment { $$ = append($1, $3); }
    ;

%%

void yyerror(const char *message)
{
    ++syntax_errors;
    diagnostic(current_token.loc, "%s: %s", message, current_token.text);
}
