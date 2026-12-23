#include "uc.h"

#include <stdio.h>
#include <string.h>

#ifndef MILESTONE
#define MILESTONE 4
#endif

int yylex(void);
int yylex_destroy(void);
int yyparse(void);

bool show_tokens, lex_only;
Node *root;
int syntax_errors;

static const char *const labels[] = {
    "Program", "Declaration", "FuncDeclaration", "FuncDefinition", "ParamList",
    "ParamDeclaration", "FuncBody", "StatList", "If", "While", "Return", "Or",
    "And", "Eq", "Ne", "Lt", "Gt", "Le", "Ge", "Add", "Sub", "Mul", "Div",
    "Mod", "Not", "Minus", "Plus", "Store", "Comma", "Call", "BitWiseAnd",
    "BitWiseXor", "BitWiseOr", "Char", "ChrLit", "Id", "Int", "Short", "IntLit",
    "Double", "RealLit", "Void", "Null"
};

static void print_tree(Node *tree, int depth)
{
    for (Node *n = tree; n; n = n->next) {
        for (int i = 0; i < depth; ++i)
            fputs("..", stdout);
        fputs(labels[n->kind], stdout);
        if (n->kind == Id || n->kind == IntLit || n->kind == RealLit || n->kind == ChrLit)
            printf("(%s)", n->token.text);
#if MILESTONE >= 3
        if (n->type != T_NONE)
            printf(" - %s", n->type == T_FUNC ? symbol_type(n->symbol) : type_name(n->type));
#endif
        putchar('\n');
        print_tree(n->child, depth + 1);
    }
}

static void compile(const char *option)
{
    show_tokens = strcmp(option, "-l") == 0;
    lex_only = show_tokens || strcmp(option, "-e1") == 0;
    if (lex_only) {
        while (yylex()) {}
        return;
    }
    if (yyparse() || syntax_errors)
        return;
    if (strcmp(option, "-t") == 0) {
        print_tree(root, 0);
        return;
    }
    if (strcmp(option, "-e2") == 0)
        return;
#if MILESTONE >= 3
    bool tables = strcmp(option, "-s") == 0;
    if (errors && !tables)
        return;
    analyze(root);
    if (tables) {
        print_tables();
        print_tree(root, 0);
        return;
    }
#if MILESTONE == 4
    if (!errors && strcmp(option, "-e3") != 0)
        emit_llvm(root);
#endif
#endif
}

int main(int argc, char **argv)
{
    compile(argc > 1 ? argv[1] : "");
    yylex_destroy();
    release_memory();
    /* A short result can stay buffered until after the exit status is set. */
    fflush(stdout);
    return ferror(stdout) ? 1 : 0;
}
