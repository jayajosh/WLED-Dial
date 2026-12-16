"""Read one WLED state over HTTP. This utility never writes to the controller."""

import argparse
import http.client
import ipaddress
import json
import sys

MAX_BYTES = 256 * 1024


def read_state(host):
    connection = http.client.HTTPConnection(str(host), 80, timeout=3)
    try:
        connection.request("GET", "/json/state", headers={"Accept": "application/json"})
        response = connection.getresponse()
        if response.status != 200:
            raise ValueError(f"expected HTTP 200, received {response.status}")
        body = response.read(MAX_BYTES + 1)
        if len(body) > MAX_BYTES:
            raise ValueError("state response exceeds 256 KiB")
        return json.loads(body)
    finally:
        connection.close()


def summarise(state):
    if not isinstance(state, dict) or type(state.get("on")) is not bool:
        raise ValueError("missing or invalid power state")
    brightness = state.get("bri")
    if type(brightness) is not int or not 1 <= brightness <= 255:
        raise ValueError("expected a stored brightness from 1 to 255")

    power = "on" if state["on"] else "off"
    segment_id = state.get("mainseg")
    segments = state.get("seg")
    detail = "main segment unavailable"
    if type(segment_id) is int and segment_id >= 0 and isinstance(segments, list):
        for segment in segments:
            if not isinstance(segment, dict) or segment.get("id") != segment_id:
                continue
            colours = segment.get("col")
            primary = colours[0] if isinstance(colours, list) and colours else None
            valid = (isinstance(primary, list) and len(primary) in (3, 4) and
                     all(type(c) is int and 0 <= c <= 255 for c in primary))
            colour = str(primary) if valid else "unavailable"
            detail = f"main segment {segment_id}, primary colour {colour}"
            break
    return f"Power {power}, stored brightness {brightness}/255, {detail}"


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("host", type=ipaddress.IPv4Address, help="WLED IPv4 address")
    args = parser.parse_args(argv)
    try:
        print(summarise(read_state(args.host)))
    except (OSError, http.client.HTTPException, ValueError, RecursionError) as error:
        print(f"Cannot read WLED state ({error}).", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
