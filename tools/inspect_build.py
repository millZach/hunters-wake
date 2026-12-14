"""Optional Linux Vulkan inspection. Reuse the desktop shader manifest and client code."""
from __future__ import annotations

from concurrent.futures import ThreadPoolExecutor
import hashlib
import os
import platform
import re
import shutil
import subprocess
import sys
import tarfile
import urllib.request

from agent_build import headers
from undertow import ROOT, QUICK

GRAPHICS = [
    ("g-truc/glm", "1.0.3", "glm/",
     "0a490f0c79cd4a8ba54f37358f8917cef961dab9e61417c84ae0959c61bc860e5b83f4fb7f27169fb3d08eef1d84131bddde23d60876922310205c901b1273aa"),
    ("zeux/volk", "vulkan-sdk-1.4.363.0", "volk.",
     "c1d97fb4419effe08e84dc83e220229e1a070359b4d7187cfd54142df0dd0cee525d791d89e0deadb399d270772805ba1f48f8f6c6f3dd3820a44a947ca297db"),
    ("KhronosGroup/Vulkan-Headers", "vulkan-sdk-1.4.363.0", "include/",
     "262e4fabdcea0e13c18aac831b2ad6d99d17c83ae0e740d658792a5f48985befe128e9cd6e69309b21580eda17aecf564359379344300bf2a352a95830f9f944"),
    ("nothings/stb", "2c980bb59875b0d32144a71867fbdebb2f77cd20",
     ("stb_image.h", "stb_image_write.h", "stb_truetype.h"),
     "93db78589d836b5a8924ed0e980c6fd8d1dbc7e2d0489bc5a0fa4dedd73ed94332e5c814adc2976e89fab3f4cd96b5c46beae7b5dd55bc8374a91390d774b2b0"),
]
DXC = "linux_dxc_2026_11_25.x86_x64.tar.gz"
SHA256 = "71ee050836a94a9086dd8dfae37c7aa82e7bec55743f4601c3c38d6fb648f005"


def shader_compiler(offline):
    archive = ROOT / "out/agent/downloads" / DXC
    if not archive.is_file():
        if offline:
            raise FileNotFoundError(f"Offline build is missing {DXC}")
        print("Downloading", DXC, file=sys.stderr)
        url = "https://github.com/microsoft/DirectXShaderCompiler/releases/download/v1.10.2611/" + DXC
        with urllib.request.urlopen(url, timeout=90) as response:
            data = response.read(32 * 1024 * 1024)
        if hashlib.sha256(data).hexdigest() != SHA256:
            raise RuntimeError("Download hash mismatch for DXC")
        archive.write_bytes(data)
    if hashlib.sha256(archive.read_bytes()).hexdigest() != SHA256:
        raise RuntimeError(f"Cache hash mismatch for {archive}")
    wanted = {"bin/dxc", "lib/libdxcompiler.so", "lib/libdxil.so"}
    with tarfile.open(archive, "r:gz") as tar:
        for member in tar:
            name = member.name.removeprefix("./")
            if member.isfile() and name in wanted:
                target = QUICK / "dxc" / name
                target.parent.mkdir(parents=True, exist_ok=True)
                with tar.extractfile(member) as stream:
                    target.write_bytes(stream.read())
                wanted.remove(name)
    if wanted:
        raise RuntimeError(f"DXC archive missing {sorted(wanted)}")
    dxc = QUICK / "dxc/bin/dxc"
    dxc.chmod(0o755)
    return dxc


def run(*args):
    subprocess.run(args, check=True, cwd=ROOT, stdout=sys.stderr)


def shaders(dxc):
    manifest = (ROOT / "CMakeLists.txt").read_text(encoding="utf-8")
    entries = re.findall(r"^compile_shader\((\w+) (\w+) (\w+)\)$", manifest, re.M)
    if not entries:
        raise RuntimeError("Missing shader entry points")
    for source, entry, profile in entries:
        run(dxc, "-spirv", "-fspv-target-env=vulkan1.3", "-fvk-use-dx-layout",
            "-T", profile + "_6_0", "-E", entry, "-O3", "-Ges", "-WX",
            "-Fo", QUICK / "data" / (entry + ".spv"), ROOT / "shaders" / (source + ".hlsl"))


def build(offline=False):
    if sys.platform != "linux" or platform.machine() != "x86_64":
        raise ValueError("Use x86-64 Linux for the portable inspector or uw.cmd build on Windows.")
    deps = headers(offline, GRAPHICS)
    shaders(shader_compiler(offline))
    src = ROOT / "src"
    data = QUICK / "data"
    cxx = os.environ.get("CXX", "c++")
    flags = ["-std=c++20", "-O2", "-ffp-contract=off", "-DNDEBUG", "-DUNDERTOW_NO_WINDOW",
             "-DVK_NO_PROTOTYPES", "-DGLM_FORCE_RADIANS", "-DGLM_FORCE_DEPTH_ZERO_TO_ONE",
             "-I", ROOT / "include", "-I", deps, "-I", deps / "include", "-pthread"]
    objects = QUICK / "objects"
    objects.mkdir(exist_ok=True)

    def compile_one(source):
        obj = objects / f"{source.parent.name}-{source.stem}.o"
        print("Compiling", source.name, file=sys.stderr)
        run(cxx, *flags, "-c", source, "-o", obj)
        return obj

    client = "inspection inspect_main renderer device pipelines swapchain motion gait overlay audio telemetry visibility"
    inputs = [src / "world.cpp", src / "cook/surfaces.cpp", deps / "volk.c",
              *(src / "client" / (unit + ".cpp") for unit in client.split()),
              *sorted((src / "sim").glob("*.cpp")), src / "agent/session.cpp"]
    with ThreadPoolExecutor(max_workers=3) as pool:
        world, surfaces, *game = pool.map(compile_one, inputs)
    cook = QUICK / "undertow_surfaces"
    run(cxx, world, surfaces, "-o", cook)
    run(cook, ROOT / "content/scans", data / "station.usf", data / "station.utw")
    shutil.copytree(ROOT / "content/audio", data / "audio", dirs_exist_ok=True)
    target = QUICK / "undertow_inspect"
    run(cxx, "-pthread", world, *game, "-ldl", "-o", target)
    return target
