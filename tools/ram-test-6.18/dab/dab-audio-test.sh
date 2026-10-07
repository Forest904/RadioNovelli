#!/bin/sh
# RAM-only DAB audio gate after a fresh positive scan in this same session.
set -eu
[ "$(id -u)" = 0 ]
[ "$(cat /proc/sys/kernel/tainted)" = 0 ]
! grep -q '/dev/mmcblk' /proc/mounts
[ "$(pidof boardctl | wc -w)" = 1 ]
[ -p /run/board.fifo ]
tool_dir=${DAB_TOOL_DIR:-/usr/bin}
case "$tool_dir" in /usr/bin|/tmp) ;; *) exit 2;; esac
[ -x "$tool_dir/dab-diagnostic" ]
[ -x "$tool_dir/dab-test.sh" ]
tinymix get 'Speaker Volume' | grep -q '^0, 0 '
child=
audio_off() {
    echo 'amp_unmute 0' > /run/board.fifo
    echo 'amp_fault 1' > /run/board.fifo
    echo 'amp_power 0' > /run/board.fifo
    echo 'speaker_l 0' > /run/board.fifo
    echo 'speaker_r 0' > /run/board.fifo
    tinymix set 'Speaker Volume' 0 0 >/dev/null
    tinymix set 'Speaker Switch' 0 0 >/dev/null
    tinymix set 'Left SPK Mixer INB1 Switch' 0 >/dev/null
    tinymix set 'Right SPK Mixer INB2 Switch' 0 >/dev/null
}
cleanup() {
    result=$?
    trap - EXIT INT TERM
    audio_off || result=20
    if [ -n "$child" ]; then kill -TERM "$child" 2>/dev/null || :; wait "$child" 2>/dev/null || :; fi
    tinymix set 'Left ADC Mixer INB1 Switch' 0 >/dev/null || result=20
    tinymix set 'Right ADC Mixer INB2 Switch' 0 >/dev/null || result=20
    echo "DAB_AUDIO_CLEANUP exit=$result tainted=$(cat /proc/sys/kernel/tainted)"
    exit "$result"
}
trap cleanup EXIT
trap 'exit 130' INT TERM
audio_off
tinymix set 'Left ADC Mixer INB1 Switch' 1 >/dev/null
tinymix set 'Right ADC Mixer INB2 Switch' 1 >/dev/null
tinymix set 'ADCL Volume' 0 >/dev/null
tinymix set 'ADCR Volume' 0 >/dev/null
tinycap /tmp/dab-quiet.wav -D 0 -d 0 -c 2 -r 48000 -b 16 -p 1024 -n 4 -t 2 >/dev/null
DAB_RF_REFERENCE='same session: fresh DAB scan positive' PATH="$tool_dir:$PATH" "$tool_dir/dab-test.sh" --play-stored 60 >/run/dab-play.log 2>&1 &
child=$!
attempt=0
until grep -q '^RESULT dab_playing=1 audio_verified=0' /run/dab-play.log; do
    kill -0 "$child" 2>/dev/null || { cat /run/dab-play.log; exit 11; }
    [ "$attempt" -lt 20 ] || { echo 'DAB_PLAY_TIMEOUT'; exit 1; }
    attempt=$((attempt + 1))
    sleep 1
done
echo 'DAB_AUDIO playing=1 capture_begin'
tinycap /tmp/dab-playing.wav -D 0 -d 0 -c 2 -r 48000 -b 16 -p 1024 -n 4 -t 4 >/dev/null
for f in /tmp/dab-quiet.wav /tmp/dab-playing.wav; do
    od -An -td2 -v -j 44 "$f" | awk -v file="$f" '{for(i=1;i<=NF;i++){a=$i;if(a<0)a=-a;sum+=a;if(a>peak)peak=a;n++}} END {printf "DAB_PCM file=%s samples=%d mean_abs=%.1f peak=%d\n",file,n,sum/n,peak}'
    sha256sum "$f"
done
kill -0 "$child" 2>/dev/null || { cat /run/dab-play.log; exit 11; }
tinymix set 'Left SPK Mixer INB1 Switch' 1 >/dev/null
tinymix set 'Right SPK Mixer INB2 Switch' 1 >/dev/null
tinymix set 'Speaker Switch' 1 1 >/dev/null
tinymix set 'Speaker Volume' 16 16 >/dev/null
echo 'amp_power 1' > /run/board.fifo
sleep 2
echo 'amp_fault 0' > /run/board.fifo
sleep 1
echo 'DAB_LISTEN_BEGIN raw=16 seconds=10'
echo 'amp_unmute 1' > /run/board.fifo
sleep 10
audio_off
echo 'DAB_LISTEN_END'
wait "$child"
child=
cat /run/dab-play.log
[ "$(cat /proc/sys/kernel/tainted)" = 0 ]
! grep -q '/dev/mmcblk' /proc/mounts
echo 'DAB_AUDIO_TEST_DONE audible_confirmation=pending'
