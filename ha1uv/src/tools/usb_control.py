#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Control the HA1UV channel and inspect its MDC diagnostics over USB."""
import argparse
import struct

REQUEST = struct.Struct("<12sHBBHH4sB")
RESPONSE = struct.Struct("<12sHBBHH4BI")
MDC_RESPONSE = struct.Struct("<12sHBBHH5I4H4B4H")
MDC_CAPTURE_HEADER = struct.Struct("<12sHBBHH")
MDC_CAPTURE = struct.Struct("<IIHH8HHBB")
MDC_CAPTURE_COUNT = 4
MDC_CAPTURE_RESPONSE_SIZE = MDC_CAPTURE_HEADER.size + MDC_CAPTURE_COUNT * MDC_CAPTURE.size
ACTIONS = {"status": 0, "next": 1, "previous": 2, "mdc": 3, "mdc-frames": 4}
COMMAND = 0xE1


def crc(data):
    value = 0
    for byte in data:
        value ^= byte
        for _ in range(8):
            value = (value >> 1) ^ (0xA001 if value & 1 else 0)
    return struct.pack("<H", value)


def encode(action):
    body = REQUEST.pack(b"RDTP\x01", 11, COMMAND, 2, 0, 1, b"TPC1", action)
    return body + crc(body) + b"\xff"


def response_body(frame, size):
    body = frame[:-3]
    if len(body) != size or frame[-3:] != crc(body) + b"\xff":
        raise ValueError("No valid Tempest USB response")
    return body


def decode(frame, action):
    body = response_body(frame, RESPONSE.size)
    header, size, command, kind, _, _, actual, result, band, state, hz = RESPONSE.unpack(body)
    if not header.startswith(b"RDTP") or (size, command, kind, actual) != (14, COMMAND, 3, action):
        raise ValueError("The response is from a different command or firmware")
    return result, band, state, hz


def read_mdc(port, size=MDC_RESPONSE.size):
    header = port.read(14)
    if len(header) != 14 or not header.startswith(b"RDTP"):
        raise ValueError("No valid Tempest USB response")
    length, = struct.unpack_from("<H", header, 12)
    if length != size - len(header):
        raise ValueError("Expected Tempest MDC diagnostics")
    return header + port.read(length + 3)


def report_mdc(frame):
    body = response_body(frame, MDC_RESPONSE.size)
    values = MDC_RESPONSE.unpack(body)
    header, size, command, kind = values[:4]
    if not header.startswith(b"RDTP") or (size, command, kind) != (MDC_RESPONSE.size - 14, COMMAND, 3):
        raise ValueError("The response is from a different command or firmware")
    ready, audio_open, sync, muted, restored = values[6:11]
    vector, af_before, sample_gap, poll_gap, source, blocked, prefixes, rejected, hz, observed, counts, state = values[11:]
    if not hz:
        raise ValueError("The radio did not report a clock rate")
    print(f"MDC matches {counts & 255} | mutes {counts >> 8} | late {state & 255}")
    print(f"Poll {(observed >> 2) & 1} | RX {(observed >> 1) & 1} | "
          f"IRQ {observed & 1} | Sync {(observed >> 3) & 1}")
    if observed & 0x10:
        print(f"Frames {prefixes} | IDs {rejected}")
    elif prefixes or rejected:
        print(f"Sync prefixes {prefixes} | rejected suffixes {rejected}")
    print(f"Largest observed gaps: sync sample {1000 * sample_gap / hz:.1f} ms, "
          f"stock IRQ poll {1000 * poll_gap / hz:.1f} ms")
    if observed & 0x20:
        print(f"FIFO fallback matches {observed >> 8}")
    if not source:
        print("No MDC candidate captured yet.")
        return

    def elapsed(tick, present):
        if not present:
            return "—"
        delta = (tick - sync + (1 << 31)) % (1 << 32) - (1 << 31)
        return f"{1000 * delta / hz:+.1f} ms"

    source_label = {1: "sync latch", 2: "sync IRQ", 3: "coalesced sync and finish IRQ", 4: "verified sync header", 5: "first FIFO word", 6: "DOS 1200 Hz tone", 7: "DOS 1800 Hz tone"}.get(source, "unknown source")
    print(f"Most recent burst: {source_label}; times relative to first candidate")
    for label, tick, present in (
        ("RX ready", ready, True), ("Stock AF request", audio_open, bool(audio_open)),
        ("FM audio blocked", muted, bool(blocked)), ("Hold ended", restored, bool(restored) and not (state & 0x100)),
    ):
        print(f"  {label:17} {elapsed(tick, present)}")
    end_reason = {
        1: "hold elapsed", 2: "left receive mode", 3: "retuned", 4: "battery-save sleep",
        5: "stock tone generator took over", 6: "modem configuration changed",
        7: "replaced by a newer match",
    }.get(state >> 10)
    if end_reason:
        print(f"  End reason        {end_reason}")
    print(f"IRQ vector 0x{vector:04x} | AF mode at detection {(af_before >> 8) & 15}")


def report_mdc_frames(frame):
    size = MDC_CAPTURE_RESPONSE_SIZE
    body = response_body(frame, size)
    header, length, command, kind, _, _ = MDC_CAPTURE_HEADER.unpack_from(body)
    if not header.startswith(b"RDTP") or (length, command, kind) != (size - 14, COMMAND, 3):
        raise ValueError("Expected Tempest MDC frame capture")

    captures = list(MDC_CAPTURE.iter_unpack(body[MDC_CAPTURE_HEADER.size:]))
    if not any(hz for hz, *_ in captures):
        print("No MDC frames captured since boot.")
    for hz, tick, sequence, vector, *data in captures:
        if not hz:
            continue
        words = data[:8]
        unit_id, result, payload_words = data[8:]
        if result & 1:
            outcome = f"MDC:{unit_id:04X}" + ("" if result & 2 else "?")
        elif result & 2:
            outcome = "valid CRC, no recognized PTT ID"
        elif result & 4:
            outcome = "CRC failed"
        else:
            outcome = "no decode result"
        if result & 8:
            outcome += " (payload realigned)"
        print(f"Frame {sequence} | {hz / 1_000_000:.5f} MHz | tick {tick} | IRQ 0x{vector:04X} | {outcome}")
        if payload_words == 7:
            print("  FIFO payload " + " ".join(f"{word:04X}" for word in words[:payload_words]))
            print(f"  FSK sync IRQ {'seen' if vector & 2 else 'unseen'} | "
                  f"words drained before finish {words[7]}/{payload_words}")
        else:
            print("  FIFO " + " ".join(f"{word:04X}" for word in words))
            suffix = "matches expected pattern" if words[0] in (0x5866, 0xA799) else "differs from expected pattern"
            print(f"  First word {words[0]:04X} {suffix}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("port", help="Programming cable port, such as /dev/cu.usbserial-130")
    parser.add_argument("action", choices=ACTIONS)
    args = parser.parse_args()
    try:
        import serial
    except ImportError:
        parser.exit(1, "Install pyserial in the Python environment running this tool.\n")
    action = ACTIONS[args.action]
    try:
        with serial.Serial(args.port, 115200, timeout=2, write_timeout=2) as port:
            port.reset_input_buffer()
            port.write(encode(action))
            if action == ACTIONS["mdc"]:
                report_mdc(read_mdc(port))
                return
            if action == ACTIONS["mdc-frames"]:
                report_mdc_frames(read_mdc(port, MDC_CAPTURE_RESPONSE_SIZE))
                return
            result, band, state, hz = decode(port.read(RESPONSE.size + 3), action)
    except (OSError, ValueError) as error:
        parser.exit(1, f"{error}\n")
    if result:
        parser.exit(1, {1: "Radio busy or off the standby screen.\n",
                        2: "Radio key queue full.\n"}.get(result, "Unsupported action.\n"))
    if action:
        print("Channel step queued")
    else:
        vfo = "ABC"[band] if band < 3 else "?"
        mode = {0: "idle", 1: "RX", 2: "TX"}.get(state, "unavailable")
        print(f"VFO {vfo} | {hz / 1_000_000:.5f} MHz | {mode}")


if __name__ == "__main__":
    main()
