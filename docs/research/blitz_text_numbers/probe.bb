; Blitz3D text / number probe. Compile with "Create Executable" (debug off), run once on Windows, send back blitz_probe.txt.
; Every value goes through variables so that the compiler cannot fold it. Meaning of the answers: BLITZ_TEXT_NUMBERS.md.
Global f = WriteFile("blitz_probe.txt")
Global bank = CreateBank(4)
Global zero# = 0.0, one# = 1.0

; ---- Str(float) ----
n# = 0.000176934 : Say("str 0.000176934", n)
n = 0.0001       : Say("str 0.0001", n)
n = 0.00005      : Say("str 0.00005", n)
n = 0.001        : Say("str 0.001", n)
n = 100000000.0  : Say("str 1e8", n)
n = 10000000.0   : Say("str 1e7", n)
n = 1234565.0    : Say("str tie 1234565", n)
n = 1234575.0    : Say("str tie 1234575", n)
n = 0.1          : Say("str 0.1", n)
n = zero * -1.0  : Say("str -0.0", n)
n = Sqr(-one)    : Say("str NaN", n)
n = one / zero   : Say("str inf", n)

; ---- Int / Float of strings ----
s$ = "2147483648"  : Say("int 2147483648", Int(s))
s = "4294967297"   : Say("int 4294967297", Int(s))
s = "1d3"          : Say("float 1d3", Float(s))
s = "inf"          : Say("float inf", Float(s))
s = "0x10"         : Say("float 0x10", Float(s))

; ---- characters above 127 ----
a$ = "" : b$ = "" : c$ = ""
For i = 0 To 255
	If Asc(Upper(Chr(i))) <> i And (i < 97 Or i > 122) Then a = a + i + " "
	If Asc(Lower(Chr(i))) <> i And (i < 65 Or i > 90) Then b = b + i + " "
	If Len(Trim(Chr(i))) = 1 And (i < 33 Or i > 126) Then c = c + i + " "
Next
Say("upper changes", a) : Say("lower changes", b) : Say("trim keeps", c)

; ---- integers ----
i = -7 : j = 2 : k = 33
Say("-7/2 constant divisor", i / 2) : Say("-7/j variable divisor", i / j)
Say("1 Shl 33 variable", 1 Shl k)
i = 16777217 : Say("Int(Float(16777217))", Int(Float(i)))

; ---- compares with NaN ----
n = Sqr(-one)
Say("NaN = < > <= >= <> 1", (n = one) + " " + (n < one) + " " + (n > one) + " " + (n <= one) + " " + (n >= one) + " " + (n <> one))

; ---- does the runtime round its results to a float? ----
Say("ATan2(1,3)", Bits(ATan2(one, 3.0))) : Say("ATan2(2,1)", Bits(ATan2(2.0, one)))
m# = 7.0 : Say("Sin(10)*7", Bits(Sin(10.0) * m))
Say("Exp(3)", Bits(Exp(3.0))) : Say("Exp(9)", Bits(Exp(9.0)))
Precision("before Graphics3D")
Graphics3D 640, 480, 0, 2
Precision("after Graphics3D")
CloseFile f
End

; 0 = 24-bit arithmetic (what the port assumes), 2 = 53 or 64 bits
Function Precision(where$)
	big# = 16777216.0
	Say("precision " + where, Int((big + one + one) - big))
End Function

Function Bits$(x#)
	PokeFloat bank, 0, x
	Return Hex(PeekInt(bank, 0))
End Function

Function Say(name$, value$)
	WriteLine f, name + " = [" + value + "]"
End Function
