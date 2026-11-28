#!/usr/bin/env python3
"""Даалгавар 3: mnufs дээрх гадаад ба дотоод хоосон зай.

  python3 tests/frag.py [seed]

1. 0..8 KB хэмжээтэй 100 санамсаргүй файл үүсгэж, санамсаргүй 50-ийг устгана.
2. Data bitmap-ийг шууд уншиж чөлөөт мужуудыг (free runs) олно.
3. Хамгийн урт мужаас том файл бичиж, mnufs-д асуудал үүсэх эсэхийг шалгана.
4. Үлдсэн 50 файлын дотоод хоосон зайг 512 B / 1 KB / 4 KB блокоор тооцно.
Үр дүнг data/frag_*.tsv руу бичнэ.
"""
import os, random, struct, subprocess, sys, tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DATA = os.path.join(ROOT, "data")
BS, DATA_BITMAP, DATA_START, TOTAL = 512, 10, 11, 1024
INODE_TABLE, INODE_SIZE = 2, 32
SEED = int(sys.argv[1]) if len(sys.argv) > 1 else 242270001


def tool(*args, check=True):
    return subprocess.run([os.path.join(ROOT, args[0]), *args[1:]],
                          check=check, capture_output=True, text=True)


def free_runs(img):
    with open(img, "rb") as f:
        f.seek(DATA_BITMAP * BS)
        bm = f.read(BS)
    used = [(bm[b // 8] >> (b % 8)) & 1 for b in range(TOTAL)]
    runs, start = [], None
    for b in range(DATA_START, TOTAL + 1):
        free = b < TOTAL and not used[b]
        if free and start is None:
            start = b
        elif not free and start is not None:
            runs.append((start, b - start))
            start = None
    return runs, used


def file_blocks(img, name):
    """Хавтаснаас name-ийн i-node-ийг олж, блокуудын жагсаалтыг буцаана."""
    with open(img, "rb") as f:
        disk = f.read()
    def inode(n):
        off = INODE_TABLE * BS + n * INODE_SIZE
        t, _, size = struct.unpack_from("<HHI", disk, off)
        direct = struct.unpack_from("<8H", disk, off + 8)
        ind, = struct.unpack_from("<H", disk, off + 24)
        return size, list(direct), ind
    def blocks(n):
        size, direct, ind = inode(n)
        nb = (size + BS - 1) // BS
        bl = [b for b in direct if b][:nb]
        if ind:
            bl += [b for b in struct.unpack_from("<256H", disk, ind * BS) if b]
        return bl[:nb], ind
    root_blocks, _ = blocks(1)
    rsize = inode(1)[0]
    raw = b"".join(disk[b * BS:(b + 1) * BS] for b in root_blocks)[:rsize]
    for o in range(0, rsize, 32):
        inum, = struct.unpack_from("<H", raw, o)
        nm = raw[o + 2:o + 32].split(b"\0")[0].decode()
        if inum and nm == name:
            return blocks(inum)
    raise KeyError(name)


def extents(bl):
    return 1 + sum(1 for a, b in zip(bl, bl[1:]) if b != a + 1) if bl else 0


def waste(size, b):
    return 0 if size == 0 else -(-size // b) * b - size


def main():
    rng = random.Random(SEED)
    os.makedirs(DATA, exist_ok=True)
    tmp = tempfile.mkdtemp()
    img = os.path.join(tmp, "disk.img")
    tool("mkfs", img)

    sizes = {}
    for i in range(100):
        name, sz = f"f{i:03d}", rng.randint(0, 8192)
        host = os.path.join(tmp, "h")
        with open(host, "wb") as f:
            f.write(rng.randbytes(sz))
        tool("fscp", img, host, "/" + name)
        sizes[name] = sz
    runs_full, _ = free_runs(img)

    victims = sorted(rng.sample(sorted(sizes), 50))
    for name in victims:
        tool("fsrm", img, "/" + name)
        del sizes[name]

    runs, used = free_runs(img)
    total_free = sum(n for _, n in runs)
    longest = max(n for _, n in runs)

    # --- Гадаад хоосон зай --------------------------------------------
    with open(os.path.join(DATA, "frag_free_runs.tsv"), "w") as f:
        f.write("start\tlength_blocks\n")
        for s, n in runs:
            f.write(f"{s}\t{n}\n")
    hist = {}
    for _, n in runs:
        k = "1" if n == 1 else "2-4" if n <= 4 else "5-16" if n <= 16 else "17-64" if n <= 64 else ">64"
        hist[k] = hist.get(k, 0) + 1

    # Хамгийн урт мужаас том, гэхдээ нийт чөлөөт зайд багтах файл
    want = min(longest + 40, total_free - 2, 264) * BS - 100
    host = os.path.join(tmp, "big")
    with open(host, "wb") as f:
        f.write(rng.randbytes(want))
    r = tool("fscp", img, host, "/big", check=False)
    ok = r.returncode == 0
    same = ok and subprocess.run(["sh", "-c", f'"{ROOT}/fscat" "{img}" /big | cmp -s - "{host}"']).returncode == 0
    bl, ind = file_blocks(img, "big") if ok else ([], 0)

    # Хэрэв mnufs нь үргэлжилсэн (contiguous) хуваарилалттай байсан бол:
    contiguous_ok = longest >= -(-want // BS)

    with open(os.path.join(DATA, "frag_external.tsv"), "w") as f:
        f.write("metric\tvalue\n")
        f.write(f"seed\t{SEED}\n")
        f.write(f"free_blocks_before_delete\t{sum(n for _, n in runs_full)}\n")
        f.write(f"free_blocks_after_delete\t{total_free}\n")
        f.write(f"free_runs\t{len(runs)}\n")
        f.write(f"longest_run_blocks\t{longest}\n")
        f.write(f"longest_run_bytes\t{longest * BS}\n")
        f.write(f"longest_over_total_pct\t{100 * longest / total_free:.1f}\n")
        f.write(f"avg_run_blocks\t{total_free / len(runs):.2f}\n")
        for k in ["1", "2-4", "5-16", "17-64", ">64"]:
            f.write(f"runs_len_{k}\t{hist.get(k, 0)}\n")
        f.write(f"big_file_bytes\t{want}\n")
        f.write(f"big_file_blocks\t{-(-want // BS)}\n")
        f.write(f"big_fscp_ok\t{ok}\n")
        f.write(f"big_roundtrip_identical\t{same}\n")
        f.write(f"big_extents\t{extents(bl)}\n")
        f.write(f"big_uses_indirect\t{bool(ind)}\n")
        f.write(f"would_fit_contiguous\t{contiguous_ok}\n")

    # --- Дотоод хоосон зай ---------------------------------------------
    total = sum(sizes.values())
    with open(os.path.join(DATA, "frag_internal.tsv"), "w") as f:
        f.write("block_size\tfiles\tdata_bytes\tallocated_bytes\twasted_bytes\twasted_pct\tavg_waste_per_file\n")
        for b in (512, 1024, 4096):
            w = sum(waste(s, b) for s in sizes.values())
            alloc = total + w
            f.write(f"{b}\t{len(sizes)}\t{total}\t{alloc}\t{w}\t{100 * w / alloc:.2f}\t{w / len(sizes):.1f}\n")
    with open(os.path.join(DATA, "frag_files.tsv"), "w") as f:
        f.write("name\tsize\twaste_512\twaste_1024\twaste_4096\n")
        for n, s in sorted(sizes.items()):
            f.write(f"{n}\t{s}\t{waste(s, 512)}\t{waste(s, 1024)}\t{waste(s, 4096)}\n")

    # Чөлөөт блокийн зураглал (#=ашиглагдаж буй, .=чөлөөт), 64 блок/мөр
    with open(os.path.join(DATA, "frag_map.txt"), "w") as f:
        for row in range(DATA_START, TOTAL, 64):
            f.write(f"{row:4d} " + "".join("#" if used[b] else "." for b in range(row, min(row + 64, TOTAL))) + "\n")

    for fn in ("frag_external.tsv", "frag_internal.tsv", "frag_map.txt"):
        print(f"== {fn}")
        print(open(os.path.join(DATA, fn)).read())


if __name__ == "__main__":
    main()
