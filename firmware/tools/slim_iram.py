# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
# Wi-Fi and Bluetooth together need a little more instruction RAM than the ESP32 has.
# This places the ring-buffer library in flash (ESP-IDF's RINGBUF_PLACE_FUNCTIONS_INTO_FLASH
# option; none of our interrupt handlers run while flash is being written) by giving the
# linker a patched copy of the framework's sections.ld.
import os

Import("env")

framework = env.PioPlatform().get_package_dir("framework-arduinoespressif32")
source = os.path.join(framework, "tools", "sdk", "esp32", "ld", "sections.ld")
folder = os.path.join(env.subst("$BUILD_DIR"), "ld")
os.makedirs(folder, exist_ok=True)

lines = open(source).read().split("\n")
rule = "*libesp_ringbuf.a:(.literal .literal.* .text .text.*)"
assert sum(line.strip() == rule for line in lines) == 1, "sections.ld changed: check tools/slim_iram.py"
patched = [line.replace("*libesp_ringbuf.a ", "") for line in lines if line.strip() != rule]
with open(os.path.join(folder, "sections.ld"), "w") as out:
    out.write("\n".join(patched))

env.Prepend(LIBPATH=[folder])
