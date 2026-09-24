#!/bin/sh
# Run only after the WAV copied to the PC has been listened to and recognised.
set -eu
[ -e /run/cdda-extract.ok ]
[ -e /run/cdda-host-copy.ok ]
touch /run/cdda-listener-verified
echo 'CDDA_LISTENER_APPROVAL armed=1 scope=this-boot'

