#!/bin/sh
# Installs Doom and adds it to the car's app list. "install.sh remove" takes it out again (saved games too).
# No other tweak is needed. Run on the car as root. Safe to run again.
H=$(cd "$(dirname "$0")" && pwd)
. "$H/applist.sh"
D=/tmp/mnt/data_persist/dev/bin/doom; G=/jci/gui/apps; W=/jci/scripts/stage_wifi.sh
say() { echo "$*"; }
die() { say "STOPPED: $*"; sync; mount -o remount,ro / 2>/dev/null; exit 1; }
put() {
  [ -s "$1" ] || die "nothing to write to $2"
  cmp -s "$1" "$2" && return 0
  cp -p "$2" "$2.new" && cat "$1" > "$2.new" && cmp -s "$1" "$2.new" && mv "$2.new" "$2" || { rm -f "$2.new"; die "cannot write $2"; }
}
copy() { cp "$1" "$2.new" && cmp -s "$1" "$2.new" && chmod 755 "$2.new" && mv "$2.new" "$2" || { rm -f "$2.new"; die "cannot write $2"; }; }
V=$(sed -n 's/^JCI_SW_VER=.*_\([^_"]*\)".*/\1/p' /jci/version.ini)
say "--- Doom, car software $V ---"

if [ "$1" = remove ]; then
  [ -d $D ] || die "Doom is not installed"
  mount -o remount,rw / || die "cannot open the system for writing"
  P=$(pidof doom-car) && kill $P
  app_remove _doom
  loader_remove _doom
  sed '/bin\/doom\//d' $W > /tmp/sw; sh -n /tmp/sw && put /tmp/sw $W
  rm -rf $G/_doom $D
else
  case "$V" in
    55.*|56.*|58.*|59.*) ;;
    70.00.*) [ "$(echo $V | cut -d. -f3 | sed 's/[^0-9].*//;s/^0*//')" -le 335 ] || die "car software $V is too new";;
    *) die "car software ${V:-unknown} is not supported";;
  esac
  for f in doom-car doom1.wad doom.sh websocketd _doom/js/_doomApp.js loader/additionalApps.js loader/aio.js; do
    [ -s $H/$f ] || die "file missing on the USB stick: $f"
  done
  loader_check
  [ -f $W ] || die "the car has no stage_wifi.sh"
  [ "$(df -k /tmp/mnt/data_persist | awk 'END {print $(NF - 2)}')" -gt 25000 ] || die "less than 25 MB free"
  mkdir -p $D || die "cannot create $D"
  for f in doom-car doom1.wad doom.sh websocketd; do copy $H/$f $D/$f; done
  mount -o remount,rw / || die "cannot open the system for writing"
  rm -rf $G/_doom; cp -R $H/_doom $G/ && chmod -R 755 $G/_doom || die "cannot copy the app page"
  loader_install $H/loader _doom "$V"
  app_add _doom Doom doom-startup.js
  { sed '/bin\/doom\//d' $W; echo "$D/websocketd --address=127.0.0.1 --port=9995 --loglevel=fatal sh $D/doom.sh screen &"; } > /tmp/sw
  grep -q '^#!' /tmp/sw || sed -i '1i #!/bin/sh' /tmp/sw
  sh -n /tmp/sw || die "stage_wifi.sh looks wrong"
  put /tmp/sw $W; chmod 755 $W
fi
sync; mount -o remount,ro / 2>/dev/null
say "DONE. Restart the car's screen."
