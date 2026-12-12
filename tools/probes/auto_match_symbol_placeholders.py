"""Check that a canonical symbol replaces only its generated placeholder."""

import importlib.util
from pathlib import Path
from tempfile import TemporaryDirectory
from types import SimpleNamespace


spec = importlib.util.spec_from_file_location('matcher', Path(__file__).resolve().parents[1] / 'auto-match.py')
matcher = importlib.util.module_from_spec(spec)
spec.loader.exec_module(matcher)

address = 0x0089B590
placeholder = 'func_0089B590'
canonical = 'start_pass_d_main'
other = {'func_0089B8D0': 0x0089B8D0, 'process_data_simple_main': 0x0089B630}
aliases = {'StartDecompressionPass': address}

with TemporaryDirectory() as path:
    matcher.ROOT = Path(path)
    matcher.TARGET = 'jpeg'
    matcher.TEXT = (0x0088D900, 0x0089C000)
    matcher.AUTO = matcher.ROOT / 'symbol_addrs.jpeg.auto.txt'
    matcher.ALIASES = matcher.ROOT / 'symbol_aliases.jpeg.auto.txt'
    before = {placeholder: address, **other}
    matcher.AUTO.write_text(''.join(f'{name} = 0x{value:08X};\n' for name, value in before.items()))
    matcher.write_names({canonical: address}, SimpleNamespace(known=before))
    matcher.write_aliases(aliases, {canonical: address}, SimpleNamespace(known=before))
    assert matcher.read_auto_names() == {canonical: address, **other}
    assert matcher.read_aliases() == aliases

    matcher.AUTO.write_text(matcher.AUTO.read_text() + f'{placeholder} = 0x{address:08X};\n')
    matcher.write_names({canonical: address}, SimpleNamespace(known={**before, canonical: address}))
    assert matcher.read_auto_names() == {canonical: address, **other}
    assert matcher.read_aliases() == aliases

print('Canonical names replace only their generated placeholders and preserve linker aliases')
