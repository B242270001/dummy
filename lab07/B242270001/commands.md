# Лаб 7 — ажиллуулах дараалал

Бүх командыг **WSL** дээр `lab07/B242270001/` хавтаснаас ажиллуулна.

```bash
cd "/mnt/c/Users/Lenovo/Documents (Local)/Software Engineering/Subjects/F.CSM302 Үйлдлийн систем/Laboratory/f.csm302-2627a-lab/lab07/B242270001"
```

## 1. Хөрвүүлэх

```bash
make clean
make              # mkfs fsls fscp fscat fsrm fsstat
```

## 2. Даалгавар 2 — mnufs шалгах

```bash
make test         # ../tests/test_mnufs.sh -> "Нийт: 25 OK, 0 FAIL"
```

Гараар (100 KB файл, diff, fsstat):

```bash
make clean && make
./mkfs disk.img
./fsstat disk.img                     # 1013 free, 126 i-node free
head -c 102400 /dev/urandom > big.bin
./fscp disk.img big.bin /big
./fsls disk.img /                     # big   102400
./fscat disk.img /big > out.bin
diff big.bin out.bin && echo SAME     # SAME
./fsstat disk.img                     # 811 free, 125 i-node free
./fsrm disk.img /big
./fsstat disk.img                     # 1012 free, 126 i-node free (хавтас 1 блок)
head -c 524288 /dev/urandom > bad.img
./fsls bad.img /                      # mnufs файл систем биш (magic ...)
rm -f disk.img bad.img big.bin out.bin
```

## 3. Даалгавар 1 — loopback ext4 (sudo нууц үг асууна)

```bash
make task1        # dd -> mkfs.ext4 -> sudo mount -o loop -> mount/df -T//proc/mounts -> umount -> dumpe2fs -h
                  # гаралт: data/task1_*.txt, data/task1_summary.tsv
```

Гараар хийх бол:

```bash
cd ~
dd if=/dev/zero of=disk.img bs=1M count=256
mkfs.ext4 disk.img
mkdir -p ~/mnt
sudo mount -o loop disk.img ~/mnt # Холбох
mount | grep ~/mnt # Шалгах
df -T ~/mnt # Багтаамж ба төрлийг харах
grep ~/mnt /proc/mounts # Kernel-ийн бодит хүснэгтээс харах
sudo umount ~/mnt # Салгах
dumpe2fs -h disk.img

rm -f ~/disk.img
rmdir ~/mnt
rm -rf ~/mnt
```

## 4. Даалгавар 3 — хоосон зай

```bash
make frag         # python3 tests/frag.py 242270001
                  # гаралт: data/frag_external.tsv, frag_internal.tsv, frag_free_runs.tsv, frag_files.tsv, frag_map.txt
```

## 5. Цэвэрлэх

```bash
make clean        # бинар, *.o, disk.img устгана
```

## 6. SuperBlock - Magic number

```
xxd -l 4 disk.img
```