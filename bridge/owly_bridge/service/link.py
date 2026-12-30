# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""The line to the device, over Bluetooth or a cable: JSON, one message a line."""

import asyncio
import json

from owly_bridge.choice import chosen_code, keep_code, owly_code, owly_name, owlys_in_range, pick_owly
from owly_bridge.service.wire import wire_line

NUS_RX = "6e400002-b5a3-f393-e0a9-e50e24dcca9e"  # the Nordic UART service, which many Bluetooth tools know
NUS_TX = "6e400003-b5a3-f393-e0a9-e50e24dcca9e"


class Link:
    def __init__(self, heard, up, down):
        """heard(message) for each one the device sends; await up() when it is there, and down() when it has gone."""
        self.heard, self.up, self.down = heard, up, down
        self.write = None  # async function(bytes) while the device is connected
        self.rest = b""  # the start of a line whose end has not come yet
        self.lock = None  # one message at a time; made on first use, inside the loop
        self.named = ""  # the Owlys in range last printed

    async def send(self, message):
        """True if it went."""
        if not self.write:
            return False
        try:
            self.lock = self.lock or asyncio.Lock()  # before Python 3.10 a lock is tied to its loop
            async with self.lock:
                write = self.write  # the link can drop while we wait our turn
                if not write:
                    return False
                await write(wire_line(message))
            return True
        except Exception as error:  # dropped mid-write, which each system says in its own way
            print("send failed:", error)
            return False

    def feed(self, chunk):
        """Bytes from the device, in pieces of any size."""
        *lines, self.rest = (self.rest + chunk).split(b"\n")
        for line in lines:
            try:
                message = json.loads(line)
            except ValueError:
                continue
            if isinstance(message, dict):
                self.heard(message)

    async def bluetooth(self):
        """Stay connected to the Owly that is yours, for as long as the program runs."""
        while True:
            try:
                code = chosen_code()
                device, name = await self.find(code)
                if device:
                    await self.stay(device, name, code)
            except Exception as error:  # each system's Bluetooth fails in its own ways: say so, and try again
                print("bluetooth:", error)
                print(
                    "If this is a pairing or authentication error, pair the device in your "
                    "system's Bluetooth settings first (see README)."
                )
                await asyncio.sleep(5)

    async def find(self, code):
        """(device, name) of the Owly to talk to, or (None, None). Without a code there must be only one in range."""
        if code:  # answers as soon as yours is heard
            from bleak import BleakScanner

            device = await BleakScanner.find_device_by_filter(
                lambda d, adv: owly_code(owly_name(d, adv)) == code, timeout=10
            )
            return device, (device.name or "Owly") if device else None
        owlys = await owlys_in_range()
        name = pick_owly(sorted(owlys), "")
        names = ", ".join(sorted(owlys))
        if name is None and len(owlys) > 1 and names != self.named:
            self.named = names
            print(f"Several Owlys in range: {names}. Choose yours: owly.py device CODE")
        return owlys.get(name), name

    async def stay(self, device, name, code):
        """Connect, and return when the link drops."""
        from bleak import BleakClient

        gone = asyncio.Event()
        try:
            async with BleakClient(device, disconnected_callback=lambda _: gone.set()) as client:
                # Encrypted characteristic: the first time, the OS asks for the passkey.
                await client.start_notify(NUS_TX, lambda _, data: self.feed(bytes(data)))
                rx = client.services.get_characteristic(NUS_RX)

                async def write(data):
                    size = max(20, rx.max_write_without_response_size)
                    for i in range(0, len(data), size):
                        await client.write_gatt_char(rx, data[i : i + size], response=True)

                self.write = write
                print("connected to", name or device.name)
                if not code:
                    keep_code(owly_code(name))  # it paired, so it is yours
                await self.up()
                await gone.wait()
                print("disconnected")
        finally:
            self.write, self.rest = None, b""
            self.down()

    async def usb(self, port):
        """The same messages over the USB cable, for testing without Bluetooth."""
        import serial  # pyserial

        cable = serial.Serial()
        cable.port, cable.baudrate, cable.timeout = port, 115200, 0.1
        cable.dtr = cable.rts = False  # do not reset the board on open
        cable.open()

        async def write(data):
            cable.write(data)

        self.write = write
        print("connected over USB", port)
        await self.up(testing=True)
        while True:
            chunk = await asyncio.to_thread(cable.read, 256)
            if chunk:
                self.feed(chunk)
