"""Regression tests for compile-time arithmetic and logical operators."""
from itertools import product
import os
import subprocess
import sys

compiler = sys.argv[1]
checks = 0

def check(source, expected):
    global checks
    if len(source) > 16000:
        result = subprocess.run([compiler, "--run", "-"], input=source, text=True, capture_output=True)
    else:
        result = subprocess.run([compiler, "--run", "--eval", source], text=True, capture_output=True)
    if result.returncode or result.stdout != expected:
        sys.exit(f"{source!r}: expected {expected!r}, got {result.stdout!r} {result.stderr}")
    checks += 1

def reject(expr):
    global checks
    for mode in (["--run"], ["-S", "-o", "-"]):
        result = subprocess.run([compiler, *mode, "--eval", "1+1\n" + expr], capture_output=True)
        if not result.returncode or result.stdout or b"line 2:" not in result.stderr:
            sys.exit(f"Invalid expression {expr!r} was not rejected cleanly: {result}")
    checks += 1

for expr, expected in [
    ("2 + 3 * 4",14), ("(2+3)*4",20), ("2**3**2",512),
    ("-2**2",-4), ("2 ** -3",0.125), ("5/2",2.5), ("-7//3",-3),
    ("-7%3",2), ("7%-3",-2), ("1e2 + .25",100.25), ("3-2-1",0),
    ("5^3",6), ("5|2",7), ("5&3",1), ("~0",-1), ("1<<4",16),
    ("-8 >> 2",-2), ("1<<31",-2147483648), ("!0","true"),
    ("3 > 2","true"), ("3 >= 3","true"), ("2 < 1","false"),
    ("2 <= 2","true"), ("not false","true"), ("math 1+2",3),
    ("false && (1/0)","false"), ("true || (1/0)","true"),
    ("false implies (1/0)","true"), ("true nand false","true"),
]:
    check(expr, f"{expected}\n")

for a,b in product((False, True),repeat=2):
    for op,value in [
        ("&&",a and b), ("and",a and b), ("||",a or b), ("or",a or b),
        ("^^",a != b), ("xor",a != b), ("!=",a != b), ("==",a == b),
        ("nand",not (a and b)), ("nor",not (a or b)), ("xnor",a == b),
        ("iff",a == b), ("implies",not a or b), ("=>",not a or b),
        ("<=>",a == b)
    ]:
        check(f"{a} {op} {b}", str(value).lower()+"\n")
check("x=10\nx+=2\nx-=4\nx*=3\nx/=2\nx%=5\nx**=3\nx\nx//=3\nx", "8\n2\n")
check("x=1\nx++\n++x\nx--\n--x\nx", "1\n3\n3\n1\n1\n")
check("x=5\ny=x++ + ++x\ny\nx", "12\n7\n")
check("a=b=2\na+b\na==b", "4\ntrue\n")
check("x=1\nfalse && ++x\ntrue || x++\nx", "false\ntrue\n1\n")
check("x=3\ntu'e\nx*=4\ntu'e\nx-=2\nx\ntu'u\nx\ntu'u\nx", "10\n12\n3\n")
check("mi citka ti\nx=3\nx+1\nxu mi citka ti","4\nyes\n")
for bad in ["1/0","0//0","1%0","0**-1","(-1)**.5","2**1024","1e999",
            "missing+1","x+=1","++x","1++","(1+2)=3","2+","2 3",
            "1.5 & 2","1<<32","true || (2+)","1==","("*70+"2"+")"*70]:
    reject(bad)
check("fancu .answer() namcu gasnu\nxruti 42\nfanmo fancu\n.answer()", "42\n")
check("fancu .add .two(x) namcu gasnu\nxruti x+2\nfanmo fancu\n.ADD   .two(40)", "42\n")
check("fancu .name .of .thing(x,y) namcu gasnu\nxruti x*y\nfanmo fancu\n.name .of .thing(6, 7)", "42\n")
check("fancu .double(x) namcu gasnu\nxruti x*2\nfanmo fancu\n.double(.double(3))", "12\n")
check("fancu .is .even(n) jetnu gasnu\nxruti n % 2 == 0\nfanmo fancu\n.is .even(4) && !.is .even(3)", "true\n")
check("x=5\nfancu .get() namcu gasnu\nxruti x\nfanmo fancu\nfancu .caller(x) namcu gasnu\nxruti .get()+x\nfanmo fancu\n.caller(7)\nx","12\n5\n")
check("x=3\nfancu .get() namcu gasnu\nxruti x\nfanmo fancu\ntu'e\nx=99\n.get()\ntu'u\nx","3\n3\n")
check("x=3\nfancu .inc(x) namcu gasnu\nxruti ++x\nfanmo fancu\n.inc(5)\nx", "6\n3\n")
check("fancu .f(x) namcu gasnu\nxruti x+1\nfanmo fancu\nfancu .g(x) namcu gasnu\nxruti .f(x)\nfanmo fancu\ntu'e\nfancu .f(x) namcu gasnu\nxruti x+2\nfanmo fancu\n.f(1)\n.g(1)\ntu'u\n.f(1)", "3\n2\n2\n")
check("fancu .div(x,y) namcu gasnu\nxruti x/y\nfanmo fancu\ntrue || .div(1,0)", "true\n")
check(".i mi citka ti .i xu mi citka ti","yes\n")
for bad in ["fancu name(x) namcu gasnu","fancu .a(x,x) namcu gasnu","fancu .b()=2+",
            ".missing(2)", "fancu .f(x) x", "fancu .f(x,) namcu gasnu", "fancu .f() = 1",
            "fanmo","fancu .bad(x) namcu gasnu xruti x",
            "fancu .notype(x) gasnu"]:
    reject(bad)
check("fancu .a(x) namcu gasnu\n # comment\n y=x*2\n xruti y+1\n  fanmo fancu  # end\n.a(3)", "7\n")
check("fancu .f(fanmo) namcu gasnu\nxruti fanmo + 2\nfanmo fancu\n.f(3)", "5\n")
for source in ["fancu .f(x) namcu gasnu\nxruti x\nfanmo fancu\n.f()", "fancu .f(x) namcu gasnu\nxruti x\nfanmo fancu\n.f(1,2)",
               "fancu .f(x) namcu gasnu\nxruti x\nfanmo fancu\nfancu .f(y) namcu gasnu\nxruti y\nfanmo fancu",
               "fancu .f() namcu gasnu\nxruti .f()\nfanmo fancu\n.f()",
               "fancu .f() namcu gasnu\nxruti 1", "fancu .f() namcu gasnu\nfanmo fancu",
               "fancu .f() namcu gasnu\n1 fanmo", "fancu .f() namcu gasnu\n1+\nfanmo fancu",
               "fancu .f() namcu gasnu\n1\nfanmo fancu",
               "fancu .v() noda gasnu\nxruti 1\nfanmo fancu",
               "fancu .bad() namcu gasnu\nxruti true\nfanmo fancu\n.bad()",
               "tu'e\nfancu .local() namcu gasnu\nxruti 1\nfanmo fancu\ntu'u\n.local()"]:
    result = subprocess.run([compiler, "--run", "--eval", source], capture_output=True)
    if not result.returncode or result.stdout or b"line " not in result.stderr:
        sys.exit(f"Expected function error for {source}")
    checks += 1
check("x=0\ny=false\ny &&= ++x\ny ||= true\ny ^^= true\nx\ny", "0\nfalse\n")
check("x=3\nx<<=3\nx|=3\nx&=10\nx^=1\nx>>=1\nx", "5\n")
check("x=0\nfalse nand ++x\ntrue nor ++x\nx", "true\nfalse\n0\n")
check("true !& false\ntrue !| true\ntrue !^ true", "true\nfalse\ntrue\n")
check("fancu .i .add(x,y) namcu gasnu\nxruti x+y\nfanmo fancu\n.i .add(1,2)\n.i\tmi citka ti .i xu mi citka ti", "3\nyes\n")
check("mi=4\nmi citka ti\nmi\nxu mi citka ti", "4\nyes\n")
check("2**52+1","4503599627370497\n")
check("fancu .count .down(n) jetnu gasnu\nxruti n == 0 || .count .down(n-1)\nfanmo fancu\n.count .down(5)", "true\n")
check("fancu .area .of .rect(w,h) namcu gasnu. xruti w*h. fanmo fancu. .area .of .rect(6,7).", "42\n")
check("fancu .inc(x) namcu gasnu xruti x + 1 fanmo fancu. .inc(.5). .inc(1.5).", "1.5\n2.5\n")
check("fancu\n .name .with\n .spaces(x,\n y) namcu gasnu z = x +\n y. xruti z*2. fanmo\n fancu. .name .with .spaces(1,2).", "6\n")
check("mi citka ti. xu mi citka ti. mi citka ma.", "yes\nma = ti\n")
check("x = 1.5. x *= 2. x. # ignored.\n x + .5.", "3\n3.5\n")
check("fancu .f(x) namcu gasnu xruti x**2. fanmo fancu. " + ".f(2). "*5000, "4\n"*5000)
for source in ["fancu .f(x) namcu gasnu. xruti x+1. fanmo.", "fanmo fancu.", "fancu .f() namcu gasnu. fanmo fancu."]:
    result = subprocess.run([compiler, "--run", "--eval", source], capture_output=True)
    if not result.returncode or result.stdout: sys.exit("invalid function ending accepted")
    checks += 1
check("fancu .multiply .by .two(n) namcu gasnu. xruti n*2. fanmo fancu. .multiply .by .two(21).", "42\n")
check("fancu .one() namcu gasnu xruti 1 fanmo fancu. fancu .two() namcu gasnu xruti .one()+.one() fanmo fancu. .two().", "2\n")
check("x=1. tu'e. x=2. x. tu'u. x.", "2\n1\n")
check("1. 2. 3. 4.", "1\n2\n3\n4\n")
check("mi prami do .i xu do se prami mi. 2.5 ** 2.", "yes\n6.25\n")
# Numbers coerced to booleans: > 0 is true, <= 0 is false.
for expr, expected in [
    ("!(-1)", "true"), ("!(-0.5)", "true"), ("!0", "true"),
    ("!0.001", "false"), ("!1", "false"), ("not (-5)", "true"),
    ("-1 && true", "false"), ("0 && true", "false"), ("0.5 && true", "true"), ("1 && true", "true"),
    ("-1 || false", "false"), ("0 || false", "false"), ("0.5 || false", "true"),
    ("-1 ^^ false", "false"), ("-1 ^^ true", "true"), ("-1 ^^ 0", "false"), ("-1 ^^ 1", "true"),
    ("-1 nand true", "true"), ("-1 nor 0", "true"),
    ("-1 xnor 0", "true"), ("-1 iff 0", "true"), ("-1 implies false", "true"),
    ("-1 && (1/0)", "false"), ("0 && (1/0)", "false"),
    ("-1 nand (1/0)", "true"), ("-1 implies (1/0)", "true"),
    ("1 || (1/0)", "true"), ("1 nor (1/0)", "false"),
]:
    check(expr, f"{expected}\n")
check("x=-1\nx &&= true\nx", "false\n")
check("x=-2\nx ||= false\nx", "false\n")
check("x=-3\nx ||= 1\nx", "true\n")
check("ganai -1 gi 99. fanmo ganai. ganai 0 gi 88. fanmo ganai. ganai 0.5 gi 42. fanmo ganai.", "42\n")
# Lojban and English polarity/truth-value words coerce to booleans.
for word in ("true", "yes", "positive", "go'i", "ja'a", "je'a", "jetnu"):
    check(word, "true\n")
    check(f"{word} && true", "true\n")
    check(f"!{word}", "false\n")
for word in ("false", "no", "negative", "jitfa", "na'e", "to'e", "no'e"):
    check(word, "false\n")
    check(f"{word} || false", "false\n")
    check(f"!{word}", "true\n")
check("go'i && ja'a && jetnu", "true\n")
check("jitfa || to'e || no", "false\n")
check("ganai go'i gi 123. fanmo ganai. ganai jitfa gi 456. fanmo ganai.", "123\n")
# Fixed bit-sized numeric types
check("i8 a = -128. u8 b = 255. i16 c = -32768. u16 d = 65535. f32 e = 1.5. a. b. c. d. e.", "-128\n255\n-32768\n65535\n1.5\n")
check("fancu .byte(x) u8 gasnu xruti x. fanmo fancu. .byte(200).", "200\n")
for bad in [
    "i8 a = 128.",
    "i8 a = -129.",
    "u8 b = 256.",
    "u8 b = -1.",
    "u8 b = 1.5.",
    "u8 b = true.",
    "u8 b = 10. b = 300.",
    "fancu .byte(x) u8 gasnu xruti x. fanmo fancu. .byte(300).",
]:
    result = subprocess.run([compiler, "--run", "--eval", bad], capture_output=True)
    if not result.returncode or result.stdout:
        sys.exit(f"Expected fixed-width type error for {bad!r}")
    checks += 1
# Operator overloading (binary & unary)
check("i32 a = 3. i32 b = 4. pamei (x: i32) + (y: i32) i32 gasnu xruti x * 10 + y. fanmo pamei. a + b.", "34\n")
check("i32 a = 3. pamei -(v: i32) i32 gasnu xruti 0 - v * 2. fanmo pamei. -a.", "-6\n")
check("u8 a = 10. u8 b = 20. pamei (x: u8) * (y: u8) u8 gasnu xruti x + y. fanmo pamei. a * b.", "30\n")
# v0.5.1: Type methods (pe <type>, gasnu .m(...) fi <receiver>, sevzi, vasru inheritance)
check(
    "stura .tree ckaji .wood klesi du f64. fanmo stura. "
    "stura .oak .tree vasru .tree ckaji .hardness klesi du f64. fanmo stura. "
    "fancu .chop .wood(n) pe .tree f64 gasnu sevzi.wood -= n. xruti sevzi.wood. fanmo fancu. "
    "fancu .is .standing() pe .tree jetnu gasnu xruti sevzi.wood > 0. fanmo fancu. "
    "cnino .oak .tree myOak. myOak.wood = 10. "
    "rem = gasnu .chop .wood(4) fi myOak. rem. myOak.wood. gasnu .is .standing() fi myOak. "
    "gasnu .chop .wood(6) fi myOak. gasnu .is .standing() fi myOak.",
    "6\n6\ntrue\n0\nfalse\n",
)
# Override inherited template method
check(
    "stura .base ckaji .v klesi du f64. fanmo stura. "
    "stura .child vasru .base. fanmo stura. "
    "fancu .val() pe .base f64 gasnu xruti sevzi.v. fanmo fancu. "
    "fancu .val() pe .child f64 gasnu xruti sevzi.v * 10. fanmo fancu. "
    "cnino .child c. c.v = 3. gasnu .val() fi c.",
    "30\n",
)
# Primitive receiver method + nested method call + void method
check(
    "fancu .double() pe f64 f64 gasnu xruti sevzi * 2. fanmo fancu. "
    "fancu .quad() pe f64 f64 gasnu xruti gasnu .double() fi sevzi * 2. fanmo fancu. "
    "gasnu .double() fi 21. gasnu .quad() fi 5.",
    "42\n20\n",
)
check(
    "stura .ctr ckaji .n klesi du f64. fanmo stura. "
    "fancu .inc() pe .ctr noda gasnu sevzi.n += 1. fanmo fancu. "
    "cnino .ctr c. gasnu .inc() fi c. gasnu .inc() fi c. c.n.",
    "2\n",
)
# Error cases for methods
for bad in [
    "fancu .foo() pe .missing f64 gasnu xruti 1. fanmo fancu.",
    "stura .a ckaji .x klesi du f64. fanmo stura. cnino .a obj. gasnu .nope() fi obj.",
    "stura .a ckaji .x klesi du f64. fanmo stura. fancu .f(x) pe .a f64 gasnu xruti x. fanmo fancu. cnino .a obj. gasnu .f() fi obj.",
    "stura .a ckaji .x klesi du f64. fanmo stura. fancu .f() pe .a f64 gasnu xruti 1. fanmo fancu. cnino .a obj. gasnu .f() obj.",
]:
    result = subprocess.run([compiler, "--run", "--eval", bad], capture_output=True)
    if not result.returncode or result.stdout:
        sys.exit(f"Expected method error for {bad!r} (rc={result.returncode}, out={result.stdout!r}, err={result.stderr!r})")
    checks += 1
# Package namespaces (girzu, girzu ., pilno)
check(
    "girzu .my .cool .shit. "
    "stura .apple ckaji .w klesi du f64. fanmo stura. "
    "fancu .dbl(x) f64 gasnu xruti x * 2. fanmo fancu. "
    "girzu .my .cool. "
    "cnino .shit .apple a. a.w = 10. a.w. "
    "girzu . "
    "cnino .my .cool .shit .apple b. b.w = 20. b.w. "
    "pilno .my .cool .shit. "
    "cnino .apple c. c.w = 30. c.w. "
    ".dbl(c.w).",
    "10\n20\n30\n60\n",
)
# girzu overrides previous girzu completely (does not append)
check(
    "girzu .a .b. "
    "girzu .c. "
    "stura .item ckaji .v klesi du f64. fanmo stura. "
    "girzu . "
    "cnino .c .item x. x.v = 7. x.v.",
    "7\n",
)
# Packaged struct with pe method
check(
    "girzu .orchard. "
    "stura .pear ckaji .n klesi du f64. fanmo stura. "
    "fancu .grow(k) pe .pear f64 gasnu sevzi.n += k. xruti sevzi.n. fanmo fancu. "
    "girzu . "
    "pilno .orchard. "
    "cnino .pear p. p.n = 2. gasnu .grow(5) fi p.",
    "7\n",
)
# URL-style package path
check(
    "girzu .github.com/user/repo. "
    "stura .cfg ckaji .v klesi du f64. fanmo stura. "
    "girzu . "
    "pilno .github.com/user/repo. "
    "cnino .cfg k. k.v = 99. k.v.",
    "99\n",
)
# Error cases: unqualified access without pilno, pilno with no path, pilno relative
for bad in [
    "girzu .my .cool .shit. stura .apple ckaji .w klesi du f64. fanmo stura. girzu . cnino .apple a.",
    "girzu .my .cool .shit. stura .apple ckaji .w klesi du f64. fanmo stura. girzu .my .cool. cnino .apple a.",
    "girzu .a .b. girzu .c. stura .item ckaji .v klesi du f64. fanmo stura. girzu . cnino .a .b .c .item x.",
    "pilno .",
]:
    result = subprocess.run([compiler, "--run", "--eval", bad], capture_output=True)
    if not result.returncode or result.stdout:
        sys.exit(f"Expected package error for {bad!r} (rc={result.returncode}, out={result.stdout!r}, err={result.stderr!r})")
    checks += 1
# v0.6.0: Predefined .lerfu struct, arena pointers, resizing methods, first-class structs
check(
    'cnino .lerfu s. s = "coi". s. '
    "gasnu .len() fi s. gasnu .at(0) fi s. "
    "gasnu .reserve(64) fi s. gasnu .cap() fi s. "
    "gasnu .grow(2) fi s. gasnu .len() fi s. "
    "gasnu .resize(1) fi s. gasnu .len() fi s. "
    "gasnu .ptr() fi s > 0.",
    "coi\n3\n99\n64\n64\n5\n5\n1\n1\ntrue\n",
)
check(
    "cnino liste nums vasru 4 f64. "
    "gasnu .len() fi nums. "
    "gasnu .grow(2) fi nums. "
    "gasnu .resize(10) fi nums. "
    "gasnu .reserve(32) fi nums. "
    "gasnu .ptr() fi nums > 0.",
    "4\n6\n10\n32\ntrue\n",
)
check(
    "stura .pos ckaji .x klesi du f64. ckaji .y klesi du f64. fanmo stura. "
    "stura .ent ckaji .p klesi du .pos. ckaji .name klesi du .lerfu. fanmo stura. "
    "cnino liste swarm vasru 3 .ent. "
    "gasnu .len() fi swarm. gasnu .grow(5) fi swarm.",
    "3\n8\n",
)
# Breaking change: legacy '<field>: <type>' syntax is hard-deprecated
result = subprocess.run([compiler, "--run", "--eval", "stura .bad s: lerfu. fanmo stura."], capture_output=True)
if not result.returncode or result.stdout:
    sys.exit("Expected error for legacy struct field syntax")
checks += 1
# v0.7.0: -il / --input-language (en built-in and JSON file)
en_hello = 'function .main() returns void does print "Hello, world!". return nothing. end function'
for flag in (["-il", "en"], ["--input-language", "en"]):
    r = subprocess.run([compiler, *flag, "--run", "--eval", en_hello], capture_output=True, text=True)
    if r.returncode or r.stdout != "Hello, world!\n":
        sys.exit(f"Expected Hello, world! with {flag}, got rc={r.returncode} out={r.stdout!r} err={r.stderr!r}")
    checks += 1
en_json = os.path.join(os.path.dirname(__file__), "..", "lang", "en.json")
r = subprocess.run([compiler, "-il", en_json, "--run", "--eval", en_hello], capture_output=True, text=True)
if r.returncode or r.stdout != "Hello, world!\n":
    sys.exit(f"Expected Hello, world! with -il lang/en.json, got rc={r.returncode} out={r.stdout!r} err={r.stderr!r}")
checks += 1
en_prog = (
    "package .demo.\n"
    "struct .box\n  field .v type is f64.\nend struct.\n"
    "function .add(k) of .box f64 does\n  self.v += k.\n  return self.v.\nend function.\n"
    "package .\n"
    "use .demo.\n"
    "new .box b.\n"
    "b.v = 10.\n"
    "do .add(5) on b.\n"
)
r = subprocess.run([compiler, "-il", "en", "--run", "--eval", en_prog], capture_output=True, text=True)
if r.returncode or r.stdout != "15\n":
    sys.exit(f"Expected 15 with -il en struct/method/package, got rc={r.returncode} out={r.stdout!r} err={r.stderr!r}")
checks += 1
# v0.7.1: cusku/print accepts only quoted strings or .lerfu variables (not bare words)
check('cnino .lerfu msg. msg = "coi ro do". cusku msg.', "coi ro do\n")
r = subprocess.run([compiler, "-il", "en", "--run", "--eval", 'new .lerfu msg. msg = "Hi there!". print msg.'], capture_output=True, text=True)
if r.returncode or r.stdout != "Hi there!\n":
    sys.exit(f"Expected Hi there! with print msg, got rc={r.returncode} out={r.stdout!r} err={r.stderr!r}")
checks += 1
for bad in [
    "cusku foo",
    "cusku mi citka ti",
    "cusku",
]:
    r = subprocess.run([compiler, "--run", "--eval", bad], capture_output=True)
    if not r.returncode or r.stdout:
        sys.exit(f"Expected cusku error for bare word {bad!r}")
    checks += 1
# EVAL global: compiling (-S) does NOT emit output for bare expressions without cusku/print
r = subprocess.run([compiler, "-S", "-o", "-", "--eval", "1 + 2."], capture_output=True, text=True)
if r.returncode or ".ascii" in r.stdout:
    sys.exit(f"Expected no implicit print of 3 when compiling (EVAL=0), got rc={r.returncode} out={r.stdout!r}")
checks += 1
r = subprocess.run([compiler, "-S", "-o", "-", "--eval", 'cusku "hi"'], capture_output=True, text=True)
if r.returncode or '.ascii "hi\\n"' not in r.stdout and '.ascii "hi"' not in r.stdout:
    sys.exit(f"Expected explicit cusku output when compiling, got rc={r.returncode} out={r.stdout!r}")
checks += 1
# Typed dotted parameters, optional `returns`/`jalge`, and returning arena-backed arrays
doofus_en = (
    "function .doofus(.x is i32) returns array of string does\n"
    "return new array of string size .x\n"
    "end function\n"
    "do .len() on .doofus(5)\n"
    "a = .doofus(3)\n"
    "do .len() on a\n"
    "do .grow(4) on a\n"
)
r = subprocess.run([compiler, "-il", "en", "--run", "--eval", doofus_en], capture_output=True, text=True)
if r.returncode or r.stdout != "5\n3\n7\n":
    sys.exit(f"Expected 5/3/7 for English .doofus snippet, got rc={r.returncode} out={r.stdout!r} err={r.stderr!r}")
checks += 1
# Also test loading via -il lang/en.json
# Also test Lojban equivalent directly
check(
    "fancu .doofus(.x du i32) jalge liste pe lerfu gasnu "
    "xruti cnino liste pe lerfu vasru .x. "
    "fanmo fancu. "
    "gasnu .len() fi .doofus(4).",
    "4\n",
)
# Higher-order function parameter, for-in loop, multi-word dotted locals, .extend(...) to/on
cut_forest_en = (
    "struct .plank\n  field .len type is f64.\nend struct.\n"
    "struct .tree\n  field .wood type is i32.\nend struct.\n"
    "function .make .planks(.times is i32) returns array of .plank does\n"
    "return new array of .plank size .times\n"
    "end function.\n"
    "function .cut .forest(.cut .tree is function(.times is i32) returns array of .plank, .forest is array of .tree) returns array of .plank does\n"
    ".planks is new array of .plank.\n"
    "for .current .tree in .forest do\n"
    ".cut .planks is .cut .tree(.current .tree).\n"
    "do .extend(.cut .planks) to .planks.\n"
    "end for.\n"
    "return .planks.\n"
    "end function.\n"
    "trees = new array of .tree size 3.\n"
    "result = .cut .forest(.make .planks, trees).\n"
    "do .len() on result.\n"
)
r = subprocess.run([compiler, "-il", "en", "--run", "--eval", cut_forest_en], capture_output=True, text=True)
if r.returncode or r.stdout != "0\n":
    sys.exit(f"Expected 0 for .cut .forest (3 trees with 0 wood), got rc={r.returncode} out={r.stdout!r} err={r.stderr!r}")
checks += 1
# Direct .extend() with matching element types
extend_en = (
    "a = new array of f64 size 2.\n"
    "b = new array of f64 size 5.\n"
    "do .extend(b) to a.\n"
    "do .len() on a.\n"
)
r = subprocess.run([compiler, "-il", "en", "--run", "--eval", extend_en], capture_output=True, text=True)
if r.returncode or r.stdout != "7\n7\n":
    sys.exit(f"Expected 7/7 for .extend() to, got rc={r.returncode} out={r.stdout!r} err={r.stderr!r}")
checks += 1
# Type mismatch in .extend() must fail
r = subprocess.run([compiler, "-il", "en", "--run", "--eval", "a = new array of f64 size 2. b = new array of i32 size 2. do .extend(b) to a."], capture_output=True, text=True)
if not r.returncode or r.stdout:
    sys.exit("Expected element type mismatch error in .extend()")
checks += 1
# --bind-c: generate .jbo wrapper and .a static archive from a C library
import tempfile
with tempfile.TemporaryDirectory() as td:
    hdr = os.path.join(td, "mylib.h")
    src = os.path.join(td, "mylib.c")
    prefix = os.path.join(td, "mylib_bind")
    with open(hdr, "w") as f:
        f.write("int add_nums(int a, int b);\ndouble scale(double x, double k);\nvoid reset(void);\n")
    with open(src, "w") as f:
        f.write("int add_nums(int a, int b) { return a + b; }\ndouble scale(double x, double k) { return x * k; }\nvoid reset(void) {}\n")
    r = subprocess.run([compiler, "--bind-c", hdr, src, "-o", prefix], capture_output=True, text=True)
    if r.returncode:
        sys.exit(f"--bind-c failed: rc={r.returncode} err={r.stderr!r}")
    jbo_out = prefix + ".jbo"
    a_out = prefix + ".a"
    if not os.path.exists(jbo_out) or not os.path.exists(a_out):
        sys.exit("--bind-c did not produce both .jbo and .a")
    jbo_txt = open(jbo_out).read()
    for needle in ("girzu .c .mylib.", "fancu .add_nums sepi ", ".a du i32", "jalge i32", "fancu .scale sepi ", "fancu .reset sepi "):
        if needle not in jbo_txt:
            sys.exit(f"Missing {needle!r} in generated wrapper:\n{jbo_txt}")
    r2 = subprocess.run([compiler, "--emit", jbo_out], capture_output=True, text=True)
    if r2.returncode:
        sys.exit(f"Generated .jbo wrapper failed --emit: {r2.stderr!r}")
    checks += 1
# C function-handle / callback parameters via --bind-c and verbal sepi fancu
with tempfile.TemporaryDirectory() as ctd:
    cb_hdr = os.path.join(ctd, "cb.h")
    with open(cb_hdr, "w") as f:
        f.write("int apply_cb(int x, int (*fn)(int));\n")
    cb_prefix = os.path.join(ctd, "cb_out")
    rc = subprocess.run([compiler, "--bind-c", cb_hdr, "-o", cb_prefix], capture_output=True, text=True)
    if rc.returncode:
        sys.exit(f"--bind-c callback failed: {rc.stderr!r}")
    cb_jbo = open(cb_prefix + ".jbo").read()
    for needle in ("fancu .apply_cb sepi ", ".fn du fancu sepi .arg0 du i32 jalge i32"):
        if needle not in cb_jbo:
            sys.exit(f"Missing callback signature {needle!r} in:\n{cb_jbo}")
    # Pass a jbo function handle into a verbal callback parameter and invoke it with minde
    r_cb = subprocess.run(
        [
            compiler, "--run", "--eval",
            "fancu .double_it sepi .n du i32 jalge i32 gasnu xruti .n pilji 2. fanmo fancu "
            "fancu .apply sepi .x du i32 e .fn du fancu sepi .a du i32 jalge i32 jalge i32 gasnu "
            "xruti minde .fn be .x fanmo minde. fanmo fancu "
            "minde .apply be 21, .double_it fanmo minde.",
        ],
        capture_output=True, text=True,
    )
    if r_cb.returncode or r_cb.stdout != "42\n":
        sys.exit(f"Expected 42 from jbo callback handle, got rc={r_cb.returncode} out={r_cb.stdout!r} err={r_cb.stderr!r}")
    checks += 1
# Word operators (plus/times/divided by/minus/exponent) and sepi/expects parameter lists (symbols still work too)
check("6 sumji 7", "13\n")
check("10 vimcu 3", "7\n")
check("6 pilji 7", "42\n")
check("20 dilcu 4", "5\n")
check("2 tenfa 3", "8\n")
check(
    "fancu .area sepi .w du namcu e .h du namcu jalge namcu gasnu "
    "xruti .w pilji .h. "
    "fanmo fancu "
    ".area(6, 7).",
    "42\n",
)
r = subprocess.run(
    [
        compiler, "-il", "en", "--run", "--eval",
        "function .area expects .w is number and .h is number returns number does\n"
        "return .w times .h.\n"
        "end function\n"
        "6 plus 7.\n"
        "10 minus 3.\n"
        "20 divided by 4.\n"
        "2 exponent 3.\n"
        ".area(6, 7).\n",
    ],
    capture_output=True, text=True,
)
if r.returncode or r.stdout != "13\n7\n5\n8\n42\n":
    sys.exit(f"Expected 13/7/5/8/42 for English word ops + expects, got rc={r.returncode} out={r.stdout!r} err={r.stderr!r}")
checks += 1
# Verbal number substitution (Lojban digits & English number words)
check("pa sumji re", "3\n")
check("xa pilji ze", "42\n")
check("pano sumji reno", "30\n")
check("papixa", "1.6\n")
r = subprocess.run([compiler, "-il", "en", "--run", "--eval", "six times seven.\nten plus twenty.\n"], capture_output=True, text=True)
if r.returncode or r.stdout != "42\n30\n":
    sys.exit(f"Expected 42/30 for English verbal numbers, got rc={r.returncode} out={r.stdout!r} err={r.stderr!r}")
checks += 1
# Verbal function calls: minde .func be .a, .b fanmo minde / call .func with .a, .b end call
check(
    "fancu .zero() namcu gasnu xruti 0. fanmo fancu "
    "fancu .add sepi .a du namcu e .b du namcu jalge namcu gasnu xruti .a sumji .b. fanmo fancu "
    "minde .zero fanmo minde. "
    "minde .add be 10, 32 fanmo minde. "
    "minde .add be minde .add be 1, 2 fanmo minde, 3 fanmo minde.",
    "0\n42\n6\n",
)
r = subprocess.run(
    [
        compiler, "-il", "en", "--run", "--eval",
        "function .area expects .w is number and .h is number returns number does\n"
        "return .w times .h.\n"
        "end function\n"
        "function .answer() returns number does\n"
        "return 42.\n"
        "end function\n"
        "call .answer end call.\n"
        "call .area with 6, 7 end call.\n",
    ],
    capture_output=True, text=True,
)
if r.returncode or r.stdout != "42\n42\n":
    sys.exit(f"Expected 42/42 for English verbal calls, got rc={r.returncode} out={r.stdout!r} err={r.stderr!r}")
checks += 1
# Reference counting, address-of rebinding, scope exit sweep, and static .clean method
check(
    "stura .box\n"
    "ckaji .v klesi du f64.\n"
    "fanmo stura.\n"
    "cnino .box foo.\n"
    "foo.v = 1.\n"
    "cnino .box bar.\n"
    "bar.v = 2.\n"
    "gasnu .refcount fi bar.\n"
    "judri .foo du judri .bar.\n"
    "gasnu .refcount fi bar.\n"
    "foo.v = 99.\n"
    "bar.v.\n"
    "gasnu .clean fi .box.\n"
    "gasnu .clean fi .box.\n",
    "1\n2\n99\n1\n0\n",
)
# Scope exit keeps inner instance alive while outer handle references it
check(
    "stura .box\n"
    "ckaji .v klesi du f64.\n"
    "fanmo stura.\n"
    "cnino .box hold.\n"
    "hold.v = 5.\n"
    "tu'e.\n"
    "cnino .box tmp.\n"
    "tmp.v = 77.\n"
    "judri .hold du judri .tmp.\n"
    "tu'u.\n"
    "hold.v.\n"
    "gasnu .refcount fi hold.\n"
    "gasnu .clean fi .box.\n",
    "77\n1\n0\n",
)
# English -il en address of rebinding
r_addr = subprocess.run(
    [
        compiler, "-il", "en", "--run", "--eval",
        "struct .box\n"
        "field .v type is f64.\n"
        "end struct.\n"
        "new .box foo.\n"
        "foo.v = 10.\n"
        "new .box bar.\n"
        "bar.v = 20.\n"
        "address of .foo is address of .bar.\n"
        "foo.v = 42.\n"
        "bar.v.\n"
        "does .clean on .box.\n",
    ],
    capture_output=True, text=True,
)
if r_addr.returncode or r_addr.stdout != "42\n1\n":
    sys.exit(f"Expected 42/1 for English address of, got rc={r_addr.returncode} out={r_addr.stdout!r} err={r_addr.stderr!r}")
checks += 1
# Strings require double quotation marks and unescape \n, \r, \t, \\, \" (Ticket 0013)
check('cusku "hello world"', "hello world\n")
check('cusku "a\\nb"', "a\nb\n")
check('cusku "ok \\" quote"', 'ok " quote\n')
for bad_str in (
    "cusku lu unquoted li'u",
    'cnino .lerfu s.\ns = lu unquoted li\'u.',
    'cnino .lerfu s.\ns = "bad \\" quote".',
    'cnino liste arr vasru 2 lerfu.\ncmima 0 pe arr = lu unquoted li\'u.',
):
    rb = subprocess.run([compiler, "--run", "--eval", bad_str], capture_output=True, text=True)
    if rb.returncode == 0:
        sys.exit(f"Expected rejection for unquoted/escaped string: {bad_str!r}")
    checks += 1
# Legacy mi cusku lu ... li'u continues to work
check("mi cusku lu mi citka ti li'u", "mi citka ti\n")
# Binding a .lerfu (u8/char[]) to a shared C char* pointer address returned by a function
check(
    "cnino .lerfu src.\n"
    'src = "Az".\n'
    "fancu .get .ptr sepi jalge u64 gasnu\n"
    "xruti gasnu .ptr fi src.\n"
    "fanmo fancu.\n"
    "judri .alias du .get .ptr().\n"
    "alias.ptr == src.ptr.\n"
    "gasnu .at be 0 fi alias.\n"
    "gasnu .at be 1 fi alias.\n",
    "true\n65\n122\n",
)
# Global memory pool, per-type memory table, real C pointers, malloc/free, recursive GC
check(
    "stura .node\n"
    "ckaji .v klesi du f64.\n"
    "fanmo stura.\n"
    "gasnu .pool_live fi .node.\n"
    "cnino .node n1.\n"
    "cnino .node n2.\n"
    "gasnu .pool_live fi .node.\n"
    "gasnu .addr fi n1 > 0.\n"
    "gasnu .addr fi n1 != gasnu .addr fi n2.\n"
    "gasnu .free fi n1 > 0.\n"
    "gasnu .pool_live fi .node.\n"
    "gasnu .malloc be 64 fi .node > 0.\n"
    "gasnu .pool_live fi .node.\n",
    "0\n2\ntrue\ntrue\ntrue\n1\ntrue\n2\n",
)
# Recursive GC: freeing a .lerfu recursively frees its child byte buffer in the global pool
check(
    "cnino .lerfu s.\n"
    's = "heap".\n'
    "gasnu .free fi s >= 2.\n",
    "true\n",
)
# --max-memory strictly caps dynamic pool allocations; 0/omitted is unlimited
r_oom = subprocess.run(
    [compiler, "--max-memory", "32", "--run", "--eval", "cnino liste big vasru 16 f64."],
    capture_output=True, text=True,
)
if r_oom.returncode == 0:
    sys.exit("Expected --max-memory 32 to reject allocating 16 f64s (128 bytes)")
checks += 1
r_ok = subprocess.run(
    [compiler, "--max-memory", "256", "--run", "--eval", "cnino liste big vasru 16 f64. gasnu .len fi big."],
    capture_output=True, text=True,
)
if r_ok.returncode or r_ok.stdout != "16\n":
    sys.exit(f"Expected --max-memory 256 to succeed, got rc={r_ok.returncode} out={r_ok.stdout!r} err={r_ok.stderr!r}")
checks += 1
# .garbage .collectible bool constructor flag & hidden from_c protection
check(
    "stura .item\n"
    "ckaji .v klesi du f64.\n"
    "fanmo stura.\n"
    "cnino .item pinned .garbage .collectible false.\n"
    "cnino .item auto_gc .garbage .collectible true.\n"
    "cnino .item keeper.\n"
    "judri .pinned du judri .keeper.\n"
    "judri .auto_gc du judri .keeper.\n"
    "gasnu .clean fi .item.\n",
    "1\n",
)
# Hidden from_c flag protects C-originated .lerfu pointers from auto-GC
check(
    "cnino .lerfu base.\n"
    'base = "hi".\n'
    "fancu .cptr sepi jalge u64 gasnu\n"
    "xruti gasnu .ptr fi base.\n"
    "fanmo fancu.\n"
    "judri .cstr du .cptr().\n"
    "tu'e.\n"
    "cnino .lerfu tmp.\n"
    "judri .cstr du judri .tmp.\n"
    "tu'u.\n"
    "gasnu .clean fi .lerfu.\n",
    "0\n",
)
# Native event handling (JB-OCC-EVENT-001): Lojban & English, scoping, deferred FIFO, nested emit
check(
    "fasnu .ping sepi .n du i32.\n"
    "fasnu .pong.\n"
    "mrilu .ping be 0.\n"
    "ca .ping cpacu .n gasnu\n"
    "cusku .n.\n"
    "fanmo ca.\n"
    "ca .ping cpacu .n gasnu\n"
    'cusku "second".\n'
    "mrilu .pong.\n"
    "fanmo ca.\n"
    "ca .pong gasnu\n"
    'cusku "pong".\n'
    "fanmo ca.\n"
    "tu'e.\n"
    "ca .ping cpacu .n gasnu\n"
    'cusku "local".\n'
    "fanmo ca.\n"
    "mrilu .ping be 7.\n"
    "tu'u.\n"
    "mrilu .ping be 9 denpa.\n"
    "mrilu .ping be 11 denpa.\n"
    "mrilu .drain.\n",
    "7\nsecond\npong\nlocal\n9\nsecond\npong\n11\nsecond\npong\n",
)
r_ev_en = subprocess.run(
    [
        compiler, "-il", "en", "--run", "--eval",
        "event .temperature .changed expects .sensor is i32 and .temperature is f64.\n"
        "when .temperature .changed receives .sensor and .temperature does\n"
        "print .temperature.\n"
        "end when.\n"
        "emit .temperature .changed with one and thirty.\n"
        "emit .temperature .changed with two and forty deferred.\n"
        "emit .drain.\n",
    ],
    capture_output=True, text=True,
)
if r_ev_en.returncode or r_ev_en.stdout != "30\n40\n":
    sys.exit(f"Expected 30/40 for English events, got rc={r_ev_en.returncode} out={r_ev_en.stdout!r} err={r_ev_en.stderr!r}")
checks += 1
# Reject invalid emit arity
r_ev_bad = subprocess.run(
    [compiler, "--run", "--eval", "fasnu .ev sepi .a du i32.\nmrilu .ev."],
    capture_output=True, text=True,
)
if r_ev_bad.returncode == 0:
    sys.exit("Expected invalid event emit arity to be rejected")
checks += 1
# UNSAFE native raw threads & bidirectional alternating-bit mailboxes (JB-OCC-THREAD-002)
check(
    "kansa .w.\n"
    "lanli .w.\n"
    "ciska .w 10.\n"
    "ciska .w 0.\n"
    "ciska .w 42.\n"
    "lanli .w.\n"
    "tcidu .w.\n"
    "tcidu .w.\n"
    "tcidu .w.\n"
    "lanli .w.\n"
    "penmi .w.\n"
    "ganlo .w.\n",
    "false\ntrue\n10\n0\n42\nfalse\n",
)
r_th_en = subprocess.run(
    [
        compiler, "-il", "en", "--run", "--eval",
        "thread .w.\n"
        "write .w 7.\n"
        "write .w 0.\n"
        "poll .w.\n"
        "read .w.\n"
        "read .w.\n"
        "poll .w.\n"
        "join .w.\n"
        "close .w.\n",
    ],
    capture_output=True, text=True,
)
if r_th_en.returncode or r_th_en.stdout != "true\n7\n0\nfalse\n":
    sys.exit(f"Expected true/7/0/false for English threads, got rc={r_th_en.returncode} out={r_th_en.stdout!r} err={r_th_en.stderr!r}")
checks += 1
# Declarative platform segmentation (RFC-010 §6): pagbu/segment & kampu/any
check(
    "pagbu kampu.\n"
    'cusku "always".\n'
    "pagbu nonexistent_arch.\n"
    'cusku "skipped".\n'
    "pagbu [nonexistent_a, nonexistent_b].\n"
    'cusku "also_skipped".\n'
    "pagbu [nonexistent_a, kampu].\n"
    'cusku "matched_array".\n',
    "always\nmatched_array\n",
)
r_seg_en = subprocess.run(
    [
        compiler, "-il", "en", "--run", "--eval",
        "segment any.\n"
        'print "one".\n'
        "segment bogus_target.\n"
        'print "skip".\n'
        "segment any.\n"
        'print "two".\n',
    ],
    capture_output=True, text=True,
)
if r_seg_en.returncode or r_seg_en.stdout != "one\ntwo\n":
    sys.exit(f"Expected one/two for English segment, got rc={r_seg_en.returncode} out={r_seg_en.stdout!r} err={r_seg_en.stderr!r}")
checks += 1
# RFC-012: Deferred type resolution, unions, optionals, and explicit field declarations
# 1. Union: unresolved reports union(...), first assignment locks type, same-type reassign allowed
check(
    "stura .holder\n"
    "ckaji .val klesi du gunma(lerfu, noda).\n"
    "fanmo stura.\n"
    "cnino .holder h.\n"
    "h.val.assigned.type.\n"
    'h.val = "hello".\n'
    "h.val.assigned.type.\n"
    'h.val = "world".\n'
    "h.val.\n",
    "union(lerfu, noda)\nlerfu\nworld\n",
)
# 2. Union: explicit initial nothing resolves union to noda
check(
    "stura .holder\n"
    "ckaji .val klesi du gunma(lerfu, noda).\n"
    "fanmo stura.\n"
    "cnino .holder h.\n"
    "h.val = noda.\n"
    "h.val.assigned.type.\n",
    "noda\n",
)
# 3. Optional: without default starts as noda (unresolved), accepts permitted concrete type,
#    two instances resolve independently, explicit default resolves at construction
check(
    "stura .dog\n"
    "ckaji .breed klesi du fanta pe i32 ja i64.\n"
    "censa du 0 mei i32.\n"
    "binxo du true.\n"
    "facki du true.\n"
    "ckaji .tag klesi du fanta pe i32 ja i64.\n"
    "ckaji .name klesi du lerfu.\n"
    'censa du "Unnamed".\n'
    "ckaji .id klesi du i64.\n"
    "binxo du false.\n"
    "facki du false.\n"
    "fanmo stura.\n"
    "cnino .dog d1.\n"
    "cnino .dog d2.\n"
    "d1.breed.assigned.type.\n"
    "d1.tag.assigned.type.\n"
    "d1.tag = noda.\n"
    "d1.tag.assigned.type.\n"
    "d1.tag = 7 mei i32.\n"
    "d2.tag = 99 mei i64.\n"
    "d1.tag.assigned.type.\n"
    "d2.tag.assigned.type.\n"
    "d1.name.\n",
    "i32\nnoda\nnoda\ni32\ni64\nUnnamed\n",
)
# 4. English IL equivalence for RFC-012 struct .dog
r_rfc12_en = subprocess.run(
    [
        compiler, "-il", "en", "--run", "--eval",
        "struct .dog has\n"
        "  field .breed\n"
        "    type is optional of i32 or i64.\n"
        "    default is 0 as i32.\n"
        "    mutable is true.\n"
        "    observable is true.\n"
        "  field .name\n"
        "    type is string.\n"
        '    default is "Unnamed".\n'
        "  field .secret\n"
        "    type is i64.\n"
        "    mutable is false.\n"
        "    observable is false.\n"
        "end struct.\n"
        "new .dog d.\n"
        "d.breed.assigned.type.\n"
        "d.name.\n",
    ],
    capture_output=True, text=True,
)
if r_rfc12_en.returncode or r_rfc12_en.stdout != "i32\nUnnamed\n":
    sys.exit(f"RFC-012 English IL failed: rc={r_rfc12_en.returncode} out={r_rfc12_en.stdout!r} err={r_rfc12_en.stderr!r}")
checks += 1
# 5. Negative RFC-012 checks: switching resolved type, disallowed alternative, implicit cast,
#    nothing after optional resolution, immutable modify, non-observable access, duplicate attr,
#    missing type, legacy field syntax, empty union
for bad_rfc12 in (
    'stura .h ckaji .v klesi du gunma(lerfu, noda). fanmo stura. cnino .h h. h.v = "a". h.v = noda.',
    "stura .h ckaji .v klesi du gunma(lerfu, noda). fanmo stura. cnino .h h. h.v = 123 mei i32.",
    "stura .h ckaji .v klesi du fanta pe i32 ja i64. fanmo stura. cnino .h h. h.v = 5.",
    "stura .h ckaji .v klesi du fanta pe i32 ja i64. fanmo stura. cnino .h h. h.v = 5 mei i32. h.v = noda.",
    "stura .h ckaji .v klesi du i32. censa du 1 mei i32. binxo du false. fanmo stura. cnino .h h. h.v = 2 mei i32.",
    "stura .h ckaji .v klesi du i32. facki du false. fanmo stura. cnino .h h. h.v.",
    "stura .h ckaji .v klesi du i32. klesi du i64. fanmo stura.",
    "stura .h ckaji .v binxo du true. fanmo stura.",
    "stura .h v: i32. fanmo stura.",
    "stura .h ckaji .v klesi du gunma(). fanmo stura.",
):
    rb = subprocess.run([compiler, "--run", "--eval", bad_rfc12], capture_output=True, text=True)
    if rb.returncode == 0:
        sys.exit(f"Expected RFC-012 error for: {bad_rfc12!r}")
    checks += 1
# 6. Immutable field without default allows exactly one init write
check(
    "stura .once\n"
    "ckaji .id klesi du i64.\n"
    "binxo du false.\n"
    "fanmo stura.\n"
    "cnino .once o.\n"
    "o.id = 42 mei i64.\n"
    "o.id.\n",
    "42\n",
)
rb_imm = subprocess.run(
    [
        compiler, "--run", "--eval",
        "stura .once ckaji .id klesi du i64. binxo du false. fanmo stura. "
        "cnino .once o. o.id = 42 mei i64. o.id = 99 mei i64.",
    ],
    capture_output=True, text=True,
)
if rb_imm.returncode == 0:
    sys.exit("Expected error on second write to immutable field")
checks += 1

print(f"{checks} math and function checks passed")
