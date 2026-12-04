#!/usr/bin/env python3
"""Compare the rhythm chart transcription against the library pattern table.

The reference is docs/rhythms.md, the per-step transcription of the KR-55
mask-ROM pattern data. The library side is the decoded internal table, read
through tools/dump_patterns.c so the check exercises the same a/b/c routing the
sequencer uses.

Each pattern is compared voice by voice and step by step. A hit is an (voice,
step) cell where the chart shows `O`. `extra` counts library hits the chart
does not show; `missing` counts chart hits the library does not fire. The
`compared` column is `match + extra + missing`, so `accuracy` is the share of
scored cells that agree.

With --rom PATH the transcribed bytes are also checked against the mask-ROM
image: every library pattern must equal one of the image's 32-byte variation
blocks (or one half of the group's bank-0 block for intro/fill).

Usage:
    tools/validate_rhythms.py [--rhythms docs/rhythms.md] [--patterns BIN]
                              [--rom PATH] [--detail]
"""
import argparse
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

# Chart voice code -> dump voice code. They are the same in this project.
VOICES = ['BD', 'SD', 'CY', 'HH1', 'HH2', 'LC', 'HC', 'BT', 'TT', 'RS',
          'CL', 'CB']


def parse_rhythms(path):
    """Return {panel: {'name':..., 'main': [(label, rows)], 'intro': rows,
    'fill': rows}}, where rows maps a voice code to a step string."""
    groups = {}
    current = None
    sub = None
    in_block = False

    def commit():
        if sub is None or current is None:
            return
        if sub['label'].startswith('Intro'):
            intro = {code: value[0] for code, value in sub['rows'].items()}
            fill = {code: (value[1] if value[1] is not None else value[0])
                    for code, value in sub['rows'].items()}
            current['intro'] = intro
            current['fill'] = fill
        elif len(current['main']) < 3:
            current['main'].append(
                (sub['label'],
                 {code: value[0] for code, value in sub['rows'].items()}))

    with open(path, encoding='utf-8') as handle:
        for line in handle:
            match = re.match(r'## (.+?) \(panel (\d+)\)', line)
            if match:
                commit()
                current = {'name': match.group(1), 'main': [],
                           'intro': None, 'fill': None}
                groups[int(match.group(2))] = current
                sub = None
                in_block = False
                continue
            match = re.match(r'### (.+)', line)
            if match and current is not None:
                commit()
                sub = {'label': match.group(1).strip(), 'rows': {}}
                in_block = False
                continue
            if line.strip().startswith('```'):
                in_block = not in_block
                continue
            if not in_block or sub is None:
                continue
            match = re.match(r'^([A-Z][A-Z0-9]*)\s+([O\-]+)(?:\s+([O\-]+))?$',
                             line)
            if match:
                sub['rows'][match.group(1)] = (match.group(2), match.group(3))
    commit()
    return groups


def load_patterns(binary):
    if not os.path.exists(binary):
        os.makedirs(os.path.dirname(binary), exist_ok=True)
        lib = os.path.join(ROOT, 'libkrypton.a')
        if not os.path.exists(lib):
            subprocess.run(['make', '-s', 'libkrypton.a'], cwd=ROOT,
                           check=True)
        subprocess.run(
            ['cc', '-std=c99', '-I' + os.path.join(ROOT, 'include'),
             '-I' + os.path.join(ROOT, 'src'),
             os.path.join(ROOT, 'tools', 'dump_patterns.c'), lib,
             '-o', binary], check=True)
    text = subprocess.run([binary], check=True, stdout=subprocess.PIPE,
                          text=True).stdout
    patterns = {}
    current = None
    for line in text.splitlines():
        words = line.split()
        if not words:
            continue
        if words[0] == 'PATTERN':
            label = line.split('"')[1]
            fields = dict(item.split('=') for item in words if '=' in item)
            current = {'label': label, 'steps': int(fields['steps']),
                       'rows': {}, 'bytes': b''}
            patterns[(int(words[1]), words[2])] = current
        elif words[0] == 'ROW' and current is not None:
            current['rows'][words[1]] = words[2]
        elif words[0] == 'BYTES' and current is not None:
            current['bytes'] = bytes(int(value, 16)
                                     for value in words[1:])
    return patterns


def score(reference, library, steps):
    """Compare two {voice: grid} maps; return (match, extra, missing)."""
    match = extra = missing = 0
    for code in VOICES:
        ref = reference.get(code, '-' * steps)
        lib = library.get(code, '-' * steps)
        for r, l in zip(ref, lib):
            rh = r == 'O'
            lh = l == 'O'
            if rh and lh:
                match += 1
            elif rh:
                missing += 1
            elif lh:
                extra += 1
    return match, extra, missing


def format_row(label, steps, match, extra, missing):
    compared = match + extra + missing
    accuracy = 100.0 * match / compared if compared else 100.0
    return ('| %s | %d | %d | %d | %d | %d | %.1f%% |'
            % (label, steps, compared, match, extra, missing, accuracy))


# A 3/4 bar plays 12 of the 16 steps in each physical ROM bar. The step
# counter skips addresses 23-20 and 7-4, giving this 24-step musical order.
TRIPLE_ADDRESSES = (
    list(range(31, 23, -1)) + list(range(19, 15, -1)) +
    list(range(15, 11, -1)) + list(range(11, 7, -1)) +
    list(range(3, -1, -1))
)

# One physical 16-step ROM bar, read with the same 3/4 (and 6/8 Ballad)
# window: the four steps at addresses 7-4 are skipped.
TRIPLE_MEASURE_ADDRESSES = (
    list(range(15, 11, -1)) + list(range(11, 7, -1)) +
    list(range(3, -1, -1))
)


def rom_check(rom_path, patterns):
    """Check every library pattern against the mask-ROM image."""
    with open(rom_path, 'rb') as handle:
        rom = handle.read()
    problems = []
    for (panel, slot), pattern in sorted(patterns.items()):
        steps = pattern['steps']
        group = panel - 1
        if steps == 0:
            problems.append('%s %s: empty' % (panel, slot))
            continue
        candidates = []
        if slot in ('intro', 'fill') and steps == 20:
            base = group * 32
            candidates.append(bytes(rom[base + (31 - p)]
                                    for p in range(steps)))
        elif slot in ('intro', 'fill'):
            base = group * 32 + (0 if slot == 'intro' else 16)
            if steps == 12:
                candidates.append(bytes(rom[base + a]
                                        for a in TRIPLE_MEASURE_ADDRESSES))
            else:
                candidates.append(bytes(rom[base + (15 - p)]
                                        for p in range(steps)))
        else:
            for bank in (1, 2, 3):
                base = bank * 512 + group * 32
                if steps == 24:
                    candidates.append(bytes(rom[base + a]
                                            for a in TRIPLE_ADDRESSES))
                else:
                    candidates.append(bytes(rom[base + (31 - p)]
                                            for p in range(steps)))
        if pattern['bytes'] not in candidates:
            problems.append('%s %s: no matching ROM window' % (panel, slot))
    return problems


def main():
    parser = argparse.ArgumentParser(
        description=__doc__,
        formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--rhythms',
                        default=os.path.join(ROOT, 'docs', 'rhythms.md'))
    parser.add_argument('--patterns',
                        default=os.path.join(ROOT, 'build', 'validate',
                                             'dump_patterns'))
    parser.add_argument('--rom', default=None,
                        help='mask-ROM image to cross-check the patterns')
    parser.add_argument('--detail', action='store_true')
    args = parser.parse_args()

    chart = parse_rhythms(args.rhythms)
    library = load_patterns(args.patterns)

    print('| Rhythm | Steps | compared | match | extra | missing | accuracy |')
    print('|---|---:|---:|---:|---:|---:|---:|')
    total_match = total_extra = total_missing = 0
    details = []
    for panel in sorted(chart):
        group = chart[panel]
        for slot, (label, rows) in enumerate(group['main']):
            entry = library.get((panel, str(slot)))
            steps = entry['steps'] if entry else 0
            match, extra, missing = score(rows, entry['rows'] if entry
                                          else {}, steps)
            total_match += match
            total_extra += extra
            total_missing += missing
            print(format_row('%d. %s' % (panel, label), steps, match, extra,
                             missing))
            if extra or missing:
                details.append((panel, label, extra, missing))
        for slot in ('intro', 'fill'):
            rows = group[slot]
            entry = library.get((panel, slot))
            steps = entry['steps'] if entry else 0
            match, extra, missing = score(rows, entry['rows'] if entry
                                          else {}, steps)
            total_match += match
            total_extra += extra
            total_missing += missing
            print(format_row('%d. %s %s' % (panel, group['name'], slot),
                             steps, match, extra, missing))
            if extra or missing:
                details.append((panel, slot, extra, missing))

    compared = total_match + total_extra
    expected = total_match + total_missing
    precision = total_match / compared if compared else 0.0
    recall = total_match / expected if expected else 0.0
    print('\nOverall: match %d, extra %d, missing %d; precision %.3f, '
          'recall %.3f' % (total_match, total_extra, total_missing,
                           precision, recall))

    if args.rom:
        problems = rom_check(args.rom, library)
        if problems:
            print('\nROM cross-check: %d problem(s)' % len(problems))
            for problem in problems:
                print('  ' + problem)
            return 1
        print('\nROM cross-check: all patterns found in the image')

    if args.detail and details:
        print('\nDifferences:')
        for detail in details:
            print('  %s' % (detail,))
    return 0 if total_extra == 0 and total_missing == 0 else 1


if __name__ == '__main__':
    sys.exit(main())
