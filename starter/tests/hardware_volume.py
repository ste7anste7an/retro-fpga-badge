"""Verify live FPGA gain writes while the CPU is paused (audio stays silent).

Usage: python3 tests/hardware_volume.py http://BADGE_IP
Requires initial mute. Stops tape, pauses CPU, and finally mutes, clears the
execution breakpoint and resumes. Does not play a tone or change RAM/flash.
"""
import http.client
import json
import sys
from urllib.parse import urlsplit

url = urlsplit(sys.argv[1])
assert url.scheme == 'http' and url.hostname
connection = http.client.HTTPConnection(url.hostname, url.port or 80, timeout=5)


def request(method, path, body=None, expected=200):
    connection.request(method, path, body=body)
    response = connection.getresponse()
    data = response.read()
    assert response.status == expected, (path, response.status, data)
    return json.loads(data) if data.startswith(b'{') else data


status = request('GET', '/api/status')
assert status['model'] == 'Model I / Level II 1.3'
assert status['audio_gain'] == 0, 'Mute audio before running this test'
request('POST', '/api/debug', b'{"action":"pause"}')
try:
    assert request('GET', '/api/debug')['paused']
    for volume in (0, 1, 25, 50, 75, 99, 100, 0):
        gain = (volume * 255 + 50) // 100
        response = request('POST', '/api/audio', json.dumps({'volume': volume}))
        assert response == {'volume': volume, 'gain': gain}, response
        status = request('GET', '/api/status')
        assert status['audio_gain'] == gain and status['audio_volume'] == volume
    for value in (-1, 101, 25.5, '50', None, True):
        request('POST', '/api/audio', json.dumps({'volume': value}), 400)
    request('POST', '/api/audio', '{}', 400)
    request('POST', '/api/audio', '{', 400)
    assert request('GET', '/api/status')['audio_gain'] == 0
    assert request('GET', '/api/debug')['paused']
    print('Hardware HTTP -> SPI -> FPGA gain writes/readback: PASS (0,1,25,50,75,99,100%)')
    print('Startup mute, gain rounding and invalid-input rejection: PASS; CPU paused throughout')
finally:
    try:
        request('POST', '/api/audio', b'{"volume":0}')
    finally:
        request('POST', '/api/debug', b'{"action":"disable"}')
        connection.close()
