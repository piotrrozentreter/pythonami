# String concat, index, slice, len, and builtins that touch strings.

print("=== concat ===")
print("ab" + "cd")
print("Hi" + "!")
print("" + "x")
print("y" + "")

print("=== index and slice ===")
text = "Python68K"
print(text[0])
print(text[6])
print(text[0:6])
print(text[6:9])
print(text[1:5])
print(len(text))

print("=== empty and falsy ===")
print(len(""))
print(bool(""))
print(bool("a"))

print("=== str/int round trip ===")
print(str(7))
print(int("42"))
print(int("0"))
print(str(0))
print(str(True))
print(str(False))

print("=== Unicode core ===")
unicode_text = "\u00e9\U0001F642x"
print(len(unicode_text))
print(unicode_text[0])
print(unicode_text[1])
print(unicode_text[-1])
print(unicode_text[1:2])
print(ord(unicode_text[1]))
print(chr(0x1f642))
for character in unicode_text:
    print(character)
first, second, third = unicode_text
print(first + second + third)
print(list(unicode_text))
