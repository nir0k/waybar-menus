"""Runs `waybar-menus bluetooth status` against a fake sound server and checks when it changes the
default devices. Run as: dbus-run-session --config-file=tests/bluetooth/dbus.conf --
python3 -I test_autoswitch_process.py <program>"""

import fcntl
import os
import subprocess
import sys
import tempfile
import time

# The isolated interpreter does not look next to the script on its own.
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.dont_write_bytecode = True

import fake_pulse  # noqa: E402

CARD = "bluez_card.AA_BB"
SINK = "bluez_output.AA_BB.1"
SOURCE = "bluez_input.AA:BB"
# How long a change is given to happen before it counts as absent, in seconds.
QUIET = 1.0


def wait(condition, what):
    """Waits until the condition holds."""
    deadline = time.monotonic() + 10
    while not condition():
        if time.monotonic() > deadline:
            sys.exit(f"FAIL: timed out waiting for {what}")
        time.sleep(0.02)


class Test:
    """One session: a fake sound server, a private runtime directory and the status processes."""

    def __init__(self, program, work):
        self.program = program
        self.run = os.path.join(work, "run")
        self.config = os.path.join(work, "config", "waybar-menus")
        os.makedirs(self.run, mode=0o700)
        os.makedirs(self.config)
        # Only these variables are passed on, so the sound server of the session is unreachable.
        self.env = {"HOME": work, "XDG_RUNTIME_DIR": self.run, "XDG_CONFIG_HOME": os.path.join(work, "config"),
                    "XDG_DATA_HOME": os.path.join(work, "data"), "LANG": "C.UTF-8", "LC_ALL": "C.UTF-8",
                    "DBUS_SYSTEM_BUS_ADDRESS": os.environ["DBUS_SESSION_BUS_ADDRESS"],
                    "WAYBAR_MENUS_RFKILL_DEVICE": os.path.join(work, "rfkill"),
                    "WAYBAR_MENUS_RFKILL_SYSFS": work}
        self.sound = fake_pulse.FakePulse(self.run)
        self.sound.add("sinks", name="alsa_output.speakers")
        self.sound.add("sources", name="alsa_input.webcam")
        self.sound.add("clients", name="player")
        self.player = None
        self.processes = []
        self.headset = []

    def settings(self, content):
        """Replaces the settings file."""
        path = os.path.join(self.config, "settings.ini")
        with open(path + ".new", "w") as file:
            file.write(content)
        os.replace(path + ".new", path)

    def start(self):
        """Starts one status process, as one bar does."""
        process = subprocess.Popen([self.program, "bluetooth", "status"], env=self.env, stdout=subprocess.DEVNULL)
        self.processes.append(process)
        return process

    def connect(self, sink=True, source=True):
        """Adds the card of the headset and, unless they are late, its nodes."""
        self.headset = [("cards", self.sound.add("cards", name=CARD))]
        if sink:
            self.add_sink()
        if source:
            self.headset.append(("sources", self.sound.add("sources", name=SOURCE)))

    def add_sink(self, name=SINK):
        """Adds the output node of the headset."""
        self.headset.append(("sinks", self.sound.add("sinks", name=name)))

    def disconnect(self):
        """Removes the card and the nodes of the headset."""
        for kind, index in reversed(self.headset):
            self.sound.remove(kind, index)
        self.headset = []
        time.sleep(0.2)

    def expect(self, what, calls):
        """Fails unless exactly these changes are made."""
        wait(lambda: len(self.sound.calls) >= len(calls), what)
        time.sleep(QUIET)
        actual = self.sound.take_calls()
        if sorted(actual) != sorted(calls):
            sys.exit(f"FAIL: {what}\nexpected: {calls}\nactual: {actual}")
        print("ok:", what)

    def scenarios(self):
        """The cases of the feature, in one login session."""
        # Streams: one of an application and one internal stream without a client.
        client = next(iter(self.sound.objects["clients"]))
        speakers = next(iter(self.sound.objects["sinks"]))
        self.player = self.sound.add("sink_inputs", client=client, sink=speakers)
        self.sound.add("sink_inputs", client=fake_pulse.INVALID, sink=speakers)
        switched = [("sink", SINK), ("source", SOURCE), ("move", self.player, SINK)]

        # The former script, still running after an upgrade, holds the same lock.
        lock = open(os.path.join(self.run, "bluetooth-audio-autoswitch.lock"), "w")
        fcntl.flock(lock, fcntl.LOCK_EX)
        first = self.start()
        time.sleep(QUIET)
        if self.sound.accepted != 0:
            sys.exit("FAIL: nothing may be watched while the lock is held")
        lock.close()
        wait(lambda: self.sound.accepted == 1, "the first connection")
        self.expect("nothing without a headset", [])

        # A hidden bar module still switches.
        self.settings("[bluetooth]\nbar=false\n")
        self.connect()
        self.expect("a connection switches output, input and playing streams", switched)

        self.sound.add("sinks", name="alsa_output.hdmi")
        self.expect("a later event keeps the user's choice", [])

        sink = self.headset.pop(1)
        self.sound.remove(*sink)
        time.sleep(0.2)
        self.add_sink("bluez_output.AA_BB.2")
        self.expect("a profile change is not a connection", [])

        second = self.start()
        time.sleep(QUIET)
        if self.sound.accepted != 1:
            sys.exit("FAIL: a second process must not watch the sound server")
        first.terminate()
        first.wait()
        wait(lambda: self.sound.accepted == 2, "the second process to take over")
        self.expect("taking over does not switch again", [])

        self.sound.drop_clients()
        wait(lambda: self.sound.accepted >= 3, "the reconnection to the server")
        self.expect("a lost server is not a disconnected headset", [])
        self.disconnect()
        self.connect()
        self.expect("the same process switches after the server returned", switched)

        second.kill()
        second.wait()
        accepted = self.sound.accepted
        third = self.start()
        wait(lambda: self.sound.accepted > accepted, "a new process")
        self.expect("a restart does not switch again", [])

        self.disconnect()
        self.connect()
        self.expect("a reconnection switches again", switched)

        self.disconnect()
        self.connect(sink=False, source=False)
        self.expect("a card without nodes changes nothing yet", [])
        self.add_sink()
        self.expect("a late output is applied", [("sink", SINK), ("move", self.player, SINK)])
        self.headset.append(("sources", self.sound.add("sources", name=SOURCE)))
        self.expect("a late input is applied", [("source", SOURCE)])

        third.terminate()
        third.wait()
        self.disconnect()
        accepted = self.sound.accepted
        self.start()
        wait(lambda: self.sound.accepted > accepted, "a new process")
        time.sleep(QUIET)
        self.connect()
        self.expect("a headset connected after a restart is new", switched)

        self.settings("[bluetooth]\naudio-switch=false\n")
        self.disconnect()
        self.connect()
        self.expect("switched off, a connection changes nothing", [])
        self.settings("[bluetooth]\naudio-switch=true\n")
        self.sound.add("sinks", name="alsa_output.usb")
        self.expect("switching on leaves a connected headset alone", [])
        self.disconnect()
        self.connect()
        self.expect("switched on again without a restart", switched)

    def stop(self):
        """Ends the processes the test started."""
        for process in self.processes:
            if process.poll() is None:
                process.kill()
                process.wait()


def main():
    """Runs the scenarios against the program given on the command line."""
    with tempfile.TemporaryDirectory() as work:
        test = Test(os.path.abspath(sys.argv[1]), work)
        try:
            test.scenarios()
        finally:
            test.stop()
    print("PASS")


main()
