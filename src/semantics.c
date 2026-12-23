#include "uc.h"

#include <stdio.h>
#include <string.h>

Symbol *globals;

const char *type_name(Type type)
{
    static const char *names[] = {
        [T_NONE] = "", [T_UNDEF] = "undef", [T_VOID] = "void",
        [T_CHAR] = "char", [T_SHORT] = "short", [T_INT] = "int",
        [T_DOUBLE] = "double", [T_FUNC] = "function"
    };
    return names[type];
}

const char *symbol_type(Symbol *symbol)
{
    if (!symbol)
        return "undef";
    const char *result = type_name(symbol->type);
    if (!symbol->function)
        return result;

    /* Treat an empty parameter list as a single "void" when printing. */
    const Type empty = T_VOID;
    const Type *params = symbol->arity ? symbol->params : &empty;
    int count = symbol->arity ? symbol->arity : 1;
    size_t length = strlen(result);
    size_t size = length + 3; /* parentheses and terminator */
    for (int i = 0; i < count; ++i)
        size += strlen(type_name(params[i])) + (i != 0);

    char *text = allocate(size);
    memcpy(text, result, length);
    text[length++] = '(';
    for (int i = 0; i < count; ++i) {
        if (i)
            text[length++] = ',';
        const char *name = type_name(params[i]);
        size_t len = strlen(name);
        memcpy(text + length, name, len);
        length += len;
    }
    text[length++] = ')';
    text[length] = '\0';
    return text;
}

void print_tables(void)
{
    puts("===== Global Symbol Table =====");
    for (Symbol *s = globals; s; s = s->next)
        printf("%s\t%s\n", s->name, symbol_type(s));
    putchar('\n');

    for (Symbol *f = globals; f; f = f->next) {
        if (!f->function || !f->definition)
            continue;
        printf("===== Function %s Symbol Table =====\n", f->name);
        printf("return\t%s\n", type_name(f->type));
        for (Symbol *s = f->locals; s; s = s->next)
            printf("%s\t%s%s\n", s->name, type_name(s->type), s->param ? "\tparam" : "");
        putchar('\n');
    }
}

static Type declared_type(Node *specifier)
{
    switch (specifier->kind) {
    case Char:   return T_CHAR;
    case Short:  return T_SHORT;
    case Int:    return T_INT;
    case Double: return T_DOUBLE;
    case Void:   return T_VOID;
    default:     return T_UNDEF;
    }
}

static Symbol *new_symbol(const char *name, Type type)
{
    Symbol *s = allocate(sizeof *s);
    s->name = name;
    s->type = type;
    return s;
}

/* Return the matching entry or the insertion point at the end of the scope.
 * Reusing an entry for a later definition preserves first-declaration order. */
static Symbol **slot(Symbol **scope, const char *name)
{
    while (*scope && strcmp((*scope)->name, name) != 0)
        scope = &(*scope)->next;
    return scope;
}

static void duplicate(Node *id)
{
    diagnostic(id->token.loc, "Symbol %s already defined", id->token.text);
}

static void conflict(Loc loc, const char *got, const char *expected)
{
    diagnostic(loc, "Conflicting types (got %s, expected %s)", got, expected);
}

static const char *annotation(Node *expr)
{
    return expr->type == T_FUNC ? symbol_type(expr->symbol) : type_name(expr->type);
}

static bool integral(Type t)
{
    return t == T_CHAR || t == T_SHORT || t == T_INT;
}

static bool numeric(Type t)
{
    return integral(t) || t == T_DOUBLE;
}

static bool compatible(Type target, Type value)
{
    if (integral(value))
        return numeric(target);
    if (value == T_DOUBLE)
        return target == T_DOUBLE;
    return value == T_VOID && target == T_VOID;
}

static void require_type(Node *value, Type expected)
{
    if (!compatible(expected, value->type))
        conflict(value->token.loc, annotation(value), type_name(expected));
}

static Type expression(Node *expr, Symbol *function);

static Type identifier(Node *id, Symbol *function)
{
    const char *name = id->token.text;
    Symbol *s = function ? *slot(&function->locals, name) : NULL;
    if (!s)
        s = *slot(&globals, name);
    id->symbol = s;
    if (!s) {
        diagnostic(id->token.loc, "Unknown symbol %s", name);
        return T_UNDEF;
    }
    return s->function ? T_FUNC : s->type;
}

static Type call(Node *expr, Symbol *function)
{
    Node *id = expr->child;
    expression(id, function);
    Symbol *callee = expr->symbol = id->symbol;
    int count = 0;
    for (Node *arg = id->next; arg; arg = arg->next) {
        expression(arg, function);
        ++count;
    }

    if (callee && !callee->function) {
        diagnostic(id->token.loc, "Symbol %s is not a function", id->token.text);
        return T_UNDEF;
    }
    int arity = callee ? callee->arity : 0;
    if (count != arity) {
        diagnostic(id->token.loc,
                   "Wrong number of arguments to function %s (got %d, required %d)",
                   id->token.text, count, arity);
    } else if (callee) {
        int i = 0;
        for (Node *arg = id->next; arg; arg = arg->next)
            require_type(arg, callee->params[i++]);
    }
    return callee ? callee->type : T_UNDEF;
}

static Type unary(Node *expr, Symbol *function)
{
    Type t = expression(expr->child, function);
    bool valid = expr->kind == Not ? integral(t) : numeric(t);
    if (!valid)
        diagnostic(expr->token.loc, "Operator %s cannot be applied to type %s",
                   expr->token.text, annotation(expr->child));
    if (expr->kind == Not)
        return T_INT;
    return valid ? t : T_UNDEF;
}

static Type binary(Node *expr, Symbol *function)
{
    Node *left = expr->child, *right = left->next;
    Type a = expression(left, function);
    Type b = expression(right, function);
    bool valid;
    Type result;

    switch (expr->kind) {
    case Store:
        if (left->kind != Id)
            diagnostic(left->token.loc, "Lvalue required");
        valid = numeric(a) && compatible(a, b);
        result = numeric(a) ? a : T_UNDEF;
        break;
    case Comma:
        /* Even a void-valued call can be evaluated for its side effects. */
        expr->symbol = right->symbol;
        return b;
    case Add: case Sub: case Mul: case Div:
        valid = numeric(a) && numeric(b);
        /* The Type enumeration orders numeric types from char to double. */
        result = valid ? (a > b ? a : b) : T_UNDEF;
        break;
    case Eq: case Ne: case Lt: case Gt: case Le: case Ge:
        valid = numeric(a) && numeric(b);
        result = T_INT;
        break;
    default: /* %, bitwise operators and short-circuit logical operators */
        valid = integral(a) && integral(b);
        result = T_INT;
        break;
    }
    if (!valid)
        diagnostic(expr->token.loc, "Operator %s cannot be applied to types %s, %s",
                   expr->token.text, annotation(left), annotation(right));
    return result;
}

static Type expression(Node *expr, Symbol *function)
{
    switch (expr->kind) {
    case Id:                 expr->type = identifier(expr, function); break;
    case ChrLit: case IntLit: expr->type = T_INT; break;
    case RealLit:             expr->type = T_DOUBLE; break;
    case Call:                expr->type = call(expr, function); break;
    case Plus: case Minus: case Not:
        expr->type = unary(expr, function);
        break;
    default:
        expr->type = binary(expr, function);
    }
    return expr->type;
}

static void variable(Node *decl, Symbol *function)
{
    Node *type = decl->child, *id = type->next, *initial = id->next;
    Type t = declared_type(type);

    /* Initializers see the declarations that precede this declarator. */
    if (initial)
        expression(initial, function);
    if (t == T_VOID) {
        /* Grouped declarators share one type token. Report it only once. */
        Node *next = decl->next;
        Loc at = type->token.loc;
        if (!next || next->kind != Declaration ||
            next->child->token.loc.line != at.line || next->child->token.loc.col != at.col)
            diagnostic(at, "Invalid use of void type in declaration");
        return;
    }
    if (initial && initial->type != T_UNDEF)
        require_type(initial, t);

    Symbol **entry = slot(function ? &function->locals : &globals, id->token.text);
    if (!*entry) {
        *entry = new_symbol(id->token.text, t);
        (*entry)->global = !function;
    } else if (function) {
        duplicate(id);
    } else if ((*entry)->function || (*entry)->type != t) {
        conflict(id->token.loc, type_name(t), symbol_type(*entry));
        return;
    } else if (initial && (*entry)->definition) {
        duplicate(id);
        return;
    }
    id->symbol = *entry;
    if (!function && initial)
        (*entry)->definition = decl;
}

static void statement(Node *stmt, Symbol *function)
{
    Node *first = stmt->child;
    switch (stmt->kind) {
    case FuncBody: case StatList:
        for (Node *item = first; item; item = item->next)
            statement(item, function);
        break;
    case Null:
        break;
    case Declaration:
        variable(stmt, function);
        break;
    case Return:
        if (first->kind == Null) {
            if (function->type != T_VOID)
                conflict(stmt->token.loc, "void", type_name(function->type));
        } else {
            expression(first, function);
            require_type(first, function->type);
        }
        break;
    case If: case While:
        expression(first, function);
        require_type(first, T_INT);
        for (Node *body = first->next; body; body = body->next)
            statement(body, function);
        break;
    default:
        expression(stmt, function);
    }
}

static bool parameters(Node *list, Symbol *f)
{
    Node *first = list->child;
    if (first->child->kind == Void && !first->next && !first->child->next)
        return true;

    bool valid = true;
    for (Node *p = first; p; p = p->next) {
        if (valid && p->child->kind == Void) {
            diagnostic(p->child->token.loc, "Invalid use of void type in declaration");
            valid = false;
        }
        ++f->arity;
    }
    f->params = allocate(sizeof *f->params * f->arity);
    int i = 0;
    for (Node *p = first; p; p = p->next) {
        Type t = declared_type(p->child);
        f->params[i++] = t;
        Node *id = p->child->next;
        if (!id || t == T_VOID)
            continue;
        Symbol **entry = slot(&f->locals, id->token.text);
        if (*entry)
            duplicate(id);
        else
            *entry = new_symbol(id->token.text, t);
        id->symbol = *entry;
        id->symbol->param = true;
    }
    return valid;
}

static bool same_signature(Symbol *a, Symbol *b)
{
    if (!a->function || a->type != b->type || a->arity != b->arity)
        return false;
    for (int i = 0; i < a->arity; ++i)
        if (a->params[i] != b->params[i])
            return false;
    return true;
}

static void function_declaration(Node *decl)
{
    Node *id = nth(decl, 1), *list = id->next, *body = list->next;
    Symbol *f = new_symbol(id->token.text, declared_type(decl->child));
    f->function = f->global = true;
    if (!parameters(list, f)) {
        /* Continue checking the body in a private scope. The invalid
         * signature must not become visible to later declarations. */
        if (body)
            statement(body, f);
        return;
    }

    Symbol **entry = slot(&globals, f->name);
    if (!*entry) {
        *entry = f;
    } else if (!same_signature(*entry, f)) {
        conflict(id->token.loc, symbol_type(f), symbol_type(*entry));
    } else if (body && ((*entry)->definition || !strcmp(f->name, "putchar") ||
                        !strcmp(f->name, "getchar"))) {
        duplicate(id);
    } else {
        /* Parameter names belong to this definition, never its prototypes. */
        if (body)
            (*entry)->locals = f->locals;
        f = *entry;
    }
    id->symbol = f;
    if (body) {
        f->definition = decl;
        statement(body, f);
    }
}

void analyze(Node *program)
{
    Symbol *output = new_symbol("putchar", T_INT);
    Symbol *input = new_symbol("getchar", T_INT);
    output->function = output->global = input->function = input->global = true;
    output->arity = 1;
    output->params = allocate(sizeof *output->params);
    output->params[0] = T_INT;
    output->next = input;
    globals = output;

    for (Node *decl = program->child; decl; decl = decl->next) {
        if (decl->kind == Declaration)
            variable(decl, NULL);
        else
            function_declaration(decl);
    }
}
