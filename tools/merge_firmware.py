"""Package the same flash images and offsets used by PlatformIO's uploader."""
Import("env")

from pathlib import Path
import subprocess


def merge_firmware(source, target, env):
    tool = env.subst("$UPLOADER")
    if not tool or not Path(tool).is_file():
        raise RuntimeError("PlatformIO uploader unavailable: " + tool)
    output = Path(env.subst("$BUILD_DIR")) / ("radio-diagnostic-full.bin" if env.subst("$PIOENV") == "radio_diagnostic" else env.subst("$PIOENV") + "-full.bin")
    app_offset = env.subst("$ESP32_APP_OFFSET")
    if not app_offset or not env.get("FLASH_EXTRA_IMAGES"):
        raise RuntimeError("PlatformIO flash layout unavailable")
    images = [(env.subst(str(offset)), env.subst(str(path)))
              for offset, path in env["FLASH_EXTRA_IMAGES"]]
    images.append((app_offset, str(target[0])))
    images.sort(key=lambda item: int(item[0], 0))
    if len({int(offset, 0) for offset, _ in images}) != len(images):
        raise RuntimeError("Duplicate flash offsets")
    if not all(Path(path).is_file() for _, path in images):
        raise RuntimeError("Missing flash image")
    command = ([env.subst("$PYTHONEXE"), tool] if tool.endswith(".py") else [tool])
    command += ["--chip", env.BoardConfig().get("build.mcu"), "merge-bin",
               "-o", str(output)]
    for offset, path in images:
        print("Flash image:", offset, path)
        command.extend([offset, path])
    subprocess.run(command, check=True)


env.AddPostAction("$BUILD_DIR/${PROGNAME}.bin", merge_firmware)
