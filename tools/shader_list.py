#!/usr/bin/env python3
"""Joins shader lists (cache/shaders.cache) into one, for the console's cache folder.

    python3 tools/shader_list.py out/shaders/shaders.cache out/run-*/shaders.cache
    python3 tools/shader_list.py --compare out/shaders/shaders.cache console/shaders.cache

A list is a header line, then its programs: "@program <vertex bytes> <fragment bytes>" and the two sources
(ShaderList, gl/gl_backend.cpp). Programs keep the order of the files given, each once: the renderer builds them ahead
in that order. A list of another kShaderGenerator than the source tree's is left out. --compare tells how many of the
second list's programs the first one has, and shows the first line that differs in the others.
The lists come from the game: keep them out of git.
"""
import re
import sys
from pathlib import Path

ENTRY = re.compile(rb"@program (\d+) (\d+)\n")


def header() -> bytes:
    source = (Path(__file__).resolve().parent.parent / "gl/gl_backend.cpp").read_text()
    return b"frwl glsl list, shaders " + re.search(r"kShaderGenerator = (\d+);", source)[1].encode() + b"\n"


def programs(path: str) -> list[tuple[bytes, bytes]]:
    data, head = Path(path).read_bytes(), header()
    if not data.startswith(head):
        print(f"{path}: another shader generator, left out", file=sys.stderr)
        return []
    out, at = [], len(head)
    while m := ENTRY.match(data, at):
        middle = m.end() + int(m[1])
        at = middle + int(m[2])
        if at > len(data):
            print(f"{path}: cut short, its last program left out", file=sys.stderr)
            break
        out.append((data[m.end():middle], data[middle:at]))
    return out


def join(target: str, sources: list[str]) -> None:
    joined: dict[tuple[bytes, bytes], None] = {}
    for path in sources:
        found = programs(path)
        before = len(joined)
        joined.update(dict.fromkeys(found))
        print(f"{path}: {len(found)} programs, {len(joined) - before} new")
    Path(target).parent.mkdir(parents=True, exist_ok=True)
    Path(target).write_bytes(header() + b"".join(b"@program %d %d\n" % (len(v), len(f)) + v + f for v, f in joined))
    print(f"{target}: {len(joined)} programs")


def compare(ours: str, theirs: str) -> None:
    have, seen = programs(ours), programs(theirs)
    missing = [p for p in seen if p not in set(have)]
    print(f"{len(seen) - len(missing)} of {len(seen)} programs are in {ours}")
    for vertex, fragment in missing[:5]:
        for name, text, known in (("vertex", vertex, [v for v, _ in have]), ("fragment", fragment, [f for _, f in have])):
            if text in known:
                continue
            lines = text.split(b"\n")
            near = max(known, key=lambda k: sum(a == b for a, b in zip(lines, k.split(b"\n"))))
            for number, (a, b) in enumerate(zip(lines, near.split(b"\n")), 1):
                if a != b:
                    print(f"  {name} line {number}: {a.decode()!r}, nearest {b.decode()!r}")
                    break


if __name__ == "__main__":
    if len(sys.argv) == 4 and sys.argv[1] == "--compare":
        compare(*sys.argv[2:])
    elif len(sys.argv) > 2 and not sys.argv[1].startswith("-"):
        join(sys.argv[1], sys.argv[2:])
    else:
        sys.exit(__doc__)
