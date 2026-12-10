#!/usr/bin/env python3
"""
Fast incremental side-by-side macOS test app builder for the GTA V audio port.

Reuses all already-compiled object files in ~/Games/lpm-build/obj/ (270 lifted
units + unchanged kit units), compiles ONLY src/gtav_audio/*.cpp and the 5
hooked units into a separate scratch directory ~/Games/lpm-build/obj-gtav-audio/,
links with -lz + existing lto-cache, and packages an ad-hoc-signed test bundle at:
    ~/Games/lpm-tuning/builds/gtav-audio-test.app

Zero changes to ~/Games/lpm-tuning/kit or /Applications/Grand Theft Auto IV.app.
"""

import glob
import json
import os
import shutil
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

HOME = os.path.expanduser("~")
REPO_SRC = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "src"))
KIT = os.path.join(HOME, "Games", "lpm-tuning", "kit")
LAUNCHER_DIR = os.path.join(HOME, "Games", "lpm-tuning", "launcher")
WORK = os.path.join(HOME, "Games", "lpm-build")
STAGE_SRC = os.path.join(WORK, "stage-gtav-audio-src")
OBJ_OUT = os.path.join(WORK, "obj-gtav-audio")
OUT_BIN = os.path.join(OBJ_OUT, "gtaiv")
OUT_APP = os.path.join(HOME, "Games", "lpm-tuning", "builds", "gtav-audio-test.app")

SDK = subprocess.check_output(["xcrun", "--show-sdk-path"], text=True).strip()
CXX = subprocess.check_output(["xcrun", "--find", "clang++"], text=True).strip()
PGO_DATA = os.path.join(WORK, "pgo", "gtaiv.profdata")


def patch_file(src_path, dst_path, replacements):
    text = open(src_path, "r", encoding="utf-8").read()
    for old, new in replacements:
        if old not in text:
            raise RuntimeError(f"Pattern not found in {src_path}: {old!r}")
        text = text.replace(old, new)
    os.makedirs(os.path.dirname(dst_path), exist_ok=True)
    open(dst_path, "w", encoding="utf-8").write(text)


def stage_sources():
    os.makedirs(STAGE_SRC, exist_ok=True)
    os.makedirs(OBJ_OUT, exist_ok=True)

    # Copy our gtav_audio directory fresh into STAGE_SRC/gtav_audio
    dst_audio = os.path.join(STAGE_SRC, "gtav_audio")
    if os.path.exists(dst_audio):
        shutil.rmtree(dst_audio)
    shutil.copytree(os.path.join(REPO_SRC, "gtav_audio"), dst_audio)

    # Patch the 5 kit files into STAGE_SRC (kit/src remains completely untouched!)
    kit_src = os.path.join(KIT, "src")

    patch_file(
        os.path.join(kit_src, "native_ex7.cpp"),
        os.path.join(STAGE_SRC, "native_ex7.cpp"),
        [
            ('#include "native.h"', '#include "gtav_audio/gtav_audio.h"\n#include "native.h"'),
            (
                "NATIVE_EX2(0082B540)",
                "void f_0082B540_lifted(Ctx& c);\n"
                "void f_0082B540(Ctx& c) {\n"
                "  const uint32_t audio_entity = c.ecx;\n"
                "  const uint32_t vars_ptr = native::Rd<uint32_t>(c.esp + 4u);\n"
                "  if (NativeEx2On() && native::UseFast(c, 0x0082B540, Native_0082B540_x87))\n"
                "    Native_0082B540(c);\n"
                "  else\n"
                "    f_0082B540_lifted(c);\n"
                "  gtav_audio::OnPopulateVehicleVariables(c, audio_entity, vars_ptr);\n"
                "}",
            ),
        ],
    )

    patch_file(
        os.path.join(kit_src, "native_ex4.cpp"),
        os.path.join(STAGE_SRC, "native_ex4.cpp"),
        [
            ('#include "native.h"', '#include "gtav_audio/gtav_audio.h"\n#include "native.h"'),
            (
                "NATIVE_EX2(00835030)",
                "void f_00835030_lifted(Ctx& c);\n"
                "void f_00835030(Ctx& c) {\n"
                "  const uint32_t audio_entity = c.ecx;\n"
                "  if (NativeEx2On() && native::UseFast(c, 0x00835030, Native_00835030_x87))\n"
                "    Native_00835030(c);\n"
                "  else\n"
                "    f_00835030_lifted(c);\n"
                "  gtav_audio::OnUpdateVehicleAudio(c, audio_entity);\n"
                "}",
            ),
        ],
    )

    patch_file(
        os.path.join(kit_src, "native_ex5.cpp"),
        os.path.join(STAGE_SRC, "native_ex5.cpp"),
        [
            ('#include "native.h"', '#include "gtav_audio/gtav_audio.h"\n#include "native.h"'),
            (
                "NATIVE_EX2(008340E0)",
                "void f_008340E0_lifted(Ctx& c);\n"
                "void f_008340E0(Ctx& c) {\n"
                "  if (gtav_audio::ShouldMuteStockDoors(c.ecx)) {\n"
                "    c.esp += 8u;\n"
                "    return;\n"
                "  }\n"
                "  if (NativeEx2On() && native::UseFast(c, 0x008340E0, Native_008340E0_x87))\n"
                "    Native_008340E0(c);\n"
                "  else\n"
                "    f_008340E0_lifted(c);\n"
                "}",
            ),
        ],
    )

    patch_file(
        os.path.join(kit_src, "high_fps_fixes.cpp"),
        os.path.join(STAGE_SRC, "high_fps_fixes.cpp"),
        [
            ('#include "hook_util.h"', '#include "gtav_audio/gtav_audio.h"\n#include "hook_util.h"'),
            (
                "void f_00A7CFC0(Ctx& c) {\n  static const bool on = OptionOn(\"GTAIV_HOOD_CAMERA\", true);",
                "void f_00A7CFC0(Ctx& c) {\n"
                "  gtav_audio::StampBonnetCamFrame(Rd32(0x010FCC30));\n"
                "  static const bool on = OptionOn(\"GTAIV_HOOD_CAMERA\", true);",
            ),
        ],
    )

    patch_file(
        os.path.join(kit_src, "main.cpp"),
        os.path.join(STAGE_SRC, "main.cpp"),
        [
            ('#include "game_args.h"', '#include "game_args.h"\n#include "gtav_audio/gtav_audio.h"'),
            (
                '  if (const char* m = std::getenv("GTAIV_MODS"); !m || *m != \'0\') GtaivModsInit();',
                '  recomp::gen::gtav_audio::Init();\n'
                '  if (const char* m = std::getenv("GTAIV_MODS"); !m || *m != \'0\') GtaivModsInit();',
            ),
            (
                "    recomp::gen::GtaivPadFeedbackExit();",
                "    recomp::gen::GtaivPadFeedbackExit();\n    recomp::gen::gtav_audio::Shutdown();",
            ),
        ],
    )

    patch_file(
        os.path.join(kit_src, "launcher_options.h"),
        os.path.join(STAGE_SRC, "launcher_options.h"),
        [
            (
                '{@"SpatialAudio", "GTAIV_SPATIAL_AUDIO", @"Spatial Audio: the game\'s 5.1 sound around your head, with head tracking on AirPods", true, true},',
                '{@"SpatialAudio", "GTAIV_SPATIAL_AUDIO", @"Spatial Audio: the game\'s 5.1 sound around your head, with head tracking on AirPods", true, true},\n'
                '    {@"GtavAudio", "GTAIV_GTAV_AUDIO", @"GTA V Vehicle Audio (experimental): granular engine synth and telemetry hooks", false, true},\n'
                '    {@"GtavAudioTier2", "GTAIV_GTAV_AUDIO_TIER2", @"GTA V Tier 2 Vehicle SFX: doors, suspension, handbrake, indicator clicks and wet spray (needs GTA V Vehicle Audio)", true, true},',
            ),
        ],
    )

    shutil.copy2(os.path.join(kit_src, "launcher_mac.mm"), os.path.join(STAGE_SRC, "launcher_mac.mm"))


def main():
    stage_sources()

    r = json.load(open(os.path.join(KIT, "recipe.json")))
    sub = lambda a: a.replace("@KIT@", KIT).replace("@WORK@", WORK).replace("@SDK@", SDK)

    native_tmpl = next(c for c in r["compile"] if c["src"].endswith("/src/native.cpp"))
    launcher_tmpl = next(c for c in r["compile"] if c["src"].endswith("/src/launcher_mac.mm"))

    def make_cpp_args(src_file, out_obj):
        args = []
        skip_next = False
        for a in native_tmpl["args"]:
            if skip_next:
                skip_next = False
                continue
            if a in ("-o", "-c"):
                skip_next = True
                continue
            args.append(sub(a))
        flags = ["-mcpu=apple-m4", "-flto=thin", "-I" + STAGE_SRC, "-I" + os.path.join(KIT, "src")]
        if os.path.exists(PGO_DATA):
            flags = [
                f"-fprofile-instr-use={PGO_DATA}",
                "-Wno-profile-instr-unprofiled",
                "-Wno-profile-instr-out-of-date",
            ] + flags
        return flags + args + ["-c", src_file, "-o", out_obj]

    def make_objc_args(src_file, out_obj):
        args = []
        skip_next = False
        for a in launcher_tmpl["args"]:
            if skip_next:
                skip_next = False
                continue
            if a in ("-o", "-c"):
                skip_next = True
                continue
            args.append(sub(a))
        return ["-mcpu=apple-m4", "-I" + STAGE_SRC, "-I" + os.path.join(KIT, "src")] + args + [
            "-c",
            src_file,
            "-o",
            out_obj,
        ]

    # Build list of units to compile into OBJ_OUT
    jobs = []
    override_objs = {}
    for bn in ["native_ex7.cpp", "native_ex5.cpp", "native_ex4.cpp", "high_fps_fixes.cpp", "main.cpp"]:
        src_p = os.path.join(STAGE_SRC, bn)
        obj_p = os.path.join(OBJ_OUT, bn + ".o")
        jobs.append((src_p, make_cpp_args(src_p, obj_p)))
        override_objs[bn + ".o"] = obj_p

    lsrc = os.path.join(STAGE_SRC, "launcher_mac.mm")
    lobj = os.path.join(OBJ_OUT, "launcher_mac.mm.o")
    jobs.append((lsrc, make_objc_args(lsrc, lobj)))
    override_objs["launcher_mac.mm.o"] = lobj

    extra_audio_objs = []
    for src_p in sorted(glob.glob(os.path.join(STAGE_SRC, "gtav_audio", "*.cpp"))):
        bn = os.path.basename(src_p)
        obj_p = os.path.join(OBJ_OUT, "gtav_audio_" + bn + ".o")
        jobs.append((src_p, make_cpp_args(src_p, obj_p)))
        extra_audio_objs.append(obj_p)

    print(f"Compiling {len(jobs)} units into {OBJ_OUT}...", flush=True)

    def run_compile(item):
        src_p, args = item
        p = subprocess.run([CXX] + args)
        if p.returncode != 0:
            print("FAILED:", src_p, flush=True)
        return p.returncode

    with ThreadPoolExecutor(max_workers=os.cpu_count() or 8) as ex:
        rcs = list(ex.map(run_compile, jobs))
    if any(rcs):
        sys.exit("Compile failed")

    # Assemble link_args mirroring lpm-tuning/build.sh, swapping in our override objs + extra_audio_objs + -lz
    link_args = [sub(a) for a in r["link"]]

    # Add existing native_ex*.cpp.o right after native.cpp.o (mirroring lpm-tuning/build.sh)
    kit_ex_objs = []
    for p in sorted(glob.glob(os.path.join(KIT, "src", "native_ex*.cpp"))):
        bn = os.path.basename(p)
        obj = os.path.join(WORK, "obj", "gtaiv.dir", "src", bn + ".o")
        kit_ex_objs.append(override_objs.get(bn + ".o", obj))
    idx = next(i for i, a in enumerate(link_args) if a.endswith("/native.cpp.o")) + 1
    link_args[idx:idx] = kit_ex_objs + extra_audio_objs

    # Swap overridden non-native_ex objects and output binary path
    final_link = []
    skip_next = False
    for i, a in enumerate(link_args):
        if skip_next:
            skip_next = False
            continue
        if a == "-o":
            final_link.extend(["-o", OUT_BIN])
            skip_next = True
            continue
        replaced = False
        for suffix, new_obj in override_objs.items():
            if a.endswith("/" + suffix) and a != new_obj:
                final_link.append(new_obj)
                replaced = True
                break
        if not replaced:
            final_link.append(a)

    if os.path.exists(PGO_DATA):
        final_link = [f"-fprofile-instr-use={PGO_DATA}"] + final_link
    final_link.append("-lz")

    print("Linking gtav-audio test binary (ThinLTO cached)...", flush=True)
    subprocess.run([CXX] + final_link, check=True)

    # Package .app bundle (default: side-by-side test app; --install updates /Applications/Grand Theft Auto IV.app)
    install_main = "--install" in sys.argv[1:]
    target_app = "/Applications/Grand Theft Auto IV.app" if install_main else OUT_APP
    stage_app = os.path.join(WORK, "stage-gtav-audio.app")

    if os.path.exists(stage_app):
        shutil.rmtree(stage_app)

    if install_main and os.path.isdir(target_app):
        # Preserve existing macIV wrapper, icon, Info.plist, and uber-shader frameworks.
        shutil.copytree(target_app, stage_app, symlinks=True)
        shutil.copy2(OUT_BIN, os.path.join(stage_app, "Contents", "MacOS", "gtaiv"))
    else:
        shutil.copytree(os.path.join(KIT, "app", "Liberty Pro Max.app"), stage_app)
        os.makedirs(os.path.join(stage_app, "Contents", "MacOS"), exist_ok=True)
        os.makedirs(os.path.join(stage_app, "Contents", "Resources"), exist_ok=True)
        shutil.copy2(OUT_BIN, os.path.join(stage_app, "Contents", "MacOS", "gtaiv"))
        cfw = os.path.join(WORK, "custom-frameworks")
        if os.path.isdir(cfw):
            for dylib in glob.glob(os.path.join(cfw, "*.dylib")):
                shutil.copy2(dylib, os.path.join(stage_app, "Contents", "Frameworks"))

    subprocess.run(["xattr", "-cr", stage_app], check=True)
    subprocess.run(["/usr/bin/codesign", "--force", "--deep", "--sign", "-", stage_app], check=True)
    if os.path.exists(target_app):
        shutil.rmtree(target_app)
    shutil.move(stage_app, target_app)
    print(f"Done! Installed app ready at:\n  {target_app}", flush=True)


if __name__ == "__main__":
    main()
