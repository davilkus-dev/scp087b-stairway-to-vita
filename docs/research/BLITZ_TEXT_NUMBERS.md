# Blitz3D text and number functions: where the port differs from the original (2026-12-22)

Research only: nothing in `src/`, `assets/`, `reference/` or the tests was changed. Nothing was run on a PS Vita or on Windows.
Scripts: [`blitz_text_numbers/`](blitz_text_numbers/).

## Summary for the owner

**What differs.** The everyday cases are the same: adding, multiplying, rounding, `Rand`, cutting strings, whole numbers as text.
The differences are at the edges. The four that matter most:

1. **Dividing a negative whole number by 2, 4, 8, ...** Blitz rounds *down* there: `-7 / 2` with a variable is **-4**, C++ gives -3.
   Our porting guide said both are the same. That is wrong.
2. **Small decimals as text.** Our function writes `0.0001769` as `0.000176934`; the original almost certainly writes
   `1.76934e-004`. This affects numbers from 0.0001 up to 0.001.
3. **`ATan2` and `Exp` may differ in the last digit.** We cannot see how Microsoft's compiler built these two. Depending on that, our `ATan2` is
   exact, or off by the smallest possible step in about a quarter of all cases.
4. **Broken numbers ("NaN").** In Blitz, `NaN = 1` is *true* and `NaN <> 1` is *false*, the reverse of C++.

**Does it matter for this game? No visible effect was found.** The game never divides a negative whole number this way, our text functions are not
called by the game at all, and no calculation in the solo code was found that produces a NaN. `ATan2` is used, in four places where a monster turns to the player's last
position; the possible error is at most 0.000015 degrees.

**Does it matter for SCP - Containment Breach? Yes, for the shared engine.** Its source is not in this repository, so which cases it
reaches is unknown. It is a much larger program, so points 1 and 2, very large numbers in text, and the missing functions (table 2) should be right
before that port starts.

**Recommendation**
- Change nothing in the game now.
- When it suits you, run [`probe.bb`](blitz_text_numbers/probe.bb) once on Windows: official Blitz3D 1.108, not a community rebuild; Create Executable with debug
  off. It writes a small file, `blitz_probe.txt`. That settles everything marked "assumed" here.
- Then one small step before the Containment Breach work: correct four functions, add the missing ones, correct the porting guide. Tested
  candidate code is ready in [`blitz_exact.h`](blitz_text_numbers/blitz_exact.h).

## How sure is each statement

| Mark | Meaning |
|---|---|
| **proven** | Run and compared here: the original source, the compiler's own back end, or real x87 instructions, against our code |
| **read** | Seen in the Blitz3D source, not run |
| **documented** | Stated by Microsoft for its C runtime, but for a later version than the original's |
| **assumed** | Depends on Visual C++ 6 or its C runtime, which are not in `reference/`; the probe answers it |

Two limits apply to everything. The compiler version that built the original `.exe` is not known (assumed to behave like the source in `reference/`).
"Vita" results come from the VitaSDK's own C library on an emulated Cortex-A9, not from a console.

## Table 1: all differences, most important first

"Game" = can the solo path of `game.bb` reach it. Line numbers without a file are `game.bb`.

| # | Function | Original | Ours | Size | Game | Mark |
|---|---|---|---|---|---|---|
| 1 | int `/` by a constant 2, 4, 8 ... | `sar`, rounds down (`codegen_x86.cpp`, `munchArith`) | C++ `/`, rounds toward zero | 1, for every negative number that is not a multiple | No: the only signed candidates are 5438 (`KillTimer`, never negative) and 5453, 5540 (`max(.., 1)` hides it) | proven |
| 2 | `Str` of 0.0001 to 0.001 | `ftoa` calls `_gcvt` when `dec <= -3` (`stdutil.cpp:204`), which writes `1.76934e-004` | `blitz_primitives.cpp:225` tests `exponent < -4`: `0.000176934` | other text for 28,400,474 floats of each sign | No: `FloatToString` has no caller | read + documented |
| 3 | `ATan2`, `Exp`, and `Sin Cos Tan ASin ACos ATan Log Log10 ^` used directly in a larger expression | `(float)f(x)` in `bbmath.cpp:14-26`, built `/O2` with inline maths and no `/Op`: the value may stay unrounded on the x87 stack | rounded to a float first (`blitz_primitives.cpp:86-96`) | if unrounded: `ATan2` 25.85 % by 1 ulp; `Sin(x)*m` 23.4 %; `Log(x)*m` 26.4 %; `Exp` 68.4 %, up to 6 ulp. If rounded: 0 | `ATan2` yes: 3033, 3081, 3530, 3659 | size proven, cause assumed |
| 4 | compares with NaN | `fucompp`, `sahf`, `set..` (`munchFPRelop`) | IEEE | see details | No source of NaN found in the solo expressions; values returned by the engine were not traced | proven |
| 5 | `Int("...")` beyond 32 bits | `atoi` wraps | `strtol` clamps (`blitz_primitives.cpp:177`) | `"4294967297"`: 1 / 2147483647 | No (INI only, replaced by the save data) | ours proven, original assumed |
| 6 | `Float("...")` of `inf`, `nan`, hex, `1d3` | 0, 0, 0, 1000 | inf, NaN, 16, 1 (`strtod`, line 183) | total | No (same) | ours proven, original assumed |
| 7 | ints above 2^24 in float expressions | `fild` loads them exactly | C++ rounds to a float first | `n * x`: 25.5 % by 1 ulp; `Int(Float(16777217))` is 16777217 / 16777216 | No: `MilliSecs` values are subtracted or compared as ints first | proven |
| 8 | `Rand` with a range above 2^24 | same effect inside `bbRand` (`bbmath.cpp:41`) | `blitz_primitives.cpp:61` | 25.1 % of draws, by one float step (at most 128 near 2^31) | No: widest range 34,001 (1118) | arithmetic proven, compiler's code assumed |
| 9 | `Str` spelling details | one-digit exponent form, exact ties, `-0.0` | `1e+008`, ties up, `-0.0` | `1e+008` or `1.e+008`; 2,260,546 floats are exact ties, 1,130,274 of them would print another last digit under ties-to-even | No | assumed |
| 10 | shift counts of 32 or more; int overflow; `x / 0`, `INT_MIN / -1` | count modulo 32; wraps; the program stops | undefined in C++; on ARM a shift by 33 gives 0, `x / 0` does not stop | total | No: no shift in live code, no int division by a variable | proven / read |
| 11 | results beyond the float range inside one expression | the x87 stack keeps a larger exponent | overflows at once | `(1e30*1e10)/1e20`: 1e20 / inf | No such magnitudes found | proven |
| 12 | denormals (below 1.2e-38) | rounded twice (24 bits, then the store) | once, or flushed to zero: the Vita's start-up FPSCR is not known | 1 denormal step in 0.1 % of random `*` and `/` | Cannot tell; the effect would be about 1e-45 | proven / FPSCR unknown |
| 13 | bad argument (`Mid(s,0)`, `Left(s,-1)`) | runtime error, the program ends with a message | C++ exception | same condition, other reaction | No | read |
| 14 | characters above 127 in `Upper Lower Trim` | negative `char` into `toupper`, `isgraph` | unchanged; `Trim` strips them | possibly none | No: the only built characters are 33 to 122 (2094) | assumed |
| 15 | `Abs(-0.0)` | -0.0 (`basic.cpp:490`) | `std::fabs`: +0.0 | sign of zero | Yes, no effect (BA-09) | read |
| 16 | saved sensitivity | text rounded to 2 decimals (940, 946) | the float itself | under 0.005 | Yes, a setting | read |

## Table 2: functions the port does not have

Containment Breach's source is not in the repository; this lists what the Blitz3D language offers. "Checked" compares the unmodified `bbstring.cpp`
with `blitz_exact.h`, 300,000 random calls each, bytes 0-255: 0 differences in every row that says so.

| Function | Original does | Trap | 1:1 on the Vita |
|---|---|---|---|
| `Replace` | replaces left to right, never inside the new text | an empty search text never returns (it inserts for ever); the candidate returns the text unchanged on purpose | yes, checked |
| `LSet`, `RSet` | pads or cuts to exactly n; `RSet` keeps the right end | negative n: runtime error | yes, checked |
| `String` | repeats; n below 1 gives "" | none | yes, checked |
| `Chr`, `Asc`, `Len` | one byte; `Asc("")` is **-1**; bytes, not letters | UTF-8 text would count accents and Cyrillic twice | yes, checked |
| `Hex`, `Bin` | always 8 / 32 digits, capitals | none | yes, checked |
| `Shl Shr Sar` | count modulo 32 | see row 10 | yes, `n & 31` |
| `Abs`, `Sgn` | `Abs(INT_MIN)` stays INT_MIN; `Sgn(NaN)` | none | yes; `Sgn(NaN)` assumed 0 |
| `Mod` (float) | `fmod`, exact | `x Mod 0` is NaN | yes: 0 of 200,000 differ |
| `Tan ASin ACos ATan Log Log10 ^` | `(float)f((double)x)` | the Vita's *float* versions differ: `tanf` 3.8 %, `asinf` 6.2 %, `acosf` 7.8 %, `log10f` 3.8 %, `atan2f` 16.3 %, `sinf` 1.3 %, `powf` 0.06 % | yes with the *double* versions (0 of 200,000 differ), subject to row 3 |
| `Exp` | same | inline x87 `exp` at 24-bit precision loses up to 6 ulp | either variant is reproducible, see row 3 |
| `ASin`, `ACos`, `ATan` in degrees | the float result times the float 57.29578 | multiply after rounding, not in double | yes, subject to row 3 |
| `CurrentDate`, `CurrentTime` | `strftime` | not looked at further | presentation |

## Changes that would make ours 1:1

All candidates below exist in `blitz_exact.h` or were run here. "Risk" is the risk for the finished game.

| Row | Change | Cost | Risk |
|---|---|---|---|
| 1 | `DivPow2(a, k)` = `a >> k`, used wherever the `.bb` divides an int by a constant power of two. Constant / constant is folded and still rounds toward zero | a rule for the translator; no run-time cost | none if only new code uses it |
| 2 | `exponent < -4` becomes `exponent <= -4`. The same wrong rule is in `tools/generate_blitz_vectors.py:94` and `tests/blitz_audit/blitz_ref.h:224`, so all three change together, and the D-115 vectors are regenerated | minutes | none (no caller) |
| 3 | only if the probe says "kept": `(float)(atan2((double)y, (double)x) * (double)rtod)`; `Exp` as the three steps in `crt_rounding.cpp`; `Sin` and the others return a double to the surrounding expression. Both formulas equal the x87 on 10,000,000 inputs | small; the last part needs care at each call | changes monster angles by 1 ulp at most |
| 4 | compare helpers that know the operand shape | about 2 more instructions per compare, and unreadable code | not worth it; port the *effect* where a NaN is known |
| 5, 6 | the two parsers in `blitz_exact.h`; 1,000,000 well-formed numbers each give the same result as today's functions | about 40 lines | none (no caller) |
| 7, 8 | compute in `double` where an int above 2^24 meets a float, then round once | per call | none |
| 9, 14 | after the probe | minutes | none |
| 10 | `& 31`; unsigned arithmetic or `-fwrapv`; an explicit check for a zero divisor | none measurable | `-fwrapv` for the whole game would need a Vita test |
| 11 | intermediate results in `double` | per expression | none |
| 12 | clear the flush-to-zero bit at start | needs a decision (`docs/DECISIONS.md`) and a measurement | touches every calculation: do not do it for this |
| 13 | keep; a message instead of an exception when an engine log exists | small | none |

**What cannot be reached.** The x87's larger exponent range and its double rounding of denormals have no ARM equivalent; `double` intermediates come
close, bit-exact emulation of every expression would mean software floating point. Nothing found needs it. Microsoft's `atof`, `_ecvt` and `pow` can only be matched
as far as their results are known: their source is not here, and their last digit in rare halfway cases stays unproven.

## Details

### Row 1: integer division
The original's own `codegen_x86.cpp` and `tile.cpp`, compiled here, emit for `y = x / 2`, `x / 8`, `x / 3`:
`sar ebx,byte 1`, `sar ebx,byte 3`, `idiv ecx`. `Const` names count as constants. So `x / 2` with x = -7 is -4, `x / n` with n = 2 is -3, and
the literal `-7 / 2` is -3 (folded in C++, `exprnode.cpp`, `ArithExprNode::semant`).
Every int division of the solo path was listed with the type rules of `tests/bb_interp.py` (`bb_types.py`): 2 is the only power of two used as a divisor; the
other lines divide screen or image sizes. `KillTimer` is set at 5390, 5432 (+1), 5473 and by `max(.., 1)`. Line 3641 divides by 60; the port's
float division there is the recorded fix D-181 (OB-040). `docs/PORTING_GUIDE.md:32` and `_idiv` in `tests/bb_interp.py:90` have the wrong
rule; no test is affected as long as no negative number is divided.

### Row 2: small decimals
`ftoa` prints fixed notation only when `dec` is -2 to 8, that is from 0.001. Below, the text is whatever `_gcvt` returns. Microsoft's sample for
[`_gcvt`](https://learn.microsoft.com/en-us/previous-versions/visualstudio/visual-studio-2013/26cdxcyz(v=vs.120)) prints `-0.123456789012` and then
`-1.23456789012e-002`: exponent notation starts below 0.1, not below 0.0001 as in C's `%g`. That page is for Visual Studio 2013, not 6. The port, the vector
generator and the first audit's model all use the `%g` rule, which is why they agreed with each other (BLITZ_RUNTIME_AUDIT.md:87).
Everything else in `FloatToString` holds. All 2,139,095,040 non-negative finite floats were compared with exact decimal rounding: the only
differences are exact ties, which ours rounds up. On the Vita's C library, 121,279 floats gave the expected text except in this one decade.

### Row 3: are the runtime's results rounded?
The first audit's "identical" for `Sin`, `Cos` and `ATan2` rests on the cast `(float)` storing the value. Visual C++ without `/Op` may skip that store. `bbATan2` then multiplies the
unrounded angle by 57.29578. Example: `ATan2(1,3)` is `41937AC6` if rounded (ours), `41937AC7` if kept. A result stored in a variable at once is the same either
way, so plain `y# = Sin(x)` is safe. The same doubt applies to `cosf`, `sinf`, `atan2f` in the engine's `geom.h` (BA-03 to BA-05).
At all four `ATan2` lines the port already uses a different input on purpose: `playerlastx` and `playerlastz` keep their fraction (D-182, OB-017), the original rounded
them to whole numbers. Bit equality is therefore not to be had there in any case.

### Row 4: NaN
Measured on a real x87 with the instruction sequence the back end emits:

| `NaN ? 1` | `=` | `<>` | `<` | `>` | `<=` | `>=` |
|---|---|---|---|---|---|---|
| Blitz, right side a variable or constant | 1 | 0 | 0 | 1 | 0 | 1 |
| Blitz, right side needs more registers than the left | 1 | 0 | 1 | 0 | 1 | 0 |
| C++ | 0 | 1 | 0 | 0 | 0 | 0 |

So the game's `max#(NaN, x)` returns NaN where `core::blitz::Max` returns x; `min#` agrees. 2,000,000 compares of ordinary values: no difference.
The solo divisions by a variable are 1203 and 1978 (divisor at least 200), 3373 and 3419 (`25.0/(dist*dist)`, infinite at 0, not NaN), 4856 (a timer) and
`dreamfilter.bb:24` (screen size).

### Checked and equal
| What | Cases | Differences |
|---|---|---|
| `+ - * /` and `Sqr`, x87 at 24-bit precision against float arithmetic, values in ±1000 | 20,000,000 pairs | 0 |
| the same on random bit patterns | 20,000,000 pairs | 0 for `+ - Sqr`; 19,208 `*`, 19,641 `/`, all denormal (row 12) |
| `ToInt` on the Vita library's side against x87 `fistp` | 700,010 | 0 (`lrintf` differs out of range; a C cast differs in range) |
| `Rand` ranges up to 2^24 | 10,000,000 draws | 0 |
| int times 0.1, every int in ±2^24 | 33,554,433 | 0 |
| the 182 different float literals of `game.bb`, decimal to double to float against directly to float | 182 | 0 |
| `Sin`, `Cos` of every whole degree in ±36,000 | 72,001 | 0 |
| `Float("...")` of well-formed numbers, against a model of `atof` | 100,000 | 0 |

`Left Right Mid Instr Trim Upper Lower` were covered by the first audit (400,000 strings each) and not repeated. No `If`, `While`, `And` or `Or` of the solo path takes a float, so
"0.4 counts as false" never comes up.

### Language traps for the next port
Read in `compiler/parser.cpp` and `toker.cpp`; the porting guide does not list them.
- `Shl Shr Sar` bind tighter than `+ -`: `a + b Shl 2` is `a + (b Shl 2)`; C++ reads it the other way.
- The sign binds before `^`: `-2 ^ 2` is 4. `^` groups from the left.
- `Abs x - y` is `(Abs x) - y`; the same for `Sgn`, `Int`, `Float`, `Str`.
- A float condition is rounded first: `If 0.4` and `If 0.5` are false, `If 0.6` is true.
- Text against a number compares text: `"5" = 5.0` is false, because 5.0 becomes `"5.0"`.
- `1e5` is not a number in source code.
- Text is one byte per character (Windows-1252). Keep it that way inside the engine and convert to UTF-8 only for drawing.

### What the probe answers
| Line in `blitz_probe.txt` | If | Then |
|---|---|---|
| `str 0.000176934` | `1.76934e-004` | row 2 confirmed; `0.000176934`: ours was right |
| `str 1e8` | `1.e+008` | ours needs the point |
| `str tie 1234565` | `1234570.0` | ties go up, as ours; `1234560.0`: ties to even |
| `ATan2(1,3)` | `41937AC6` / `41937AC7` | rounded / kept (row 3) |
| `Exp(9)` | `45FD38AC` / `45FD38B1` | exact / inline |
| `-7/2 constant divisor` | `-4` | row 1 holds in the shipped compiler |
| `NaN ...` | `1 0 1 0 1 0` | row 4 (order: `= < > <= >= <>`) |
| `precision before / after Graphics3D` | `0` | 24-bit precision, on which every float comparison here and in the first audit rests; `2`: tell the maintainer at once |
| `upper changes`, `lower changes`, `trim keeps` | empty | row 14 needs nothing |

## How to repeat it
`blitz_text_numbers/run.sh` (about 20 seconds; `--all` adds the check of every float, about 10 minutes), `run_vita.sh` (about 25 seconds; needs `~/vitasdk` and a Python with
`unicorn`), `python3 bb_types.py` (the list of conversions and divisions by line). A 32-bit build (`-m32`) was not possible here, its libraries are not installed; the x87
instructions were written out directly instead. `probe.bb` was run in `tests/bb_interp.py` only, so its syntax is checked, not its answers.
