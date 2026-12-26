"""C로 쓴 우리 앱을 GD13MY(WinCE 6.0, ARM)에서 도는 exe로 만든다.

사용: py -3.12 tools/build_app.py app/hello.c <결과.exe> --gcc <arm-none-eabi-gcc.exe>
준비: Arm GNU 툴체인(arm-none-eabi), pip install pyelftools
gcc가 만든 ELF를 읽어 WinCE용 PE로 다시 담는다. 마이크로소프트 SDK는 필요 없다.
"""
import argparse
import struct
import subprocess
import tempfile
from pathlib import Path

from elftools.elf.elffile import ELFFile

BASE, PAGE, FILE_UNIT = 0x10000, 0x1000, 0x200
# coredll.dll의 함수 번호. WinCE는 이름 대신 번호로 함수를 찾는다.
ORDINALS = {
    'OutputDebugStringW': 541, 'RegisterClassW': 95, 'CreateWindowExW': 246, 'DefWindowProcW': 264,
    'GetMessageW': 861, 'TranslateMessage': 870, 'DispatchMessageW': 859, 'BeginPaint': 260, 'EndPaint': 261,
    'GetClientRect': 249, 'InvalidateRect': 250, 'FillRect': 935, 'DrawTextW': 945, 'CreateSolidBrush': 931,
    'DeleteObject': 912, 'SetBkMode': 923, 'SetTextColor': 924, 'memcpy': 1044, 'memset': 1047,
    'SetWindowPos': 247, 'SetTimer': 875, 'CreateFontIndirectW': 895, 'SelectObject': 921, 'GetStockObject': 919,
    'RoundRect': 942, 'Polygon': 939, 'CreateCompatibleDC': 910, 'CreateCompatibleBitmap': 902, 'BitBlt': 903,
    'DeleteDC': 911, 'FindWindowW': 286, 'PostMessageW': 865, 'GetWindowThreadProcessId': 292, 'OpenProcess': 509,
    'ReadProcessMemory': 506, 'CloseHandle': 553, 'MultiByteToWideChar': 196, 'GetTickCount': 535,
    'GetLocalTime': 23, 'Sleep': 496, 'EnumWindows': 291, 'IsWindowVisible': 886, 'GetWindowRect': 248,
    'SystemTimeToFileTime': 19, 'FileTimeToSystemTime': 20,
    'ShowWindow': 266, 'GetForegroundWindow': 701, 'GetClassNameW': 283, 'GetWindowTextW': 257, 'wsprintfW': 56,
}
SECTIONS = {'.text': 0x60000020, '.data': 0xC0000040}
LAYOUT = f"""
ENTRY(start)
SECTIONS {{
  . = {BASE + PAGE:#x};
  .text : {{ *(.text*) *(.rodata*) *(.glue*) *(.v4_bx) }}
  . = ALIGN({PAGE:#x});
  .data : {{ *(.imports) *(.data*) *(.bss*) *(COMMON) . = ALIGN(4); LONG(0) }}
  /DISCARD/ : {{ *(.comment) *(.ARM.*) *(.note*) }}
}}
"""


def align(value, unit):
    return (value + unit - 1) // unit * unit


def import_source():
    """함수마다 표를 거쳐 뛰는 작은 코드와, 시스템이 채워 줄 주소표를 만든다."""
    lines = ['.syntax unified', '.arm', '.text']
    for name in ORDINALS:
        lines += [f'.global {name}', f'.type {name},%function', f'{name}:', 'ldr ip, =slot_' + name, 'ldr pc, [ip]']
    lines += ['.ltorg', '.section .imports,"aw"', '.global import_table', 'import_table:',
              f'.word names - {BASE}, 0, 0, library - {BASE}, slots - {BASE}', '.space 20', 'names:']
    lines += [f'.word {0x80000000 | number:#x}' for number in ORDINALS.values()] + ['.word 0', 'slots:']
    lines += [f'slot_{name}: .word {0x80000000 | number:#x}' for name, number in ORDINALS.items()]
    return '\n'.join(lines + ['.word 0', 'library: .asciz "COREDLL.dll"', '.balign 4', ''])


def make_pe(elf):
    symbols = {item.name: item['st_value'] - BASE for item in elf.get_section_by_name('.symtab').iter_symbols()}
    parts = [(name, elf.get_section_by_name(name)) for name in SECTIONS]
    parts = [(name, part['sh_addr'] - BASE, part.data()) for name, part in parts]
    head = align(0x80 + 24 + 224 + 40 * len(parts), FILE_UNIT)
    end = align(parts[-1][1] + len(parts[-1][2]), PAGE)
    image = bytearray(head)
    image[:2] = b'MZ'
    struct.pack_into('<I', image, 0x3C, 0x80)
    struct.pack_into('<4sHHIIIHH', image, 0x80, b'PE', 0x1C2, len(parts), 0, 0, 0, 224, 0x103)
    sizes = [align(len(data), FILE_UNIT) for _, _, data in parts]
    struct.pack_into('<HBBIIIIII', image, 0x98, 0x10B, 1, 0, sizes[0], sum(sizes[1:]), 0,
                     symbols['start'], parts[0][1], parts[1][1])
    struct.pack_into('<IIIHHHHHHIIIIHHIIIIII', image, 0x98 + 28, BASE, PAGE, FILE_UNIT, 6, 0, 0, 0, 6, 0, 0,
                     end, head, 0, 9, 0, 0x10000, 0x1000, 0x100000, 0x1000, 0, 16)
    struct.pack_into('<II', image, 0x98 + 96 + 8, symbols['import_table'], 40)
    for index, (name, address, data) in enumerate(parts):
        struct.pack_into('<8sIIIIIIHHI', image, 0x98 + 224 + 40 * index, name.encode(), len(data), address,
                         sizes[index], len(image), 0, 0, 0, 0, SECTIONS[name])
        image += data.ljust(sizes[index], b'\0')
    return image


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('source', type=Path)
    parser.add_argument('target', type=Path)
    parser.add_argument('--gcc', type=Path, default=Path('arm-none-eabi-gcc'))
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as folder:
        work = Path(folder)
        (work / 'imports.s').write_text(import_source(), encoding='utf-8')
        (work / 'layout.ld').write_text(LAYOUT, encoding='utf-8')
        subprocess.run([args.gcc, '-marm', '-march=armv5te', '-mfloat-abi=soft', '-Os', '-ffreestanding',
                        '-fshort-wchar', '-fno-builtin', '-Wall', '-Wextra', '-nostdlib', '-static',
                        '-T', work / 'layout.ld', args.source, work / 'imports.s', '-lgcc',
                        '-o', work / 'app.elf'], check=True)
        with (work / 'app.elf').open('rb') as stream:
            args.target.write_bytes(make_pe(ELFFile(stream)))
    print('완료', args.target, args.target.stat().st_size, '바이트')


if __name__ == '__main__':
    main()
