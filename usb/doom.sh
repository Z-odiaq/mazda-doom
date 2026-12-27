#!/bin/sh
# doom.sh start | stop | status | screen. Doom runs only while the car stands still.
D=/tmp/mnt/data_persist/dev/bin/doom
speed() {
  LD_LIBRARY_PATH=/jci/lib:/jci/opera/3rdpartylibs/freetype:/usr/lib \
    /jci/bin/smdb-read -n vdm_vdt_current_data -e VehicleSpeed 2>/dev/null
}
case "$1" in
  start)
    pidof doom-car >/dev/null && { echo "DOOMSTATUS running"; exit 0; }
    [ "$(speed)" = 0 ] || { echo "DOOMSTATUS moving"; exit 0; }
    setsid nohup sh $D/doom.sh run >/dev/null 2>&1 </dev/null &
    echo "DOOMSTATUS running" ;;
  run)
    mkdir -p $D/saves && cd $D/saves || exit 1
    HOME=$D/saves nice -n -10 $D/doom-car -iwad $D/doom1.wad >/tmp/doom.log 2>&1 &
    P=$!; bad=0
    while kill -0 $P 2>/dev/null; do
      S=$(speed)
      if [ "$S" = 0 ]; then bad=0; else bad=$((bad+1)); fi
      # Moving: close at once. No answer from the car: close after three tries.
      case "$S" in 0) ;; [0-9]*) echo "closed at speed $S" >>/tmp/doom.log; kill $P; break ;;
        *) [ $bad -ge 3 ] && { echo "closed, no speed" >>/tmp/doom.log; kill $P; break; } ;; esac
      sleep 1
    done
    n=0; while kill -0 $P 2>/dev/null && [ $n -lt 3 ]; do sleep 1; n=$((n+1)); done
    kill -9 $P 2>/dev/null
    $D/doom-car --screen-off; sync ;;
  screen) # answers the start page in the car; it accepts these three words only
    export PATH=/usr/bin:/bin:/usr/sbin:/sbin:$PATH
    while read -r c; do
      case "$c" in start|stop|status) sh $D/doom.sh $c;; esac
    done ;;
  stop) P=$(pidof doom-car) && kill $P; echo "DOOMSTATUS stopped" ;;
  *) if pidof doom-car >/dev/null; then echo "DOOMSTATUS running"; elif [ "$(speed)" = 0 ]; then echo "DOOMSTATUS ready"; else echo "DOOMSTATUS moving"; fi ;;
esac
