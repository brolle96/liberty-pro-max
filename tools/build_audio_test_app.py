#!/usr/bin/env python3
"""
Fast incremental macOS builder for Liberty Pro Max GTA V Audio Port (Phase A + Phase B).

- Translates the 27 Phase B native ARM64 audio functions via our patched tools/x86n.py.
- Runs recomp_lift into an isolated scratch dir ~/Games/lpm-build/generated-phaseb/
  and diffs against ~/Games/lpm-build/generated/ so ONLY the ~4-6 modified gen_*.cpp
  units + src/native_audio.cpp + src/gtav_audio/*.cpp are compiled!
- Reuses all ~265 unchanged lifted .o files and ThinLTO cache.
- Default output: ~/Games/lpm-tuning/builds/gtav-audio-test.app
- With --install: updates /Applications/Grand Theft Auto IV.app (preserving macIV, icon,
  Info.plist, and uber-shader frameworks).

Zero changes to ~/Games/lpm-tuning/kit or ~/Games/lpm-build/generated!
"""

import glob
import hashlib
import json
import os
import shutil
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

HOME = os.path.expanduser("~")
REPO_ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
REPO_SRC = os.path.join(REPO_ROOT, "src")
KIT = os.path.join(HOME, "Games", "lpm-tuning", "kit")
GAME = os.path.join(HOME, "Games", "GTA IV")
WORK = os.path.join(HOME, "Games", "lpm-build")
GEN_PHASEB = os.path.join(WORK, "generated-phaseb")
STAGE_SRC = os.path.join(WORK, "stage-gtav-audio-src")
OBJ_OUT = os.path.join(WORK, "obj-gtav-audio")
OUT_BIN = os.path.join(OBJ_OUT, "gtaiv")
OUT_APP = os.path.join(HOME, "Games", "lpm-tuning", "builds", "gtav-audio-test.app")

SDK = subprocess.check_output(["xcrun", "--show-sdk-path"], text=True).strip()
CXX = subprocess.check_output(["xcrun", "--find", "clang++"], text=True).strip()
OBJDUMP = subprocess.check_output(["xcrun", "--find", "objdump"], text=True).strip()
PGO_DATA = os.path.join(WORK, "pgo", "gtaiv.profdata")

PHASE_B_AUDIO = [
    ("00834290", "008345BC"),
    ("0082CAE0", "0082D79B"),
    ("0082D7A0", "0082D9BB"),
    ("0082D9C0", "0082DAAC"),
    ("0082C720", "0082CAD0"),
    ("0082DAB0", "0082DF3E"),
    ("00828220", "008286F4"),
    ("0082B100", "0082B249"),
    ("00830BA0", "008310B4"),
    ("00827920", "00827D5B"),
    ("00823C80", "00823CA5"),
    ("008105F0", "00810611"),
    ("0079B810", "0079B830"),
    ("0079B9B0", "0079B9DA"),
    ("00821590", "00821A36"),
    ("00829310", "008295CE"),
    ("0082FF10", "00830173"),
    ("00824530", "008245F8"),
    ("008345C0", "00835019"),
    ("008263F0", "008269AE"),
    ("008289C0", "00828FE6"),
    ("00829B10", "00829DC0"),
    ("008310F0", "008340BE"),
    ("009B1F90", "009B2413"),
    ("008302A0", "0083039D"),
    ("008303A0", "00830554"),
    ("00830560", "008305A4"),
]


def file_sha256(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        while chunk := f.read(1 << 20):
            h.update(chunk)
    return h.hexdigest()


def patch_file(src_path, dst_path, replacements):
    text = open(src_path, "r", encoding="utf-8").read()
    for old, new in replacements:
        if old not in text:
            raise RuntimeError(f"Pattern not found in {src_path}: {old!r}")
        text = text.replace(old, new)
    os.makedirs(os.path.dirname(dst_path), exist_ok=True)
    open(dst_path, "w", encoding="utf-8").write(text)


def generate_phaseb_lifted_and_native():
    os.makedirs(GEN_PHASEB, exist_ok=True)
    native_dir = os.path.join(GEN_PHASEB, "native")
    os.makedirs(native_dir, exist_ok=True)

    # 1. Merge kit manifest + Phase B audio replaces
    base_manifest = open(os.path.join(KIT, "manifest", "gtaiv.manifest"), "r", encoding="utf-8").read()
    extra_lines = "\n# Phase B Native Audio Cluster\n" + "\n".join(
        f"replace {va} Native_{va}" for va, _ in PHASE_B_AUDIO
    ) + "\n"
    merged_manifest = base_manifest + extra_lines
    manifest_sig = hashlib.sha256(merged_manifest.encode()).hexdigest()
    manifest_path = os.path.join(GEN_PHASEB, "phaseb.manifest")
    stamp_path = os.path.join(GEN_PHASEB, "lift.stamp")

    if not os.path.exists(stamp_path) or open(stamp_path).read().strip() != manifest_sig:
        open(manifest_path, "w", encoding="utf-8").write(merged_manifest)
        print("Lifting GTAIV.exe with Phase B native audio manifest (one-time ~8s)...", flush=True)
        subprocess.run(
            [
                os.path.join(KIT, "bin", "recomp_lift"),
                "--exe", os.path.join(GAME, "GTAIV.exe"),
                "--symbols", os.path.join(KIT, "symbols", "gtaiv"),
                "--manifest", manifest_path,
                "--out", GEN_PHASEB,
            ],
            check=True,
        )
        open(stamp_path, "w").write(manifest_sig + "\n")

    # 2. Translate all 27 Phase B native audio .inc files via our patched tools/x86n.py
    funcs = {}
    for line in open(os.path.join(KIT, "symbols", "gtaiv", "functions.tsv")):
        parts = line.strip().split("\t")
        if len(parts) >= 3 and parts[0] != "entry":
            funcs[parts[0].upper().zfill(8)] = int(parts[2], 16) + 1

    env = dict(os.environ, GTAIV_EXE=os.path.join(GAME, "GTAIV.exe"), OBJDUMP=OBJDUMP)
    x86n_py = os.path.join(REPO_ROOT, "tools", "x86n.py")
    x86n_mtime = os.path.getmtime(x86n_py)

    to_gen = []
    for va, _ in PHASE_B_AUDIO:
        out_inc = os.path.join(native_dir, f"{va}.inc")
        if not os.path.exists(out_inc) or os.path.getmtime(out_inc) < x86n_mtime:
            to_gen.append((va, f"{funcs[va]:08X}", out_inc))

    if to_gen:
        print(f"Translating {len(to_gen)} Phase B audio functions via tools/x86n.py...", flush=True)

        def gen_one(item):
            va, stop, out_inc = item
            p = subprocess.run(
                ["/usr/bin/python3", "-I", x86n_py, va, stop, f"Native_{va}"],
                env=env, capture_output=True, text=True,
            )
            if p.returncode != 0:
                print(f"x86n FAILED on {va}: {p.stderr}", flush=True)
                return p.returncode
            open(out_inc, "w", encoding="utf-8").write(p.stdout)
            return 0

        with ThreadPoolExecutor(max_workers=os.cpu_count() or 8) as ex:
            if any(ex.map(gen_one, to_gen)):
                sys.exit("Phase B x86n translation failed")


def stage_sources():
    os.makedirs(STAGE_SRC, exist_ok=True)
    os.makedirs(OBJ_OUT, exist_ok=True)

    dst_audio = os.path.join(STAGE_SRC, "gtav_audio")
    if os.path.exists(dst_audio):
        shutil.rmtree(dst_audio)
    shutil.copytree(os.path.join(REPO_SRC, "gtav_audio"), dst_audio)
    shutil.copy2(os.path.join(REPO_SRC, "native_audio.cpp"), os.path.join(STAGE_SRC, "native_audio.cpp"))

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
        os.path.join(kit_src, "high_fps_fixes.cpp"),
        os.path.join(STAGE_SRC, "high_fps_fixes.cpp"),
        [
            ('#include "hook_util.h"', '#include "gtav_audio/gtav_audio.h"\n#include "hook_util.h"'),
            (
                'void f_00A7CFC0(Ctx& c) {\n  static const bool on = OptionOn("GTAIV_HOOD_CAMERA", true);',
                "void f_00A7CFC0(Ctx& c) {\n"
                "  gtav_audio::StampBonnetCamFrame(Rd32(0x010FCC30));\n"
                '  static const bool on = OptionOn("GTAIV_HOOD_CAMERA", true);',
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
    shutil.copy2(os.path.join(REPO_SRC, "vehicles_misc.cpp"), os.path.join(STAGE_SRC, "vehicles_misc.cpp"))


def main():
    generate_phaseb_lifted_and_native()
    stage_sources()

    r = json.load(open(os.path.join(KIT, "recipe.json")))
    sub = lambda a: a.replace("@KIT@", KIT).replace("@WORK@", WORK).replace("@SDK@", SDK)

    native_tmpl = next(c for c in r["compile"] if c["src"].endswith("/src/native.cpp"))
    launcher_tmpl = next(c for c in r["compile"] if c["src"].endswith("/src/launcher_mac.mm"))
    lifted_tmpl = next(c for c in r["compile"] if c["src"].endswith("/generated/gen_000.cpp"))

    def make_cpp_args(src_file, out_obj, extra_inc=None):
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
        if extra_inc:
            flags = ["-I" + extra_inc] + flags
        if os.path.exists(PGO_DATA):
            flags = [
                f"-fprofile-instr-use={PGO_DATA}",
                "-Wno-profile-instr-unprofiled",
                "-Wno-profile-instr-out-of-date",
            ] + flags
        return flags + args + ["-c", src_file, "-o", out_obj]

    def make_lifted_args(src_file, out_obj):
        args = []
        skip_next = False
        for a in lifted_tmpl["args"]:
            if skip_next:
                skip_next = False
                continue
            if a in ("-o", "-c"):
                skip_next = True
                continue
            if a.startswith("-mcpu="):
                args.append("-mcpu=apple-m4")
            else:
                args.append(sub(a))
        flags = []
        if os.path.exists(PGO_DATA):
            flags = [
                f"-fprofile-instr-use={PGO_DATA}",
                "-Wno-profile-instr-unprofiled",
                "-Wno-profile-instr-out-of-date",
            ]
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

    jobs = []
    override_objs = {}

    # 1. Diff Phase B lifted files against WORK/generated/ -> recompile ONLY changed lifted files!
    changed_lifted = 0
    for p in sorted(glob.glob(os.path.join(GEN_PHASEB, "gen_*.cpp")) + [os.path.join(GEN_PHASEB, "table.cpp")]):
        bn = os.path.basename(p)
        orig = os.path.join(WORK, "generated", bn)
        if not os.path.exists(orig) or file_sha256(p) != file_sha256(orig):
            obj_p = os.path.join(OBJ_OUT, "lifted_" + bn + ".o")
            override_objs[bn + ".o"] = obj_p
            if not os.path.exists(obj_p) or os.path.getmtime(obj_p) < os.path.getmtime(p):
                jobs.append((p, make_lifted_args(p, obj_p)))
            changed_lifted += 1
    print(f"Phase B lifted diff: {changed_lifted}/270 lifted units changed (reusing {270 - changed_lifted} cached .o)", flush=True)

    # 2. Hooked kit units
    for bn in ["native_ex7.cpp", "native_ex4.cpp", "high_fps_fixes.cpp", "main.cpp", "vehicles_misc.cpp"]:
        src_p = os.path.join(STAGE_SRC, bn)
        obj_p = os.path.join(OBJ_OUT, bn + ".o")
        jobs.append((src_p, make_cpp_args(src_p, obj_p)))
        override_objs[bn + ".o"] = obj_p

    lsrc = os.path.join(STAGE_SRC, "launcher_mac.mm")
    lobj = os.path.join(OBJ_OUT, "launcher_mac.mm.o")
    jobs.append((lsrc, make_objc_args(lsrc, lobj)))
    override_objs["launcher_mac.mm.o"] = lobj

    # 3. Phase B native_audio.cpp + gtav_audio/*.cpp
    extra_objs = []
    na_src = os.path.join(STAGE_SRC, "native_audio.cpp")
    na_obj = os.path.join(OBJ_OUT, "native_audio.cpp.o")
    jobs.append((na_src, make_cpp_args(na_src, na_obj, extra_inc=GEN_PHASEB)))
    extra_objs.append(na_obj)

    for src_p in sorted(glob.glob(os.path.join(STAGE_SRC, "gtav_audio", "*.cpp"))):
        bn = os.path.basename(src_p)
        obj_p = os.path.join(OBJ_OUT, "gtav_audio_" + bn + ".o")
        jobs.append((src_p, make_cpp_args(src_p, obj_p)))
        extra_objs.append(obj_p)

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

    # Assemble link_args
    link_args = [sub(a) for a in r["link"]]
    kit_ex_objs = []
    for p in sorted(glob.glob(os.path.join(KIT, "src", "native_ex*.cpp"))):
        bn = os.path.basename(p)
        obj = os.path.join(WORK, "obj", "gtaiv.dir", "src", bn + ".o")
        kit_ex_objs.append(override_objs.get(bn + ".o", obj))
    idx = next(i for i, a in enumerate(link_args) if a.endswith("/native.cpp.o")) + 1
    link_args[idx:idx] = kit_ex_objs + extra_objs

    final_link = []
    skip_next = False
    for a in link_args:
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

    print("Linking Phase B binary (ThinLTO cached)...", flush=True)
    subprocess.run([CXX] + final_link, check=True)

    install_main = "--install" in sys.argv[1:]
    target_app = "/Applications/Grand Theft Auto IV.app" if install_main else OUT_APP
    stage_app = os.path.join(WORK, "stage-gtav-audio.app")

    if os.path.exists(stage_app):
        shutil.rmtree(stage_app)

    if install_main and os.path.isdir(target_app):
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
    print(f"Done! Installed Phase B app ready at:\n  {target_app}", flush=True)


if __name__ == "__main__":
    main()
