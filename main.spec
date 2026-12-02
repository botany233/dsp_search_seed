# -*- mode: python ; coding: utf-8 -*-
import fnmatch


a = Analysis(
    ['main.py'],
    pathex=[],
    binaries=[("CApi/search_seed.pyd", "CApi")],
    datas=[],
    hiddenimports=[],
    hookspath=[],
    hooksconfig={},
    runtime_hooks=[],
    excludes=[],
    noarchive=False,
    optimize=0,
)

exclude_patterns = [
    "PySide6/plugins/tls/*",
    "PySide6/plugins/networkinformation/*",
    "PySide6/plugins/generic/*",
    "PySide6/translations/*",
    "PySide6/Qt6Qml*",
    "PySide6/Qt6Quick.dll",
    "PySide6/Qt6Pdf.dll",
    "PySide6/opengl32sw.dll",
    "PySide6/Qt6OpenGL.dll",
    "PySide6/Qt6Network.dll",
    "PySide6/QtNetwork.pyd",
]

def should_keep(item):
    """根据模式判断是否保留该文件"""
    dest_path = item[0].replace("\\", "/")  # 统一路径分隔符
    for pattern in exclude_patterns:
        if fnmatch.fnmatch(dest_path, pattern):
            return False
        # 处理目录前缀：如果模式是目录，且文件路径以该目录开头，也排除
        clean_pattern = pattern.rstrip("/*")
        if dest_path.startswith(clean_pattern + "/"):
            return False
    return True

# 过滤 binaries 和 datas
a.binaries = [item for item in a.binaries if should_keep(item)]
a.datas = [item for item in a.datas if should_keep(item)]

pyz = PYZ(a.pure)

exe = EXE(
    pyz,
    a.scripts,
    [],
    exclude_binaries=True,
    name='戴森球计划种子搜索查看器',
    debug=False,
    bootloader_ignore_signals=False,
    strip=False,
    upx=True,
    console=False,
    disable_windowed_traceback=False,
    argv_emulation=False,
    target_arch=None,
    codesign_identity=None,
    entitlements_file=None,
    icon="./assets/256.ico"
)
coll = COLLECT(
    exe,
    a.binaries,
    a.datas,
    strip=False,
    upx=True,
    upx_exclude=[],
    name='戴森球计划种子搜索查看器',
)
