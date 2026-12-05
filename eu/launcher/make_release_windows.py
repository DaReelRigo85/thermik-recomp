"""Assemble the Windows release of the EU launcher variant (a zip).

    python eu\\launcher\\make_release_windows.py <version> --binutils <dir>
        --git <PortableGit dir> --xwin <xwin.exe> --zig <Zig dir> --ninja <ninja.exe>

Runs on Windows with LLVM, CMake, Ninja and the Visual Studio C++ tools (the
GitHub windows runner has all of them). The zip holds the program, the sources
(without RecompFrontend) and the build tools. No ROM, no game code, no Windows
SDK. Output in eu/dist/release/.
"""
import argparse, hashlib, os, shutil, subprocess, sys, urllib.request, zipfile
from pathlib import Path

EU = Path(__file__).resolve().parents[1]
REPO = EU.parent
OUT = EU / "dist" / "release"
WORK = EU / "dist" / "windows-work"
PYTHON_VERSION = "3.12.8"
PYTHON_URL = f"https://api.nuget.org/v3-flatcontainer/python/{PYTHON_VERSION}/python.{PYTHON_VERSION}.nupkg"


def run(*cmd, **kwargs):
    cmd = [str(c) for c in cmd]
    print("+", subprocess.list2cmdline(cmd), flush=True)
    subprocess.run(cmd, check=True, **kwargs)


def copy(src, dst):
    dst.parent.mkdir(parents=True, exist_ok=True)
    shutil.copy2(src, dst)


def python_with_splat(dest):
    package = WORK / "python.nupkg"
    if not package.is_file():
        urllib.request.urlretrieve(PYTHON_URL, package)
    shutil.rmtree(WORK / "nupkg", ignore_errors=True)
    with zipfile.ZipFile(package) as z:
        z.extractall(WORK / "nupkg")
    shutil.copytree(WORK / "nupkg" / "tools", dest)
    python = dest / "python.exe"
    run(python, "-m", "ensurepip")
    run(python, "-m", "pip", "install", "--no-warn-script-location", "-q",
        "-r", REPO / "lib" / "Pilotwings64Decomp" / "requirements.txt")
    run(python, "-c", "import splat, ipl3checksum, mapfile_parser, git")
    shutil.copy2(python, dest / "python3.exe")  # the shell scripts say python3


def llvm(source, dest):
    for name in ("clang-cl", "lld-link", "llvm-rc", "llvm-lib", "llvm-mt"):
        copy(source / "bin" / f"{name}.exe", dest / "bin" / f"{name}.exe")
    for dll in (source / "bin").glob("*.dll"):
        if dll.name.lower().startswith(("msvc", "vcruntime", "concrt", "libxml", "zlib", "zstd")):
            copy(dll, dest / "bin" / dll.name)
    resources = next(p for p in (source / "lib" / "clang").iterdir() if p.is_dir())
    shutil.copytree(resources / "include", dest / "lib" / "clang" / resources.name / "include")
    builtins = resources / "lib" / "windows" / "clang_rt.builtins-x86_64.lib"
    if builtins.is_file():
        copy(builtins, dest / "lib" / "clang" / resources.name / "lib" / "windows" / builtins.name)


def zig(source, dest):
    """For the MIPS C patches: the Windows builds of LLVM have no MIPS target."""
    copy(source / "zig.exe", dest / "zig.exe")
    shutil.copytree(source / "lib", dest / "lib")
    copy(source / "LICENSE", dest / "LICENSE")
    test = WORK / "mips.c"
    test.write_text("int f(int a) { return a * 3; }\n")
    run(dest / "zig.exe", "clang", "-target", "mips", "-mips2", "-mabi=32", "-mno-abicalls",
        "-ffreestanding", "-nostdinc", "-c", test, "-o", WORK / "mips.o")
    run(dest / "zig.exe", "ld.lld", WORK / "mips.o", "-nostdlib", "-e", "f", "-o", WORK / "mips.elf")


def msvc_redist(dest):
    vswhere = Path(os.environ["ProgramFiles(x86)"]) / "Microsoft Visual Studio" / "Installer" / "vswhere.exe"
    root = Path(subprocess.run([str(vswhere), "-latest", "-property", "installationPath"],
                               check=True, capture_output=True, text=True).stdout.strip())
    folders = sorted(root.glob("VC/Redist/MSVC/*/x64/Microsoft.VC*.CRT"))
    if not folders:
        sys.exit("Visual C++ redistributable DLLs not found.")
    for dll in folders[-1].glob("*.dll"):
        copy(dll, dest / dll.name)


def recompilers(dest):
    run(sys.executable, REPO / "tools" / "patch_all.py")
    source = REPO / "lib" / "N64ModernRuntime" / "N64Recomp"
    build = WORK / "recompiler"
    run("cmake", "-S", source, "-B", build, "-G", "Ninja", "-DCMAKE_BUILD_TYPE=Release",
        "-DCMAKE_C_COMPILER=clang-cl", "-DCMAKE_CXX_COMPILER=clang-cl",
        "-DCMAKE_POLICY_VERSION_MINIMUM=3.5",
        # Linux gives a thread 8 MB of stack, Windows 1 MB; see tools/wsl_build_recompiler.sh.
        "-DCMAKE_EXE_LINKER_FLAGS=/STACK:67108864")
    run("cmake", "--build", build, "--target", "N64RecompCLI", "RSPRecomp")
    for name in ("N64Recomp.exe", "RSPRecomp.exe"):
        copy(next(build.rglob(name)), dest / name)


def check_tools(tools):
    """Every tool must start with only the release and Windows on PATH."""
    sys.path.insert(0, str(EU / "launcher"))
    import t64_windows
    env = t64_windows.tool_env(tools)
    for program in (r"python\python3.exe", r"git\cmd\git.exe", r"git\bin\bash.exe", r"llvm\bin\clang-cl.exe",
                    r"llvm\bin\lld-link.exe", r"llvm\bin\llvm-rc.exe", r"llvm\bin\llvm-lib.exe",
                    r"llvm\bin\llvm-mt.exe", r"cmake\bin\cmake.exe", r"ninja\ninja.exe",
                    r"mips\bin\mips-linux-gnu-as.exe", r"xwin\xwin.exe", r"zig\zig.exe"):
        flag = {"llvm-rc.exe": "/?", "llvm-mt.exe": "/?", "zig.exe": "version",
                "llvm-lib.exe": "/?"}.get(program.rsplit("\\", 1)[1], "--version")
        result = subprocess.run([str(tools / program), flag], env=env, capture_output=True, text=True,
                                errors="replace")
        output = (result.stdout + result.stderr).strip()
        print(f"{program}: {result.returncode} {output.splitlines()[0] if output else ''}")
        if result.returncode or not output:
            sys.exit(f"{program} does not run from the release folder.")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("version")
    parser.add_argument("--binutils", type=Path, required=True)
    parser.add_argument("--git", type=Path, required=True)
    parser.add_argument("--xwin", type=Path, required=True)
    parser.add_argument("--zig", type=Path, required=True)
    parser.add_argument("--ninja", type=Path, required=True,
                        help="ninja.exe itself; one found on PATH may be a package manager's shim")
    args = parser.parse_args()

    name = f"thermic64-recomp-{args.version}-windows-x64"
    folder = OUT / name
    shutil.rmtree(folder, ignore_errors=True)
    OUT.mkdir(parents=True, exist_ok=True)
    WORK.mkdir(parents=True, exist_ok=True)

    # The sources first: tools/patch_all.py below changes the checkout.
    run(sys.executable, EU / "launcher" / "Thermic64", "--make-folder", folder)
    tools = folder / "tools"
    licenses = folder / "licenses"
    program_files = Path(os.environ["ProgramFiles"])

    python_with_splat(tools / "python")
    shutil.copytree(args.git, tools / "git", ignore=shutil.ignore_patterns("doc", "man"))
    llvm(program_files / "LLVM", tools / "llvm")
    zig(args.zig, tools / "zig")
    cmake = program_files / "CMake"
    shutil.copytree(cmake / "bin", tools / "cmake" / "bin", ignore=shutil.ignore_patterns("cmake-gui.exe", "Qt*"))
    shutil.copytree(cmake / "share", tools / "cmake" / "share", ignore=shutil.ignore_patterns("doc", "man"))
    copy(args.ninja, tools / "ninja" / "ninja.exe")
    shutil.copytree(args.binutils / "bin", tools / "mips" / "bin")
    shutil.copytree(args.binutils / "licenses", licenses, dirs_exist_ok=True)
    copy(args.xwin, tools / "xwin" / "xwin.exe")
    msvc_redist(tools / "redist")
    recompilers(tools / "recompiler")

    check_tools(tools)

    run("clang-cl", "/nologo", "/O2", "/MT", "/DUNICODE", "/D_UNICODE", EU / "launcher" / "win_stub.c",
        f"/Fo{WORK / 'win_stub.obj'}", f"/Fe{folder / 'Thermic64.exe'}",
        "/link", "/SUBSYSTEM:WINDOWS", "user32.lib")

    copy(REPO / "LICENSE", folder / "LICENSE")
    copy(REPO / "THIRD_PARTY_NOTICES.md", folder / "THIRD_PARTY_NOTICES.md")
    copy(EU / "launcher" / "WINDOWS-TOOLS.txt", licenses / "WINDOWS-TOOLS.txt")
    for text, source in (("Python.txt", tools / "python" / "LICENSE.txt"),
                         ("Git.txt", tools / "git" / "LICENSE.txt"),
                         ("N64Recomp.txt", REPO / "lib" / "N64ModernRuntime" / "N64Recomp" / "LICENSE")):
        if source.is_file():
            copy(source, licenses / text)

    forbidden = [p for p in folder.rglob("*") if p.suffix.lower() in (".z64", ".n64", ".v64")
                 or (p.name.lower().startswith("pilotwings") and p.suffix.lower() == ".elf")]
    if forbidden:
        sys.exit(f"ROM or ELF files in the release folder: {forbidden}")
    if any((folder / "source" / "lib" / "RecompFrontend").glob("*")):
        sys.exit("RecompFrontend must not be shipped.")

    links = [p for p in folder.rglob("*") if p.is_symlink()]
    if links:  # the setup copies the folder, which fails for players without administrator rights
        sys.exit(f"Symbolic links in the release folder: {links}")

    archive = OUT / f"{name}.zip"
    archive.unlink(missing_ok=True)
    with zipfile.ZipFile(archive, "w", zipfile.ZIP_DEFLATED, compresslevel=6) as z:
        for path in sorted(folder.rglob("*")):
            if path.is_file() and "__pycache__" not in path.parts:
                z.write(path, path.relative_to(folder).as_posix())
    size = archive.stat().st_size
    print(f"{archive} ({size / 2**20:.0f} MB)")
    if size >= 2 * 2**30:
        sys.exit("Too large for a GitHub release asset.")


if __name__ == "__main__":
    main()
