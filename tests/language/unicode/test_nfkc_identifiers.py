K = 1
K = 2
print(K, K)

café = 3
café = 4
print(café, café)

def use_fullwidth_x(ｘ):
    x = 7
    return ｘ

print(use_fullwidth_x(9))

def generator_binding_uses_normalized_name():
    item = 99
    return list(item for ｉｔｅｍ in [1, 2])

values = generator_binding_uses_normalized_name()
print(values[0], values[1])

ｉｆ = 6
print(ｉｆ)
if True:
    print("ASCII keyword")

class UnicodeAttributes:
    K = 11

    def café(self):
        return self.K

print(UnicodeAttributes.K)
print(UnicodeAttributes().café())
