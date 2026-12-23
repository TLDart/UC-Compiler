#ifndef UC_H
#define UC_H

#include <stdbool.h>
#include <stddef.h>

typedef struct { int line, col; } Loc;
typedef struct { const char *text; Loc loc; } Token;

typedef enum {
    Program, Declaration, FuncDeclaration, FuncDefinition, ParamList, ParamDeclaration,
    FuncBody, StatList, If, While, Return, Or, And, Eq, Ne, Lt, Gt, Le, Ge,
    Add, Sub, Mul, Div, Mod, Not, Minus, Plus, Store, Comma, Call, BitWiseAnd,
    BitWiseXor, BitWiseOr, Char, ChrLit, Id, Int, Short, IntLit, Double, RealLit, Void, Null
} Kind;

typedef enum { T_NONE, T_UNDEF, T_VOID, T_CHAR, T_SHORT, T_INT, T_DOUBLE, T_FUNC } Type;
typedef struct Node Node;
typedef struct Symbol Symbol;

struct Node {
    Kind kind;
    Token token;            /* operator, keyword or literal; Call uses callee token */
    Node *child, *last, *next;
    Type type;              /* expression annotation, T_NONE elsewhere */
    Symbol *symbol;         /* resolved Id, including declaration names */
};

struct Symbol {
    const char *name;
    Type type;              /* variable type or function return type */
    bool function, global, param;
    int slot;                /* local LLVM stack slot */
    int arity;
    Type *params;           /* (void) means arity 0 */
    Node *definition;       /* function definition or initialized global */
    Symbol *locals, *next;  /* named parameters and locals in source order */
};

/* All compiler allocations start zeroed and live until the end of the run. */
void *allocate(size_t bytes);
void release_memory(void);
const char *copy_text(const char *text, size_t length);
Node *node(Kind kind, Token token);
Node *append(Node *parent, Node *children); /* appends sibling chain, ignores NULL */
Node *nth(Node *parent, int index);          /* zero-based, NULL if absent */
void diagnostic(Loc loc, const char *format, ...);
extern int errors;
extern int syntax_errors;
extern Node *root;
extern Symbol *globals;

void analyze(Node *program);
void print_tables(void);
const char *type_name(Type type);
const char *symbol_type(Symbol *symbol);
void emit_llvm(Node *program);

#endif
