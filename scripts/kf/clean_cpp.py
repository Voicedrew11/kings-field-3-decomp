"""Select the modern language view and supply real typed call boundaries."""

import re
import json

from scripts.kf.clean_lexer import resolve_conditionals, rewrite_calls, strip_comments, tidy, tokens
from scripts.kf.fragments import fragment_include


def replace(text, old, new, count=1):
    actual = text.count(old)
    if actual != count:
        raise ValueError(f'C++ export expected {count} occurrences of {old!r}, found {actual}')
    return text.replace(old, new)


def enum_support(source):
    text = strip_comments(source)
    text = text.split('#define KF_MODERN_TYPES 1', 1)[1].split('\n#else', 1)[0]
    macros = {}
    lines = iter(text.splitlines())
    kept = []
    for line in lines:
        if line.startswith('#define '):
            while line.endswith('\\'):
                line = line[:-1] + '\n' + next(lines)
            match = re.fullmatch(r'#define (\w+)\(([^)]*)\)\s*(.*)', line, re.S)
            if not match:
                raise ValueError(f'unsupported enum macro: {line}')
            name, parameters, body = match.groups()
            parameters = [p.strip() for p in parameters.split(',')]

            def expand(arguments, parameters=parameters, body=body):
                mapping = dict(zip(parameters, arguments))
                return re.sub(r'\b\w+\b', lambda m: mapping.get(m[0], m[0]), body)

            macros[name] = (len(parameters), expand)
        else:
            kept.append(line)
    return macros, '#pragma once\n' + tidy('\n'.join(kept))


def clean_cpp(text, rules):
    from scripts.kf.clean import CLAIMS, EFFECT_ARGUMENTS, IMPLEMENTATION

    text = resolve_conditionals(strip_comments(text), modern=True)
    text = re.sub(
        r'^\s*#\s*include\s*[<"]kf/lib/address\.h[>"]\s*$',
        '',
        text,
        flags=re.M,
    )
    for name in IMPLEMENTATION:
        text = re.sub(rf'^\s*#\s*define\s+{name}\s*$', '', text, flags=re.M)
    lines = iter(text.splitlines(keepends=True))
    kept = []
    for line in lines:
        if re.match(r'^\s*#\s*define\s+KF_EFFECT_ARGS_', line):
            while line.rstrip().endswith('\\'):
                line = next(lines)
        else:
            kept.append(line)
    rules = dict(rules)
    rules.update({name: (arity, lambda a: '') for name, arity in CLAIMS.items()})
    for name, arity in EFFECT_ARGUMENTS.items():
        typename = 'KfEffect' + ''.join(part.title() for part in name.split('_')) + 'Arguments'
        rules['KF_EFFECT_ARGS_' + name] = (arity, lambda a, t=typename: t + '{' + ', '.join(a) + '}')
    result = rewrite_calls(''.join(kept), rules)
    residue = [word for kind, word in tokens(result) if kind == 'word' and (
        word in CLAIMS or word in IMPLEMENTATION or word == 'KF_MODERN_TYPES'
        or word.startswith(('KF_ENUM_', 'KF_EFFECT_ARGS_')))]
    if residue:
        raise ValueError(f'unremoved C++ scaffolding: {sorted(set(residue))}')
    return tidy(result)


def prepare(name, text):
    """Explicit, counted compatibility changes, confined to the exported C++ tree."""
    text = strip_comments(text)
    if name in ('src/boot/main.c', 'src/game/core/main.c', 'src/frontend/title/main.c',
                'src/frontend/ending/main.c'):
        text = re.sub(r'\b(void|int) main\(', r'extern "C" \1 main(', text)
    return text


def cpp_fragment_includes(text):
    """Respell quoted includes of `.c` fragments as `.cpp`.

    The C++ export renames every `.c` file, the fragments a unit source
    includes as well as the unit sources, so their includers must follow.
    """
    lines = text.splitlines(keepends=True)
    for index, line in enumerate(lines):
        name = fragment_include(line)
        if name is not None and name.endswith('.c'):
            lines[index] = line.replace(f'"{name}"', f'"{name[:-2]}.cpp"', 1)
    return ''.join(lines)


def modernize(files, output):
    rules, support = enum_support(files['include/kf/lib/enum.h'].decode())
    for name in list(output):
        if name.endswith(('.c', '.h', '.inc')):
            text = cpp_fragment_includes(clean_cpp(prepare(name, files[name].decode()), rules))
            # Psy-Q 3.0's LIBGPU.H prototypes AddPrim, DrawOTag and SetSemiTrans;
            # only MEMORY.H and MALLOC.H still carry K&R declarations.
            if name == 'vendor/include/psyq/libc.h':
                names = ('memcpy', 'memset', 'malloc', 'free')
                text = text.replace('#include <MEMORY.H>',
                    '\n'.join(f'#define {n} {n}_unprototyped' for n in names) +
                    '\n#include <MEMORY.H>')
                text = text.replace('#include <MALLOC.H>', '#include <MALLOC.H>\n' +
                    '\n'.join(f'#undef {n}' for n in names))
            if name == 'vendor/include/psyq/convert.h':
                text = replace(text, '#include <CONVERT.H>',
                               '#define atoi atoi_unprototyped\n#include <CONVERT.H>\n#undef atoi')
            if name == 'vendor/include/psyq/pad.h':
                text = replace(text, 'extern u32 PadRead();\n', '')
                text = replace(text, 'PadRead(s32 ignored_identifier)',
                               'PadRead(s32 ignored_identifier = 0)')
            if name.startswith('vendor/include/psyq/'):
                text = 'extern "C" {\n' + text + '\n}\n'
            else:
                # An SDK header included directly still declares C library symbols.
                text = re.sub(r'(?m)^[ \t]*#[ \t]*include[ \t]*<[A-Z0-9_]+\.H>[ \t]*$',
                              lambda m: 'extern "C" {\n' + m[0].strip() + '\n}', text)
            output[name] = text.encode()
            if name.endswith('.c'):
                output[name[:-2] + '.cpp'] = output.pop(name)
    output['include/kf/lib/enum.h'] = support.encode()
    manifest = json.loads(output['build.json'])
    for image in manifest['images']:
        for unit in image['units']:
            unit['source'] = unit['source'][:-2] + '.cpp'
            unit['options'] = {'defines': unit['options']['defines']}
    output['build.json'] = (json.dumps(manifest, indent=2) + '\n').encode()
    prefix = 'scripts/kf/clean_cpp_project/'
    for name, data in files.items():
        if name.startswith(prefix):
            output[name.removeprefix(prefix)] = data
    return output
