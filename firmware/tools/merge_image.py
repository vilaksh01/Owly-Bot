# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
# After each build, puts the bootloader, partition table and program into one file,
# owly-core2-full.bin, which a flashing tool writes at address 0 on a new Core2. It needs no
# PlatformIO to install. It also clears saved settings and pairings, so it is for new units
# and repairs; updates go through the web page or the card.
Import("env")


def merge(env, **_):
    build = env.subst("$BUILD_DIR")
    parts = [word for offset, image in env.get("FLASH_EXTRA_IMAGES", []) for word in (offset, env.subst(image))]
    parts += [env.subst("$ESP32_APP_OFFSET"), env.subst("$BUILD_DIR/${PROGNAME}.bin")]
    tool = f'"$PYTHONEXE" "{env.subst("$OBJCOPY")}" --chip esp32 merge_bin'
    quoted = " ".join(f'"{part}"' for part in parts)
    env.Execute(f'{tool} -o "{build}/owly-core2-full.bin" --flash_size 16MB {quoted}')


env.AddPostAction("$BUILD_DIR/${PROGNAME}.bin", merge)
