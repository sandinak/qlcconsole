#!/usr/bin/env python3
"""A made-up cast for Live inputs: sends each singer's level as the mixer's app
does, so Voices can be rehearsed with no mixer in the room.

  tools/sing.py                               four people taking turns, to this computer
  tools/sing.py Elphaba Glinda Boq            your own cast, by name
  tools/sing.py --to 192.168.1.20 --port 53200
  tools/sing.py --scene duet|chorus|talk|gone
  tools/sing.py --seconds 30                  stop by itself

turns   one after another, a breath in every phrase, the next one's mic
        hearing them 18 dB down
duet    the first two together, then in turn
chorus  everybody, after a bar of the first alone
talk    nobody singing: low chatter that should light nobody
gone    turns, and every 8 seconds the mixer drops out for 4
"""
import argparse
import math
import random
import socket
import struct
import time


def text(s):
    b = s.encode() + b"\0"
    return b + b"\0" * (-len(b) % 4)


def message(channel, level, name):
    return text("/studiolive/line/%d" % channel) + text(",fs") + struct.pack(">f", level) + text(name)


def bundle(messages):
    out = text("#bundle") + struct.pack(">Q", 1)
    for m in messages:
        out += struct.pack(">i", len(m)) + m
    return out


def phrase(t):
    """A sung line: 2.6 s of voice, a 0.4 s breath, over and over; 0..1."""
    at = t % 3.0
    if at > 2.6:
        return 0.0
    return min(1.0, at / 0.12, (2.6 - at) / 0.2) * (0.86 + 0.1 * math.sin(t * 5.1))


def levels(scene, t, n):
    """Each one's level on the meter (60 dB), 0..1."""
    room = [0.10 + 0.05 * random.random() for _ in range(n)]
    voice = 0.82 * phrase(t)

    def sing(who):
        for i in who:
            room[i] = max(room[i], voice)
        for i in who:                               # the mic beside hears them, 18 dB down
            for j in (i - 1, i + 1):
                if 0 <= j < n and j not in who:
                    room[j] = max(room[j], voice - 0.30)

    if scene in ("turns", "gone"):
        sing([int(t / 6.0) % n])
    elif scene == "duet":
        part = int(t / 6.0) % 3
        sing([0, 1][:n] if part == 0 else [min(part - 1, n - 1)])
    elif scene == "chorus":
        sing(range(n) if t % 12.0 > 3.0 else [0])
    else:
        room = [r + 0.12 * random.random() for r in room]
    return room


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("cast", nargs="*", default=["Elphaba", "Glinda", "Fiyero", "Nessa"])
    p.add_argument("--to", default="127.0.0.1")
    p.add_argument("--port", type=int, default=53200)
    p.add_argument("--scene", choices=["turns", "duet", "chorus", "talk", "gone"], default="turns")
    p.add_argument("--seconds", type=float, default=0.0, help="stop after this long (0: until Ctrl-C)")
    a = p.parse_args()
    out = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    began = time.monotonic()
    said = None
    print("Sending %d mics to %s, port %d. Ctrl-C stops." % (len(a.cast), a.to, a.port))
    try:
        while True:
            t = time.monotonic() - began
            if a.seconds and t > a.seconds:
                break
            if a.scene != "gone" or t % 12.0 < 8.0:
                now = levels(a.scene, t, len(a.cast))
                packet = [message(i + 1, v, n) for i, (v, n) in enumerate(zip(now, a.cast))]
                for i in range(0, len(packet), 16):
                    try:
                        out.sendto(bundle(packet[i:i + 16]), (a.to, a.port))
                    except ConnectionRefusedError:
                        pass                        # nobody listens there yet
                top = max(now)
                up = ", ".join(n for v, n in zip(now, a.cast) if v >= 0.45 and v > top - 0.25) or "nobody"
            else:
                up = "(the mixer is gone)"
            if up != said:
                print("%6.1f s  %s" % (t, up), flush=True)
                said = up
            time.sleep(0.04)
    except KeyboardInterrupt:
        pass


if __name__ == "__main__":
    main()
