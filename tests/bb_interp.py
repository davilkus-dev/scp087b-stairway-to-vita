"""A small interpreter for the Blitz3D BASIC subset used by SCP-087-B's map generation (host test tool).

Purpose: an independent twin of the original game logic, built by INTERPRETING the original .bb text instead of
re-translating it by hand, so a C++ port can be compared against it bit for bit. It follows the Blitz3D compiler
sources in reference/blitz3d/compiler (toker.cpp, parser.cpp, exprnode.cpp, stmtnode.cpp, varnode.cpp, declnode.cpp,
environ.cpp, prognode.cpp, codegen_x86/) and the runtime in reference/blitz3d/bbruntime (bbmath.cpp, basic.cpp).
Standard library only. Nothing here runs on a PS Vita; it was not built into the game.

Semantics implemented (the source file and line of each is cited where the code is):
 * Identifiers and keywords are case-insensitive (the tokeniser lower-cases identifiers, toker.cpp:168-185). The
   two-word keywords "End If", "Else If", "End Select", "End Function", "End Type" are tokens (toker.cpp:24-45).
 * The type of a variable comes from its suffix: # float (f32), % int (i32), $ string, none = INT even when a float is
   assigned. A name with no declaration is an auto-declared LOCAL of the function (varnode.cpp:51-66), unless a
   Global/Const/Dim of that name exists (environ.cpp:31-40); Globals declared anywhere in the program are visible in
   every function (prognode.cpp:12-23).
 * Float -> int rounds to nearest, ties to even (FISTP; exprnode.cpp:237-247). Int -> float and every float operation
   round to IEEE single. Int ops wrap to 32 bits. Int "/" truncates toward zero, "Mod" is C "%".
 * And/Or/Xor/Shl/Shr/Sar are bitwise on ints, left associative, one precedence level (parser.cpp:543-588). Both
   operands are always evaluated (no short circuit). "Not" is parsed only at the start of an expression and covers the
   whole rest of it (parser.cpp:534-541).
 * One-line "If c Then a : b Else d" puts all statements up to Else/end of line in the branch (parser.cpp:495-521).
 * Select evaluates the selector once and compares the cases in order, first match wins, no fall through
   (stmtnode.cpp:510-538).
 * "For v = a To b Step s": the compiler emits the condition "v > b" (step > 0) or "v < b" in front of EVERY iteration
   and compiles the bound expression INTO that condition (stmtnode.cpp:329-355), so a bound with side effects
   (For n = 1 To Rand(4)) is evaluated again on every check, not once. The docs/IMPLEMENTATION_PLAN.md row that
   says "evaluated once" does not match the compiler. for_bound_once=True switches to the "once" reading.
 * ORDER OF EVALUATION OF SIBLING OPERANDS (call arguments, the two sides of a binary operator) is NOT written left
   to right by the x86 back end: tile.cpp:92-135 evaluates the right child first when its register "need" is larger
   (Sethi-Ullman), and a call argument list is a right-nested SEQ chain (exprnode.cpp:83-110). For sites where two
   sibling operands both have side effects (two Rand calls), this module builds the Blitz IR for the site, tiles it with
   a port of codegen_x86.cpp and walks the tiles in eval order (eval_order="x86", the default). eval_order="ltr"
   gives plain left to right. Assumed: the original exe was built without the debug option (no bounds-check nodes;
   for the CreateGlimpse call the extra node would not change any register need). Sites where the order cannot matter
   (fewer than two operands with side effects) are evaluated left to right without consulting the model, and a site the
   model cannot tile raises NotImplementedError naming the line instead of guessing.
"""

import math
import re
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import generate_blitz_vectors as _vec  # noqa: E402

__all__ = ["Interp", "BlitzError", "BlitzSyntaxError", "BlitzCompileError", "BlitzRuntimeError", "f32", "wrap32",
           "to_int", "lines_from_text", "RNG_EFFECT", "USER_EFFECT"]

RNG_EFFECT = 1
USER_EFFECT = 2
NUM_REGS = 6  # codegen_x86/tile.cpp:6


class BlitzError(Exception):
    pass


class BlitzSyntaxError(BlitzError):
    pass


class BlitzCompileError(BlitzError):
    pass


class BlitzRuntimeError(BlitzError):
    pass


# ----------------------------------------------------------------------------------------------------------------
# numbers
# ----------------------------------------------------------------------------------------------------------------
_F = struct.Struct("<f")
to_int = _vec.to_int


def f32(x):
    try:
        return _F.unpack(_F.pack(x))[0]
    except OverflowError:
        return math.copysign(math.inf, x)


def wrap32(x):
    return ((x + 0x80000000) & 0xFFFFFFFF) - 0x80000000


def _idiv(a, b, where="?"):
    if b == 0:
        raise BlitzRuntimeError(f"Integer divide by zero ({where})")
    q = abs(a) // abs(b)
    return wrap32(-q if (a < 0) != (b < 0) else q)


def _imod(a, b, where="?"):
    if b == 0:
        raise BlitzRuntimeError(f"Integer divide by zero ({where})")
    r = abs(a) % abs(b)
    return -r if a < 0 else r


def _fdiv(a, b):
    if b == 0.0:
        if a == 0.0 or a != a:
            return math.nan
        neg = (math.copysign(1.0, a) < 0) != (math.copysign(1.0, b) < 0)
        return -math.inf if neg else math.inf
    return f32(a / b)


def _fmod(a, b):
    try:
        return f32(math.fmod(a, b))
    except (ValueError, ZeroDivisionError):
        return math.nan


def _fpow(a, b):
    try:
        return f32(math.pow(a, b))
    except OverflowError:
        return math.inf
    except (ValueError, ZeroDivisionError):
        return math.nan


# ----------------------------------------------------------------------------------------------------------------
# types
# ----------------------------------------------------------------------------------------------------------------
class Ty:
    __slots__ = ("name",)

    def __init__(self, name):
        self.name = name

    def __repr__(self):
        return self.name


INT, FLT, STR, VOID = Ty("int"), Ty("float"), Ty("string"), Ty("void")
_SCALARS = (INT, FLT, STR)


class Struct(Ty):
    __slots__ = ("fields", "index", "objs", "serial")

    def __init__(self, name):
        super().__init__(name)
        self.fields = []  # (name, Ty)
        self.index = {}
        self.objs = []  # the LIVE objects in creation order (the list `Each` walks, without the dead ones)
        self.serial = 0  # creation counter: `Each` finds "the next live object after this one" by it


NULL = Struct("Null")


def default_of(ty):
    if ty is INT:
        return 0
    if ty is FLT:
        return 0.0
    if ty is STR:
        return ""
    return None


def can_cast(src, dst):
    if src in _SCALARS:
        return dst in _SCALARS
    if isinstance(src, Struct):
        return dst is src or dst is NULL or (src is NULL and isinstance(dst, Struct))
    return False


# ----------------------------------------------------------------------------------------------------------------
# tokeniser (port of compiler/toker.cpp)
# ----------------------------------------------------------------------------------------------------------------
_KW = {
    "dim": "DIM", "goto": "GOTO", "gosub": "GOSUB", "return": "RETURN", "exit": "EXIT", "if": "IF", "then": "THEN",
    "else": "ELSE", "endif": "ENDIF", "end if": "ENDIF", "elseif": "ELSEIF", "else if": "ELSEIF", "while": "WHILE",
    "wend": "WEND", "for": "FOR", "to": "TO", "step": "STEP", "next": "NEXT", "function": "FUNCTION",
    "end function": "ENDFUNCTION", "type": "TYPE", "end type": "ENDTYPE", "each": "EACH", "local": "LOCAL",
    "global": "GLOBAL", "field": "FIELD", "const": "CONST", "select": "SELECT", "case": "CASE", "default": "DEFAULT",
    "end select": "ENDSELECT", "repeat": "REPEAT", "until": "UNTIL", "forever": "FOREVER", "data": "DATA",
    "read": "READ", "restore": "RESTORE", "abs": "ABS", "sgn": "SGN", "mod": "MOD", "pi": "PI", "true": "TRUE",
    "false": "FALSE", "int": "INT", "float": "FLOAT", "str": "STR", "include": "INCLUDE", "new": "NEW",
    "delete": "DELETE", "first": "FIRST", "last": "LAST", "insert": "INSERT", "before": "BEFORE", "after": "AFTER",
    "null": "NULL", "object": "OBJECT", "handle": "HANDLE", "and": "AND", "or": "OR", "xor": "XOR", "not": "NOT",
    "shl": "SHL", "shr": "SHR", "sar": "SAR",
}


def _alpha(c):
    return ("a" <= c <= "z") or ("A" <= c <= "Z")


def _digit(c):
    return "0" <= c <= "9"


def _alnum(c):
    return _alpha(c) or _digit(c)


def _xdigit(c):
    return _digit(c) or ("a" <= c <= "f") or ("A" <= c <= "F")


def lines_from_text(text, filename="<string>"):
    return [(filename, i + 1, ln) for i, ln in enumerate(text.replace("\r", "").split("\n"))]


def tokenize(src):
    """src: list of (file, lineno, text). Token = (kind, text, index into src)."""
    toks = []
    for vi, (_f, _n, text) in enumerate(src):
        line = text + "\n\0\0"
        k = 0
        while True:
            c = line[k]
            start = k
            if c == "\n":
                toks.append(("\n", "\n", vi))
                break
            if c in " \t\v\f\r":
                k += 1
                continue
            if c == ";":
                while line[k] != "\n":
                    k += 1
                continue
            if c == "." and _digit(line[k + 1]):
                k += 2
                while _digit(line[k]):
                    k += 1
                toks.append(("FLOATCONST", line[start:k], vi))
                continue
            if _digit(c):
                k += 1
                while _digit(line[k]):
                    k += 1
                if line[k] == ".":
                    k += 1
                    while _digit(line[k]):
                        k += 1
                    toks.append(("FLOATCONST", line[start:k], vi))
                else:
                    toks.append(("INTCONST", line[start:k], vi))
                continue
            if c == "%" and line[k + 1] in "01":
                k += 2
                while line[k] in "01":
                    k += 1
                toks.append(("BINCONST", line[start:k], vi))
                continue
            if c == "$" and _xdigit(line[k + 1]):
                k += 2
                while _xdigit(line[k]):
                    k += 1
                toks.append(("HEXCONST", line[start:k], vi))
                continue
            if _alpha(c):
                k += 1
                while _alnum(line[k]) or line[k] == "_":
                    k += 1
                ident = line[start:k].lower()
                if line[k] == " " and _alpha(line[k + 1]):
                    t = k + 2
                    while _alnum(line[t]) or line[t] == "_":
                        t += 1
                    two = line[start:t].lower()
                    if two in _KW:
                        k = t
                        ident = two
                kind = _KW.get(ident)
                toks.append(("IDENT" if kind is None else kind, ident, vi))
                continue
            if c == '"':
                k += 1
                while line[k] != '"' and line[k] != "\n":
                    k += 1
                if line[k] == '"':
                    k += 1
                toks.append(("STRINGCONST", line[start:k], vi))
                continue
            n = line[k + 1]
            if (c == "<" and n == ">") or (c == ">" and n == "<"):
                toks.append(("NE", "<>", vi))
                k += 2
            elif (c == "<" and n == "=") or (c == "=" and n == "<"):
                toks.append(("LE", "<=", vi))
                k += 2
            elif (c == ">" and n == "=") or (c == "=" and n == ">"):
                toks.append(("GE", ">=", vi))
                k += 2
            else:
                toks.append((c, c, vi))
                k += 1
    toks.append(("EOF", "", len(src) - 1 if src else 0))
    return toks


# ----------------------------------------------------------------------------------------------------------------
# parser (port of compiler/parser.cpp); the AST is tuples, every node is (kind, line_index, ...)
# ----------------------------------------------------------------------------------------------------------------
_PROG, _BLOCK, _LINE = 0, 1, 2
_UNSUPPORTED_STMT = {"INCLUDE": "Include", "GOTO": "Goto", "GOSUB": "Gosub", "INSERT": "Insert", "READ": "Read",
                     "RESTORE": "Restore", "DATA": "Data", "EACH": "Each"}


class Parser:
    def __init__(self, src):
        self.src = src
        self.t = tokenize(src)
        self.p = 0
        self.array_decls = set()
        self.consts, self.types, self.funcs, self.main = [], [], [], []

    # -- token access ------------------------------------------------------------------------------------------
    def curr(self):
        return self.t[self.p][0]

    def text(self):
        return self.t[self.p][1]

    def line(self):
        return self.t[self.p][2]

    def next(self):
        if self.p < len(self.t) - 1:
            self.p += 1
        return self.t[self.p][0]

    def look(self, n):
        i = self.p + n
        return self.t[i][0] if i < len(self.t) else "EOF"

    def where(self, vi=None):
        f, n, _t = self.src[self.line() if vi is None else vi]
        return f"{f}:{n}"

    def ex(self, msg, vi=None):
        raise BlitzSyntaxError(f"{self.where(vi)}: {msg}")

    def exp(self, what):
        c = self.curr()
        stray = {"NEXT": "'Next' without 'For'", "WEND": "'Wend' without 'While'", "ELSE": "'Else' without 'If'",
                 "ELSEIF": "'Else' without 'If'", "ENDIF": "'Endif' without 'If'",
                 "ENDFUNCTION": "'End Function' without 'Function'", "UNTIL": "'Until' without 'Repeat'",
                 "FOREVER": "'Forever' without 'Repeat'", "CASE": "'Case' without 'Select'",
                 "ENDSELECT": "'End Select' without 'Select'"}
        if c in stray:
            self.ex(stray[c])
        self.ex("Expecting " + what)

    def not_impl(self, what, vi=None):
        raise NotImplementedError(f"{self.where(vi)}: {what} is not implemented by tests/bb_interp.py")

    def parse_ident(self):
        if self.curr() != "IDENT":
            self.exp("identifier")
        t = self.text()
        self.next()
        return t

    # -- program and statements --------------------------------------------------------------------------------
    def parse(self):
        self.parse_stmt_seq(_PROG, self.main)
        if self.curr() != "EOF":
            self.exp("end-of-file")

    def parse_stmt_seq(self, scope, out):
        while True:
            while self.curr() == ":" or (scope != _LINE and self.curr() == "\n"):
                self.next()
            line = self.line()
            c = self.curr()
            result = None
            if c in _UNSUPPORTED_STMT:
                self.not_impl(_UNSUPPORTED_STMT[c])
            elif c == "IDENT":
                ident = self.text()
                self.next()
                tag = self.parse_tag()
                if ident not in self.array_decls and self.curr() not in ("=", "\\", "["):
                    if self.curr() == "(":
                        nest, k = 1, 1
                        while True:
                            cc = self.look(k)
                            if cc in (":", "\n"):
                                self.ex("Mismatched brackets")
                            elif cc == "(":
                                nest += 1
                            elif cc == ")":
                                nest -= 1
                                if nest == 0:
                                    break
                            k += 1
                        k += 1
                        if self.look(k) in (":", "\n"):
                            self.next()
                            exprs = self.parse_expr_seq()
                            if self.curr() != ")":
                                self.exp("')'")
                            self.next()
                        else:
                            exprs = self.parse_expr_seq()
                    else:
                        exprs = self.parse_expr_seq()
                    result = ("exprstmt", line, ("call", line, ident, tag, exprs))
                else:
                    var = self.parse_var_rest(ident, tag, line)
                    if self.curr() != "=":
                        self.exp("variable assignment")
                    self.next()
                    result = ("assign", line, var, self.parse_expr(False))
            elif c == "IF":
                self.next()
                result = self.parse_if(line)
                if self.curr() == "ENDIF":
                    self.next()
            elif c == "WHILE":
                self.next()
                cond = self.parse_expr(False)
                body = []
                self.parse_stmt_seq(_BLOCK, body)
                if self.curr() != "WEND":
                    self.exp("'Wend'")
                self.next()
                result = ("while", line, cond, body)
            elif c == "REPEAT":
                self.next()
                body = []
                self.parse_stmt_seq(_BLOCK, body)
                cc = self.curr()
                if cc not in ("UNTIL", "FOREVER"):
                    self.exp("'Until' or 'Forever'")
                self.next()
                cond = self.parse_expr(False) if cc == "UNTIL" else None
                result = ("repeat", line, body, cond)
            elif c == "SELECT":
                self.next()
                expr = self.parse_expr(False)
                cases, default = [], None
                while True:
                    while self.curr() in (":", "\n"):
                        self.next()
                    if self.curr() == "CASE":
                        cline = self.line()
                        self.next()
                        exprs = self.parse_expr_seq()
                        if not exprs:
                            self.exp("expression sequence")
                        body = []
                        self.parse_stmt_seq(_BLOCK, body)
                        cases.append((exprs, body, cline))
                        continue
                    if self.curr() == "DEFAULT":
                        self.next()
                        default = []
                        self.parse_stmt_seq(_BLOCK, default)
                        if self.curr() != "ENDSELECT":
                            self.exp("'End Select'")
                        break
                    if self.curr() == "ENDSELECT":
                        break
                    self.exp("'Case', 'Default' or 'End Select'")
                self.next()
                result = ("select", line, expr, cases, default)
            elif c == "FOR":
                self.next()
                var = self.parse_var()
                if self.curr() != "=":
                    self.exp("variable assignment")
                if self.next() == "EACH":
                    # `For v.T = Each T` (parser.cpp For, stmtnode.cpp ForEachNode): walks the live objects of T in
                    # creation order; `Exit` leaves the variable on the current object, the end of the list leaves it Null.
                    self.next()
                    tname = self.parse_ident()
                    body = []
                    self.parse_stmt_seq(_BLOCK, body)
                    if self.curr() != "NEXT":
                        self.exp("'Next'")
                    self.next()
                    result = ("foreach", line, var, tname, body)
                else:
                    frm = self.parse_expr(False)
                    if self.curr() != "TO":
                        self.exp("'TO'")
                    self.next()
                    to = self.parse_expr(False)
                    if self.curr() == "STEP":
                        self.next()
                        step = self.parse_expr(False)
                    else:
                        step = ("int", line, 1)
                    body = []
                    self.parse_stmt_seq(_BLOCK, body)
                    if self.curr() != "NEXT":
                        self.exp("'Next'")
                    self.next()
                    result = ("for", line, var, frm, to, step, body)
            elif c == "EXIT":
                self.next()
                result = ("exit", line)
            elif c == "RETURN":
                self.next()
                result = ("return", line, self.parse_expr(True))
            elif c == "DELETE":
                if self.next() == "EACH":
                    self.not_impl("Delete Each")
                result = ("delete", line, self.parse_expr(False))
            elif c == "TYPE":
                if scope != _PROG:
                    self.ex("'Type' can only appear in main program")
                self.next()
                self.types.append(self.parse_struct_decl(line))
            elif c == "CONST":
                if scope != _PROG:
                    self.ex("'Const' can only appear in main program")
                while True:
                    self.next()
                    self.consts.append(self.parse_var_decl(True))
                    if self.curr() != ",":
                        break
            elif c == "FUNCTION":
                if scope != _PROG:
                    self.ex("'Function' can only appear in main program")
                self.next()
                self.funcs.append(self.parse_func_decl(line))
            elif c == "DIM":
                while True:
                    self.next()
                    dline = self.line()
                    ident = self.parse_ident()
                    tag = self.parse_tag()
                    if self.curr() != "(":
                        self.exp("'('")
                    self.next()
                    exprs = self.parse_expr_seq()
                    if self.curr() != ")":
                        self.exp("')'")
                    if not exprs:
                        self.ex("can't have a 0 dimensional array")
                    self.next()
                    self.array_decls.add(ident)
                    out.append(("dim", dline, ident, tag, exprs))
                    if self.curr() != ",":
                        break
            elif c in ("LOCAL", "GLOBAL"):
                if c == "GLOBAL" and scope != _PROG:
                    self.ex("'Global' can only appear in main program")
                while True:
                    self.next()
                    dline = self.line()
                    d = self.parse_var_decl(False)
                    out.append((c.lower(), dline, d))
                    if self.curr() != ",":
                        break
            elif c == ".":
                self.not_impl("labels")
            else:
                return
            if result is not None:
                out.append(result)

    def parse_tag(self):
        c = self.curr()
        if c in ("%", "#", "$"):
            self.next()
            return c
        if c == ".":
            self.next()
            return self.parse_ident()
        return ""

    def parse_var(self):
        line = self.line()
        ident = self.parse_ident()
        return self.parse_var_rest(ident, self.parse_tag(), line)

    def parse_var_rest(self, ident, tag, line):
        if self.curr() == "(":
            self.next()
            exprs = self.parse_expr_seq()
            if self.curr() != ")":
                self.exp("')'")
            self.next()
            var = ("array", line, ident, tag, exprs)
        else:
            var = ("ident", line, ident, tag)
        while True:
            if self.curr() == "\\":
                self.next()
                fline = self.line()
                fid = self.parse_ident()
                ftag = self.parse_tag()
                var = ("field", fline, ("var", line, var), fid, ftag)
            elif self.curr() == "[":
                self.not_impl("Blitz vector arrays")
            else:
                break
        return var

    def parse_var_decl(self, constant):
        line = self.line()
        ident = self.parse_ident()
        tag = self.parse_tag()
        if self.curr() == "[":
            self.not_impl("Blitz vector arrays")
        expr = None
        if self.curr() == "=":
            self.next()
            expr = self.parse_expr(False)
        elif constant:
            self.ex("Constants must be initialized")
        return ("decl", line, ident, tag, expr, constant)

    def parse_func_decl(self, line):
        ident = self.parse_ident()
        tag = self.parse_tag()
        if self.curr() != "(":
            self.exp("'('")
        params = []
        if self.next() != ")":
            while True:
                params.append(self.parse_var_decl(False))
                if self.curr() != ",":
                    break
                self.next()
            if self.curr() != ")":
                self.exp("')'")
        self.next()
        body = []
        self.parse_stmt_seq(_BLOCK, body)
        if self.curr() != "ENDFUNCTION":
            self.exp("'End Function'")
        self.next()
        return ("func", line, ident, tag, params, body)

    def parse_struct_decl(self, line):
        ident = self.parse_ident()
        while self.curr() == "\n":
            self.next()
        fields = []
        while self.curr() == "FIELD":
            while True:
                self.next()
                fields.append(self.parse_var_decl(False))
                if self.curr() != ",":
                    break
            while self.curr() == "\n":
                self.next()
        if self.curr() != "ENDTYPE":
            self.exp("'Field' or 'End Type'")
        self.next()
        return ("type", line, ident, fields)

    def parse_if(self, line):
        cond = self.parse_expr(False)
        if self.curr() == "THEN":
            self.next()
        blkif = self.curr() in (":", "\n")
        then = []
        self.parse_stmt_seq(_BLOCK if blkif else _LINE, then)
        els = None
        if self.curr() == "ELSEIF":
            eline = self.line()
            self.next()
            els = [self.parse_if(eline)]
        elif self.curr() == "ELSE":
            self.next()
            els = []
            self.parse_stmt_seq(_BLOCK if blkif else _LINE, els)
        if blkif:
            if self.curr() != "ENDIF":
                self.exp("'EndIf'")
        elif self.curr() != "\n":
            self.exp("end-of-line")
        return ("if", line, cond, then, els)

    # -- expressions ---------------------------------------------------------------------------------------------
    def parse_expr_seq(self):
        exprs, opt = [], True
        while True:
            e = self.parse_expr(opt)
            if e is None:
                break
            exprs.append(e)
            if self.curr() != ",":
                break
            self.next()
            opt = False
        return exprs

    def parse_expr(self, opt):
        if self.curr() == "NOT":
            line = self.line()
            self.next()
            e = self.parse_expr1(False)
            return ("rel", line, "=", e, ("int", line, 0))
        return self.parse_expr1(opt)

    def _binary(self, sub, ops, make, opt):
        lhs = sub(opt)
        if lhs is None:
            return None
        while True:
            c = self.curr()
            if c not in ops:
                return lhs
            line = self.line()
            self.next()
            rhs = sub(False)
            lhs = make(c, line, lhs, rhs)

    def parse_expr1(self, opt):
        return self._binary(self.parse_expr2, ("AND", "OR", "XOR"),
                            lambda c, ln, a, b: ("bin", ln, c.lower(), a, b), opt)

    def parse_expr2(self, opt):
        return self._binary(self.parse_expr3, ("<", ">", "=", "LE", "GE", "NE"),
                            lambda c, ln, a, b: ("rel", ln, {"LE": "<=", "GE": ">=", "NE": "<>"}.get(c, c), a, b), opt)

    def parse_expr3(self, opt):
        return self._binary(self.parse_expr4, ("+", "-"), lambda c, ln, a, b: ("arith", ln, c, a, b), opt)

    def parse_expr4(self, opt):
        return self._binary(self.parse_expr5, ("SHL", "SHR", "SAR"),
                            lambda c, ln, a, b: ("bin", ln, c.lower(), a, b), opt)

    def parse_expr5(self, opt):
        return self._binary(self.parse_expr6, ("*", "/", "MOD"),
                            lambda c, ln, a, b: ("arith", ln, c.lower() if c == "MOD" else c, a, b), opt)

    def parse_expr6(self, opt):
        return self._binary(self.parse_uni, ("^",), lambda c, ln, a, b: ("arith", ln, c, a, b), opt)

    def parse_uni(self, opt):
        c = self.curr()
        line = self.line()
        if c in ("INT", "FLOAT", "STR"):
            if self.next() == {"INT": "%", "FLOAT": "#", "STR": "$"}[c]:
                self.next()
            return ("cast", line, c.lower(), self.parse_uni(False))
        if c in ("OBJECT", "HANDLE", "BEFORE", "AFTER"):
            self.not_impl(c.capitalize())
        if c in ("+", "-", "~", "ABS", "SGN"):
            self.next()
            e = self.parse_uni(False)
            if c == "~":
                return ("bin", line, "xor", e, ("int", line, -1))
            return ("uni", line, c.lower(), e)
        return self.parse_primary(opt)

    def parse_primary(self, opt):
        c = self.curr()
        line = self.line()
        if c == "(":
            self.next()
            e = self.parse_expr(False)
            if self.curr() != ")":
                self.exp("')'")
            self.next()
            return e
        if c == "NEW":
            self.next()
            return ("new", line, self.parse_ident())
        if c in ("FIRST", "LAST"):
            self.not_impl(c.capitalize())
        if c == "NULL":
            self.next()
            return ("null", line)
        if c == "INTCONST":
            v = wrap32(int(self.text()))
            self.next()
            return ("int", line, v)
        if c == "FLOATCONST":
            v = f32(float(self.text()))
            self.next()
            return ("float", line, v)
        if c == "STRINGCONST":
            t = self.text()
            self.next()
            return ("str", line, t[1:-1])
        if c == "BINCONST":
            n = 0
            for ch in self.text()[1:]:
                n = (n << 1) | (ch == "1")
            self.next()
            return ("int", line, wrap32(n))
        if c == "HEXCONST":
            n = int(self.text()[1:], 16)
            self.next()
            return ("int", line, wrap32(n))
        if c == "PI":
            self.next()
            return ("float", line, f32(3.1415926535897932384626433832795))
        if c in ("TRUE", "FALSE"):
            self.next()
            return ("int", line, 1 if c == "TRUE" else 0)
        if c == "IDENT":
            ident = self.text()
            self.next()
            tag = self.parse_tag()
            if self.curr() == "(" and ident not in self.array_decls:
                self.next()
                exprs = self.parse_expr_seq()
                if self.curr() != ")":
                    self.exp("')'")
                self.next()
                return ("call", line, ident, tag, exprs)
            return ("var", line, self.parse_var_rest(ident, tag, line))
        if not opt:
            self.exp("expression")
        return None


# ----------------------------------------------------------------------------------------------------------------
# x86 tile model (port of compiler/codegen_x86/codegen_x86.cpp munch*, tile.cpp label/eval order)
# ----------------------------------------------------------------------------------------------------------------
class IR:
    __slots__ = ("op", "l", "r", "k")

    def __init__(self, op, l=None, r=None, k=0):
        self.op, self.l, self.r, self.k = op, l, r, k


class Tile:
    __slots__ = ("src", "l", "r", "need")

    def __init__(self, src, l=None, r=None):
        self.src, self.l, self.r, self.need = src, l, r, 0

    def label(self):
        if self.l is None:
            self.need = 1
        elif self.r is None:
            self.l.label()
            self.need = self.l.need
        else:
            self.l.label()
            self.r.label()
            if self.l.need == self.r.need:
                self.need = self.l.need + 1
            else:
                self.need = max(self.l.need, self.r.need)

    def walk(self, out):
        """Append the tiles in the order Tile::eval runs them (tile.cpp:92-135), children before parent."""
        if self.l is not None:
            if self.r is None:
                self.l.walk(out)
            else:
                if self.l.need >= NUM_REGS and self.r.need >= NUM_REGS:
                    first, second = self.r, self.l
                elif self.r.need > self.l.need:
                    first, second = self.r, self.l
                else:
                    first, second = self.l, self.r
                first.walk(out)
                second.walk(out)
        out.append(self)


class _Unmodeled(Exception):
    pass


def _match_mem(t):
    return t.op == "MEM" and t.l.op in ("GLOBAL", "LOCAL", "ARG")


def _match_const(t):
    return t.op in ("CONST", "GLOBAL")


def _match_memconst(t):
    return _match_mem(t) or _match_const(t)


def _nodes_equal(a, b):
    if a.op != b.op or a.k != b.k:
        return False
    for x, y in ((a.l, b.l), (a.r, b.r)):
        if (x is None) != (y is None) or (x is not None and not _nodes_equal(x, y)):
            return False
    return True


def _shift_of(n):
    return any((1 << s) == n for s in range(32))


_SETS = ("SETEQ", "SETNE", "SETLT", "SETGT", "SETLE", "SETGE")
_FSETS = ("FSETEQ", "FSETNE", "FSETLT", "FSETGT", "FSETLE", "FSETGE")
_FPOPS = ("FADD", "FSUB", "FMUL", "FDIV")


def _munch(t):
    if t is None:
        return None
    if t.op == "MOVE":
        if _match_mem(t.r):
            if _match_const(t.l):
                return Tile(t)
            if t.l.op in ("ADD", "SUB"):
                p = None
                if _nodes_equal(t.l.l, t.r):
                    p = t.l.r
                elif t.l.op == "ADD" and _nodes_equal(t.l.r, t.r):
                    p = t.l.l
                if p is not None:
                    return Tile(t) if _match_const(p) else Tile(t, _munch_reg(p))
            return Tile(t, _munch_reg(t.l))
        return _munch_reg(t)
    if t.op == "CALL":
        return _munch_call(t)
    return _munch_reg(t)


def _munch_call(t):
    if t.l.op != "GLOBAL":
        raise _Unmodeled("call through a register")
    return Tile(t, _munch_reg(t.r) if t.r is not None else None)


def _munch_reg(t):
    if t is None:
        return None
    op = t.op
    if op == "CALL":
        return _munch_call(t)
    if op == "MOVE":
        if _match_mem(t.r):
            return Tile(t, _munch_reg(t.l))
        if t.r.op == "MEM":
            return Tile(t, _munch_reg(t.l), _munch_reg(t.r.l))
        raise _Unmodeled("MOVE")
    if op == "MEM":
        return Tile(t) if _match_mem(t) else Tile(t, _munch_reg(t.l))
    if op == "SEQ":
        return Tile(t, _munch(t.l), _munch(t.r))
    if op in ("ARG", "LOCAL", "GLOBAL", "CONST"):
        return Tile(t)
    if op == "CAST":
        return Tile(t, _munch_fp(t.l))
    if op == "NEG":
        return Tile(t, _munch_reg(t.l))
    if op in ("AND", "OR", "XOR"):
        return Tile(t, _munch_reg(t.l), _munch_reg(t.r))
    if op in ("ADD", "SUB", "MUL", "DIV"):
        return _munch_arith(t)
    if op in ("SHL", "SHR", "SAR"):
        if _match_const(t.r):
            return Tile(t, _munch_reg(t.l))
        return Tile(t, _munch_reg(t.l), _munch_reg(t.r))
    if op in _SETS:
        return Tile(t, _gen_compare(t))
    if op in _FSETS:
        return Tile(t, Tile(t, _munch_fp(t.l), _munch_fp(t.r)))
    if op == "FCALL" or op == "FCAST" or op == "FNEG" or op in _FPOPS:
        return Tile(t, _munch_fp(t))
    raise _Unmodeled(op)


def _gen_compare(t):
    if _match_mem(t.l):
        if _match_const(t.r):
            return Tile(t)
        return Tile(t, _munch_reg(t.r))
    if _match_memconst(t.r):
        return Tile(t, _munch_reg(t.l))
    return Tile(t, _munch_reg(t.l), _munch_reg(t.r))


def _munch_arith(t):
    if t.op == "DIV":
        if t.r.op == "CONST" and _shift_of(t.r.k):
            return Tile(t, _munch_reg(t.l))
        return Tile(t, _munch_reg(t.l), _munch_reg(t.r))
    if t.op == "MUL":
        if t.r.op == "CONST" and _shift_of(t.r.k):
            return Tile(t, _munch_reg(t.l))
        if t.l.op == "CONST" and _shift_of(t.l.k):
            return Tile(t, _munch_reg(t.r))
    if _match_memconst(t.r):
        return Tile(t, _munch_reg(t.l))
    if t.op != "SUB" and _match_memconst(t.l):
        return Tile(t, _munch_reg(t.r))
    return Tile(t, _munch_reg(t.l), _munch_reg(t.r))


def _munch_fp(t):
    if t is None:
        return None
    op = t.op
    if op == "FCALL":
        return _munch_call(t)
    if op == "FCAST":
        return Tile(t, _munch_reg(t.l))
    if op == "FNEG":
        return Tile(t, _munch_fp(t.l))
    if op in _FPOPS:
        return Tile(t, _munch_fp(t.l), _munch_fp(t.r))
    return Tile(t, _munch_reg(t))


def x86_order(parent, children):
    """Evaluation order of the operand IRs `children` (all embedded in `parent`) as the x86 back end would run them.
    Returns (order, needs, positions): order is a list of operand indices, needs the register need of each operand tile
    (None for an operand folded into the parent instruction)."""
    root = _munch_reg(parent)
    root.label()
    seq = []
    root.walk(seq)
    pos, needs = [], []
    for c in children:
        idx = next((i for i, tile in enumerate(seq) if tile.src is c), None)
        pos.append(idx)
        needs.append(None if idx is None else seq[idx].need)
    # an operand folded into the parent's instruction (a constant or a memory operand) is read when that instruction runs,
    # i.e. after every child tile
    keyed = sorted(range(len(children)), key=lambda k: (len(seq) if pos[k] is None else pos[k], k))
    return keyed, needs, pos


# ----------------------------------------------------------------------------------------------------------------
# typed expression values
# ----------------------------------------------------------------------------------------------------------------
_NOCONST = object()
EXIT, RETURN = 1, 2


class E:
    __slots__ = ("ty", "fn", "const", "ir", "fx", "reads")

    def __init__(self, ty, fn, const=_NOCONST, ir=None, fx=0, reads=False):
        self.ty, self.fn, self.const, self.ir, self.fx, self.reads = ty, fn, const, ir, fx, reads


def _const_ir(ty, v):
    if ty is INT:
        return IR("CONST", k=v)
    if ty is FLT:
        return IR("CONST", k=struct.unpack("<I", struct.pack("<f", v))[0])
    return _helper_call("__bbStrConst", IR("GLOBAL", k="str"))


def _helper_call(name, *args, flt=False):
    t = None
    for i, a in enumerate(args):
        m = IR("MOVE", a, IR("MEM", IR("ARG", k=i * 4)))
        t = m if t is None else IR("SEQ", t, m)
    return IR("FCALL" if flt else "CALL", IR("GLOBAL", k=name), t, k=len(args) * 4)


def mkconst(ty, v):
    return E(ty, lambda f, v=v: v, v, _const_ir(ty, v))


def cast(e, ty, line="?"):
    """CastNode (exprnode.cpp:20-72): scalar <-> scalar, object -> same object type / Null."""
    if e.ty is ty:
        return e
    if not can_cast(e.ty, ty):
        raise BlitzCompileError(f"line {line}: Illegal type conversion {e.ty} -> {ty}")
    if e.ty not in _SCALARS:
        return E(ty, e.fn, e.const, e.ir, e.fx, e.reads)
    src, fn, ir = e.ty, e.fn, None
    if src is INT and ty is FLT:
        conv = lambda v: f32(float(v))  # noqa: E731
        ir = IR("FCAST", e.ir)
    elif src is FLT and ty is INT:
        conv = to_int
        ir = IR("CAST", e.ir)
    elif src is INT and ty is STR:
        conv = str
        ir = _helper_call("__bbStrFromInt", e.ir)
    elif src is FLT and ty is STR:
        conv = lambda v: _vec.float_to_string(v).decode("latin-1")  # noqa: E731
        ir = _helper_call("__bbStrFromFloat", e.ir)
    elif src is STR and ty is INT:
        conv = lambda v: wrap32(_vec.string_to_int(v.encode("latin-1")))  # noqa: E731
        ir = _helper_call("__bbStrToInt", e.ir)
    else:
        conv = lambda v: _vec.string_to_float(v.encode("latin-1"))  # noqa: E731
        ir = _helper_call("__bbStrToFloat", e.ir, flt=True)
    if e.const is not _NOCONST:
        return mkconst(ty, conv(e.const))
    return E(ty, lambda f, a=fn: conv(a(f)), _NOCONST, ir if e.ir is not None else None, e.fx, e.reads)


def order_sensitive(es):
    """True when the order of the operands can change a result: two operands with side effects, or a user function call
    next to an operand that reads state (a global, an array element or a field) the function may change."""
    impure = [e for e in es if e.fx]
    if len(impure) >= 2:
        return True
    if impure and impure[0].fx & USER_EFFECT:
        return any(e.reads or e.fx for e in es if e is not impure[0])
    return False


# ----------------------------------------------------------------------------------------------------------------
# program model
# ----------------------------------------------------------------------------------------------------------------
class Param:
    __slots__ = ("name", "ty", "default")

    def __init__(self, name, ty, default=None):
        self.name, self.ty, self.default = name, ty, default


class Func:
    def __init__(self, name, ret, params, py=None, effect=0):
        self.name, self.ret, self.params, self.py, self.effect = name, ret, params, py, effect
        self.decl = None
        self.body = None
        self.tmpl = None
        self.before = None
        self.after = None


class Scope:
    def __init__(self, level, ret=VOID, fname="<main>"):
        self.level, self.ret, self.fname = level, ret, fname
        self.locals = {}
        self.defaults = [default_of(ret)]
        self.loop = 0

    def add_local(self, name, ty):
        slot = len(self.defaults)
        self.defaults.append(default_of(ty))
        self.locals[name] = ("local", slot, ty)
        return slot


_DECL_RE = re.compile(r"([%#$])?([A-Za-z_][A-Za-z0-9_]*)")
_PARAM_RE = re.compile(r'([%#$])([A-Za-z_][A-Za-z0-9_]*)(?:=("[^"]*"|[^%#$]*))?')
_TAGS = {"%": INT, "#": FLT, "$": STR, None: VOID}


def parse_decl(decl):
    """Parse a bbruntime rtSym declaration such as "%Rand%from%to=1" into (name, return type, [Param])."""
    m = _DECL_RE.match(decl)
    ret, name = _TAGS[m.group(1)], m.group(2).lower()
    params = []
    for pm in _PARAM_RE.finditer(decl[m.end():]):
        ty, default = _TAGS[pm.group(1)], pm.group(3)
        if default is not None:
            if ty is INT:
                default = int(default)
            elif ty is FLT:
                default = f32(float(default))
            else:
                default = default.strip('"')
        params.append(Param(pm.group(2).lower(), ty, default))
    return name, ret, params


class _Runtime:
    """State shared by the builtins; reset() restores the power-on state."""

    def __init__(self):
        self.reset()

    def reset(self):
        self.rng = 0x1234
        self.next_handle = 1
        self.handles = {}
        self.text_log = []

    def new_handle(self, name=None):
        h = self.next_handle
        self.next_handle += 1
        if name is not None:
            self.handles[h] = name
        return h


class Interp:
    """Parse, type-check and compile BASIC source (a str, or a list of (file, lineno, text)) into closures.

    The compiled program is bound to ONE runtime state (globals, rng); call reset() before each run. Builtins are
    declared with rtSym-style strings (parse_decl). `extra_builtins` is an iterable of (decl, pyfunc[, effect_bits]).
    """

    def __init__(self, source, extra_builtins=(), stubs=True, eval_order="x86", for_bound_once=False):
        if eval_order not in ("x86", "ltr"):
            raise ValueError("eval_order must be 'x86' or 'ltr'")
        self.src = lines_from_text(source) if isinstance(source, str) else list(source)
        self.eval_order = eval_order
        self.for_bound_once = for_bound_once
        self.rt = _Runtime()
        self.order_log = []
        self.builtins, self.funcs = {}, {}
        self.structs, self.gdecls = {}, {}
        self.G, self.gdefaults = [], []
        self.mainf, self.main_tmpl = [None], [0]
        self.main = []  # (file, lineno, closure)
        self.main_scope = Scope(0)
        self._install_core()
        if stubs:
            self._install_stubs()
        for item in extra_builtins:
            self.register(*item)
        parser = Parser(self.src)
        parser.parse()
        self._compile(parser)
        self.reset()

    # -- public API ------------------------------------------------------------------------------------------------
    def reset(self):
        self.G[:] = self.gdefaults
        self.mainf[:] = self.main_tmpl
        for st in self.structs.values():
            st.objs.clear()
            st.serial = 0
        self.rt.reset()

    def run_main(self, select=None):
        """Run the main-program statements in order; select(file, lineno) -> bool filters them."""
        for fname, lineno, fn in self.main:
            if select is None or select(fname, lineno):
                if fn(self.mainf) == RETURN:
                    return

    def call(self, name, *args):
        fd = self.funcs.get(name.lower())
        if fd is None:
            raise BlitzRuntimeError(f"function {name} not found")
        vals = [cast(mkconst(self._py_ty(a), a), p.ty).const for a, p in zip(args, fd.params)]
        return self._run_user(fd, vals)

    def hook(self, name, before=None, after=None):
        fd = self.funcs[name.lower()]
        fd.before, fd.after = before, after

    def get_global(self, name):
        d = self.gdecls[name.lower()]
        return d[2] if d[0] == "const" else self.G[d[1]]

    def set_global(self, name, value):
        d = self.gdecls[name.lower()]
        if d[0] != "global":
            raise BlitzRuntimeError(f"{name} is not a global variable")
        self.G[d[1]] = cast(mkconst(self._py_ty(value), value), d[2]).const

    def get_array(self, name):
        return self.G[self.gdecls[name.lower()][1]]

    def seed_rnd(self, seed):
        self.rt.rng = _vec.seed_state(seed)

    @property
    def rng(self):
        return self.rt.rng

    def handle_name(self, h):
        return self.rt.handles.get(h)

    def objects(self, type_name):
        return self.structs[type_name.lower()].objs

    def register(self, decl, fn, effect=0):
        name, ret, params = parse_decl(decl)
        self.builtins[name] = Func(name, ret, params, fn, effect)
        self.builtins[name].decl = decl

    # -- builtins ----------------------------------------------------------------------------------------------------
    @staticmethod
    def _py_ty(v):
        return INT if isinstance(v, int) else FLT if isinstance(v, float) else STR

    def _install_core(self):
        rt = self.rt

        def rand(a, b):
            rt.rng, v = _vec.rand(rt.rng, a, b)
            return v

        def rnd(a, b):
            rt.rng, v = _vec.rnd(rt.rng, a, b)
            return v

        def seedrnd(seed):
            rt.rng = _vec.seed_state(seed)

        self.register("#Floor#float", lambda x: f32(float(math.floor(x))) if math.isfinite(x) else x)  # bbmath.cpp:22
        self.register("#Ceil#float", lambda x: f32(float(math.ceil(x))) if math.isfinite(x) else x)  # bbmath.cpp:23
        self.register("%Rand%from%to=1", rand, RNG_EFFECT)  # bbmath.cpp:39
        self.register("#Rnd#from#to=0", rnd, RNG_EFFECT)  # bbmath.cpp:35
        self.register("SeedRnd%seed", seedrnd, RNG_EFFECT)
        self.register("%RndSeed", lambda: rt.rng)
        self.register("$Chr%ascii", lambda n: chr(n & 255))  # bbstring.cpp:85 ((char)n)

    def _install_stubs(self):
        """Graphics/audio commands used inside the generation functions: no-ops that return fresh handles.
        Declarations are the rtSym strings of reference/blitz3d (bbblitz3d.cpp, bbgraphics.cpp)."""
        rt = self.rt
        handle = lambda *a: rt.new_handle()  # noqa: E731
        for decl in ("%CreateTexture%width%height%flags=0%frames=1", "%TextureBuffer%texture%frame=0",
                     "%CreateCube%parent=0", "%CreateSprite%parent=0", "%BackBuffer"):
            self.register(decl, handle)
        for decl in ("ScaleSprite%sprite#x_scale#y_scale", "EntityType%entity%collision_type%recursive=0",
                     "EntityPickMode%entity%pick_geometry%obscurer=1", "TurnEntity%entity#pitch#yaw#roll%global=0",
                     "PositionEntity%entity#x#y#z%global=0", "ScaleEntity%entity#x_scale#y_scale#z_scale%global=0",
                     "EntityTexture%entity%texture%frame=0%index=0", "FreeEntity%entity", "SetBuffer%buffer",
                     "Color%red%green%blue", "SetFont%font", "Cls", "DrawImage%image%x%y%frame=0",
                     "CopyRect%source_x%source_y%width%height%dest_x%dest_y%src_buffer=0%dest_buffer=0"):
            self.register(decl, lambda *a: None)
        for decl in ("%LoadMesh$file%parent=0", "%LoadTexture$file%flags=1", "%LoadImage$bmpfile",
                     "%LoadFont$fontname%height=12%bold=0%italic=0%underline=0"):
            self.register(decl, lambda name, *a: rt.new_handle(name))  # the handle remembers its file name
        self.register("%CopyMesh%mesh%parent=0", lambda h, *a: rt.new_handle(rt.handles.get(h)))
        self.register("Text%x%y$text%centre_x=0%centre_y=0", lambda x, y, s, *a: rt.text_log.append(s))

    # -- compile -----------------------------------------------------------------------------------------------------
    def where(self, vi):
        f, n, _t = self.src[vi]
        return f"{f}:{n}"

    def cerr(self, vi, msg):
        raise BlitzCompileError(f"{self.where(vi)}: {msg}")

    def tag_type(self, tag, vi):
        if not tag:
            return None
        if tag in ("%", "#", "$"):
            return _TAGS[tag]
        st = self.structs.get(tag)
        if st is None:
            self.cerr(vi, f'Type "{tag}" not found')
        return st

    def find(self, name, sc):
        d = sc.locals.get(name)
        return d if d is not None else self.gdecls.get(name)

    def new_global(self, name, ty, vi):
        if name in self.gdecls:
            self.cerr(vi, "Duplicate variable name")
        slot = len(self.gdefaults)
        self.gdefaults.append(default_of(ty))
        self.G.append(default_of(ty))
        self.gdecls[name] = ("global", slot, ty)
        return slot

    def _compile(self, parser):
        # prognode.cpp:12-23: consts, types, function prototypes, main statements, function bodies
        sc = self.main_scope
        for d in parser.consts:
            _k, vi, name, tag, expr, _c = d
            ty = self.tag_type(tag, vi) or INT
            e = cast(self.expr(expr, sc), ty, self.where(vi))
            if e.const is _NOCONST:
                self.cerr(vi, "Expression must be constant")
            if name in self.gdecls:
                self.cerr(vi, "Duplicate variable name")
            self.gdecls[name] = ("const", ty, e.const)
        for t in parser.types:
            _k, vi, name, _f = t
            if name in self.structs:
                self.cerr(vi, "Duplicate identifier")
            self.structs[name] = Struct(name)
        for t in parser.types:
            _k, vi, name, fields = t
            st = self.structs[name]
            for fd in fields:
                st.index[fd[2]] = len(st.fields)
                st.fields.append((fd[2], self.tag_type(fd[3], fd[1]) or INT))
        for fnode in parser.funcs:
            _k, vi, name, tag, params, _b = fnode
            ret = self.tag_type(tag, vi) or INT
            plist = []
            for pd in params:
                pty = self.tag_type(pd[3], pd[1]) or INT
                default = None
                if pd[4] is not None:
                    pe = cast(self.expr(pd[4], sc), pty)
                    if pe.const is _NOCONST:
                        self.cerr(pd[1], "Expression must be constant")
                    default = pe.const
                plist.append(Param(pd[2], pty, default))
            if name in self.funcs:
                self.cerr(vi, "duplicate identifier")
            self.funcs[name] = Func(name, ret, plist)
        for stmt in parser.main:
            fn = self.stmt(stmt, sc)
            if fn is not None:
                f, n, _t = self.src[stmt[1]]
                self.main.append((f, n, fn))
        self.main_tmpl = sc.defaults[:]
        self.mainf[:] = self.main_tmpl
        for fnode in parser.funcs:
            self._compile_func(fnode)

    def _compile_func(self, node):
        _k, vi, name, _tag, params, body = node
        fd = self.funcs[name]
        sc = Scope(1, fd.ret, name)
        for p in fd.params:
            if p.name in sc.locals:
                self.cerr(vi, "duplicate identifier")
            sc.add_local(p.name, p.ty)
        fd.body = self.block(body, sc)
        fd.tmpl = sc.defaults[:]

    # -- statements --------------------------------------------------------------------------------------------------
    def block(self, stmts, sc):
        fns = [fn for fn in (self.stmt(s, sc) for s in stmts) if fn is not None]
        if not fns:
            return lambda f: None
        if len(fns) == 1:
            return fns[0]
        if len(fns) == 2:
            a, b = fns

            def run2(f):
                r = a(f)
                if r:
                    return r
                return b(f)

            return run2

        def run(f):
            for fn in fns:
                r = fn(f)
                if r:
                    return r
            return None

        return run

    def stmt(self, node, sc):
        return getattr(self, "s_" + node[0])(node, sc)

    def s_exprstmt(self, node, sc):
        fn = self.call_expr(node[2], sc).fn

        def run(f):
            fn(f)

        return run

    def s_local(self, node, sc):
        _k, vi, d = node
        _d, dvi, name, tag, expr, _c = d
        ty = self.tag_type(tag, dvi) or INT
        if name in sc.locals:
            self.cerr(dvi, "Duplicate variable name")
        sc.add_local(name, ty)
        if expr is None:
            return None
        return self.s_assign(("assign", vi, ("ident", dvi, name, tag), expr), sc)

    def s_global(self, node, sc):
        _k, vi, d = node
        _d, dvi, name, tag, expr, _c = d
        ty = self.tag_type(tag, dvi) or INT
        self.new_global(name, ty, dvi)
        if expr is None:
            return None
        return self.s_assign(("assign", vi, ("ident", dvi, name, tag), expr), sc)

    def s_dim(self, node, sc):
        _k, vi, name, tag, exprs = node
        ty = self.tag_type(tag, vi)
        if len(exprs) != 1:
            raise NotImplementedError(f"{self.where(vi)}: multi-dimensional Dim")
        ne = cast(self.expr(exprs[0], sc), INT)
        d = self.gdecls.get(name)
        if d is not None:
            if d[0] != "array" or (ty and d[2] is not ty):
                self.cerr(vi, "Duplicate identifier")
            slot, ety = d[1], d[2]
        else:
            if sc.level > 0:
                self.cerr(vi, "Array not found in main program")
            ety = ty or INT
            slot = len(self.gdefaults)
            self.gdefaults.append(None)
            self.G.append(None)
            self.gdecls[name] = ("array", slot, ety)
        G, nfn, dflt = self.G, ne.fn, default_of(ety)

        def run(f):
            n = nfn(f)
            if n < 0:
                raise BlitzRuntimeError("Illegal array size")
            G[slot] = [dflt] * (n + 1)

        return run

    def s_assign(self, node, sc):
        _k, vi, var, expr = node
        lv = self.lvalue(var, sc)
        if lv.const:
            self.cerr(vi, "Constants can not be assigned to")
        e = cast(self.expr(expr, sc), lv.ty, self.where(vi))
        if lv.addr_fx and e.fx:
            raise NotImplementedError(f"{self.where(vi)}: assignment whose address and value both have side effects")
        fn, store = e.fn, lv.store
        if lv.kind == "local":
            slot = lv.slot
            return lambda f: f.__setitem__(slot, fn(f))
        if lv.kind == "global":
            slot, G = lv.slot, self.G
            return lambda f: G.__setitem__(slot, fn(f))
        return lambda f: store(f, fn(f))

    def s_if(self, node, sc):
        _k, vi, cond, then, els = node
        c = cast(self.expr(cond, sc), INT, self.where(vi)).fn
        t = self.block(then, sc)
        if els is None:
            def run(f):
                if c(f):
                    return t(f)
            return run
        e = self.block(els, sc)

        def run2(f):
            if c(f):
                return t(f)
            return e(f)

        return run2

    def s_while(self, node, sc):
        _k, vi, cond, body = node
        c = cast(self.expr(cond, sc), INT, self.where(vi)).fn
        sc.loop += 1
        b = self.block(body, sc)
        sc.loop -= 1

        def run(f):
            while c(f):
                r = b(f)
                if r:
                    if r == EXIT:
                        break
                    return r

        return run

    def s_repeat(self, node, sc):
        _k, vi, body, cond = node
        sc.loop += 1
        b = self.block(body, sc)
        sc.loop -= 1
        c = cast(self.expr(cond, sc), INT, self.where(vi)).fn if cond is not None else None

        def run(f):
            while True:
                r = b(f)
                if r:
                    if r == EXIT:
                        break
                    return r
                if c is not None and c(f):
                    break

        return run

    def s_exit(self, node, sc):
        if sc.loop <= 0:
            self.cerr(node[1], "break must appear inside a loop")
        return lambda f: EXIT

    def s_return(self, node, sc):
        _k, vi, expr = node
        if sc.level <= 0:
            if expr is not None:
                self.cerr(vi, "Main program cannot return a value")
            return lambda f: RETURN
        if expr is None:
            val = default_of(sc.ret)

            def run0(f):
                f[0] = val
                return RETURN

            return run0
        e = cast(self.expr(expr, sc), sc.ret, self.where(vi)).fn

        def run(f):
            f[0] = e(f)
            return RETURN

        return run

    def s_delete(self, node, sc):
        _k, vi, expr = node
        e = self.expr(expr, sc)
        if not isinstance(e.ty, Struct):
            self.cerr(vi, "Can't delete non-Newtype")
        fn, st = e.fn, e.ty

        def run(f):
            o = fn(f)
            if o is not None and o["__live"]:
                o["__live"] = False
                o["__type"].objs.remove(o)

        return run

    def s_select(self, node, sc):
        _k, vi, expr, cases, default = node
        sel = self.expr(expr, sc)
        if isinstance(sel.ty, Struct) or sel.ty is VOID:
            self.cerr(vi, "Select cannot be used with objects")
        cl = []
        for exprs, body, cvi in cases:
            ces = [cast(self.expr(x, sc), sel.ty, self.where(cvi)).fn for x in exprs]
            cl.append((ces, self.block(body, sc)))
        dfn = self.block(default, sc) if default is not None else None
        sfn = sel.fn

        def run(f):
            v = sfn(f)
            for ces, body in cl:
                for ce in ces:
                    if ce(f) == v:
                        return body(f)
            if dfn is not None:
                return dfn(f)

        return run

    def s_for(self, node, sc):
        _k, vi, var, frm, to, step, body = node
        lv = self.lvalue(var, sc)
        ty = lv.ty
        if lv.const or ty not in (INT, FLT):
            self.cerr(vi, "index variable must be integer or real")
        where = self.where(vi)
        fe = cast(self.expr(frm, sc), ty, where)
        te = cast(self.expr(to, sc), ty, where)
        se = cast(self.expr(step, sc), ty, where)
        if se.const is _NOCONST:
            self.cerr(vi, "Step value must be constant")
        sc.loop += 1
        b = self.block(body, sc)
        sc.loop -= 1
        stepv, ffn, tfn, load, store = se.const, fe.fn, te.fn, lv.load.fn, lv.store
        up = stepv > 0
        once = self.for_bound_once
        add = (lambda a, s: wrap32(a + s)) if ty is INT else (lambda a, s: f32(a + s))

        def run(f):
            store(f, ffn(f))
            bound = tfn(f) if once else None
            while True:
                t = bound if once else tfn(f)  # stmtnode.cpp:350-352: the bound is part of the loop condition
                v = load(f)
                if (v > t) if up else (v < t):
                    break
                r = b(f)
                if r:
                    if r == EXIT:
                        break
                    return r
                store(f, add(load(f), stepv))

        return run

    def s_foreach(self, node, sc):
        _k, vi, var, tname, body = node
        lv = self.lvalue(var, sc)
        st = self.structs.get(tname)
        if st is None:
            self.cerr(vi, f'Type "{tname}" not found')
        if lv.ty is not st:
            self.cerr(vi, "Incompatible object types")
        sc.loop += 1
        b = self.block(body, sc)
        sc.loop -= 1
        store = lv.store

        def run(f):
            # _bbObjEachFirst / _bbObjEachNext (basic.cpp:361-379): the next LIVE object after the current one in creation
            # order, also when the body deleted the current one (a dead object is skipped, _bbObjNext) or made new ones
            # (they are appended to the list and visited).
            after = -1
            while True:
                nxt = None
                for o in st.objs:
                    if o["__serial"] > after:
                        nxt = o
                        break
                if nxt is None:
                    store(f, None)
                    return None
                store(f, nxt)
                after = nxt["__serial"]
                r = b(f)
                if r:
                    if r == EXIT:
                        return None
                    return r

        return run

    # -- variables ---------------------------------------------------------------------------------------------------
    class _LV:
        __slots__ = ("ty", "load", "store", "kind", "slot", "const", "addr_fx")

    def lvalue(self, vn, sc):
        kind = vn[0]
        vi = vn[1]
        lv = Interp._LV()
        lv.const, lv.kind, lv.slot, lv.addr_fx = False, "other", None, 0
        if kind == "ident":
            _k, _vi, name, tag = vn
            tty = self.tag_type(tag, vi)
            d = self.find(name, sc)
            if d is None:
                d = ("local", sc.add_local(name, tty or INT), tty or INT)  # varnode.cpp:61-64 "ugly auto decl"
                sc.locals[name] = d
            if d[0] == "array":
                self.cerr(vi, f"Identifier '{name}' may not be used like this")
            if d[0] == "const":
                if tag and tty is not d[1]:
                    self.cerr(vi, "Variable type mismatch")
                lv.ty, lv.const = d[1], True
                lv.load, lv.store = mkconst(d[1], d[2]), None
                return lv
            ty = d[2]
            if tag and tty is not ty:
                self.cerr(vi, "Variable type mismatch")
            slot = d[1]
            lv.ty, lv.kind, lv.slot = ty, d[0], slot
            if d[0] == "local":
                addr = IR("LOCAL", k=slot * 4)
                lv.load = E(ty, lambda f: f[slot], _NOCONST, self._load_ir(ty, addr), 0, False)  # a callee cannot change it
                lv.store = lambda f, v: f.__setitem__(slot, v)
            else:
                addr = IR("GLOBAL", k="_v" + name)
                G = self.G
                lv.load = E(ty, lambda f: G[slot], _NOCONST, self._load_ir(ty, addr), 0, True)
                lv.store = lambda f, v: G.__setitem__(slot, v)
            return lv
        if kind == "array":
            _k, _vi, name, tag, idx = vn
            d = self.find(name, sc)
            if d is None or d[0] != "array":
                self.cerr(vi, "Array not found")
            tty = self.tag_type(tag, vi)
            if tty and tty is not d[2]:
                self.cerr(vi, "array type mismtach")
            if len(idx) != 1:
                raise NotImplementedError(f"{self.where(vi)}: multi-dimensional array access")
            ie = cast(self.expr(idx[0], sc), INT, self.where(vi))
            slot, ety, G, ifn = d[1], d[2], self.G, ie.fn
            where = self.where(vi)

            def elem(f):
                i = ifn(f)
                a = G[slot]
                if a is None:
                    raise BlitzRuntimeError(f"{where}: array {name} used before Dim")
                if i < 0 or i >= len(a):
                    raise BlitzRuntimeError(f"{where}: array {name} index {i} outside 0..{len(a) - 1}")
                return a, i

            def load(f):
                a, i = elem(f)
                return a[i]

            def store(f, v):
                a, i = elem(f)
                a[i] = v

            ir = None
            if ie.ir is not None:
                addr = IR("ADD", IR("MEM", IR("GLOBAL", k="_a" + name)), IR("MUL", ie.ir, IR("CONST", k=4)))
                ir = self._load_ir(ety, addr)
            lv.ty, lv.store, lv.addr_fx = ety, store, ie.fx
            lv.load = E(ety, load, _NOCONST, ir, ie.fx, True)
            return lv
        # field access: base\name
        _k, _vi, base, fname, tag = vn
        be = self.expr(base, sc)
        st = be.ty
        if not isinstance(st, Struct) or st is NULL:
            self.cerr(vi, "Variable must be a Type")
        idx = st.index.get(fname)
        if idx is None:
            self.cerr(vi, "Type field not found")
        fty = st.fields[idx][1]
        # FieldVarNode::semant (varnode.cpp:103-110) takes the type from the field's declaration and never looks at the
        # tag written after the field name: `enemy\playerlastx# = ...` on an Int field stores an Int.
        bfn, where = be.fn, self.where(vi)

        def obj(f):
            o = bfn(f)
            if o is None or not o["__live"]:  # _bbNullObjEx: a Null or deleted object (fields == 0)
                raise BlitzRuntimeError(f"{where}: Object does not exist")
            return o

        ir = None
        if be.ir is not None:
            ir = self._load_ir(fty, IR("ADD", IR("MEM", be.ir), IR("CONST", k=idx * 4)))
        lv.ty, lv.addr_fx = fty, be.fx
        lv.load = E(fty, lambda f: obj(f)[fname], _NOCONST, ir, be.fx, True)
        lv.store = lambda f, v: obj(f).__setitem__(fname, v)
        return lv

    @staticmethod
    def _load_ir(ty, addr):
        return _helper_call("__bbStrLoad", addr) if ty is STR else IR("MEM", addr)

    # -- expressions -------------------------------------------------------------------------------------------------
    def expr(self, node, sc):
        return getattr(self, "e_" + node[0])(node, sc)

    def e_int(self, node, sc):
        return mkconst(INT, node[2])

    def e_float(self, node, sc):
        return mkconst(FLT, node[2])

    def e_str(self, node, sc):
        return mkconst(STR, node[2])

    def e_null(self, node, sc):
        return E(NULL, lambda f: None, None, IR("CONST", k=0))

    def e_var(self, node, sc):
        return self.lvalue(node[2], sc).load

    def e_new(self, node, sc):
        st = self.structs.get(node[2])
        if st is None:
            self.cerr(node[1], "custom type name not found")

        def new(f):
            o = {n: default_of(t) for n, t in st.fields}
            o["__type"], o["__live"], o["__serial"] = st, True, st.serial
            st.serial += 1
            st.objs.append(o)
            return o

        return E(st, new, _NOCONST, _helper_call("__bbObjNew", IR("GLOBAL", k="_t" + st.name)))

    def e_cast(self, node, sc):
        ty = {"int": INT, "float": FLT, "str": STR}[node[2]]
        return cast(self.expr(node[3], sc), ty, self.where(node[1]))

    def e_uni(self, node, sc):
        _k, vi, op, x = node
        e = self.expr(x, sc)
        if e.ty not in (INT, FLT):
            self.cerr(vi, "Illegal operator for type")
        ty = e.ty
        if ty is INT:
            fns = {"+": lambda v: v, "-": lambda v: wrap32(-v), "abs": lambda v: wrap32(abs(v)),
                   "sgn": lambda v: (v > 0) - (v < 0)}
        else:
            fns = {"+": lambda v: v, "-": lambda v: -v, "abs": lambda v: abs(v), "sgn": lambda v: float((v > 0) - (v < 0))}
        op_fn = fns[op]
        if e.const is not _NOCONST:
            return mkconst(ty, op_fn(e.const))
        if op == "+":
            return e
        a = e.fn
        if op == "-":
            ir = IR("NEG" if ty is INT else "FNEG", e.ir) if e.ir is not None else None
        else:
            ir = _helper_call("__bbAbs" if op == "abs" else "__bbSgn", e.ir, flt=ty is FLT) if e.ir is not None else None
        return E(ty, lambda f: op_fn(a(f)), _NOCONST, ir, e.fx, e.reads)

    def _site_order(self, vi, desc, parent_ir, es):
        n = len(es)
        base = list(range(n))
        if self.eval_order == "ltr" or n < 2 or not order_sensitive(es):
            return tuple(base)
        if parent_ir is None or any(e.ir is None for e in es):
            raise NotImplementedError(f"{self.where(vi)}: evaluation order of {desc} needs an IR the tile model lacks")
        try:
            order, needs, _pos = x86_order(parent_ir, [e.ir for e in es])
        except _Unmodeled as ex:
            raise NotImplementedError(f"{self.where(vi)}: x86 tile model lacks IR op {ex} ({desc})")
        for k, (e, p) in enumerate(zip(es, _pos)):
            if p is None and e.fx:
                raise NotImplementedError(f"{self.where(vi)}: operand {k} of {desc} vanished in the tile model")
        self.order_log.append({"where": self.where(vi), "site": desc, "order": tuple(order), "needs": needs})
        return tuple(order)

    @staticmethod
    def _pair(opf, a, b, order):
        if order == (0, 1):
            return lambda f: opf(a(f), b(f))

        def swapped(f):
            y = b(f)
            return opf(a(f), y)

        return swapped

    def e_arith(self, node, sc):
        _k, vi, op, x, y = node
        l, r = self.expr(x, sc), self.expr(y, sc)
        if isinstance(l.ty, Struct) or isinstance(r.ty, Struct):
            self.cerr(vi, "Arithmetic operator cannot be applied to custom type objects")
        if l.ty is STR or r.ty is STR:
            if op != "+":
                self.cerr(vi, "Operator cannot be applied to strings")
            ty = STR
        elif op == "^" or l.ty is FLT or r.ty is FLT:
            ty = FLT
        else:
            ty = INT
        where = self.where(vi)
        l, r = cast(l, ty, where), cast(r, ty, where)
        if r.const is not _NOCONST and op in ("/", "mod") and not r.const:
            self.cerr(vi, "Division by zero")
        if ty is STR:
            opf, irop = (lambda a, b: a + b), "__bbStrConcat"
        elif ty is INT:
            opf = {"+": lambda a, b: wrap32(a + b), "-": lambda a, b: wrap32(a - b), "*": lambda a, b: wrap32(a * b),
                   "/": lambda a, b: _idiv(a, b, where), "mod": lambda a, b: _imod(a, b, where)}[op]
            irop = {"+": "ADD", "-": "SUB", "*": "MUL", "/": "DIV", "mod": "__bbMod"}[op]
        else:
            opf = {"+": lambda a, b: f32(a + b), "-": lambda a, b: f32(a - b), "*": lambda a, b: f32(a * b),
                   "/": _fdiv, "mod": _fmod, "^": _fpow}[op]
            irop = {"+": "FADD", "-": "FSUB", "*": "FMUL", "/": "FDIV", "mod": "__bbFMod", "^": "__bbFPow"}[op]
        if l.const is not _NOCONST and r.const is not _NOCONST:
            return mkconst(ty, opf(l.const, r.const))
        ir = None
        if l.ir is not None and r.ir is not None:
            ir = (_helper_call(irop, l.ir, r.ir, flt=(ty is FLT)) if irop.startswith("__")
                  else IR(irop, l.ir, r.ir))
        e = E(ty, None, _NOCONST, ir, l.fx | r.fx, l.reads or r.reads)
        order = self._site_order(vi, f"operator {op}", ir, [l, r])
        e.fn = self._pair(opf, l.fn, r.fn, order)
        return e

    def e_bin(self, node, sc):
        _k, vi, op, x, y = node
        where = self.where(vi)
        l, r = cast(self.expr(x, sc), INT, where), cast(self.expr(y, sc), INT, where)
        opf = {"and": lambda a, b: a & b, "or": lambda a, b: a | b, "xor": lambda a, b: a ^ b,
               "shl": lambda a, b: wrap32(a << (b & 31)), "shr": lambda a, b: wrap32((a & 0xFFFFFFFF) >> (b & 31)),
               "sar": lambda a, b: a >> (b & 31)}[op]
        if l.const is not _NOCONST and r.const is not _NOCONST:
            return mkconst(INT, opf(l.const, r.const))
        ir = IR(op.upper(), l.ir, r.ir) if l.ir is not None and r.ir is not None else None
        e = E(INT, None, _NOCONST, ir, l.fx | r.fx, l.reads or r.reads)
        e.fn = self._pair(opf, l.fn, r.fn, self._site_order(vi, f"operator {op}", ir, [l, r]))
        return e

    def e_rel(self, node, sc):
        _k, vi, op, x, y = node
        l, r = self.expr(x, sc), self.expr(y, sc)
        where = self.where(vi)
        if isinstance(l.ty, Struct) or isinstance(r.ty, Struct):
            if op not in ("=", "<>"):
                self.cerr(vi, "Illegal operator for custom type objects")
            oty = r.ty if l.ty is NULL else l.ty
        elif l.ty is STR or r.ty is STR:
            oty = STR
        elif l.ty is FLT or r.ty is FLT:
            oty = FLT
        else:
            oty = INT
        l, r = cast(l, oty, where), cast(r, oty, where)
        if isinstance(oty, Struct):
            # _bbObjCompare (basic.cpp:321-323) compares the `fields` pointers: a deleted object has none, so it equals Null
            # (and every other deleted object) while a variable still points at it.
            def okey(o):
                return id(o) if o is not None and o["__live"] else 0

            opf = (lambda a, b: int(okey(a) == okey(b))) if op == "=" else (lambda a, b: int(okey(a) != okey(b)))
        else:
            opf = {"=": lambda a, b: int(a == b), "<": lambda a, b: int(a < b), ">": lambda a, b: int(a > b),
                   "<=": lambda a, b: int(a <= b), ">=": lambda a, b: int(a >= b), "<>": lambda a, b: int(a != b)}[op]
        if l.const is not _NOCONST and r.const is not _NOCONST and not isinstance(oty, Struct):
            return mkconst(INT, opf(l.const, r.const))
        ir = None
        if l.ir is not None and r.ir is not None:
            name = {"=": "EQ", "<": "LT", ">": "GT", "<=": "LE", ">=": "GE", "<>": "NE"}[op]
            if oty is FLT:
                ir = IR("FSET" + name, l.ir, r.ir)
            elif oty is STR:
                ir = IR("SET" + name, _helper_call("__bbStrCompare", l.ir, r.ir), IR("CONST", k=0))
            elif isinstance(oty, Struct):
                ir = IR("SET" + name, _helper_call("__bbObjCompare", l.ir, r.ir), IR("CONST", k=0))
            else:
                ir = IR("SET" + name, l.ir, r.ir)
        e = E(INT, None, _NOCONST, ir, l.fx | r.fx, l.reads or r.reads)
        e.fn = self._pair(opf, l.fn, r.fn, self._site_order(vi, f"comparison {op}", ir, [l, r]))
        return e

    # -- calls -------------------------------------------------------------------------------------------------------
    def e_call(self, node, sc):
        return self.call_expr(node, sc)

    def call_expr(self, node, sc):
        _k, vi, name, tag, args = node
        fd = self.funcs.get(name) or self.builtins.get(name)
        if fd is None:
            self.cerr(vi, f"Function '{name}' not found")
        t = self.tag_type(tag, vi)
        if t is not None and fd.ret is not t:
            self.cerr(vi, "incorrect function return type")
        where = self.where(vi)
        es = [self.expr(a, sc) for a in args]
        if len(es) > len(fd.params):
            self.cerr(vi, "Too many parameters")
        for k, p in enumerate(fd.params):
            if k < len(es):
                es[k] = cast(es[k], p.ty, where)
            elif p.default is None:
                self.cerr(vi, "Not enough parameters")
            else:
                es.append(mkconst(p.ty, p.default))
        user = fd.py is None
        effect = USER_EFFECT if user else fd.effect
        ir = None
        if all(e.ir is not None for e in es):
            chain = None
            for k in range(len(es) - 1, -1, -1):  # ExprSeqNode::translate: SEQ(M0, SEQ(M1, ...))
                m = IR("MOVE", es[k].ir, IR("MEM", IR("ARG", k=k * 4)))
                chain = IR("SEQ", m, chain)
            ir = IR("FCALL" if fd.ret is FLT else "CALL", IR("GLOBAL", k="_f" + name), chain, k=len(es) * 4)
        fx = effect
        for e in es:
            fx |= e.fx
        reads = any(e.reads for e in es)
        order = self._site_order(vi, f"call {name}", ir, es)
        argfns = [e.fn for e in es]
        n = len(argfns)
        ident = order == tuple(range(n))
        if user:
            run = self._user_call(fd, argfns, order, ident, n)
        else:
            py = fd.py
            if ident:
                run = lambda f: py(*[a(f) for a in argfns])  # noqa: E731
            else:
                def run(f):
                    vals = [None] * n
                    for k in order:
                        vals[k] = argfns[k](f)
                    return py(*vals)
        return E(fd.ret, run, _NOCONST, ir, fx, reads)

    def _user_call(self, fd, argfns, order, ident, n):
        def run(f):
            if ident:
                vals = [a(f) for a in argfns]
            else:
                vals = [None] * n
                for k in order:
                    vals[k] = argfns[k](f)
            return self._run_user(fd, vals)

        return run

    def _run_user(self, fd, vals):
        nf = fd.tmpl[:]
        nf[1:1 + len(vals)] = vals
        if fd.before is not None:
            fd.before(vals)
        fd.body(nf)
        if fd.after is not None:
            fd.after(vals, nf[0])
        return nf[0]
