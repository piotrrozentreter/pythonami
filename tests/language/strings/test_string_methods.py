# String methods and text builtins (8-bit ASCII Language Level).

print("=== case ===")
print("hello WORLD".capitalize())
print("AbC".upper())
print("AbC".lower())
print("AbC".swapcase())
print("hello world".title())
print("AbC".casefold())

print("=== Unicode case ===")
print("Straße".upper())
print("İ".lower())
print("Straße".casefold())
print("ΟΣ".lower())
print("A\u0301Σ".lower())
print("ΟΣ".capitalize())
print("ΟΣ".title())
print("they're HERE".title())
print("i\u0307".swapcase())

print("=== search ===")
print("banana".count("an"))
print("banana".find("na"))
print("banana".rfind("na"))
print("banana".index("na"))
print("python.py".startswith(("js", "py")))
print("python.py".endswith((".py", ".pyw")))
print("abc".count(""))
print("abc".find("x"))

print("=== Unicode search ===")
text = "\u00e9\U0001f642a\u00e9\U0001f642"
print(text.find("\U0001f642"))
print(text.find("\u00e9", 1))
print(text.rfind("\U0001f642", 0, -1))
print(text.index("a", -4, -1))
print(text.rindex("\u00e9"))
print(text.count("\u00e9"))
print(text.count("", 1, 4))
print(text.startswith("\U0001f642", 1))
print(text.endswith(("\u00e9", "\U0001f642"), 1, -1))
print(text.find("", 9))
print(text.rfind("", 4, 2))
print(text.count("", 4, 2))
print(text.startswith("", 9))
print(text.endswith("", 4, 2))
print("e\u0301\u00e9".find("\u00e9"))
print("e\u0301\u00e9".count(""))

print("=== trim ===")
print("  hello  ".strip())
print("xyhelloxy".strip("xy"))
print("TestCase".removeprefix("Test"))
print("image.png".removesuffix(".png"))

print("=== split join ===")
print("  a   b  ".split())
print("a,b,c".split(",", 1))
print("a,b,c".rsplit(",", 1))
lines = "a\nb".splitlines(True)
print(len(lines))
print(len(lines[0]))
print(len(lines[1]))
print("a\nb".splitlines())
parts = "a=b=c".partition("=")
print(parts[0])
print(parts[1])
print(parts[2])
rparts = "a=b=c".rpartition("=")
print(rparts[0])
print(rparts[1])
print(rparts[2])
print("-".join(["a", "b", "c"]))

print("=== replace align tabs ===")
print("banana".replace("a", "A", 2))
print("cat".center(7))
print("cat".ljust(6, "."))
print("cat".rjust(6, "."))
print("-42".zfill(5))
print("A\tB".expandtabs(4))
print(len("A\tB".expandtabs(4)))

print("=== Unicode replacement and padding ===")
print("\u00e9\U0001f642".replace("", "-"))
print("\u00e9\U0001f642".replace("", "-", 2))
print("\u00e9a\u00e9".replace("\u00e9", "x"))
print("\u00e9".center(4, "\U0001f642"))
print("\u00e9a".center(5, "-"))
print("\U0001f642".ljust(3, "\u00e9"))
print("\u00e9".rjust(3, "\U0001f642"))
print("-\u00e9".zfill(4))
print("\u00e9".zfill(1))
print("\u00e9\tX".expandtabs(4))
print("\U0001f642\tX".expandtabs(4))
print("e\u0301\tX".expandtabs(4))

print("=== translate ===")
table = maketrans("abc", "ABC", "!")
print("a!bc".translate(table))

print("=== classifiers ===")
print("abc123".isalnum())
print("abc".isalpha())
print("".isascii())
print("123".isdecimal())
print("123".isdigit())
print("variable_1".isidentifier())
print("class".isidentifier())
print("abc123".islower())
print("123".isnumeric())
print("".isprintable())
print(" \t\n".isspace())
print("Hello World".istitle())
print("ABC123".isupper())
print("".isalpha())
print("é".isalpha())
print("٣".isdecimal())
print("²".isdigit())
print("⅕".isnumeric())
print("a\u0301".isidentifier())
print("\u00a0".isspace())
print("é1".isalnum())
print("é".islower())
print("É".isupper())
print("They'Re".istitle())

print("=== builtins ===")
print(ord("A"))
print(chr(65))
print(chr(256))
print(repr("A\nB"))
print(ascii("A"))
print(format(42, "04d"))
print(format(7, "d"))
print(all([1, 2, 3]))
print(all([1, 0, 3]))
print(any([0, 0, 1]))
print(any([]))
print(all([]))
print(sum([1, 2, 3]))
print(sum((1, 2, 2)))
print(sum([]))
print(sum([1, 2], 10))
print(sum([1.5, 2.5]))
print(sum(range(5)))

print("=== errors ===")
caught = 0
try:
    "abc".index("x")
except ValueError:
    caught = 1
print(caught)
caught = 0
try:
    "abc".split("")
except ValueError:
    caught = 1
print(caught)
caught = 0
try:
    "abc".partition("")
except ValueError:
    caught = 1
print(caught)
caught = 0
try:
    ord("AB")
except TypeError:
    caught = 1
print(caught)
caught = 0
try:
    chr(0x110000)
except ValueError:
    caught = 1
print(caught)
caught = 0
try:
    sum("abc")
except TypeError:
    caught = 1
print(caught)
caught = 0
try:
    sum([1, "x"])
except TypeError:
    caught = 1
print(caught)
caught = 0
try:
    "-".join(["a", 2])
except TypeError:
    caught = 1
print(caught)
