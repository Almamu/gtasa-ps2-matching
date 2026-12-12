"""Check the padding after the last main executable function."""

import importlib.util
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch


spec = importlib.util.spec_from_file_location('matcher', Path(__file__).resolve().parents[1] / 'auto-match.py')
matcher = importlib.util.module_from_spec(spec)
spec.loader.exec_module(matcher)

text_start, text_end = matcher.TEXT
function_start = 0x005A2160
words = [(0x03E00008, 0xFFFFFFFF)] * 57
image = SimpleNamespace(vram=text_start, data=bytes(text_end - text_start))
objects = {
    function_start: ('last.s', '.text'),
    text_end: ('vu.rodata.s', '.rodata'),
}
with patch.object(matcher, 'load_image', return_value=image), \
     patch.object(matcher.build, 'asm_objects', return_value=objects), \
     patch.object(matcher.build, 'symbol_addresses', return_value={}):
    game = matcher.Game()

assert game.next_of(function_start) == text_end
assert game.fits(function_start, words)
assert not game.fits(function_start, words * 2)

# A matching body can cover fewer words than the asm only when the remaining words are zero.
first_padding_word = function_start + 4 * len(words)
game.word = lambda address: int(address == first_padding_word)
assert not game.fits(function_start, words)
print('Main text boundary accepts zero padding to the VU data at the retail alignment')
