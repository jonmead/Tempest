#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Control the HA1UV channel and inspect its MDC receiver over USB."""
import argparse
import struct

REQUEST = struct.Struct("<12sHBBHH4sB")
RESPONSE = struct.Struct("<12sHBBHH4BI")
MDC_RESPONSE = struct.Struct("<12sHBBHH7I3H2B9H2x4H")
ACTIONS = {"status": 0, "next": 1, "previous": 2, "mdc": 3}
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


def response_body(frame, response):
    body = frame[:-3]
    if len(body) != response.size or frame[-3:] != crc(body) + b"\xff":
        raise ValueError("No valid Tempest USB response")
    return body


def decode(frame, action):
    body = response_body(frame, RESPONSE)
    header, size, command, kind, _, _, actual, result, band, state, hz = RESPONSE.unpack(body)
    if not header.startswith(b"RDTP") or (size, command, kind, actual) != (14, COMMAND, 3, action):
        raise ValueError("The response is from a different command or firmware")
    return result, band, state, hz


def mdc_crc_ok(data):
    value = 0
    for byte in data[:4]:
        value ^= byte
        for _ in range(8):
            value = (value >> 1) ^ (0x8408 if value & 1 else 0)
    return (value ^ 0xffff) == (data[4] | data[5] << 8)


def decode_mdc_words(words, negative):
    """Recheck the captured data and try the UV-K5 reference's syndrome correction."""
    bit = 1
    data = bytearray(14)
    for i in range(112):
        word = words[i // 16] ^ (0 if negative else 0xffff)
        bit ^= (word >> ((i & 8) | (7 - i % 8))) & 1
        j = (i % 16) * 7 + i // 16
        data[j // 8] |= bit << (j % 8)
    if mdc_crc_ok(data):
        return data, False

    # Syndrome taps and correction mask from Bryantdl7's UV-K5 MDC1200 reference.
    register = syndrome = 0
    for i in range(7):
        source = data[i]
        for k in range(8):
            register = (register << 1) | ((source >> k) & 1)
            parity = (register ^ (register >> 2) ^ (register >> 5) ^ (register >> 6)) & 1
            syndrome = (syndrome << 1) | (parity ^ ((data[i+7] >> k) & 1))
            if (syndrome & 0xa6).bit_count() >= 3:
                index = 8 * i + k - 7
                if index >= 0:
                    data[index // 8] ^= 1 << (index % 8)
                syndrome ^= 0xa6
    return (data, True) if mdc_crc_ok(data) else (None, False)


def report_mdc(frame):
    body = response_body(frame, MDC_RESPONSE)
    values = MDC_RESPONSE.unpack(body)
    header, size, command, kind = values[:4]
    if not header.startswith(b"RDTP") or (size, command, kind) != (MDC_RESPONSE.size - 14, COMMAND, 3):
        raise ValueError("The response is from a different command or firmware")
    ready, audio_open, sync, muted, first_word, received, restore = values[6:13]
    vector, af_before, af_after, source, word_count = values[13:18]
    payload = values[18:25]
    sample_gap, poll_gap, hz, observed, counts, state = values[25:]
    if not hz:
        raise ValueError("The radio did not report a clock rate")
    print(f"MDC bursts {counts & 255} | frames {counts >> 8} | IDs {state & 255}")
    print(f"Poll {(observed >> 2) & 1} | RX {(observed >> 1) & 1} | "
          f"IRQ {observed & 1} | Sync {(observed >> 3) & 1}")
    print(f"Largest observed gaps: sync sample {1000 * sample_gap / hz:.1f} ms, "
          f"stock IRQ poll {1000 * poll_gap / hz:.1f} ms")
    if not source:
        print("No hardware sync captured yet.")
        return

    def elapsed(tick):
        if not tick:
            return "—"
        delta = (tick - sync + (1 << 31)) % (1 << 32) - (1 << 31)
        return f"{1000 * delta / hz:+.1f} ms"

    source_label = {1: "sync latch", 2: "sync IRQ", 3: "frame-finished IRQ"}.get(source & 0x7f, "unknown source")
    print(f"Most recent burst: {source_label}; times relative to first observed sync")
    for label, tick in (("RX ready", ready), ("Stock AF request", audio_open),
                        ("Mute readback", muted), ("FIFO drain starts", first_word if word_count else 0),
                        ("FIFO drain ends", received if word_count else 0), ("AF restore", restore)):
        print(f"  {label:17} {elapsed(tick)}")
    print(f"IRQ vector 0x{vector:04x} | AF mode {(af_before >> 8) & 15} → {(af_after >> 8) & 15}")
    if word_count == len(payload):
        print("FIFO " + " ".join(f"{word:04x}" for word in payload))
        data, corrected = decode_mdc_words(payload, bool(source & 0x80))
        if data is None:
            print("Offline CRC failed after syndrome correction.")
        else:
            correction = " after syndrome correction" if corrected else ""
            print(f"Offline CRC valid{correction} | op 0x{data[0]:02x} | "
                  f"arg 0x{data[1]:02x} | unit {data[2]:02X}{data[3]:02X}")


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
                report_mdc(port.read(MDC_RESPONSE.size + 3))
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
