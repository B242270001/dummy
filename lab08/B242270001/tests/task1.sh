#!/usr/bin/env bash
# Даалгавар 1. Хэрэглээ:
#   bash tests/task1.sh perm    # 1.1 chmod, getfacl/setfacl, setuid      (sudo хэрэггүй)
#   bash tests/task1.sh umask   # 1.3 umask 022/077/002 хүснэгт           (sudo хэрэггүй)
#   bash tests/task1.sh mount   # 1.2 ro / noexec / nosuid remount        (sudo)
#   bash tests/task1.sh user    # 1.4 test хэрэглэгчээр хандах            (sudo)
#   bash tests/task1.sh         # бүгд
# Гаралт: logs/task1_<part>.log (+ logs/task1_umask.tsv)
# Ажлын хавтас ~/lab08_task1 (ext4 — эрх, ACL дэмждэг файл систем байх ёстой).
set -uo pipefail
ROOT=$(cd "$(dirname "$0")/.." && pwd)
LOG=$ROOT/logs
WORK=${WORK:-$HOME/lab08_task1}
IMG=${IMG:-$HOME/lab07_task1/disk.img}   # Лаб 7-д үүсгэсэн loopback файл
MNT=${MNT:-$HOME/mnt}
SHARE=/tmp/lab08_share
mkdir -p "$LOG" "$WORK"

# Командыг "$ ..." гэж хэвлээд гаралт, алдааг хамт бүртгэнэ.
run() {
  echo "\$ $*"
  eval "$@" 2>&1
  local rc=$?
  [ $rc -ne 0 ] && echo "[exit $rc]"
  return 0
}

build_tools() {
  cat > "$WORK/showid.c" <<'EOF'
#include <stdio.h>
#include <unistd.h>
int main(void) {
    printf("ruid=%d euid=%d\n", (int)getuid(), (int)geteuid());
    return 0;
}
EOF
  printf '#include <stdio.h>\nint main(void){puts("hello from compiled program");return 0;}\n' > "$WORK/hello.c"
  cc -o "$WORK/showid" "$WORK/showid.c"
  cc -o "$WORK/hello" "$WORK/hello.c"
}

part_perm() {
  cd "$WORK" && rm -rf perm && mkdir perm && cd perm
  echo "## 1.1 chmod"
  run 'echo "secret" > f.txt; ls -l f.txt'
  run 'chmod 640 f.txt; stat -c "%A %a %n" f.txt'
  run 'chmod u+x,g-r,o+w f.txt; stat -c "%A %a %n" f.txt'
  run 'chmod a=r f.txt; stat -c "%A %a %n" f.txt'
  run 'echo more >> f.txt'
  run 'chmod 000 f.txt; cat f.txt'
  run 'chmod 600 f.txt; cat f.txt'
  run 'mkdir d; touch d/x; chmod u-x d; ls d; cat d/x'
  run 'chmod u-r,u+x d; ls d; cat d/x'
  run 'chmod 755 d'

  echo; echo "## 1.1 getfacl / setfacl"
  run 'getfacl f.txt'
  run 'setfacl -m u:nobody:r f.txt; getfacl f.txt; ls -l f.txt'
  run 'setfacl -m g:users:rw f.txt; getfacl --omit-header f.txt'
  run 'chmod g-w f.txt; getfacl --omit-header f.txt   # chmod нь mask-ыг өөрчилнө'
  run 'setfacl -x u:nobody f.txt; getfacl --omit-header f.txt'
  run 'setfacl -b f.txt; getfacl --omit-header f.txt; ls -l f.txt'
  run 'mkdir shared; setfacl -d -m u:nobody:rx shared; touch shared/new.txt; getfacl --omit-header shared shared/new.txt'

  echo; echo "## 1.1 setuid (chmod u+s)"
  build_tools
  run 'cp ../showid .; ls -l showid'
  run 'chmod u+s showid; ls -l showid; stat -c "%A %a" showid'
  run './showid'
  run 'touch noexec_file; chmod u+s noexec_file; ls -l noexec_file   # x байхгүй тул том S'
  run 'chmod g+s shared; ls -ld shared'
  run 'ls -ld /tmp   # t = sticky bit'
  run 'ls -l /usr/bin/passwd; stat -c "%A %a %U" /usr/bin/passwd'
  run 'ls -l /etc/shadow'
  run 'find /usr/bin -perm -4000 -type f 2>/dev/null | head -20'
}

part_umask() {
  cd "$WORK" && rm -rf umask && mkdir umask && cd umask
  echo "## 1.3 umask"
  echo -e "umask\tfile\tdir" > "$LOG/task1_umask.tsv"
  for u in 022 077 002; do
    (
      umask $u
      touch "f_$u"; mkdir "d_$u"
      echo "\$ umask $u; touch f_$u; mkdir d_$u; stat -c '%a %A %n' f_$u d_$u"
      stat -c '%a %A %n' "f_$u" "d_$u"
      echo -e "$u\t$(stat -c %a "f_$u")\t$(stat -c %a "d_$u")" >> "$LOG/task1_umask.tsv"
    )
  done
  echo; cat "$LOG/task1_umask.tsv"
}

part_mount() {
  build_tools
  echo "## 1.2 loopback ($IMG) mount options"
  [ -f "$IMG" ] || { dd if=/dev/zero of="$IMG" bs=1M count=64 && mkfs.ext4 -F "$IMG"; }
  mkdir -p "$MNT"
  mountpoint -q "$MNT" && sudo umount "$MNT"
  run "sudo mount -o loop '$IMG' '$MNT'"
  run "sudo chown $(id -u):$(id -g) '$MNT'"
  run "cp '$WORK/hello' '$MNT/hello'; printf '#!/bin/sh\necho hello from script\n' > '$MNT/hello.sh'; chmod +x '$MNT/hello.sh'"
  run "sudo cp '$WORK/showid' '$MNT/showid_root'; sudo chown root:root '$MNT/showid_root'; sudo chmod 4755 '$MNT/showid_root'"
  run "echo data > '$MNT/data.txt'; ls -l '$MNT'"

  echo; echo "### анхдагч (rw,exec,suid)"
  run "findmnt -no OPTIONS '$MNT'"
  run "'$MNT/hello'"
  run "'$MNT/hello.sh'"
  run "'$MNT/showid_root'"

  echo; echo "### noexec"
  run "sudo mount -o remount,noexec '$MNT'; findmnt -no OPTIONS '$MNT'"
  run "'$MNT/hello'"
  run "'$MNT/hello.sh'"
  run "sh '$MNT/hello.sh'   # интерпретатороор уншуулбал ажиллана"
  run "/lib64/ld-linux-x86-64.so.2 '$MNT/hello'   # loader-ээр тойрох оролдлого"
  run "cat '$MNT/data.txt'"

  echo; echo "### nosuid"
  run "sudo mount -o remount,exec,nosuid '$MNT'; findmnt -no OPTIONS '$MNT'"
  run "ls -l '$MNT/showid_root'"
  run "'$MNT/showid_root'   # s бит байгаа ч euid өөрчлөгдөхгүй"
  run "'$MNT/hello'"

  echo; echo "### ro"
  run "sudo mount -o remount,ro,suid '$MNT'; findmnt -no OPTIONS '$MNT'"
  run "cat '$MNT/data.txt'"
  run "echo more >> '$MNT/data.txt'"
  run "touch '$MNT/new.txt'"
  run "rm '$MNT/hello'"
  run "sudo touch '$MNT/root_new.txt'   # root ч бичиж чадахгүй"
  run "'$MNT/hello'"

  echo; echo "### сэргээх"
  run "sudo mount -o remount,rw,exec,suid '$MNT'; findmnt -no OPTIONS '$MNT'"
  run "sudo rm -f '$MNT/showid_root' '$MNT/hello' '$MNT/hello.sh' '$MNT/data.txt'"
  run "sudo umount '$MNT'"
}

part_user() {
  build_tools
  echo "## 1.4 хоёр дахь хэрэглэгч (test)"
  if ! id test >/dev/null 2>&1; then
    run "sudo adduser --disabled-password --gecos '' test"
  fi
  run 'id test; id'
  cd "$WORK" && rm -rf files && mkdir files && cd files
  run 'echo private > private.txt; chmod 600 private.txt'
  run 'echo group   > group.txt;   chmod 640 group.txt'
  run 'echo public  > public.txt;  chmod 644 public.txt'
  run 'echo acl     > acl.txt;     chmod 600 acl.txt; setfacl -m u:test:r acl.txt'
  run 'ls -l; ls -ld ~'

  echo; echo "### (a) Гэрийн хавтас дотор (~ нь 750)"
  for f in private group public acl; do run "sudo -u test cat '$PWD/$f.txt'"; done
  run "sudo -u test ls '$HOME'"

  echo; echo "### (b) $SHARE (755) руу хуулсны дараа"
  sudo rm -rf "$SHARE"; mkdir -p "$SHARE"; chmod 755 "$SHARE"
  cp -a private.txt group.txt public.txt acl.txt "$SHARE/"
  cp "$WORK/showid" "$SHARE/showid"; chmod 4755 "$SHARE/showid"
  run "ls -l '$SHARE'; getfacl --omit-header '$SHARE/acl.txt'"
  for f in private group public acl; do run "sudo -u test cat '$SHARE/$f.txt'"; done
  run "sudo -u test sh -c 'echo hack >> $SHARE/public.txt'"
  run "sudo -u test rm -f '$SHARE/public.txt' < /dev/null"
  run "sudo -u test touch '$SHARE/new_by_test.txt'"
  run "sudo -u test '$SHARE/showid'   # setuid: euid = файл эзэмшигч ($(id -u))"
  run "chmod u-s '$SHARE/showid'; sudo -u test '$SHARE/showid'"
  run "chmod o+w '$SHARE/public.txt'; sudo -u test sh -c 'echo by-test >> $SHARE/public.txt'; cat '$SHARE/public.txt'"
  sudo rm -rf "$SHARE"
}

parts=${1:-"perm umask mount user"}
for p in $parts; do
  echo "== task1 $p -> $LOG/task1_$p.log"
  { echo "# $(date '+%F %T')  user=$(id -un)"; "part_$p"; } 2>&1 | tee "$LOG/task1_$p.log"
done
