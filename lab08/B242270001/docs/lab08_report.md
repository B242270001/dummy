# Лаб 8 — Хандалтын хяналт (Access control)

Оюутны код: **B242270001**
Орчин: Linux (Ubuntu, x86_64), gcc, acl (getfacl/setfacl), Python 3 + matplotlib

## Бүтэц

```
B242270001/
├── Makefile              # all, gen, task1, task2, bench, plot, clean
├── src/                  # accessctl программ
│   ├── store.h           #   нийтлэг интерфейс (store_ops)
│   ├── acl.c             #   Access Control List хэрэгжүүлэлт
│   ├── cap.c             #   Capability List хэрэгжүүлэлт
│   └── main.c            #   нэр->ID hash, policy уншигч, командууд, bench
├── tests/
│   ├── task1.sh          # Даалгавар 1 (perm / umask / mount / user)
│   ├── task2.sh          # Даалгавар 2 туршилт (acl ба cap горимын лог)
│   ├── bench.sh          # Даалгавар 3 хэмжилт
│   └── plot.py           # Даалгавар 3 зураг
├── logs/                 # туршилтын бүх тэмдэглэл (task1_*.log, task2_*.log, task3_bench.log)
├── data/bench.tsv        # хэмжилтийн үр дүн
└── docs/
    ├── lab08_report.md
    └── revoke_all.png
```

```bash
make                         # ./accessctl
make gen SEED=B242270001     # policy.tsv
make task1                   # Даалгавар 1 (mount, user хэсэгт sudo)
make task2                   # Даалгавар 2 -> logs/task2_*.log
make bench && make plot      # Даалгавар 3 -> data/bench.tsv, docs/revoke_all.png
```

---

## Даалгавар 1 — Linux-ийн файлын эрх

### 1.1 chmod, getfacl/setfacl, setuid

Бүрэн гаралт: [`logs/task1_perm.log`](../logs/task1_perm.log). Туршилтыг гэрийн хавтас дахь
`~/lab08_task1` (ext4) дээр хийсэн.

**chmod**

| Команд | Үр дүн (`stat -c "%A %a"`) | Ажиглалт |
|---|---|---|
| `chmod 640 f.txt` | `-rw-r----- 640` | тоон (octal) хэлбэр: u=6(rw) g=4(r) o=0 |
| `chmod u+x,g-r,o+w f.txt` | `-rwx----w- 702` | тэмдэгтэн хэлбэр: зөвхөн заасан битийг өөрчилнө |
| `chmod a=r f.txt` → `echo more >> f.txt` | `-r--r--r-- 444`, `Permission denied` | эзэмшигч ч w эрхгүй бол бичиж чадахгүй |
| `chmod 000 f.txt` → `cat f.txt` | `Permission denied` | эзэмшигч ч гэсэн r эрхгүй |
| хавтас `chmod u-x d` | `ls d` ажиллана, `cat d/x` → denied | хавтасны **r** = нэрсийг жагсаах |
| хавтас `chmod u-r,u+x d` | `ls d` → denied | хавтасны **x** = дотор нь нэвтрэх (path traverse) |

**getfacl / setfacl** — POSIX ACL нь owner/group/other-оос гадна нэрлэсэн хэрэглэгч, бүлэгт эрх өгнө.

```
$ setfacl -m u:nobody:r f.txt; getfacl f.txt; ls -l f.txt
user::rw-
user:nobody:r--
group::---
mask::r--
other::---
-rw-r-----+ 1 tuguldur tuguldur 7 Nov 19 21:51 f.txt     <- "+" = нэмэлт ACL байна
```

* `ls -l`-ийн бүлгийн хэсэг ACL-тэй үед **mask**-ыг харуулдаг (`r--`).
* `setfacl -m g:users:rw` хийгээд `chmod g-w` хийхэд mask `r--` болж, `group:users:rw- #effective:r--` — нэрлэсэн ACL оруулгын бодит эрх нь mask-аар хязгаарлагдана.
* `setfacl -x u:nobody` нэг оруулгыг, `setfacl -b` бүх ACL-ийг устгана (`+` алга болно).
* Хавтасны **default ACL** (`setfacl -d -m u:nobody:rx shared`) шинэ файлд өвлөгдөнө: `shared/new.txt` дээр `user:nobody:r-x #effective:r--` (файл үүсгэх үед x өгөгддөггүй тул mask r--).

**setuid (chmod u+s)**

```
$ chmod u+s showid; ls -l showid
-rwsr-xr-x 1 tuguldur tuguldur 16040 Nov 19 21:51 showid      (4755)
$ touch noexec_file; chmod u+s noexec_file; ls -l noexec_file
-rwSr--r-- 1 tuguldur tuguldur 0 ...                         <- x байхгүй үед том "S"
$ ls -l /usr/bin/passwd
-rwsr-xr-x 1 root root 93640 Feb  3  2026 /usr/bin/passwd
$ ls -l /etc/shadow
-rw-r----- 1 root shadow 800 Sep  1 16:39 /etc/shadow
```

**`/usr/bin/passwd`-ийн `s` юуг илэрхийлэх вэ?** Эзэмшигчийн x байрлал дахь `s` нь
**setuid бит + execute** эрх (octal `4755`). Ийм программыг хэн ч ажиллуулсан процессын
**effective UID** нь файл эзэмшигчийнх (root) болно, real UID нь ажиллуулсан хэрэглэгчийнх
хэвээр. Хэрэгцээ: нууц үгийн hash хадгалдаг `/etc/shadow` нь зөвхөн root бичих эрхтэй (`640 root:shadow`).
Энгийн хэрэглэгч өөрийн нууц үгийг солихын тулд passwd түр хугацаанд root эрхээр бичих
шаардлагатай; passwd өөрөө real UID-г шалгаж, зөвхөн тухайн хэрэглэгчийн мөрийг өөрчилнө.
Системийн бусад setuid программ: `su`, `sudo`, `mount`, `umount`, `chsh`, `chfn`, `gpasswd`.
Өөрийн `showid`-д setuid тавихад эзэмшигч нь би учраас `ruid=1000 euid=1000` (өөрчлөлтгүй);
root эзэмшилтэй setuid программыг ажиллуулахад `ruid=1000 euid=0` болсныг 1.2-т харуулсан. setuid программ дахь алдаа
root эрх булаах боломж олгодог тул ийм программыг цөөн, жижиг байлгадаг.

Бусад тусгай бит: `chmod g+s shared` → `drwxr-sr-x` (setgid хавтас: шинэ файл хавтасны бүлгийг өвлөнө),
`/tmp` → `drwxrwxrwt` (sticky: зөвхөн эзэмшигч өөрийн файлыг устгана).

### 1.2 ro / noexec / nosuid remount

Бүрэн гаралт: [`logs/task1_mount.log`](../logs/task1_mount.log). Лаб 7-д үүсгэсэн
`~/lab07_task1/disk.img` (ext4)-г `sudo mount -o loop ... ~/mnt` хийж, дотор нь 4 файл байрлуулсан:
хөрвүүлсэн программ `hello`, shell скрипт `hello.sh`, root эзэмшилтэй setuid программ
`showid_root` (`-rwsr-xr-x root`, ruid/euid хэвлэнэ), өгөгдлийн файл `data.txt`. Дараа нь
`sudo mount -o remount,<option> ~/mnt`-ээр тохиргоо тус бүрийг туршсан.

| Тохиргоо (`findmnt -no OPTIONS`) | `./hello` | `./hello.sh` | `./showid_root` | `cat data.txt` | бичих (`touch`, `>>`, `rm`) |
|---|---|---|---|---|---|
| анхдагч `rw,relatime` | ажиллана | ажиллана | `ruid=1000 euid=0` | OK | OK |
| `rw,noexec` | **Permission denied** (exit 126) | **Permission denied** | — | OK | OK |
| `rw,nosuid` | ажиллана | — | **`ruid=1000 euid=1000`** | OK | OK |
| `ro` | ажиллана | — | — | OK | **Read-only file system** (root ч гэсэн) |

**noexec дээр хөрвүүлсэн программ ажиллах уу? — Үгүй.** `execve()` нь файлын `x` бит
(`-rwxr-xr-x`) байсан ч mount-ийн `MNT_NOEXEC` тугийг шалгаад `EACCES` буцаадаг:

```
$ ~/mnt/hello
/home/tuguldur/mnt/hello: Permission denied              [exit 126]
$ /lib64/ld-linux-x86-64.so.2 ~/mnt/hello                 # loader-ээр тойрох оролдлого
error while loading shared libraries: ... failed to map segment from shared object
$ sh ~/mnt/hello.sh                                       # харин интерпретатороор уншуулбал
hello from script
```

* Динамик loader-ээр шууд ачаалах оролдлого ч бүтэлгүйтсэн — орчин үеийн цөм noexec файлыг
  `mmap(PROT_EXEC)` хийхийг хориглодог.
* Гэхдээ `sh script.sh`, `python3 x.py` хэлбэрээр интерпретаторт **өгөгдөл** болгон уншуулбал
  ажиллана (интерпретатор нь өөр, exec зөвшөөрөгдсөн файл систем дээр байна). Иймд noexec нь
  бүрэн хамгаалалт биш, харин `/tmp`, USB, хэрэглэгчийн upload хавтсанд хортой binary шууд
  ажиллуулахаас сэргийлэх нэмэлт давхарга.

**nosuid:** `showid_root`-д `s` бит хэвээр (`ls -l` → `-rwsr-xr-x root`) ч ажиллуулахад
`euid=1000` — цөм setuid/setgid битийг үл тоосон. Анхдагч үед `euid=0` (root) байсан. Гадны
диск/зураг дээрх хэн нэгний тавьсан setuid-root программаар root эрх авахаас хамгаална.
Энэ системийн `/tmp` өөрөө `tmpfs rw,nosuid,nodev` mount-тэй тул 1.4-т `/tmp` доторх setuid программ
мөн адил нөлөөгүй байсан.

**ro:** Унших, ажиллуулах хэвийн. Харин бичих, шинэ файл, устгах бүгд `Read-only file system`
(`EROFS`) — **root (`sudo touch`) ч бичиж чадаагүй**, учир нь энэ нь файлын эрх биш, VFS
түвшний хязгаарлалт. Эцэст нь `remount,rw,exec,suid` хийж сэргээгээд `umount` хийсэн.

### 1.3 umask

Гаралт: [`logs/task1_umask.log`](../logs/task1_umask.log), [`logs/task1_umask.tsv`](../logs/task1_umask.tsv)

| umask | шинэ файл (`touch`) | шинэ хавтас (`mkdir`) |
|:---:|:---:|:---:|
| 022 | 644 `-rw-r--r--` | 755 `drwxr-xr-x` |
| 077 | 600 `-rw-------` | 700 `drwx------` |
| 002 | 664 `-rw-rw-r--` | 775 `drwxrwxr-x` |

Эцсийн эрх = `суурь эрх & ~umask`. Файлын суурь эрх нь **666**, хавтасных **777** учраас ялгаатай:

* Энгийн файлыг үүсгэхэд (`open(..., O_CREAT, 0666)`) **x эрх өгдөггүй** — ихэнх файл программ биш,
  санамсаргүй ажиллуулагдахаас сэргийлнэ. Ажиллуулах файлд x-ийг хөрвүүлэгч/хэрэглэгч тусгайлан тавина.
* Хавтасны **x** эрх нь "дотор нь нэвтрэх" гэсэн утгатай, түүнгүйгээр `cd`, доторх файлд хандах боломжгүй
  тул `mkdir` нь 0777-оор үүсгэдэг.

umask 022 — бусад хэрэглэгч уншиж болно, бичиж болохгүй (анхдагч); 077 — зөвхөн өөрөө (нууц өгөгдөл);
002 — бүлгийн гишүүд хамтран засна (хэрэглэгч бүр өөрийн нэртэй бүлэгтэй User Private Group схемд тохиромжтой).

### 1.4 Хоёр дахь хэрэглэгч (test)

Бүрэн гаралт: [`logs/task1_user.log`](../logs/task1_user.log).
`sudo adduser --disabled-password --gecos '' test` → `uid=1001(test) gid=1001(test) groups=1001(test),100(users)`.
Би (`tuguldur`, uid 1000) өөр эрхтэй 4 файл үүсгээд `sudo -u test ...`-ээр хандсан:

```
-rw-r-----+ tuguldur tuguldur acl.txt      (600 + setfacl -m u:test:r)
-rw-r-----  tuguldur tuguldur group.txt    (640)
-rw-------  tuguldur tuguldur private.txt  (600)
-rw-r--r--  tuguldur tuguldur public.txt   (644)
drwxr-x---  tuguldur tuguldur /home/tuguldur   (750)
```

| test хэрэглэгчийн үйлдэл | (a) `~/lab08_task1/files/` | (b) `/tmp/lab08_share/` (755) | Шалтгаан |
|---|---|---|---|
| `cat private.txt` (600) | Permission denied | Permission denied | other-д r байхгүй |
| `cat group.txt` (640) | Permission denied | Permission denied | test нь `tuguldur` бүлэгт байхгүй → other |
| `cat public.txt` (644) | Permission denied | **public** | other: r |
| `cat acl.txt` (600 + ACL) | Permission denied | **acl** | `user:test:r--` ACL оруулга |
| `ls /home/tuguldur` | Permission denied | — | гэрийн хавтас 750 |
| `echo >> public.txt` | — | Permission denied | other-д w байхгүй |
| `rm public.txt` | — | Permission denied | хавтаст w байхгүй (устгах эрх хавтаснаас хамаарна) |
| `touch new_by_test.txt` | — | Permission denied | хавтаст w байхгүй |
| `chmod o+w public.txt` дараа `echo >>` | — | **амжилттай** | other: rw |

Ажиглалт:

* **(a)** Гэрийн хавтас `750` тул test хэрэглэгч `/home/tuguldur` дотор **x (нэвтрэх)** эрхгүй.
  Иймд файл өөрөө 644 эсвэл ACL-тэй байсан ч зам дагуух хавтсаар дамжиж чадахгүй — **бүх**
  хандалт хориглогдсон. Ubuntu 21.04-өөс хойш гэрийн хавтас анхдагчаар 750 болсон нь үүнтэй холбоотой.
* **(b)** Файлуудыг нийтийн `755` хавтсанд хуулахад эрх нь яг файлын битээр шийдэгдсэн: owner/group/other
  дарааллаар зөвхөн **нэг** ангиллыг шалгана (test нь owner, group биш → other).
  `acl.txt` нь other-д эрхгүй (600) ч нэрлэсэн ACL оруулгаар test унших боломжтой болсон —
  9 битээр илэрхийлж чадахгүй "яг энэ нэг хэрэглэгчид" эрхийг ACL өгдөг.
* Файл устгах нь файлын биш **хавтасны** w эрхээр шийдэгддэг.
* setuid туршилт: `/tmp/lab08_share/showid` (`-rwsr-xr-x tuguldur`)-ийг test ажиллуулахад
  `ruid=1001 euid=1001` — хүлээгдэж буй `euid=1000` гараагүй. Шалгахад
  `findmnt /tmp` → `tmpfs rw,nosuid,nodev` — `/tmp` **nosuid**-тай mount хийгдсэн тул
  setuid бит үл тоогдсон (1.2-ын nosuid үр дүнтэй ижил). setuid ажиллах үед `euid` нь файл
  эзэмшигчийнх болдгийг 1.2-т (`showid_root` → `euid=0`) харуулсан.

---

## Даалгавар 2 — accessctl

### Ашиглах

```bash
make gen SEED=B242270001
./accessctl -m acl -f policy.tsv        # эсвэл -m cap
```

| Команд | Хариу |
|---|---|
| `check <s> <o> read\|write` | `GRANTED` / `DENIED` (мэдэгдэхгүй нэр → `DENIED`) |
| `grant <s> <o> read\|write\|rw` | `OK` (шинэ субъект/объект бол үүсгэнэ) |
| `revoke <s> <o> read\|write\|rw` | `OK` (эрх бүрэн хасагдвал элемент устна) |
| `revoke-all <s>` | `OK (k objects)` |
| `list <s>` | `file2:r file12:w` (объектын нэрээр байгалийн эрэмбээр) эсвэл `(none)` |
| `bench check\|list\|revoke-all [reps]` | Даалгавар 3-ын хэмжилт |

stdin терминал бол `> ` prompt гаргана; файл/pipe-ээр команд өгвөл `> <команд> -> <хариу>`
хэлбэрээр хэвлэдэг тул log шууд гарна.

### Дизайн

```
            main.c:  нэр --(hash table)--> ID      (хоёр горимд ижил)
                         |
              store_ops (get, grant, revoke, revoke_all, list)
                 /                                  \
  acl.c:  col[o] -> {subj,rights} -> ...     cap.c:  row[s] -> {obj,rights} -> ...
          (багана бүр = объектын жагсаалт)           (мөр бүр = субъектийн жагсаалт)
```

* Хоёр горим нь **ижил интерфейс** (`struct store_ops`)-ийг хэрэгжүүлдэг; `main.c` команд
  тайлбарлах, нэрийг ID болгох, хариу хэвлэх бүх ажлыг нэг кодоор хийдэг тул гаралт нь
  зөвхөн дотоод бүтцээс хамаарахгүй.
* Эрх нь 2 бит (`R_READ=1`, `R_WRITE=2`). Хоосон нүд санах ой эзлэхгүй (sparse).
* `list` нь буцаасан хосуудыг объектын нэрээр (`file2 < file10`) эрэмбэлдэг тул ACL (объектын
  ID дарааллаар гүйдэг) ба cap (оруулсан дарааллаар) ижил гаралт өгнө.

### Туршилт — [`logs/`](../logs)

`make task2` (`tests/task2.sh`) ижил командуудыг `-m acl` ба `-m cap` горимоор ажиллуулж
`logs/task2_*_acl.log`, `logs/task2_*_cap.log`-д хадгалаад хооронд нь харьцуулна:

```
example: acl ба cap ижил хариу өгсөн (16 команд)
demo: acl ба cap ижил хариу өгсөн (16 команд)
```

Даалгаврын жишээ матриц (alice/bob) дээр (`logs/task2_example_acl.log`):

```
> check alice file1 write -> GRANTED
> check bob file1 write -> DENIED
> grant alice file2 read -> OK
> revoke bob file3 write -> OK
> list bob -> file1:r file2:r file3:r
> revoke-all bob -> OK (3 objects)
> list alice -> file1:rw file2:r
> list bob -> (none)
```

Өөрийн policy дээрх жишээ (`logs/task2_demo_acl.log`, `cap` нь ижил):

```
> list alice -> file12:w
> check alice file12 write -> GRANTED
> check alice file12 read -> DENIED
> check bob file1 write -> DENIED
> grant alice file2 read -> OK
> list alice -> file2:r file12:w
> list dave -> file6:r file8:w file11:rw file12:w
> revoke dave file11 write -> OK
> check dave file11 write -> DENIED
> check dave file11 read -> GRANTED
> revoke-all dave -> OK (4 objects)
> list dave -> (none)
> revoke-all judy -> OK (4 objects)
> check judy file14 read -> DENIED
```

---

## Даалгавар 3 — Шинжилгээ

### 3.1 Хугацааны үнэлгээ

Тэмдэглэгээ: n — субъект, m — объект, E — хоосон биш нүдний тоо (E ≤ n·m),
L_o — объект o-ийн ACL-ийн урт (≤ n), K_s — субъект s-ийн capability жагсаалтын урт (≤ m).
Нэрийг ID болгох hash хайлт хоёуланд дунджаар O(1).

**Сонгосон өгөгдлийн бүтэц.** Хоёуланд нь **ID-аар индекслэсэн динамик массив + дан холбоост жагсаалт**:
ACL-д `col[o]` нь объектын (субъект, эрх) жагсаалт, capability-д `row[s]` нь субъектийн
(объект, эрх) жагсаалт. Массив нь толгой жагсаалтыг O(1)-д олгоно, холбоост жагсаалт нь хоосон
нүдийг хадгалахгүй, элемент нэмэх (толгойд) ба устгахад (`**pp` заагчаар) шилжүүлэг хийхгүй.
Жагсаалт эрэмбэгүй тул нэг нүдийг олохын тулд шугаман хайна.

| Үйлдэл | ACL | Capability | Тайлбар |
|---|---|---|---|
| `check s o r` | **O(L_o)** ≤ O(n) | **O(K_s)** ≤ O(m) | нэг багана / нэг мөрийн жагсаалтыг гүйнэ |
| `revoke-all s` | **O(m + E)**, хамгийн муу O(n·m) | **O(K_s)** ≤ O(m) | ACL: s аль объектод байгааг мэдэх индекс байхгүй тул **бүх m жагсаалтыг** шалгана. Cap: s-ийн мөрийг бүхэлд нь чөлөөлнө |
| `list s` | **O(m + E + K log K)** | **O(K_s log K_s)** | ACL бүх баганаар гүйнэ; эрэмбэлэлт (K = K_s) нь гаралтын төлөө |
| `grant`/`revoke` | O(L_o) | O(K_s) | давхардлыг шалгана |

Генераторын өгөгдөлд субъект бүр яг 10 объекттой: K_s = 10, E = 10n, дундаж L_o = E/m = 10.
Иймд n = m үед:
ACL `revoke-all` = O(m + 10n) = **Θ(n) — шугаман**, capability `revoke-all` = O(10) = **Θ(1) — тогтмол**,
`check` хоёуланд Θ(1) (≈10 элемент).

(Hash table эсвэл эрэмбэлсэн массив ашиглавал check-ийг O(1) / O(log) болгох боломжтой, гэхдээ
ACL-ийн revoke-all нь ямар ч дотоод бүтэцтэй байсан **бүх m объектыг** үзэх ёстой тул Ω(m) хэвээр —
энэ нь ACL загварын өөрийнх нь шинж.)

### 3.2 Хэмжилт

`make bench`: N бүрд `make gen SEED=B242270001 N=<n>`, дараа нь `bench revoke-all 2000` —
санамсаргүй субъект сонгож, зөвхөн `revoke_all()` дуудлагыг `clock_gettime(CLOCK_MONOTONIC)`-оор
хэмжинэ; эрхийг нь хэмжилтээс гадуур сэргээнэ (2000 давталтын дундаж). Гаралт:
[`data/bench.tsv`](../data/bench.tsv), [`logs/task3_bench.log`](../logs/task3_bench.log).

| n = m | E | ACL revoke-all (µs) | ACL / m (ns) | Cap revoke-all (µs) | ACL check (µs) | Cap check (µs) |
|---:|---:|---:|---:|---:|---:|---:|
| 100  | 1 000  | 1.63   | 16.3 | 0.065 | 0.067 | 0.050 |
| 500  | 5 000  | 8.50   | 17.0 | 0.113 | 0.086 | 0.153 |
| 1000 | 10 000 | 17.65  | 17.7 | 0.058 | 0.142 | 0.098 |
| 2000 | 20 000 | 48.39  | 24.2 | 0.068 | 0.390 | 0.159 |
| 5000 | 50 000 | 336.08 | 67.2 | 0.067 | 0.288 | 0.165 |

![revoke-all хугацаа](revoke_all.png)

**O үнэлгээтэй тохирох эсэх:**

* **ACL revoke-all** n-тэй хамт өсдөг: 100→1000 (10×) үед 1.63→17.65 µs (10.8×), нэг объектод
  ногдох хугацаа ≈ 16–18 ns тогтмол → **шугаман Θ(m + E)** гэдэгтэй тохирно. log-log зурагт
  налуу ≈ 1. `list` мөн адил шугаман (ACL-д мөн бүх баганыг гүйдэг).
* 2000, 5000 үед нэг объектод ногдох хугацаа 24, 67 ns болж өссөн. Энэ нь O-гийн тогтмол
  коэффициентийн өөрчлөлт: 50 000 холбоост жагсаалтын зангилаа (~1.6 MB) + толгойн массив нь
  CPU-ийн L1/L2 кэшэд багтахгүй болж, заагч дагах (pointer chasing) бүр санах ойн хоцрогдолтой болдог.
  Асимптот үнэлгээ хэвээр, харин бодит тогтмол нь өгөгдлийн хэмжээ кэшээс хэтрэхэд өсдөг.
* **Capability revoke-all** n-ээс үл хамааран ≈ 60–110 ns (10 зангилаа `free`) → **Θ(K_s) = Θ(1)**
  гэдэгтэй тохирно. n = 5000 үед ACL нь ≈ **5000 дахин** удаан.
* `check` хоёуланд нь ≈ 0.05–0.4 µs, n-ээс бараг хамаарахгүй (L_o ≈ K_s ≈ 10); бага зэрэг өсөлт нь
  мөн кэшийн нөлөө.

### 3.3 Бодит ҮС яагаад ACL сонгодог вэ? Capability хэзээ давуу вэ?

**ACL давуу тал (ҮС-ийн файлын системд):**

1. **Эрх объекттойгоо хамт хадгалагдана.** UNIX-ийн `rwx` бит, POSIX ACL, NTFS DACL нь i-node /
   файлын метадата дотор байдаг — дискэнд тогтвортой, файлыг хуулах/нөөцлөхөд дагаж явна.
   Систем дахин ачаалсны дараа ч өөрчлөгдөхгүй, тусдаа хүснэгт синхрончлох шаардлагагүй.
2. **Ердийн асуулт нь объект талын асуулт.** Хандалт бүрд "энэ файлд s хандаж болох уу?" гэж
   асуудаг — тухайн файлын жагсаалтыг л харна. "Энэ файлд хэн хандаж чадах вэ?" (аудит), "файлын
   бүх эрхийг цуцлах" нь нэг газарт хийгдэнэ.
3. **Эзэмшигч удирдана (DAC).** Хэрэглэгч `chmod`/`setfacl`-аар өөрийн файлын эрхийг шууд засна.
4. **Шахмал.** owner/group/other гэсэн 9 бит нь олон мянган хэрэглэгчийг бүлгээр нэгтгэж хадгалдаг.
5. **Хуурамчаар үйлдэх асуудалгүй.** Capability-г хэрэглэгч өөрөө барьдаг тул хуулах, хуурамчаар
   үүсгэх, бусдад дамжуулахаас цөмөөр эсвэл криптографаар хамгаалах шаардлагатай; хэрэглэгчийн
   эрхийг бүх capability-г олж цуцлах (revocation) нь хэцүү.

Сул тал нь 3.2-т харагдсанчлан **субъект талын** асуултууд (`revoke-all`, `list` — "хэрэглэгч
ажлаас гарахад бүх эрхийг нь хас") бүх объектыг гүйх O(m + E).

**Capability давуу байх тохиолдол:**

* **Субъект талын үйлдэл** олон байх үед — хэрэглэгч/процессын бүх эрхийг жагсаах, цуцлах O(K_s) (3.2: тогтмол).
* **Давтан шалгалт хурдан.** UNIX-ийн **файл тодорхойлогч (fd)** нь capability: `open()` үед ACL-ийг
  нэг удаа шалгаад, дараагийн `read`/`write` бүр зөвхөн fd-ийн эрхийг харна. Процесс дуусахад бүх fd
  хаагдана (= capability revoke-all, хямд).
* **Хамгийн бага эрх, дамжуулалт (delegation).** Процесст зөвхөн хэрэгтэй объектын handle-ийг өгснөөр
  sandbox хийнэ — FreeBSD Capsicum, seL4, Fuchsia (Zircon handles), Android Binder, fd-г `SCM_RIGHTS`-ээр дамжуулах.
  "Confused deputy" асуудлаас сэргийлнэ.
* **Тархсан систем.** Объект олон серверт байх үед токен (Kerberos ticket, OAuth/JWT access token,
  S3 pre-signed URL) нь өөрөө эрхийг агуулсан capability — сервер төв ACL асуухгүйгээр шалгана.

Иймд бодит системүүд **хосолсон** аргыг хэрэглэдэг: тогтвортой хадгалалтад ACL, нээсний дараа
ажиллах үед capability (fd, handle, token).
