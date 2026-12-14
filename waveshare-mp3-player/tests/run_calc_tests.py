import argparse
import importlib
import random
import struct
import subprocess
import sys
import tempfile
from itertools import chain
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
DATA = ROOT / 'tests/data/calc'
COUNT = 3600
DEFAULT = ROOT.parent.parent / 'Useful Calculator Apps'


def signature(fields):
    value = 14695981039346656037
    for b in '\x1f'.join(map(str, fields)).encode():
        value = ((value ^ b) * 1099511628211) & 0xffffffffffffffff
    return f'{value:016x}'


def errorable(fn, error):
    try:
        return fn()
    except (error, ValueError, OverflowError) as exc:
        return ['error', str(exc)]


def number_samples():
    return ['', ' ', '.', '1E', '1E-', '2.2.2', '--2', '1E2E3', '3E+q', '1E100',
            '0', '-0.00', '350', '350.', '.000250', '1.999999999999', '-1.80', '+12',
            '98.6', '32.000', '-459.67', '-273.15', '9.99e-99', '4.6500', '0.00000', '13500e-3']


def numbers(rng):
    return f'{rng.randrange(10000)}.{rng.randrange(100000):05d}e{rng.randint(-32, 35)}'


def moles_cases(c):
    rng = random.Random(61723)
    formulas = ['H2O', '(NH4)3PO4', 'CuSO4*5H2O', 'Al2[SO4]3', 'Ca(OH)2', 'CH3COOH',
                'Co', 'CO', 'C6H12O6', '2NaCl·3H2O', 'K4[Fe(CN)6]', 'Na2CO3.10H2O',
                'SiO2', 'NH4NO3', 'H2O2', 'HOH', 'BeCl2', 'MgCl2']
    invalid = ['', 'Xx', 'NACL', '(H2O', 'Na0', 'Na(Cl]', 'Na()', 'H**O', '4', 'co', 'Na+',
               '  ', 'H 2 O', '*H', 'Na:', 'Al2[SO4)3', '2(H)2', '3Mg']
    samples = number_samples()
    units = ('g', 'mol', 'pt')
    for i in range(COUNT):
        if i % 60 == 0:
            lazy = rng.choice(['N H O', 'CO', 'Co,O', 'H,He', '', 'C4', 'CHC', 'NAX', 'Na Cl'])
            n = rng.randrange(9)
            def work():
                order = c.parse_symbols(lazy)
                cmp = c.compound_from_counts(order, {s: n + j for j, s in enumerate(order)})
                return compound_fields(c, cmp)
            yield ['lazy', lazy, n], errorable(work, c.ChemError)
            continue
        if i < 118:
            formula = c.SYMS[i]
        elif i % 21 == 0:
            formula = rng.choice(invalid)
        elif i % 4 == 0:
            symbols = rng.sample(c.SYMS, rng.randint(2, 6))
            formula = ''.join(s + str(rng.randrange(1, 18)) for s in symbols)
        else:
            formula = rng.choice(formulas)
        try:
            cmp = c.compound_from_formula(formula)
            order = cmp.order
        except c.ChemError:
            order = []
        g, f = rng.randrange(3), rng.randrange(3)
        who = [None, *order]
        gw, fw = rng.choice(who), rng.choice(who)
        if i % 33 == 0:
            fw = next(s for s in c.SYMS if s not in order)
        val = rng.choice(samples) if i % 7 == 0 else numbers(rng)
        particle = rng.randrange(-1, 3)

        def work():
            cmp = c.compound_from_formula(formula)
            if particle >= 0:
                cmp.ptype = c.PTYPES[particle]
            r = c.solve(cmp, c.PRECISE, val, units[g], gw, units[f], fw)
            fields = compound_fields(c, cmp)
            fields += [bits(r['value']), r['sf'], r['sf_given'], int(r['ambiguous']), int(r['capped']),
                       c.num_text(r['given'][0]), c.num_text(r['answer']), c.num_text(r['full']),
                       c.unit_label(cmp, units[g], gw, True), c.unit_label(cmp, units[f], fw, False)]
            for step in r['steps']:
                for j in (0, 3):
                    u, w = step[j + 2]
                    fields.extend([bits(step[j]), c.num_text(step[j + 1]), units.index(u),
                                   c.SYMS.index(w) + 1 if w else 0])
            return fields

        yield ['solve', formula, val, g, c.SYMS.index(gw) + 1 if gw else 0,
               f, c.SYMS.index(fw) + 1 if fw else 0, particle], errorable(work, c.ChemError)


def compound_fields(c, cmp):
    fields = ['ok', cmp.formula, c.PTYPES.index(cmp.ptype), c.molar_mass(cmp, c.PRECISE)[1]]
    for s in cmp.order:
        fields.extend([s, cmp.counts[s], c.elem_mass(cmp, s, c.PRECISE)[1]])
    return fields


def bits(number):
    return str(struct.unpack('<Q', struct.pack('<d', number))[0])


def units_cases(u):
    rng = random.Random(815)
    samples = number_samples()
    pairs = list(chain.from_iterable(
        ( (t, f, to) for f in range(len(units)) for to in range(len(units)) )
        for t, units in enumerate(u.GENERAL) if units))
    for i in range(COUNT):
        val = rng.choice(samples) if i % 7 == 0 else numbers(rng)
        if i >= len(pairs) and i % 3 == 0:
            f, to, unit = rng.randrange(13), rng.randrange(13), rng.randrange(8)
            target = u.partner(unit) if i % 2 else unit
            if i % 31 == 0:
                target = (unit + 1) % 8

            def work():
                r = u.convert(val, f, to, unit, target)
                return unit_fields(u, r) + [r['shift']] + list(chain.from_iterable(u.prefix_steps(f, to, unit, target)))

            yield [0, f, to, unit, target, val], errorable(work, u.MetricError)
            continue
        t, f, to = pairs[i] if i < len(pairs) else rng.choice(pairs)
        if i % 11 == 0:
            t, f, to = u.TEMP_T, rng.randrange(3), rng.randrange(3)
            val = rng.choice(samples + ['-459.670', '-273.150', '-$1', '0.0001', '37.00', '100.0',
                                        '273.15', '212.00', '32.0000', '1E-99', '1E99'])
        def work():
            r = u.convert_units(val, t, f, to)
            fields = unit_fields(u, r)
            if t == u.TEMP_T:
                fields.append(u.TEMP_FORMULA.get((f, to), ''))
                for operation, (neg, digits, p), note in u.temp_work(val, f, to):
                    fields.extend([operation, int(neg), digits, p, note])
            else:
                fields.extend(chain.from_iterable(u.chain_steps(t, f, to)))
            return fields

        yield [t, f, to, val], errorable(work, u.MetricError)


def unit_fields(u, r):
    return ['ok', int(r['neg']), r['digits'], r['p'], r['sf'], int(r['amb']), int(r['zero']),
            r['plain'], u.num_text(r['sci']), u.num_text(r['best'])]


def atoms_cases(a):
    rng = random.Random(837)
    fields = ['sym', 'z', 'a', 'p', 'n', 'e', 'q']
    for i in range(COUNT):
        if i < 26:
            letter = chr(65 + i)
            yield ['letter', letter], ['ok', *a.candidates(letter)]
            continue
        z = i - 25 if i < 144 else rng.randint(1, 118)
        n, q = rng.randrange(160), rng.randint(-9, min(9, z))
        consistent = dict(zip(fields, [z, z, z + n, z, n, z - q, q]))
        picked = ['sym'] if i < 144 else rng.sample(fields, rng.randrange(8))
        g = {k: consistent[k] for k in picked}
        if i >= 144 and i % 3 == 0:
            g[rng.choice(fields)] = rng.randint(-12, 135)

        def work():
            r = a.solve(g)
            if not r:
                return ['empty']
            z, q = r['z'], r['q']
            return ['ok', *(r[f] for f in fields), int(r['est']), a.SYMS[z - 1], a.NAMES[z - 1],
                    a.mass_text(z), a.est_a(z), a.charge_text(q), a.charge_sup(q), a.kind(q)]

        yield ['solve', *(g.get(k, '_') for k in fields)], errorable(work, a.IsoError)


def generate(originals):
    paths = [originals / repo / 'src' for repo in ['StoichCalc', 'MetricCalc', 'IsoCalc']]
    modules = ['chemcore', 'metric_core', 'iso_core']
    missing = [path / f'{module}.py' for path, module in zip(paths, modules) if not (path / f'{module}.py').is_file()]
    if missing:
        print('Original Python comparison skipped. Missing: ' + ', '.join(map(str, missing)))
        return False
    sys.dont_write_bytecode = True
    sys.path[:0] = list(map(str, paths))
    DATA.mkdir(parents=True, exist_ok=True)
    for name, module, cases in zip(['moles', 'units', 'atoms'], modules, [moles_cases, units_cases, atoms_cases]):
        mod = importlib.import_module(module)
        rows = ['\t'.join([*map(str, args), signature(expected)]) for args, expected in cases(mod)]
        (DATA / f'{name}.tsv').write_text('\n'.join(rows) + '\n', encoding='utf-8', newline='\n')
    return True


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--originals', type=Path, default=DEFAULT)
    parser.add_argument('--cxx', default='g++')
    args = parser.parse_args()
    generated = generate(args.originals)
    fixtures = [DATA / f'{name}.tsv' for name in ['moles', 'units', 'atoms']]
    if not generated and not all(f.is_file() for f in fixtures):
        print('No saved fixtures to check')
        return
    assert sum(p.stat().st_size for p in fixtures) < 600_000
    with tempfile.TemporaryDirectory() as temp:
        binary = Path(temp) / 'test_calc.exe'
        subprocess.run([args.cxx, '-std=c++17', '-O2', '-ffp-contract=off', '-Wall', '-Wextra', '-pedantic',
                        str(ROOT / 'tests/test_calc.cpp'), '-o', str(binary)], check=True)
        subprocess.run([str(binary), str(DATA)], check=True)


if __name__ == '__main__':
    main()
