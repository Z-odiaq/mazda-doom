#!/bin/sh
# Started by the car when the USB stick is plugged in. Installs Doom, or removes it if a file named UNINSTALL is on the stick.
HERE=$(dirname "$(readlink -f "$0")"); D=/jci/tools/jci-dialog
info() { killall -q jci-dialog; $D --info --title="Doom" --text="$1" --no-cancel & sleep ${2:-4}; }
JOB=; W="Install Doom"; ls "$HERE" | grep -qi "^UNINSTALL\(.txt\)*$" && { JOB=remove; W="Remove Doom and its saved games"; }
mount -o rw,remount "$HERE" 2>/dev/null
killall -q jci-dialog
$D --confirm --title="Doom" --text="$W? Only while parked." --ok-label="YES" --cancel-label="NO"
[ $? = 1 ] && { info "Nothing was changed. Remove the USB stick." 8; killall -q jci-dialog; exit 0; }
echo 1 > "/sys/class/gpio/Watchdog Disable/value"
info "Working. Do not switch the car off."
if sh "$HERE/install.sh" $JOB > /tmp/doom-install.log 2>&1; then
  cp /tmp/doom-install.log "$HERE/"; sync; info "Done. REMOVE THE USB STICK NOW.\nThe screen restarts in 15 seconds." 15; reboot
else
  cp /tmp/doom-install.log "$HERE/"; sync
  info "Stopped: $(grep STOPPED /tmp/doom-install.log | cut -d: -f2-)" 20; killall -q jci-dialog
fi
