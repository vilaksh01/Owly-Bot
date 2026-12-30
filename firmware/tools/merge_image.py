# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
# After each build, puts the bootloader, partition table and program into one file,
# owly-core2-full.bin, which a flashing tool writes at address 0 on a new Core2. It needs no
# PlatformIO to install. It also clears saved settings and pairings, so it is for new units
# and repairs; updates go through the web page or the card.
Import("env")


def merge(source, target, env):
    build = env.subst("$BUILD_DIR")
    parts = []
    for offset, image in env.get("FLASH_EXTRA_IMAGES", []):
        parts += [offset, env.subst(image)]
    parts += [env.subst("$ESP32_APP_OFFSET"), f"{build}/{env.subst('${PROGNAME}')}.bin"]
    esptool = env.subst("$OBJCOPY")
    env.Execute(
        " ".join(
            [
                '"$PYTHONEXE"',
                f'"{esptool}"',
                "--chip",
                "esp32",
                "merge_bin",
                "-o",
                f'"{build}/owly-core2-full.bin"',
                "--flash_size",
                "16MB",
            ]
            + [f'"{part}"' for part in parts]
        )
    )


env.AddPostAction("$BUILD_DIR/${PROGNAME}.bin", merge)
