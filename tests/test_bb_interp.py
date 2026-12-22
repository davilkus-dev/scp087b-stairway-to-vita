"""Tests of tests/bb_interp.py (a Blitz3D BASIC subset interpreter) and of the map-generation twin built on it.

Everything here is a host check of the interpreter's semantics against the Blitz3D compiler sources it was written
from (reference/blitz3d/compiler, bbruntime); nothing ran on a PS Vita and the game was not built. Where the quick
reading of a construct and the compiler disagree, the test pins the compiler's behaviour and says so.
"""

import hashlib
import re
import struct
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

import bb_interp  # noqa: E402
from bb_interp import (RNG_EFFECT, BlitzCompileError, BlitzRuntimeError, Interp, f32, wrap32)  # noqa: E402
import generation_twin  # noqa: E402

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import generate_blitz_vectors as vec  # noqa: E402


def run(src, ticks=None, **kw):
    """Compile src, run its main program, return the Interp. A builtin Tick(v) logs v into `ticks` and returns v."""
    log = ticks if ticks is not None else []

    def tick(v):
        log.append(v)
        return v

    it = Interp(src, extra_builtins=[("%Tick%v", tick, RNG_EFFECT)], stubs=False, **kw)
    it.run_main()
    return it


class TestNumbers(unittest.TestCase):
    def test_untyped_variable_is_an_int_even_when_a_float_is_assigned(self):
        it = run("""
Global a
Global b
Global c
Global d
Global e# = 7.5
a = 7.5
b = 0.5
c = 2.5
d = -0.5
""")
        self.assertEqual([it.get_global(n) for n in "abcd"], [8, 0, 2, 0])  # nearest, ties to even
        self.assertEqual(it.get_global("e"), 7.5)

    def test_local_declares_floats_and_parameters_take_their_type_from_the_suffix(self):
        it = run("""
Function f#(a, b#, c$)
	Local x#, y#, z
	x = a / 2
	y = b / 2
	z = 7.5
	Return x + y + z + Len2(c)
End Function
Function Len2(s$)
	Return 100
End Function
Global r# = f(5, 5, "abc")
""")
        self.assertEqual(it.get_global("r"), 2.0 + 2.5 + 8 + 100)  # x = 5 / 2 -> int division 2, then stored as 2.0

    def test_float_to_int_in_arguments_and_int_function(self):
        it = run("""
Function twice(n)
	Return n * 2
End Function
Global a = twice(2.5)
Global b = twice(3.5)
Global c = Int(1.5)
Global d = Int(-2.5)
""")
        self.assertEqual([it.get_global(n) for n in "abcd"], [4, 8, 2, -2])

    def test_integer_division_and_mod_truncate_toward_zero(self):
        it = run("""
Global n = -7
Global a = n / 2
Global b = n Mod 2
Global c = 7 / -2
Global d = 7 Mod -2
Global e = 2147483647
Global w = e + 1
Global m# = -7.5
Global fm# = m Mod 2
""")
        self.assertEqual([it.get_global(k) for k in "abcd"], [-3, -1, -3, 1])
        self.assertEqual(it.get_global("w"), -2147483648)
        self.assertEqual(it.get_global("fm"), -1.5)  # fmod

    def test_division_by_zero_is_a_runtime_error_for_ints_and_inf_for_floats(self):
        with self.assertRaises(BlitzRuntimeError):
            run("Global z = 0\nGlobal a = 5 / z")
        it = run("Global z# = 0.0\nGlobal a# = 5 / z\nGlobal b# = -5 / z")
        self.assertEqual((it.get_global("a"), it.get_global("b")), (float("inf"), float("-inf")))
        with self.assertRaises(BlitzCompileError):  # compile-time constant check, exprnode.cpp:391-395
            run("Global a = 5 / 0")

    def test_float32_rounding_after_every_operation(self):
        it = run("Global a# = 0.1 + 0.2\nGlobal x# = 0.1\nGlobal y# = 0.2\nGlobal b# = x + y\nGlobal c# = x * y")
        f = lambda v: struct.unpack("<f", struct.pack("<f", v))[0]  # noqa: E731
        self.assertEqual(it.get_global("a"), f(f(0.1) + f(0.2)))
        self.assertEqual(it.get_global("b"), f(f(0.1) + f(0.2)))
        self.assertEqual(it.get_global("c"), f(f(0.1) * f(0.2)))
        self.assertNotEqual(it.get_global("a"), 0.1 + 0.2)
        self.assertEqual(it.get_global("x"), f(0.1))  # a float literal is itself rounded
        for v in (0.1, 1e-45, 3.4e38, -2.5, 16777217.0):
            self.assertEqual(f32(v), vec.f32(v))
        self.assertEqual((f32(1e39), f32(-1e39)), (float("inf"), float("-inf")))
        self.assertEqual(wrap32(2 ** 31), -2 ** 31)

    def test_int_float_mix_promotes_to_float_and_compares_as_float(self):
        it = run("Global a# = 1 / 2\nGlobal b# = 1 / 2.0\nGlobal c = 1 < 1.5\nGlobal d = 2 = 2.0")
        self.assertEqual([it.get_global(k) for k in "abcd"], [0.0, 0.5, 1, 1])

    def test_strings_convert_from_numbers(self):
        it = run("""
Global s$ = "a" + 5
Global t$ = (3 + 2)
Global u$ = 1.5
Global v$ = "x" + 2.0
Global eq = "abc" = "abc"
Global ne = "abc" = "abd"
Global n = "12abc" + 1
""")
        self.assertEqual([it.get_global(k) for k in ("s", "t", "u", "v")], ["a5", "5", "1.5", "x2.0"])
        self.assertEqual([it.get_global("eq"), it.get_global("ne")], [1, 0])


class TestLogic(unittest.TestCase):
    def test_and_or_xor_are_bitwise_and_evaluate_both_operands_in_order(self):
        for order in ("x86", "ltr"):
            ticks = []
            it = run("Global a = Tick(0) And Tick(5)\nGlobal b = Tick(1) Or Tick(2)\nGlobal c = Tick(3) Xor Tick(6)",
                     ticks, eval_order=order)
            self.assertEqual(ticks, [0, 5, 1, 2, 3, 6], order)  # no short circuit, left operand first
            self.assertEqual([it.get_global(k) for k in "abc"], [0, 3, 5])

    def test_and_or_xor_share_one_precedence_and_associate_left(self):
        it = run("Global a = 1 Or 0 And 0\nGlobal b = 0 And 1 Or 1\nGlobal c = 1 Or 1 Xor 1\nGlobal d = 6 And 3 = 3")
        # (1 Or 0) And 0 = 0 (C precedence would give 1); (0 And 1) Or 1 = 1; (1 Or 1) Xor 1 = 0;
        # comparison binds tighter than And: 6 And (3 = 3) = 6 And 1 = 0
        self.assertEqual([it.get_global(k) for k in "abcd"], [0, 1, 0, 0])

    def test_not_covers_the_whole_rest_of_the_expression(self):
        it = run("Global a = Not 2 = 3\nGlobal b = Not 0\nGlobal c = Not 5\nGlobal d = (Not 2) = 3")
        self.assertEqual([it.get_global(k) for k in "abcd"], [1, 1, 0, 0])  # parser.cpp:534-541

    def test_unary_minus_binds_to_the_operand_only(self):
        it = run("Global i = 4\nGlobal a# = -(i-1)*2-1.0\nGlobal b = -i * 2 - 1\nGlobal c = - -3")
        self.assertEqual([it.get_global(k) for k in "abc"], [-7.0, -9, 3])

    def test_comments_constants_and_case_expressions(self):
        it = run("""
Const ONE = 1, TWO = 1 + 1, THREE% = TWO + 1 ; a comment
Global s$ = "a;b" ; not a comment inside the string
Global r
Select 3
	Case ONE
		r = 10
	Case THREE, 99
		r = 30
End Select
""")
        self.assertEqual((it.get_global("s"), it.get_global("r"), it.get_global("THREE")), ("a;b", 30, 3))
        with self.assertRaises(BlitzCompileError):
            run("Const A = 1\nA = 2")

    def test_one_line_if_keeps_all_statements_in_the_branch(self):
        it = run("""
Global a = 0
Global b = 0
Global c = 0
Global d = 0
If 0 Then a = 5 : b = 5
If 1 Then c = 1 : d = 2 Else c = 8 : d = 9
If 0 Then c = 3 : d = 4 Else c = c + 10 : d = d + 10
""")
        self.assertEqual([it.get_global(k) for k in "abcd"], [0, 0, 11, 12])

    def test_block_if_elseif_else_and_else_if(self):
        it = run("""
Function pick(n)
	If n = 1 Then
		Return 10
	ElseIf n = 2
		Return 20
	Else If n = 3 Then
		Return 30
	Else
		Return 40
	EndIf
End Function
Global a = pick(1)
Global b = pick(2)
Global c = pick(3)
Global d = pick(4)
Function m#(x#, y#)
	If x < y Then Return x Else Return y
End Function
Global e# = m(2.5, 1.5)
""")
        self.assertEqual([it.get_global(k) for k in "abcde"], [10, 20, 30, 40, 1.5])

    def test_select_case_with_two_values_default_and_no_fall_through(self):
        ticks = []
        it = run("""
Function f(n)
	Local r = 0
	Select Tick(n)
		Case 1, 2
			r = 12
		Case 3
			r = 3
		Case 3
			r = 33
		Default
			r = 99
	End Select
	Return r
End Function
Global a = f(1)
Global b = f(2)
Global c = f(3)
Global d = f(7)
Global s$ = "two"
Global e
Select s
	Case "one"
		e = 1
	Case "two", "deux"
		e = 2
End Select
""", ticks)
        self.assertEqual([it.get_global(k) for k in "abcde"], [12, 12, 3, 99, 2])  # first match wins on a repeated Case
        self.assertEqual(ticks, [1, 2, 3, 7])  # the selector is evaluated once per Select

    def test_for_loop_bound_is_part_of_the_condition_and_runs_on_every_check(self):
        # stmtnode.cpp:329-355 compiles `toExpr` into the loop condition. The older note "evaluated once" in
        # docs/IMPLEMENTATION_PLAN.md does not match the compiler; for_bound_once=True is that reading.
        ticks = []
        it = run("Global n\nGlobal body\nFor n = 1 To Tick(3)\n\tbody = body + 1\nNext", ticks)
        self.assertEqual(ticks, [3, 3, 3, 3])  # checks at n = 1, 2, 3 (run) and 4 (exit)
        self.assertEqual((it.get_global("n"), it.get_global("body")), (4, 3))
        ticks = []
        it = run("Global n\nGlobal body\nFor n = 1 To Tick(3)\n\tbody = body + 1\nNext", ticks, for_bound_once=True)
        self.assertEqual(ticks, [3])
        self.assertEqual((it.get_global("n"), it.get_global("body")), (4, 3))

    def test_for_step_exit_while_and_repeat(self):
        it = run("""
Global s
Global i
For i = 10 To 1 Step -3
	s = s + i
Next
Global t
For i = 1 To 10
	If i > 3 Then Exit
	t = t + 1
Next
Global w = 3
Global x
While w > 0
	x = x + w
	w = w - 1
Wend
Global r = 0
Repeat
	r = r + 1
Until r >= 4
Global f#
Global k#
For k = 0 To 1 Step 0.25
	f = f + 1
Next
""")
        self.assertEqual([it.get_global(k) for k in ("s", "i", "t", "x", "r", "f")], [10 + 7 + 4 + 1, 4, 3, 6, 4, 5.0])

    def test_exit_leaves_only_the_innermost_loop_through_select(self):
        it = run("""
Global n
Global i
Global j
For i = 1 To 3
	For j = 1 To 3
		Select j
			Case 2
				Exit
		End Select
		n = n + 1
	Next
Next
""")
        self.assertEqual(it.get_global("n"), 3)  # j = 1 counted, j = 2 exits, for each of the three i

    def test_dim_makes_n_plus_one_zeroed_slots(self):
        it = run("Dim A(3)\nDim S$(2)\nGlobal n = 3\nDim B#(n)\nA(3) = 7\nS(1) = \"x\"")
        self.assertEqual(it.get_array("A"), [0, 0, 0, 7])
        self.assertEqual(it.get_array("S"), ["", "x", ""])
        self.assertEqual(it.get_array("B"), [0.0] * 4)
        with self.assertRaises(BlitzRuntimeError):
            run("Dim A(3)\nA(4) = 1")
        with self.assertRaises(BlitzRuntimeError):
            run("Dim A(3)\nGlobal i = -1\nGlobal x = A(i)")

    def test_names_are_case_insensitive_and_suffix_free_after_the_first_use(self):
        it = run("Global Foo# = 1.5\nfoo = FOO + 1\nDim Arr(2)\narr(1) = 4\nGlobal x = ARR(1)\n")
        self.assertEqual((it.get_global("foo"), it.get_global("x")), (2.5, 4))
        with self.assertRaises(BlitzCompileError):
            run("Global a#\nGlobal b = a%")  # Variable type mismatch

    def test_globals_are_visible_in_functions_and_undeclared_names_are_function_locals(self):
        it = run("""
Global g = 5
Function f()
	g = g + 1
	t = 7
	Return t + u
End Function
Global r = f()
Global t2 = f()
""")
        self.assertEqual((it.get_global("g"), it.get_global("r")), (7, 7))  # u and t start at 0 on every call
        with self.assertRaises(KeyError):
            it.get_global("t")

    def test_function_defaults_recursion_and_return_types(self):
        it = run("""
Function fact(n)
	If n <= 1 Then Return 1
	Return n * fact(n - 1)
End Function
Function add(a, b = 10)
	Return a + b
End Function
Function half#(n)
	Return n / 2.0
End Function
Function nothing()
End Function
Global a = fact(6)
Global b = add(1)
Global c = add(1, 2)
Global d# = half(5)
Global e = nothing()
Global f = half(5)
""")
        self.assertEqual([it.get_global(k) for k in "abcdef"], [720, 11, 3, 2.5, 0, 2])

    def test_types_new_fields_return_object_and_delete(self):
        it = run("""
Type THING
	Field n
	Field f#
	Field s$
	Field other.THING
End Type
Function make.THING(k)
	t.THING = New THING
	t\\n = k
	t\\f = k + 0.5
	t\\s = "n" + k
	Return t
End Function
Global a.THING = make(3)
Global b.THING = make(4)
Global an = a\\n
Global bs$ = b\\s
Global bf# = b\\f
Global nul = b\\other = Null
Global same = a = a
Global diff = a <> b
Delete a
""")
        self.assertEqual([it.get_global(k) for k in ("an", "bs", "bf", "nul", "same", "diff")], [3, "n4", 4.5, 1, 1, 1])
        self.assertEqual(len(it.objects("THING")), 1)

    def test_unknown_function_and_unsupported_constructs_name_the_line(self):
        with self.assertRaises(BlitzCompileError) as cm:
            run("Global a = 1\nGlobal b = Nonsense(2)")
        self.assertIn("<string>:2", str(cm.exception))
        self.assertIn("nonsense", str(cm.exception))
        for text, what in (("Goto skip", "Goto"), ("Global x = First T", "First"),
                           ("Global x = Handle y", "Handle"), ("Dim A(2,2)", "multi-dimensional")):
            with self.assertRaises(NotImplementedError) as cm:
                run(text)
            self.assertIn(what, str(cm.exception))
            self.assertRegex(str(cm.exception), r"<string>:\d+")
        with self.assertRaises(BlitzCompileError):
            run("Global a = 1\nExit")
        with self.assertRaises(BlitzCompileError):
            run("Function f(a)\nEnd Function\nGlobal b = f()")  # Not enough parameters
        with self.assertRaises(BlitzCompileError):
            run("Function f(a)\nEnd Function\nGlobal b = f(1, 2)")  # Too many parameters

    def test_rand_swaps_reversed_bounds_and_matches_the_repository_helpers(self):
        it = run("SeedRnd 77\nGlobal a = Rand(8, 0)\nSeedRnd 77\nGlobal b = Rand(0, 8)\nGlobal c = Rand(50)\nGlobal d# = Rnd(2, 3)\n"
                 "Global s = RndSeed()")
        self.assertEqual(it.get_global("a"), it.get_global("b"))
        state = vec.seed_state(77)
        state, a = vec.rand(state, 0, 8)
        state, c = vec.rand(state, 1, 50)  # Rand(n) is Rand(1, n): `to` defaults to 1 and the bounds are swapped
        state, d = vec.rnd(state, 2, 3)
        self.assertEqual((it.get_global("a"), it.get_global("c"), it.get_global("d"), it.get_global("s")), (a, c, d, state))

    def test_the_sign_condition_calls_both_rands_even_for_low_floors(self):
        # game.bb:2091 shape: (n > 70 And Rand(6) = 1) Or (n > 100 And Rand(3) = 1) draws twice for every floor
        src = ("SeedRnd 5\nGlobal n = 5\nGlobal hit\nIf (n > 70 And Rand(6) = 1) Or (n > 100 And Rand(3) = 1) Then hit = 1\n"
               "Global s = RndSeed()")
        it = run(src)
        state = vec.seed_state(5)
        state, _ = vec.draw(state)
        state, _ = vec.draw(state)
        self.assertEqual((it.get_global("s"), it.get_global("hit")), (state, 0))
        self.assertEqual([(s["where"], s["order"]) for s in it.order_log], [("<string>:4", (0, 1))])  # left side first


class TestEvaluationOrderModel(unittest.TestCase):
    """The x86 back end evaluates the child with the larger register need first (compiler/codegen_x86/tile.cpp:92-135)."""

    def test_two_equal_operands_and_two_equal_arguments_go_left_to_right(self):
        ticks = []
        run("Function two(a, b)\nEnd Function\ntwo(Tick(1), Tick(2))\nGlobal x = Tick(3) + Tick(4)", ticks)
        self.assertEqual(ticks, [1, 2, 3, 4])

    def test_three_and_four_equal_arguments_are_not_left_to_right(self):
        # SEQ(M0, SEQ(M1, SEQ(M2, ...))): the tail has the larger need, so it runs first (exprnode.cpp:100-107)
        ticks = []
        it = run("Function three(a, b, c)\nEnd Function\nthree(Tick(0), Tick(1), Tick(2))", ticks)
        self.assertEqual(ticks, [1, 2, 0])
        self.assertEqual(it.order_log[0]["order"], (1, 2, 0))
        ticks = []
        run("Function four(a, b, c, d)\nEnd Function\nfour(Tick(0), Tick(1), Tick(2), Tick(3))", ticks)
        self.assertEqual(ticks, [2, 3, 1, 0])
        ticks = []
        run("Function four(a, b, c, d)\nEnd Function\nfour(Tick(0), Tick(1), Tick(2), Tick(3))", ticks, eval_order="ltr")
        self.assertEqual(ticks, [0, 1, 2, 3])

    def test_a_heavier_right_operand_runs_first(self):
        ticks = []
        it = run("Global x = Tick(1) + (Tick(2) + Tick(3))", ticks)
        self.assertEqual(ticks, [2, 3, 1])
        self.assertEqual(it.get_global("x"), 6)

    def test_pure_siblings_are_not_reordered(self):
        it = run("Function f(a, b, c, d)\nEnd Function\nGlobal q = 1\nf(q, q + 1, q * 2, q)")
        self.assertEqual(it.order_log, [])

    def test_the_createglimpse_call_shape(self):
        """game.bb:2177: three arguments contain a Rand; needs [2, 1, 2, 2] give the order 2, 3, 1, 0."""
        src = """
Dim Tex(4)
Function glimpse(nx#, ny#, nz#, texture)
End Function
Function go()
	Local fz#, fy#
	startx = 8
	endx = 0
	glimpse(Floor(Rand(startx, endx)) + 0.5, fy, Floor(Rand(fz, fz + 5.0)) + 0.5, Tex(Rand(0, 3)))
End Function
go()
"""
        it = run(src)
        site = next(s for s in it.order_log if s["site"] == "call glimpse")
        self.assertEqual((site["needs"], site["order"]), ([2, 1, 2, 2], (2, 3, 1, 0)))
        seen = []

        def rand(a, b):
            seen.append((a, b))
            return a

        it2 = Interp(src, extra_builtins=[("%Rand%from%to=1", rand, RNG_EFFECT)], stubs=False)
        it2.run_main()
        self.assertEqual(seen, [(0, 5), (0, 3), (8, 0)])  # z, texture, x  (fz is 0: Rand(0, 0 + 5.0 -> 5))


class TestDriver(unittest.TestCase):
    LINE = re.compile(r"^(seed=-?\d+ section=(upper|lower|second)|ambient_timer=\d+|match_timer=\d+|rng_after_map=\d+|"
                      r"rng_after_glimpses=\d+|rng_final=\d+|act \d+ -?\d+ -?\d+|floor \d+ gfx/[a-z0-9_.]+ (-|[0-9a-f]+)|"
                      r"glimpse -?[0-9.e+-]+ -?[0-9.e+-]+ -?[0-9.e+-]+ [0-3]|mapstring [0-9]*)$")

    def test_source_files_match_the_recorded_hashes(self):
        sums = {}
        for line in (ROOT / "reference/original/SHA256SUMS").read_text().splitlines():
            digest, _, path = line.partition("  ")
            sums[path] = digest
        for name in ("game.bb", "server.bb"):
            path = "./scp087b-ee-v4.1/source/" + name
            data = (ROOT / "reference/original" / path).read_bytes()
            self.assertEqual(hashlib.sha256(data).hexdigest(), sums[path], name)

    def test_builtin_declarations_are_the_ones_in_the_blitz3d_runtime(self):
        text = "".join(p.read_text(errors="replace") for p in (ROOT / "reference/blitz3d/bbruntime").glob("*.cpp"))
        known = set(re.findall(r'rtSym\(\s*"([^"]+)"', text))
        it = Interp("Global a = 1")
        self.assertGreater(len(it.builtins), 25)
        for name, fd in it.builtins.items():
            self.assertIn(fd.decl, known, name)

    def test_dump_is_deterministic_and_has_211_act_lines(self):
        a = generation_twin.generate(1, "upper")
        b = generation_twin.generate(1, "upper")
        self.assertEqual(a, b)
        self.assertEqual(sum(1 for ln in a.split("\n") if ln.startswith("act ")), 211)

    def test_smoke_three_seeds_three_sections(self):
        for seed in (1, 12345, -987654321):
            dumps = {}
            for section in ("upper", "lower", "second"):
                text = generation_twin.generate(seed, section)
                self.assertTrue(text.endswith("\n") and not text.endswith("\n\n"))
                lines = text.split("\n")[:-1]
                for ln in lines:
                    self.assertRegex(ln, self.LINE)
                self.assertEqual(text, generation_twin.generate(seed, section))
                kinds = [ln.split(" ")[0].split("=")[0] for ln in lines]
                self.assertEqual(kinds[:6], ["seed", "ambient_timer", "match_timer", "rng_after_map", "rng_after_glimpses",
                                             "rng_final"])
                self.assertEqual([ln.split(" ")[1] for ln in lines if ln.startswith("act ")],
                                 [str(i) for i in range(211)])
                self.assertEqual(kinds, sorted(kinds, key=["seed", "ambient_timer", "match_timer", "rng_after_map",
                                                           "rng_after_glimpses", "rng_final", "act", "floor", "glimpse",
                                                           "mapstring"].index))
                values = {ln.split("=")[0]: int(ln.split("=")[1]) for ln in lines[1:6]}
                self.assertTrue(500 <= values["ambient_timer"] <= 2000)
                self.assertTrue(15600 <= values["match_timer"] <= 30000)
                for k in ("rng_after_map", "rng_after_glimpses", "rng_final"):
                    self.assertTrue(1 <= values[k] <= 2147483646)
                floors = [ln.split(" ") for ln in lines if ln.startswith("floor ")]
                nums = [int(f[1]) for f in floors]
                self.assertEqual(nums, sorted(nums))
                self.assertIn(200, nums)  # the ending scene (game.bb:2742)
                self.assertTrue(all(f[3] == "-" for f in floors if int(f[1]) in (0, 140)))
                self.assertTrue(all(f[3] != "-" for f in floors if int(f[1]) not in (0, 140)))
                glimpses = [ln for ln in lines if ln.startswith("glimpse ")]
                self.assertEqual(len(glimpses) == 0, section == "second")
                dumps[section] = lines
                mapstring = lines[-1][len("mapstring "):]
                self.assertEqual(len(mapstring), {"upper": 2 * 136, "lower": 2 * 87, "second": 0}[section])
                if section == "second":
                    self.assertEqual(values["rng_after_map"], values["rng_after_glimpses"])
                    self.assertEqual(min(nums), 140)
                else:
                    self.assertEqual(min(nums), {"upper": 0, "lower": 49}[section])
            self.assertNotEqual(dumps["upper"], dumps["lower"])

    def test_fixed_floors_and_hand_derived_start_of_the_upper_section(self):
        lines = generation_twin.generate(1, "upper").split("\n")
        act = {int(p[1]): (int(p[2]), int(p[3])) for p in (ln.split(" ") for ln in lines if ln.startswith("act "))}
        for floor, (action, timer) in {1: (8, 1), 7: (13, 1), 50: (43, 1), 92: (45, 1), 126: (46, 1), 127: (25, 1),
                                       128: (33, 2), 129: (33, 2), 199: (0, 2), 200: (0, 2)}.items():
            self.assertEqual(act[floor], (action, timer), floor)
        # game.bb:707 and 2296-2302 worked out by hand with the repository RNG helpers
        state = vec.seed_state(1)
        state, ambient = vec.rand(state, 500, 2000)
        state, t1 = vec.rand(state, 3, 4)
        state, timer1 = vec.rand(state, 1, 150)
        state, t2 = vec.rand(state, 5, 6)
        state, timer2 = vec.rand(state, 1, 150)
        self.assertEqual(lines[1], f"ambient_timer={ambient}")
        self.assertEqual((act[t1], act[t2]), ((15, timer1), (16, timer2)))
        self.assertEqual([ln for ln in lines if ln.startswith("floor ")][:3], ["floor 0 gfx/map0.x -",
                                                                                "floor 1 gfx/map.x 32",
                                                                                "floor 2 gfx/map.x 33"])

    def test_lower_section_starts_at_floor_49_and_clears_the_floors_before_it(self):
        lines = generation_twin.generate(5, "lower").split("\n")
        act = {int(p[1]): (int(p[2]), int(p[3])) for p in (ln.split(" ") for ln in lines if ln.startswith("act "))}
        self.assertEqual([act[i] for i in range(0, 50)], [(0, 0)] * 50)
        self.assertEqual(act[50], (43, 0))  # FloorTimer(50) = 0 (game.bb:2543)
        floors = [ln.split(" ") for ln in lines if ln.startswith("floor ")]
        self.assertEqual(floors[0][:3], ["floor", "49", "gfx/map_a1_transition.x"])

    def test_the_sign_texts_are_what_createfloor_draws(self):
        # floors 1..40 can only show floornum+1 (game.bb:2088); the random branch needs floornum > 70
        for seed in (3, 4, 5):
            for ln in generation_twin.generate(seed, "upper").split("\n"):
                if ln.startswith("floor "):
                    _f, num, _room, sign = ln.split(" ")
                    if 0 < int(num) <= 40:
                        self.assertEqual(bytes.fromhex(sign).decode(), str(int(num) + 1))
                    if sign != "-":
                        self.assertTrue(1 <= len(bytes.fromhex(sign)) <= 10)

    def test_glimpse_arguments_come_from_the_original_arithmetic(self):
        # Rand(StartX, EndX) takes 7.5 and 0.5 as 8 and 0 (ties to even), so the original's x can be 8.5; the repaired text
        # (tests/bb_fixes_3.py, D-182 OB-015) stands that glimpse at 7.5, inside the room
        xs, zs = set(), set()
        for seed in range(1, 25):
            for ln in generation_twin.generate(seed, "upper").split("\n"):
                if ln.startswith("glimpse "):
                    _g, x, y, z, tex = ln.split(" ")
                    xs.add(float(x))
                    zs.add(float(z))
                    self.assertEqual(float(y) % 2, 1.0)  # -(i-1)*2-1.0
                    self.assertEqual(float(x) % 1, 0.5)
        self.assertEqual(min(xs), 0.5)
        self.assertEqual(max(xs), 7.5)
        self.assertTrue(min(zs) >= -6.5 and max(zs) <= 5.5)

    def test_evaluation_order_changes_only_the_glimpse_values(self):
        x86 = generation_twin.generate(9, "upper").split("\n")
        ltr = generation_twin.generate(9, "upper", eval_order="ltr").split("\n")
        self.assertEqual(len(x86), len(ltr))
        differing = {ln.split(" ")[0] for a, b in zip(x86, ltr) if a != b for ln in (a,)}
        self.assertEqual(differing, {"glimpse"})
        once = generation_twin.generate(9, "upper", for_bound_once=True)
        self.assertNotEqual(once.split("\n")[3:], x86[3:])


class TestObjects(unittest.TestCase):
    """M5 step 5.2: For ... Each, Delete inside the loop and what a variable that still holds a deleted object is."""

    TYPE = "Type T\n\tField n\n\tField f#\nEnd Type\n"

    def test_each_visits_live_objects_in_creation_order_and_survives_a_delete_of_the_current_one(self):
        ticks = []
        run(self.TYPE + """
Local a.T, i
For i = 1 To 5
	a = New T
	a\\n = i
Next
For a = Each T
	Tick(a\\n)
	If a\\n Mod 2 = 0 Then Delete a
Next
For a = Each T
	Tick(a\\n * 10)
Next
""", ticks)
        self.assertEqual(ticks, [1, 2, 3, 4, 5, 10, 30, 50])

    def test_a_deleted_object_equals_null_but_the_variable_keeps_it(self):
        it = run(self.TYPE + """
Global keep.T
Global r1
Global r2
Global r3
keep = New T
r1 = (keep <> Null)
Delete keep
r2 = (keep <> Null)
Local x.T = New T
r3 = (keep = x)          ; a live object is not the dead one
""")
        self.assertEqual((it.get_global("r1"), it.get_global("r2"), it.get_global("r3")), (1, 0, 0))
        self.assertEqual(len(it.objects("T")), 1)

    def test_a_field_of_a_deleted_object_stops_the_program(self):
        with self.assertRaises(BlitzRuntimeError) as cm:
            run(self.TYPE + "Local a.T = New T\nDelete a\nGlobal x = a\\n\n")
        self.assertIn("does not exist", str(cm.exception))

    def test_a_field_access_takes_the_fields_type_not_the_suffix_of_the_access(self):
        # varnode.cpp:103-110: `a\n# = 2.5` on an Int field stores 2 (nearest even); `a\f = 1.5` on a float field stores 1.5
        it = run(self.TYPE + """
Global r1, r2#
Local a.T = New T
a\\n# = 2.5
a\\f = 1.5
r1 = a\\n
r2 = a\\f
""")
        self.assertEqual(it.get_global("r1"), 2)
        self.assertEqual(it.get_global("r2"), 1.5)

    def test_objects_made_inside_each_are_visited_and_exit_keeps_the_variable(self):
        ticks = []
        run(self.TYPE + """
Local a.T, b.T
a = New T
a\\n = 1
For a = Each T
	Tick(a\\n)
	If a\\n < 3 Then b = New T : b\\n = a\\n + 1
	If a\\n = 3 Then Exit
Next
Tick(a\\n)
""", ticks)
        self.assertEqual(ticks, [1, 2, 3, 3])


if __name__ == "__main__":
    unittest.main()
