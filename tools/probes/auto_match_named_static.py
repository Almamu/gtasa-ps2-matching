"""Check that file-local symbols retain placement only under their original unit."""

import importlib.util
from pathlib import Path


spec = importlib.util.spec_from_file_location('matcher', Path(__file__).resolve().parents[1] / 'auto-match.py')
matcher = importlib.util.module_from_spec(spec)
spec.loader.exec_module(matcher)

source = 'jpeg_main_controller_overlay.cpp'
other = 'jpeg_preprocessor_overlay.cpp'
symbol = 'make_funny_pointers'
address = 0x0089AC80
statics = {symbol}
consts = {symbol: address}
by_addr = {address: symbol}
previous = {source: [symbol]}

assert matcher.named_static_matches(source, statics, consts, by_addr, previous, {}) == {symbol}
assert not matcher.named_static_matches(other, statics, consts, by_addr, previous, {symbol: source})
assert not matcher.named_static_matches(source, statics, consts, by_addr, previous, {symbol: other})
assert not matcher.named_static_matches(source, statics, consts, {address: 'AnotherFunction'}, previous, {})
assert not matcher.named_static_matches(source, statics, {}, by_addr, previous, {})

print('Named file-local matches preserve same-unit ownership')
