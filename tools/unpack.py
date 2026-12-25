"""순정 펌웨어를 검사하고 푼다. 원본은 읽기만 한다.

사용: python unpack.py <원본 폴더> <모델: GD13MY> <풀 폴더>
"""
import hashlib
import json
import re
import struct
import sys
import zlib
from pathlib import Path

WIDE = re.compile(rb"(?:[\x20-\x7e]\0){1,160}\0\0")


def crc32(path):
    value = 0
    with path.open("rb") as f:
        while block := f.read(4 << 20):
            value = zlib.crc32(block, value)
    return value


def check_ver(src):
    """.ver에 적힌 크기 · CRC32를 실제 파일과 비교해 틀린 파일 목록을 돌려준다."""
    ver = next(src.glob("*.ver"))
    lines = ver.read_text(encoding="ascii").splitlines()
    print("버전:", lines[0].split("|")[2])
    bad = []
    for line in lines[1:]:
        folder, name, _, crc, size, _ = line.split("|")
        path = src.joinpath(*folder.split("\\")[1:], name)
        if not path.exists() or path.stat().st_size != int(size) or crc32(path) != int(crc) & 0xFFFFFFFF:
            bad.append(str(path))
    print(f"검사한 파일 {len(lines) - 1}개, 틀린 파일 {len(bad)}개")
    return bad


def entry_before(header, pos):
    """조각 설명 바로 앞에 있는 파일 이름 · 크기 · 조각 수를 찾는다."""
    for m in WIDE.finditer(header, max(0x128, pos - 328), pos):
        start = m.start()
        if start < 8 or start % 4:
            continue
        tag = header[start - 4:start]
        if tag[0] and tag[1:3] == b"\0\0" and start + 2 * tag[3] == pos:
            return m.group()[:-2].decode("utf-16le"), struct.unpack_from("<I", header, start - 8)[0], tag[0]
    raise ValueError(f"파일 이름을 못 찾음: {pos:#x}")


def members(header, payload):
    if not header.startswith(b"HACO STDAVN UPGRADE IMAGE\0"):
        raise ValueError("모르는 헤더")
    if hashlib.md5(header[0x38:]).digest() != header[0x28:0x38]:
        raise ValueError("헤더 MD5가 다름")
    offset, left, chunks = 0, 0, []
    while offset < len(payload):
        d = zlib.decompressobj()
        data = d.decompress(payload[offset:])
        if not d.eof:
            raise ValueError(f"덜 풀린 조각: {offset:#x}")
        packed = len(payload) - offset - len(d.unused_data)
        key = hashlib.md5(data).digest() + struct.pack("<4I", 0, offset, len(data), packed)
        pos = header.find(key, 0x128)
        if pos < 0:
            raise ValueError(f"MD5가 헤더와 안 맞는 조각: {offset:#x}")
        if left == 0:
            name, size, left = entry_before(header, pos)
        chunks.append(data)
        left -= 1
        if left == 0:
            whole = b"".join(chunks)
            if len(whole) != size:
                raise ValueError(f"크기가 다름: {name}")
            yield name, whole
            chunks = []
        offset += packed


def main():
    src, model, out = Path(sys.argv[1]), sys.argv[2], Path(sys.argv[3])
    if check_ver(src):
        raise SystemExit("원본이 손상됨. 다시 받아야 함")
    exe_ok = hashlib.md5((src / "install.exe").read_bytes()).digest() == (src / "install.md5").read_bytes()
    print("install.exe MD5 일치:", exe_ok)
    listing = []
    for kind in ("APP", "BSP", "MICOM"):
        header = (src / model / f"{kind}.hdr").read_bytes()
        payload = (src / model / f"{kind}.spd.000").read_bytes()
        count = 0
        for name, data in members(header, payload):
            parts = [p for p in re.split(r"[\\/]", name) if p not in ("", ".", "..")]
            path = out.joinpath(kind, *[re.sub(r'[:*?"<>|]', "_", p) for p in parts])
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(data)
            listing.append({"kind": kind, "name": name, "bytes": len(data), "magic": data[:8].hex()})
            count += 1
        print(f"{kind}: {count}개")
    (out / "목록.json").write_text(json.dumps(listing, ensure_ascii=False, indent=1), encoding="utf-8")


if __name__ == "__main__":
    main()
