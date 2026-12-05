"""Assemble the Windows release of the EU launcher variant (a zip).

    python eu\\launcher\\make_release_windows.py <version> --binutils <dir>
        --git <PortableGit dir> --xwin <xwin.exe> --zig <Zig dir> --ninja <ninja.exe>

Runs on Windows with LLVM, CMake, Ninja and the Visual Studio C++ tools (the
GitHub windows runner has all of them). The zip holds the program, the sources
(without RecompFrontend) and the build tools, both packed with xz except for
Python. What the Windows build never reads is left out (see UNNEEDED_*). No ROM,
no game code, no Windows SDK. Output in eu/dist/release/.
"""
import argparse, hashlib, json, os, shutil, subprocess, sys, tarfile, urllib.request, zipfile
from pathlib import Path

EU = Path(__file__).resolve().parents[1]
REPO = EU.parent
OUT = EU / "dist" / "release"
WORK = EU / "dist" / "windows-work"
PYTHON_VERSION = "3.12.8"
PYTHON_URL = f"https://api.nuget.org/v3-flatcontainer/python/{PYTHON_VERSION}/python.{PYTHON_VERSION}.nupkg"
sys.path.insert(0, str(EU / "launcher"))
import t64_windows

# Parts of the libraries that the Windows build never reads: shader compilers for
# other systems, test data and prebuilt libraries RT64 does not link.
UNNEEDED_SOURCE = """
lib/RT64/src/contrib/dxc/lib/arm64
lib/RT64/src/contrib/dxc/bin/arm64
lib/RT64/src/contrib/dxc/lib/x64/*.so
lib/RT64/src/contrib/dxc/lib/x64/*.dylib
lib/RT64/src/contrib/dxc/bin/x64/dxc-linux
lib/RT64/src/contrib/dxc/bin/x64/dxc-macos
lib/RT64/src/contrib/spirv-cross/reference
lib/RT64/src/contrib/spirv-cross/shaders*
lib/RT64/src/contrib/spirv-cross/tests-other
lib/RT64/src/contrib/mupen64plus-win32-deps/[!S]*
lib/RT64/src/contrib/mupen64plus-win32-deps/SDL2_*
lib/RT64/src/contrib/hlslpp/premake
lib/RT64/src/contrib/xxHash/tests
lib/RT64/src/contrib/zstd/tests
lib/N64ModernRuntime/thirdparty/xxHash/tests
lib/Pilotwings64Decomp/tools
""".split()
# Parts of the tools that the setup never runs: git's sign-in helper, large file
# support, editors, Perl, GnuPG, SSH and Tcl/Tk; Zig's C and C++ libraries (it only
# compiles free-standing MIPS code); CTest, CPack and pip.
UNNEEDED_TOOLS = """
git/usr/share
git/usr/lib/perl5
git/usr/lib/gnupg
git/usr/lib/ssh
git/usr/bin/*perl*
git/usr/bin/vim*.exe
git/usr/bin/ex.exe
git/usr/bin/view.exe
git/usr/bin/rview.exe
git/usr/bin/rvim.exe
git/usr/bin/gpg*.exe
git/usr/bin/ssh*.exe
git/usr/bin/scp.exe
git/usr/bin/sftp.exe
git/usr/bin/dirmngr*.exe
git/etc/ssh
git/ucrt64/bin/git-credential-manager*
git/ucrt64/bin/git-lfs.exe
git/ucrt64/bin/libSkiaSharp.dll
git/ucrt64/bin/libHarfBuzzSharp.dll
git/ucrt64/bin/av_libglesv2.dll
git/ucrt64/bin/msalruntime*.dll
git/ucrt64/libexec/git-core/libSkiaSharp.dll
git/ucrt64/libexec/git-core/libHarfBuzzSharp.dll
git/ucrt64/libexec/git-core/av_libglesv2.dll
git/ucrt64/libexec/git-core/msalruntime*.dll
git/ucrt64/bin/tcl*
git/ucrt64/bin/tk*.dll
git/ucrt64/bin/wish*
git/ucrt64/libexec/git-core/tcl*.dll
git/ucrt64/libexec/git-core/tk*.dll
git/ucrt64/lib/tcl*
git/ucrt64/lib/tk*
git/ucrt64/share/git-gui
git/ucrt64/bin/pdftotext.exe
git/ucrt64/bin/antiword.exe
git/ucrt64/bin/odt2txt.exe
git/ucrt64/bin/docx*
git/ucrt64/bin/WhoUses.exe
zig/lib/libc
zig/lib/libcxx
zig/lib/libcxxabi
zig/lib/libunwind
zig/lib/tsan
zig/lib/docs
cmake/bin/ctest.exe
cmake/bin/cpack.exe
cmake/share/vim
cmake/share/emacs
cmake/share/bash-completion
python/Lib/site-packages/pip
python/Lib/site-packages/pip-*
python/Lib/ensurepip
python/Lib/pydoc_data
python/Lib/venv
python/include
python/libs
python/Scripts
""".split()


def leave_out(base, patterns):
    for pattern in patterns:
        found = list(base.glob(pattern))
        if not found:
            print(f"note: nothing to leave out for {pattern}")
        for path in found:
            if path.is_dir():
                t64_windows.remove_tree(path)
            elif path.exists():
                path.chmod(0o700)
                path.unlink()


def size_of(folder):
    files = [p for p in folder.rglob("*") if p.is_file()]
    return f"{sum(p.stat().st_size for p in files) / 2**20:.0f} MB in {len(files)} files"


def pack(folder):
    """Put the sources and all tools but Python into two xz archives."""
    tools, source = folder / "tools", folder / "source"
    print(f"Unpacked: tools {size_of(tools)}, sources {size_of(source)}", flush=True)
    packed = sorted(p.name for p in tools.iterdir() if p.name not in t64_windows.OPEN_TOOLS)

    def clean(info):
        if "__pycache__" in info.name.split("/"):
            return None
        info.uid = info.gid = 0
        info.uname = info.gname = ""
        return info

    for archive, base, names in ((t64_windows.TOOLS_ARCHIVE, tools, packed),
                                 (t64_windows.SOURCE_ARCHIVE, source, sorted(os.listdir(source)))):
        print(f"Packing {archive}", flush=True)
        with tarfile.open(folder / archive, "w:xz", preset=6) as tar:
            for name in names:
                tar.add(base / name, arcname=name, filter=clean)
        print(f"{archive}: {(folder / archive).stat().st_size / 2**20:.0f} MB", flush=True)
    with open(folder / t64_windows.TOOLS_ARCHIVE, "rb") as f:
        (folder / "tools.id").write_text(hashlib.file_digest(f, "sha256").hexdigest()[:12])
    for path in [tools / n for n in packed] + [source]:
        t64_windows.remove_tree(path)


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


def check_zig(dest):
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
    run(tools / "python" / "python.exe", "-c", "import splat, ipl3checksum, mapfile_parser, git", env=env)
    check_zig(tools / "zig")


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
    leave_out(folder / "source", UNNEEDED_SOURCE)
    info = json.loads((folder / "submodules.json").read_text(encoding="utf-8"))
    info["repos"] = [r for r in info["repos"] if (folder / "source" / r).is_dir()]
    (folder / "submodules.json").write_text(json.dumps(info, indent=2), encoding="utf-8")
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

    leave_out(tools, UNNEEDED_TOOLS)
    # PROBE: Zig as the only compiler; llvm-rc and llvm-mt stay.
    shim = WORK / "zigshim.exe"
    run("clang-cl", "/nologo", "/O2", "/MT", EU / "tools" / "ci" / "zigshim.c", f"/Fo{WORK / 'zigshim.obj'}", f"/Fe{shim}")
    for tool in ("clang-cl", "lld-link", "llvm-lib"):
        (tools / "llvm" / "bin" / f"{tool}.exe").unlink()
        shutil.copy2(shim, tools / "llvm" / "bin" / f"{tool}.exe")
    shutil.rmtree(next((tools / "llvm" / "lib" / "clang").iterdir()) / "include")
    for section in ("filter.lfs", "credential"):  # their programs are left out
        run(tools / "git" / "cmd" / "git.exe", "config", "--file", tools / "git" / "etc" / "gitconfig",
            "--remove-section", section)
    check_tools(tools)

    run("clang-cl", "/nologo", "/O2", "/MT", "/DUNICODE", "/D_UNICODE", EU / "launcher" / "win_stub.c",
        f"/Fo{WORK / 'win_stub.obj'}", f"/Fe{folder / 'Thermic64.exe'}",
        "/link", "/SUBSYSTEM:WINDOWS", "user32.lib")

    copy(REPO / "LICENSE", folder / "LICENSE")
    copy(REPO / "THIRD_PARTY_NOTICES.md", folder / "THIRD_PARTY_NOTICES.md")
    copy(EU / "launcher" / "WINDOWS-TOOLS.txt", licenses / "WINDOWS-TOOLS.txt")
    for text, source in (("Python.txt", tools / "python" / "LICENSE.txt"),
                         ("Git.txt", tools / "git" / "LICENSE.txt"),
                         ("Zig.txt", tools / "zig" / "LICENSE"),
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

    pack(folder)
    archive = OUT / f"{name}.zip"
    archive.unlink(missing_ok=True)
    with zipfile.ZipFile(archive, "w", zipfile.ZIP_DEFLATED, compresslevel=6) as z:
        for path in sorted(folder.rglob("*")):
            if path.is_file() and "__pycache__" not in path.parts:
                z.write(path, path.relative_to(folder).as_posix(),
                        compress_type=zipfile.ZIP_STORED if path.suffix == ".xz" else None)
    size = archive.stat().st_size
    print(f"{archive} ({size / 2**20:.0f} MB)")
    if size >= 2 * 2**30:
        sys.exit("Too large for a GitHub release asset.")


if __name__ == "__main__":
    main()
