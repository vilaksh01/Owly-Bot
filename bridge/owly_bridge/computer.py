# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
"""How this computer is doing: its processor, memory and battery, asked of the system itself.

Each reader returns None for what the system will not say, and nothing is made up in its place. The processor and the
memory are read every few seconds, so no program is started for them.
"""

import ctypes
import re
import time
from pathlib import Path

from owly_bridge.system import OS_NAME, output

BATTERY_EVERY = 30  # seconds
HOST_CPU_LOAD_INFO, CPU_STATES, CPU_IDLE = 3, 4, 2  # of a Mac: <mach/host_info.h>, <mach/machine.h>


def percent(part, whole):
    return max(0, min(100, round(100 * part / whole))) if whole > 0 else None


# ---- the processor: (ticks at work, ticks in all) since the computer started ----
def linux_ticks(stat):
    """From /proc/stat. Waiting for a disk is not work, and what guests used is in `user` already."""
    first = stat.split("\n", 1)[0].split()
    if len(first) < 5 or first[0] != "cpu":
        return None
    ticks = [int(n) for n in first[1:9]]
    return sum(ticks) - sum(ticks[3:5]), sum(ticks)


def mac_ticks():
    system = ctypes.CDLL("/usr/lib/libSystem.B.dylib")
    system.mach_host_self.restype = ctypes.c_uint
    ticks, count = (ctypes.c_uint * CPU_STATES)(), ctypes.c_uint(CPU_STATES)
    host = system.mach_host_self()
    try:
        if system.host_statistics(ctypes.c_uint(host), HOST_CPU_LOAD_INFO, ticks, ctypes.byref(count)):
            return None
    finally:  # each call hands out the right to the port once more
        system.mach_port_deallocate(ctypes.c_uint.in_dll(system, "mach_task_self_"), ctypes.c_uint(host))
    return sum(ticks) - ticks[CPU_IDLE], sum(ticks)


def windows_ticks():
    idle, kernel, user = ctypes.c_ulonglong(), ctypes.c_ulonglong(), ctypes.c_ulonglong()
    if not ctypes.windll.kernel32.GetSystemTimes(ctypes.byref(idle), ctypes.byref(kernel), ctypes.byref(user)):
        return None
    whole = kernel.value + user.value  # the kernel's time has the idle time in it
    return whole - idle.value, whole


def ticks():
    if OS_NAME == "mac":
        return mac_ticks()
    return windows_ticks() if OS_NAME == "windows" else linux_ticks(Path("/proc/stat").read_text())


# ---- memory: the percentage that programs could not have. Files kept in it only to save time count as free ----
def linux_memory(meminfo):
    found = dict(re.findall(r"^(\w+):\s+(\d+)", meminfo, re.MULTILINE))
    if "MemAvailable" not in found:
        return None
    whole = int(found["MemTotal"])
    return percent(whole - int(found["MemAvailable"]), whole)


def mac_memory():
    free, size = ctypes.c_int(), ctypes.c_size_t(ctypes.sizeof(ctypes.c_int))
    system = ctypes.CDLL("/usr/lib/libSystem.B.dylib")
    if system.sysctlbyname(
        b"kern.memorystatus_level", ctypes.byref(free), ctypes.byref(size), None, ctypes.c_size_t(0)
    ):
        return None
    return percent(100 - free.value, 100)


def windows_memory():
    class Status(ctypes.Structure):
        _fields_ = [("size", ctypes.c_uint32), ("load", ctypes.c_uint32), ("rest", ctypes.c_uint64 * 7)]

    status = Status(size=ctypes.sizeof(Status))
    return status.load if ctypes.windll.kernel32.GlobalMemoryStatusEx(ctypes.byref(status)) else None


def memory():
    if OS_NAME == "mac":
        return mac_memory()
    return windows_memory() if OS_NAME == "windows" else linux_memory(Path("/proc/meminfo").read_text())


# ---- the battery: (percent, on its charger), None without one ----
def mac_battery(said):
    """From `pmset -g batt`."""
    found = re.search(r"InternalBattery.*?(\d+)%", said)
    return (int(found[1]), "'AC Power'" in said) if found else None


def linux_battery(folder=Path("/sys/class/power_supply")):
    """The computer's own: a mouse or a headset has the scope Device."""

    def read(path):
        try:
            return path.read_text().strip()
        except OSError:
            return ""

    for supply in sorted(folder.glob("*")):
        level = read(supply / "capacity")
        if read(supply / "type") == "Battery" and read(supply / "scope") != "Device" and level.isdigit():
            return min(100, int(level)), read(supply / "status") in ("Charging", "Full", "Not charging")
    return None


def windows_battery():
    class Power(ctypes.Structure):
        _fields_ = [(name, ctypes.c_ubyte) for name in ("line", "flag", "level", "saver")] + [
            ("left", ctypes.c_uint32),
            ("full", ctypes.c_uint32),
        ]

    power = Power()
    if not ctypes.windll.kernel32.GetSystemPowerStatus(ctypes.byref(power)) or power.level > 100:  # 255: unknown
        return None
    return None if power.flag & 128 else (power.level, power.line == 1)


def battery():
    if OS_NAME == "mac":
        return mac_battery(output(["pmset", "-g", "batt"]))
    return windows_battery() if OS_NAME == "windows" else linux_battery()


class Computer:
    """Reads one after the other: how busy the processor was is what changed since the last time."""

    def __init__(self):
        self.last = None
        self.power, self.power_at = None, None

    def read(self):
        """{"cpu", "mem", and with a battery "bat" and "chg"}, or None while there is nothing to compare with."""
        now, before = ticks(), self.last
        self.last = now
        full = memory()
        if self.power_at is None or time.monotonic() - self.power_at >= BATTERY_EVERY:
            self.power, self.power_at = battery(), time.monotonic()
        if not (now and before) or full is None:
            return None
        busy = percent(now[0] - before[0], now[1] - before[1])
        if busy is None:
            return None
        reading = {"cpu": busy, "mem": full}
        if self.power:
            reading["bat"], reading["chg"] = self.power[0], int(self.power[1])
        return reading
