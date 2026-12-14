"""Build only the cooker and simulation with a C++20 compiler and three header sets."""
from __future__ import annotations

import hashlib
import os
from pathlib import Path, PurePosixPath
import shutil
import subprocess
import sys
import tarfile
import urllib.request

from undertow import QUICK, ROOT, SUFFIX

# Same upstream tags and archive digests as the desktop vcpkg baseline.
SOURCES = [
    ("jkuhlmann/cgltf", "v1.15", "cgltf.h",
     "9474b2ae79ac34015b21e4a20813bfc14ad037636304a28ce91011989202a11568b7f7201bca745701163e2c1077425065782a2aa265d53fe6edeb2e7d0e0b0a"),
    ("jrouwe/JoltPhysics", "v5.7.0", "Jolt/",
     "bacc3bba8b91f63c5e18c2fb1eb9e56b3d301214cf465c30ceca8995aeb016a24e8fcfc9d3f52f6458e03727707b14438b40127acb348b22b3ebd780623ec5f2"),
    ("nlohmann/json", "v3.12.0", "single_include/nlohmann/json.hpp",
     "6cc1e86261f8fac21cc17a33da3b6b3c3cd5c116755651642af3c9e99bb3538fd42c1bd50397a77c8fb6821bc62d90e6b91bcdde77a78f58f2416c62fc53b97d"),
]


def headers(offline, sources=SOURCES):
    dest = QUICK / "include"
    cache = ROOT / "out/agent/downloads"
    cache.mkdir(parents=True, exist_ok=True)
    for repo, version, wanted, sha in sources:
        flag = dest / (sha[:24] + ".ready")
        if flag.is_file():
            continue
        name = f"{repo.replace('/', '-')}-{version}.tar.gz"
        archive = cache / name
        local = next((ROOT / "out/tools").glob("vcpkg-*/downloads/" + name), None)
        if local and not archive.exists():
            archive = local
        if not archive.is_file():
            if offline:
                raise FileNotFoundError(f"Offline build is missing {name}")
            print("Downloading", name, file=sys.stderr)
            url = f"https://codeload.github.com/{repo}/tar.gz/{version}"
            with urllib.request.urlopen(url, timeout=90) as r:
                data = r.read(32 * 1024 * 1024)
            if hashlib.sha512(data).hexdigest() != sha:
                raise RuntimeError(f"Download hash mismatch for {name}")
            archive.write_bytes(data)
        if hashlib.sha512(archive.read_bytes()).hexdigest() != sha:
            raise RuntimeError(f"Cache hash mismatch for {archive}")
        # Limit extraction to the requested headers and the Vulkan loader source.
        with tarfile.open(archive, "r:gz") as tar:
            count = 0
            for member in tar:
                if not member.isfile() or "/" not in member.name:
                    continue
                path = member.name.split("/", 1)[1]
                if not path.startswith(wanted) or (path != "volk.c" and not path.endswith((".h", ".hpp", ".inl"))):
                    continue
                relative = PurePosixPath(path.removeprefix("single_include/"))
                target = (dest / relative).resolve()
                if not target.is_relative_to(dest.resolve()):
                    raise ValueError("Invalid header path")
                target.parent.mkdir(parents=True, exist_ok=True)
                with tar.extractfile(member) as stream:
                    target.write_bytes(stream.read())
                count += 1
        if not count:
            raise RuntimeError(f"No headers found in {name}")
        flag.touch()
    return dest


def visual_studio():
    env = os.environ.copy()
    base = env.setdefault("PROGRAMFILES(X86)", r"C:\Program Files (x86)")
    env.setdefault("PROGRAMFILES", r"C:\Program Files")
    env.setdefault("PROGRAMW6432", env["PROGRAMFILES"])
    env.setdefault("PROGRAMDATA", r"C:\ProgramData")
    env.setdefault("PROCESSOR_ARCHITECTURE", "AMD64")
    env.setdefault("SYSTEMDRIVE", env["SYSTEMROOT"][:2])
    env.setdefault("WINDIR", env["SYSTEMROOT"])
    if shutil.which("cl.exe") and env.get("INCLUDE"):
        return env
    vswhere = Path(base) / "Microsoft Visual Studio/Installer/vswhere.exe"
    if not vswhere.is_file():
        raise FileNotFoundError("Install Visual Studio 2022 C++ tools or use g++ in Linux.")
    vs = subprocess.check_output([str(vswhere), "-latest", "-products", "*", "-requires",
        "Microsoft.VisualStudio.Component.VC.Tools.x86.x64", "-property", "installationPath"],
        env=env, text=True).strip()
    if not vs:
        raise FileNotFoundError("Install the MSVC x64 tools and Windows SDK.")
    setup = Path(vs) / "Common7/Tools/VsDevCmd.bat"
    cmd = f'cmd.exe /d /s /u /c ""{setup}" -no_logo -arch=x64 -host_arch=x64 >nul && set"'
    variables = subprocess.check_output(cmd, env=env, encoding="utf-16le")
    return dict(line.split("=", 1) for line in variables.splitlines() if line.find("=") > 0)


def build(offline=False):
    win = os.name == "nt"
    env = visual_studio() if win else os.environ.copy()
    name = "cl.exe" if win else env.get("CXX", "c++")
    cxx = shutil.which(name, path=env.get("PATH"))
    if not cxx:
        raise FileNotFoundError(f"{name} not found. Install a C++20 compiler or set CXX.")
    deps = headers(offline)
    (QUICK / "data").mkdir(parents=True, exist_ok=True)
    world = ROOT / "src/world.cpp"
    def compile_program(name, sources):
        exe = QUICK / (name + SUFFIX)
        command = [cxx]
        if win:
            command += ["/nologo", "/std:c++20", "/EHsc", "/permissive-", "/Zc:__cplusplus",
                        "/utf-8", "/DNDEBUG", "/D_CRT_SECURE_NO_WARNINGS", "/O2", "/MD",
                        "/I" + str(ROOT / "include"), "/I" + str(deps), "/Fe:" + name + SUFFIX]
        else:
            command += ["-std=c++20", "-O2", "-ffp-contract=off", "-DNDEBUG",
                        "-I", ROOT / "include", "-I", deps, "-o", exe]
        command += [world, *sources]
        print("Building", name, file=sys.stderr)
        subprocess.run(command, cwd=QUICK, env=env, check=True, stdout=sys.stderr)
        return exe
    cook = compile_program("undertow_cook", [ROOT / "src/cook/main.cpp"])
    subprocess.run([cook, ROOT / "content/tide-station.glb", QUICK / "data/station.utw",
                    ROOT / "content/hunters.glb"],
                   check=True, stdout=sys.stderr)
    return compile_program("undertow_agent",
                           [*sorted((ROOT / "src/sim").glob("*.cpp")),
                            ROOT / "src/agent/session.cpp", ROOT / "src/agent/main.cpp"])


if __name__ == "__main__":
    print(build("--offline" in sys.argv))
