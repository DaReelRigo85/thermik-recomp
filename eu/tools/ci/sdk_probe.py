# Temporary: only the Microsoft SDK step of the Windows setup, without the symlink right.
import ast, os, subprocess, sys, types
from pathlib import Path

here = Path(__file__).resolve().parent
sys.path.insert(0, str(here.parents[1] / "launcher"))
import t64_windows as w

sys.stdout.reconfigure(line_buffering=True, encoding="utf-8", errors="replace")
work = Path(sys.argv[1]).resolve() / "Recomp Library"
work.mkdir(parents=True)
tree = ast.parse((here / "dummy_rom_test.py").read_text(encoding="utf-8"))
func = next(n for n in tree.body if isinstance(n, ast.FunctionDef) and n.name == "drop_symlink_right")
scope = {"os": os, "sys": sys, "work": work}
exec(compile(ast.Module([func], []), "probe", "exec"), scope)
scope["drop_symlink_right"]()


class Fail(Exception):
    pass


core = types.SimpleNamespace(Fail=Fail, progress=lambda v, t: print(t))
sdk = w.windows_sdk(core, Path(sys.argv[2]), work / "cache", True)
for root, dirs, files in os.walk(sdk):
    depth = len(Path(root).relative_to(sdk).parts)
    print("  " * depth + Path(root).name, len(files))
    if depth >= 6:
        dirs.clear()
env = dict(os.environ, **w.sdk_variables(sdk))
print(env["INCLUDE"], env["LIB"], sep="\n")
(work / "a.cpp").write_text('#include <winsock2.h>\n#include <windows.h>\n#include <atlbase.h>\n#include <d3d12.h>\n'
                            '#include <dbghelp.h>\n#include <string>\nint main(){std::string s="x";return s.size()!=1||!GetTickCount();}\n')
(work / "a.rc").write_text('#include <winresrc.h>\n1 RCDATA { "x" }\n')
llvm = Path(r"C:\Program Files\LLVM\bin")
subprocess.run([str(llvm / "llvm-rc.exe"), "/fo", "a.res", "a.rc"], cwd=work, env=env, check=True)
subprocess.run([str(llvm / "clang-cl.exe"), "/nologo", "/EHsc", "/MD", "-v", "a.cpp", "a.res", "/Fea.exe",
                "-fuse-ld=lld", "/link", "dbghelp.lib", "ws2_32.lib", "d3d12.lib", "user32.lib"], cwd=work, env=env, check=True)
subprocess.run([str(work / "a.exe")], check=True)
print("sdk probe passed")
