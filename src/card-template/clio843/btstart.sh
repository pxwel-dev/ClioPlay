#!/bin/sh
# ClioPlay Bluetooth bootstrap.
CLIOPLAY_VERSION=4.1.0
# Launch the Renault HID listener, then start phone setup immediately. The
# remote can connect whenever a button wakes it. Phone pairing uses TomTom's
# factory blueserver/hcid runtime pairing gate; hcid/hidd are never restarted for pairing.
SD=${0%/*}
[ "$SD" = "$0" ] && SD=./clio843
SD=`cd "$SD" && pwd` || exit 1
BIN=${CLIO_BIN:-$SD}
if [ -n "$CLIO_SD" ]; then
  CARD="$CLIO_SD"
elif [ -r /tmp/clsdroot ]; then
  CARD=`cat /tmp/clsdroot 2>/dev/null`
else
  CARD=`cd "$SD/.." && pwd` || exit 1
fi
cd / >/dev/null 2>&1 || exit 1
LOG=$CARD/clio843/bt.log
DEBUG=${CLIO_DEBUG:-0}
HREQ=/tmp/clbthci
# Volatile boot barrier: never accept a marker left by an earlier launch.
BOOT_READY=/tmp/clbtrdy
BT_INIT_LOCK=/tmp/clbtinit
SHUTDOWN=/tmp/clshutdown
rm -f "$BOOT_READY" "$BT_INIT_LOCK" >/dev/null 2>&1
trap 'rm -f "$BT_INIT_LOCK" >/dev/null 2>&1' 0

shutting_down(){
  if [ -e "$SHUTDOWN" ]; then return 0; fi
  if [ -r /proc/barcelona/onoff ]; then
    read ONOFF REST < /proc/barcelona/onoff 2>/dev/null
    case "$ONOFF" in
      *[13579]) return 0 ;;
    esac
  fi
  return 1
}

# clio040 mirrors the live Settings > Debug state here once the UI starts.
# Before then, keep using the boot-time CLIO_DEBUG value supplied by ttn.
debug_now(){
  if [ -r /tmp/cldebug ]; then
    D=`cat /tmp/cldebug 2>/dev/null`
    [ "$D" = "1" ]
  else
    [ "$DEBUG" = "1" ]
  fi
}

if [ "$DEBUG" = "1" ]; then
  : > "$LOG"
  OUT="$LOG"
else
  rm -f "$LOG" >/dev/null 2>&1
  OUT=/dev/null
fi
log(){
  if debug_now; then
    if read BOOT_UP BOOT_IDLE < /proc/uptime; then
      printf '[uptime %ss] %s\n' "$BOOT_UP" "$1" >> "$LOG"
    else
      echo "$1" >> "$LOG"
    fi
  fi
}

log "CLIOPLAY $CLIOPLAY_VERSION BT START"
if shutting_down; then
  log "BT START ABORTED (SHUTDOWN)"
  exit 0
fi

if [ -r /proc/barcelona/export_hw_var ]; then
  . /proc/barcelona/export_hw_var
fi

# ---- KNOWN-GOOD CLIOPLAY HID BOOT PATH ----
READY=0
# Stock Carminat Model 29 /etc/rc never starts /etc/rc.bluetooth, so probe once
# instead of waiting 3 seconds for a stock stack that will not appear.
if [ "${hw_modelid}" = "29" ]; then
  if hciconfig hci0 2>/dev/null | grep -q "UP"; then READY=1; fi
else
  N=0
  while [ $N -lt 3 ]; do
    if shutting_down; then
      log "BT START ABORTED (SHUTDOWN)"
      exit 0
    fi
    if hciconfig hci0 2>/dev/null | grep -q "UP"; then
      READY=1
      break
    fi
    sleep 1
    N=`expr $N + 1`
  done
fi

if shutting_down; then
  log "BT START ABORTED (SHUTDOWN)"
  exit 0
fi

if [ "$READY" != "1" ]; then
  log "BT FULL INIT"
  : > "$BT_INIT_LOCK" 2>/dev/null
  HAD_BT=0
  if pidof hidd hciattach sdpd hcid blueserver.a >/dev/null 2>&1; then HAD_BT=1; fi
  killall hidd >/dev/null 2>&1
  killall hciattach >/dev/null 2>&1
  killall blueserver.a >/dev/null 2>&1
  killall sdpd >/dev/null 2>&1
  killall hcid >/dev/null 2>&1
  if [ "$HAD_BT" = "1" ]; then sleep 1; fi
  if shutting_down; then
    rm -f "$BT_INIT_LOCK" >/dev/null 2>&1
    log "BT FULL INIT ABORTED (SHUTDOWN)"
    exit 0
  fi

  sed "s/@DEVNAME@/${hw_btname}/;s/@DEVCLASS@/${hw_btclass}/" \
    /etc/bluetooth/hcid.conf.template > /etc/bluetooth/hcid.conf
  hcid </dev/null >/dev/null 2>&1 || log "HCID FAIL"
  sdpd </dev/null >/dev/null 2>&1 || log "SDPD FAIL"

  if [ "${hw_btusb}" != "0" ]; then
    insmod ohci-hcd.ko >> "$OUT" 2>&1
    sleep 1
  fi

  if [ "${hw_btusb}" = "0" ]; then
    csrinit bcsp /dev/bt ${hw_btspeed} ${hw_btclock} >> "$OUT" 2>&1 || log "CSR FAIL"
    hciattach /dev/bt bcsp ${hw_btspeed} </dev/null >/dev/null 2>&1 || log "HCIATT FAIL"
  else
    csrinit usb /dev/bt ${hw_btspeed} ${hw_btclock} >> "$OUT" 2>&1 || \
      csrinit bcsp /dev/bt ${hw_btspeed} ${hw_btclock} >> "$OUT" 2>&1
  fi
  hciconfig hci0 up >> "$OUT" 2>&1 || log "HCIUP FAIL"
  rm -f "$BT_INIT_LOCK" >/dev/null 2>&1
else
  log "BT REUSE HCI0"
fi
log "HCI SETUP COMPLETE"
if shutting_down; then
  log "BT START ABORTED AFTER HCI (SHUTDOWN)"
  exit 0
fi

# This is the critical remote path from the original working CLIOPLAY script.
if ! pidof hidd >/dev/null 2>&1; then
  "${BIN:-$SD}/hidd" --server -n </dev/null >/dev/null 2>&1 &
  log "HIDD STARTED"
else
  log "HIDD ALREADY"
fi

# ---- PHONE/A2DP LAYER: never bounce HCI, hcid or hidd ----
# The remote wakes on a button press, so waiting for it would delay every
# phone reconnect. Keep hidd listening and begin phone setup without a timer.
# Present the adapter as a car-audio renderer; sdptool does NOT update CoD.
# 0x240420 = Audio + Rendering service, Audio/Video major, Car Audio minor.
hciconfig hci0 class 0x240420 >> "$OUT" 2>&1 && log "BT CLASS CAR-AUDIO 0x240420" || log "BT CLASS SET WARN"
# Stock rc.bluetooth normally already owns hcid+sdpd.  If sdpd alone is absent,
# starting it here is profile-discovery only and does not touch the controller.
if shutting_down; then
  log "BT START ABORTED BEFORE SDPD (SHUTDOWN)"
  exit 0
fi
if ! pidof sdpd >/dev/null 2>&1; then
  sdpd </dev/null >/dev/null 2>&1 &
  sleep 1
  log "SDPD STARTED LATE"
fi

if shutting_down; then
  log "BT START ABORTED BEFORE BLUESERVER (SHUTDOWN)"
  exit 0
fi
# Ensure TomTom's own Bluetooth policy server is available.  The stock UI uses
# /var/run/bluesock to toggle hcid pairing acceptance with PAIRING ENABLE/DISABLE.
# Starting this does not reset hci0 or touch hidd.
if ! pidof blueserver.a >/dev/null 2>&1; then
  rm -f /var/run/bluesock >/dev/null 2>&1
  /bin/blueserver.a /var/run/bluesock </dev/null >/dev/null 2>&1 &
  sleep 1
  log "BLUESERVER STARTED LATE"
else
  log "BLUESERVER READY"
fi

if shutting_down; then
  log "BT START ABORTED BEFORE A2DP (SHUTDOWN)"
  exit 0
fi
# Advertise the phone-audio sink while the HID listener remains available.
sdptool add A2SNK >> "$OUT" 2>&1 || log "A2SNK SDP ADD WARN"
log "A2DP SBC CAPS 44K1 STEREO+JOINT BITPOOL2-53"
# This old sdptool has no AVRCT template. clioa2dp registers the AVRCP
# Controller record directly with the local SDP server and owns PSM 0x17.
if [ "$DEBUG" = "1" ]; then
  hciconfig hci0 >> "$OUT" 2>&1
  sdptool browse local >> "$OUT" 2>&1
fi

# Publish the adapter address for clioa2dp's binary hcid key-database sync.
# TomTom's hcid stores records keyed by both local and remote BDADDR.
hciconfig hci0 2>/dev/null | sed -n 's/.*BD Address: \([0-9A-Fa-f:]*\).*/\1/p' > /tmp/clbtlocal
if [ -s /tmp/clbtlocal ]; then log "BT LOCAL BDADDR `cat /tmp/clbtlocal`"; fi

if shutting_down; then
  log "BT START ABORTED BEFORE CLIOA2DP (SHUTDOWN)"
  exit 0
fi
rm -f /tmp/clbtstat /tmp/clbtmeta /tmp/clbtdevices /tmp/clbtcmd "$HREQ" >/dev/null 2>&1
if ! pidof clioa2dp >/dev/null 2>&1; then
  (cd "$CARD" && exec "${BIN:-$SD}/clioa2dp" </dev/null >/dev/null 2>&1) &
  sleep 1
  log "CLIOA2DP STARTED"
else
  log "CLIOA2DP ALREADY"
fi

if shutting_down; then
  log "BT START ABORTED BEFORE HELPER (SHUTDOWN)"
  exit 0
fi
# Address-specific phone helper.  Normal PAIR only changes scan mode because
# clioa2dp has already sent TomTom's factory PAIRING ENABLE|<fixed PIN 0000> command over
# /var/run/bluesock.  *_FALLBACK reproduces blueserver's SIGUSR/client_pin
# actions only if that factory socket is unavailable.
if [ -r /tmp/clbthelper.pid ]; then
  OLD_HPID=`cat /tmp/clbthelper.pid 2>/dev/null`
  [ -n "$OLD_HPID" ] && kill "$OLD_HPID" >/dev/null 2>&1
  rm -f /tmp/clbthelper.pid >/dev/null 2>&1
fi
(
  trap 'rm -f /tmp/clbthelper.pid >/dev/null 2>&1' 0
  while pidof clioa2dp >/dev/null 2>&1; do
    if shutting_down; then break; fi
    if [ -s "$HREQ" ]; then
      LINE=`cat "$HREQ" 2>/dev/null`
      rm -f "$HREQ" >/dev/null 2>&1
      set -- $LINE
      CMD="$1"
      ADDR="$2"
      case "$CMD" in
        PAIR)
          hciconfig hci0 piscan >> "$OUT" 2>&1
          log "PHONE PAIR SCAN STOCK-POLICY"
          ;;
        PAIR_FALLBACK)
          PIN=0000
          echo "$PIN" > /etc/bluetooth/client_pin
          killall -SIGUSR2 hcid >/dev/null 2>&1
          hciconfig hci0 piscan >> "$OUT" 2>&1
          log "PHONE PAIR POLICY FALLBACK ENABLED PIN $PIN"
          ;;
        PAIR_END)
          hciconfig hci0 pscan >> "$OUT" 2>&1
          log "PHONE PAIR SCAN ENDED"
          ;;
        PAIR_END_FALLBACK)
          rm -f /etc/bluetooth/client_pin >/dev/null 2>&1
          killall -SIGUSR1 hcid >/dev/null 2>&1
          hciconfig hci0 pscan >> "$OUT" 2>&1
          log "PHONE PAIR POLICY FALLBACK DISABLED"
          ;;
        CONNECT)
          # Reconnect never enables pairing policy; clioa2dp restores the saved link key before opening the media profile.
          hciconfig hci0 pscan >> "$OUT" 2>&1
          if [ -n "$ADDR" ]; then
            if hcitool con 2>/dev/null | grep -qi "$ADDR"; then
              log "PHONE RECONNECT ACL ALREADY UP $ADDR"
            else
              hcitool cc "$ADDR" >> "$OUT" 2>&1
              RC=$?
              log "PHONE RECONNECT ACL RC=$RC $ADDR"
            fi
          fi
          log "PHONE RECONNECT BOND-ONLY $ADDR"
          ;;
        CONNECT_FALLBACK)
          hciconfig hci0 pscan >> "$OUT" 2>&1
          if [ -n "$ADDR" ]; then hcitool cc "$ADDR" >> "$OUT" 2>&1; fi
          log "PHONE RECONNECT BOND-ONLY FALLBACK $ADDR"
          ;;
        DISCONNECT)
          if [ -n "$ADDR" ]; then hcitool dc "$ADDR" 0x13 >> "$OUT" 2>&1; fi
          log "PHONE DISCONNECT $ADDR"
          ;;
        UNPAIR)
          if [ -n "$ADDR" ]; then
            hcitool dc "$ADDR" 0x13 >> "$OUT" 2>&1
            hciconfig hci0 delkey "$ADDR" >> "$OUT" 2>&1
          fi
          # clioa2dp removes the matching 36-byte record from TomTom hcid's
          # binary /etc/bluetooth/link_key database and from btkeys.dat.
          hciconfig hci0 piscan >> "$OUT" 2>&1
          log "PHONE UNPAIR $ADDR"
          ;;
      esac
    fi
    sleep 1
  done
) </dev/null >/dev/null 2>&1 &
echo $! > /tmp/clbthelper.pid 2>/dev/null

# HID/remote startup, hcid, sdpd, A2DP registration and command helper
# have all been launched by this point. The daemon separately waits only for
# its own listeners/AVRCP SDP registration plus this Bluetooth boot barrier.
# Neither the UI nor GPS participates in reconnect readiness.
if hciconfig hci0 2>/dev/null | grep -q "UP" && \
   pidof hidd >/dev/null 2>&1 && \
   pidof hcid >/dev/null 2>&1 && \
   pidof sdpd >/dev/null 2>&1 && \
   pidof clioa2dp >/dev/null 2>&1 && \
   [ -s /tmp/clbtlocal ]; then
  echo 1 > "$BOOT_READY"
  log "BT BOOT BARRIER READY - HID/HCI/SDP/HELPER"
else
  log "BT BOOT BARRIER INCOMPLETE - AUTO RECONNECT SKIPPED"
fi

log "CLIOPLAY $CLIOPLAY_VERSION BT READY"
if [ "$DEBUG" = "1" ]; then
  "${BIN:-$SD}/hidd" --show >> "$OUT" 2>&1
fi
