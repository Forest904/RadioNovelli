#!/usr/bin/env python3
"""Fail-closed TLS policy in the pinned FFmpeg source, including nested URLs."""
import sys
from pathlib import Path
p = Path(sys.argv[1]) / "libavformat/tls_mbedtls.c"
s = p.read_text()
old = '    // parse additional options\n'
assert s.count(old) == 1
s = s.replace(old, '''    extern int radio_web_tls_time_ok(void);
    if (!radio_web_tls_time_ok()) {
        av_log(h, AV_LOG_ERROR, "RADIO_WEB_CLOCK_UNTRUSTED\\n");
        return AVERROR(EACCES);
    }
    shr->verify = 1;
    if (!shr->ca_file) shr->ca_file = av_strdup(getenv("RADIO_WEB_CA_INTERNAL"));
    if (!shr->ca_file) return AVERROR(EACCES);
    // parse additional options
''')
# Do not silently omit name checking for numeric addresses.
assert 'if (!shr->listen && !shr->numerichost)' in s
s = s.replace('if (!shr->listen && !shr->numerichost)', 'if (!shr->listen)')
p.write_text(s)
