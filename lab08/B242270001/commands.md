# Лаб 8 — ажиллуулах дараалал

Бүх командыг **WSL** дээр `lab08/B242270001/` хавтаснаас ажиллуулна.

```bash
cd "/mnt/c/Users/Lenovo/Documents (Local)/Software Engineering/Subjects/F.CSM302 Үйлдлийн систем/Laboratory/f.csm302-2627a-lab/lab08/B242270001"
```

## 0. Генератор (`../gen/gen.c`)

`make gen` нь багшийн `lab08/gen/gen.c`-г ашиглана. Таны branch дээр `lab08/gen/`
байхгүй бол upstream-ээс авна (эсвэл `GENDIR=<зам>` өгнө):

```bash
git show upstream/main:lab08/gen/gen.c > /tmp/gen.c   # repo root-оос
make gen SEED=B242270001 GENDIR=/tmp                  # GENDIR-ыг бүх make командад өгнө
```

## 1. Хөрвүүлэх

```bash
make clean
make                          # -> ./accessctl
```

## 2. Даалгавар 2 — accessctl

```bash
make gen SEED=B242270001      # policy.tsv
./accessctl -m acl -f policy.tsv
> check alice file12 write    # GRANTED
> grant alice file2 read      # OK
> list alice                  # file2:r file12:w
> revoke-all dave             # OK (4 objects)
> quit
./accessctl -m cap -f policy.tsv   # ижил хариу

make task2                    # acl ба cap горимын лог -> logs/task2_*.log
```

Гаралт: `logs/task2_example_*.log`, `logs/task2_demo_*.log`.

## 3. Даалгавар 3 — хэмжилт, зураг

```bash
make bench                    # N=100,500,1000,2000,5000 -> data/bench.tsv, logs/task3_bench.log
make plot                     # -> docs/revoke_all.png (matplotlib хэрэгтэй)
```

WSL-д matplotlib байхгүй бол Windows PowerShell-ээс:

```powershell
python tests/plot.py data/bench.tsv docs/revoke_all.png
```

## 4. Даалгавар 1 — эрх, ACL, umask, mount, хэрэглэгч

```bash
bash tests/task1.sh perm      # chmod, getfacl/setfacl, setuid  -> logs/task1_perm.log
bash tests/task1.sh umask     # umask 022/077/002              -> logs/task1_umask.log, .tsv
bash tests/task1.sh mount     # sudo: ro/noexec/nosuid          -> logs/task1_mount.log
bash tests/task1.sh user      # sudo: adduser test, хандалт     -> logs/task1_user.log
make task1                    # дээрх 4-ийг дараалан
```

Лаб 7-ын `~/lab07_task1/disk.img`-г `~/mnt` дээр mount хийнэ.

Гараар:

```bash
sudo mount -o loop ~/lab07_task1/disk.img ~/mnt
sudo mount -o remount,noexec ~/mnt && ~/mnt/hello          # Permission denied
sudo mount -o remount,exec,nosuid ~/mnt && ~/mnt/showid_root  # euid=1000
sudo mount -o remount,ro ~/mnt && touch ~/mnt/x            # Read-only file system
sudo umount ~/mnt
```

`test` хэрэглэгчийг дараа нь устгах бол:

```bash
sudo deluser --remove-home test
```