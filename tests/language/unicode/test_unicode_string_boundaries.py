text = "\u00a0alpha\u2003beta\u202f"
print(text.strip())
print(text.lstrip())
print(text.rstrip())
print(("\u00a0alpha\u2003beta\u3000").split() == ["alpha", "beta"])
print((" one\u2003two\u00a0three ").rsplit(None, 1) == [" one\u2003two", "three"])
print(("  one  two  ").split(None, 0) == ["one  two  "])
print(("  one  two  ").rsplit(None, 0) == ["  one  two"])
print(("\u00a0x\u2003").strip("\u00a0"))

lines = "A\nB\rC\r\nD\u000bE\u000cF\u001cG\u001dH\u001eI\u0085J\u2028K\u2029L"
print(lines.splitlines() == ["A", "B", "C", "D", "E", "F", "G", "H", "I", "J", "K", "L"])
print(lines.splitlines(True) == ["A\n", "B\r", "C\r\n", "D\u000b", "E\u000c", "F\u001c", "G\u001d", "H\u001e", "I\u0085", "J\u2028", "K\u2029", "L"])
print("\u001f".splitlines() == ["\u001f"])
