#!/usr/bin/env python3
"""Send console commands to a Buschfunk board and print the reply (stdlib only).

usage: python3 firmware/tools/bfcmd.py PORT SECONDS [CMD ...]
  Each CMD is sent, then the output is read for SECONDS (timestamped).
  Example: python3 firmware/tools/bfcmd.py /dev/ttyUSB0 3 /status /diagnose
  Without CMD it only listens for SECONDS. Do not use while pio device monitor holds the port.
  Also works with the MeshCore repeater CLI (commands without slash, e.g. "get radio").

usage: python3 firmware/tools/bfcmd.py PORT --fetch [NUMBER|alle] [DIR]
  Reads recordings off the device ("/aufzeichnung lesen") and saves each one as
  DIR/rec-<device>-<number>.txt (DIR defaults to logs/). Without NUMBER: the newest one.
"""
import os, re, sys, termios, time, select


def open_port(port):
    fd = os.open(port, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
    a = termios.tcgetattr(fd)
    a[0] = 0; a[1] = 0
    a[2] = termios.CS8 | termios.CREAD | termios.CLOCAL
    a[3] = 0
    a[4] = a[5] = termios.B115200
    termios.tcsetattr(fd, termios.TCSANOW, a)
    return fd


def send(fd, cmd):
    os.write(fd, (cmd + "\r\n").encode())   # CR for MeshCore repeaters, LF for Buschfunk


def lines(fd, idle):
    """Yields received lines until nothing arrives for `idle` seconds."""
    buf = b""
    last = time.time()
    while time.time() - last < idle:
        r, _, _ = select.select([fd], [], [], 0.2)
        if not r:
            continue
        try:
            buf += os.read(fd, 4096)
        except BlockingIOError:
            continue
        last = time.time()
        while b"\n" in buf:
            line, buf = buf.split(b"\n", 1)
            yield line.decode("utf-8", "replace").rstrip("\r")
    if buf:
        yield buf.decode("utf-8", "replace").rstrip("\r")


def pump(fd, t):
    end = time.time() + t
    while time.time() < end:
        for line in lines(fd, max(0.2, end - time.time())):
            print(time.strftime("%H:%M:%S"), line, flush=True)
            if time.time() >= end:
                break


def fetch(fd, which, outdir):
    os.makedirs(outdir, exist_ok=True)
    for _ in lines(fd, 0.5):   # drop whatever is pending
        pass
    send(fd, "/aufzeichnung lesen " + which)
    start = re.compile(r"^-- Aufzeichnung (\d+) Anfang")
    end = re.compile(r"^-- Aufzeichnung (\d+) Ende")
    device = re.compile(r"Gerät ([^,]+),")
    current, body, saved = None, [], 0
    for line in lines(fd, 10):
        m = start.match(line)
        if m:
            current, body = int(m.group(1)), []
            continue
        if current is None:
            print(line, flush=True)   # e.g. "-- Keine Aufzeichnungen auf dem Gerät."
            continue
        if end.match(line):
            name = "geraet"
            for b in body[:3]:
                d = device.search(b)
                if d:
                    name = re.sub(r"[^A-Za-z0-9_-]+", "_", d.group(1).strip())
                    break
            path = os.path.join(outdir, "rec-%s-%04d.txt" % (name, current))
            with open(path, "w", encoding="utf-8") as f:
                f.write("\n".join(body) + "\n")
            print("gespeichert: %s (%d Zeilen)" % (path, len(body)), flush=True)
            if not any("== Aufzeichnung beendet" in b for b in body[-3:]):
                print("   Hinweis: ohne Schlussblock – Strom weg oder Neustart während der Aufzeichnung",
                      flush=True)
            saved += 1
            current = None
            if which != "alle":
                break
            continue
        body.append(line)
    if current is not None:
        print("!! Aufzeichnung %d unvollständig (keine Endzeile)" % current, flush=True)
    return saved


def main():
    if len(sys.argv) < 3:
        print(__doc__)
        sys.exit(2)
    port = sys.argv[1]
    fd = open_port(port)
    try:
        if sys.argv[2] == "--fetch":
            which = sys.argv[3] if len(sys.argv) > 3 else ""
            outdir = sys.argv[4] if len(sys.argv) > 4 else "logs"
            sys.exit(0 if fetch(fd, which, outdir) > 0 else 1)
        secs, cmds = float(sys.argv[2]), sys.argv[3:]
        pump(fd, 0.5)
        for c in cmds or [""]:
            if c:
                print(time.strftime("%H:%M:%S"), ">>", c, flush=True)
                send(fd, c)
            pump(fd, secs)
    finally:
        os.close(fd)


if __name__ == "__main__":
    main()
