"""Check live HTTP keyboard writes via FPGA SPI readback on a connected badge.

Usage: python3 tests/hardware_keyboard.py http://BADGE_IP
Pauses the CPU and stops tape activity; finally releases keys, clears the
execution breakpoint and resumes the CPU. Does not change RAM or flash.
"""
import http.client
import json
import statistics
import sys
import time
from urllib.parse import urlsplit

url = urlsplit(sys.argv[1])
assert url.scheme == 'http' and url.hostname
connection = http.client.HTTPConnection(url.hostname, url.port or 80, timeout=5)
latencies = []


def request(method, path, body=None):
    connection.request(method, path, body=body)
    response = connection.getresponse()
    data = response.read()
    assert response.status == 200, (path, response.status, data)
    return data


def keys(rows):
    start = time.monotonic()
    request('POST', '/api/keys', bytes(rows))
    latencies.append((time.monotonic() - start) * 1000)


def read(address):
    state = json.loads(request('GET', f'/api/debug?addr={address:04X}&disasm=0000'))
    return int(state['memory'][:2], 16)


status = json.loads(request('GET', '/api/status'))
assert status['model'] == 'Model I / Level II 1.3'
assert not status['tape_status'] & 16, 'Stop the tape before this test'
request('POST', '/api/debug', b'{"action":"pause"}')
try:
    # A + left + space + shift; inspect each selected Z80 keyboard row.
    held = [2, 0, 0, 0, 0, 0, 160, 1]
    for address, expected in [(0x3801, 2), (0x3840, 160), (0x3880, 1)]:
        keys(held)
        assert read(address) == expected, hex(address)
    keys([0] * 8)
    assert read(0x3801) == 0
    keys([2, 0, 0, 0, 0, 0, 0, 0])
    time.sleep(.6)
    keys([2, 0, 0, 0, 0, 0, 0, 0])
    time.sleep(.6)
    assert read(0x3801) == 2, 'Held-key lease renewal failed'
    time.sleep(1.15)
    assert read(0x3801) == 0, 'Disconnected browser keys did not expire'
    print('Hardware HTTP -> ESP -> SPI -> FPGA keyboard matrix: PASS')
    print('Simultaneous keys, release, lease renewal and expiry: PASS')
    print(f'Keyboard HTTP round-trip median: {statistics.median(latencies):.1f} ms '
          f'(range {min(latencies):.1f}–{max(latencies):.1f} ms; CPU paused)')
finally:
    try:
        keys([0] * 8)
    finally:
        request('POST', '/api/debug', b'{"action":"disable"}')
        connection.close()
