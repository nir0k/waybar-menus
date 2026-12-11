#!/usr/bin/env python3
"""A virtual pointer and keyboard for the isolated demo.

A headless sway has no input devices, so this client creates them through the wlroots virtual
pointer and virtual keyboard protocols and keeps them for the life of the demo. It speaks the
Wayland wire protocol itself and needs only the standard library. It reads commands, one a line,
from a FIFO: `click X Y`, `key escape|return|tab|space`, `type DIGITS`.

Usage: demo_input.py <fifo> <width> <height>, with XDG_RUNTIME_DIR and WAYLAND_DISPLAY set to
the demo session.
"""

import array
import os
import socket
import struct
import sys
import time

KEYS = {"escape": 1, "1": 2, "2": 3, "3": 4, "4": 5, "5": 6, "6": 7, "7": 8, "8": 9, "9": 10, "0": 11,
        "tab": 15, "return": 28, "space": 57}
SYMBOLS = {"ESC": (9, "Escape"), "TAB": (23, "Tab"), "RTRN": (36, "Return"), "SPCE": (65, "space"),
           **{f"AE{i:02d}": (9 + i, str(i % 10)) for i in range(1, 11)}}


class Wayland:
    """The few requests of the protocol the two devices need."""

    def __init__(self):
        """Connect to the display and find the globals."""
        self.sock = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
        self.sock.connect(os.path.join(os.environ["XDG_RUNTIME_DIR"], os.environ["WAYLAND_DISPLAY"]))
        # Id 1 is the display; ids of a client follow without gaps.
        self.next_id = 1
        self.globals = {}
        self.data = b""
        self.registry = self.new_id()
        self.send(1, 1, struct.pack("=I", self.registry))
        self.roundtrip()

    def new_id(self):
        """Return an unused object id."""
        self.next_id += 1
        return self.next_id

    def send(self, obj, opcode, payload=b"", fd=None):
        """Send one request, with a file descriptor when given."""
        message = struct.pack("=II", obj, (8 + len(payload)) << 16 | opcode) + payload
        ancillary = [] if fd is None else [(socket.SOL_SOCKET, socket.SCM_RIGHTS, array.array("i", [fd]))]
        self.sock.sendmsg([message], ancillary)

    def roundtrip(self):
        """Read events until the server answered a sync, collecting the globals."""
        callback = self.new_id()
        self.send(1, 0, struct.pack("=I", callback))
        while True:
            while len(self.data) >= 8:
                obj, word = struct.unpack_from("=II", self.data)
                size, opcode = word >> 16, word & 0xFFFF
                if len(self.data) < size:
                    break
                body, self.data = self.data[8:size], self.data[size:]
                if obj == callback:
                    return
                if obj == 1 and opcode == 0:
                    sys.exit(f"protocol error: {body[12:]!r}")
                if obj == self.registry and opcode == 0:
                    name, length = struct.unpack_from("=II", body)
                    interface = body[8:8 + length - 1].decode()
                    version = struct.unpack_from("=I", body, 8 + (length + 3 & ~3))[0]
                    self.globals[interface] = (name, version)
            self.data += self.sock.recv(4096)

    def bind(self, interface):
        """Bind the first version of a global."""
        name, _ = self.globals[interface]
        text = interface.encode() + b"\0"
        obj = self.new_id()
        padded = text.ljust(len(text) + 3 & ~3, b"\0")
        self.send(self.registry, 0, struct.pack("=II", name, len(text)) + padded + struct.pack("=II", 1, obj))
        return obj


def keymap_fd():
    """Return a memory file with a keymap of the few keys, and its size."""
    codes = "".join(f"<{name}> = {code};" for name, (code, _) in SYMBOLS.items())
    keys = "".join(f"key <{name}> {{ [ {symbol} ] }};" for name, (_, symbol) in SYMBOLS.items())
    text = ('xkb_keymap { xkb_keycodes "demo" { minimum = 8; maximum = 255; %s }; xkb_types { include "complete" }; '
            'xkb_compatibility { include "complete" }; xkb_symbols "demo" { %s }; };' % (codes, keys)).encode() + b"\0"
    fd = os.memfd_create("keymap")
    os.write(fd, text)
    return fd, len(text)


def main():
    """Create the devices and follow the FIFO."""
    fifo, width, height = sys.argv[1], int(sys.argv[2]), int(sys.argv[3])
    wayland = Wayland()
    seat = wayland.bind("wl_seat")
    pointers = wayland.bind("zwlr_virtual_pointer_manager_v1")
    keyboards = wayland.bind("zwp_virtual_keyboard_manager_v1")
    pointer = wayland.new_id()
    wayland.send(pointers, 0, struct.pack("=II", seat, pointer))
    wayland.roundtrip()
    keyboard = wayland.new_id()
    wayland.send(keyboards, 0, struct.pack("=II", seat, keyboard))
    wayland.roundtrip()
    fd, size = keymap_fd()
    wayland.send(keyboard, 0, struct.pack("=II", 1, size), fd)
    wayland.roundtrip()
    print("ready", flush=True)

    def now():
        """Milliseconds for the event timestamps."""
        return int(time.monotonic() * 1000) & 0xFFFFFFFF

    def key(name):
        """Press and release one key."""
        for state in (1, 0):
            wayland.send(keyboard, 1, struct.pack("=III", now(), KEYS[name], state))
            wayland.roundtrip()
            time.sleep(0.02)

    while True:
        with open(fifo) as commands:
            for line in commands:
                words = line.split()
                if words[:1] == ["click"]:
                    wayland.send(pointer, 1, struct.pack("=IIIII", now(), int(words[1]), int(words[2]), width, height))
                    wayland.send(pointer, 4)
                    wayland.roundtrip()
                    time.sleep(0.1)
                    for state in (1, 0):
                        wayland.send(pointer, 2, struct.pack("=III", now(), 0x110, state))
                        wayland.send(pointer, 4)
                        wayland.roundtrip()
                        time.sleep(0.05)
                elif words[:1] == ["key"]:
                    key(words[1])
                elif words[:1] == ["type"]:
                    for digit in words[1]:
                        key(digit)


if __name__ == "__main__":
    main()
