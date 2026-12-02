import argparse
import os
import shutil

import PyInstaller.__main__

# 读取版本号
parser = argparse.ArgumentParser(description="Build")
parser.add_argument("--version", default="dev", help="Provide Version Startwith Vv")
args = parser.parse_args()
version = args.version
raw = ""

try:
    with open("config/config.py", "r+", encoding="utf-8") as f:
        raw = f.read()
        content = raw.replace("PLACEHOLDER_VERSION", version, 1)
        f.seek(0)
        f.write(content)
        f.truncate()

    PyInstaller.__main__.run(
        [
            "main.spec",
            "--noconfirm",
        ]
    )
finally:
    if raw != "":
        with open("config/config.py", "r+", encoding="utf-8") as f:
            f.seek(0)
            f.write(raw)
            f.truncate()

# 拷贝必要的文件到dist目录
shutil.copy("README.md", os.path.join("dist", "戴森球计划种子搜索查看器", "README.md"))
shutil.copy("README_EN.md", os.path.join("dist", "戴森球计划种子搜索查看器", "README_EN.md"))
try:
    shutil.copy("LICENSE", os.path.join("dist", "戴森球计划种子搜索查看器", "LICENSE"))
except FileNotFoundError:
    pass
shutil.copytree("assets", os.path.join("dist", "戴森球计划种子搜索查看器", "assets"), dirs_exist_ok=True)
