# After the build, additionally creates ONE file "buschfunk-<env>.bin" containing the
# bootloader, partition table and firmware. It can be written to the board from address 0x0
# with a web flasher, without PlatformIO (see docs/AUFBAU.md).
Import("env")  # noqa: F821  (provided by PlatformIO)

APP_BIN = "$BUILD_DIR/${PROGNAME}.bin"
MERGED_BIN = "$BUILD_DIR/buschfunk-${PIOENV}.bin"
board = env.BoardConfig()  # noqa: F821


def merge_bin(source, target, env):
    # FLASH_EXTRA_IMAGES = [(address, file), ...] for bootloader, partition table, boot_app0
    images = env.Flatten(env.get("FLASH_EXTRA_IMAGES", [])) + ["$ESP32_APP_OFFSET", APP_BIN]
    args = []
    for item in images:
        item = str(item)
        is_offset = item.startswith("0x") or item.startswith("$ESP32_APP_OFFSET")
        args.append(item if is_offset else '"%s"' % item)
    cmd = ['"$PYTHONEXE"', '"$OBJCOPY"', "--chip", board.get("build.mcu", "esp32s3"),
           "merge_bin", "-o", '"%s"' % MERGED_BIN] + args
    env.Execute(" ".join(cmd))


env.AddPostAction(APP_BIN, merge_bin)  # noqa: F821
