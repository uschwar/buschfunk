#!/usr/bin/env python3
"""Receive-only frequency scan of a Buschfunk board (stdlib only).

usage: python3 firmware/tools/freqscan.py PORT NAME OFFSETS [MIN_S MAX_S NEED]
  PORT     serial port, e.g. /dev/ttyUSB0
  NAME     device name as shown by /status; the scan aborts if another board answers
  OFFSETS  comma-separated offsets in kHz from 869.618 MHz, e.g. 0,5,10,15,1,2,3,4,16,17
  MIN_S    minimum dwell per step in seconds (default 240)
  MAX_S    maximum dwell per step in seconds (default 1200)
  NEED     stop a step early once this many packets (heard + broken) arrived (default 4)

The board only listens: no packet is sent. For every step the script sets
"/funk <f> 62.5 8 8", counts heard and broken (CRC) packets from /diagnose and prints one line:
  OK       packets heard, none broken      -> inside the window
  PARTIAL  heard and broken                -> at the edge
  FAIL     only broken packets             -> outside the window
  NODATA   nothing at all (no traffic, or far outside)
At the end it restores "/funk standard". The frequency correction (/korrektur) stays untouched,
so run the scan with correction 0 or add it to the offsets mentally.
See docs/COMMUNITY-NETZ.md, section "Frequenzabgleich".
"""
import os
import re
import select
import sys
import termios
import time

NOMINAL_MHZ = 869.618


def open_port(port):
    fd = os.open(port, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
    a = termios.tcgetattr(fd)
    a[4] = a[5] = termios.B115200
    a[3] &= ~(termios.ICANON | termios.ECHO)
    a[0] &= ~(termios.ICRNL | termios.IXON)
    a[1] &= ~termios.OPOST
    termios.tcsetattr(fd, termios.TCSANOW, a)
    return fd


def read_for(fd, seconds):
    data = b''
    end = time.time() + seconds
    while time.time() < end:
        r, _, _ = select.select([fd], [], [], 0.1)
        if r:
            try:
                data += os.read(fd, 4096)
            except BlockingIOError:
                pass
    return data.decode(errors='replace')


def command(fd, text, wait=2.0):
    os.write(fd, (text + "\r\n").encode())
    return read_for(fd, wait)


def counters(fd):
    d = command(fd, "/diagnose")
    heard = re.search(r'Gehört: (\d+)', d)
    broken = re.search(r'Prüfsumme falsch\): (\d+)', d)
    return (int(heard.group(1)) if heard else 0), (int(broken.group(1)) if broken else 0)


def main():
    if len(sys.argv) < 4:
        print(__doc__)
        sys.exit(2)
    port, name = sys.argv[1], sys.argv[2]
    offsets = [float(x) for x in sys.argv[3].split(',')]
    min_s, max_s, need = (240.0, 1200.0, 4)
    if len(sys.argv) > 6:
        min_s, max_s, need = float(sys.argv[4]), float(sys.argv[5]), int(sys.argv[6])

    fd = open_port(port)
    read_for(fd, 1)
    m = re.search(r'Name: (\S+)', command(fd, "/status"))
    if not m or m.group(1) != name:
        print("Abbruch: erwartet", name, "– gemeldet:", m.group(1) if m else "nichts")
        sys.exit(1)
    command(fd, "/log an", 1)
    try:
        for off in offsets:
            freq = NOMINAL_MHZ + off / 1000.0
            command(fd, "/funk %.4f 62.5 8 8" % freq)
            h0, e0 = counters(fd)
            t0 = time.time()
            snrs = []
            while True:
                for line in read_for(fd, 30).splitlines():
                    if 'Funk <<' in line:
                        s = re.search(r'SNR (-?[\d.]+)', line)
                        if s:
                            snrs.append(float(s.group(1)))
                h1, e1 = counters(fd)
                dt = time.time() - t0
                if (dt >= min_s and (h1 - h0) + (e1 - e0) >= need) or dt >= max_s:
                    break
            heard, broken = h1 - h0, e1 - e0
            if heard and not broken:
                verdict = 'OK'
            elif heard:
                verdict = 'PARTIAL'
            elif broken:
                verdict = 'FAIL'
            else:
                verdict = 'NODATA'
            snr = "%.1f" % (sum(snrs) / len(snrs)) if snrs else "-"
            print("%s %s %+5.1f kHz  gehört %2d  kaputt %2d  SNR %5s  %4ds  %s"
                  % (time.strftime('%H:%M'), name, off, heard, broken, snr, int(dt), verdict),
                  flush=True)
    finally:
        print(command(fd, "/funk standard").strip().splitlines()[-1], flush=True)
        os.close(fd)


if __name__ == '__main__':
    main()
