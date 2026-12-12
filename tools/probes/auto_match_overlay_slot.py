import importlib.util
from pathlib import Path
from tempfile import TemporaryDirectory
from types import SimpleNamespace


spec = importlib.util.spec_from_file_location('matcher', Path(__file__).resolve().parents[1] / 'auto-match.py')
matcher = importlib.util.module_from_spec(spec)
spec.loader.exec_module(matcher)

slot_entry = 0x0088DA00
credits = 'RenderCredits__8CCreditsFv'
callers = {
    0x00242BC4: 'LoadLevel__11CFileLoaderFPCc',
    0x00247460: 'Initialise3D__FPv',
}
providers = matcher.overlay_providers()
assert providers[credits, slot_entry] == {'credits'}
assert providers['LoadLevel__11CFileLoaderFPCc', slot_entry] == {'fileload'}
assert providers['Initialise3D__FPv', slot_entry] == {'init'}

# Both retail caller instructions are direct JALs to this slot entry. They carry different
# symbol names in the compiled object's R_MIPS_26 relocations.
game = matcher.Game.__new__(matcher.Game)
game.word = lambda address: 0x0C000000 | (slot_entry >> 2)
aliases = {}
for pc, symbol in callers.items():
    refs, constants = game.references(pc, [(0x0C000000, 0xFC000000)], [(0, 'R_MIPS_26', symbol)], {}, {})
    assert refs == {symbol: slot_entry} and not constants
    assert matcher.overlay_alias(providers, symbol, credits, refs[symbol])
    assert not matcher.overlay_alias(providers, symbol, credits, slot_entry + 4)
    aliases[symbol] = slot_entry
assert not matcher.overlay_alias(providers, 'Unknown', credits, slot_entry)
same_overlay = {**providers, ('AnotherCreditsName', slot_entry): {'credits'}}
assert not matcher.overlay_alias(same_overlay, 'AnotherCreditsName', credits, slot_entry)

with TemporaryDirectory() as path:
    temp = Path(path)
    matcher.ALIASES = temp / 'aliases.txt'
    matcher.write_aliases(aliases, {}, SimpleNamespace(known={credits: slot_entry}))
    (temp / 'undefined_funcs_auto.txt').write_text(f'{credits} = 0x{slot_entry:X};\n')
    (temp / 'undefined_syms_auto.txt').write_text('')
    script = temp / 'auto_symbols.ld'
    matcher.build.auto_symbols(temp, script, matcher.ALIASES)
    lines = script.read_text().splitlines()
    assert lines == [f'PROVIDE({credits} = _overlay_load + 0x80);',
                     *(f'{symbol} = _overlay_load + 0x80;' for symbol in sorted(aliases))]

print('Distinct overlay calls keep one split name and link both additional names at the shared offset')
