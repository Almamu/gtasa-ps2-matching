import importlib.util
from pathlib import Path


spec = importlib.util.spec_from_file_location('matcher', Path(__file__).resolve().parents[1] / 'auto-match.py')
matcher = importlib.util.module_from_spec(spec)
spec.loader.exec_module(matcher)

symbol = '@STRING@Load'
primary = 0x10667000
copy = 0x205dffd0
name = 'Load'
words = [0x3c050000, 0x24a50000, 0x3c050000, 0x24a50004]
relocations = [(index, kind, symbol) for index, kind in enumerate(
    ('R_MIPS_HI16', 'R_MIPS_LO16', 'R_MIPS_HI16', 'R_MIPS_LO16'))]
data = {symbol: (0, '.rodata', b'format\0', 7)}


def retail_words(first, second):
    return [word | bits for word, bits in zip(words, (
        (first + 0x8000) >> 16, first & 0xFFFF,
        (second + 4 + 0x8000) >> 16, (second + 4) & 0xFFFF,
    ))]


def check(first, second, compiled=words, data_relocs=None):
    game = matcher.Game.__new__(matcher.Game)
    original = retail_words(first, second)
    game.word = lambda address: original[address // 4]
    game.constant_fits = lambda address, *args: address in (primary, copy)
    result = game.references(0, [(word, 0xFFFF0000) for word in compiled], relocations, {}, data,
                             data_relocs=data_relocs, name=name)
    return result, game.why


assert check(primary, primary)[0] == ({}, {symbol: primary})
assert check(primary, copy)[0] == ({}, {symbol: primary, f'{symbol}:{name}:8': copy, f'{symbol}:{name}:c': copy})
assert check(primary, copy, words[:-1] + [0x24c50004]) == (None, f'{symbol}: used at two addresses')
assert check(primary, copy, data_relocs={symbol: [(0, 2, 'base')]}) == (None, f'{symbol}: used at two addresses')
print('HI16/LO16 literal matching, copy addends, and rejection checks passed')
