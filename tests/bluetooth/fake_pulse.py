"""A fake sound server for tests: the part of the PulseAudio native protocol that a client needs
to list devices, follow changes, set defaults and move streams. No audio and no real devices."""

import os
import socket
import struct
import threading

# Protocol version offered to clients: the oldest one that has cards.
VERSION = 15
INVALID = 0xFFFFFFFF

ERROR, REPLY, AUTH, SET_CLIENT_NAME = 0, 2, 8, 9
GET_SERVER_INFO, SUBSCRIBE = 20, 35
SET_DEFAULT_SINK, SET_DEFAULT_SOURCE = 44, 45
SUBSCRIBE_EVENT, MOVE_SINK_INPUT = 66, 67

# Collection name: (command for one object, command for the list, event facility).
KINDS = {
    "sinks": (21, 22, 0),
    "sources": (23, 24, 1),
    "modules": (25, 26, 4),
    "clients": (27, 28, 5),
    "sink_inputs": (29, 30, 2),
    "source_outputs": (31, 32, 3),
    "cards": (88, 89, 9),
}


def u32(value):
    """Encodes an unsigned 32-bit value."""
    return b"L" + struct.pack(">I", value)


def text(value):
    """Encodes a string or a null string."""
    return b"N" if value is None else b"t" + value.encode() + b"\0"


def usec():
    """Encodes a zero duration."""
    return b"U" + bytes(8)


SPEC = b"a" + struct.pack(">BBI", 3, 2, 48000)
CHANNELS = b"m" + bytes([2, 1, 2])
VOLUME = b"v" + struct.pack(">BII", 2, 0x10000, 0x10000)


def proplist():
    """Encodes an empty property list."""
    return b"PN"


def encode(kind, index, item):
    """Encodes one object as the info structure of its kind."""
    if kind in ("sinks", "sources"):
        return b"".join([u32(index), text(item["name"]), text(item["name"]), SPEC, CHANNELS, u32(INVALID), VOLUME,
                         b"0", u32(INVALID), text(None), usec(), text("fake"), u32(0), proplist(), usec(),
                         b"V" + struct.pack(">I", 0x10000), u32(0), u32(65537), u32(INVALID)])
    if kind == "cards":
        return b"".join([u32(index), text(item["name"]), u32(INVALID), text("fake"), u32(0), text(None), proplist()])
    if kind == "clients":
        return b"".join([u32(index), text(item["name"]), u32(INVALID), text("fake"), proplist()])
    if kind == "sink_inputs":
        return b"".join([u32(index), text("stream"), u32(INVALID), u32(item["client"]), u32(item["sink"]), SPEC,
                         CHANNELS, VOLUME, usec(), usec(), text(None), text("fake"), b"0", proplist()])
    raise ValueError(kind)


class Reader:
    """Reads the tagged values of a request."""

    def __init__(self, data):
        self.data = data
        self.offset = 0

    def number(self):
        """Returns the next unsigned 32-bit value."""
        assert self.data[self.offset:self.offset + 1] == b"L"
        value = struct.unpack_from(">I", self.data, self.offset + 1)[0]
        self.offset += 5
        return value

    def string(self):
        """Returns the next string, or None for a null one."""
        tag = self.data[self.offset:self.offset + 1]
        self.offset += 1
        if tag == b"N":
            return None
        assert tag == b"t"
        end = self.data.index(b"\0", self.offset)
        value = self.data[self.offset:end].decode()
        self.offset = end + 1
        return value


class FakePulse:
    """The server. `calls` records every change a client asked for."""

    def __init__(self, runtime_dir):
        self.lock = threading.RLock()
        self.objects = {kind: {} for kind in KINDS}
        self.next_index = 1
        self.default_sink = None
        self.default_source = None
        self.calls = []
        self.connections = []
        self.accepted = 0
        directory = os.path.join(runtime_dir, "pulse")
        os.makedirs(directory, mode=0o700, exist_ok=True)
        self.server = socket.socket(socket.AF_UNIX)
        self.server.bind(os.path.join(directory, "native"))
        self.server.listen()
        threading.Thread(target=self._accept, daemon=True).start()

    def add(self, kind, **item):
        """Adds an object, announces it and returns its index."""
        with self.lock:
            index = self.next_index
            self.next_index += 1
            self.objects[kind][index] = item
            self._announce(kind, 0x00, index)
        return index

    def remove(self, kind, index):
        """Removes an object and announces it."""
        with self.lock:
            del self.objects[kind][index]
            self._announce(kind, 0x20, index)

    def drop_clients(self):
        """Closes every connection, as a restart of the sound server does."""
        with self.lock:
            for connection in self.connections:
                connection.shutdown(socket.SHUT_RDWR)
            self.connections.clear()

    def take_calls(self):
        """Returns and forgets the recorded changes."""
        with self.lock:
            calls, self.calls = self.calls, []
        return calls

    def _announce(self, kind, change, index):
        """Sends a subscription event to every client."""
        payload = u32(SUBSCRIBE_EVENT) + u32(INVALID) + u32(KINDS[kind][2] | change) + u32(index)
        for connection in self.connections:
            self._send(connection, payload)

    def _send(self, connection, payload):
        """Writes one control packet."""
        try:
            connection.sendall(struct.pack(">IIIII", len(payload), INVALID, 0, 0, 0) + payload)
        except OSError:
            pass

    def _accept(self):
        """Serves every client in a thread of its own."""
        while True:
            connection, _ = self.server.accept()
            with self.lock:
                self.connections.append(connection)
                self.accepted += 1
            threading.Thread(target=self._serve, args=(connection,), daemon=True).start()

    def _serve(self, connection):
        """Answers the requests of one client until it leaves."""
        stream = connection.makefile("rb")
        try:
            while len(header := stream.read(20)) == 20:
                request = Reader(stream.read(struct.unpack(">I", header[:4])[0]))
                command, tag = request.number(), request.number()
                with self.lock:
                    reply = self._answer(command, request)
                    head = (ERROR if reply is None else REPLY)
                    self._send(connection, u32(head) + u32(tag) + (u32(19) if reply is None else reply))
        except OSError:
            pass

    def _answer(self, command, request):
        """Returns the body of the reply, or None for an unsupported request."""
        if command == AUTH:
            return u32(VERSION)
        if command == SET_CLIENT_NAME:
            return u32(0)
        if command == SUBSCRIBE:
            return b""
        if command == GET_SERVER_INFO:
            return b"".join([text("fake"), text("1"), text("user"), text("host"), SPEC, text(self.default_sink),
                             text(self.default_source), u32(0), CHANNELS])
        if command == SET_DEFAULT_SINK:
            self.default_sink = request.string()
            self.calls.append(("sink", self.default_sink))
            return b""
        if command == SET_DEFAULT_SOURCE:
            self.default_source = request.string()
            self.calls.append(("source", self.default_source))
            return b""
        if command == MOVE_SINK_INPUT:
            stream, sink, name = request.number(), request.number(), request.string()
            # The target is given by index or by name.
            if name is None:
                name = self.objects["sinks"][sink]["name"]
            self.calls.append(("move", stream, name))
            return b""
        for kind, (one, many, _) in KINDS.items():
            if command == many:
                return b"".join(encode(kind, index, item) for index, item in self.objects[kind].items())
            if command == one:
                index = request.number()
                item = self.objects[kind].get(index)
                return None if item is None else encode(kind, index, item)
        return None
