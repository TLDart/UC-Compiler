/* Translate the checked UC tree to textual LLVM IR. */
#include "uc.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Keep values in numeric form until the instruction is printed. */
typedef struct {
    enum { Integer, FloatBits, Register, Argument } kind;
    uint64_t value;
} Operand;

static int next_reg, next_block, current_block;
static Type return_type;

static Operand expression(Node *n);
static bool statement(Node *n);

static const char *ir_type(Type t)
{
    if (t == T_VOID)
        return "void";
    return t == T_DOUBLE ? "double" : "i32";
}

static const char *zero(Type t)
{
    return t == T_DOUBLE ? "0.0" : "0";
}

static void print_operand(Operand x)
{
    if (x.kind == FloatBits) {
        printf("0x%016" PRIX64, x.value);
        return;
    }
    if (x.kind == Register)
        fputs("%r", stdout);
    else if (x.kind == Argument)
        fputs("%arg", stdout);
    printf("%" PRIu64, x.value);
}

static Operand begin_instruction(void)
{
    Operand result = {Register, next_reg++};
    fputs("  ", stdout);
    print_operand(result);
    fputs(" = ", stdout);
    return result;
}

static Operand unary_instruction(const char *prefix, Operand x, const char *suffix)
{
    Operand result = begin_instruction();
    fputs(prefix, stdout);
    print_operand(x);
    puts(suffix);
    return result;
}

static Operand binary_instruction(const char *op, const char *type, Operand a, Operand b)
{
    Operand result = begin_instruction();
    printf("%s %s ", op, type);
    print_operand(a);
    fputs(", ", stdout);
    print_operand(b);
    putchar('\n');
    return result;
}

static void label(int block)
{
    current_block = block;
    printf("b%d:\n", block);
}

static void begin_body(Type type)
{
    return_type = type;
    next_reg = next_block = 0;
    puts(" {");
    label(next_block++);
}

static void jump(int dest)
{
    printf("  br label %%b%d\n", dest);
}

static void branch(Operand test, int yes, int no)
{
    fputs("  br i1 ", stdout);
    print_operand(test);
    printf(", label %%b%d, label %%b%d\n", yes, no);
}

static unsigned character(const char *s)
{
    if (s[1] != '\\')
        return (unsigned char)s[1];
    switch (s[2]) {
    case 'n': return '\n';
    case 't': return '\t';
    case '\\': case '\'': case '"': return s[2];
    default: return (unsigned)strtoul(s + 2, NULL, 8);
    }
}

static Operand literal(Node *n)
{
    const char *s = n->token.text;
    if (n->kind == RealLit) {
        /* LLVM's hexadecimal spelling preserves the exact binary64 value,
         * including inputs with exponents outside the normal range. */
        double number = strtod(s, NULL);
        uint64_t bits;
        memcpy(&bits, &number, sizeof bits);
        return (Operand){FloatBits, bits};
    }
    uint32_t value = 0;
    if (n->kind == ChrLit) {
        /* Character constants have type int after signed byte promotion. */
        value = (uint32_t)(int8_t)character(s);
    } else {
        while (*s)
            value = value * 10 + (*s++ - '0');
    }
    return (Operand){Integer, value};
}

/* Signed char and short use i32 storage and calling convention. Narrow only
 * at assignment, argument and return boundaries, after arithmetic promotion. */
static Operand as_type(Node *n, Type target)
{
    Operand x = expression(n);
    if (target == T_DOUBLE && n->type != T_DOUBLE)
        return unary_instruction("sitofp i32 ", x, " to double");
    if (target == T_CHAR || target == T_SHORT) {
        Operand shift = {Integer, target == T_CHAR ? 24 : 16};
        x = binary_instruction("shl", "i32", x, shift);
        return binary_instruction("ashr", "i32", x, shift);
    }
    return x;
}

static void address(Symbol *s)
{
    printf("%s* ", ir_type(s->type));
    if (s->global)
        printf("@%s\n", s->name);
    else
        printf("%%v%d\n", s->slot);
}

static void store(Symbol *s, Operand value)
{
    printf("  store %s ", ir_type(s->type));
    print_operand(value);
    fputs(", ", stdout);
    address(s);
}

static Operand call(Node *n)
{
    Symbol *f = n->child->symbol;
    /* Finish all arguments before printing the call. Each argument can
     * introduce its own instructions, calls and branches. */
    Operand *args = f->arity ? allocate(f->arity * sizeof *args) : NULL;
    Node *arg = n->child->next;
    for (int i = 0; i < f->arity; i++, arg = arg->next)
        args[i] = as_type(arg, f->params[i]);

    Operand result = {0};
    if (f->type == T_VOID)
        fputs("  ", stdout);
    else
        result = begin_instruction();
    printf("call %s @%s(", ir_type(f->type), f->name);
    for (int i = 0; i < f->arity; i++) {
        printf("%s%s ", i ? ", " : "", ir_type(f->params[i]));
        print_operand(args[i]);
    }
    puts(")");
    return result;
}

static Operand boolean(Operand bit)
{
    return unary_instruction("zext i1 ", bit, " to i32");
}

static Operand condition(Node *n)
{
    Operand x = expression(n);
    return binary_instruction("icmp ne", "i32", x, (Operand){Integer, 0});
}

static Operand logical(Node *n)
{
    bool is_or = n->kind == Or;
    int rhs = next_block++, end = next_block++;
    Operand left = condition(n->child);
    int left_exit = current_block;
    branch(left, is_or ? end : rhs, is_or ? rhs : end);
    label(rhs);
    Operand right = condition(n->child->next);
    int right_exit = current_block;
    jump(end);
    label(end);
    /* Nested logical operators can change the exit block on either side. */
    Operand bit = begin_instruction();
    printf("phi i1 [ %d, %%b%d ], [ ", is_or, left_exit);
    print_operand(right);
    printf(", %%b%d ]\n", right_exit);
    return boolean(bit);
}

static Operand binary(Node *n)
{
    static const char *const integers[] = {
        [Add] = "add", [Sub] = "sub", [Mul] = "mul", [Div] = "sdiv", [Mod] = "srem",
        [BitWiseAnd] = "and", [BitWiseXor] = "xor", [BitWiseOr] = "or",
        [Eq] = "icmp eq", [Ne] = "icmp ne", [Lt] = "icmp slt", [Gt] = "icmp sgt",
        [Le] = "icmp sle", [Ge] = "icmp sge"
    };
    static const char *const doubles[] = {
        [Add] = "fadd", [Sub] = "fsub", [Mul] = "fmul", [Div] = "fdiv",
        [Eq] = "fcmp oeq", [Ne] = "fcmp une", [Lt] = "fcmp olt", [Gt] = "fcmp ogt",
        [Le] = "fcmp ole", [Ge] = "fcmp oge"
    };
    Node *a = n->child, *b = a->next;
    bool real = a->type == T_DOUBLE || b->type == T_DOUBLE;
    Type common = real ? T_DOUBLE : T_INT;
    Operand left = as_type(a, common);
    Operand right = as_type(b, common);
    const char *op = real ? doubles[n->kind] : integers[n->kind];
    return binary_instruction(op, ir_type(common), left, right);
}

static Operand expression(Node *n)
{
    Node *a = n->child;
    switch (n->kind) {
    case IntLit: case ChrLit: case RealLit:
        return literal(n);
    case Id: {
        Symbol *s = n->symbol;
        if (s->function)
            return (Operand){0}; /* discarded function designator */
        Operand r = begin_instruction();
        printf("load %s, ", ir_type(s->type));
        address(s);
        return r;
    }
    case Store: {
        Operand value = as_type(a->next, a->symbol->type);
        store(a->symbol, value);
        return value;
    }
    case Comma:
        expression(a);
        return expression(a->next);
    case Call:
        return call(n);
    case Or: case And:
        return logical(n);
    case Plus:
        return expression(a);
    case Minus: {
        Operand x = expression(a);
        const char *prefix = a->type == T_DOUBLE ? "fsub double -0.0, " : "sub i32 0, ";
        return unary_instruction(prefix, x, "");
    }
    case Not: {
        Operand x = expression(a);
        return boolean(binary_instruction("icmp eq", "i32", x, (Operand){Integer, 0}));
    }
    case Eq: case Ne: case Lt: case Gt: case Le: case Ge:
        return boolean(binary(n));
    default:
        return binary(n);
    }
}

static void initialize(Node *decl)
{
    Node *id = nth(decl, 1);
    if (id->next) {
        Operand initial = as_type(id->next, id->symbol->type);
        store(id->symbol, initial);
    }
}

/* True means that execution can continue in the current basic block. */
static bool statement(Node *n)
{
    Node *a = n->child;
    switch (n->kind) {
    case Null:
        break;
    case FuncBody: case StatList:
        for (; a; a = a->next)
            if (!statement(a))
                return false;
        break;
    case Declaration:
        initialize(n);
        break;
    case Return:
        if (return_type == T_VOID) {
            if (a->kind != Null)
                expression(a);
            puts("  ret void");
        } else {
            Operand result = as_type(a, return_type);
            printf("  ret %s ", ir_type(return_type));
            print_operand(result);
            putchar('\n');
        }
        return false;
    case If: {
        int yes = next_block++, no = next_block++, end = next_block++;
        branch(condition(a), yes, no);
        label(yes);
        bool then_open = statement(a->next);
        if (then_open)
            jump(end);
        label(no);
        bool else_open = statement(a->next->next);
        if (else_open)
            jump(end);
        if (!then_open && !else_open)
            return false;
        label(end);
        break;
    }
    case While: {
        int test = next_block++, body = next_block++, end = next_block++;
        jump(test);
        label(test);
        branch(condition(a), body, end);
        label(body);
        if (statement(a->next))
            jump(test);
        label(end);
        break;
    }
    default:
        expression(n);
    }
    return true;
}

static void function(Symbol *f)
{
    Node *def = f->definition;
    printf("%s %s @%s(", def ? "define" : "declare", ir_type(f->type), f->name);
    for (int i = 0; i < f->arity; i++) {
        printf("%s%s", i ? ", " : "", ir_type(f->params[i]));
        if (def)
            printf(" %%arg%d", i);
    }
    printf(")");
    if (!def) {
        putchar('\n');
        return;
    }

    begin_body(f->type);
    int slot = 0;
    for (Symbol *s = f->locals; s; s = s->next) {
        s->slot = slot++;
        printf("  %%v%d = alloca %s\n", s->slot, ir_type(s->type));
    }
    Node *param = nth(def, 2)->child;
    for (int i = 0; i < f->arity; i++, param = param->next) {
        Node *id = nth(param, 1);
        if (id)
            store(id->symbol, (Operand){Argument, i});
    }
    if (statement(nth(def, 3))) {
        if (f->type == T_VOID)
            puts("  ret void");
        else
            printf("  ret %s %s\n", ir_type(f->type), zero(f->type));
    }
    puts("}\n");
}

void emit_llvm(Node *program)
{
    bool initializers = false;
    for (Symbol *s = globals; s; s = s->next) {
        if (!s->function) {
            printf("@%s = global %s %s\n", s->name, ir_type(s->type), zero(s->type));
            if (s->definition)
                initializers = true;
        } else if (!s->definition) {
            function(s);
        }
    }
    if (initializers) {
        /* UC permits general expressions at file scope. Run them in source
         * order once, before main, even when main itself is recursive. */
        puts("@llvm.global_ctors = appending global [1 x { i32, void ()*, i8* }] "
             "[{ i32, void ()*, i8* } { i32 65535, void ()* @uc.init, i8* null }]");
        printf("\ndefine internal void @uc.init()");
        begin_body(T_VOID);
        for (Node *n = program->child; n; n = n->next)
            if (n->kind == Declaration)
                initialize(n);
        puts("  ret void\n}");
    }
    putchar('\n');
    for (Symbol *s = globals; s; s = s->next)
        if (s->function && s->definition) function(s);
}
