#include "uc.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Tokens, trees (even discarded productions), and symbols share a lifetime.
 * Use aligned units so any compiler object can follow a string in a block. */
typedef union { void *pointer; long double number; } Unit;
typedef struct Block {
    struct Block *previous;
    size_t remaining;
    Unit data[];
} Block;
static Block *pool;

void *allocate(size_t bytes)
{
    size_t units = bytes / sizeof(Unit) + (bytes % sizeof(Unit) != 0);
    if (!pool || pool->remaining < units) {
        size_t count = units > 1024 ? units : 1024;
        Block *block = calloc(1, sizeof(Block) + count * sizeof(Unit));
        if (!block) {
            perror("uccompiler");
            exit(EXIT_FAILURE);
        }
        block->previous = pool;
        block->remaining = count;
        pool = block;
    }
    pool->remaining -= units;
    return pool->data + pool->remaining;
}

void release_memory(void)
{
    while (pool) {
        Block *previous = pool->previous;
        free(pool);
        pool = previous;
    }
}

const char *copy_text(const char *text, size_t length)
{
    char *result = allocate(length + 1);
    memcpy(result, text, length);
    return result;
}

Node *node(Kind kind, Token token)
{
    Node *result = allocate(sizeof(Node));
    result->kind = kind;
    result->token = token;
    return result;
}

Node *append(Node *parent, Node *children)
{
    if (!children)
        return parent;
    if (parent->last)
        parent->last->next = children;
    else
        parent->child = children;
    while (children->next)
        children = children->next;
    parent->last = children;
    return parent;
}

Node *nth(Node *parent, int index)
{
    Node *child = parent ? parent->child : NULL;
    while (child && index-- > 0)
        child = child->next;
    return child;
}

int errors;

void diagnostic(Loc loc, const char *format, ...)
{
    ++errors;
    printf("Line %d, col %d: ", loc.line, loc.col);
    va_list args;
    va_start(args, format);
    vprintf(format, args);
    va_end(args);
    putchar('\n');
}
