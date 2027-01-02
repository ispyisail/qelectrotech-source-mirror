"""Throwaway: the real Windows installer with an assistant connected. installer_check.py <setup.exe> <examples> <python folder> <repo>"""
import ctypes, gzip, json, os, shutil, subprocess, sys, tempfile, time
from ctypes import wintypes as w
SETUP, X, PY, REPO = map(os.path.abspath, sys.argv[1:5])
I = os.path.join(os.environ["ProgramW6432"], "QElectroTech"); EXE = os.path.join(I, "bin", "QElectroTech.exe")
U = ctypes.WinDLL("user32"); U.SendMessageTimeoutW.argtypes = [w.HWND, w.UINT, w.WPARAM, w.LPARAM, w.UINT, w.UINT, ctypes.c_void_p]
U.PostMessageW.argtypes = [w.HWND, w.UINT, w.WPARAM, w.LPARAM]; U.GetDlgItem.restype = w.HWND; U.GetDlgItem.argtypes = [w.HWND, ctypes.c_int]
fail = 0
def say(ok, what, more=""):
    global fail; fail += ok is False
    print({True: "pass", False: "FAIL", None: "note"}[ok], "installer:", what, ascii(more) if more != "" else "", flush=True)
def text(h):
    b = ctypes.create_unicode_buffer(2000); U.SendMessageTimeoutW(h, 13, 2000, ctypes.addressof(b), 2, 1000, None); return b.value
def dialogs():
    out = []
    @ctypes.WINFUNCTYPE(w.BOOL, w.HWND, w.LPARAM)
    def each(h, _):
        c = ctypes.create_unicode_buffer(50); U.GetClassNameW(h, c, 50)
        if c.value == "#32770" and U.IsWindowVisible(h) and ("QElectroTech" in text(h) or "Installer" in text(h)):
            s = U.GetDlgItem(h, 0xFFFF); out.append((h, text(h), text(s) if s else ""))
        return True
    U.EnumWindows(each, 0); return out
def wait(what, test, t=60):
    end = time.time() + t
    while time.time() < end:
        for d in dialogs():
            if test(d): return d
        time.sleep(.3)
    say(False, "no window: " + what, dialogs()); raise SystemExit(1)
def press(d, n): U.PostMessageW(d[0], 0x111, n, 0)
def files(): return sum(len(f) for _, _, f in os.walk(I))
ws = os.path.join(os.path.realpath(tempfile.mkdtemp()), "Sch\u00e9mas \u0141"); os.makedirs(ws); shutil.copy(os.path.join(X, "741.qet"), ws)
class Client:
    def __init__(s):
        keep = {k: v for k, v in os.environ.items() if k.upper() in ("SYSTEMROOT", "TEMP", "TMP", "APPDATA", "LOCALAPPDATA", "USERPROFILE", "COMSPEC")}
        env = dict(keep, PATH=os.environ["SYSTEMROOT"] + r"\System32", QET_MCP_WORKSPACE=ws, QET_ENABLE_SCRIPTING="1")  # no Python on PATH
        s.p = subprocess.Popen([EXE, "--mcp"], cwd=os.environ["SYSTEMROOT"], stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, env=env)
        say(s.rpc("initialize", protocolVersion="2025-06-18")["serverInfo"]["name"] == "qelectrotech", "the dialog's command starts the server")
    def rpc(s, m, **p):
        s.p.stdin.write((json.dumps({"jsonrpc": "2.0", "id": 1, "method": m, "params": p}) + "\n").encode()); s.p.stdin.flush()
        return json.loads(s.p.stdout.readline())["result"]
    def call(s, t, **a):
        r = s.rpc("tools/call", name=t, arguments=a)["content"][0]["text"]
        try: return json.loads(r)
        except ValueError: return {"error": r}
    def query(s): return s.call("qet_query", project=os.path.join(ws, "741.qet"), sql="SELECT COUNT(*) AS n FROM element_nomenclature_view").get("rows")
    def close(s): s.p.stdin.close(); s.p.wait(30)
def setup_to_in_use():
    p = subprocess.Popen([SETUP]); press(wait("language", lambda d: "Installer" in d[1] and not d[2] or "language" in d[2].lower()), 1)
    press(wait("already installed", lambda d: "already installed" in d[2]), 1)
    return p, wait("in use", lambda d: "is in use" in d[2])
t = time.time(); subprocess.run([SETUP, "/S"], check=True, timeout=300); say(os.path.isfile(EXE), "installs", "%.0fs" % (time.time() - t))
if not os.path.isfile(os.path.join(I, "mcp", "python", "python.exe")): shutil.copytree(PY, os.path.join(I, "mcp", "python"))
c = Client(); say(len(c.rpc("tools/list")["tools"]) == 44, "44 tools"); n = c.query(); say(n == [{"n": 65}], "reads a project", n)
r = c.call("qet_element_search", directory=os.path.join(I, "elements"), query="motor", limit=1); say("error" not in r, "the installed symbols are allowed", str(r)[:200])
sys.path.insert(0, os.path.join(REPO, "tools", "fluidsim_import"))
import test_fluidsim_import as tf
from pathlib import Path
circ = tf.write_circuit(Path(ws), "c\u00e9.circ") or os.path.join(ws, "c\u00e9.circ"); out = os.path.join(ws, "\u00e9\u0141.qet")
r = c.call("qet_fluidsim_import", circuit=str(circ), output=out)
say(bool(r.get("ok")) and os.path.isfile(out), "FluidSIM import with only the installer's Python", str(r)[:600])
before = files()
p, d = setup_to_in_use(); say(True, "update while connected asks to close it", d[2]); say(files() == before, "nothing was removed", (before, files()))
press(d, 2); p.wait(60); say(files() == before and c.query() == n, "Cancel leaves it working")
p, d = setup_to_in_use(); press(d, 4); time.sleep(2); d = wait("in use again", lambda d: "is in use" in d[2]); say(files() == before, "Retry while connected asks again")
c.close(); time.sleep(1); press(d, 4); d = wait("welcome", lambda d: "Setup" in d[1] and not d[2], 120); say(not os.path.isfile(EXE), "Retry after closing removes the old version")
end = time.time() + 240
while time.time() < end and not (os.path.isfile(EXE) and os.path.isfile(os.path.join(I, "Uninstall.exe")) and p.poll() is not None):
    for x in dialogs(): press(x, 1)
    time.sleep(1.5)
say(p.poll() is not None and os.path.isfile(EXE), "the update finishes", p.poll()); say(os.path.isfile(os.path.join(I, "mcp", "python", "python.exe")), "the installer's Python is there again")
subprocess.run(["taskkill", "/F", "/IM", "QElectroTech.exe"], capture_output=True)
c = Client(); say(c.query() == n, "the updated program answers"); before = files()
def uninstall(): shutil.copy(os.path.join(I, "Uninstall.exe"), os.path.join(ws, "u.exe")); subprocess.run('"%s" /S _?=%s' % (os.path.join(ws, "u.exe"), I), timeout=200)
uninstall(); say(files() == before and c.query() == n, "silent uninstall while connected removes nothing", (before, files()))
c.close(); time.sleep(1); uninstall(); say(not os.path.isfile(EXE), "uninstalls once closed")
print("installer check done, failures:", fail); sys.exit(bool(fail))
