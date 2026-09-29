#!/bin/sh
set -eu

check_gpio_text() {
	awk '
/^gpiochip/ { bank=$0 }
/gpio-8 .*regulator-radio4g-ca.*out lo/ && bank ~ /209c000.gpio/ { a=1 }
/gpio-14 .*regulator-radio4g-ca.*out lo/ && bank ~ /20a8000.gpio/ { b=1 }
/gpio-20 / && bank ~ /20ac000.gpio/ { c=1 }
END { exit !(a && b && !c) }
' "$1"
}

tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cat >"$tmp/pass" <<'EOF'
gpiochip0: 32 GPIOs, parent: platform/209c000.gpio, 209c000.gpio:
 gpio-8   (                    |regulator-radio4g-ca) out lo
gpiochip3: 32 GPIOs, parent: platform/20a8000.gpio, 20a8000.gpio:
 gpio-14  (                    |regulator-radio4g-ca) out lo
gpiochip4: 32 GPIOs, parent: platform/20ac000.gpio, 20ac000.gpio:
EOF
cp "$tmp/pass" "$tmp/unexpected-claim"
echo ' gpio-20  (                    |unexpected-consumer ) out lo' >>"$tmp/unexpected-claim"
sed 's/gpio-14 /gpio-15 /' "$tmp/pass" >"$tmp/rail-not-low"

check_gpio_text "$tmp/pass"
if check_gpio_text "$tmp/unexpected-claim"; then
	echo 'unexpected GPIO5_IO20 claim was accepted' >&2
	exit 1
fi
if check_gpio_text "$tmp/rail-not-low"; then
	echo 'missing low rail enable was accepted' >&2
	exit 1
fi
echo 'PASS: camera GPIO safety fixtures'
