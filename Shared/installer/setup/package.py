#!/usr/bin/env python3
"""Portland RP: packs the installer and takes one apart. Works on Linux too (GitHub), same format as Payload.cpp.

  package.py extract <installer.exe> <folder> [map]     all files, or only the map and the cars
  package.py pack <Setup.exe> <output.exe> <folder>...  all files of the folders, one over another
"""
import lzma, os, re, struct, sys, zlib
from concurrent.futures import ProcessPoolExecutor

BLOCK = 16 * 1024 * 1024
FOOTER, ENTRY = struct.Struct('<QQII8s'), struct.Struct('<QIII')
MAGIC = b'PRPSETU1'
MAP = re.compile(r'(map\\.+|game\\models\\portland\\lc\.img|mta\\cgui\\images\\liberty\.png)$', re.I)


def read_index(exe):
    with open(exe, 'rb') as f:
        size = f.seek(0, 2)
        f.seek(size - FOOTER.size)
        start, index, length, crc, magic = FOOTER.unpack(f.read())
        if magic != MAGIC or index + length + FOOTER.size != size:
            sys.exit('Not a complete Portland RP installer: ' + exe)
        f.seek(index)
        data = f.read(length)
    if zlib.crc32(data) != crc:
        sys.exit('Damaged installer: ' + exe)
    count, blocks = struct.unpack_from('<II', data)
    p, files = 8, []
    for _ in range(count):
        size, n = struct.unpack_from('<QH', data, p)
        path = data[p + 10:p + 10 + n * 2].decode('utf-16-le')
        if '..' in path or ':' in path or path[:1] in ('\\', '/', ''):
            sys.exit('Bad path: ' + path)
        files.append((path, size))
        p += 10 + n * 2
    return files, [ENTRY.unpack_from(data, p + i * ENTRY.size) for i in range(blocks)]


def unpack(job):
    exe, (offset, packed, size, crc) = job
    with open(exe, 'rb') as f:
        f.seek(offset)
        data = f.read(packed)
    if packed != size:
        # Same head as an .lzma file: 5 bytes of settings + the size
        data = lzma.decompress(data[:5] + struct.pack('<Q', size) + data[5:], lzma.FORMAT_ALONE)
    if len(data) != size or zlib.crc32(data) != crc:
        raise SystemExit('Damaged block')
    return data


def extract(exe, target, only_map):
    files, blocks = read_index(exe)
    wanted, pos = [], 0
    for path, size in files:
        if not only_map or MAP.match(path):
            wanted.append((path, pos, size))
        pos += size
    if not wanted:
        sys.exit('No map in ' + exe)
    out = []
    for path, start, size in wanted:
        full = os.path.join(target, path.replace('\\', os.sep))
        os.makedirs(os.path.dirname(full) or '.', exist_ok=True)
        with open(full, 'wb') as f:
            f.truncate(size)
        out.append((full, start, size))
    need = [i for i in range(len(blocks)) if any(s < (i + 1) * BLOCK and s + n > i * BLOCK for _, s, n in out)]
    with ProcessPoolExecutor() as pool:
        for a in range(0, len(need), 8):
            part = need[a:a + 8]
            for i, data in zip(part, pool.map(unpack, [(exe, blocks[i]) for i in part])):
                base = i * BLOCK
                for full, start, size in out:
                    lo, hi = max(start, base), min(start + size, base + len(data))
                    if lo < hi:
                        with open(full, 'r+b') as f:
                            f.seek(lo - start)
                            f.write(data[lo - base:hi - base])
    print(f'{len(out)} files, {sum(s for _, _, s in out) / 1048576:.0f} MB')


def pack_block(parts):
    data = b''
    for full, start, size in parts:
        with open(full, 'rb') as f:
            f.seek(start)
            data += f.read(size)
    c = lzma.compress(data, lzma.FORMAT_ALONE, filters=[{'id': lzma.FILTER_LZMA1, 'preset': 6, 'dict_size': BLOCK}])
    c = c[:5] + c[13:]
    return (c if len(c) < len(data) else data), len(data), zlib.crc32(data)


def pack(stub, output, folders):
    files = {}
    for folder in folders:
        for root, _, names in os.walk(folder):
            for name in names:
                full = os.path.join(root, name)
                path = os.path.relpath(full, folder).replace(os.sep, '\\')
                files[path.lower()] = (path, full, os.path.getsize(full))
    files = [files[k] for k in sorted(files)]
    jobs, room = [[]], BLOCK
    for _, full, size in files:
        done = 0
        while done < size:
            n = min(room, size - done)
            jobs[-1].append((full, done, n))
            done, room = done + n, room - n
            if not room:
                jobs.append([])
                room = BLOCK
    jobs = [j for j in jobs if j]
    blocks = []
    with open(output, 'wb') as f, ProcessPoolExecutor() as pool:
        with open(stub, 'rb') as s:
            start = f.write(s.read())
        for a in range(0, len(jobs), 8):
            for data, size, crc in pool.map(pack_block, jobs[a:a + 8]):
                blocks.append((f.tell(), len(data), size, crc))
                f.write(data)
        index = struct.pack('<II', len(files), len(blocks))
        for path, _, size in files:
            name = path.encode('utf-16-le')
            index += struct.pack('<QH', size, len(name) // 2) + name
        index += b''.join(ENTRY.pack(*b) for b in blocks)
        at = f.tell()
        f.write(index + FOOTER.pack(start, at, len(index), zlib.crc32(index), MAGIC))
    print(f'{len(files)} files, installer {os.path.getsize(output) / 1048576:.0f} MB')


if __name__ == '__main__':
    a = sys.argv[1:]
    if len(a) >= 3 and a[0] == 'extract':
        extract(a[1], a[2], a[3:] == ['map'])
    elif len(a) >= 4 and a[0] == 'pack':
        pack(a[1], a[2], a[3:])
    else:
        sys.exit(__doc__)
