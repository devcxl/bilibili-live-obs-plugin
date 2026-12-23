#!/usr/bin/env python3
"""校验 src/ 的包分层依赖图：每个包属于一层，跨包依赖只能指向更低层。"""

from __future__ import annotations

import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / "src"

# 包名 -> (层级, 文件列表)。层级数字越大越靠近入口/UI。
PACKAGES: dict[str, tuple[int, list[str]]] = {
    # L0 基础类型与抽象接口
    "danmaku-types": (0, ["danmaku/danmaku-types.h"]),
    "open-live-types": (0, ["danmaku/open-live-types.h"]),
    "danmaku-packet": (0, ["danmaku/danmaku-packet.h"]),
    "tts-contracts": (0, ["tts/tts-types.h", "tts/tts-backend.h"]),
    # L1 基础设施与协议适配
    "bilibili-api": (1, ["bilibili-api.h", "bilibili-api.cpp"]),
    "config": (1, ["config-manager.h", "config-manager.cpp"]),
    "open-live-client": (
        1,
        ["danmaku/open-live-client.h", "danmaku/open-live-client.cpp"],
    ),
    "danmaku-codec": (1, ["danmaku/danmaku-codec.h", "danmaku/danmaku-codec.cpp"]),
    "danmaku-parser": (1, ["danmaku/danmaku-parser.h", "danmaku/danmaku-parser.cpp"]),
    "obs-stream-service": (1, ["obs-stream-service.h", "obs-stream-service.cpp"]),
    "tts-cleaner": (1, ["tts/tts-cleaner.h", "tts/tts-cleaner.cpp"]),
    "azure-tts-backend": (1, ["tts/azure-tts-backend.h", "tts/azure-tts-backend.cpp"]),
    "pcm-audio-sink": (1, ["tts/pcm-audio-sink.h", "tts/pcm-audio-sink.cpp"]),
    "obs-audio-source": (1, ["tts/obs-audio-source.h", "tts/obs-audio-source.cpp"]),
    # L2 应用服务
    "auth-service": (2, ["auth-service.h", "auth-service.cpp"]),
    "danmaku-ws": (2, ["danmaku-ws.h", "danmaku-ws.cpp"]),
    "tts-manager": (2, ["tts/tts-manager.h", "tts/tts-manager.cpp"]),
    # L3 UI 组件
    "danmaku-display": (3, ["danmaku-display.h", "danmaku-display.cpp"]),
    "danmaku-settings-dialog": (
        3,
        ["danmaku-settings-dialog.h", "danmaku-settings-dialog.cpp"],
    ),
    "tts-settings-dialog": (
        3,
        ["tts/tts-settings-dialog.h", "tts/tts-settings-dialog.cpp"],
    ),
    # L4 停靠面板组装
    "bili-dock": (
        4,
        [
            "bili-dock.h",
            "bili-dock.cpp",
            "bili-dock-ui.cpp",
            "bili-dock-account.cpp",
            "bili-dock-stream.cpp",
        ],
    ),
    # L5 插件入口 / 装配根
    "plugin-main": (5, ["plugin-main.cpp"]),
}

INCLUDE_RE = re.compile(r'^\s*#include\s+"([^"]+)"')
LAYER_NAMES = {
    0: "L0 基础类型与抽象接口",
    1: "L1 基础设施与协议适配",
    2: "L2 应用服务",
    3: "L3 UI 组件",
    4: "L4 停靠面板",
    5: "L5 入口与装配",
}


def build_file_map() -> dict[Path, str]:
    file_map: dict[Path, str] = {}
    for name, (_, rel_files) in PACKAGES.items():
        for rel in rel_files:
            path = (SRC / rel).resolve()
            if not path.exists():
                raise SystemExit(f"包 {name} 声明的文件不存在: {rel}")
            if path in file_map:
                raise SystemExit(f"文件重复归属: {rel} ({file_map[path]} / {name})")
            file_map[path] = name

    actual = {
        p.resolve()
        for p in SRC.rglob("*")
        if p.suffix in (".h", ".hpp", ".cpp") and p.is_file()
    }
    missing = sorted(str(p.relative_to(SRC)) for p in actual - set(file_map))
    if missing:
        raise SystemExit("以下源文件未归属任何包:\n  " + "\n  ".join(missing))
    stale = sorted(str(p.relative_to(SRC)) for p in set(file_map) - actual)
    if stale:
        raise SystemExit("以下包文件已不存在:\n  " + "\n  ".join(stale))
    return file_map


def resolve_include(origin: Path, inc: str) -> Path | None:
    for base in (origin.parent, SRC):
        cand = (base / inc).resolve()
        if cand.exists():
            try:
                cand.relative_to(SRC.resolve())
            except ValueError:
                continue
            return cand
    return None


def main() -> int:
    file_map = build_file_map()
    edges: dict[str, set[str]] = {name: set() for name in PACKAGES}
    unresolved: list[str] = []

    for path, pkg in sorted(file_map.items()):
        for lineno, line in enumerate(path.read_text().splitlines(), 1):
            m = INCLUDE_RE.match(line)
            if not m:
                continue
            target = resolve_include(path, m.group(1))
            if target is None:
                unresolved.append(
                    f'{path.relative_to(SRC)}:{lineno}: #include "{m.group(1)}"'
                )
                continue
            target_pkg = file_map.get(target)
            if target_pkg is None:
                unresolved.append(
                    f"{path.relative_to(SRC)}:{lineno}: 目标未归属包 {target.relative_to(SRC)}"
                )
            elif target_pkg != pkg:
                edges[pkg].add(target_pkg)

    violations: list[str] = []
    for pkg, deps in edges.items():
        src_layer = PACKAGES[pkg][0]
        for dep in sorted(deps):
            dst_layer = PACKAGES[dep][0]
            if dst_layer >= src_layer:
                kind = (
                    "同层依赖" if dst_layer == src_layer else "反向依赖（依赖更高层）"
                )
                violations.append(
                    f"{pkg}(L{src_layer}) -> {dep}(L{dst_layer}) [{kind}]"
                )

    print("包分层依赖图校验")
    print("=" * 60)
    for layer in sorted(LAYER_NAMES):
        pkgs = [name for name, (l, _) in PACKAGES.items() if l == layer]
        print(f"\n{LAYER_NAMES[layer]}")
        for pkg in pkgs:
            deps = (
                ", ".join(f"{d}(L{PACKAGES[d][0]})" for d in sorted(edges[pkg])) or "-"
            )
            print(f"  {pkg:<24} -> {deps}")

    if unresolved:
        print("\n未解析/未归属的 include:")
        for item in unresolved:
            print(f"  - {item}")
    if violations:
        print("\n分层违规:")
        for item in violations:
            print(f"  - {item}")
    else:
        print("\n结果: PASS（无未归属文件、无反向/同层跨包依赖）")

    return 1 if unresolved or violations else 0


if __name__ == "__main__":
    sys.exit(main())
