/* Exercise the common and semantic helpers independently from the parser.
 * Only this test executable redirects calloc in the compiler sources. */
#undef calloc
#include "uc.h"

#include <assert.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>

static bool fail_allocation;

void *test_calloc(size_t count, size_t size)
{
    if (fail_allocation) {
        errno = ENOMEM;
        return NULL;
    }
    return calloc(count, size);
}

static void tree_links(void)
{
    Node *body = node(FuncBody, (Token){0});
    Node *a = node(Return, (Token){0});
    Node *b = node(Null, (Token){0});
    Node *c = node(Null, (Token){0});
    a->next = b;
    append(body, a);
    assert(body->last == b);
    append(body, NULL);
    append(body, c);
    assert(nth(NULL, 0) == NULL);
    assert(nth(body, 0) == a && nth(body, 1) == b && nth(body, 2) == c);
    assert(body->last == c && nth(body, 3) == NULL);
}

static void missing_types(void)
{
    /* A defensive case the grammar cannot produce. A missing type must
     * never silently create an int variable in the symbol table. */
    Node *program = node(Program, (Token){0});
    Node *decl = node(Declaration, (Token){0});
    Node *id = node(Id, (Token){"untyped", {1, 1}});
    append(decl, node(Null, (Token){0}));
    append(decl, id);
    append(program, decl);
    analyze(program);
    assert(id->symbol && id->symbol->type == T_UNDEF);
    assert(strcmp(symbol_type(id->symbol), "undef") == 0);
    assert(strcmp(symbol_type(NULL), "undef") == 0);
}

int main(int argc, char **argv)
{
    if (argc == 2 && !strcmp(argv[1], "oom")) {
        fail_allocation = true;
        allocate(1);
        return 2;  /* allocate must report the error and exit first */
    }
    tree_links();
    missing_types();
    release_memory();
    assert(strcmp(copy_text("abcXYZ", 3), "abc") == 0);
    release_memory();
    return 0;
}
