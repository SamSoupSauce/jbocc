"""Regression tests for compile-time arithmetic and logical operators."""
from itertools import product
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
check("fancu .answer() gasnu\n42\nfanmo fancu\n.answer()", "42\n")
check("fancu .add .two(x) gasnu\nx+2\nfanmo fancu\n.ADD   .two(40)", "42\n")
check("fancu .name .of .thing(x,y) gasnu\nx*y\nfanmo fancu\n.name .of .thing(6, 7)", "42\n")
check("fancu .double(x) gasnu\nx*2\nfanmo fancu\n.double(.double(3))", "12\n")
check("fancu .is .even(n) gasnu\nn % 2 == 0\nfanmo fancu\n.is .even(4) && !.is .even(3)", "true\n")
check("x=5\nfancu .get() gasnu\nx\nfanmo fancu\nfancu .caller(x) gasnu\n.get()+x\nfanmo fancu\n.caller(7)\nx","12\n5\n")
check("x=3\nfancu .get() gasnu\nx\nfanmo fancu\ntu'e\nx=99\n.get()\ntu'u\nx","3\n3\n")
check("x=3\nfancu .inc(x) gasnu\n++x\nfanmo fancu\n.inc(5)\nx", "6\n3\n")
check("fancu .f(x) gasnu\nx+1\nfanmo fancu\nfancu .g(x) gasnu\n.f(x)\nfanmo fancu\ntu'e\nfancu .f(x) gasnu\nx+2\nfanmo fancu\n.f(1)\n.g(1)\ntu'u\n.f(1)", "3\n2\n2\n")
check("fancu .div(x,y) gasnu\nx/y\nfanmo fancu\ntrue || .div(1,0)", "true\n")
check(".i mi citka ti .i xu mi citka ti","yes\n")
for bad in ["fancu name(x) gasnu","fancu .a(x,x) gasnu","fancu .b()=2+",
            ".missing(2)", "fancu .f(x) x", "fancu .f(x,) gasnu", "fancu .f() = 1",
            "fanmo","fancu .bad(x) gasnu x"]:
    reject(bad)
check("fancu .a(x) gasnu\n # comment\n y=x*2\n y+1\n  fanmo fancu  # end\n.a(3)", "7\n")
check("fancu .f(fanmo) gasnu\nfanmo + 2\nfanmo fancu\n.f(3)", "5\n")
for source in ["fancu .f(x) gasnu\nx\nfanmo fancu\n.f()", "fancu .f(x) gasnu\nx\nfanmo fancu\n.f(1,2)",
               "fancu .f(x) gasnu\nx\nfanmo fancu\nfancu .f(y) gasnu\ny\nfanmo fancu",
               "fancu .f() gasnu\n.f()\nfanmo fancu\n.f()",
               "fancu .f() gasnu\n1", "fancu .f() gasnu\nfanmo fancu",
               "fancu .f() gasnu\n1 fanmo", "fancu .f() gasnu\n1+\nfanmo fancu",
               "tu'e\nfancu .local() gasnu\n1\nfanmo fancu\ntu'u\n.local()"]:
    result = subprocess.run([compiler, "--run", "--eval", source], capture_output=True)
    if not result.returncode or result.stdout or b"line " not in result.stderr:
        sys.exit(f"Expected function error for {source}")
    checks += 1
check("x=0\ny=false\ny &&= ++x\ny ||= true\ny ^^= true\nx\ny", "0\nfalse\n")
check("x=3\nx<<=3\nx|=3\nx&=10\nx^=1\nx>>=1\nx", "5\n")
check("x=0\nfalse nand ++x\ntrue nor ++x\nx", "true\nfalse\n0\n")
check("true !& false\ntrue !| true\ntrue !^ true", "true\nfalse\ntrue\n")
check("fancu .i .add(x,y) gasnu\nx+y\nfanmo fancu\n.i .add(1,2)\n.i\tmi citka ti .i xu mi citka ti", "3\nyes\n")
check("mi=4\nmi citka ti\nmi\nxu mi citka ti", "4\nyes\n")
check("2**52+1","4503599627370497\n")
check("fancu .count .down(n) gasnu\nn == 0 || .count .down(n-1)\nfanmo fancu\n.count .down(5)", "true\n")
check("fancu .area .of .rect(w,h) gasnu. w*h. fanmo fancu. .area .of .rect(6,7).", "42\n")
check("fancu .inc(x) gasnu x + 1 fanmo fancu. .inc(.5). .inc(1.5).", "1.5\n2.5\n")
check("fancu\n .name .with\n .spaces(x,\n y) gasnu z = x +\n y. z*2. fanmo\n fancu. .name .with .spaces(1,2).", "6\n")
check("mi citka ti. xu mi citka ti. mi citka ma.", "yes\nma = ti\n")
check("x = 1.5. x *= 2. x. # ignored.\n x + .5.", "3\n3.5\n")
check("fancu .f(x) gasnu x**2. fanmo fancu. " + ".f(2). "*5000, "4\n"*5000)
for source in ["fancu .f(x) gasnu. x+1. fanmo.", "fanmo fancu.", "fancu .f() gasnu. fanmo fancu."]:
    result = subprocess.run([compiler, "--run", "--eval", source], capture_output=True)
    if not result.returncode or result.stdout: sys.exit("invalid function ending accepted")
    checks += 1
check("fancu .multiply .by .two(n) gasnu. n*2. fanmo fancu. .multiply .by .two(21).", "42\n")
check("fancu .one() gasnu 1 fanmo fancu. fancu .two() gasnu .one()+.one() fanmo fancu. .two().", "2\n")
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
print(f"{checks} math and function checks passed")
