"""Generate independent expectations for the UC type rules in one translation unit."""
from itertools import product


def type_matrix(compile_uc, check):
    scalars = {"c": "char", "s": "short", "i": "int", "d": "double"}
    operands = {**scalars, "v()": "void", "f": "int(void)"}
    integral = {"char", "short", "int"}
    numeric = integral | {"double"}
    lines = ["void v(void);", "int f(void);", "int main(void) {"]
    lines.extend(f"{t} {name};" for name, t in scalars.items())
    diagnostics = []
    count = 0

    def case(statement, column, error=None):
        nonlocal count
        count += 1
        lines.append(statement)
        if error:
            diagnostics.append(f"Line {len(lines)}, col {column}: {error}\n")

    for op in ("+", "-", "*", "/", "==", "!=", "<", ">", "<=", ">=",
               "%", "^", "|", "&", "&&", "||"):
        allowed = integral if op in ("%", "^", "|", "&", "&&", "||") else numeric
        for (lhs, a), (rhs, b) in product(operands.items(), repeat=2):
            error = None
            if a not in allowed or b not in allowed:
                error = f"Operator {op} cannot be applied to types {a}, {b}"
            case(f"{lhs} {op} {rhs};", len(lhs) + 2, error)

    for name, target in scalars.items():
        for rhs, value in operands.items():
            allowed = numeric if target == "double" else integral
            error = None
            if value not in allowed:
                error = f"Operator = cannot be applied to types {target}, {value}"
            case(f"{name} = {rhs};", 3, error)

    for op, allowed in [("+", numeric), ("-", numeric), ("!", integral)]:
        for name, t in operands.items():
            error = None if t in allowed else f"Operator {op} cannot be applied to type {t}"
            case(f"{op}{name};", 1, error)

    for keyword in ("if", "while"):
        for name, t in operands.items():
            error = None if t in integral else f"Conflicting types (got {t}, expected int)"
            case(f"{keyword} ({name}) ;", len(keyword) + 3, error)

    lines.append("return 0; }")
    source = "\n".join(lines).encode()
    check("type matrix syntax", compile_uc(source, "-e2"), b"")
    check("type matrix", compile_uc(source, "-e3"), "".join(diagnostics).encode())
    print(f"{count} operator and condition cases passed ({len(diagnostics)} diagnostics)")
